#include "runtime_agent_host_service.hpp"
#include <QFileInfo>
#include <QTemporaryDir>
#include <wuwe/agent/runtime/sqlite_agent_run_store.hpp>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <semaphore>
#include <stdexcept>
#include <thread>

namespace {

class fake_client final : public wuwe::llm_client {
public:
  wuwe::llm_response complete(const wuwe::llm_request& request) override {
    std::unique_lock lock(mutex_);
    started_ = true;
    started_condition_.notify_all();
    if (!release_)
      release_condition_.wait_for(lock, std::chrono::seconds(5), [&] { return release_; });
    return { .content = request.messages.back().content + " -> done" };
  }

  bool wait_started() {
    std::unique_lock lock(mutex_);
    return started_condition_.wait_for(lock, std::chrono::seconds(2), [&] { return started_; });
  }

  void release() {
    std::scoped_lock lock(mutex_);
    release_ = true;
    release_condition_.notify_all();
  }

private:
  std::mutex mutex_;
  std::condition_variable started_condition_;
  std::condition_variable release_condition_;
  bool started_ { false };
  bool release_ { false };
};

class approval_client final : public wuwe::llm_client {
public:
  wuwe::llm_response complete(const wuwe::llm_request& request) override {
    if (calls_++ == 0)
      return { .content = "Working\n<wuwe-next>Stale</wuwe-next>",
        .tool_calls = { { .id = "call-1", .name = "dangerous", .arguments_json = "{}" } } };
    const auto& message = request.messages.back();
    const auto result = nlohmann::json::parse(message.content);
    if (message.role != "tool" || message.tool_call_id != "call-1" || result.at("ok") != true ||
        result.at("message") != "tool result" || result.at("data").at("ok") != true)
      throw std::runtime_error("Invalid projected tool result");
    return { .content = "approved result\n<wuwe-next>Inspect details</wuwe-next>" };
  }

private:
  int calls_ {};
};

class manual_approval final : public wuwe::agent::approval::approval_service {
public:
  wuwe::agent::approval::approval_decision decide(
    const wuwe::agent::approval::approval_request& request) override {
    last_request = request;
    return { .kind = wuwe::agent::approval::approval_decision_kind::needs_manual_review,
      .reason = "operator review required" };
  }

  wuwe::agent::approval::approval_request last_request;
};

class test_tool_provider {
public:
  mutable std::atomic_int calls {};
  std::vector<wuwe::agent::tools::tool_descriptor> descriptors() const {
    return { {
      .name = "dangerous",
      .version = "1",
      .description = "A test tool requiring approval.",
      .input_schema = { { "type", "object" } },
      .output_schema = { { "type", "object" } },
      .side_effect = wuwe::agent::tools::tool_side_effect::write,
      .idempotency = wuwe::agent::tools::tool_idempotency::idempotent,
      .approval = wuwe::agent::tools::tool_approval_mode::always,
    } };
  }

