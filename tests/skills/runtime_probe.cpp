// Integration check for bundled Desktop Skills. Local mock model; no user settings.
#include "runtime_skills.hpp"
#include "runtime_agent_host_service.hpp"
#include <wuwe/agent/llm/context_budget.hpp>
#include <chrono>
#include <thread>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <iostream>
#include <map>
#include <stdexcept>
#include <nlohmann/json.hpp>

namespace {
using namespace wuwe::runtime;
using json = nlohmann::json;
using Context = wuwe::agent::core::agent_execution_context;

void check(bool value, const std::string& reason) {
  if (!value) throw std::runtime_error(reason);
}

QString asString(const json& field) {
  return QString::fromStdString(field.get<std::string>());
}

QVariantMap find(const skill_manager& manager, const QString& name) {
  for (const auto& value : manager.items()) {
    const auto item = value.toMap();
    if (item.value("command") == name && item.value("source") == "builtin") return item;
  }
  throw std::runtime_error("Missing built-in command: " + name.toStdString());
}

// Test the prepared provider request, not just package activation. The mock
// requests the largest document and verifies the full response after activation.
struct reader_client final : wuwe::llm_client {
  std::string entry, path, expected, command;
  int calls = 0;
  size_t firstTokens = 0;
  bool completeRead = false;

