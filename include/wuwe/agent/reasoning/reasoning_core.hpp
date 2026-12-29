#ifndef WUWE_AGENT_REASONING_CORE_HPP
#define WUWE_AGENT_REASONING_CORE_HPP

#include <cctype>
#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include <wuwe/agent/guardrails/guardrail_core.hpp>
#include <wuwe/agent/llm/llm_types.h>
#include <wuwe/agent/runtime/run_input.hpp>
#include <wuwe/agent/planning/plan.hpp>
#include <wuwe/agent/reflection/reflection_core.hpp>
#include <wuwe/agent/reflection/reflection_runner.hpp>
#include <wuwe/agent/routing/resource_routing_core.hpp>
#include <wuwe/agent/tools/tool.hpp>

namespace wuwe::agent::reasoning {

enum class reasoning_mode {
  simple,
  react,
  reflect_and_retry,
  plan_execute,
};

inline std::string to_string(reasoning_mode mode) {
  switch (mode) {
    case reasoning_mode::simple:
      return "simple";
    case reasoning_mode::react:
      return "react";
    case reasoning_mode::reflect_and_retry:
      return "reflect_and_retry";
    case reasoning_mode::plan_execute:
      return "plan_execute";
  }
  return "unknown";
}

enum class reasoning_task_profile {
  simple_answer,
  tool_required,
  complex_analysis,
  high_confidence_answer,
  plan_required,
  auto_select,
};

inline std::string to_string(reasoning_task_profile profile) {
  switch (profile) {
    case reasoning_task_profile::simple_answer:
      return "simple_answer";
    case reasoning_task_profile::tool_required:
      return "tool_required";
    case reasoning_task_profile::complex_analysis:
      return "complex_analysis";
    case reasoning_task_profile::high_confidence_answer:
      return "high_confidence_answer";
    case reasoning_task_profile::plan_required:
      return "plan_required";
    case reasoning_task_profile::auto_select:
      return "auto_select";
  }
  return "unknown";
}

enum class reasoning_error_code {
  none,
  cancelled,
  timeout,
  model_call_budget_exceeded,
  tool_call_budget_exceeded,
  tool_round_budget_exceeded,
  model_continuation_budget_exceeded,
  reflection_budget_exceeded,
  planning_budget_exceeded,
  missing_api_key,
  authentication_failed,
  rate_limited,
  model_unavailable,
  tool_failed,
  reflection_blocked,
  planning_failed,
  invalid_configuration,
  transport_failed,
  unknown,
  input_guardrail_blocked,
  output_guardrail_blocked,
  guardrail_approval_required,
  tool_input_guardrail_blocked,
  tool_output_guardrail_blocked,
  token_budget_exceeded,
  cost_budget_exceeded,
  model_routing_failed,
  side_effect_blocked,
};

inline std::string to_string(reasoning_error_code code) {
  switch (code) {
    case reasoning_error_code::none:
      return "none";
    case reasoning_error_code::cancelled:
      return "cancelled";
    case reasoning_error_code::timeout:
      return "timeout";
    case reasoning_error_code::model_call_budget_exceeded:
      return "model_call_budget_exceeded";
    case reasoning_error_code::tool_call_budget_exceeded:
      return "tool_call_budget_exceeded";
    case reasoning_error_code::tool_round_budget_exceeded:
      return "tool_round_budget_exceeded";
    case reasoning_error_code::model_continuation_budget_exceeded:
      return "model_continuation_budget_exceeded";
    case reasoning_error_code::reflection_budget_exceeded:
      return "reflection_budget_exceeded";
    case reasoning_error_code::planning_budget_exceeded:
      return "planning_budget_exceeded";
    case reasoning_error_code::missing_api_key:
      return "missing_api_key";
    case reasoning_error_code::authentication_failed:
      return "authentication_failed";
    case reasoning_error_code::rate_limited:
      return "rate_limited";
    case reasoning_error_code::model_unavailable:
      return "model_unavailable";
    case reasoning_error_code::tool_failed:
      return "tool_failed";
    case reasoning_error_code::reflection_blocked:
      return "reflection_blocked";
    case reasoning_error_code::planning_failed:
      return "planning_failed";
    case reasoning_error_code::invalid_configuration:
      return "invalid_configuration";
    case reasoning_error_code::transport_failed:
      return "transport_failed";
    case reasoning_error_code::unknown:
      return "unknown";
    case reasoning_error_code::input_guardrail_blocked:
      return "input_guardrail_blocked";
    case reasoning_error_code::output_guardrail_blocked:
      return "output_guardrail_blocked";
    case reasoning_error_code::guardrail_approval_required:
      return "guardrail_approval_required";
    case reasoning_error_code::tool_input_guardrail_blocked:
      return "tool_input_guardrail_blocked";
    case reasoning_error_code::tool_output_guardrail_blocked:
      return "tool_output_guardrail_blocked";
    case reasoning_error_code::token_budget_exceeded:
      return "token_budget_exceeded";
    case reasoning_error_code::cost_budget_exceeded:
      return "cost_budget_exceeded";
    case reasoning_error_code::model_routing_failed:
      return "model_routing_failed";
    case reasoning_error_code::side_effect_blocked:
      return "side_effect_blocked";
  }
  return "unknown";
}

inline const std::error_category& reasoning_error_category() noexcept {
  class category final : public std::error_category {
  public:
    const char* name() const noexcept override {
      return "wuwe.reasoning";
    }

    std::string message(int value) const override {
      return to_string(static_cast<reasoning_error_code>(value));
    }
  };

  static category instance;
  return instance;
}

[[nodiscard]] inline std::error_code make_error_code(reasoning_error_code code) noexcept {
  return { static_cast<int>(code), reasoning_error_category() };
}

enum class reasoning_event_type {
  started,
  model_started,
  model_first_event,
  content_delta,
  reasoning_delta,
  reasoning_completed,
  tool_call_building,
  tool_call_ready,
  tool_started,
  tool_heartbeat,
  tool_completed,
  model_completed,
  reflection_started,
  reflection_completed,
  plan_created,
  plan_resumed,
  plan_step_started,
  plan_step_completed,
  plan_step_failed,
  plan_step_blocked,
  plan_step_reflected,
  plan_step_approval_required,
  plan_revised,
  plan_finished,
  plan_timed_out,
  completed,
  failed,
  cancelled,
  guardrail_checked,
  guardrail_blocked,
  model_routed,
  model_route_failed,
};

inline std::string to_string(reasoning_event_type type) {
  switch (type) {
    case reasoning_event_type::started:
      return "started";
    case reasoning_event_type::model_started:
      return "model_started";
    case reasoning_event_type::model_first_event:
      return "model_first_event";
    case reasoning_event_type::content_delta:
      return "content_delta";
    case reasoning_event_type::reasoning_delta:
      return "reasoning_delta";
    case reasoning_event_type::reasoning_completed:
      return "reasoning_completed";
    case reasoning_event_type::tool_call_building:
      return "tool_call_building";
    case reasoning_event_type::tool_call_ready:
      return "tool_call_ready";
    case reasoning_event_type::tool_started:
      return "tool_started";
    case reasoning_event_type::tool_heartbeat:
      return "tool_heartbeat";
    case reasoning_event_type::tool_completed:
      return "tool_completed";
    case reasoning_event_type::model_completed:
      return "model_completed";
    case reasoning_event_type::reflection_started:
      return "reflection_started";
    case reasoning_event_type::reflection_completed:
      return "reflection_completed";
    case reasoning_event_type::plan_created:
      return "plan_created";
    case reasoning_event_type::plan_resumed:
      return "plan_resumed";
    case reasoning_event_type::plan_step_started:
      return "plan_step_started";
    case reasoning_event_type::plan_step_completed:
      return "plan_step_completed";
    case reasoning_event_type::plan_step_failed:
      return "plan_step_failed";
    case reasoning_event_type::plan_step_blocked:
      return "plan_step_blocked";
    case reasoning_event_type::plan_step_reflected:
      return "plan_step_reflected";
    case reasoning_event_type::plan_step_approval_required:
      return "plan_step_approval_required";
    case reasoning_event_type::plan_revised:
      return "plan_revised";
    case reasoning_event_type::plan_finished:
      return "plan_finished";
    case reasoning_event_type::plan_timed_out:
      return "plan_timed_out";
    case reasoning_event_type::completed:
      return "completed";
    case reasoning_event_type::failed:
      return "failed";
    case reasoning_event_type::cancelled:
      return "cancelled";
    case reasoning_event_type::guardrail_checked:
      return "guardrail_checked";
    case reasoning_event_type::guardrail_blocked:
      return "guardrail_blocked";
    case reasoning_event_type::model_routed:
      return "model_routed";
    case reasoning_event_type::model_route_failed:
      return "model_route_failed";
  }
  return "unknown";
}

struct reasoning_budget {
  std::size_t max_steps { 8 };
  std::size_t max_model_calls { 8 };
  std::size_t max_tool_calls { 16 };
  std::size_t max_tool_rounds { 4 };
  // Total evaluated candidates, including the initial answer.
  std::size_t max_reflection_attempts { 2 };
  std::chrono::milliseconds timeout { 0 };
  std::size_t max_prompt_tokens { 0 };
  std::size_t max_completion_tokens { 0 };
  std::size_t max_total_tokens { 0 };
  double max_cost_usd { 0.0 };
  std::size_t estimated_output_tokens_per_call { 512 };
};

struct reasoning_policy {
  reasoning_mode mode { reasoning_mode::react };
  reasoning_budget budget;
  bool enable_streaming { true };
  bool enable_reflection { false };
  bool allow_replanning { false };
  bool return_revised_output { true };
  planning::plan_policy planning;
  reflection::reflection_policy reflection;
};

struct reasoning_task_description {
  reasoning_task_profile profile { reasoning_task_profile::auto_select };
  std::string input;
  bool has_tools { false };
  bool requires_tools { false };
  bool requires_plan { false };
  bool high_confidence_required { false };
  bool high_risk { false };
  std::map<std::string, std::string> metadata;
};

inline reasoning_policy select_policy(reasoning_task_profile profile) {
  reasoning_policy policy;
  switch (profile) {
    case reasoning_task_profile::simple_answer:
      policy.mode = reasoning_mode::simple;
      policy.enable_streaming = true;
      break;
    case reasoning_task_profile::tool_required:
      policy.mode = reasoning_mode::react;
      policy.enable_streaming = true;
      break;
    case reasoning_task_profile::complex_analysis:
    case reasoning_task_profile::plan_required:
      policy.mode = reasoning_mode::plan_execute;
      policy.allow_replanning = true;
      policy.enable_streaming = true;
      break;
    case reasoning_task_profile::high_confidence_answer:
      policy.mode = reasoning_mode::reflect_and_retry;
      policy.enable_reflection = true;
      policy.enable_streaming = true;
      break;
    case reasoning_task_profile::auto_select:
      policy.mode = reasoning_mode::react;
      policy.enable_streaming = true;
      break;
  }
  return policy;
}

inline bool contains_case_insensitive(std::string_view value, std::string_view needle) {
  if (needle.empty()) {
    return true;
  }
  if (value.size() < needle.size()) {
    return false;
  }
  for (std::size_t index = 0; index + needle.size() <= value.size(); ++index) {
    bool match = true;
    for (std::size_t offset = 0; offset < needle.size(); ++offset) {
      const auto lhs = static_cast<unsigned char>(value[index + offset]);
      const auto rhs = static_cast<unsigned char>(needle[offset]);
      if (std::tolower(lhs) != std::tolower(rhs)) {
        match = false;
        break;
      }
    }
    if (match) {
      return true;
    }
  }
  return false;
}

inline reasoning_policy select_policy(const reasoning_task_description& task) {
  if (task.profile != reasoning_task_profile::auto_select) {
    return select_policy(task.profile);
  }

  // Detect explicit requests and ordered work, not byte length or a capability
  // being present. Match English tokens rather than substrings (e.g. "planet").
  std::string text = task.input;
  for (auto& ch : text) {
    if (ch >= 'A' && ch <= 'Z')
      ch = static_cast<char>(ch - 'A' + 'a');
  }
  const auto word = [](unsigned char ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_';
  };
  const auto has = [&](std::string_view phrase) {
    for (auto at = text.find(phrase); at != std::string::npos; at = text.find(phrase, at + 1)) {
      const auto end = at + phrase.size();
      if ((at == 0 || !word(text[at - 1])) && (end == text.size() || !word(text[end])))
        return true;
    }
    return false;
  };
  const auto ordered = [&](std::string_view first, std::string_view next) {
    const auto pos = text.find(first);
    return pos != std::string::npos && text.find(next, pos + first.size()) != std::string::npos;
  };
  const bool explicit_steps = has("multi-step") || has("step by step") || has("plan and execute") ||
                              has("break this down") || has("create a workflow") ||
                              has("run the workflow") || has("分步执行") || has("逐步执行") ||
                              has("制定计划并") || has("一步一步") || has("分阶段完成");
  const bool ordered_work = (has("then") && (has("first") || has("after") || has("finally"))) ||
                            (has("once") && has("after")) || ordered("先", "然后") ||
                            ordered("先", "再") || ordered("然后", "最后") ||
                            ordered("第一步", "第二步");
  const bool investigation = has("compare") || has("audit") || has("investigate") ||
                             has("implement") || has("对比") || has("审计") || has("排查") ||
                             has("实现");
  const bool verification = has("verify") || has("validate") || has("验证") || has("复核");
  if (task.requires_plan || explicit_steps || ordered_work || (investigation && verification)) {
    return select_policy(reasoning_task_profile::plan_required);
  }
  if (task.high_confidence_required || task.high_risk) {
    return select_policy(reasoning_task_profile::high_confidence_answer);
  }
  if (task.requires_tools || task.has_tools) {
    return select_policy(reasoning_task_profile::tool_required);
  }
  return select_policy(reasoning_task_profile::simple_answer);
}

struct reasoning_request {
  std::string input;
  std::vector<chat_message> messages;
  std::string system_prompt;
  std::string model;
  double temperature { 0.2 };
  llm_language_preferences language;
  reasoning_policy policy;
  reflection::reflection_rubric rubric;
  std::optional<planning::plan> resume_plan;
  std::map<std::string, std::string> metadata;
  routing::model_route_requirements model_routing;
  std::string provider;
};

struct reasoning_step {
  std::string id;
  std::string type;
  std::string input;
  std::string output;
  std::string error;
  std::map<std::string, std::string> metadata;
};

struct reasoning_trace_record {
  std::size_t sequence { 0 };
  reasoning_event_type type { reasoning_event_type::started };
  reasoning_mode mode { reasoning_mode::simple };
  std::string step_id;
  std::string message;
  std::string delta;
  std::string reasoning_delta;
  std::string reasoning_summary;
  std::string error;
  std::chrono::milliseconds elapsed { 0 };
  std::map<std::string, std::string> metadata;
};

struct reasoning_usage {
  std::size_t model_calls { 0 };
  std::size_t tool_calls { 0 };
  std::size_t tool_rounds { 0 };
  std::size_t max_tool_rounds { 0 };
  std::size_t reflection_calls { 0 };
  std::size_t plan_steps { 0 };
  std::size_t prompt_tokens { 0 };
  std::size_t completion_tokens { 0 };
  std::size_t total_tokens { 0 };
  double estimated_cost_usd { 0.0 };
  double cost_usd { 0.0 };
  std::size_t estimated_token_calls { 0 };
};

struct reasoning_result {
  reasoning_mode mode { reasoning_mode::simple };
  bool completed { false };
  std::string content;
  std::string reasoning_summary;
  llm_response final_response;
  std::optional<planning::plan_run_result> plan;
  std::vector<reflection::reflection_run_result> reflections;
  std::vector<reasoning_step> steps;
  std::vector<reasoning_trace_record> trace;
  reasoning_usage usage;
  reasoning_error_code reasoning_error { reasoning_error_code::none };
  std::error_code underlying_error;
  std::error_code error_code;
  std::string error;
  std::chrono::milliseconds elapsed { 0 };
  std::vector<guardrails::guardrail_run_result> guardrail_runs;
  std::vector<routing::model_route_decision> model_routes;

