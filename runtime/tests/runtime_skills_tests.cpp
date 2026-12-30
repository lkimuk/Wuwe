#include "runtime_agent_host_service.hpp"
#include "runtime_backend.hpp"
#include "runtime_extension.hpp"
#include "runtime_skills.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QThread>
#include <atomic>
#include <iostream>
#include <wuwe/agent/runtime/sqlite_agent_run_store.hpp>

namespace {
using namespace wuwe;
using namespace wuwe::runtime;
namespace ar = wuwe::agent::runtime;
void check(bool ok, const char* reason) {
  if (!ok)
    throw std::runtime_error(reason);
}
void wait(auto condition) {
  QElapsedTimer timer;
  timer.start();
  while (!condition()) {
    QCoreApplication::processEvents();
    QThread::msleep(5);
    check(timer.elapsed() < 5000, "timed out");
  }
}
void write(const QString& path, const QByteArray& bytes) {
  QFile file(path);
  check(QDir().mkpath(QFileInfo(file).absolutePath()) && file.open(QIODevice::WriteOnly) &&
          file.write(bytes) == bytes.size(),
    "fixture");
}
QVariantMap get(const skill_manager& manager, const QString& command) {
  for (const auto& item : manager.items())
    if (item.toMap()["command"] == command)
      return item.toMap();
  throw std::runtime_error(("Missing /" + command + ": " + manager.warning()).toStdString());
}
QVariantMap weekly() {
  return { { "name", "周报" },
    { "command", "weekly" },
    { "description", "weekly report" },
    { "autoMatch", true },
    { "keywords", "周报,weekly report" },
    { "tools", "local_time" },
    { "body", "FIRST PRIVATE METHOD" } };
}
void catalog() {
  QTemporaryDir data, workspace;
  skill_manager manager(data.path());
  for (const auto* command :
    { "review", "design", "debug", "read", "write", "plan", "skill-creator" })
    check(get(manager, command)["enabled"].toBool(), "builtin missing");
  check(manager.select("帮我创建一个周报 Skill").creator &&
          manager.select("帮我创建一个周报技能").creator &&
          manager.select("/skill-creator").creator,
    "creator routing");
  check(manager.select("ordinary chat").snapshots.empty(), "ordinary chat activated skills");
  auto selected = manager.select("/review check this");
  check(selected.prompt == "check this" && selected.snapshots.size() == 1, "explicit command");
  auto builtin = skills::thaw(data.path(), QString::fromStdString(selected.snapshots.front()));
  check(agent::core::trusted_for_system_message(builtin->provenance().trust), "built-in trust");
  auto draft = weekly();
  draft["command"] = "review";
  check(!manager.publish(draft).isEmpty(), "shadowed built-in");
  draft["command"] = "../bad";
  check(!manager.publish(draft).isEmpty(), "invalid command");
  check(manager.publish(weekly()).isEmpty(), "publish");
  auto old = get(manager, "weekly");
  check(manager.select("写周报").command == "weekly" &&
          manager.select("/write 周报").command == "write",
    "match priority");
  auto next = old;
  next["body"] = "Updated";
  check(
    manager.publish(next).isEmpty() && !manager.publish(old).isEmpty(), "optimistic version check");
  skill_manager reopened(data.path());
  check(get(reopened, "weekly")["version"] == "1.0.1" &&
          reopened.history("personal.weekly").size() == 2,
    "history");
  auto url = QUrl::fromLocalFile(data.filePath("report.md"));
  check(reopened.exportFile("personal.weekly", url).isEmpty(), "export");
  auto imported = reopened.importFile(url);
  check(
    imported["body"] == "Updated" && imported["tools"] == "local_time" && !imported.contains("id"),
    "round trip");
  const auto root = workspace.filePath(".wuwe/skills/review/");
  write(root + "SKILL.md", "---\nname: Review\ndescription: demo\n---\nproject method");
  write(root + "templates/out.md", "OUTPUT TEMPLATE");
  auto folderImport = reopened.importFile(QUrl::fromLocalFile(root + "SKILL.md"));
  check(folderImport["command"] == "review" &&
          folderImport["body"].toString().contains("OUTPUT TEMPLATE"),
    "import SKILL.md");
  reopened.setWorkspace(workspace.path());
  auto p = get(reopened, "project-review");
  check(!p["enabled"].toBool() && p["body"].toString().contains("OUTPUT TEMPLATE"),
    "review before enabling");
  check(!reopened.select("/project-review text").error.isEmpty(), "untrusted activation");
  check(
    reopened.setEnabled(p["id"].toString(), p["revision"].toString(), true).isEmpty(), "enable");
  check(!reopened.select("/project-review text").snapshots.empty(), "authorized project");
  write(root + "templates/out.md", "REPLACEMENT");
  check(!reopened.select("/project-review text").error.isEmpty(),
    "resource change did not revoke approval");
  reopened.setWorkspace({});
  check(!reopened.select("/project-review text").error.isEmpty(), "leaked workspace skill");
  auto latest = get(reopened, "weekly");
  check(reopened.remove("personal.weekly", latest["revision"].toString()).isEmpty() &&
          reopened.match("写周报").isEmpty(),
    "remove");
  write(data.filePath("skills/index.json"), "{");
  reopened.refresh();
  check(!reopened.publish(weekly()).isEmpty() && !reopened.warning().isEmpty(),
    "corrupt index overwritten");
}

struct model final : llm_client {
  std::atomic_int calls {};
  llm_response complete(const llm_request& request) override {
    const auto& first = request.messages.front();
    check(first.context_source == llm_context_source::skill && first.role == "user" &&
            first.content == "FIRST PRIVATE METHOD",
      "wrong skill or trust");
    check(request.tools.size() == 1 && request.tools.front().name == "local_time", "tool scope");
    if (!calls++)
      return { .tool_calls = { { .id = "t1", .name = "local_time", .arguments_json = "{}" } } };
    check(request.messages.back().role == "tool", "missing tool exchange");
    return { .content = "result" };
  }
};
struct provider {
  mutable std::atomic_int count {};
  std::vector<agent::tools::tool_descriptor> descriptors() const {
    return { { .name = "local_time",
               .description = "time",
               .input_schema = { { "type", "object" } },
               .approval = agent::tools::tool_approval_mode::always },
      { .name = "other", .description = "other", .input_schema = { { "type", "object" } } } };
  }
  llm_tool_result invoke(const agent::tools::tool_invocation& tool) const {
    check(tool.name == "local_time", "unexpected tool");
    ++count;
    return { .content = "ok" };
  }
};
void resume(bool corrupt) {
  QTemporaryDir data;
  skill_manager manager(data.path());
  check(manager.publish(weekly()).isEmpty(), "publish");
  auto selected = manager.select("/weekly data");
  check(selected.snapshots.size() == 1, "snapshot");
  auto client = std::make_shared<model>();
  auto tool = std::make_shared<provider>();
  auto tools = compose_tool_providers(tool);
  const auto path = QFileInfo(data.filePath("runs.sqlite")).filesystemFilePath();
  using status = ar::agent_run_status;
  {
    auto store = std::make_shared<ar::sqlite_agent_run_store>(path);
    auto host = std::make_shared<agent_host_service>(
      client, tools, nullptr, 4, store, "", 1, data.path().toStdString());
    host_backend backend(host, {});
    backend.submit({ .prompt = "data",
                     .conversation_id = "chat",
                     .run_id = "run",
                     .skill_snapshots = selected.snapshots },
      [](run_snapshot result) {
        if (!result.error.empty())
          throw std::runtime_error(result.error);
      });
    wait([&] { return store->load("run")->status != status::running; });
    const auto record = store->load("run");
    check(record->status == status::waiting_for_approval && !tool->count, "approval not suspended");
    check(record->context.metadata.contains(skills::fingerprint_key), "missing fingerprint");
    check(ar::agent_run_record_to_json(*record).dump().find("PRIVATE METHOD") == std::string::npos,
      "durable text leak");
  }
  auto next = get(manager, "weekly");
  next["body"] = "DIFFERENT METHOD";
  check(manager.publish(next).isEmpty(), "update while suspended");
  if (corrupt)
    write(data.filePath("skills/snapshots/" + QString::fromStdString(selected.snapshots.front())),
      "changed");
  auto store = std::make_shared<ar::sqlite_agent_run_store>(path);
  agent_host_service host(client, tools, nullptr, 4, store, "", 1, data.path().toStdString());
  auto record = store->load("run");
  auto approval = record->suspension->approval_id;
  const auto decision = host.resolve_approval(
    {}, { "run", record->revision, approval, ar::approval_resolution::approved });
  check(bool(decision), "resolve approval");
  auto result = host.resume_run({}, { "run", decision.value_if()->revision, approval });
  if (corrupt)
    check(!result && !tool->count, "ran after snapshot tampering");
  else {
    check(bool(result), "resume");
    wait([&] { return ar::terminal(store->load("run")->status); });
    check(store->load("run")->status == status::completed && client->calls == 2 && tool->count == 1,
      "pinned run failed");
  }
}
void professionalPackages() {
  using namespace wuwe::agent::skills;
  QTemporaryDir data;
  struct domain final : runtime_extension {
    extension_manifest manifest() const override {
      return { .id = "domain", .name = "Engineering", .version = "1.0.0" };
    }
    void registerExtension(extension_context& context) override {
      auto draft = weekly();
      draft["command"] = "report";
      auto package = skills::build(draft, "company.report", "1.1.0", true);
      check(bool(context.skills().register_package(package)), "extension registration");
    }
  };
  skill_registry registry;
  composite_tool_provider tools;
  extension_registry extensions;
  extensions.registerExtension(std::make_shared<domain>());
  extensions.activate(tools, data.path(), {}, false, &registry);
  auto company = weekly();
  company["command"] = "calculate";
  company["tools"] = "engineering.calculate";
  auto package = skills::build(company, "company.calculate", "1.0.0");
  auto manifest = package->manifest();
  manifest.dependencies.push_back({ "company.report", version_requirement::parse("^1.0.0") });
  manifest.tools.front().exact_version = "2";
  manifest.knowledge.push_back({ .source = "runtime" });
  const auto root = data.filePath("skills/personal/calculate/");
  write(root + "skill.json", QByteArray::fromStdString(skill_manifest_to_json(manifest).dump()));
  write(root + "SKILL.md", QByteArray::fromStdString(package->find_resource("main")->content));
  skill_manager manager(data.path(), &registry);
  auto authorize = [&](const QString& command) {
    const auto item = get(manager, command);
    check(!item.value("enabled").toBool() && item.value("review").toBool(),
      "unexpected automatic trust");
    check(manager.setEnabled(item.value("id").toString(), item.value("revision").toString(), true)
            .isEmpty(),
      "enable package");
  };
  authorize("calculate");
  check(!manager.select("/calculate input").error.isEmpty(), "disabled dependency accepted");
  authorize("report");
  auto selected = manager.select("/calculate input");
  check(selected.snapshots.size() == 2, "dependency resolution");
  agent::core::agent_execution_context context;
  context.metadata[skills::binding_key] = nlohmann::json(selected.snapshots).dump();
  const auto descriptor = [](const char* name) {
    return agent::tools::tool_descriptor {
      .name = name, .version = "1", .description = "demo", .input_schema = { { "type", "object" } }
    };
  };
  auto catalog = provider {}.descriptors();
  catalog.push_back(descriptor("engineering.calculate"));
  const auto rejects = [&] {
    try {
      (void)skills::activate(data.path(), context, catalog, false);
    }
    catch (const std::invalid_argument&) {
      return true;
    }
    return false;
  };
  check(rejects(), "wrong tool version accepted");
  catalog.back().version = "2";
  check(rejects(), "missing knowledge source accepted");
  catalog.push_back(descriptor("knowledge_search"));
  auto activation = skills::activate(data.path(), context, catalog, false);
  check(activation.restricted && activation.instructions.size() == 2 &&
          activation.tools.size() == 2 && activation.instructions.front().role == "user",
    "untrusted extension promoted or wrong tool list");
  write(root + "SKILL.md", "replaced");
  check(!manager.select("/calculate input").error.isEmpty(), "tampered directory package accepted");
}
void on_demand_references() {
  QTemporaryDir data, workspace;
  const auto root = workspace.filePath(".wuwe/skills/focused/");
  const QByteArray header = "---\nname: Focused\ncommand: focused\nreferences: on-demand\n";
  write(root + "SKILL.md", header + "---\nLook up the relevant reference.");
  write(root + "references/a.md", QByteArray(8000, 'A'));
  write(root + "references/b.md", QByteArray(8000, 'B'));
  write(root + "templates/output.md", "EAGER TEMPLATE");
  skill_manager manager(data.path());
  manager.setWorkspace(workspace.path());
  const auto item = get(manager, "focused");
  check(item["body"].toString().contains("AAAAA") && item["body"].toString().contains("BBBBB"),
    "review omitted references");
  check(manager.setEnabled(item["id"].toString(), item["revision"].toString(), true).isEmpty(), "enable");
  auto selected = manager.select("/focused test");
  agent::core::agent_execution_context ctx;
  ctx.metadata[skills::binding_key] = nlohmann::json(selected.snapshots).dump();
  auto scope = skills::activate(data.path(), ctx, {}, false);
  check(scope.reader && scope.reader->files.size() == 2 && scope.instructions.size() == 1 &&
    scope.instructions.front().content == "Look up the relevant reference.\n\n## templates/output.md\nEAGER TEMPLATE",
    "wrong eager text");
  for (const auto* bad : {"../a.md", "references/missing.md", "templates/output.md", "SKILL.md"})
    check(!scope.reader->invoke({.name = skills::reference_reader::name,
      .arguments_json = nlohmann::json{{"path", bad}}.dump()}).succeeded(), "unlisted path accepted");
  bool collision = false;
  try {
    (void)skills::activate(data.path(), ctx, scope.reader->descriptors(), true);
  } catch (const std::invalid_argument&) { collision = true; }
  check(collision, "reader shadowed an existing tool");
  llm_request request;
  request.context_budget = llm_context_budget{.context_window_tokens = 4096, .reserved_output_tokens = 512,
    .overflow = llm_context_overflow_policy::reject};
  request.messages = {{.role = "user", .content = "keep this"}};
  for (const auto* path : {"references/a.md", "references/b.md", "references/b.md"}) {
    auto receipt = scope.reader->invoke({.name = skills::reference_reader::name,
      .arguments_json = nlohmann::json{{"path", path}}.dump()});
    check(receipt.succeeded() && receipt.content == path, "unexpected reference receipt");
    request.messages.push_back({.role = "tool", .content = receipt.content,
      .name = skills::reference_reader::name, .tool_call_id = std::to_string(request.messages.size())});
  }
  scope.reader->expand(request);
  check(request.messages.front().content == "keep this" && request.messages[1].content == "Omitted" &&
    request.messages[2].content == "Omitted" && request.messages[3].content == "references/b.md\n\n" + std::string(8000, 'B'),
    "budget or duplicate handling");
  check(bool(agent::llm::context_budget_manager{}.fit(request, *request.context_budget)), "references exceeded budget");
  write(root + "references/b.md", "replacement");
  check(!manager.select("/focused test").error.isEmpty(), "reference edit did not invalidate approval");
  auto resumed = skills::activate(data.path(), ctx, {}, true);
  check(resumed.reader->files.at("references/b.md") == std::string(8000, 'B'), "resumed live file");
  for (const auto* tools : {"none", "local_time"}) {
    write(root + "SKILL.md", header + "tools: " + tools + "\n---\nRestricted");
    manager.refresh();
    check(!manager.warning().isEmpty() && !manager.select("/focused test").error.isEmpty(),
      "restricted skill gained a reader");
  }
}

void preview() {
  struct generator final : llm_client {
    llm_response complete(const llm_request& request) override {
      check(request.tools.empty() && request.messages.size() == 2, "unexpected preview context");
      return {
        .content =
          request.messages.front().role == "system"
            ? R"({"name":"Weekly","command":"weekly","description":"demo","body":"format","tools":"other","id":"org.wuwe.review"})"
            : "sample output"
      };
    }
  };
  QTemporaryDir data;
  skill_manager manager(data.path(), nullptr, [] { return std::make_shared<generator>(); });
  QVariantMap draft;
  QString output;
  QObject::connect(
    &manager, &skill_manager::previewed, [&](QVariantMap item, QString text, QString error) {
      draft = item;
      output = text;
      check(error.isEmpty(), "preview failed");
    });
  manager.preview({}, "build weekly", true);
  wait([&] { return !manager.busy(); });
  check(!draft.contains("id") && draft["tools"] == "none" && draft["command"] == "weekly" &&
          !manager.select("/weekly").error.isEmpty(),
    "generated draft auto-published or escalated");
  manager.preview(draft, "data", false);
  wait([&] { return !manager.busy(); });
  check(output == "sample output", "preview output");
}
} // namespace
int main(int argc, char** argv) try {
  QCoreApplication app(argc, argv);
  catalog();
  professionalPackages();
  on_demand_references();
  preview();
  resume(false);
  resume(true);
  return 0;
}
catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
