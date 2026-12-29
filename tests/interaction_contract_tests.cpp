#include <wuwe/agent/runtime/interaction_types.hpp>

#ifdef NLOHMANN_JSON_VERSION_MAJOR
#error "Interaction value types must not depend on JSON"
#endif

#include <type_traits>

namespace ar = wuwe::agent::runtime;
static_assert(std::is_aggregate_v<ar::interaction_request>);
static_assert(std::is_aggregate_v<ar::interaction_response>);

#include <wuwe/agent/runtime/interaction_tools.hpp>

#ifdef WUWE_AGENT_LEARNING_ADAPTATION_CORE_HPP
#error "The interaction contract must not pull in learning records"
#endif

#include <iostream>
#include <stdexcept>
#include <wuwe/agent/learning/adaptation_core.hpp>

namespace {
using kind = wuwe::agent::core::feedback_kind;
using json = nlohmann::json;
static_assert(std::is_same_v<kind, wuwe::agent::learning::feedback_kind>);

void check(bool ok, const char* message) {
  if (!ok)
    throw std::runtime_error(message);
}

void rejects(auto operation) {
  try {
    operation();
  }
  catch (const std::invalid_argument&) {
    return;
  }
  throw std::runtime_error("invalid interaction accepted");
}

void typed_replies() {
  const ar::interaction_request question { .id = "q", .questions = { { "Store?", { "A", "B" } } } };
  const ar::interaction_request proposal {
    .id = "p", .kind = ar::interaction_kind::confirmation, .prompt = "Use A?"
  };
  const ar::interaction_request review {
    .id = "r", .kind = ar::interaction_kind::feedback, .prompt = "Review this"
  };
  const auto answer = ar::replies::answer(question, { { { "A" } } });
  check(
    json(answer) == json::parse(R"({"action":"answer","answers":[{"selected":["A"],"text":""}]})"),
    "answer wire format changed");
  const ar::interaction_exchange cases[] { { question, answer },
    { proposal, ar::replies::confirm(proposal) },
    { proposal, ar::replies::revise(proposal, "Use B") },
    { review, ar::replies::feedback(review, { kind::correction, "Fix spelling" }) },
    { review, ar::replies::decline(review) } };
  for (const auto& exchange : cases)
    check(json(exchange).get<ar::interaction_exchange>() == exchange, "exchange round trip");
  check(ar::make_human_feedback("correction", "Fix spelling") == *cases[3].response.feedback,
    "feedback construction disagrees with typed reply");
  rejects([] { (void)ar::make_human_feedback("outcome", "automatic"); });
  rejects([] { (void)ar::make_human_feedback("unknown"); });
  rejects([] { (void)ar::make_human_feedback("preference"); });
  rejects([&] { (void)ar::replies::confirm(question); });
  rejects([&] { (void)ar::replies::answer(question, { { { "unknown" } } }); });
  rejects([&] { (void)ar::replies::revise(proposal, "  "); });
  rejects([&] { (void)ar::replies::feedback(review, { kind::outcome, "automatic" }); });
  rejects([&] { (void)ar::replies::feedback(review, { kind::preference, {} }); });
  rejects([] {
    (void)json::parse(R"({"action":"answer","answers":[]})").get<ar::interaction_response>();
  });
  auto malformed = answer;
  malformed.revision = "unrelated";
  rejects([&] { (void)json(malformed); });
}

void exchange_validation() {
  const ar::interaction_request question { .id = "q", .questions = { { "Pick", { "A", "B" } } } };
  const ar::interaction_request review {
    .id = "r", .kind = ar::interaction_kind::feedback, .prompt = "Review"
  };
  // Each half is valid by itself, but the answer must match this specific request.
  for (const auto& reply : { ar::interaction_response { .answers = { { { "C" } } } },
         ar::replies::feedback(review, { kind::positive }) }) {
    const json wire = { { "request", question }, { "response", reply } };
    rejects([&] { (void)wire.get<ar::interaction_exchange>(); });
    rejects([&] { (void)json(ar::interaction_exchange { question, reply }); });
    rejects([&] { ar::validate(question, reply); });
  }
  auto exchange = ar::interaction_exchange { review,
    ar::replies::feedback(review, { kind::correction, "Fix spelling" }) };
  auto wire = json(exchange);
  wire["response"]["feedback"]["comment"] = "";
  rejects([&] { (void)wire.get<ar::interaction_exchange>(); });
  exchange.response.feedback->comment.clear();
  rejects([&] { (void)json(exchange); });
  rejects([&] { ar::validate(exchange.response); });
  rejects([&] { ar::validate(exchange.request, exchange.response); });
}

void limits_match_schema() {
  using limits = ar::interaction_limits;
  const auto tools = ar::interaction_tools {}.descriptors();
  const auto& questions = tools.front().input_schema.at("properties").at("questions");
  const auto& fields = questions.at("items").at("properties");
  check(questions.at("maxItems") == limits::max_questions &&
          fields.at("prompt").at("maxLength") == limits::max_question_bytes &&
          fields.at("choices").at("maxItems") == limits::max_choices &&
          fields.at("choices").at("items").at("maxLength") == limits::max_choice_bytes,
    "tool schema and domain limits differ");
  const ar::interaction_request question { .id = "q", .questions = { { "Text?" } } };
  std::string text(limits::max_response_bytes - 3, 'a');
  text += "\xe4\xb8\xad";
  (void)ar::replies::answer(question, { { {}, text } });
  rejects([&] { (void)ar::replies::answer(question, { { {}, text + "x" } }); });
}
} // namespace

int main() {
  try {
    typed_replies();
    exchange_validation();
    limits_match_schema();
    return 0;
  }
  catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