  wuwe::llm_tool_result invoke(const wuwe::agent::tools::tool_invocation&) const {
    ++calls;
    return { .content = "tool result", .data = { { "ok", true } } };
  }
};

void require(bool value, const char* message) {
  if (!value) {
    std::cerr << message << '\n';
    throw std::runtime_error(message);
  }
}

void suggestions_are_run_local_and_transient() {
  struct model final : wuwe::llm_client {
    std::atomic_int calls {};
    bool supports_streaming() const noexcept override { return true; }
    wuwe::llm_response complete(const wuwe::llm_request& request) override {
      const auto& question = request.messages.back().content;
      const bool enabled = question != "off";
      if (enabled != (request.messages.front().role == "system" &&
          request.messages.front().content.find("<wuwe-next>") != std::string::npos))
        throw std::runtime_error("Suggestion instruction mismatch");
      ++calls;
      if (enabled) {
        for (int i = 0; i < 200 && calls < 2; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        if (calls < 2) throw std::runtime_error("Runs did not overlap");
      }
      return { .content = "Done\n<wuwe-next>Next " + question + "</wuwe-next>",
        .finish_reason = question == "truncated" ? "length" : "stop" };
    }
    wuwe::llm_response complete_stream(const wuwe::llm_request& request,
        const wuwe::llm_stream_callbacks& callbacks, std::stop_token) override {
      auto result = complete(request);
      for (char c : result.content)
        callbacks.on_event({ .type = wuwe::llm_stream_event_type::content_delta,
          .content_delta = std::string(1, c) });
      callbacks.on_event({ .type = wuwe::llm_stream_event_type::done, .response = result });
      return result;
    }
  };
  namespace ar = wuwe::agent::runtime;
  QTemporaryDir tmp;
  require(tmp.isValid(), "Temporary directory unavailable");
  auto store = std::make_shared<ar::sqlite_agent_run_store>(QFileInfo(tmp.filePath("hints.sqlite")).filesystemFilePath());
  auto client = std::make_shared<model>();
  wuwe::runtime::agent_host_service service(client, {}, {}, 4, store);
  const std::vector<std::string> ids = {"alpha", "beta", "off", "truncated"};
  for (const auto& id : ids) {
    wuwe::agent::host::create_run_request request;
    request.context.run_id = request.context.conversation_id = id;
    request.input = {{"prompt", id}, {"promptSuggestions", id != "off"}};
    require(bool(service.create_run({}, request)), "Could not start suggestion run");
  }
  for (const auto& id : ids) {
    for (int attempt = 0; attempt < 200 && !ar::terminal(store->load(id)->status); ++attempt)
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    const auto record = store->load(id);
    const std::string expected = id == "off" ? "Done\n<wuwe-next>Next off</wuwe-next>" : "Done";
    require(record && record->status == ar::agent_run_status::completed &&
      record->result.at("content") == expected, "Durable suggestion leak or opt-out failure");
    auto page = service.list_events({}, {id});
    require(bool(page), "Cannot read live events");
    std::string visible, suggestion;
    for (const auto& event : page.value_if()->events) {
      if (event.type == "model_content_delta") visible += event.data.at("delta").get<std::string>();
      if (event.type == "assistant_message") suggestion = event.data.value("promptSuggestion", "");
    }
    require(visible == expected && suggestion == (id == "off" || id == "truncated" ? "" : "Next " + id),
      "Streaming marker leaked or suggestion crossed runs");
    wuwe::runtime::agent_host_service reopened(client, {}, {}, 4, store);
    auto replay = reopened.list_events({}, {id});
    require(bool(replay), "Cannot reopen suggestion run");
    for (const auto& event : replay.value_if()->events)
      require(!event.data.contains("promptSuggestion") &&
        (id == "off" || event.data.dump().find("Next ") == std::string::npos), "Hint persisted");
  }
  require(client->calls == static_cast<int>(ids.size()), "Suggestions triggered extra calls");
}

void host_service_runs_a_durable_agent() {
  auto client = std::make_shared<fake_client>();
  wuwe::runtime::agent_host_service service(client);
  wuwe::agent::host::create_run_request request;
  request.context.conversation_id = "conversation-e2e";
  request.input = { { "prompt", "hello" } };
  auto submitted = service.create_run({}, request);
  require(static_cast<bool>(submitted), "host service should create a run");
  require(client->wait_started(), "agent should execute asynchronously");
  const auto run_id = submitted.value_if()->run_id;
  auto running = service.get_run({}, { .run_id = run_id });
  require(static_cast<bool>(running) &&
            running.value_if()->status == wuwe::agent::runtime::agent_run_status::running,
    "run should remain durable while the model is pending");
  client->release();
  for (int attempt = 0; attempt != 100; ++attempt) {
    auto view = service.get_run({}, { .run_id = run_id });
    if (view.value_if() &&
        view.value_if()->status == wuwe::agent::runtime::agent_run_status::completed) {
      require(view.value_if()->result.at("content") == "hello -> done",
        "completed result should be persisted");
      auto events = service.list_events({}, { .run_id = run_id });
      require(static_cast<bool>(events) && events.value_if()->events.size() >= 2,
        "durable run events should be replayable");
      return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  throw std::runtime_error("durable run did not complete");
}

void host_service_cancels_pending_run() {
  auto client = std::make_shared<fake_client>();
  wuwe::runtime::agent_host_service service(client);
  wuwe::agent::host::create_run_request request;
  request.input = { { "prompt", "cancel me" } };
  auto submitted = service.create_run({}, request);
  require(static_cast<bool>(submitted) && client->wait_started(), "run should start");
  auto running = service.get_run({}, { .run_id = submitted.value_if()->run_id });
  require(static_cast<bool>(running), "run should be queryable before cancellation");
  auto cancelled = service.cancel_run({},
    {
      .run_id = submitted.value_if()->run_id,
      .expected_revision = running.value_if()->revision,
      .reason = "test cancellation",
    });
  client->release();
  require(static_cast<bool>(cancelled) &&
            cancelled.value_if()->status == wuwe::agent::runtime::agent_run_status::cancelled,
    "cancel should transition the durable run");
}

void host_service_requires_and_resumes_approval(bool approve) {
  auto client = std::make_shared<approval_client>();
  auto approvals = std::make_shared<manual_approval>();
  auto tools = std::make_shared<wuwe::composite_tool_provider>();
  auto provider = std::make_shared<test_tool_provider>();
  tools->add(provider);
  wuwe::runtime::agent_host_service service(client, tools, approvals);

  wuwe::agent::host::create_run_request request;
  request.context.conversation_id = "conversation-approval";
  request.input = { { "prompt", "use the tool" }, { "promptSuggestions", true } };
  auto submitted = service.create_run({}, request);
  require(static_cast<bool>(submitted), "approval run should be created");
  const auto run_id = submitted.value_if()->run_id;

  wuwe::agent::host::run_view view;
  for (int attempt = 0; attempt != 100; ++attempt) {
    auto current = service.get_run({}, { .run_id = run_id });
    require(static_cast<bool>(current), "approval run should remain queryable");
    view = *current.value_if();
    if (view.status == wuwe::agent::runtime::agent_run_status::waiting_for_approval)
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  require(view.status == wuwe::agent::runtime::agent_run_status::waiting_for_approval,
    "manual approval should suspend the durable run");
  require(view.approval && view.approval->tool_name == "dangerous" &&
            approvals->last_request.metadata.at("tool_call_id") == "call-1" && provider->calls == 0,
    "the requested tool must not run before approval");
  require(!service.steer_run({}, {run_id, "conversation-approval", {"not-consent", "yes"}}),
    "steering must not bypass a pending approval");
  const auto id = view.approval->approval_id;
  using resolution = wuwe::agent::runtime::approval_resolution;
  require(!service.resume_run({}, { run_id, view.revision, id }), "premature resume accepted");
  require(!service.resolve_approval({}, { run_id, view.revision, "wrong", resolution::approved }),
    "wrong approval accepted");
  require(!service.resolve_approval({}, { run_id, view.revision - 1, id, resolution::approved }),
    "stale decision accepted");
  auto resolved = service.resolve_approval({},
    {
      .run_id = run_id,
      .expected_revision = view.revision,
      .approval_id = view.approval->approval_id,
      .resolution = approve ? resolution::approved : resolution::denied,
    });
  require(static_cast<bool>(resolved), "approval should resolve");
  const auto revision = resolved.value_if()->revision;
  require(!service.resolve_approval({}, { run_id, revision, id, resolution::approved }),
    "duplicate approval accepted");
  if (!approve) {
    require(resolved.value_if()->status == wuwe::agent::runtime::agent_run_status::failed &&
              !service.resume_run({}, { run_id, revision, id }) && provider->calls == 0,
      "denial must prevent execution");
    return;
  }
  require(!service.resume_run({}, { run_id, view.revision, id }), "stale resume accepted");
  auto resumed = service.resume_run({},
    {
      .run_id = run_id,
      .expected_revision = resolved.value_if()->revision,
      .approval_id = view.approval->approval_id,
    });
  require(static_cast<bool>(resumed), "approved run should resume");
  require(!service.resume_run({}, { run_id, revision, id }), "duplicate resume accepted");
  for (int attempt = 0; attempt != 100; ++attempt) {
    auto current = service.get_run({}, { .run_id = run_id });
    if (current.value_if() &&
        current.value_if()->status == wuwe::agent::runtime::agent_run_status::completed) {
      require(provider->calls == 1, "tool must run exactly once");
      int claims = 0;
      std::string hint;
      std::uint64_t cursor = 0;
      for (;;) {
        auto page = service.list_events({}, { run_id, cursor, 2 });
        require(page && page.value_if()->events.size() <= 2, "invalid event page");
        for (const auto& event : page.value_if()->events) {
          require(event.sequence == ++cursor && !event.data.contains("continuation_token"),
            "invalid event replay");
          require(event.data.dump().find("Stale") == std::string::npos, "Tool hint leaked");
          if (event.type == "assistant_message") hint = event.data.value("promptSuggestion", "");
          if (event.type == "run_resumed" || event.type == "run_resume_reclaimed")
            ++claims;
        }
        if (!page.value_if()->has_more)
          break;
      }
      require(hint == "Inspect details", "Final suggestion lost after approval");
      require(claims == 1, "continuation claimed more than once");
      require(current.value_if()->result.at("content") == "approved result",
        "resumed run should persist the final result");
      return;
    }
    if (attempt == 99 && current.value_if())
      std::cerr << "resume status=" << static_cast<int>(current.value_if()->status)
                << " error=" << current.value_if()->error << '\n';
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  throw std::runtime_error("approved run did not complete");
}

void approvals_do_not_reset_tool_windows() {
  struct model final : wuwe::llm_client {
    int requests = 0;
    wuwe::llm_response complete(const wuwe::llm_request& request) override {
      ++requests;
      if (request.tools.empty()) return {.content = "final from evidence"};
      return {.tool_calls = {{.id = "call-" + std::to_string(requests), .name = "dangerous", .arguments_json = "{}"}}};
    }
  };
  using namespace wuwe;
  namespace ar = wuwe::agent::runtime;
  auto client = std::make_shared<model>();
  auto tools = std::make_shared<composite_tool_provider>();
  auto provider = std::make_shared<test_tool_provider>();
  tools->add(provider);
  auto store = std::make_shared<ar::in_memory_agent_run_store>();
  wuwe::runtime::agent_host_service service(client, tools, std::make_shared<manual_approval>(), 1, store, {}, 2);
  agent::host::create_run_request request;
  request.input = {{"prompt", "bounded tools"}};
  const auto submitted = service.create_run({}, request);
  require(bool(submitted), "Cannot start bounded approval fixture");
  const auto id = submitted.value_if()->run_id;
  for (int round = 0; round <= 2; ++round) {
    agent::host::run_view view;
    for (int attempt = 0; attempt < 200; ++attempt) {
      auto current = service.get_run({}, {id});
      require(bool(current), "Cannot inspect bounded approval fixture");
      view = *current.value_if();
      // An in-flight resume still exposes the previous, already claimed approval.
      if (view.status == ar::agent_run_status::waiting_for_approval || ar::terminal(view.status)) break;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (round == 2) {
      require(view.status == ar::agent_run_status::completed && provider->calls == 2 &&
        client->requests == 4 && view.result.at("content") == "final from evidence",
        "Resume reset the tool budget or the excess tool ran");
      break;
    }
    require(view.status == ar::agent_run_status::waiting_for_approval && view.approval &&
      provider->calls == round, "Missing per-call review");
    const auto token = view.approval->approval_id;
    const auto allow = service.resolve_approval({}, {id, view.revision, token, ar::approval_resolution::approved});
    require(allow && service.resume_run({}, {id, allow.value_if()->revision, token}), "Could not resume review");
  }
}

void domain_write_failure_stays_visible() {
  namespace ar = wuwe::agent::runtime;
  using host = wuwe::runtime::agent_host_service;
  struct failing_store final : ar::agent_run_store {
    ar::in_memory_agent_run_store store;
    ar::run_store_write_result create(ar::agent_run_record record, ar::agent_run_event event) override {
      return store.create(std::move(record), std::move(event));
    }
    std::optional<ar::agent_run_record> load(const std::string& id) const override {
      return store.load(id);
    }
    ar::run_store_write_result update(std::uint64_t revision, ar::agent_run_record record,
      ar::agent_run_event event) override {
      if (ar::terminal(record.status)) return {ar::run_store_write_status::conflict};
      return store.update(revision, std::move(record), std::move(event));
    }
    std::vector<ar::agent_run_event> list_events(const std::string& id, std::uint64_t after) const override {
      return store.list_events(id, after);
    }
  };
  host service([](const auto&, auto, const auto&) {
    return host::execution_result{ar::agent_run_status::completed, "not persisted"};
  }, std::make_shared<failing_store>());
  wuwe::agent::host::create_run_request request;
  request.context.run_id = "write_failure";
  request.input = {{"prompt", "hello"}};
  require(static_cast<bool>(service.create_run({}, request)), "domain scheduling failed");
  for (int i = 0; i < 500 && service.get_run({}, {"write_failure"}); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  require(!service.list_events({}, {"write_failure"}) && !service.get_run({}, {"write_failure"}),
    "terminal write failure lost after worker cleanup");
}

void peer_resumes_without_owner_polling(const std::shared_ptr<wuwe::agent::runtime::agent_run_store>& store,
    const std::shared_ptr<wuwe::agent::runtime::agent_run_store>& peer_store) {
  namespace ar = wuwe::agent::runtime;
  using host = wuwe::runtime::agent_host_service;
  using status = ar::agent_run_status;
  using namespace std::chrono_literals;
  auto tools = wuwe::compose_tool_providers(std::make_shared<test_tool_provider>());
  auto approvals = std::make_shared<manual_approval>();
  auto resumed = std::make_shared<fake_client>();
  host first(std::make_shared<approval_client>(), tools, approvals, 4, store);
  host peer(resumed, tools, approvals, 4, peer_store);
  wuwe::agent::host::create_run_request request;
  request.context.run_id = "handoff";
  request.input = {{"prompt", "use the tool"}};
  require(static_cast<bool>(first.create_run({}, request)), "handoff run not created");
  // Only read the store: polling first would reap its future and mask a retained lease.
  auto waiting = store->load("handoff");
  for (int i = 0; i < 300 && waiting && !waiting->suspension; ++i) {
    std::this_thread::sleep_for(5ms);
    waiting = store->load("handoff");
  }
  require(waiting && waiting->suspension, "handoff did not suspend");
  const auto token = waiting->suspension->approval_id;
  const auto approved = peer.resolve_approval({},
    {"handoff", waiting->revision, token, ar::approval_resolution::approved});
  require(static_cast<bool>(approved), "peer could not resolve approval");
  for (int i = 0; i < 300; ++i) {
    const auto claim = peer.resume_run({}, {"handoff", approved.value_if()->revision, token});
    if (claim) break;
    require(claim.error_if()->code == wuwe::agent::host::host_error_code::unavailable,
      "unexpected peer resume error");
    std::this_thread::sleep_for(5ms);
  }
  require(resumed->wait_started(), "peer resume required polling the original Host");
  const auto revision = store->load("handoff")->revision;
  const auto stale = first.cancel_run({}, {"handoff", revision});
  const auto stopped = peer.cancel_run({}, {"handoff", revision});
  resumed->release();
  require(!stale && stale.error_if()->code == wuwe::agent::host::host_error_code::unavailable &&
    stopped && stopped.value_if()->status == status::cancelled, "old future retained control after handoff");
}

void domain_execution_has_one_owner() {
  namespace ar = wuwe::agent::runtime;
  using host = wuwe::runtime::agent_host_service;
  using state = ar::agent_run_status;
  QTemporaryDir temp;
  require(temp.isValid(), "Missing domain run directory");
  const auto db = QFileInfo(temp.filePath("domain.sqlite")).filesystemFilePath();
  std::atomic_int calls {};
  std::binary_semaphore stop_seen{0};
  host::executor execute = [&](const auto& job, std::stop_token stop, const host::event_sink& send) {
    ++calls;
    send("model_content_delta", {{"text", "preview"}});
    if (job.context.run_id == "cancel") {
      std::binary_semaphore wake{0};
      std::stop_callback notify(stop, [&] { wake.release(); });
      if (wake.try_acquire_for(std::chrono::seconds(5))) stop_seen.release();
    }
    if (job.context.run_id == "error") throw std::runtime_error("private details");
    return host::execution_result{state::completed, "final"};
  };
  {
    host service(execute, std::make_shared<ar::sqlite_agent_run_store>(db));
    for (const auto& id : {"ok", "error", "cancel"}) {
      wuwe::agent::host::create_run_request request;
      request.context.run_id = id;
      request.input = {{"prompt", "hello"}};
      const auto run = service.create_run({}, request);
      require(run && !service.create_run({}, request), "duplicate domain submission");
      if (request.context.run_id == "cancel") {
        const auto revision = run.value_if()->revision;
        host peer(execute, std::make_shared<ar::sqlite_agent_run_store>(db));
        const auto live = peer.get_run({}, {id});
        require(live && live.value_if()->status == state::running, "peer mistook a live worker for a restart");
        const auto denied = peer.cancel_run({}, {id, revision});
        require(!denied && denied.error_if()->code == wuwe::agent::host::host_error_code::unavailable,
          "peer reported cancellation without the executor's stop source");
        require(!service.cancel_run({}, {id, revision - 1}) && service.cancel_run({}, {id, revision}),
          "domain cancellation revision");
        require(stop_seen.try_acquire_for(std::chrono::seconds(3)),
          "owner Stop did not reach the executor before Host destruction");
      }
      for (int i = 0; i < 500; ++i) {
        const auto page = service.list_events({}, {id});
        require(page && !page.value_if()->events.empty(), "missing domain events");
        if (ar::terminal(page.value_if()->events.back().status)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      }
    }
  }
  host reopened(execute, std::make_shared<ar::sqlite_agent_run_store>(db));
  const auto ok = reopened.get_run({}, {"ok"});
  const auto failure = reopened.get_run({}, {"error"});
  const auto cancelled = reopened.get_run({}, {"cancel"});
  require(ok && ok.value_if()->result.at("content") == "final" && failure &&
    failure.value_if()->status == state::failed && failure.value_if()->error == "Domain execution failed"
    && cancelled && cancelled.value_if()->status == state::cancelled && calls == 3,
    "domain terminal state, cancellation or replay");
}

void completed_journals_are_bounded() {
  namespace ar = wuwe::agent::runtime;
  using host = wuwe::runtime::agent_host_service;
  host service([](const auto&, std::stop_token, const host::event_sink& send) {
    send("preview_only", {});
    return host::execution_result{ar::agent_run_status::completed, "final"};
  }, std::make_shared<ar::in_memory_agent_run_store>());
  for (int i = 0; i < 40; ++i) {
    wuwe::agent::host::create_run_request request;
    const auto id = "bounded-" + std::to_string(i);
    request.context.run_id = id;
    request.input = {{"prompt", "test"}};
    require(bool(service.create_run({}, request)), "start cache fixture");
    for (int n = 0; n < 1000; ++n) {
      const auto run = service.get_run({}, {id});
      require(bool(run), "missing cached run");
      if (ar::terminal(run.value_if()->status)) break;
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    // Even IDs (except the partially consumed first run) have status-only consumers.
    if (i > 0 && i % 2 == 0) continue;
    const auto page = service.list_events({}, {id, 0, i == 0 ? 1u : 100u});
    require(page && page.value_if()->has_more == (i == 0), "unexpected cache page");
  }
  for (int i : {0, 1, 2, 38, 39}) {
    const auto after = i == 0 ? 1u : 0u;
    const auto page = service.list_events({}, {"bounded-" + std::to_string(i), after});
    require(page && !page.value_if()->events.empty(), "lost durable events");
    bool preview = false, answer = false;
    std::uint64_t cursor = after;
    for (const auto& event : page.value_if()->events) {
      require(event.sequence == ++cursor, "broken cursor after eviction");
      preview |= event.type == "preview_only";
      answer |= event.type == "assistant_message";
    }
    require(answer && preview == (i == 0 || i >= 38), "unread page evicted or old journal retained");
  }
}

void interrupted_worker_is_not_replayed() {
  namespace ar = wuwe::agent::runtime;
  QTemporaryDir temp;
  require(temp.isValid(), "Missing temporary run directory");
  const auto db = QFileInfo(temp.filePath("runs.sqlite")).filesystemFilePath();
  {
    ar::agent_run_runtime runtime(std::make_shared<ar::sqlite_agent_run_store>(db));
    const auto run = runtime.start({ .run_id = "interrupted" });
    const auto started =
      runtime.transition(run.id, run.revision, ar::agent_run_status::running, "run_started");
    require(static_cast<bool>(started), "Run did not start");
    const auto admission = runtime.admit_tool_result(run.id,
      started.revision,
      { .tool_call_id = "call-1",
        .idempotency_key = "interrupted:call-1",
        .tool_name = "dangerous",
        .outcome = { .content = "already done" } });
    require(static_cast<bool>(admission), "Tool result not admitted");
  }
  auto provider = std::make_shared<test_tool_provider>();
  auto store = std::make_shared<ar::sqlite_agent_run_store>(db);
  wuwe::runtime::agent_host_service host(
    std::make_shared<approval_client>(), wuwe::compose_tool_providers(provider), nullptr, 4, store);
  auto result = host.get_run({}, { "interrupted" });
  require(result && result.value_if()->status == ar::agent_run_status::cancelled &&
            store->load("interrupted")->admitted_tool_results.size() == 1 && provider->calls == 0,
    "Interrupted tool was replayed or its result was lost");
}

} // namespace

int main() {
  try {
    completed_journals_are_bounded();
    domain_execution_has_one_owner();
    namespace ar = wuwe::agent::runtime;
    auto memory = std::make_shared<ar::in_memory_agent_run_store>();
    peer_resumes_without_owner_polling(memory, memory);
    QTemporaryDir temp;
    require(temp.isValid(), "Missing handoff directory");
    const auto db = QFileInfo(temp.filePath("handoff.sqlite")).filesystemFilePath();
    peer_resumes_without_owner_polling(std::make_shared<ar::sqlite_agent_run_store>(db),
      std::make_shared<ar::sqlite_agent_run_store>(db));
    domain_write_failure_stays_visible();
    interrupted_worker_is_not_replayed();
    suggestions_are_run_local_and_transient();
    host_service_runs_a_durable_agent();
    host_service_cancels_pending_run();
    approvals_do_not_reset_tool_windows();
    host_service_requires_and_resumes_approval(true);
    host_service_requires_and_resumes_approval(false);
    return 0;
  }
  catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
