#include "runtime_plan.hpp"
#include "runtime_plan_projection.hpp"
#include <wuwe/agent/tools/json_schema.hpp>

#include <iostream>
#include <stdexcept>

namespace {
using namespace wuwe::runtime::plans;
using json = nlohmann::json;

void check(bool ok, const char* message) {
  if (!ok)
    throw std::runtime_error(message);
}

void transitions() {
  plan_tool plan;
  auto send = [&](json input) {
    return plan.invoke({ .name = plan_tool::name, .arguments_json = input.dump() }).succeeded();
  };
  const json start = {
    { "action", "start" }, { "goal", "Check a change" }, { "steps", { "Read", "Edit", "Verify" } }
  };
  check(!send({ { "action", "start" }, { "goal", "x" }, { "steps", { "only" } } }), "single step");
  check(
    !send({ { "action", "start" }, { "goal", "x" }, { "steps", { "A", " \t " } } }), "blank title");
  check(!plan.progress().started() && send(start) && plan.progress().running(), "start");
  const auto original = snapshot(plan.progress());
  check(plan.descriptors().front().requires_own_round, "missing batch isolation");
  check(!send(start) &&
          !send({ { "action", "complete" }, { "step", 2 }, { "result", "skipped first" } }) &&
          !send({ { "action", "complete" }, { "step", 1 } }) &&
          snapshot(plan.progress()) == original,
    "out of order or unverified change");
  check(send({ { "action", "complete" }, { "step", 1 }, { "result", "file read" } }), "advance");
  check(send({ { "action", "blocked" }, { "step", 2 }, { "result", "missing file" } }) &&
          !plan.progress().running(),
    "block");
  check(!send({ { "action", "complete" }, { "step", 2 }, { "result", "ignored blocker" } }),
    "blocked step advanced");
  const auto blocked = snapshot(plan.progress());
  check(!send({ { "action", "revise" },
          { "step", 2 },
          { "steps", { "A", "B", "C", "D", "E", "F", "G", "H" } } }) &&
          snapshot(plan.progress()) == blocked,
    "non-atomic oversize revision");
  check(send({ { "action", "revise" }, { "step", 2 }, { "steps", { "Alternative", "Test" } } }) &&
          snapshot(plan.progress())["steps"][0] == blocked["steps"][0],
    "revision lost prefix");
  check(send({ { "action", "skip" }, { "step", 2 }, { "result", "not needed" } }) &&
          plan.progress().running(),
    "skip stalled plan");
  check(send({ { "action", "failed" }, { "step", 3 }, { "result", "tests failed" } }) &&
          !plan.progress().running(),
    "failure");
  plan_tool resumed;
  check(resumed.restore(snapshot(plan.progress())) &&
          snapshot(resumed.progress()) == snapshot(plan.progress()),
    "restore");
  auto corrupted = original;
  corrupted["steps"][1]["status"] = "running";
  check(!resumed.restore(corrupted) && snapshot(resumed.progress()) == snapshot(plan.progress()),
    "two active steps accepted");
  corrupted = original;
  corrupted["steps"][0]["output"] = "private";
  corrupted["metadata"] = "private";
  check(project(corrupted) == project(original) && !project(original).isEmpty(),
    "private data projected");
}

void contracts() {
  using wuwe::agent::planning::plan_step_status;
  task_progress state;
  check(!state.revise(0, { "a", "b" }) && state.start("goal", { "a", "b" }), "start contract");
  check(!state.finish(0, plan_step_status::completed) &&
          !state.finish(1, plan_step_status::pending) &&
          state.finish(1, plan_step_status::skipped) && state.current() == 2 &&
          state.finish(2, plan_step_status::completed) && !state.current() && !state.running() &&
          !state.revise(2, { "again" }),
    "linear progression");
  check(!task_progress::restore(
          "goal", { { "a", plan_step_status::completed }, { "b", plan_step_status::pending } }),
    "missing current");
  plan_tool tool;
  check(!tool.descriptors().front().input_schema.contains("oneOf"), "non-portable provider schema");
  const auto& schema = plan_tool::action_schema();
  auto valid = [&](const json& input) {
    return wuwe::agent::tools::json_schema_validator {}.validate(input, schema).valid();
  };
  check(!valid({ { "action", "start" }, { "steps", { "a", "b" } } }) &&
          !valid({ { "action", "revise" }, { "step", 1 } }) &&
          !valid({ { "action", "complete" }, { "step", 1 } }) &&
          !valid({ { "action", "start" }, { "goal", "x" }, { "steps", { "a" } } }) &&
          valid({ { "action", "revise" }, { "step", 2 }, { "steps", { "a" } } }),
    "action requirements not in schema");
  const std::string scalar = "\xF0\xA0\x80\x80";
  std::string title;
  for (int i = 0; i < title_limit; ++i)
    title += scalar;
  json start = { { "action", "start" }, { "goal", title }, { "steps", { title, "verify" } } };
  auto invoke = [&](const json& input) {
    return tool.invoke({ .name = plan_tool::name, .arguments_json = input.dump() });
  };
  auto tooLong = start;
  tooLong["goal"] = title + scalar;
  check(
    !valid(tooLong) && !invoke(tooLong).succeeded() && valid(start) && invoke(start).succeeded(),
    "Unicode length mismatch");
  auto stored = snapshot(tool.progress());
  check(decode(stored) && project(stored)["goal"].toString().toStdString() == title,
    "Unicode snapshot");
  auto map = project(stored);
  map["private"] = true;
  check(project(QJsonObject::fromVariantMap(map)) == project(stored), "session whitelist");
  stored["steps"][0]["title"] = "a\nb";
  check(!decode(stored), "multiline snapshot");
  const json claim = { { "action", "complete" }, { "step", 1 }, { "result", "passed" } };
  tool.observe("failed", false);
  check(!invoke(claim).succeeded() && tool.progress().current() == 1, "failed tool advanced plan");
  tool.observe("readback", true);
  const auto done = invoke(claim);
  check(done.succeeded() && done.metadata.at("evidence_call_id") == "readback" &&
          done.data.dump().find("readback") == std::string::npos,
    "missing or leaked evidence");
  const auto reported =
    invoke({ { "action", "complete" }, { "step", 2 }, { "result", "summarized" } });
  check(reported.succeeded() && reported.metadata.at("completion_basis") == "reported" &&
          !reported.metadata.contains("evidence_call_id"),
    "previous step evidence leaked");
}
} // namespace

int main() {
  try {
    transitions();
    contracts();
    return 0;
  }
  catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
