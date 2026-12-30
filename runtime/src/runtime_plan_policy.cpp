#include "runtime_plan_policy.hpp"
#include "runtime_agent_host_service.hpp"

namespace wuwe::runtime::plans {
namespace {
namespace ar = agent::runtime;
constexpr std::size_t ordinary_plan_rounds = 32;

enum class result_kind { checkpoint, operation, other };

// Use the same classification on replay and live delivery. Neither progress
// bookkeeping nor human input verifies an operation or clears a failure streak.
result_kind account(std::size_t& failures, const plan_tool* plan, const std::string& name,
  const llm_tool_result& outcome) {
  const bool control = plan && name == plan_tool::name;
  if (control && outcome.succeeded())
    return result_kind::checkpoint;
  if (outcome.metadata.contains("human_response") || outcome.metadata.contains("skill_reference") ||
      outcome.metadata.contains("skill_activation"))
    return result_kind::other;
  failures = outcome.succeeded() ? 0 : failures + 1;
  return control ? result_kind::other : result_kind::operation;
}
} // namespace

std::string run_policy::bind(agent::core::agent_execution_context& context,
  const ar::agent_run_record* saved, const ar::agent_run_runtime& runtime,
  const composite_tool_provider* available, const agent_host_options& config) {
  if (!saved)
    context.metadata.erase(plan_tool::binding);
  const bool bound = saved && context.metadata.contains(plan_tool::binding);
  if (bound && context.metadata.at(plan_tool::binding) != "1")
    return "Unsupported task plan binding";
  if (config.planning.enabled && available && config.max_tool_rounds && (!saved || bound)) {
    const auto catalog = available->descriptors();
    const auto collision = std::any_of(
      catalog.begin(), catalog.end(), [](const auto& d) { return d.name == plan_tool::name; });
    if (!collision) {
      tool = std::make_shared<plan_tool>();
      context.metadata[plan_tool::binding] = "1";
    }
  }
  if (bound && !tool)
    return "Task planning unavailable or contract changed";
  if (!saved || (!tool && config.max_tool_round_windows == 1))
    return {};

  declined =
    declined ||
    std::any_of(saved->interactions.begin(), saved->interactions.end(), [](const auto& item) {
      return item.response.decision == ar::interaction_response::action::decline;
    });
  // Call IDs and wall clocks are unordered. Scan the journal once, retaining
  // just the latest checkpoint and the most recent operation after it.
  const ar::admitted_tool_result* checkpoint = nullptr;
  const ar::admitted_tool_result* observation = nullptr;
  for (const auto& event : runtime.list_events(saved->id)) {
    if (event.type != "tool_result_admitted")
      continue;
    const auto entry = saved->admitted_tool_results.find(event.tool_call_id);
    if (entry == saved->admitted_tool_results.end() ||
        entry->second.tool_name != event.data.value("tool_name", ""))
      return "Missing or mismatched admitted tool result";
    const auto& admitted = entry->second;
    const auto kind =
      account(consecutive_failures, tool.get(), admitted.tool_name, admitted.outcome);
    if (kind == result_kind::checkpoint) {
      checkpoint = &admitted;
      observation = nullptr;
    }
    else if (checkpoint && kind == result_kind::operation) {
      observation = &admitted;
    }
  }
  if (checkpoint && !tool->restore(checkpoint->outcome.data))
    return "Cannot restore task plan";
  if (observation)
    tool->observe(observation->tool_call_id, observation->outcome.succeeded());
  return {};
}

void run_policy::configure(llm_agent_run_options& options, const agent_host_options& config) const {
  const bool multi = config.max_tool_round_windows > 1;
  if (!multi && !tool)
    return;
  options.max_tool_round_windows =
    multi ? config.max_tool_round_windows
          : (std::max)(std::size_t { 1 }, ordinary_plan_rounds / config.max_tool_rounds);
  auto failures = std::make_shared<std::size_t>(consecutive_failures);
  options.callbacks.on_tool_result = [failures, plan = tool](
                                       const llm_tool_call& call, const llm_tool_result& outcome) {
    if (account(*failures, plan.get(), call.name, outcome) == result_kind::operation && plan)
      plan->observe(call.id, outcome.succeeded());
  };
  options.callbacks.continue_after_tool_round_window =
    [failures, plan = tool, multi, stop = declined](
      const auto&, const auto&, std::size_t, std::size_t window, std::size_t) {
      return *failures < window && (multi || (!stop && plan && plan->progress().running()));
    };
  options.callbacks.finalize_after_tool_round_budget =
    [plan = tool, multi](const auto&,
      const auto&,
      std::size_t used,
      std::size_t) -> std::optional<llm_agent_tool_budget_finalization> {
    // A finished plan can still summarize; it cannot open another window.
    if (!multi && (!plan || !plan->progress().started()))
      return {};
    return llm_agent_tool_budget_finalization {
      .instruction = "Tool use stopped after " + std::to_string(used) +
                     " rounds. Answer the original request in the user's language from the results "
                     "already obtained. "
                     "Explain failures and what remains unverified. Do not claim unexecuted "
                     "actions succeeded or request further tools."
    };
  };
  if (!tool || declined)
    return;
  options.max_model_continuations = config.planning.max_corrections;
  options.callbacks.continue_after_model_response =
    [plan = tool, inputs = options.inputs, limit = options.max_model_continuations](
      const auto&, const auto&, std::size_t used) -> std::optional<llm_agent_model_continuation> {
    if (!plan->progress().running() || used >= limit || (inputs && !inputs->pending(true).empty()))
      return {};
    const auto position = *plan->progress().current();
    const auto& step = plan->progress().steps()[position - 1];
    return llm_agent_model_continuation {
      .instruction = "The task plan is still open. Respect the latest user instructions. "
                     "Use update_plan to record the verified result or blocker, then continue "
                     "any remaining work. Do not repeat completed actions.",
      .deduplication_key = std::to_string(position) + ":" + step.title
    };
  };
  if (!options.context.workspace_id.empty()) {
    options.callbacks.prepare_model_request = [plan = tool](llm_request next) {
      if (!plan->progress().started() && !next.tools.empty()) {
        next.messages.insert(next.messages.begin(),
          chat_message { .role = "system",
            .content =
              "For work with multiple verifiable stages, start update_plan before acting. "
              "Advance one step at a time after checking the results. Revise remaining steps when "
              "the user changes direction. Answer simple or plan-only requests directly. "
              "A plan never authorizes an action. Respect refusals and stop requests." });
      }
      return next;
    };
  }
}
} // namespace wuwe::runtime::plans
