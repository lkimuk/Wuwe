#include "runtime_backend.hpp"
#include "runtime_skill_package.hpp"
#include "prompt_suggestion.hpp"

#include <stdexcept>
#include <utility>
#include <wuwe/agent/runtime/run_runtime.hpp>
#include <wuwe/common/sha256.hpp>

namespace wuwe::runtime {

namespace {

std::string next_id(std::string_view prefix) {
  return agent::runtime::agent_run_runtime::make_identifier(std::string(prefix));
}

// Build the deterministic key before crossing the Host boundary. Only local
// validation failures are definite rejections; a thrown Host call is ambiguous.
std::optional<agent::host::host_call_context> interaction_call(
  const std::string& prefix, const auto& payload) {
  try {
    return agent::host::host_call_context { .request_id = next_id("request"),
      .idempotency_key = prefix + ":" + common::sha256_hex(nlohmann::json(payload).dump()) };
  }
  catch (const std::invalid_argument&) {
    return std::nullopt;
  }
}

run_snapshot failure(std::string message) {
  return { {}, {}, "failed", std::move(message), 0, 0, false, {} };
}

run_snapshot submission_snapshot(
  const agent::host::run_submission& submission, std::string conversation_id) {
  return {
    submission.run_id,
    std::move(conversation_id),
    agent::runtime::to_string(submission.status),
    {},
    submission.revision,
    0,
    false,
    {},
  };
}

} // namespace

host_backend::host_backend(std::shared_ptr<agent::host::agent_host_service> service,
  agent::core::agent_execution_context context, context_profile profile)
    : service_(std::move(service)), context_(std::move(context)), profile_(std::move(profile)) {
  if (!service_)
    throw std::invalid_argument("host_backend requires an Agent Host service");
}

void host_backend::submit(run_request request, run_callback callback) {
  if (!callback)
    return;
  auto context = context_;
  context.run_id = request.run_id.empty() ? next_id("run") : request.run_id;
  context.request_id = next_id("request");
  context.conversation_id = std::move(request.conversation_id);
  // Snapshot trusted desktop policy in the durable context, not in the model
  // prompt or tool arguments. Resume uses the original run's context.
  if (!context.workspace_id.empty() && request.permission_mode)
    context.metadata[workspace_mode_key] = *request.permission_mode == workspace_mode::automatic ? auto_commands_mode : "manual";
  if (!request.skill_snapshots.empty())
    context.metadata[skills::binding_key] = nlohmann::json(request.skill_snapshots).dump();
  if (!request.skill_catalog.empty())
    context.metadata[skills::catalog_key] = nlohmann::json(request.skill_catalog).dump();
  const auto conversation_id = context.conversation_id;
  agent::host::create_run_request host_request {
    .context = std::move(context),
    .input = { { "prompt", std::move(request.prompt) }, { "history", std::move(request.history) } },
  };
  if (request.context_window) {
    host_request.input["contextWindow"] = request.context_window;
    if (request.output_reserve) host_request.input["outputReserve"] = request.output_reserve;
  }
  set_prompt_suggestions(host_request, request.prompt_suggestions);
  // Binary values only cross the in-process desktop Host boundary.
  for (auto& bytes : request.png_images)
    host_request.input["pngImages"].push_back(nlohmann::json::binary(std::move(bytes)));
  const auto result = service_->create_run(
    { .request_id = host_request.context.request_id, .idempotency_key = next_id("submit") },
    host_request);
  if (!result) {
    callback(failure(result.error_if()->message));
    return;
  }
  // Even a synchronous completion must drain its journal before closing the turn.
  auto snapshot = submission_snapshot(*result.value_if(), conversation_id);
  snapshot.status = "running";
  callback(std::move(snapshot));
}

void host_backend::poll(
  const std::string& run_id, std::uint64_t after_sequence, run_callback callback) {
  if (!callback)
    return;
  const auto run = service_->get_run({ .request_id = next_id("request") }, { .run_id = run_id });
  if (!run) {
    // A failed read is not evidence that execution failed. Only an absent run
    // (e.g. a crash before create_run) has no durable state to reconnect to.
    auto snapshot = failure(run.error_if()->message);
    snapshot.preserve_run = run.error_if()->code != agent::host::host_error_code::not_found;
    callback(std::move(snapshot));
    return;
  }
  const auto events = service_->list_events(
    { .request_id = next_id("request") }, { .run_id = run_id, .after_sequence = after_sequence });
  if (!events) {
    const auto& view = *run.value_if();
    callback({ .run_id = run_id, .status = agent::runtime::to_string(view.status),
      .error = events.error_if()->message, .revision = view.revision, .preserve_run = true });
    return;
  }
  const auto& view = *run.value_if();
  const auto& page = *events.value_if();
  run_snapshot snapshot {
    .run_id = view.run_id,
    .conversation_id = view.context.conversation_id,
    .status = agent::runtime::to_string(view.status),
    .error = view.error,
    .revision = view.revision,
    .next_sequence = page.next_sequence,
    .has_more = page.has_more,
  };
  snapshot.events = page.events;
  auto copy_state = [&](const auto& current) {
    snapshot.interaction = current.interaction;
    snapshot.interactions = current.interactions;
    snapshot.inputs = current.inputs;
    snapshot.feedback = current.feedback;
    snapshot.approval = current.status == agent::runtime::agent_run_status::waiting_for_approval
      ? current.approval : std::nullopt;
  };
  copy_state(view);
  // A completion may have landed between get_run and list_events. Drain
  // the final page before publishing a terminal snapshot to the controller.
  if (!page.has_more && !page.events.empty() &&
      agent::runtime::terminal(page.events.back().status) &&
      !agent::runtime::terminal(view.status)) {
    const auto final = service_->get_run({ .request_id = next_id("request") }, { run_id });
    if (final) {
      snapshot.status = agent::runtime::to_string(final.value_if()->status);
      snapshot.error = final.value_if()->error;
      snapshot.revision = final.value_if()->revision;
      copy_state(*final.value_if());
    }
  }
  callback(std::move(snapshot));
}

agent::host::host_result<agent::host::input_receipt> host_backend::submitInput(
  const agent::host::steer_run_request& request) {
  return service_->steer_run(
    { .request_id = next_id("request"), .idempotency_key = request.input.id }, request);
}

agent::host::host_result<agent::host::run_submission> host_backend::submitResponse(
  const agent::host::respond_interaction_request& request) {
  const auto call = interaction_call(request.interaction_id, request.response);
  if (!call)
    return agent::host::host_result<agent::host::run_submission>::failure(
      { .code = agent::host::host_error_code::invalid_request,
        .message = "Invalid interaction response" });
  return service_->respond_interaction(*call, request);
}

agent::host::host_result<agent::host::run_submission> host_backend::submitFeedback(
  const agent::host::submit_feedback_request& request) {
  const auto call = interaction_call(std::to_string(request.expected_revision), request.feedback);
  if (!call)
    return agent::host::host_result<agent::host::run_submission>::failure(
      { .code = agent::host::host_error_code::invalid_request, .message = "Invalid feedback" });
  return service_->submit_feedback(*call, request);
}

std::optional<feedback_state> host_backend::readFeedback(
  const std::string& run, const std::string& conversation) {
  const auto result = service_->get_run({ .request_id = next_id("request") }, { run });
  const auto* view = result.value_if();
  if (!view || !view->revision || view->run_id != run || conversation.empty() ||
      view->context.conversation_id != conversation ||
      view->status != agent::runtime::agent_run_status::completed)
    return {};
  return feedback_state { view->revision, view->feedback };
}

void host_backend::decide(const std::string& id, std::uint64_t revision,
  const agent::host::approval_view& approval, bool allow, run_callback callback) {
  using resolution = agent::runtime::approval_resolution;
  if (approval.resolution == resolution::pending) {
    const auto decision = service_->resolve_approval(
      { .request_id = next_id("request"), .idempotency_key = next_id("decision") },
      { id, revision, approval.approval_id, allow ? resolution::approved : resolution::denied });
    if (!decision) {
      callback(
        { .run_id = id, .status = "running", .error = "Decision not applied. Refreshing run." });
      return;
    }
    revision = decision.value_if()->revision;
  }
  if (allow) {
    const auto resumed = service_->resume_run(
      { .request_id = next_id("request"), .idempotency_key = next_id("resume") },
      { id, revision, approval.approval_id });
    if (!resumed) {
      callback({ .run_id = id, .status = "running", .error = resumed.error_if()->message == "Cannot verify pinned skill"
        ? "Cannot verify pinned skill" : "Could not resume. Refreshing run." });
      return;
    }
  }
  callback({ .run_id = id, .status = "running", .revision = revision });
}

void host_backend::cancel(
  const std::string& run_id, std::uint64_t expected_revision, run_callback callback) {
  if (!callback)
    return;
  // A tool can advance the revision between the last UI poll and Stop. Keep
  // the intent on this worker, but never replay an ambiguous failed write.
  constexpr int max_attempts = 3;
  for (int attempt = 0; attempt < max_attempts; ++attempt) {
    const auto result = service_->cancel_run(
      { .request_id = next_id("request"), .idempotency_key = next_id("cancel") },
      { run_id, expected_revision, "cancelled by desktop operator" });
    if (result) {
      auto snapshot = submission_snapshot(*result.value_if(), {});
      snapshot.drain_events = true;
      callback(std::move(snapshot));
      return;
    }
    if (result.error_if()->code != agent::host::host_error_code::conflict)
      break;
    const auto current = service_->get_run({ .request_id = next_id("request") }, { run_id });
    if (!current || current.value_if()->run_id != run_id)
      break;
    const auto& view = *current.value_if();
    if (agent::runtime::terminal(view.status)) {
      // Completion won. Drain the journal instead of overwriting the result.
      callback({ .run_id = run_id, .status = agent::runtime::to_string(view.status),
        .revision = view.revision, .drain_events = true });
      return;
    }
    if (view.revision <= expected_revision)
      break;
    expected_revision = view.revision;
  }
  callback({ .run_id = run_id, .status = "running", .error = "Cancellation not confirmed" });
}

void unavailable_backend::submit(run_request, run_callback callback) {
  if (callback)
    callback(failure("Check WUWE_RUNTIME_PROVIDER, WUWE_RUNTIME_MODEL and provider credentials."));
}

void unavailable_backend::poll(const std::string&, std::uint64_t, run_callback callback) {
  if (callback)
    callback({ .status = "offline",
      .error = "Restore the original provider configuration to recover this run.",
      .preserve_run = true });
}

void unavailable_backend::cancel(const std::string& run_id, std::uint64_t, run_callback callback) {
  if (callback)
    callback({ run_id, {}, "cancelled", {}, 0, 0, false, {} });
}

} // namespace wuwe::runtime
