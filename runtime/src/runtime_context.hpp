#pragma once

#include <algorithm>
#include <span>
#include "runtime_session.hpp"
#include <wuwe/agent/llm/llm_types.h>

namespace wuwe::runtime::context {

inline constexpr int default_window = 128000;
inline bool validWindow(int n) { return n >= 4096 && n <= 10000000; }
inline int reserve(int window, std::size_t outputLimit = 0) {
  const auto standard = (std::min)(8192, window / 8);
  return outputLimit && outputLimit < static_cast<std::size_t>(standard) ? static_cast<int>(outputLimit) : standard;
}

// A round report contains counts and public catalog labels only.
nlohmann::json report(const llm_request& request, const llm_response& response,
  const std::vector<std::string>& skills);

struct history {
  std::vector<chat_message> messages;
  std::vector<std::size_t> ends; // exclusive transcript row after each real completed pair
  std::size_t tokens {};
  bool has_summary {};
  bool canCompact() const { return ends.size() > 1; }
  std::size_t prefixSize() const { return messages.size() - 2; }
};
history project(std::span<const session_message> rows, const session_summary& summary);

} // namespace wuwe::runtime::context
