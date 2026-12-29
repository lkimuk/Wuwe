#pragma once

#include <wuwe/agent/planning/task_progress.hpp>

namespace wuwe::runtime::plans {
using agent::planning::task_progress;
inline constexpr int title_limit = 120;
inline constexpr int result_limit = 512;
inline constexpr auto updated_event = "plan_updated";
inline constexpr auto rejected_event = "plan_update_rejected";

// Public wire format: never copy arbitrary fields from a tool outcome or session.
[[nodiscard]] std::string label(const nlohmann::json& raw, int limit = title_limit);
[[nodiscard]] nlohmann::json snapshot(const task_progress& value);
[[nodiscard]] std::optional<task_progress> decode(const nlohmann::json& value);
} // namespace wuwe::runtime::plans
