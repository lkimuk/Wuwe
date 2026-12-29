#pragma once

#include "runtime_session.hpp"
#include <QStringView>
#include <span>
#include <wuwe/agent/runtime/run_input.hpp>

namespace wuwe::runtime::interactions {

// Supplemental input rows belong to a turn; they never start a new one.
std::vector<session_message>::reverse_iterator originalPrompt(std::vector<session_message>& rows);

enum class turn_phase { running, waiting, finished };

// Reconcile only the current turn. The same journal page can be applied repeatedly.
bool reconcile(std::vector<session_message>& rows,
  std::span<const agent::runtime::interaction_exchange> exchanges,
  const std::optional<agent::runtime::run_input_log>& inputs, turn_phase phase, qint64 timestamp);
bool markUnsent(std::vector<session_message>& rows, QStringView id);
bool applyFeedback(session_message& row, std::uint64_t revision,
  const std::optional<agent::runtime::human_feedback>& value);

} // namespace wuwe::runtime::interactions
