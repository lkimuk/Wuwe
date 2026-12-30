#pragma once

#include "runtime_plan.hpp"
#include <wuwe/agent/llm/llm_agent_runner.h>
#include <wuwe/agent/tools/tool.hpp>

namespace wuwe::runtime {
struct agent_host_options;
namespace plans {
// Created after Skills activation, once per worker. No mutable shared catalog.
struct run_policy {
  std::shared_ptr<plan_tool> tool;
  std::size_t consecutive_failures = 0;
  bool declined = false;

  // Non-empty error means the persisted contract cannot be resumed safely.
  [[nodiscard]] std::string bind(agent::core::agent_execution_context& context,
    const agent::runtime::agent_run_record* saved, const agent::runtime::agent_run_runtime& runtime,
    const composite_tool_provider* available, const agent_host_options& config);
  void configure(llm_agent_run_options& options, const agent_host_options& config) const;
};
} // namespace plans
} // namespace wuwe::runtime