  wuwe::llm_response complete(const wuwe::llm_request& request) override {
    ++calls;
    if (!command.empty() && calls == 1) {
      check(request.messages.size() == 2 && request.messages.front().role == "user" &&
        request.messages.front().content.find(command + ": ") != std::string::npos &&
        request.messages.front().content.find(entry) == std::string::npos && request.messages.back().content == "test" &&
        request.tools.size() == 1 && request.tools.front().name == skills::model_catalog::name, "unexpected catalog");
      firstTokens = wuwe::agent::llm::context_budget_manager{}.measure(request).input_total();
      return {.tool_calls={{"choose", skills::model_catalog::name, json{{"command",command}}.dump()}}};
    }
    if (!command.empty() && calls == 2) {
      check(request.messages.back().content == command + "\n\n" + entry &&
        request.messages.back().context_source == wuwe::llm_context_source::skill &&
        request.tools.size() == 2 && request.tools.back().name == skills::reference_reader::name, "workflow not activated");
      return {.tool_calls={{"read-1", skills::reference_reader::name, json{{"command",command},{"path",path}}.dump()}}};
    }
    if (calls == 1) {
      check(request.messages.size() == 2 && request.messages.front().content == entry &&
        request.messages.back().content == "test", "unexpected initial payload");
      check(request.tools.size() == 1 && request.tools.front().name == skills::reference_reader::name,
        "missing reader");
      firstTokens = wuwe::agent::llm::context_budget_manager{}.measure(request).input_total();
      return { .tool_calls = {{"read-1", skills::reference_reader::name, json{{"path", path}}.dump()}} };
    }
    const auto& reply = request.messages.back();
    completeRead = reply.role == "tool" && reply.context_source == wuwe::llm_context_source::skill &&
      reply.content == (command.empty() ? "" : command + "/") + path + "\n\n" + expected;
    return { .content = "done" };
  }
};

size_t checkHost(const QString& directory, const std::vector<std::string>& snapshots,
    const skills::activation& activation, int window, const std::string& key,
    const skills::catalog_keys& choices = {}) {
  namespace ar = wuwe::agent::runtime;
  auto client = std::make_shared<reader_client>();
  if (!choices.empty()) client->command = key;
  client->entry = activation.instructions.at(0).content;
  for (const auto& [path, text] : activation.reader->files) {
    if (text.size() > client->expected.size()) {
      client->path = path;
      client->expected = text;
    }
  }
  auto store = std::make_shared<ar::in_memory_agent_run_store>();
  agent_host_service host(agent_host_options{.skill_directory = directory.toStdString()},
    client, nullptr, nullptr, store);
  wuwe::agent::host::create_run_request request;
  request.context.run_id = "probe";
  request.context.conversation_id = "local";
  if (choices.empty()) request.context.metadata[skills::binding_key] = json(snapshots).dump();
  else request.context.metadata[skills::catalog_key] = json(choices).dump();
  request.input = {{"prompt", "test"}, {"contextWindow", window}};
  check(bool(host.create_run({}, request)), key + ": Host refused request");
  auto run = store->load("probe");
  for (int i = 0; run && !ar::terminal(run->status) && i < 3000; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    run = store->load("probe");
  }
  check(run && run->status == ar::agent_run_status::completed &&
    client->calls == (choices.empty() ? 2 : 3) && client->completeRead,
    key + ": reference failed at window " + std::to_string(window) + (run ? ": " + run->error : ""));
  if (!choices.empty()) check(run->admitted_tool_results.at("choose").outcome.content == key, "activation receipt");
  check(run->admitted_tool_results.at("read-1").outcome.content == (choices.empty() ? "" : key + "/") + client->path,
    key + ": reference body persisted instead of receipt");
  return client->firstTokens;
}

void verify(const QString& project, const json& suite) {
  QTemporaryDir workspace, settings;
  check(workspace.isValid() && settings.isValid(), "No temporary directory");
  const auto& commands = suite.at("commands");
  const auto root = QDir(project).filePath("runtime/skills/");
  skill_manager manager(settings.path()); // No workspace: availability must not rely on a checkout.
  check(manager.warning().isEmpty(), manager.warning().toStdString());
  std::map<std::string, Context> pinned;
  for (const auto& [key, info] : commands.items()) {
    const auto name = QString::fromStdString(key);
    const auto item = find(manager, name);
    check(!item.value("review").toBool() && item.value("enabled").toBool() &&
      item.value("canSelect").toBool() && !item.value("modelSelectable").toBool() &&
      item.value("id").toString() == "org.wuwe." + name, key + ": built-in defaults");
    const auto selected = manager.select("/" + name + " test");
    check(selected.error.isEmpty() && selected.command == name && selected.prompt == "test" &&
      selected.snapshots.size() == 1, key + ": selection failed");
    auto& context = pinned[key];
    context.metadata[skills::binding_key] = json(selected.snapshots).dump();
    const auto result = skills::activate(settings.path(), context, {}, false);
    check(result.instructions.size() == 1 && result.instructions.front().role == "system", key + ": trust");
    const auto& body = result.instructions.front().content;
    const auto digest = QCryptographicHash::hash(QByteArray::fromStdString(body), QCryptographicHash::Sha256);
    const auto full = item.value("body").toString().toUtf8();
    check(result.reader && result.reader->files.size() == info.at("references").size() &&
      full.size() == info.at("bytes").get<qsizetype>() &&
      QCryptographicHash::hash(full, QCryptographicHash::Sha256).toHex().toStdString() == info.at("sha256").get<std::string>(),
      key + ": incomplete reviewed package");
    for (const auto& [path, contents] : result.reader->files)
      check(skills::readMarkdown(root + name + '/' + QString::fromStdString(path)).toStdString() == contents,
        key + ": pinned reference mismatch");
    check(body.size() == info.at("entry_bytes").get<size_t>() &&
      digest.toHex().toStdString() == info.at("entry_sha256").get<std::string>(), key + ": body mismatch");
    size_t tokens = 0;
    for (int window : {8192, 16384, 32768})
      tokens = checkHost(settings.path(), selected.snapshots, result, window, key);
    check(tokens == selected.entry_tokens + wuwe::agent::llm::heuristic_context_token_estimator{}.estimate_message(
      {.role = "user", .content = "test"}), key + ": preflight estimate mismatch");
    std::cout << '/' << key << " OK (" << body.size() << " bytes, first input " << tokens << " tokens)\n";
  }
  size_t negatives = 0;
  for (const auto& test : suite.at("cases")) {
    const auto name = asString(test.at("command"));
    const auto text = asString(test.at("prompt"));
    const auto label = test.at("id").get<std::string>();
    const auto plain = manager.select(text);
    check(plain.snapshots.empty() && plain.prompt == text && plain.error.isEmpty(), label + ": implicit activation");
    if (name.isEmpty()) {
      ++negatives;
      continue;
    }
    const auto result = manager.select("/" + name + " " + text);
    check(result.error.isEmpty() && result.command == name && result.prompt == text &&
      json(result.snapshots).dump() == pinned.at(name.toStdString()).metadata.at(skills::binding_key), label);
  }
  check(manager.select("test").catalog.empty(), "implicit grant");
  for (const auto& [key, _] : pinned) {
    const auto item = find(manager, QString::fromStdString(key));
    check(manager.setModelSelectable(item.value("id").toString(), item.value("revision").toString(), true).isEmpty(), key);
  }
  manager.setWorkspace(workspace.path()); // Unrelated empty workspace, no .wuwe files.
  const auto choice = manager.select("test");
  check(choice.catalog.size() == pinned.size() && choice.snapshots.empty() && choice.command.isEmpty(), "catalog missing");
  for (auto& [key, context] : pinned) {
    const auto result = skills::activate(settings.path(), context, {}, true);
    for (int window : {8192, 16384, 32768}) {
      const auto tokens = checkHost(settings.path(), {}, result, window, key, choice.catalog);
      check(tokens == choice.entry_tokens + wuwe::agent::llm::heuristic_context_token_estimator{}.estimate_message(
        {.role = "user", .content = "test"}), key + ": catalog preflight mismatch");
    }
  }
  std::cout << "Model-selected workflows and references: " << pinned.size() * 3 << " OK; catalog "
            << choice.entry_tokens << " tokens\n";
  manager.setWorkspace({});
  skill_manager reopened(settings.path());
  check(reopened.select("test").catalog == choice.catalog, "built-in grants lost on restart");
  for (auto& [key, context] : pinned) {
    const auto name = QString::fromStdString(key);
    const auto item = find(reopened, name);
    check(reopened.setEnabled(item["id"].toString(), item["revision"].toString(), false).isEmpty() &&
      !reopened.select("/" + name + " test").error.isEmpty(), key + ": disabled built-in available");
    const auto restored = skills::activate(settings.path(), context, {}, true);
    const auto body = QByteArray::fromStdString(restored.instructions.at(0).content);
    check(QCryptographicHash::hash(body, QCryptographicHash::Sha256).toHex().toStdString() ==
      commands.at(key).at("entry_sha256").get<std::string>() && restored.reader, key + ": changed snapshot");
  }
  check(reopened.select("test").catalog.empty(), "disabled catalog retained");
  // Local Wuwe checks remain opt-in and cannot replace or enter the embedded library.
  manager.setWorkspace(project);
  for (const auto* key : {"cpp-concurrency", "cmake-package"}) {
    const auto local = QStringLiteral("wuwe-") + key;
    bool found = false;
    for (const auto& value : manager.items()) {
      const auto item = value.toMap();
      if (item["command"] != local) continue;
      found = item["source"] == "project" && item["review"].toBool() && !item["enabled"].toBool();
    }
    check(found, "missing project-only regression cases");
  }
  manager.setWorkspace({});
  for (const auto& item : manager.items()) check(item.toMap().value("source") != "project", "workspace leak");
  std::cout << pinned.size() << " built-in Skills: no project, cross-project, revocation, resume and isolation OK; "
            << suite.at("cases").size() << " fixture inputs (" << negatives << " negative) OK\n";
}
} // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  try {
    check(argc == 3, "usage: runtime_probe <Wuwe root> <export.json>");
    QFile file(app.arguments().at(2));
    check(file.open(QIODevice::ReadOnly), "Cannot open fixture export");
    verify(app.arguments().at(1), json::parse(file.readAll().toStdString()));
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
