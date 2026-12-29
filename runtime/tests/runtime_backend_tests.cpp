#include "runtime_backend.hpp"

#include <QCoreApplication>

#include <memory>
#include <stdexcept>

namespace {

namespace host = wuwe::agent::host;
namespace runtime = wuwe::agent::runtime;

class recording_service final : public host::agent_host_service {
public:
  bool fail_read {}, fail_events {}, cancelled {}, complete_on_conflict {}, unavailable {};
  int conflicts {};
  int create_calls {};
  int get_calls {};
  int cancel_calls {};
  int event_calls {};
  std::string created_run_id { "run-host-1" };
  std::uint64_t revision { 3 };

  host::host_result<host::run_submission> create_run(
    const host::host_call_context&, const host::create_run_request& request) override {
    ++create_calls;
    return host::host_result<host::run_submission>::success({
      .run_id = created_run_id,
      .revision = revision,
      .status = runtime::agent_run_status::running,
    });
  }

  host::host_result<host::run_view> get_run(
    const host::host_call_context&, const host::get_run_request& request) override {
    ++get_calls;
    if (fail_read) return host::host_result<host::run_view>::failure({.code = host::host_error_code::unavailable});
    host::run_view view {
      .run_id = request.run_id,
      .revision = revision,
      .status = runtime::agent_run_status::running,
    };
    if (cancelled) view.status = runtime::agent_run_status::cancelled;
    else if (complete_on_conflict && cancel_calls) view.status = runtime::agent_run_status::completed;
    view.context.conversation_id = "conversation-host";
    return host::host_result<host::run_view>::success(std::move(view));
  }

  host::host_result<host::run_submission> cancel_run(
    const host::host_call_context&, const host::cancel_run_request& request) override {
    ++cancel_calls;
    if (unavailable)
      return host::host_result<host::run_submission>::failure({.code = host::host_error_code::unavailable});
    if (cancel_calls <= conflicts) ++revision;
    if (request.expected_revision != revision)
      return host::host_result<host::run_submission>::failure({.code = host::host_error_code::conflict});
    cancelled = true;
    return host::host_result<host::run_submission>::success({
      .run_id = request.run_id,
      .revision = ++revision,
      .status = runtime::agent_run_status::cancelled,
    });
  }

  host::host_result<host::run_submission> resolve_approval(
    const host::host_call_context&, const host::resolve_approval_request&) override {
    return host::host_result<host::run_submission>::failure({
      .code = host::host_error_code::unavailable,
      .message = "not used",
    });
  }

  host::host_result<host::run_submission> resume_run(
    const host::host_call_context&, const host::resume_run_request&) override {
    return host::host_result<host::run_submission>::failure({
      .code = host::host_error_code::unavailable,
      .message = "not used",
    });
  }

  host::host_result<host::event_page> list_events(
    const host::host_call_context&, const host::list_events_request& request) override {
    ++event_calls;
    if (fail_events) return host::host_result<host::event_page>::failure({.code = host::host_error_code::internal});
    return host::host_result<host::event_page>::success({
      .events = {
        { .run_id = request.run_id, .sequence = request.after_sequence + 1,
          .type = "assistant_message", .status = runtime::agent_run_status::running,
          .data = { { "content", "host event" } } },
      },
      .next_sequence = request.after_sequence + 1,
      .has_more = false,
    });
  }
};

void require(bool condition, const char* message) {
  if (!condition)
    throw std::runtime_error(message);
}

void cancellation_retries_only_revision_conflicts() {
  const auto service = std::make_shared<recording_service>();
  wuwe::runtime::host_backend backend(service, {});
  auto stop = [&] {
    service->cancel_calls = service->get_calls = 0;
    service->cancelled = false;
    int callbacks = 0;
    wuwe::runtime::run_snapshot snapshot;
    backend.cancel("run", service->revision, [&](auto value) {
      ++callbacks;
      snapshot = std::move(value);
    });
    require(callbacks == 1, "Stop must deliver exactly one response");
    return snapshot;
  };
  service->conflicts = 2;
  auto result = stop();
  require(service->cancel_calls == 3 && service->get_calls == 2 && result.status == "cancelled" &&
    result.drain_events && result.revision == service->revision, "Stop lost a refreshed revision");
  service->conflicts = 10;
  result = stop();
  require(service->cancel_calls == 3 && !result.error.empty() && !service->cancelled,
    "unbounded retry or false cancellation");
  service->complete_on_conflict = true;
  result = stop();
  require(service->cancel_calls == 1 && result.status == "completed" && result.drain_events && !service->cancelled,
    "Stop overwrote concurrent completion");
  service->complete_on_conflict = false;
  service->fail_read = true;
  result = stop();
  require(service->cancel_calls == 1 && !result.error.empty(), "retried after failed refresh");
  service->unavailable = true;
  result = stop();
  require(service->cancel_calls == 1 && !service->get_calls && !result.error.empty(),
    "retried a non-conflict error");
}

void host_backend_uses_typed_host_contract() {
  auto service = std::make_shared<recording_service>();
  wuwe::agent::core::agent_execution_context context {
    .application_id = "wuwe-runtime",
  };
  wuwe::runtime::host_backend backend(service, context);

  wuwe::runtime::run_snapshot submitted;
  backend.submit({ .prompt = "hello", .conversation_id = "conversation-1" },
    [&](wuwe::runtime::run_snapshot value) { submitted = std::move(value); });
  require(service->create_calls == 1 && submitted.run_id == "run-host-1" &&
            submitted.status == "running" && submitted.conversation_id == "conversation-1",
    "host backend should submit a typed create_run request");

  wuwe::runtime::run_snapshot polled;
  backend.poll(
    submitted.run_id, 4, [&](wuwe::runtime::run_snapshot value) { polled = std::move(value); });
  require(service->get_calls == 1 && service->event_calls == 1 && polled.next_sequence == 5 &&
            polled.events.size() == 1 && polled.events.front().data.at("content") == "host event",
    "host backend should combine run and event cursor state");

  wuwe::runtime::run_snapshot cancelled;
  backend.cancel(submitted.run_id, submitted.revision, [&](wuwe::runtime::run_snapshot value) {
    cancelled = std::move(value);
  });
  require(service->cancel_calls == 1 && cancelled.status == "cancelled" && cancelled.revision == 4,
    "host backend should pass optimistic revision cancellation");
  service->fail_events = true;
  backend.poll(submitted.run_id, 5, [&](auto value) { polled = std::move(value); });
  require(polled.preserve_run && polled.status == "cancelled", "event failure discarded Host outcome");
  service->fail_read = true;
  backend.poll(submitted.run_id, 5, [&](auto value) { polled = std::move(value); });
  require(polled.preserve_run, "transient run lookup marked execution failed");
}

} // namespace

int main() {
  try {
    int argc = 1;
    char name[] = "runtime-backend-tests";
    char* argv[] = { name, nullptr };
    QCoreApplication application(argc, argv);
    cancellation_retries_only_revision_conflicts();
    host_backend_uses_typed_host_contract();
    return 0;
  }
  catch (const std::exception& error) {
    qCritical("%s", error.what());
    return 1;
  }
}
