#include "runtime_agent_host_service.hpp"
#include <wuwe/agent/host/host_dispatcher.hpp>
#include <wuwe/agent/llm/scripted_llm_client.hpp>
#include <wuwe/agent/reasoning/reasoning_runner.hpp>
#include <wuwe/agent/runtime/sqlite_agent_run_store.hpp>
#include <QCoreApplication>
#include <QProcess>
#include <QTemporaryDir>
#include <cstdlib>
#include <QFileInfo>
#include <iostream>
#include <semaphore>
#include <thread>

namespace {
using namespace std::chrono_literals;
namespace ar = wuwe::agent::runtime;
namespace api = wuwe::agent::host;
using Host = wuwe::runtime::agent_host_service;
using Status = ar::agent_run_status;
using Admission = ar::input_admission;
using Model = wuwe::agent::llm::scripted_llm_client;
using Step = wuwe::agent::llm::scripted_llm_step;
void check(bool ok, const char* why) { if (!ok) throw std::runtime_error(why); }

struct Gate {
  std::binary_semaphore reached{0}, resume{0};
  void pause() {
    reached.release();
    check(resume.try_acquire_for(5s), "producer timeout");
  }
  void wait() { check(reached.try_acquire_for(5s), "worker timeout"); }
};

api::run_view finished(Host& host, const std::string& id) {
  const auto end = std::chrono::steady_clock::now() + 5s;
  do {
    const auto view = host.get_run({}, {id});
    check(bool(view), "run disappeared");
    if (ar::terminal(view.value_if()->status)) return *view.value_if();
    std::this_thread::yield();
  } while (std::chrono::steady_clock::now() < end);
  throw std::runtime_error("run did not terminate");
}

void host_protocol_and_recovery() {
  QTemporaryDir dir;
  check(dir.isValid(), "temp directory");
  const auto db = QFileInfo(dir.filePath("runs.db")).filesystemFilePath();
  const api::steer_run_request input{"live", "chat", {"m1", "focus on the first item"}};
  {
    Gate first;
    auto model = std::make_shared<Model>();
    model->push({.matches = [&](const auto&) { first.pause(); return true; }, .response = {.content = "draft"}});
    model->push({.response = {.content = "updated"}});
    Host host(model, {}, {}, 4, std::make_shared<ar::sqlite_agent_run_store>(db));
    api::create_run_request job;
    job.context.run_id = "live";
    job.context.conversation_id = "chat";
    job.input = {{"prompt", "start"}};
    check(bool(host.create_run({}, job)), "start");
    first.wait();
    auto peerStore = std::make_shared<ar::sqlite_agent_run_store>(db);
    Host peer(std::make_shared<Model>(), {}, {}, 4, peerStore);
    const auto live = peer.get_run({}, {"live"});
    check(live && live.value_if()->status == Status::running, "peer cancelled a live worker");
    const auto rejected = peer.cancel_run({}, {"live", live.value_if()->revision});
    check(!rejected && rejected.error_if()->code == api::host_error_code::unavailable &&
          peerStore->load("live")->status == Status::running, "peer marked another Host's worker cancelled");
    check(!host.steer_run({}, {"live", "another", input.input}), "wrong session");
    api::host_dispatcher dispatcher(host);
    auto issue = [&] {
      auto reply = dispatcher.dispatch({.call = {.request_id = "test", .idempotency_key = "m1"},
        .operation = api::host_operation::steer_run, .body = api::steer_run_request_to_json(input)});
      check(!reply.error, "steer protocol request");
      return api::input_receipt_from_json(reply.body);
    };
    check(!issue().duplicate && issue().duplicate, "idempotency");
    check(!host.steer_run({}, {"live", "chat", {"m1", "different"}}), "conflicting id");
    first.resume.release();
    auto view = finished(host, "live");
    check(view.status == Status::completed && view.result.at("content") == "updated", "terminal result");
    check(view.inputs.dispatched == 1 && view.inputs.closed && view.inputs.continuations == 1, "cursor");
    check(api::run_view_from_json(api::run_view_to_json(view)).inputs.messages.front() == input.input,
      "view codec");
    check(!host.steer_run({}, {"live", "chat", {"late", "late"}}), "terminal admission");
    const auto calls = model->requests();
    check(calls.size() == 2 && calls[1].messages.size() == 3 && calls[1].messages[1].content == "draft" &&
      calls[1].messages[2].role == "user" && calls[1].messages[2].content == input.input.text, "native continuation");
    auto page = host.list_events({}, {"live"});
    check(bool(page), "event page");
    int dispatched = 0;
    for (const auto& e : page.value_if()->events) if (e.type == "run_inputs_dispatched") {
      ++dispatched;
      check(e.data.at("ids").at(0) == "m1" && !e.data.contains("text"), "dispatch event");
    }
    check(dispatched == 1, "missing or duplicate dispatch event");
  }
  {
    auto store = std::make_shared<ar::sqlite_agent_run_store>(db);
    ar::agent_run_runtime runtime(store);
    const auto r = runtime.start({.run_id = "interrupted", .conversation_id = "chat"});
    check(bool(runtime.transition(r.id, r.revision, Status::running, "started")), "transition");
    const auto stale = store->load(r.id);
    ar::run_input_channel channel(r.id, {}, [&](const auto& log) { return runtime.save_inputs(r.id, log); });
    check(channel.submit({"one", "first"}) == Admission::accepted, "save first");
    channel.dispatch(channel.pending(), false);
    check(channel.submit({"two", "second"}) == Admission::accepted, "save second");
    check(!store->save_inputs(r.id, channel.snapshot()), "stale generation");
    check(bool(store->update(stale->revision, *stale, {.type = "checkpoint"})), "ordinary optimistic update");
  }
  {
    auto store = std::make_shared<ar::sqlite_agent_run_store>(db);
    check(!Host::recover_run(store, {.run_id = "interrupted", .conversation_id = "wrong"}) &&
      store->load("interrupted")->status == Status::running, "foreign recovery mutated run");
    Host reopened(std::make_shared<Model>(), {}, {}, 4, store);
    const auto duplicate = reopened.steer_run({}, input);
    check(duplicate && duplicate.value_if()->duplicate, "reopened duplicate");
    auto view = finished(reopened, "interrupted");
    check(view.status == Status::cancelled && view.inputs.closed && view.inputs.dispatched == 1 &&
      view.inputs.messages.size() == 2 && view.inputs.messages[1].id == "two", "recovery lost unprocessed input");
  }
}

struct Tools {
  int calls = 0;
  Gate first;
  std::vector<wuwe::llm_tool> tools() const { return {{"read", "Read a fixture", R"({"type":"object","properties":{}})"}}; }
  wuwe::llm_tool_result invoke(const std::string&, const std::string&, std::stop_token) {
    if (++calls == 1) first.pause();
    return {.content = "result"};
  }
};

void steer_active_plan() {
  auto model = std::make_shared<Model>();
  Gate working;
  model->push({ .response = {
                  .tool_calls = { { "create",
                    "update_plan",
                    R"({"action":"start","goal":"Inspect","steps":["Inspect","Change"]})" } } } });
  model->push({ .matches =
                  [&](const auto&) {
                    working.pause();
                    return true;
                  },
    .response = { .content = "draft" } });
  model->push(
    { .response = { .tool_calls = { { "adjust",
                      "update_plan",
                      R"({"action":"revise","step":1,"steps":["Inspect","Report only"]})" } } } });
  model->push({ .response = { .tool_calls = { { "block",
                                "update_plan",
                                R"({"action":"blocked","step":1,"result":"Missing data"})" } } } });
  model->push({ .response = { .content = "Missing data" } });
  Host host(wuwe::runtime::agent_host_options{.planning = {.enabled = true}}, model,
    std::make_shared<wuwe::composite_tool_provider>());
  api::create_run_request job;
  job.context.run_id = "plan";
  job.context.conversation_id = "chat";
  job.input = { { "prompt", "review and change" } };
  check(bool(host.create_run({}, job)), "start plan");
  working.wait();
  const auto first = host.list_events({}, { "plan" });
  check(first && std::any_of(first.value_if()->events.begin(),
                   first.value_if()->events.end(),
                   [](const auto& e) {
                     return e.type == "plan_updated" &&
                            e.data.at("steps")[0].at("status") == "running";
                   }),
    "missing live plan");
  check(bool(host.steer_run({}, { "plan", "chat", { "change", "report only" } })), "steer plan");
  working.resume.release();
  const auto view = finished(host, "plan");
  const auto calls = model->requests();
  check(view.status == Status::completed && calls.size() == 5 &&
          calls[2].messages.back().content == "report only",
    "plan reminder displaced steering");
  const auto page = host.list_events({}, { "plan", first.value_if()->next_sequence });
  check(page && std::any_of(page.value_if()->events.begin(),
                  page.value_if()->events.end(),
                  [](const auto& e) {
                    return e.type == "plan_updated" &&
                           e.data.at("steps")[1].at("title") == "Report only" &&
                           e.data.at("steps")[0].at("status") == "blocked";
                  }),
    "revised plan missing");
}

struct PlanOperations {
  int calls = 0;
  std::string name = "work";
  std::vector<wuwe::agent::tools::tool_descriptor> descriptors() const {
    return {
      { .name = name, .description = "Count calls", .input_schema = { { "type", "object" } } }
    };
  }
  wuwe::llm_tool_result invoke(const wuwe::agent::tools::tool_invocation& invocation) {
    ++calls;
    if (invocation.call_id == "fail")
      return { .error_code = std::make_error_code(std::errc::io_error) };
    return { .content = "ok" };
  }
};

void plan_execution_boundaries() {
  using call = wuwe::llm_tool_call;
  const call begin {
    "start", "update_plan", R"({"action":"start","goal":"Check","steps":["Work","Report"]})"
  };
  const call complete { "first", "update_plan", R"({"action":"complete","step":1,"result":"ok"})" };
  const call work { "work", "work", "{}" };
  const wuwe::runtime::agent_host_options options { .max_tool_rounds = 3,
    .planning = { .enabled = true } };
  api::create_run_request job;
  job.context.run_id = "boundaries";
  job.context.conversation_id = "chat";
  job.input = { { "prompt", "work" } };
  for (auto batch : { std::vector<call> { work, complete },
         std::vector<call> { complete, work },
         std::vector<call> { complete, { "second", "update_plan", complete.arguments_json } } }) {
    auto model = std::make_shared<Model>();
    auto ops = std::make_shared<PlanOperations>();
    auto store = std::make_shared<ar::in_memory_agent_run_store>();
    model->push({ .response = { .tool_calls = { begin } } });
    model->push({ .response = { .tool_calls = batch } });
    Host host(options, model, wuwe::compose_tool_providers(ops), {}, store);
    check(bool(host.create_run({}, job)) && finished(host, "boundaries").status == Status::failed &&
            ops->calls == 0 && store->load("boundaries")->admitted_tool_results.size() == 1,
      "mixed plan batch ran");
  }
  for (const auto* state : { "complete", "skip", "failed", "blocked" }) {
    auto model = std::make_shared<Model>();
    auto ops = std::make_shared<PlanOperations>();
    const auto args = nlohmann::json { { "action", state }, { "step", 2 }, { "result", "done" } };
    for (auto step : { begin, complete, call { "last", "update_plan", args.dump() }, work })
      model->push({ .response = { .tool_calls = { step } } });
    model->push({ .response = { .content = "summary" } });
    Host host(options, model, wuwe::compose_tool_providers(ops));
    check(bool(host.create_run({}, job)) &&
            finished(host, "boundaries").status == Status::completed && ops->calls == 0 &&
            model->requests().back().tools.empty(),
      "inactive plan expanded the budget");
  }
  {
    auto model = std::make_shared<Model>();
    auto ops = std::make_shared<PlanOperations>();
    auto store = std::make_shared<ar::in_memory_agent_run_store>();
    for (auto step : { begin,
           call { "fail", "work", "{}" },
           complete,
           work,
           call { "retry", "update_plan", complete.arguments_json } })
      model->push({ .response = { .tool_calls = { step } } });
    model->push({ .response = { .content = "answer" } });
    model->push({ .response = { .content = "final" } });
    Host host(options, model, wuwe::compose_tool_providers(ops), {}, store);
    check(
      bool(host.create_run({}, job)) && finished(host, "boundaries").status == Status::completed,
      "active plan did not receive its extra window");
    const auto record = store->load("boundaries");
    check(
      ops->calls == 2 && !record->admitted_tool_results.at("first").outcome.succeeded() &&
        record->admitted_tool_results.at("retry").outcome.metadata.at("evidence_call_id") == "work",
      "failed operation advanced plan or retry evidence lost");
  }
  {
    auto model = std::make_shared<Model>();
    auto ops = std::make_shared<PlanOperations>();
    ops->name = "update_plan";
    model->push({ .response = { .tool_calls = { begin } } });
    model->push({ .response = { .content = "done" } });
    Host host(options, model, wuwe::compose_tool_providers(ops));
    check(bool(host.create_run({}, job)) &&
            finished(host, "boundaries").status == Status::completed && ops->calls == 1,
      "extension tool shadowed");
    const auto page = host.list_events({}, { "boundaries" });
    check(page && std::none_of(page.value_if()->events.begin(),
                    page.value_if()->events.end(),
                    [](const auto& event) {
                      return event.type == "plan_updated" || event.type == "plan_update_rejected";
                    }),
      "extension outcome interpreted as a planning event");
  }
}

void tool_boundaries() {
  auto tools = std::make_shared<Tools>();
  Model model;
  for (const auto* id : {"first", "second"})
    model.push({.response = {.finish_reason = "tool_calls", .tool_calls = {{id, "read", "{}"}}}});
  model.push({.response = {.content = "final"}});
  wuwe::agent::memory::memory_context memory;
  memory.set_scope({.conversation_id = "tool-chat"});
  auto channel = std::make_shared<ar::run_input_channel>("tools");
  auto work = std::async(std::launch::async, [&] {
    wuwe::llm_agent_run_options options;
    options.context.run_id = "tools";
    options.inputs = channel;
    return wuwe::llm_agent_runner(model, tools, &memory, 4).complete("start", options);
  });
  tools->first.wait();
  check(channel->submit({"a", "first"}) == Admission::accepted &&
        channel->submit({"b", "second"}) == Admission::accepted, "tool steering");
  tools->first.resume.release();
  check(work.get().content == "final" && tools->calls == 2, "tool replay");
  const auto requests = model.requests();
  check(requests.size() == 3 && requests[1].messages.size() == 5 && requests[2].messages.size() == 7,
    "message count");
  for (size_t i : {1,2}) {
    const auto& m = requests[i].messages;
    check(m[2].role == "tool" && m[3].run_input_id == "a" && m[4].run_input_id == "b", "canonical order");
  }
  const auto records = memory.list({.limit = 32});
  for (const auto* text : {"first", "second"})
    check(std::count_if(records.begin(), records.end(), [&](const auto& record) {
      return record.metadata.at("message_role") == "user" && record.content == text;
    }) == 1, "steering memory lost or repeated across tool calls");
  auto limited = requests.back();
  limited.context_budget.emplace();
  limited.context_budget->context_window_tokens = 4096;
  check(bool(wuwe::agent::llm::context_budget_manager{}.fit(limited, *limited.context_budget)), "baseline fit");
  const auto restored = ar::llm_codec::request_from_json(ar::llm_codec::request_to_json(limited));
  check(restored.messages[3].run_input_id == "a" && restored.messages[4].run_input_id == "b", "continuation lost IDs");
  limited.context_budget->limits.conversation = 1;
  check(!wuwe::agent::llm::context_budget_manager{}.fit(limited, *limited.context_budget), "silently trimmed inputs");
}

void cancellation_and_limits() {
  namespace reason = wuwe::agent::reasoning;
  for (const bool cancel : {true, false}) {
    Gate first, second;
    auto channel = std::make_shared<ar::run_input_channel>("direct");
    Model model;
    for (const auto* word : {"draft", "second"})
      model.push({.response = {.content = word}, .stream_events = {{.content_delta = word}}});
    reason::reasoning_runner runner(model);
    reason::reasoning_request request;
    request.model = "fixture";
    request.input = "task";
    request.policy.mode = reason::reasoning_mode::simple;
    request.policy.budget.max_model_calls = cancel ? 2 : 1;
    reason::reasoning_run_options options;
    options.inputs = channel;
    options.callbacks.on_delta = [&](auto delta) {
      if (delta == "draft") first.pause();
      if (delta == "second") second.pause();
    };
    auto run = runner.run_async(request, options);
    first.wait();
    check(channel->submit({"a", "change"}) == Admission::accepted, "direct admission");
    first.resume.release();
    if (cancel) {
      second.wait();
      check(channel->submit({"b", "later"}) == Admission::accepted, "pending admission");
      run.request_stop();
      second.resume.release();
    }
    auto response = run.get();
    auto log = channel->snapshot();
    check(!response && response.reasoning_error == (cancel ? reason::reasoning_error_code::cancelled
        : reason::reasoning_error_code::model_call_budget_exceeded), "wrong terminal error");
    check(log.dispatched == (cancel ? 1 : 0) && log.messages.size() == log.dispatched + 1,
      "rejected request acknowledged or unread input lost");
  }
}

void steering_memory() {
  for (const bool persistUser : {true, false}) for (const bool persistAssistant : {true, false}) {
    wuwe::agent::memory::memory_context memory;
    memory.set_scope({.conversation_id = "memory"});
    Model model;
    model.push({.response = {.content = "draft"}});
    model.push({.response = {.content = "final"}});
    wuwe::llm_agent_run_options options;
    options.context.run_id = "memory-run";
    options.persist_request_messages = persistUser;
    options.persist_assistant_messages = persistAssistant;
    options.inputs = std::make_shared<ar::run_input_channel>(options.context.run_id);
    check(options.inputs->submit({"a", "correction"}) == Admission::accepted &&
      options.inputs->submit({"a", "correction"}) == Admission::duplicate, "memory admission");
    check(wuwe::llm_agent_runner(model, &memory, 0).complete("start", options).content == "final", "memory response");
    const auto records = memory.list();
    check(records.size() == 2u * (persistUser + persistAssistant), "memory count or policy");
    for (const auto* content : {"start", "correction", "draft", "final"}) {
      const bool user = std::string_view(content) == "start" || std::string_view(content) == "correction";
      check(std::count_if(records.begin(), records.end(), [&](const auto& record) {
        return record.content == content && record.metadata.at("message_role") == (user ? "user" : "assistant");
      }) == static_cast<int>(user ? persistUser : persistAssistant), "missing or duplicate memory");
    }
  }
}

// Child process only: deliberately bypass destructors after the SQLite commit.
void abandoned_worker(const QString& path) {
  auto store = std::make_shared<ar::sqlite_agent_run_store>(QFileInfo(path).filesystemFilePath());
  Host host([](const auto&, std::stop_token, const Host::event_sink&, Host::input_channel inputs) -> Host::execution_result {
    if (inputs->submit({"unread", "pending"}) != Admission::accepted) std::_Exit(2);
    std::cout << "ready" << std::endl;
    std::string command;
    std::getline(std::cin, command);
    std::_Exit(command == "exit" ? 0 : 3);
  }, store);
  api::create_run_request job;
  job.context.run_id = "orphan";
  job.context.conversation_id = "test";
  job.input = {{"prompt", "start"}};
  check(bool(host.create_run({}, job)), "child worker start");
  // Keep the Host (and its lease) alive until the worker exits the process.
  std::binary_semaphore never{0};
  (void)never.try_acquire_for(15s);
  std::_Exit(4);
}

void process_recovery() {
  QTemporaryDir dir;
  check(dir.isValid(), "process directory");
  const auto path = dir.filePath("runs.sqlite");
  QProcess child;
  child.start(QCoreApplication::applicationFilePath(), {"--abandon-worker", path});
  check(child.waitForReadyRead(8000) && child.readLine().trimmed() == "ready", "child admission");
  auto store = std::make_shared<ar::sqlite_agent_run_store>(QFileInfo(path).filesystemFilePath());
  const wuwe::agent::core::agent_execution_context expected{.run_id = "orphan", .conversation_id = "test"};
  const auto active = Host::recover_run(store, expected);
  check(active && active->status == Status::running, "recovery stopped a live process");
  Host peer(std::make_shared<Model>(), {}, {}, 4, store);
  const auto cancel = peer.cancel_run({}, {"orphan", active->revision});
  check(!cancel && cancel.error_if()->code == api::host_error_code::unavailable &&
    store->load("orphan")->status == Status::running, "peer cancelled a live process without signalling it");
  child.write("exit\n");
  check(child.waitForFinished(8000) && child.exitCode() == 0, "worker did not exit");
  const auto recovered = Host::recover_run(store, expected);
  check(recovered && recovered->status == Status::cancelled && recovered->inputs.closed &&
    recovered->inputs.messages.size() == 1 && !recovered->inputs.dispatched, "stale worker lease blocked recovery");
}

void terminal_race() {
  // A producer racing the terminal CAS either owns a rejected input or can
  // recover it from the terminal record. No stale execution revision is lost.
  for (int i = 0; i < 100; ++i) {
    auto store = std::make_shared<ar::in_memory_agent_run_store>();
    ar::agent_run_runtime runtime(store);
    const auto r = runtime.start({.run_id = "race", .conversation_id = "chat"});
    check(bool(runtime.transition(r.id, r.revision, Status::running, "started")), "start race");
    const auto before = store->load(r.id);
    ar::run_input_channel channel(r.id, {}, [&](const auto& log) { return runtime.save_inputs(r.id, log); });
    std::binary_semaphore start{0};
    auto producer = std::async(std::launch::async, [&] {
      start.acquire();
      return channel.submit({"racing", "late input"});
    });
    start.release();
    check(bool(runtime.transition(r.id, before->revision, Status::cancelled, "stopped")), "terminal CAS");
    const auto admission = producer.get();
    const auto final = store->load(r.id);
    check(final->inputs.closed && final->inputs.dispatched == 0 &&
      ((admission == Admission::accepted && final->inputs.messages.size() == 1) ||
       (admission == Admission::unavailable && final->inputs.messages.empty())), "lost racing input");
  }
}

void limits_and_failure() {
  ar::run_input_channel channel("bounded", {}, {}, {}, 1);
  check(channel.submit({"x", " "}) == Admission::invalid, "empty input");
  check(channel.submit({"x", std::string(ar::max_input_bytes+1, 'a')}) == Admission::invalid, "oversized input");
  for (size_t i = 0; i < ar::max_run_inputs; ++i)
    check(channel.submit({std::to_string(i), "x"}) == Admission::accepted, "admission");
  check(channel.submit({"more", "x"}) == Admission::full, "unbounded");
  channel.dispatch(channel.pending(true), true);
  check(channel.snapshot().continuations == 1, "missing continuation charge");
  ar::run_input_channel bounded("limited", {}, {}, {}, 1);
  check(bounded.submit({"a", "one"}) == Admission::accepted, "first continuation");
  bounded.dispatch(bounded.pending(true), true);
  check(bounded.submit({"b", "two"}) == Admission::accepted && bounded.pending(true).empty()
      && bounded.pending().size() == 1, "continuation limit lost deferred input");
  bounded.close();
  check(bounded.submit({"c", "three"}) == Admission::closed && bounded.snapshot().dispatched == 1,
      "closed input ownership");
  ar::run_input_channel failed("failed", {}, [](const auto&) { return false; });
  check(failed.submit({"x", "hello"}) == Admission::unavailable && failed.pending().empty(), "false receipt");
}
} // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  try {
    if (argc == 3 && app.arguments().at(1) == "--abandon-worker") abandoned_worker(app.arguments().at(2));
    process_recovery();
    host_protocol_and_recovery();
    steer_active_plan();
    plan_execution_boundaries();
    tool_boundaries();
    cancellation_and_limits();
    limits_and_failure();
    terminal_race();
    steering_memory();
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
