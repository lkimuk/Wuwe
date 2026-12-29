#ifndef WUWE_RUNTIME_BACKEND_HPP
#define WUWE_RUNTIME_BACKEND_HPP

#include "workspace_permissions.hpp"
#include <wuwe/agent/core/execution_context.hpp>
#include <wuwe/agent/host/host_service.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace wuwe::runtime {

struct run_request {
  std::string prompt;
  std::string conversation_id;
  std::string run_id;
  nlohmann::json history = nlohmann::json::array();
  std::vector<std::vector<std::uint8_t>> png_images;
  bool prompt_suggestions = false;
  std::optional<workspace_mode> permission_mode;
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
};

using run_callback = std::function<void(run_snapshot)>;

class backend {
public:
  virtual ~backend() = default;
  virtual std::string identity() const {
    return {};
  }
  virtual void decide(const std::string&, std::uint64_t, const agent::host::approval_view&, bool,
    run_callback callback) {
    callback({ .status = "failed", .error = "Approval unavailable", .preserve_run = true });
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
    agent::core::agent_execution_context context);

  std::string identity() const override {
    return context_.agent_id;
  }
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
