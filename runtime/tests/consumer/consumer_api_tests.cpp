#include <wuwe/runtime/prompt_suggestion.hpp>
#include <wuwe/runtime/prompt_suggestion_client.hpp>
#include <wuwe/runtime/runtime_backend.hpp>
#include <wuwe/runtime/runtime_skills.hpp>
#include <QTemporaryDir>
#include <wuwe/runtime/runtime_session_migration.hpp>
#include <wuwe/runtime/runtime_agent_host_service.hpp>
#include <wuwe/agent/llm/llm_client.h>

#include <QCoreApplication>

#include <chrono>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <thread>

namespace {

class deterministic_client final : public wuwe::llm_client {
public:
  wuwe::llm_response complete(const wuwe::llm_request& request) override {
    return { .content = "consumer fixture response: " + request.messages.back().content };
  }
};

void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

void verifies_session_migration() {
  const QVariantList messages {
    QVariantMap {{ "role", "user" }, { "text", "hello" }},
    QVariantMap {{ "role", "tool" }, { "text", "hidden" }},
    QVariantMap {{ "role", "assistant" }, { "text", "answer" }},
  };
  const auto record = wuwe::runtime::session_migration::from_messages(
    "consumer-session", "Consumer", "consumer-conversation", messages);
  require(record.id == "consumer-session" && record.messages.size() == 2,
    "consumer session migration did not preserve the public message contract");
  const auto round_trip = wuwe::runtime::session_migration::to_messages(record);
  require(round_trip.size() == 2 && round_trip.at(1).toMap().value("content") == "answer",
    "consumer session migration round trip failed");
}

void verifies_prompt_suggestion_sdk() {
  using namespace wuwe::runtime;
  using state = wuwe::agent::runtime::agent_run_status;
  const auto decoded = prompt_suggestion_decoder::decode("Answer\n<wuwe-next>Ask again</wuwe-next>");
  require(decoded.content == "Answer" && decoded.suggestion == "Ask again", "decoder SDK contract");
  auto provider = std::make_shared<deterministic_client>();
  agent_host_service::executor execute = [provider](const auto& job, std::stop_token stop,
      const agent_host_service::event_sink&) {
    wuwe::llm_request request;
    request.messages.push_back({ .role = "user", .content = "hello\n<wuwe-next>Next</wuwe-next>" });
    if (!prompt_suggestions_requested(job))
      return agent_host_service::execution_result{state::completed, "plain", "ignored"};
    prepare_prompt_suggestions(request);
    require(request.messages.front().content == prompt_suggestion_instructions(), "provider prompt");
    prompt_suggestion_client client(provider);
    auto response = client.complete(request, stop);
    auto hint = client.take(response.content);
    return agent_host_service::execution_result{state::completed, std::move(response.content), std::move(hint)};
  };
  auto store = std::make_shared<wuwe::agent::runtime::in_memory_agent_run_store>();
  agent_host_service service(execute, store);
  for (bool enabled : {true, false}) {
    wuwe::agent::host::create_run_request job;
    job.input = {{"prompt", "hello"}};
    set_prompt_suggestions(job, enabled);
    const auto submitted = service.create_run({}, job);
    require(bool(submitted), "custom executor submission failed");
    const auto id = submitted.value_if()->run_id;
    bool completed = false;
    for (int attempt = 0; attempt < 100 && !completed; ++attempt) {
      const auto page = service.list_events({}, {id});
      require(bool(page), "custom executor event page failed");
      for (const auto& event : page.value_if()->events) {
        if (event.type != "assistant_message") continue;
        const auto hint = prompt_suggestion_from_event(event);
        require(enabled ? hint == "Next" : !hint, "custom executor hint contract");
        completed = true;
      }
      if (!completed) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    require(completed, "no final assistant event");
    const auto saved = store->load(id);
    require(saved && saved->result.at("content") == (enabled ? "consumer fixture response: hello" : "plain") &&
      !saved->result.contains("promptSuggestion"), "custom executor persisted a hint");
    agent_host_service reopened(execute, store);
    auto replay = reopened.list_events({}, {id});
    require(bool(replay), "cannot replay completed run");
    for (const auto& event : replay.value_if()->events)
      require(!prompt_suggestion_from_event(event), "replayed a transient suggestion");
  }
}

void verifies_host_run_and_event_cursor() {
  auto client = std::make_shared<deterministic_client>();
  wuwe::runtime::agent_host_service service(client);
  wuwe::agent::host::create_run_request request;
  request.context.application_id = "consumer-fixture";
  request.context.conversation_id = "consumer-conversation";
  request.input = {{ "prompt", "hello" }};
  const auto submitted = service.create_run({}, request);
  require(submitted && !submitted.value_if()->run_id.empty(),
    "consumer could not submit a Runtime Host run");

  const auto run_id = submitted.value_if()->run_id;
  wuwe::agent::host::run_view view;
  for (int attempt = 0; attempt < 100; ++attempt) {
    const auto current = service.get_run({}, { .run_id = run_id });
    require(static_cast<bool>(current), "consumer Runtime Host run disappeared");
    view = *current.value_if();
    if (view.status == wuwe::agent::runtime::agent_run_status::completed) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  require(view.status == wuwe::agent::runtime::agent_run_status::completed,
    "consumer Runtime Host run did not complete");
  require(view.result.at("content") == "consumer fixture response: hello",
    "consumer Runtime Host result was not preserved");

  std::uint64_t cursor = 0;
  std::size_t event_count = 0;
  for (;;) {
    const auto page = service.list_events({}, { .run_id = run_id, .after_sequence = cursor, .limit = 2 });
    require(page && page.value_if()->events.size() <= 2,
      "consumer event page exceeded the requested limit");
    for (const auto& event : page.value_if()->events) {
      require(event.sequence == ++cursor && event.run_id == run_id,
        "consumer event cursor was not monotonic");
      ++event_count;
    }
    if (!page.value_if()->has_more) break;
  }
  require(event_count >= 2 && cursor > 0,
    "consumer did not replay the durable Runtime event stream");
}

} // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  try {
    QTemporaryDir directory;
    wuwe::runtime::skill_manager skills(directory.path());
    require(skills.select("/review changes").snapshots.size() == 1,
      "installed Runtime missing bundled skill resources");
    verifies_prompt_suggestion_sdk();
    verifies_session_migration();
    verifies_host_run_and_event_cursor();
    std::cout << "Runtime Consumer API integration passed\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
