#pragma once

#include <wuwe/agent/learning/adaptation_store.hpp>
#include <wuwe/agent/runtime/run_types.hpp>

namespace wuwe::agent::learning {

// The run is the durable source of truth. Import explicitly into an authorized
// learning store; never copy hidden reasoning, credentials or tool transcripts.
[[nodiscard]] inline std::vector<experience_record> feedback_experiences(
  const runtime::agent_run_record& run, const std::string& target) {
  if (target.empty())
    throw std::invalid_argument("Feedback requires a learning target");
  std::vector<experience_record> records;
  auto append =
    [&](const std::string& id, const runtime::human_feedback& feedback, std::string output) {
      // Encode the tuple without delimiter collisions. An empty source ID denotes
      // the final rating; validated interaction IDs are always nonempty.
      const auto key = nlohmann::json::array({ target, run.id, id }).dump();
      records.push_back({ .id = "feedback:" + key,
        .target = target,
        .source = "human",
        .source_run_id = run.id,
        .output = std::move(output),
        .expected_output =
          feedback.kind == feedback_kind::correction ? feedback.comment : std::string {},
        .feedback_type = feedback.kind,
        .feedback = feedback,
        .created_at = run.updated_at });
    };
  for (const auto& exchange : run.interactions)
    if (exchange.response.feedback)
      append(exchange.request.id, *exchange.response.feedback, exchange.request.prompt);
  if (run.feedback)
    append({}, *run.feedback, run.result.value("content", ""));
  return records;
}

inline void import_feedback(
  experience_store& store, const runtime::agent_run_record& run, const std::string& target) {
  for (auto& experience : feedback_experiences(run, target)) {
    if (store.get(experience.id)) {
      if (!store.update(std::move(experience)))
        throw std::runtime_error("Could not update feedback");
    }
    else {
      store.add(std::move(experience));
    }
  }
}
} // namespace wuwe::agent::learning
