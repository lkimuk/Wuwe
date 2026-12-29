#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>
#include <wuwe/agent/core/feedback.hpp>

namespace wuwe::agent::runtime {

// Text limits are UTF-8 bytes. A model-facing schema is only a first check.
struct interaction_limits {
  static constexpr std::size_t max_id_bytes = 128;
  static constexpr std::size_t max_questions = 4;
  static constexpr std::size_t min_choices = 2;
  static constexpr std::size_t max_choices = 8;
  static constexpr std::size_t max_choice_bytes = 256;
  static constexpr std::size_t max_question_bytes = 2048;
  static constexpr std::size_t max_prompt_bytes = 8192;
  static constexpr std::size_t max_response_bytes = 4096;
  static constexpr std::size_t max_arguments_bytes = 65536;
};

// These requests collect intent, never authority. Approval identities and
// continuation tokens deliberately do not occur in the public contract.
enum class interaction_kind { question, confirmation, feedback };

struct question {
  std::string prompt;
  std::vector<std::string> choices; // Empty for a free-text question.
  bool multiple {};
  bool allow_other {};
  std::string recommended;
  bool operator==(const question&) const = default;
};

struct interaction_request {
  std::string id;
  interaction_kind kind {};
  std::vector<question> questions;
  std::string prompt; // Proposal or feedback prompt.
  bool operator==(const interaction_request&) const = default;
};

struct question_answer {
  std::vector<std::string> selected;
  std::string text;
  bool operator==(const question_answer&) const = default;
};

struct human_feedback {
  core::feedback_kind kind {};
  std::string comment;
  bool operator==(const human_feedback&) const = default;
};

struct interaction_response {
  enum class action { answer, confirm, revise, decline, feedback };
  action decision {};
  std::vector<question_answer> answers; // Same order as the questions.
  std::string revision;
  std::optional<human_feedback> feedback;
  bool operator==(const interaction_response&) const = default;
};

struct interaction_exchange {
  interaction_request request;
  interaction_response response;
  bool operator==(const interaction_exchange&) const = default;
};

} // namespace wuwe::agent::runtime
