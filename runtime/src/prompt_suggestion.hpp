// Adapted from ReArk PromptSuggestion (1adb583) for the Wuwe Runtime SDK.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace wuwe::agent::host {
struct host_event;
struct create_run_request;
} // namespace wuwe::agent::host

namespace wuwe::runtime {

// All strings are UTF-8. A suggestion is editable text, never a command or approval.
struct prompt_suggestion_result {
  std::string content;
  std::optional<std::string> suggestion;
};

[[nodiscard]] std::string_view prompt_suggestion_instructions() noexcept;
void set_prompt_suggestions(agent::host::create_run_request& request, bool enabled);
[[nodiscard]] bool prompt_suggestions_requested(const agent::host::create_run_request& request);
void set_prompt_suggestion(agent::host::host_event& event, std::string_view text);
[[nodiscard]] std::optional<std::string> prompt_suggestion_from_event(
  const agent::host::host_event& event);

// One instance per model attempt. Discard on retry/cancel. Only column-zero
// trailer lines outside Markdown fences are reserved.
class prompt_suggestion_decoder final {
public:
  [[nodiscard]] static prompt_suggestion_result decode(std::string_view response);
  [[nodiscard]] std::string feed(std::string_view chunk);
  // Call once. Append result.content to the visible deltas already returned by feed().
  [[nodiscard]] prompt_suggestion_result finish();

private:
  enum class line_state { prefix, body, trailer };
  void end_line(std::string& out);
  void begin_body(std::string& out);
  void consume(char c, std::string& out);

  line_state line_ = line_state::prefix;
  std::string utf8_tail_, prefix_, separator_, pending_;
  bool has_body_ = false;
  bool cr_ = false;
  struct {
    char marker = 0;
    std::size_t length = 0;
    char run = 0;
    std::size_t count = 0;
    bool ended = false;
    bool info = false;
  } fence_;
};

} // namespace wuwe::runtime
