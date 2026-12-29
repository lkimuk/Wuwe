#pragma once

#include <wuwe/agent/planning/plan.hpp>

namespace wuwe::agent::planning {

// A linear checklist for callers that already own the execution loop. Unlike a
// plan_runner it never selects tools, executes steps or schedules a DAG.
struct progress_step {
  std::string title;
  plan_step_status status = plan_step_status::pending;
  bool operator==(const progress_step&) const = default;
};

class task_progress {
public:
  static constexpr std::size_t max_steps = 8;

  [[nodiscard]] const std::string& goal() const noexcept {
    return goal_;
  }
  [[nodiscard]] const std::vector<progress_step>& steps() const noexcept {
    return steps_;
  }
  [[nodiscard]] bool started() const noexcept {
    return !steps_.empty();
  }
  // Positions are one-based. A blocked/failed step remains the revision point.
  [[nodiscard]] std::optional<std::size_t> current() const noexcept {
    for (std::size_t i = 0; i < steps_.size(); ++i) {
      if (!resolved(steps_[i].status))
        return i + 1;
    }
    return std::nullopt;
  }
  [[nodiscard]] bool running() const noexcept {
    const auto i = current();
    return i && steps_[*i - 1].status == status::running;
  }

  [[nodiscard]] bool start(std::string goal, std::vector<std::string> titles) {
    if (started() || !valid_title(goal))
      return false;
    if (!replace_suffix(0, std::move(titles)))
      return false;
    goal_ = std::move(goal);
    return true;
  }
  [[nodiscard]] bool revise(std::size_t position, std::vector<std::string> titles) {
    return current() == position && replace_suffix(position - 1, std::move(titles));
  }
  [[nodiscard]] bool finish(std::size_t position, plan_step_status outcome) {
    if (current() != position || !running() || !is_terminal(outcome))
      return false;
    steps_[position - 1].status = outcome;
    if (resolved(outcome) && position < steps_.size())
      steps_[position].status = status::running;
    return true;
  }

  // Only a resolved prefix, one optional current step and a pending tail are legal.
  [[nodiscard]] static std::optional<task_progress> restore(
    std::string goal, std::vector<progress_step> steps) {
    if (!valid_title(goal) || steps.size() < 2 || steps.size() > max_steps)
      return {};
    bool past_current = false;
    for (const auto& step : steps) {
      if (!valid_title(step.title))
        return {};
      if (past_current) {
        if (step.status != status::pending)
          return {};
      }
      else if (!resolved(step.status)) {
        if (step.status != status::running && step.status != status::failed &&
            step.status != status::blocked)
          return {};
        past_current = true;
      }
    }
    task_progress value;
    value.goal_ = std::move(goal);
    value.steps_ = std::move(steps);
    return value;
  }

private:
  using status = plan_step_status;
  static bool resolved(status s) noexcept {
    return s == status::completed || s == status::skipped;
  }
  static bool valid_title(const std::string& s) {
    return s.find_first_not_of(" \t\r\n") != std::string::npos;
  }
  bool replace_suffix(std::size_t prefix, std::vector<std::string> titles) {
    if (titles.empty() || titles.size() > max_steps - prefix || prefix + titles.size() < 2 ||
        !std::all_of(titles.begin(), titles.end(), valid_title))
      return false;
    std::vector<progress_step> next(steps_.begin(), steps_.begin() + prefix);
    next.reserve(prefix + titles.size());
    for (auto& title : titles)
      next.push_back({ std::move(title) });
    next[prefix].status = status::running;
    steps_ = std::move(next);
    return true;
  }
  std::string goal_;
  std::vector<progress_step> steps_;
};

} // namespace wuwe::agent::planning
