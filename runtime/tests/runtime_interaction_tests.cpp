#include "runtime_agent_host_service.hpp"
#include <wuwe/agent/host/host_dispatcher.hpp>
#include <wuwe/agent/learning/interaction_adapter.hpp>
#include <wuwe/agent/llm/scripted_llm_client.hpp>
#include <wuwe/agent/memory/memory_context.hpp>
#include <wuwe/agent/runtime/sqlite_agent_run_store.hpp>

#include "runtime_controller.hpp"
#include "runtime_interaction_projection.hpp"
#include <QCoreApplication>
#include <QFileInfo>
#include <QTemporaryDir>
#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <semaphore>
#include <thread>

namespace {
using namespace std::chrono_literals;
namespace ar = wuwe::agent::runtime;
namespace api = wuwe::agent::host;
namespace learning = wuwe::agent::learning;
namespace desktop = wuwe::runtime;
using Host = desktop::agent_host_service;
using Status = ar::agent_run_status;
using Model = wuwe::agent::llm::scripted_llm_client;
using Action = ar::interaction_response::action;
using json = nlohmann::json;

void check(bool ok, const char* why) {
  if (!ok)
    throw std::runtime_error(why);
}

template<class Predicate>
void until(Predicate predicate) {
  const auto end = std::chrono::steady_clock::now() + 8s;
  while (!predicate()) {
    check(std::chrono::steady_clock::now() < end, "interaction timed out");
    QCoreApplication::processEvents();
    std::this_thread::sleep_for(2ms);
  }
}

api::run_view wait_for(Host& host, Status status) {
  api::run_view view;
  until([&] {
    auto current = host.get_run({}, { "run" });
    check(bool(current), "run missing");
    view = *current.value_if();
    return view.status != Status::running && view.status != Status::created;
  });
  if (view.status != status)
    throw std::runtime_error("unexpected status: " + ar::to_string(view.status) + " " + view.error);
  return view;
}

void start(Host& host) {
  api::create_run_request job;
  job.context.run_id = "run";
  job.context.conversation_id = "chat";
  job.input = { { "prompt", "draft a plan" } };
  check(bool(host.create_run({}, job)), "create run");
}

struct ProtectedTool {
  int calls {};
  std::vector<wuwe::agent::tools::tool_descriptor> descriptors() const {
    return { { .name = "apply_plan",
      .description = "Apply plan",
      .input_schema = { { "type", "object" } },
      .approval = wuwe::agent::tools::tool_approval_mode::always } };
  }
  wuwe::llm_tool_result invoke(const wuwe::agent::tools::tool_invocation&) {
    ++calls;
    return { .content = "applied" };
  }
};

const std::string questions =
  R"({"questions":[{"prompt":"Which store?","choices":["SQLite","Postgres"],"recommended":"SQLite"},{"prompt":"Features?","choices":["Search","History"],"multiple":true,"allowOther":true},{"prompt":"Name?"}]})";

void plan_reminder_survives_restart() {
  QTemporaryDir dir;
  const auto file = QFileInfo(dir.filePath("plan.sqlite")).filesystemFilePath();
  const auto model = std::make_shared<Model>();
  const auto action = std::make_shared<ProtectedTool>();
  const auto tools =
    wuwe::compose_tool_providers(std::make_shared<ar::interaction_tools>(), action);
  const desktop::agent_host_options config { .planning = { .enabled = true } };
  model->push(
    { .response = { .tool_calls = { { "start",
                      "update_plan",
                      R"({"action":"start","goal":"Review","steps":["Check","Report"]})" } } } });
  model->push({ .response = { .content = "premature" } });
  model->push(
    { .response = {
        .tool_calls = { { "ask", "request_confirmation", R"({"prompt":"Proceed?"})" } } } });
  model->push({ .response = { .tool_calls = { { "work", "apply_plan", "{}" } } } });
  model->push({ .response = { .content = "answer" } });
  model->push({ .response = { .content = "unwanted second reminder" } });
  {
    Host host(config, model, tools, {}, std::make_shared<ar::sqlite_agent_run_store>(file));
    start(host);
    const auto view = wait_for(host, Status::waiting_for_input);
    check(view.interaction && model->requests().size() == 3,
      "expected exactly one correction before pause");
  }
  {
    Host host(config, model, tools, {}, std::make_shared<ar::sqlite_agent_run_store>(file));
    const auto view = wait_for(host, Status::waiting_for_input);
    check(bool(host.respond_interaction(
            {}, { "run", "chat", view.revision, view.interaction->id, { Action::confirm } })),
      "answer failed");
    (void)wait_for(host, Status::waiting_for_approval);
  }
  {
    Host host(config, model, tools, {}, std::make_shared<ar::sqlite_agent_run_store>(file));
    const auto view = wait_for(host, Status::waiting_for_approval);
    const auto approved = host.resolve_approval(
      {}, { "run", view.revision, view.approval->approval_id, ar::approval_resolution::approved });
    check(approved && host.resume_run(
                        {}, { "run", approved.value_if()->revision, view.approval->approval_id }),
      "resume failed");
    const auto result = wait_for(host, Status::completed);
    check(result.result.at("content") == "answer" && model->remaining() == 1 && action->calls == 1,
      "same step was reminded twice after two worker restarts");
  }
}

void failed_operation_survives_question() {
  struct Failure {
    std::vector<wuwe::agent::tools::tool_descriptor> descriptors() const {
      return {
        { .name = "check", .description = "Check", .input_schema = { { "type", "object" } } }
      };
    }
    wuwe::llm_tool_result invoke(const wuwe::agent::tools::tool_invocation&) {
      return { .error_code = std::make_error_code(std::errc::io_error) };
    }
  };
  auto model = std::make_shared<Model>();
  const auto tools = wuwe::compose_tool_providers(
    std::make_shared<ar::interaction_tools>(), std::make_shared<Failure>());
  auto store = std::make_shared<ar::in_memory_agent_run_store>();
  const desktop::agent_host_options config { .planning = { .enabled = true } };
  model->push(
    { .response = { .tool_calls = { { "z",
                      "update_plan",
                      R"({"action":"start","goal":"Report","steps":["Inspect","Write"]})" } } } });
  model->push({ .response = { .tool_calls = { { "a", "check", "{}" } } } });
  model->push({ .response = {
                  .tool_calls = { { "q", "request_confirmation", R"({"prompt":"Retry?"})" } } } });
  model->push({ .response = { .tool_calls = { { "claim",
                                "update_plan",
                                R"({"action":"complete","step":1,"result":"passed"})" } } } });
  model->push(
    { .response = { .tool_calls = { { "stop",
                      "update_plan",
                      R"({"action":"blocked","step":1,"result":"missing input"})" } } } });
  model->push({ .response = { .content = "blocked" } });
  {
    Host host(config, model, tools, {}, store);
    start(host);
    (void)wait_for(host, Status::waiting_for_input);
  }
  Host host(config, model, tools, {}, store);
  const auto view = wait_for(host, Status::waiting_for_input);
  check(view.interaction &&
          host.respond_interaction(
            {}, { "run", "chat", view.revision, view.interaction->id, { Action::confirm } }),
    "answer failed");
  (void)wait_for(host, Status::completed);
  const auto record = store->load("run");
  check(!record->admitted_tool_results.at("claim").outcome.succeeded() &&
          record->admitted_tool_results.at("stop").outcome.data.at("steps").at(0).at("status") ==
            "blocked",
    "human reply erased a failed operation during recovery");
}

void durable_review() {
  QTemporaryDir temp;
  check(temp.isValid(), "temporary directory");
  const auto path = QFileInfo(temp.filePath("runs.sqlite")).filesystemFilePath();
  const auto protectedTool = std::make_shared<ProtectedTool>();
  const auto tools =
    wuwe::compose_tool_providers(std::make_shared<ar::interaction_tools>(), protectedTool);
  auto model = std::make_shared<Model>();
  model->push({ .response = { .finish_reason = "tool_calls",
                  .tool_calls = { { "q", "ask_user_question", questions } } } });
  model->push({ .response = { .finish_reason = "tool_calls",
                  .tool_calls = {
                    { "c", "request_confirmation", R"({"prompt":"Use the local store?"})" } } } });
  model->push({ .response = {
                  .finish_reason = "tool_calls", .tool_calls = { { "p", "apply_plan", "{}" } } } });
  model->push(
    { .response = { .finish_reason = "tool_calls",
        .tool_calls = { { "f", "request_feedback", R"({"prompt":"Review the draft"})" } } } });
  model->push({ .response = { .content = "final" } });
  api::respond_interaction_request response;
  {
    Host first(model, tools, {}, 4, std::make_shared<ar::sqlite_agent_run_store>(path));
    start(first);
    const auto view = wait_for(first, Status::waiting_for_input);
    check(view.interaction && !view.approval && view.interaction->questions.size() == 3,
      "pending view");
    const auto encoded = api::run_view_to_json(view);
    check(encoded.dump().find("pending_calls") == std::string::npos &&
            encoded.dump().find("continuation_token") == std::string::npos &&
            api::run_view_from_json(encoded).interaction == view.interaction,
      "private state leaked or codec mismatch");
    response = { "run",
      "chat",
      view.revision,
      view.interaction->id,
      { .answers = {
          { { "SQLite" } }, { { "History", "Search" }, "Sync" }, { {}, "private-name" } } } };
    check(!first.steer_run({}, { "run", "chat", { "not-answer", "yes" } }),
      "steering answered a question");
    check(!first.resolve_approval(
            {}, { "run", view.revision, view.interaction->id, ar::approval_resolution::approved }),
      "approval accepted an interaction");
    check(!first.resume_run({}, { "run", view.revision, view.interaction->id }),
      "approval resume consumed an interaction");
    auto bad = response;
    bad.conversation_id = "other";
    check(!first.respond_interaction({}, bad), "cross-chat response");
    bad = response;
    bad.response.answers[0].selected = { "unknown" };
    check(!first.respond_interaction({}, bad), "unknown option");
    bad.response.answers[0].selected = { "SQLite", "Postgres" };
    check(!first.respond_interaction({}, bad), "multiple single-choice answers");
    bad.response = { .decision = Action::confirm };
    check(!first.respond_interaction({}, bad), "wrong action");
    check(wait_for(first, Status::waiting_for_input).revision == view.revision,
      "invalid answer changed state");
  }
  {
    auto store = std::make_shared<ar::sqlite_agent_run_store>(path);
    Host host(model, tools, {}, 4, store);
    auto view = wait_for(host, Status::waiting_for_input);
    check(view.interaction->id == response.interaction_id, "restart changed interaction");
    api::host_dispatcher dispatcher(host);
    auto wire = api::respond_interaction_request_to_json(response);
    auto issue = [&] {
      return dispatcher.dispatch({ .call = { .request_id = "r", .idempotency_key = "answer-1" },
        .operation = api::host_operation::respond_interaction,
        .body = wire });
    };
    wire["response"]["approvalId"] = "invalid";
    check(issue().error.has_value(), "unexpected field accepted");
    wire = api::respond_interaction_request_to_json(response);
    const auto claimed = issue();
    check(!claimed.error && claimed.body.at("status") == "running", "wire answer failed");
    view = wait_for(host, Status::waiting_for_input);
    check(view.interaction->kind == ar::interaction_kind::confirmation && !view.approval,
      "confirmation missing");
    check(!host.respond_interaction({}, response), "stale response");
    check(issue().body == claimed.body, "duplicate submission did not replay the original receipt");
    wire["response"]["answers"][2]["text"] = "different";
    const auto conflict = issue();
    check(conflict.error && conflict.error->code == api::host_error_code::conflict,
      "reused key accepted");
    wire = api::respond_interaction_request_to_json(response);
    check(model->requests().size() == 2, "replayed question");
    const auto message = model->requests().back().messages.back();
    check(message.role == "tool" && message.tool_call_id == "q" &&
            json::parse(message.content) == wire.at("response"),
      "answer not in original tool slot");
    const auto confirm = api::respond_interaction_request {
      "run", "chat", view.revision, view.interaction->id, { Action::confirm }
    };
    check(bool(host.respond_interaction({}, confirm)), "confirm proposal");
    view = wait_for(host, Status::waiting_for_approval);
    check(view.approval && !view.interaction && protectedTool->calls == 0,
      "confirmation granted permission");
    check(!host.respond_interaction(
            {}, { "run", "chat", view.revision, view.approval->approval_id, { Action::confirm } }),
      "respond bypassed policy");
    const auto approved = host.resolve_approval(
      {}, { "run", view.revision, view.approval->approval_id, ar::approval_resolution::approved });
    check(approved && host.resume_run(
                        {}, { "run", approved.value_if()->revision, view.approval->approval_id }),
      "approval failed");
    view = wait_for(host, Status::waiting_for_input);
    check(protectedTool->calls == 1 && view.interaction->kind == ar::interaction_kind::feedback,
      "approval replay or bad feedback");
    check(bool(host.respond_interaction({},
            { "run",
              "chat",
              view.revision,
              view.interaction->id,
              { .decision = Action::feedback,
                .feedback =
                  ar::human_feedback { learning::feedback_kind::correction, "private-fix" } } })),
      "review failed");
    view = wait_for(host, Status::completed);
    check(view.interactions.size() == 3 && view.result.at("content") == "final",
      "missing exchange history");
    auto feedback = api::submit_feedback_request {
      "run", "chat", view.revision, { learning::feedback_kind::positive, "private-comment" }
    };
    const auto submitted =
      dispatcher.dispatch({ .call = { .request_id = "r2", .idempotency_key = "rating" },
        .operation = api::host_operation::submit_feedback,
        .body = api::submit_feedback_request_to_json(feedback) });
    check(!submitted.error && host.submit_feedback({}, feedback), "feedback not retryable");
    feedback.feedback.kind = learning::feedback_kind::negative;
    check(!host.submit_feedback({}, feedback), "stale rating overwrite");
    const auto events = host.list_events({}, { "run" });
    check(events && api::event_page_to_json(*events.value_if()).dump().find("private-") ==
                      std::string::npos,
      "feedback leaked to event journal");
    check(model->requests().size() == 5, "local feedback made a model call");
    check(api::run_view_to_json(wait_for(host, Status::completed))
              .dump()
              .find("interaction_receipts") == std::string::npos,
      "private retry ledger exposed");
  }
  {
    Host reopened(model, tools, {}, 4, std::make_shared<ar::sqlite_agent_run_store>(path));
    const auto again = reopened.respond_interaction({ .idempotency_key = "answer-1" }, response);
    check(again && again.value_if()->revision == response.expected_revision + 1 &&
            again.value_if()->status == Status::running && model->requests().size() == 5,
      "restarted retry replayed work");
  }
  ar::sqlite_agent_run_store reopened(path);
  const auto saved = reopened.load("run");
  check(saved && saved->feedback && saved->feedback->comment == "private-comment",
    "SQLite lost feedback");
  learning::in_memory_experience_store experiences;
  learning::import_feedback(experiences, *saved, "draft");
  learning::import_feedback(experiences, *saved, "draft");
  const auto records = experiences.query({});
  check(records.size() == 2 && std::any_of(records.begin(),
                                 records.end(),
                                 [](const auto& record) {
                                   return record.expected_output == "private-fix" &&
                                          record.source_run_id == "run";
                                 }),
    "learning import lost or duplicated feedback");
  auto edited = *saved;
  edited.feedback->comment = "another target";
  learning::import_feedback(experiences, edited, "style");
  edited.feedback->comment = "updated style";
  learning::import_feedback(experiences, edited, "style");
  const auto has_rating = [&](const std::string& target, const std::string& comment) {
    const auto rows = experiences.query({ .target = target });
    return rows.size() == 2 && std::any_of(rows.begin(), rows.end(), [&](const auto& row) {
      return row.feedback.at("comment") == comment;
    });
  };
  check(has_rating("draft", "private-comment") && has_rating("style", "updated style"),
    "feedback imports overwrote another target or duplicated an edit");
}

void boundaries() {
  for (const bool mixed : { false, true }) {
    auto model = std::make_shared<Model>();
    std::vector<wuwe::llm_tool_call> calls { { "q", "ask_user_question", questions } };
    if (mixed)
      calls.insert(calls.begin(), { "effect", "apply_plan", "{}" });
    model->push({ .response = { .finish_reason = "tool_calls", .tool_calls = calls } });
    auto effect = std::make_shared<ProtectedTool>();
    Host host(
      model, wuwe::compose_tool_providers(effect, std::make_shared<ar::interaction_tools>()));
    start(host);
    const auto view = wait_for(host, mixed ? Status::failed : Status::waiting_for_input);
    check(!effect->calls, "action ran speculatively");
    if (!mixed) {
      check(bool(host.cancel_run({}, { "run", view.revision })), "cancel question");
      check(!host.respond_interaction(
              {}, { "run", "chat", view.revision, view.interaction->id, { Action::decline } }),
        "cancelled run resumed");
      check(!wait_for(host, Status::cancelled).interaction, "cancelled form survived");
    }
  }
}

void resume_requires_the_original_tool_call() {
  Model model;
  model.push(
    { .response = { .finish_reason = "tool_calls",
        .tool_calls = { { "review", "request_confirmation", R"({"prompt":"Use A?"})" } } } });
  auto store = std::make_shared<ar::in_memory_agent_run_store>();
  wuwe::llm_agent_run_options options;
  options.context.run_id = "binding";
  options.runtime = std::make_shared<ar::agent_run_runtime>(store);
  wuwe::llm_agent_runner runner(model, std::make_shared<ar::interaction_tools>());
  check(runner.complete("start", options).stop_reason == "input_required", "missing proposal");
  const auto original = *store->load("binding");
  const auto& prompt = original.pending_interaction->request;
  for (const bool approved : { false, true }) {
    auto record = original;
    auto& continuation = record.pending_interaction->continuation;
    if (approved)
      continuation["approved_call_ids"] = { "review" };
    else
      continuation["pending_calls"][0]["arguments_json"] = R"({"prompt":"Use B?"})";
    const auto write =
      store->update(store->load("binding")->revision, record, { .type = "fixture" });
    check(bool(write), "could not stage incompatible continuation");
    bool rejected = false;
    try {
      (void)runner.respond(
        record.id, write.revision, prompt.id, ar::replies::confirm(prompt), options);
    }
    catch (const std::invalid_argument&) {
      rejected = true;
    }
    const auto current = store->load("binding");
    check(rejected && current->revision == write.revision && current->pending_interaction &&
            current->interactions.empty() && model.requests().size() == 1,
      "mismatched or pre-approved continuation consumed a proposal");
  }
}

void answer_must_fit_before_claim() {
  Model model;
  model.push({ .response = { .content = "Please provide a name.",
                 .finish_reason = "tool_calls",
                 .tool_calls = {
                   { "q", "ask_user_question", R"({"questions":[{"prompt":"Name?"}]})" } } } });
  model.push({ .response = { .content = "done" } });
  wuwe::llm_agent_run_options options;
  options.context.run_id = "budget";
  options.runtime =
    std::make_shared<ar::agent_run_runtime>(std::make_shared<ar::in_memory_agent_run_store>());
  options.tool_output_projection =
    wuwe::agent::llm::tool_output_projection_policy { .max_bytes = 1024 };
  wuwe::agent::memory::memory_context memory;
  memory.set_scope({ .conversation_id = "budget" });
  wuwe::llm_agent_runner runner(model, std::make_shared<ar::interaction_tools>(), &memory);
  check(runner.complete("start", options).stop_reason == "input_required", "missing budget form");
  const auto waiting = options.runtime->get("budget");
  const auto id = waiting->pending_interaction->request.id;
  options.tool_output_projection.reset(); // The persisted limit still applies after restart.
  const auto send = [&](const std::string& text) {
    return runner.respond(
      "budget", waiting->revision, id, { .answers = { { {}, text } } }, options);
  };
  const auto rejected = send(std::string(600, '"')); // JSON escaping takes this over 1 KiB.
  const auto unchanged = options.runtime->get("budget");
  check(rejected.stop_reason == "interaction_response_too_large" && model.requests().size() == 1 &&
          unchanged->revision == waiting->revision && unchanged->pending_interaction &&
          unchanged->pending_interaction->request.id == id && unchanged->interactions.empty() &&
          unchanged->admitted_tool_results.empty(),
    "oversize answer consumed the form");
  check(
    send("short").content == "done" && model.requests().size() == 2 &&
      json::parse(model.requests().back().messages.back().content)["answers"][0]["text"] == "short",
    "shorter answer did not reach the provider intact");
  int observed = 0;
  for (const auto& item : memory.list()) {
    if (item.content != "Please provide a name.")
      continue;
    check(
      item.metadata.at("message_role") == "assistant" && item.metadata.at("tool_call_count") == "1",
      "resumed message lost the original tool call");
    ++observed;
  }
  check(observed == 1, "resumed assistant message missing or duplicated");
}

void host_rejects_oversize_reply() {
  auto model = std::make_shared<Model>();
  model->push({ .response = { .finish_reason = "tool_calls",
                  .tool_calls = {
                    { "q", "ask_user_question", R"({"questions":[{"prompt":"Name?"}]})" } } } });
  model->push({ .response = { .content = "done" } });
  auto store = std::make_shared<ar::in_memory_agent_run_store>();
  auto tools = wuwe::compose_tool_providers(std::make_shared<ar::interaction_tools>());
  wuwe::llm_agent_run_options options;
  options.context.run_id = "run";
  options.context.conversation_id = "chat";
  options.runtime = std::make_shared<ar::agent_run_runtime>(store);
  options.tool_output_projection =
    wuwe::agent::llm::tool_output_projection_policy { .max_tokens = 256 };
  wuwe::llm_agent_runner runner(*model, tools);
  check(runner.complete("start", options).stop_reason == "input_required", "missing token form");
  Host host(model, tools, nullptr, 4, store);
  const auto waiting = wait_for(host, Status::waiting_for_input);
  api::respond_interaction_request request { "run",
    "chat",
    waiting.revision,
    waiting.interaction->id,
    { .answers = { { {}, std::string(4096, 'x') } } } };
  const api::host_call_context call { .idempotency_key = "same-retry" };
  const auto rejected = host.respond_interaction(call, request);
  check(!rejected && rejected.error_if()->code == api::host_error_code::invalid_request &&
          rejected.error_if()->details.at("reason") == "interaction_response_too_large" &&
          store->load("run")->interaction_receipts.empty() && model->requests().size() == 1,
    "token overflow lost its rejection reason or consumed a receipt");
  request.response.answers[0].text = "short";
  check(host.respond_interaction(call, request) &&
          wait_for(host, Status::completed).interactions.size() == 1 &&
          model->requests().size() == 2,
    "token overflow prevented corrected submission");
}

void review_actions_and_budget() {
  for (const auto decision : { Action::decline, Action::revise }) {
    auto model = std::make_shared<Model>();
    model->push({ .response = { .content = "draft" } });
    model->push(
      { .response = { .finish_reason = "tool_calls",
          .tool_calls = { { "review", "request_confirmation", R"({"prompt":"Proceed?"})" } } } });
    model->push({ .response = { .content = "revised" } });
    auto runtime =
      std::make_shared<ar::agent_run_runtime>(std::make_shared<ar::in_memory_agent_run_store>());
    wuwe::llm_agent_run_options options;
    options.context.run_id = "review-run";
    options.runtime = runtime;
    options.max_model_continuations = 1;
    options.callbacks.continue_after_model_response = [](const auto&, const auto&, std::size_t) {
      return std::optional(wuwe::llm_agent_model_continuation { .instruction = "review draft" });
    };
    wuwe::llm_agent_runner runner(*model, std::make_shared<ar::interaction_tools>());
    const auto first = runner.complete("start", options);
    check(
      first.error_code == wuwe::agent::llm_error_code::input_required, "missing input stop reason");
    const auto view = runtime->get("review-run");
    ar::interaction_response reply { .decision = decision };
    if (decision == Action::revise)
      reply.revision = "do not modify the files";
    const auto final = runner.respond(
      view->id, view->revision, view->pending_interaction->request.id, reply, options);
    check(
      final.stop_reason == "model_continuation_budget_exceeded" && model->requests().size() == 3,
      "interaction reset the model continuation budget");
    check(json::parse(model->requests().back().messages.back().content) == json(reply),
      "review decision lost");
  }
}

void simultaneous_answers() {
  auto model = std::make_shared<Model>();
  model->push({ .response = { .finish_reason = "tool_calls",
                  .tool_calls = {
                    { "q", "ask_user_question", R"({"questions":[{"prompt":"Name?"}]})" } } } });
  model->push({ .response = { .content = "answered" } });
  Host host(model, wuwe::compose_tool_providers(std::make_shared<ar::interaction_tools>()));
  start(host);
  const auto view = wait_for(host, Status::waiting_for_input);
  auto answer = [&](const char* text) {
    return bool(host.respond_interaction(
      {}, { "run", "chat", view.revision, view.interaction->id, { .answers = { { {}, text } } } }));
  };
  auto one = std::async(std::launch::async, answer, "one");
  auto two = std::async(std::launch::async, answer, "two");
  check(one.get() != two.get(), "concurrent answers were not exclusive");
  check(wait_for(host, Status::completed).interactions.size() == 1 && model->requests().size() == 2,
    "concurrent answer replayed the provider");
}

void repeated_pages_reconcile_only_the_active_turn() {
  namespace projection = desktop::interactions;
  using phase = projection::turn_phase;
  std::vector<desktop::session_message> rows { { "user", "first", 1 },
    { "user", "earlier", 2, "queued", {}, 0, {}, "local" },
    { "assistant", "previous", 3 },
    { "user", "second", 4 },
    { "user", "draft", 5, "queued", {}, 0, {}, "local" },
    { "assistant", "final", 6 } };
  const ar::interaction_request prompt { .id = "q", .questions = { { "Name?" } } };
  const ar::interaction_exchange exchanges[] { { prompt,
    ar::replies::answer(prompt, { { {}, "Alex" } }) } };
  // Steering IDs are user supplied and may overlap the display prefix for a reply.
  std::optional<ar::run_input_log> inputs =
    ar::run_input_log { .messages = { { "interaction:q", "extra" }, { "local", "draft" } },
      .dispatched = 1 };
  check(projection::reconcile(rows, exchanges, inputs, phase::waiting, 7) && rows.size() == 8 &&
          rows[4].state == "queued" && rows[5].exchange == exchanges[0] &&
          rows[5].content == "Alex" && rows[5].interaction_prompt == "Name?" &&
          rows[6].state == "dispatched" && rows.back().role == "assistant",
    "supplemental rows lost their identity or order");
  check(!projection::reconcile(rows, exchanges, inputs, phase::waiting, 8) &&
          rows[5].timestamp == 7 && !projection::markUnsent(rows, u"interaction:q"),
    "duplicate page changed an answer or dispatched input");
  check(projection::markUnsent(rows, u"local") && rows[1].state == "queued" &&
          rows[4].state == "unsent",
    "receipt crossed a turn boundary");
  check(projection::reconcile(rows, exchanges, inputs, phase::running, 9) &&
          projection::reconcile(rows, exchanges, inputs, phase::finished, 10) &&
          rows[4].state == "unsent" && rows[6].state == "dispatched" && rows.size() == 8,
    "completion discarded the dispatched prefix");
}

void rejected_answer_recovery() {
  // A write acknowledgment is not a view. A lost read and a paged journal
  // must not recreate the editor, even if the same form is still pending.
  struct RejectingHost final : desktop::backend {
    std::atomic<int> responses {};
    void submit(desktop::run_request job, desktop::run_callback callback) override {
      callback({ .run_id = job.run_id, .status = "running" });
    }
    api::host_result<api::run_submission> submitResponse(
      const api::respond_interaction_request&) override {
      ++responses;
      return api::host_result<api::run_submission>::failure({
        .code = api::host_error_code::invalid_request,
        .message = "private backend detail",
        .details = { { "reason", "interaction_response_too_large" } },
      });
    }
    void poll(
      const std::string& id, std::uint64_t cursor, desktop::run_callback callback) override {
      if (cursor == 1 && !failed.exchange(true)) {
        callback({ .run_id = id, .status = "offline", .preserve_run = true });
        return;
      }
      callback({ .run_id = id,
        .status = "waiting_for_input",
        .revision = 3,
        .next_sequence = cursor + 1,
        .has_more = cursor == 1,
        .interaction = ar::interaction_request { .id = "form", .questions = { { "Name?" } } } });
    }
    void cancel(const std::string&, std::uint64_t, desktop::run_callback callback) override {
      callback({ .status = "cancelled" });
    }
    std::atomic<bool> failed {};
  };
  QTemporaryDir temp;
  auto service = std::make_shared<RejectingHost>();
  auto store = std::make_shared<desktop::file_session_store>(temp.path());
  desktop::controller ui(service, std::make_shared<desktop::session_manager>(store));
  ui.setDraftPrompt("start");
  ui.submit();
  until([&] { return ui.status() == "waiting_for_input"; });
  bool dropped = false;
  const auto form = ui.interaction();
  const auto watch = QObject::connect(
    &ui, &desktop::controller::statusChanged, &ui, [&] { dropped |= ui.interaction() != form; });
  ui.respond("form",
    { { "action", "answer" },
      { "answers", QVariantList { QVariantMap { { "text", "draft" } } } } });
  until([&] { return ui.readPending(); });
  check(ui.operationError() ==
          desktop::controller::tr("Your reply exceeds the model budget. Shorten it and try again."),
    "structured error was lost or raw Host detail reached the editor");
  ui.retryRead();
  until([&] { return ui.status() == "waiting_for_input"; });
  QObject::disconnect(watch);
  check(!dropped && service->responses == 1 && !ui.canSteer() && ui.messages().size() == 1,
    "refresh dropped the form or replayed a rejected response");
  ui.cancel();
  until([&] { return !ui.running(); });
  check(ui.interaction().isEmpty(), "cancel kept the rejected form");
}

void response_receipt_is_not_a_view() {
  struct HostWithReceipt final : desktop::backend {
    std::atomic<int> writes {}, reads {};
    std::atomic<std::uint64_t> cancelled_at {};
    void submit(desktop::run_request job, desktop::run_callback callback) override {
      callback({ .run_id = job.run_id,
        .status = "waiting_for_input",
        .revision = 3,
        .next_sequence = 7,
        .interaction = ar::interaction_request {
          .id = "first", .kind = ar::interaction_kind::confirmation, .prompt = "Proceed?" } });
    }
    api::host_result<api::run_submission> submitResponse(
      const api::respond_interaction_request& request) override {
      ++writes;
      // A receipt is not allowed to close the chat, even with a terminal status.
      return api::host_result<api::run_submission>::success(
        { request.run_id, 4, Status::completed });
    }
    void poll(
      const std::string& id, std::uint64_t cursor, desktop::run_callback callback) override {
      ++reads;
      callback({ .run_id = id,
        .status = "waiting_for_input",
        .revision = 6,
        .next_sequence = cursor + 1,
        .interaction = ar::interaction_request {
          .id = cursor == 7 ? "second" : "wrong cursor", .questions = { { "Name?" } } } });
    }
    void cancel(
      const std::string&, std::uint64_t revision, desktop::run_callback callback) override {
      cancelled_at = revision;
      callback({ .status = "cancelled" });
    }
  };
  for (bool stopImmediately : { false, true }) {
    QTemporaryDir temp;
    auto service = std::make_shared<HostWithReceipt>();
    auto store = std::make_shared<desktop::file_session_store>(temp.path());
    desktop::controller ui(service, std::make_shared<desktop::session_manager>(store));
    ui.setDraftPrompt("start");
    ui.submit();
    until([&] { return ui.status() == "waiting_for_input"; });
    ui.respond("first", { { "action", "confirm" } });
    if (!stopImmediately) {
      until([&] { return ui.status() == "waiting_for_input" || !ui.running(); });
      check(ui.interaction().value("id") == "second",
        "receipt replaced the authoritative form or cursor");
    }
    ui.cancel();
    until([&] { return !ui.running(); });
    check(service->writes == 1 && service->reads == (stopImmediately ? 0 : 1) &&
            service->cancelled_at == (stopImmediately ? 4u : 6u) && ui.status() == "cancelled",
      "Stop lost the claim revision or replayed the write");
  }
}

void restart_and_cancel_with_input() {
  QTemporaryDir temp;
  const auto db = QFileInfo(temp.filePath("run.db")).filesystemFilePath();
  auto model = std::make_shared<Model>();
  const auto open = [&] {
    auto service = std::make_shared<Host>(model,
      wuwe::compose_tool_providers(std::make_shared<ar::interaction_tools>()),
      nullptr,
      4,
      std::make_shared<ar::sqlite_agent_run_store>(db));
    auto backend = std::make_shared<desktop::host_backend>(
      service, wuwe::agent::core::agent_execution_context { .agent_id = "test-host" });
    auto store = std::make_shared<desktop::file_session_store>(temp.filePath("chats"));
    return std::make_unique<desktop::controller>(
      backend, std::make_shared<desktop::session_manager>(store));
  };
  model->push(
    { .response = { .finish_reason = "tool_calls",
        .tool_calls = {
          { "q", "ask_user_question", R"({"questions":[{"prompt":"Choose a name"}]})" } } } });
  model->push({ .response = { .finish_reason = "tool_calls",
                  .tool_calls = {
                    { "confirm", "request_confirmation", R"({"prompt":"Use that name?"})" } } } });
  auto ui = open();
  ui->setDraftPrompt("name the file");
  ui->submit();
  until([&] { return ui->status() == "waiting_for_input"; });
  const auto first = ui->interaction().value("id").toString();
  check(!first.isEmpty() && !ui->canSteer(), "pending question permitted steering");
  ui.reset();
  ui = open();
  until([&] { return ui->status() == "waiting_for_input"; });
  check(ui->interaction().value("id") == first && model->requests().size() == 1,
    "restart repeated the question");
  ui->respond(first,
    { { "action", "answer" },
      { "answers", QVariantList { QVariantMap { { "text", "daily" } } } } });
  until(
    [&] { return ui->status() == "waiting_for_input" && ui->interaction().value("id") != first; });
  ui.reset();
  ui = open();
  until([&] { return ui->status() == "waiting_for_input"; });
  const auto rows = ui->messages();
  check(std::count_if(rows.begin(),
          rows.end(),
          [](const auto& item) {
            const auto row = item.toMap();
            return row.value("interactionPrompt") == "Choose a name" &&
                   row.value("content") == "daily";
          }) == 1,
    "reply or question duplicated on restart");
  ui->respond(first, { { "action", "confirm" } });
  check(ui->status() == "waiting_for_input", "old form answered another question");
  ui->cancel();
  until([&] { return !ui->running(); });
  check(ui->status() == "cancelled" && ui->interaction().isEmpty() && model->requests().size() == 2,
    "cancelled confirmation invoked the model");
}

void history_keeps_decisions_separate() {
  QTemporaryDir temp;
  auto model = std::make_shared<Model>();
  model->push(
    { .response = { .finish_reason = "tool_calls",
        .tool_calls = { { "q",
          "ask_user_question",
          R"({"questions":[{"prompt":"Storage?","choices":["Remote","Local"]}]})" } } } });
  model->push(
    { .response = { .finish_reason = "tool_calls",
        .tool_calls = { { "c", "request_confirmation", R"({"prompt":"Use that store?"})" } } } });
  model->push({ .response = { .content = "Chosen" } });
  model->push({ .response = { .content = "ok" } });
  auto host = std::make_shared<Host>(
    model, wuwe::compose_tool_providers(std::make_shared<ar::interaction_tools>()));
  auto backend =
    std::make_shared<desktop::host_backend>(host, wuwe::agent::core::agent_execution_context {});
  auto store = std::make_shared<desktop::file_session_store>(temp.path());
  {
    desktop::controller ui(backend, std::make_shared<desktop::session_manager>(store));
    ui.setDraftPrompt("choose a store");
    ui.submit();
    until([&] { return ui.status() == "waiting_for_input"; });
    ui.respond(ui.interaction()["id"].toString(),
      { { "action", "answer" },
        { "answers", QVariantList { QVariantMap { { "selected", QStringList { "Local" } } } } } });
    until([&] { return ui.interaction()["kind"] == "confirmation"; });
    ui.respond(ui.interaction()["id"].toString(), { { "action", "confirm" } });
    until([&] { return !ui.running(); });
    auto saved = store->load(ui.activeSessionId());
    for (auto& row : saved->messages)
      if (row.state == "answered")
        row.content = "localized UI label";
    // Older chats have only presentation text. Never infer a response from it.
    desktop::session_message legacy { "user", "legacy display only", 0, "answered" };
    legacy.input_id = "interaction:legacy";
    saved->messages.insert(saved->messages.end() - 1, std::move(legacy));
    store->save(*saved);
  }
  desktop::controller reopened(backend, std::make_shared<desktop::session_manager>(store));
  reopened.setDraftPrompt("continue");
  reopened.submit();
  until([&] { return !reopened.running(); });
  const auto history = model->requests().back().messages;
  check(history.size() == 3 && history.front().role == "user" &&
          history.front().content == "choose a store" && history[1].role == "assistant" &&
          history[1].content.ends_with("Chosen") &&
          history[1].content.find("Storage?") != std::string::npos &&
          history[1].content.find("Local") != std::string::npos &&
          history[1].content.find("Use that store?") != std::string::npos &&
          history[1].content.find(R"("action":"confirm")") != std::string::npos &&
          history[1].content.find("localized UI label") == std::string::npos &&
          history[1].content.find("legacy display only") == std::string::npos,
    "history used presentation text or lost the decision");
}

void peer_claims_suspended_worker(const std::shared_ptr<ar::agent_run_store>& store,
    const std::shared_ptr<ar::agent_run_store>& peerStore) {
  auto model = std::make_shared<Model>();
  std::binary_semaphore ask{0}, resumed{0}, finish{0};
  model->push({ .matches = [&](const auto&) { return ask.try_acquire_for(10s); },
    .response = { .finish_reason = "tool_calls",
      .tool_calls = {{"q", "ask_user_question", R"({"questions":[{"prompt":"Name?"}]})"}} } });
  model->push({ .matches = [&](const auto&) {
    resumed.release();
    return finish.try_acquire_for(10s);
  }, .response = { .content = "answered" } });
  auto tools = wuwe::compose_tool_providers(std::make_shared<ar::interaction_tools>());
  Host first(model, tools, nullptr, 4, store), peer(model, tools, nullptr, 4, peerStore);
  start(first);
  ask.release();
  // Only observe the store: polling first would reap its future and mask the leak.
  until([&] { return store->load("run")->status == Status::waiting_for_input; });
  const auto waiting = store->load("run");
  api::respond_interaction_request answer{"run", "chat", waiting->revision,
    waiting->pending_interaction->request.id, {.answers = {{{}, "name"}}}};
  until([&] {
    const auto claimed = peer.respond_interaction({}, answer);
    if (claimed) return true;
    check(claimed.error_if()->code == api::host_error_code::unavailable, "unexpected claim failure");
    return false; // The first worker may still be returning from suspension.
  });
  check(resumed.try_acquire_for(5s), "peer did not resume");
  const auto revision = store->load("run")->revision;
  const auto stale = first.cancel_run({}, {"run", revision});
  const auto input = first.steer_run({}, {"run", "chat", {"stale", "old channel"}});
  const auto stopped = peer.cancel_run({}, {"run", revision});
  finish.release();
  check(!stale && stale.error_if()->code == api::host_error_code::unavailable && !input &&
    stopped && stopped.value_if()->status == Status::cancelled && store->load("run")->inputs.messages.empty(),
    "old future retained control after handoff");
}

void desktop_stop_after_tool_write() {
  QTemporaryDir temp;
  auto store = std::make_shared<ar::in_memory_agent_run_store>();
  auto model = std::make_shared<Model>();
  std::binary_semaphore startTool{0}, nextRound{0}, finish{0};
  model->push({ .matches = [&](const auto&) { return startTool.try_acquire_for(10s); },
    .response = { .tool_calls = {{"create", "update_plan",
      R"({"action":"start","goal":"Inspect","steps":["Inspect","Change"]})"}} } });
  model->push({ .matches = [&](const auto&) {
    nextRound.release();
    return finish.try_acquire_for(10s);
  }, .response = { .content = "draft" } });
  auto host = std::make_shared<Host>(desktop::agent_host_options{.planning = {.enabled = true}},
    model, std::make_shared<wuwe::composite_tool_provider>(), nullptr, store);
  auto backend = std::make_shared<desktop::host_backend>(host, wuwe::agent::core::agent_execution_context{});
  auto sessions = std::make_shared<desktop::session_manager>(
    std::make_shared<desktop::file_session_store>(temp.path()));
  desktop::controller ui(backend, sessions);
  ui.setDraftPrompt("start");
  ui.submit();
  until([&] { return ui.canSteer(); });
  const auto original = sessions->active();
  const auto id = original->active_run_id.toStdString();
  // Hold the GUI event loop between polls while the worker commits the tool result.
  startTool.release();
  check(nextRound.try_acquire_for(5s) && store->load(id)->revision > original->revision,
    "test did not produce a stale desktop revision");
  ui.cancel();
  until([&] { return !ui.running() || ui.status() == "running"; });
  finish.release();
  check(!ui.running() && ui.status() == "cancelled" && store->load(id)->status == Status::cancelled &&
    ui.operationError().isEmpty(), "single Stop lost after tool revision change");
}

void feedback_refresh_and_conflict() {
  QTemporaryDir temp;
  auto model = std::make_shared<Model>();
  model->push({ .response = { .content = "result" } });
  auto host = std::make_shared<Host>(model);
  auto backend =
    std::make_shared<desktop::host_backend>(host, wuwe::agent::core::agent_execution_context {});
  auto store = std::make_shared<desktop::file_session_store>(temp.path());
  QString session;
  {
    desktop::controller ui(backend, std::make_shared<desktop::session_manager>(store));
    session = ui.activeSessionId();
    ui.setDraftPrompt("answer");
    ui.submit();
    until([&] { return !ui.running(); });
  }
  const auto chat = store->load(session);
  const auto run = chat->messages.back().run_id;
  const auto id = run.toStdString();
  const auto conversation = chat->conversation_id.toStdString();
  const auto external_edit = [&](const std::string& text) {
    const auto current = host->get_run({}, { id });
    check(current && host->submit_feedback({},
                       { id,
                         conversation,
                         current.value_if()->revision,
                         { learning::feedback_kind::correction, text } }),
      "peer feedback update failed");
  };
  // Simulate losing the chat cache write after the run store committed.
  external_edit("from ledger");
  check(!backend->readFeedback(id, "other"), "feedback crossed a chat boundary");
  desktop::controller ui(backend, std::make_shared<desktop::session_manager>(store));
  int conflicts = 0, saved = 0;
  QString initial, latest;
  QObject::connect(&ui,
    &desktop::controller::feedbackReady,
    [&](int, const QString&, const QString&, const QString& comment) { initial = comment; });
  QObject::connect(
    &ui, &desktop::controller::feedbackConflict, [&](const QString&, const QString& comment) {
      ++conflicts;
      latest = comment;
    });
  QObject::connect(&ui, &desktop::controller::feedbackSaved, [&] { ++saved; });
  ui.loadFeedback(1, run);
  until([&] { return !ui.savingFeedback(); });
  check(
    initial == "from ledger" && store->load(session)->messages.back().feedback_comment == initial,
    "opening feedback trusted stale chat data");
  external_edit("peer changed it");
  ui.rate(1, run, "correction", "my edit");
  until([&] { return !ui.savingFeedback(); });
  check(conflicts == 1 && !saved && latest == "peer changed it" &&
          host->get_run({}, { id }).value_if()->feedback->comment == "peer changed it",
    "conflicting feedback overwritten");
  ui.rate(1, run, "correction", "my edit");
  until([&] { return !ui.savingFeedback(); });
  check(saved == 1 && store->load(session)->messages.back().feedback_comment == "my edit",
    "explicit replacement did not use the refreshed revision");
  external_edit("new correction");
  ui.loadFeedback(1, run, true);
  until([&] { return !ui.savingFeedback(); });
  check(ui.draftPrompt().contains("new correction") && model->requests().size() == 1,
    "used a stale correction or sent the draft");

  // The UI thread switches away and back before the queued result can run.
  // Row, run and revision all match again; the generation must still reject it.
  initial.clear();
  ui.loadFeedback(1, run);
  check(ui.savingFeedback() && !ui.createSession().isEmpty() && ui.selectSession(session),
    "could not switch chats during feedback read");
  until([&] { return !ui.savingFeedback(); });
  check(initial.isEmpty(), "late feedback callback reopened the previous editor");
}

void steering_receipt_is_not_dispatch() {
  struct InputHost final : desktop::backend {
    bool reject {};
    std::atomic<int> writes {};
    std::atomic<std::uint64_t> cursor {};
    ar::run_input input;
    bool supportsSteering() const noexcept override {
      return true;
    }
    void submit(desktop::run_request job, desktop::run_callback callback) override {
      callback({ .run_id = job.run_id, .status = "running", .revision = 3, .next_sequence = 8 });
    }
    api::host_result<api::input_receipt> submitInput(
      const api::steer_run_request& request) override {
      ++writes;
      if (reject)
        return api::host_result<api::input_receipt>::failure(
          { .code = api::host_error_code::conflict });
      input = request.input;
      throw std::runtime_error("lost receipt");
    }
    void poll(const std::string& id, std::uint64_t after, desktop::run_callback callback) override {
      if (!writes) {
        callback({ .run_id = id, .status = "running", .revision = 3, .next_sequence = after });
        return;
      }
      cursor = after;
      desktop::run_snapshot view {
        .run_id = id, .status = "running", .revision = 4, .next_sequence = after
      };
      if (!reject)
        view.inputs = ar::run_input_log { .messages = { input }, .dispatched = 1 };
      callback(std::move(view));
    }
    void cancel(const std::string&, std::uint64_t, desktop::run_callback callback) override {
      callback({ .status = "cancelled" });
    }
  };
  for (bool reject : { false, true }) {
    QTemporaryDir temp;
    auto service = std::make_shared<InputHost>();
    service->reject = reject;
    auto store = std::make_shared<desktop::file_session_store>(temp.path());
    auto sessions = std::make_shared<desktop::session_manager>(store);
    desktop::controller ui(service, sessions);
    ui.setDraftPrompt("start");
    ui.submit();
    until([&] { return ui.canSteer(); });
    ui.setDraftPrompt("extra");
    ui.steer();
    until([&] { return sessions->active()->revision == 4; });
    check(service->writes == 1 && service->cursor == 8 &&
            sessions->active()->messages.back().state == (reject ? "unsent" : "dispatched") &&
            ui.operationError().isEmpty() == !reject,
      "input receipt changed the journal or replayed an ambiguous write");
    ui.cancel();
    until([&] { return !ui.running(); });
  }
}

void desktop_steering() {
  QTemporaryDir temp;
  std::binary_semaphore resume { 0 };
  auto model = std::make_shared<Model>();
  model->push({ .matches = [&](const auto&) { return resume.try_acquire_for(10s); },
    .response = { .content = "draft" } });
  model->push({ .response = { .content = "amended" } });
  auto host = std::make_shared<Host>(model);
  auto backend =
    std::make_shared<desktop::host_backend>(host, wuwe::agent::core::agent_execution_context {});
  auto store = std::make_shared<desktop::file_session_store>(temp.path());
  auto sessions = std::make_shared<desktop::session_manager>(store);
  desktop::controller ui(backend, sessions);
  ui.setDraftPrompt("start");
  ui.submit();
  until([&] { return ui.canSteer(); });
  const auto id = sessions->active()->active_run_id.toStdString();
  ui.setDraftPrompt("focus on tests");
  ui.steer();
  check(
    store->load(ui.activeSessionId())->messages.back().state == "queued", "missing durable outbox");
  until([&] { return host->get_run({}, { id }).value_if()->inputs.messages.size() == 1; });
  resume.release();
  until([&] { return !ui.running(); });
  const auto chat = store->load(ui.activeSessionId());
  check(chat->messages.size() == 3 && chat->messages[1].state == "dispatched" &&
          chat->messages[2].content == "amended",
    "steering reconciliation");
  ui.rate(2, QString::fromStdString(id), "correction", "corrected");
  until([&] { return !ui.savingFeedback(); });
  check(store->load(ui.activeSessionId())->messages.back().feedback_comment == "corrected",
    "feedback not saved");
  model->push({ .response = { .content = "ok" } });
  ui.setDraftPrompt("continue");
  ui.submit();
  until([&] { return !ui.running(); });
  const auto history = model->requests().back().messages;
  check(history.size() == 3 && history.front().content == "start\nfocus on tests" &&
          history[1].content == "amended",
    "original prompt lost or rating sent");
}
} // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  try {
    plan_reminder_survives_restart();
    failed_operation_survives_question();
    durable_review();
    boundaries();
    resume_requires_the_original_tool_call();
    answer_must_fit_before_claim();
    host_rejects_oversize_reply();
    review_actions_and_budget();
    simultaneous_answers();
    repeated_pages_reconcile_only_the_active_turn();
    rejected_answer_recovery();
    response_receipt_is_not_a_view();
    restart_and_cancel_with_input();
    history_keeps_decisions_separate();
    const auto memory = std::make_shared<ar::in_memory_agent_run_store>();
    peer_claims_suspended_worker(memory, memory);
    QTemporaryDir temp;
    check(temp.isValid(), "handoff directory");
    const auto db = QFileInfo(temp.filePath("handoff.sqlite")).filesystemFilePath();
    peer_claims_suspended_worker(std::make_shared<ar::sqlite_agent_run_store>(db),
      std::make_shared<ar::sqlite_agent_run_store>(db));
    desktop_stop_after_tool_write();
    feedback_refresh_and_conflict();
    steering_receipt_is_not_dispatch();
    desktop_steering();
    return 0;
  }
  catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
