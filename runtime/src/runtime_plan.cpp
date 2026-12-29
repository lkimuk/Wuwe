#include "runtime_plan.hpp"
#include <wuwe/agent/tools/json_schema.hpp>

namespace wuwe::runtime::plans {
namespace {
using json = nlohmann::json;
using status = agent::planning::plan_step_status;

const agent::tools::tool_descriptor& contract() {
  static const auto descriptor = [] {
    const json title = { { "type", "string" }, { "minLength", 1 }, { "maxLength", title_limit } };
    json properties = {
      { "action",
        { { "type", "string" },
          { "enum", { "start", "complete", "revise", "skip", "blocked", "failed" } } } },
      { "goal", title },
      { "steps",
        { { "type", "array" },
          { "minItems", 1 },
          { "maxItems", task_progress::max_steps },
          { "items", title } } },
      { "step",
        { { "type", "integer" }, { "minimum", 1 }, { "maximum", task_progress::max_steps } } },
      { "result", { { "type", "string" }, { "minLength", 1 }, { "maxLength", result_limit } } }
    };
    properties["goal"]["description"] = "Required for start.";
    properties["steps"]["description"] =
      "Required for start (2-8 titles) and revise (replacement suffix).";
    properties["step"]["description"] = "Current 1-based position. Required except for start.";
    properties["result"]["description"] = "Required for complete, skip, blocked and failed.";
    return agent::tools::tool_descriptor { .name = plan_tool::name,
      .description =
        "For complex work use start with a goal and 2-8 ordered steps including verification. "
        "Skip simple or plan-only requests. Use the user's language for public titles. Never "
        "include secrets, commands or private reasoning. Call this tool ALONE in its own round. "
        "Work only on the current step. After checking the results, use complete with its "
        "1-based step and a verified result. Never claim unperformed work. Use skip, blocked "
        "or failed with step and result explaining why. Use revise with step and steps to "
        "replace the unfinished suffix, including the current step.",
      .input_schema = { { "type", "object" },
        { "additionalProperties", false },
        { "required", { "action" } },
        { "properties", properties } },
      .requires_own_round = true };
  }();
  return descriptor;
}

llm_tool_result invalid(std::string reason) {
  return { .content = std::move(reason),
    .error_code = std::make_error_code(std::errc::invalid_argument),
    .error_category = agent::tools::tool_error_category::invalid_input };
}
} // namespace

std::vector<agent::tools::tool_descriptor> plan_tool::descriptors() const {
  return { contract() };
}

// The transport schema stays flat for providers that reject top-level oneOf.
// The local validator always enforces the stronger action-specific contract.
const json& plan_tool::action_schema() {
  static const auto schema = [] {
    auto value = contract().input_schema;
    value["oneOf"] = json::array(
      { { { "properties",
            { { "action", { { "const", "start" } } }, { "steps", { { "minItems", 2 } } } } },
          { "required", { "goal", "steps" } } },
        { { "properties", { { "action", { { "const", "revise" } } } } },
          { "required", { "step", "steps" } } },
        { { "properties",
            { { "action", { { "enum", { "complete", "skip", "blocked", "failed" } } } } } },
          { "required", { "step", "result" } } } });
    return value;
  }();
  return schema;
}

bool plan_tool::restore(const json& value) {
  auto saved = decode(value);
  if (!saved)
    return false;
  progress_ = std::move(*saved);
  last_tool_.reset();
  return true;
}

void plan_tool::observe(const std::string& id, bool succeeded) {
  if (progress_.running())
    last_tool_ = observation { id, succeeded };
}

llm_tool_result plan_tool::invoke(const agent::tools::tool_invocation& call) {
  if (call.arguments_json.size() > 16384)
    return invalid("Plan update is too large.");
  const auto args = json::parse(call.arguments_json, nullptr, false);
  if (args.is_discarded() ||
      !agent::tools::json_schema_validator {}.validate(args, action_schema()))
    return invalid(
      "Supply start(goal, steps), revise(step, steps) or a step outcome(step, result).");
  const auto& action = args.at("action").get_ref<const std::string&>();
  const auto position = action == "start" ? 0 : args.at("step").get<std::size_t>();
  if (position && progress_.current() != position)
    return invalid("Only the current step can change.");
  llm_tool_result result;
  if (action == "start" || action == "revise") {
    std::vector<std::string> titles;
    for (const auto& title : args.at("steps"))
      titles.push_back(label(title));
    const bool changed = action == "start"
                           ? progress_.start(label(args.at("goal")), std::move(titles))
                           : progress_.revise(position, std::move(titles));
    if (!changed)
      return invalid("Start once, then revise. Use 2-8 short single-line titles in total.");
  }
  else {
    if (label(args.at("result"), result_limit).empty())
      return invalid("Provide a short single-line result or reason.");
    const auto outcome = action == "complete"  ? status::completed
                         : action == "skip"    ? status::skipped
                         : action == "blocked" ? status::blocked
                                               : status::failed;
    if (outcome == status::completed) {
      if (last_tool_ && !last_tool_->succeeded)
        return invalid(
          "The last operation failed. Verify a successful alternative or report the blocker.");
      // Correlation, not a claim that a successful operation proves the whole task.
      result.metadata["completion_basis"] = last_tool_ ? "tool_result" : "reported";
      if (last_tool_)
        result.metadata["evidence_call_id"] = last_tool_->call_id;
    }
    if (!progress_.finish(position, outcome))
      return invalid("Revise a blocked or failed step before retrying.");
  }
  last_tool_.reset();
  result.data = snapshot(progress_);
  if (const auto i = progress_.current(); !i)
    result.content = "Summarize verified results and omissions.";
  else if (progress_.running())
    result.content = "Execute step " + std::to_string(*i) + ": " + progress_.steps()[*i - 1].title +
                     ". Verify before advancing.";
  else
    result.content =
      "Revise if a safe alternative exists, otherwise report the blocker. Do not claim success.";
  return result;
}
} // namespace wuwe::runtime::plans