  explicit operator bool() const noexcept {
    return completed && !error_code;
  }
};

struct reasoning_event {
  reasoning_event_type type { reasoning_event_type::started };
  reasoning_mode mode { reasoning_mode::simple };
  std::string message;
  std::string delta;
  std::string reasoning_delta;
  std::string reasoning_summary;
  std::string step_id;
  const llm_tool_call* tool_call {};
  const llm_tool_result* tool_result {};
  const planning::plan* current_plan {};
  const planning::plan_step* plan_step {};
  const reflection::reflection_result* reflection_result {};
  const reasoning_result* result {};
  std::chrono::milliseconds elapsed { 0 };
  std::map<std::string, std::string> metadata;
};

using reasoning_observer = std::function<void(const reasoning_event&)>;

struct reasoning_error {
  reasoning_error_code code { reasoning_error_code::none };
  std::error_code underlying_error;
  std::string message;
};

struct reasoning_callbacks {
  reasoning_observer on_event;
  std::function<void(std::string_view)> on_delta;
  std::function<void(std::string_view)> on_reasoning_delta;
  std::function<void(std::string_view)> on_reasoning_done;
  std::function<void(const reasoning_result&)> on_done;
  std::function<void(const reasoning_error&)> on_error;
  std::function<void(const reasoning_result&)> on_cancelled;
};

struct reasoning_effect_policy {
  bool allow_tool_calls { true };
  bool allow_plan_execution { true };
  bool persist_memory { true };
  bool persist_plan { true };
  bool persist_reflection { true };
};

struct reasoning_run_options {
  std::stop_token stop_token;
  reasoning_callbacks callbacks;
  reasoning_effect_policy effects;
  std::shared_ptr<runtime::run_input_channel> inputs;
};

inline nlohmann::json reasoning_usage_to_json(const reasoning_usage& usage) {
  return {
    { "model_calls", usage.model_calls },
    { "tool_calls", usage.tool_calls },
    { "tool_rounds", usage.tool_rounds },
    { "max_tool_rounds", usage.max_tool_rounds },
    { "reflection_calls", usage.reflection_calls },
    { "plan_steps", usage.plan_steps },
    { "prompt_tokens", usage.prompt_tokens },
    { "completion_tokens", usage.completion_tokens },
    { "total_tokens", usage.total_tokens },
    { "estimated_cost_usd", usage.estimated_cost_usd },
    { "cost_usd", usage.cost_usd },
    { "estimated_token_calls", usage.estimated_token_calls },
  };
}

inline nlohmann::json reasoning_trace_record_to_json(const reasoning_trace_record& record) {
  return {
    { "sequence", record.sequence },
    { "type", to_string(record.type) },
    { "mode", to_string(record.mode) },
    { "step_id", record.step_id },
    { "message", record.message },
    { "delta", record.delta },
    { "reasoning_delta", record.reasoning_delta },
    { "reasoning_summary", record.reasoning_summary },
    { "error", record.error },
    { "elapsed_ms", record.elapsed.count() },
    { "metadata", record.metadata },
  };
}

inline nlohmann::json reasoning_trace_to_json(const std::vector<reasoning_trace_record>& trace) {
  auto output = nlohmann::json::array();
  for (const auto& record : trace) {
    output.push_back(reasoning_trace_record_to_json(record));
  }
  return output;
}

inline nlohmann::json reasoning_result_to_json(const reasoning_result& result) {
  auto guardrail_runs = nlohmann::json::array();
  for (const auto& run : result.guardrail_runs) {
    guardrail_runs.push_back(guardrails::guardrail_run_result_to_json(run));
  }
  auto model_routes = nlohmann::json::array();
  for (const auto& route : result.model_routes) {
    model_routes.push_back(routing::model_route_decision_to_json(route));
  }
  return {
    { "mode", to_string(result.mode) },
    { "completed", result.completed },
    { "content", result.content },
    { "reasoning_summary", result.reasoning_summary },
    { "reasoning_error", to_string(result.reasoning_error) },
    { "underlying_error", result.underlying_error ? result.underlying_error.message() : "" },
    { "error", result.error },
    { "elapsed_ms", result.elapsed.count() },
    { "usage", reasoning_usage_to_json(result.usage) },
    { "trace", reasoning_trace_to_json(result.trace) },
    { "guardrails", std::move(guardrail_runs) },
    { "model_routes", std::move(model_routes) },
  };
}

} // namespace wuwe::agent::reasoning

template<>
struct std::is_error_code_enum<wuwe::agent::reasoning::reasoning_error_code> : std::true_type {};

#endif // WUWE_AGENT_REASONING_CORE_HPP
