#include "runtime_agent_host_service.hpp"
#include <wuwe/agent/llm/scripted_llm_client.hpp>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>

namespace {
using namespace std::chrono_literals;
namespace ar = wuwe::agent::runtime;
namespace api = wuwe::agent::host;
using Host = wuwe::runtime::agent_host_service;
using Status = ar::agent_run_status;
using Model = wuwe::agent::llm::scripted_llm_client;
void check(bool ok, const char* why) { if (!ok) throw std::runtime_error(why); }

api::run_view finished(Host& host, const std::string& id) {
  const auto end = std::chrono::steady_clock::now() + 5s;
  do {
    const auto view = host.get_run({}, {id});
    check(bool(view), "run disappeared");
    if (ar::terminal(view.value_if()->status)) return *view.value_if();
    std::this_thread::yield();
  } while (std::chrono::steady_clock::now() < end);
  throw std::runtime_error("run did not terminate");
}

struct PlanOperations {
  int calls = 0;
  std::string name = "work";
  std::vector<wuwe::agent::tools::tool_descriptor> descriptors() const {
    return {
      { .name = name, .description = "Count calls", .input_schema = { { "type", "object" } } }
    };
  }
  wuwe::llm_tool_result invoke(const wuwe::agent::tools::tool_invocation& invocation) {
    ++calls;
    if (invocation.call_id == "fail")
      return { .error_code = std::make_error_code(std::errc::io_error) };
    return { .content = "ok" };
  }
};

void plan_execution_boundaries() {
  using call = wuwe::llm_tool_call;
  const call begin {
    "start", "update_plan", R"({"action":"start","goal":"Check","steps":["Work","Report"]})"
  };
  const call complete { "first", "update_plan", R"({"action":"complete","step":1,"result":"ok"})" };
  const call work { "work", "work", "{}" };
  const wuwe::runtime::agent_host_options options { .max_tool_rounds = 3,
    .planning = { .enabled = true } };
  api::create_run_request job;
  job.context.run_id = "boundaries";
  job.context.conversation_id = "chat";
  job.input = { { "prompt", "work" } };
  for (auto batch : { std::vector<call> { work, complete },
         std::vector<call> { complete, work },
         std::vector<call> { complete, { "second", "update_plan", complete.arguments_json } } }) {
    auto model = std::make_shared<Model>();
    auto ops = std::make_shared<PlanOperations>();
    auto store = std::make_shared<ar::in_memory_agent_run_store>();
    model->push({ .response = { .tool_calls = { begin } } });
    model->push({ .response = { .tool_calls = batch } });
    Host host(options, model, wuwe::compose_tool_providers(ops), {}, store);
    check(bool(host.create_run({}, job)) && finished(host, "boundaries").status == Status::failed &&
            ops->calls == 0 && store->load("boundaries")->admitted_tool_results.size() == 1,
      "mixed plan batch ran");
  }
  for (const auto* state : { "complete", "skip", "failed", "blocked" }) {
    auto model = std::make_shared<Model>();
    auto ops = std::make_shared<PlanOperations>();
    const auto args = nlohmann::json { { "action", state }, { "step", 2 }, { "result", "done" } };
    for (auto step : { begin, complete, call { "last", "update_plan", args.dump() }, work })
      model->push({ .response = { .tool_calls = { step } } });
    model->push({ .response = { .content = "summary" } });
    Host host(options, model, wuwe::compose_tool_providers(ops));
    check(bool(host.create_run({}, job)) &&
            finished(host, "boundaries").status == Status::completed && ops->calls == 0 &&
            model->requests().back().tools.empty(),
      "inactive plan expanded the budget");
  }
  {
    auto model = std::make_shared<Model>();
    auto ops = std::make_shared<PlanOperations>();
    auto store = std::make_shared<ar::in_memory_agent_run_store>();
    for (auto step : { begin,
           call { "fail", "work", "{}" },
           complete,
           work,
           call { "retry", "update_plan", complete.arguments_json } })
      model->push({ .response = { .tool_calls = { step } } });
    model->push({ .response = { .content = "answer" } });
    model->push({ .response = { .content = "final" } });
    Host host(options, model, wuwe::compose_tool_providers(ops), {}, store);
    check(
      bool(host.create_run({}, job)) && finished(host, "boundaries").status == Status::completed,
      "active plan did not receive its extra window");
    const auto record = store->load("boundaries");
    check(
      ops->calls == 2 && !record->admitted_tool_results.at("first").outcome.succeeded() &&
        record->admitted_tool_results.at("retry").outcome.metadata.at("evidence_call_id") == "work",
      "failed operation advanced plan or retry evidence lost");
  }
  {
    auto model = std::make_shared<Model>();
    auto ops = std::make_shared<PlanOperations>();
    ops->name = "update_plan";
    model->push({ .response = { .tool_calls = { begin } } });
    model->push({ .response = { .content = "done" } });
    Host host(options, model, wuwe::compose_tool_providers(ops));
    check(bool(host.create_run({}, job)) &&
            finished(host, "boundaries").status == Status::completed && ops->calls == 1,
      "extension tool shadowed");
    const auto page = host.list_events({}, { "boundaries" });
    check(page && std::none_of(page.value_if()->events.begin(),
                    page.value_if()->events.end(),
                    [](const auto& event) {
                      return event.type == "plan_updated" || event.type == "plan_update_rejected";
                    }),
      "extension outcome interpreted as a planning event");
  }
}

} // namespace

int main() {
  try {
    plan_execution_boundaries();
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
