#ifndef WUWE_RUNTIME_AGENT_HOST_SERVICE_HPP
#define WUWE_RUNTIME_AGENT_HOST_SERVICE_HPP

#include <wuwe/agent/approval/approval_service.hpp>
#include <wuwe/agent/host/host_service.hpp>
#include <wuwe/agent/llm/llm_agent_runner.h>
#include <wuwe/agent/llm/llm_client.h>
#include <wuwe/agent/runtime/run_runtime.hpp>
#include <wuwe/agent/runtime/run_store.hpp>
#include <wuwe/agent/tools/tool.hpp>

#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <unordered_map>

namespace wuwe::runtime {

struct task_planning_options {
  bool enabled = false;
  std::size_t max_corrections = 8;
};

struct agent_host_options {
  std::size_t max_tool_rounds = 4;
  std::size_t max_tool_round_windows = 1;
  std::string analysis_model;
  std::string skill_directory;
  task_planning_options planning;
};

class agent_host_service final : public agent::host::agent_host_service {
public:
  // A single strict window by default. Only active plans can extend it;
  // explicit multi-window budgets include all plan updates.
  agent_host_service(agent_host_options options, std::shared_ptr<llm_client> client,
    std::shared_ptr<composite_tool_provider> tools = {},
    std::shared_ptr<agent::approval::approval_service> approvals = {},
    std::shared_ptr<agent::runtime::agent_run_store> store = {});
  // Source compatibility with the original positional constructor.
  explicit agent_host_service(std::shared_ptr<llm_client> client,
    std::shared_ptr<composite_tool_provider> tools = {},
    std::shared_ptr<agent::approval::approval_service> approvals = {},
    std::size_t max_tool_rounds = 4, std::shared_ptr<agent::runtime::agent_run_store> store = {},
    std::string analysis_model = {}, std::size_t max_tool_round_windows = 1,
    std::string skill_directory = {}, bool task_planning = false);
  // Domain executors own their policy and tools, not scheduling or durable state.
  // The sink is valid during this call only. Never publish private model state.
  using event_sink = std::function<void(std::string, nlohmann::json)>;
  struct execution_result {
    agent::runtime::agent_run_status status;
    std::string content;
    // Optional live-only hint for an opted-in run; not part of the durable result.
    std::optional<std::string> prompt_suggestion = std::nullopt;
  };
  using executor = std::function<execution_result(
    const agent::host::create_run_request&, std::stop_token, const event_sink&)>;
  agent_host_service(executor execute, std::shared_ptr<agent::runtime::agent_run_store> store);
  // Domain executors must explicitly opt in and pass this channel to exactly
  // one runner. Legacy executors reject steering rather than losing messages.
  using input_channel = std::shared_ptr<agent::runtime::run_input_channel>;
  using interactive_executor = std::function<execution_result(
    const agent::host::create_run_request&, std::stop_token, const event_sink&, input_channel)>;
  agent_host_service(interactive_executor execute, std::shared_ptr<agent::runtime::agent_run_store> store);
  ~agent_host_service() override;
  [[nodiscard]] bool supports_steering() const noexcept override { return interactive_; }
  [[nodiscard]] bool supports_feedback() const noexcept override { return true; }

  // Reconcile only the expected owner. A live worker or unavailable lease
  // leaves the record nonterminal; callers must keep unread inputs reserved.
  [[nodiscard]] static std::optional<agent::runtime::agent_run_record> recover_run(
    const std::shared_ptr<agent::runtime::agent_run_store>& store,
    const agent::core::agent_execution_context& expected);

  [[nodiscard]] agent::host::host_result<agent::host::run_submission> respond_interaction(
    const agent::host::host_call_context&, const agent::host::respond_interaction_request&) override;
  [[nodiscard]] agent::host::host_result<agent::host::run_submission> submit_feedback(
    const agent::host::host_call_context&, const agent::host::submit_feedback_request&) override;
  [[nodiscard]] agent::host::host_result<agent::host::input_receipt> steer_run(
    const agent::host::host_call_context&, const agent::host::steer_run_request&) override;

  [[nodiscard]] agent::host::host_result<agent::host::run_submission> create_run(
    const agent::host::host_call_context&, const agent::host::create_run_request&) override;
  [[nodiscard]] agent::host::host_result<agent::host::run_view> get_run(
    const agent::host::host_call_context&, const agent::host::get_run_request&) override;
  [[nodiscard]] agent::host::host_result<agent::host::run_submission> cancel_run(
    const agent::host::host_call_context&, const agent::host::cancel_run_request&) override;
  [[nodiscard]] agent::host::host_result<agent::host::run_submission> resolve_approval(
    const agent::host::host_call_context&, const agent::host::resolve_approval_request&) override;
  [[nodiscard]] agent::host::host_result<agent::host::run_submission> resume_run(
    const agent::host::host_call_context&, const agent::host::resume_run_request&) override;
  [[nodiscard]] agent::host::host_result<agent::host::event_page> list_events(
    const agent::host::host_call_context&, const agent::host::list_events_request&) override;

private:
  struct journal;
  struct pending_run {
    // A completed future may survive until the next poll, but owns no lease.
    std::weak_ptr<void> lease;
    std::future<void> future;
    std::stop_source stop;
  };

  // Caller holds mutex_ until the runner has started or claimed the run.
  agent::host::host_result<agent::host::run_submission> launch(
    agent::core::agent_execution_context context, llm_request request, std::uint64_t revision = 0,
    std::string token = {}, bool prompt_suggestions = false,
    std::optional<agent::host::respond_interaction_request> answer = std::nullopt,
    agent::runtime::interaction_retry retry = {});
  input_channel open_inputs(const std::string& id, const std::shared_ptr<journal>& log,
    agent::runtime::run_input_log existing = {});
  void reap();
  // Caller holds mutex_. Readers pin a journal until the terminal page is delivered.
  void cacheTerminal(const std::string& id);
  static constexpr std::size_t completed_limit = 32;
  std::deque<std::string> completed_;
  [[nodiscard]] agent::host::host_result<agent::host::run_submission> submission(
    const agent::runtime::agent_run_record&) const;
  [[nodiscard]] agent::host::host_result<agent::host::run_view> view(
    const agent::runtime::agent_run_record&) const;

  std::shared_ptr<llm_client> client_;
  std::shared_ptr<composite_tool_provider> tools_;
  std::shared_ptr<agent::approval::approval_service> approvals_;
  agent_host_options config_;
  interactive_executor execute_;
  bool interactive_ = true;
  std::shared_ptr<agent::runtime::agent_run_store> store_;
  std::shared_ptr<agent::runtime::agent_run_runtime> runtime_;
  mutable std::mutex mutex_;
  std::unordered_map<std::string, std::shared_ptr<journal>> journals_;
  std::unordered_map<std::string, pending_run> pending_;
};

} // namespace wuwe::runtime

#endif // WUWE_RUNTIME_AGENT_HOST_SERVICE_HPP
