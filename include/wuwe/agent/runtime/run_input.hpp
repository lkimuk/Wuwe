#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>

namespace wuwe::agent::runtime {

// Order is the position in this append-only, run-scoped ledger. A dispatched
// prefix may have reached a provider; it must never be automatically replayed
// after failure. Completion is derived from the atomic terminal run record.
struct run_input {
  std::string id;
  std::string text;
  bool operator==(const run_input&) const = default;
};

struct run_input_log {
  std::vector<run_input> messages;
  std::size_t dispatched {};
  std::size_t continuations {};
  bool closed {};
  std::uint64_t generation {};
};

inline constexpr std::size_t max_run_inputs = 32;
inline constexpr std::size_t max_input_bytes = 16384;

inline bool valid_run_input(const run_input& m) {
  if (m.id.empty() || m.id.size() > 128 || m.text.empty() || m.text.size() > max_input_bytes ||
      m.text.find_first_not_of(" \t\r\n") == std::string::npos || m.text.find('\0') != std::string::npos)
    return false;
  if (m.id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.:") != std::string::npos)
    return false;
  try { (void)nlohmann::json(m.text).dump(); }
  catch (const nlohmann::json::exception&) { return false; }
  return true;
}

inline void to_json(nlohmann::json& j, const run_input& input) {
  j = {{"id", input.id}, {"text", input.text}};
}
inline void from_json(const nlohmann::json& j, run_input& input) {
  j.at("id").get_to(input.id);
  j.at("text").get_to(input.text);
  if (!valid_run_input(input)) throw std::invalid_argument("Invalid run input");
}
inline void to_json(nlohmann::json& j, const run_input_log& log) {
  j = {{"messages", log.messages}, {"dispatched", log.dispatched}, {"closed", log.closed},
       {"continuations", log.continuations}, {"generation", log.generation}};
}
inline void from_json(const nlohmann::json& j, run_input_log& log) {
  const auto& messages = j.at("messages");
  if (!messages.is_array() || messages.size() > max_run_inputs)
    throw std::invalid_argument("Invalid run input count");
  messages.get_to(log.messages);
  j.at("dispatched").get_to(log.dispatched);
  j.at("closed").get_to(log.closed);
  j.at("continuations").get_to(log.continuations);
  j.at("generation").get_to(log.generation);
  if (log.dispatched > log.messages.size() || log.continuations > log.messages.size())
    throw std::invalid_argument("Invalid run input cursor");
  for (auto it = log.messages.begin(); it != log.messages.end(); ++it)
    if (std::any_of(log.messages.begin(), it, [&](const auto& m) { return m.id == it->id; }))
      throw std::invalid_argument("Duplicate run input ID");
}

// Independent of the execution CAS revision. Storage must serialize both
// kinds of writes and preserve the newest ledger on ordinary run updates.
inline bool valid_input_transition(const run_input_log& prev, const run_input_log& next) {
  if (prev.closed || next.generation != prev.generation + 1 ||
      next.messages.size() < prev.messages.size() || next.messages.size() > max_run_inputs ||
      !std::equal(prev.messages.begin(), prev.messages.end(), next.messages.begin())) return false;
  if (next.messages.size() != prev.messages.size()) {
    const auto& tail = next.messages.back();
    return !next.closed && next.messages.size() == prev.messages.size() + 1 && valid_run_input(tail) &&
      next.dispatched == prev.dispatched && next.continuations == prev.continuations &&
      std::none_of(prev.messages.begin(), prev.messages.end(), [&](const auto& m) { return m.id == tail.id; });
  }
  if (next.closed) return next.dispatched == prev.dispatched && next.continuations == prev.continuations;
  return next.dispatched > prev.dispatched && next.dispatched <= next.messages.size() &&
    (next.continuations == prev.continuations || next.continuations == prev.continuations + 1);
}

enum class input_admission { accepted, duplicate, closed, full, invalid, conflict, unavailable };

// Multiple producers, one runner. The writer must atomically compare the
// previous generation and running status, and must not re-enter this channel.
class run_input_channel final {
public:
  using writer = std::function<bool(const run_input_log&)>;
  using observer = std::function<void(const std::vector<run_input>&)>;
  explicit run_input_channel(std::string run_id, run_input_log initial = {}, writer persist = {},
      observer on_dispatch = {}, std::size_t continuation_limit = 4)
    : run_id_(std::move(run_id)), log_(std::move(initial)), persist_(std::move(persist)),
      on_dispatch_(std::move(on_dispatch)), limit_(continuation_limit) {
    if (run_id_.empty() || log_.dispatched > log_.messages.size())
      throw std::invalid_argument("Invalid run input channel");
  }

  [[nodiscard]] const std::string& run_id() const noexcept { return run_id_; }
  [[nodiscard]] run_input_log snapshot() const {
    std::scoped_lock lock(mutex_);
    return log_;
  }
  [[nodiscard]] input_admission submit(run_input message) {
    if (!valid_run_input(message)) return input_admission::invalid;
    std::scoped_lock lock(mutex_);
    for (const auto& prior : log_.messages)
      if (prior.id == message.id)
        return prior == message ? input_admission::duplicate : input_admission::conflict;
    if (log_.closed) return input_admission::closed;
    if (log_.messages.size() >= max_run_inputs) return input_admission::full;
    auto next = log_;
    next.messages.push_back(std::move(message));
    return save(std::move(next)) ? input_admission::accepted : input_admission::unavailable;
  }

  // A snapshot is not delivery. Model preparation, fitting and budgets can
  // still reject it. Later arrivals stay pending for the next boundary.
  [[nodiscard]] std::vector<run_input> pending(bool after_answer = false) const {
    std::scoped_lock lock(mutex_);
    if (log_.closed || (after_answer && log_.continuations >= limit_)) return {};
    return {log_.messages.begin() + log_.dispatched, log_.messages.end()};
  }
  void dispatch(const std::vector<run_input>& batch, bool after_answer) {
    if (batch.empty()) return;
    {
      std::scoped_lock lock(mutex_);
      if (log_.closed || (after_answer && log_.continuations >= limit_) ||
          batch.size() > log_.messages.size() - log_.dispatched ||
          !std::equal(batch.begin(), batch.end(), log_.messages.begin() + log_.dispatched))
        throw std::logic_error("Invalid input dispatch boundary");
      auto next = log_;
      next.dispatched += batch.size();
      if (after_answer) ++next.continuations;
      if (!save(std::move(next))) throw std::runtime_error("Cannot persist input dispatch");
    }
    if (on_dispatch_) on_dispatch_(batch);
  }
  void close() {
    std::scoped_lock lock(mutex_);
    if (log_.closed) return;
    auto next = log_;
    next.closed = true;
    if (!save(std::move(next))) throw std::runtime_error("Cannot seal input channel");
  }
private:
  bool save(run_input_log next) {
    ++next.generation;
    if (persist_ && !persist_(next)) return false;
    log_ = std::move(next);
    return true;
  }
  const std::string run_id_;
  mutable std::mutex mutex_;
  run_input_log log_;
  writer persist_;
  observer on_dispatch_;
  const std::size_t limit_;
};

} // namespace wuwe::agent::runtime
