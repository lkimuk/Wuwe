#pragma once

#include "runtime_plan_snapshot.hpp"
#include <wuwe/agent/tools/tool_contract.hpp>

namespace wuwe::runtime::plans {

// Run-local model adapter. Evidence comes only from admitted results, never
// from a model-supplied tool name, success flag or proposed call.
class plan_tool {
public:
  static constexpr auto name = "update_plan";
  static constexpr auto binding = "wuwe.runtime.plan.v1";
  [[nodiscard]] std::vector<agent::tools::tool_descriptor> descriptors() const;
  [[nodiscard]] static const nlohmann::json& action_schema();
  [[nodiscard]] llm_tool_result invoke(const agent::tools::tool_invocation& call);
  [[nodiscard]] const task_progress& progress() const noexcept {
    return progress_;
  }
  [[nodiscard]] bool restore(const nlohmann::json& snapshot);
  void observe(const std::string& id, bool succeeded);

private:
  task_progress progress_;
  struct observation {
    std::string call_id;
    bool succeeded;
  };
  std::optional<observation> last_tool_;
};
} // namespace wuwe::runtime::plans
