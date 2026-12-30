#ifndef WUWE_RUNTIME_BACKEND_HPP
#define WUWE_RUNTIME_BACKEND_HPP

#include "workspace_permissions.hpp"
#include <wuwe/agent/llm/llm_model_discovery.h>
#include <wuwe/agent/core/execution_context.hpp>
#include <wuwe/agent/host/host_service.hpp>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace wuwe { class llm_client; }
namespace wuwe::runtime {

// Desktop-only context management is opt-in for embedded Host adapters.
struct context_profile {
  std::shared_ptr<llm_client> client;
  std::string settings_file;
  std::string model_key;
  llm_model_window window;
};

struct run_request {
  std::string prompt;
  std::string conversation_id;
  std::string run_id;
  nlohmann::json history = nlohmann::json::array();
  std::vector<std::vector<std::uint8_t>> png_images;
  bool prompt_suggestions = false;
  std::optional<workspace_mode> permission_mode;
  // Opaque keys from the desktop skill manager, never model-generated commands.
  std::vector<std::string> skill_snapshots;
  int context_window {}; // Snapshot of the detected or manually selected budget.
  int output_reserve {};
  std::map<std::string, std::string> skill_catalog; // command -> immutable snapshot key
};

struct run_snapshot {
  std::string run_id;
  std::string conversation_id;
  std::string status;
  std::string error;
  std::uint64_t revision { 0 };
  std::uint64_t next_sequence { 0 };
  bool has_more { false };
  std::vector<agent::host::host_event> events;
  std::optional<agent::host::approval_view> approval;
  bool preserve_run { false };
  bool drain_events { false };
  std::optional<agent::runtime::interaction_request> interaction;
  std::vector<agent::runtime::interaction_exchange> interactions;
  std::optional<agent::runtime::run_input_log> inputs;
  std::optional<agent::runtime::human_feedback> feedback;
};

using run_callback = std::function<void(run_snapshot)>;

struct feedback_state {
  std::uint64_t revision {};
  std::optional<agent::runtime::human_feedback> value;
};

class backend {
public:
  virtual ~backend() = default;
  virtual context_profile contextProfile() const { return {}; }
  virtual std::string identity() const {
    return {};
  }
  virtual void decide(const std::string&, std::uint64_t, const agent::host::approval_view&, bool,
    run_callback callback) {
    callback({ .status = "failed", .error = "Approval unavailable", .preserve_run = true });
  }
  // Capability checks must not block. Mutations run on a controller worker.
  virtual bool supportsSteering() const noexcept { return false; }
  virtual bool supportsFeedback() const noexcept { return false; }
  // Synchronous Host receipts, not snapshots. Only poll() can confirm dispatch
  // or replace a pending form. Read the current rating with readFeedback().
  [[nodiscard]] virtual agent::host::host_result<agent::host::input_receipt> submitInput(
    const agent::host::steer_run_request&) {
    return agent::host::host_result<agent::host::input_receipt>::failure(
      { .code = agent::host::host_error_code::unavailable, .message = "Steering unavailable" });
  }
  [[nodiscard]] virtual agent::host::host_result<agent::host::run_submission> submitResponse(
    const agent::host::respond_interaction_request&) {
    return agent::host::host_result<agent::host::run_submission>::failure(
      { .code = agent::host::host_error_code::unavailable, .message = "Interaction unavailable" });
  }
  [[nodiscard]] virtual agent::host::host_result<agent::host::run_submission> submitFeedback(
    const agent::host::submit_feedback_request&) {
    return agent::host::host_result<agent::host::run_submission>::failure(
      { .code = agent::host::host_error_code::unavailable, .message = "Feedback unavailable" });
  }
  // A missing result is a read failure; a present state may have no rating yet.
  virtual std::optional<feedback_state> readFeedback(const std::string&, const std::string&) {
    return {};
  }
  virtual void submit(run_request request, run_callback callback) = 0;
  virtual void poll(
    const std::string& run_id, std::uint64_t after_sequence, run_callback callback) = 0;
  virtual void cancel(
    const std::string& run_id, std::uint64_t expected_revision, run_callback callback) = 0;
};

// Adapter for an application-owned Wuwe Agent Host service. The service remains
// responsible for provider configuration, durable storage, policy, and execution.
class host_backend final : public backend {
public:
  host_backend(std::shared_ptr<agent::host::agent_host_service> service,
    agent::core::agent_execution_context context, context_profile profile = {});

  context_profile contextProfile() const override { return profile_; }
  std::string identity() const override {
    return context_.agent_id;
  }
  bool supportsSteering() const noexcept override { return service_->supports_steering(); }
  bool supportsFeedback() const noexcept override { return service_->supports_feedback(); }
  [[nodiscard]] agent::host::host_result<agent::host::input_receipt> submitInput(
    const agent::host::steer_run_request& request) override;
  [[nodiscard]] agent::host::host_result<agent::host::run_submission> submitResponse(
    const agent::host::respond_interaction_request& request) override;
  [[nodiscard]] agent::host::host_result<agent::host::run_submission> submitFeedback(
    const agent::host::submit_feedback_request& request) override;
  std::optional<feedback_state> readFeedback(
    const std::string& run, const std::string& conversation) override;
  void submit(run_request request, run_callback callback) override;
  void decide(const std::string& id, std::uint64_t revision,
    const agent::host::approval_view& approval, bool allow, run_callback callback) override;
  void poll(
    const std::string& run_id, std::uint64_t after_sequence, run_callback callback) override;
  void cancel(
    const std::string& run_id, std::uint64_t expected_revision, run_callback callback) override;

private:
  std::shared_ptr<agent::host::agent_host_service> service_;
  agent::core::agent_execution_context context_;
  context_profile profile_;
};

// Used only when the application has not configured a host service. It fails
// closed instead of pretending that an Agent is available.
class unavailable_backend final : public backend {
public:
  void submit(run_request, run_callback callback) override;
  void poll(const std::string&, std::uint64_t, run_callback callback) override;
  void cancel(
    const std::string& run_id, std::uint64_t expected_revision, run_callback callback) override;
};

} // namespace wuwe::runtime

#endif // WUWE_RUNTIME_BACKEND_HPP
