#pragma once

#include <algorithm>
#include <initializer_list>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include <wuwe/agent/runtime/interaction_types.hpp>

namespace wuwe::agent::runtime {

namespace interaction_detail {
inline void require(bool condition) {
  if (!condition)
    throw std::invalid_argument("Invalid human interaction");
}
inline void text(const std::string& s, std::size_t limit, bool optional = false) {
  if (optional && s.empty())
    return;
  require(s.size() <= limit && s.find_first_not_of(" \t\r\n") != std::string::npos &&
          s.find('\0') == std::string::npos);
  // Direct C++ callers must satisfy the same UTF-8 contract as wire callers.
  try {
    (void)nlohmann::json(s).dump();
  }
  catch (const nlohmann::json::exception&) {
    require(false);
  }
}
inline void fields(const nlohmann::json& j, std::initializer_list<std::string_view> names) {
  require(j.is_object());
  for (auto it = j.begin(); it != j.end(); ++it)
    require(std::find(names.begin(), names.end(), it.key()) != names.end());
}
} // namespace interaction_detail

inline void validate(const human_feedback& f) {
  using enum core::feedback_kind;
  interaction_detail::require(
    f.kind == positive || f.kind == negative || f.kind == correction || f.kind == preference);
  interaction_detail::text(
    f.comment, interaction_limits::max_response_bytes, f.kind == positive || f.kind == negative);
}

[[nodiscard]] inline human_feedback make_human_feedback(
  std::string_view kind, std::string comment = {}) {
  using enum core::feedback_kind;
  for (const auto value : { positive, negative, correction, preference }) {
    if (kind == core::to_string(value)) {
      human_feedback result { value, std::move(comment) };
      validate(result);
      return result;
    }
  }
  throw std::invalid_argument("Unknown human feedback kind");
}

inline void validate(const interaction_request& r) {
  using namespace interaction_detail;
  text(r.id, interaction_limits::max_id_bytes);
  if (r.kind != interaction_kind::question) {
    require((r.kind == interaction_kind::confirmation || r.kind == interaction_kind::feedback) &&
            r.questions.empty());
    text(r.prompt, interaction_limits::max_prompt_bytes);
    return;
  }
  require(r.prompt.empty() && !r.questions.empty() &&
          r.questions.size() <= interaction_limits::max_questions);
  for (const auto& q : r.questions) {
    text(q.prompt, interaction_limits::max_question_bytes);
    require(q.choices.size() <= interaction_limits::max_choices &&
            (q.choices.empty() || q.choices.size() >= interaction_limits::min_choices));
    require(!q.choices.empty() || (!q.multiple && !q.allow_other));
    std::set<std::string_view> unique;
    for (const auto& choice : q.choices) {
      text(choice, interaction_limits::max_choice_bytes);
      require(unique.insert(choice).second);
    }
    require(q.recommended.empty() || unique.contains(q.recommended));
  }
}

namespace interaction_detail {
// Nested feedback is checked by its own codec, or explicitly by public validate().
inline void validate_payload(const interaction_response& a) {
  using enum interaction_response::action;
  require((a.decision == answer) == !a.answers.empty());
  require((a.decision == revise) == !a.revision.empty());
  require((a.decision == feedback) == a.feedback.has_value());
  switch (a.decision) {
    case answer:
      require(a.answers.size() <= interaction_limits::max_questions);
      for (const auto& item : a.answers) {
        require(!item.selected.empty() || !item.text.empty());
        require(item.selected.size() <= interaction_limits::max_choices);
        text(item.text, interaction_limits::max_response_bytes, true);
        std::set<std::string_view> unique;
        for (const auto& choice : item.selected) {
          text(choice, interaction_limits::max_choice_bytes);
          require(unique.insert(choice).second);
        }
      }
      return;
    case revise:
      text(a.revision, interaction_limits::max_response_bytes);
      return;
    case feedback:
    case confirm:
    case decline:
      return;
  }
  throw std::invalid_argument("Invalid interaction action");
}

// Both components have their own validators. This checks only their relationship.
inline void validate_match(const interaction_request& r, const interaction_response& a) {
  using enum interaction_response::action;
  if (a.decision == decline)
    return;
  if (r.kind == interaction_kind::confirmation) {
    require(a.decision == confirm || a.decision == revise);
    return;
  }
  if (r.kind == interaction_kind::feedback) {
    require(a.decision == feedback);
    return;
  }
  require(a.decision == answer && r.questions.size() == a.answers.size());
  for (std::size_t i = 0; i < r.questions.size(); ++i) {
    const auto& q = r.questions[i];
    const auto& item = a.answers[i];
    const auto count = item.selected.size() + (item.text.empty() ? 0u : 1u);
    require(q.multiple || count == 1);
    require(item.text.empty() || q.choices.empty() || q.allow_other);
    for (const auto& choice : item.selected)
      require(std::find(q.choices.begin(), q.choices.end(), choice) != q.choices.end());
  }
}

} // namespace interaction_detail

inline void validate(const interaction_response& a) {
  interaction_detail::validate_payload(a);
  if (a.feedback)
    validate(*a.feedback);
}

inline void validate(const interaction_request& r, const interaction_response& a) {
  validate(r);
  validate(a);
  interaction_detail::validate_match(r, a);
}

// Request-bound builders keep aggregate initialization available to existing clients.
namespace interaction_detail {
inline interaction_response checked(
  const interaction_request& request, interaction_response value) {
  validate(request, value);
  return value;
}
} // namespace interaction_detail

namespace replies {
[[nodiscard]] inline interaction_response answer(
  const interaction_request& request, std::vector<question_answer> answers) {
  return interaction_detail::checked(request, { .answers = std::move(answers) });
}
[[nodiscard]] inline interaction_response confirm(const interaction_request& request) {
  return interaction_detail::checked(
    request, { .decision = interaction_response::action::confirm });
}
[[nodiscard]] inline interaction_response revise(
  const interaction_request& request, std::string instructions) {
  return interaction_detail::checked(request,
    { .decision = interaction_response::action::revise, .revision = std::move(instructions) });
}
[[nodiscard]] inline interaction_response feedback(
  const interaction_request& request, human_feedback value) {
  return interaction_detail::checked(
    request, { .decision = interaction_response::action::feedback, .feedback = std::move(value) });
}
[[nodiscard]] inline interaction_response decline(const interaction_request& request) {
  return interaction_detail::checked(
    request, { .decision = interaction_response::action::decline });
}
} // namespace replies

inline std::string to_string(interaction_kind kind) {
  switch (kind) {
    case interaction_kind::question:
      return "question";
    case interaction_kind::confirmation:
      return "confirmation";
    case interaction_kind::feedback:
      return "feedback";
  }
  throw std::invalid_argument("Invalid interaction kind");
}

inline void to_json(nlohmann::json& j, const question& q) {
  j = { { "prompt", q.prompt },
    { "choices", q.choices },
    { "multiple", q.multiple },
    { "allowOther", q.allow_other },
    { "recommended", q.recommended } };
}
inline void from_json(const nlohmann::json& j, question& q) {
  interaction_detail::fields(j, { "prompt", "choices", "multiple", "allowOther", "recommended" });
  q = { j.at("prompt").get<std::string>(),
    j.value("choices", std::vector<std::string> {}),
    j.value("multiple", false),
    j.value("allowOther", false),
    j.value("recommended", "") };
}
inline void to_json(nlohmann::json& j, const interaction_request& r) {
  validate(r);
  j = { { "id", r.id }, { "kind", to_string(r.kind) } };
  if (r.kind == interaction_kind::question)
    j["questions"] = r.questions;
  else
    j["prompt"] = r.prompt;
}
inline void from_json(const nlohmann::json& j, interaction_request& r) {
  const auto kind = j.at("kind").get<std::string>();
  interaction_detail::require(kind == "question" || kind == "confirmation" || kind == "feedback");
  r = { j.at("id").get<std::string>(),
    kind == "question"       ? interaction_kind::question
    : kind == "confirmation" ? interaction_kind::confirmation
                             : interaction_kind::feedback,
    j.value("questions", std::vector<question> {}),
    j.value("prompt", "") };
  validate(r);
}
inline void to_json(nlohmann::json& j, const human_feedback& f) {
  validate(f);
  j = { { "kind", core::to_string(f.kind) }, { "comment", f.comment } };
}
inline void from_json(const nlohmann::json& j, human_feedback& f) {
  interaction_detail::fields(j, { "kind", "comment" });
  f = make_human_feedback(j.at("kind").get<std::string>(), j.value("comment", ""));
}
inline void to_json(nlohmann::json& j, const question_answer& a) {
  j = { { "selected", a.selected }, { "text", a.text } };
}
inline void from_json(const nlohmann::json& j, question_answer& a) {
  interaction_detail::fields(j, { "selected", "text" });
  a = { j.value("selected", std::vector<std::string> {}), j.value("text", "") };
}
inline void to_json(nlohmann::json& j, const interaction_response& a) {
  using enum interaction_response::action;
  interaction_detail::validate_payload(a);
  nlohmann::json result = nlohmann::json::object();
  switch (a.decision) {
    case answer:
      result["action"] = "answer";
      break;
    case confirm:
      result["action"] = "confirm";
      break;
    case revise:
      result["action"] = "revise";
      break;
    case decline:
      result["action"] = "decline";
      break;
    case feedback:
      result["action"] = "feedback";
      break;
  }
  if (!a.answers.empty())
    result["answers"] = a.answers;
  if (!a.revision.empty())
    result["revision"] = a.revision;
  if (a.feedback)
    result["feedback"] = *a.feedback;
  j = std::move(result);
}
inline void from_json(const nlohmann::json& j, interaction_response& a) {
  using enum interaction_response::action;
  const auto action = j.at("action").get<std::string>();
  a = {};
  if (action == "answer") {
    interaction_detail::fields(j, { "action", "answers" });
    j.at("answers").get_to(a.answers);
  }
  else if (action == "revise") {
    interaction_detail::fields(j, { "action", "revision" });
    a.decision = revise;
    j.at("revision").get_to(a.revision);
  }
  else if (action == "feedback") {
    interaction_detail::fields(j, { "action", "feedback" });
    a.decision = feedback;
    a.feedback = j.at("feedback").get<human_feedback>();
  }
  else {
    interaction_detail::fields(j, { "action" });
    interaction_detail::require(action == "confirm" || action == "decline");
    a.decision = action == "confirm" ? confirm : decline;
  }
  interaction_detail::validate_payload(a);
}
inline void to_json(nlohmann::json& j, const interaction_exchange& x) {
  nlohmann::json result = { { "request", x.request }, { "response", x.response } };
  interaction_detail::validate_match(x.request, x.response);
  j = std::move(result);
}
inline void from_json(const nlohmann::json& j, interaction_exchange& x) {
  j.at("request").get_to(x.request);
  j.at("response").get_to(x.response);
  interaction_detail::validate_match(x.request, x.response);
}

} // namespace wuwe::agent::runtime
