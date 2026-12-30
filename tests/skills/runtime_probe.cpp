// Integration check for the project Skills. No provider, tools or user settings.
#include "runtime_skills.hpp"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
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
    if (item.value("command") == name && item.value("source") == "project") return item;
  }
  throw std::runtime_error("Missing project command: " + name.toStdString());
}

void verify(const QString& project, const json& suite) {
  QTemporaryDir workspace, settings;
  check(workspace.isValid() && settings.isValid(), "No temporary directory");
  const auto& commands = suite.at("commands");
  const auto root = workspace.filePath(".wuwe/skills/");
  const QRegularExpression safeName("^[a-z][a-z0-9_-]{0,47}$");
  const QRegularExpression safeFile("^[a-z0-9_-]+[.]md$");
  for (const auto& [key, info] : commands.items()) {
    const auto name = QString::fromStdString(key);
    check(safeName.match(name).hasMatch(), key);
    const auto from = QDir(project).filePath(".wuwe/skills/" + name + '/');
    const auto to = root + name + '/';
    check(QDir().mkpath(to + "references") && QFile::copy(from + "SKILL.md", to + "SKILL.md"), key);
    for (const auto& reference : info.at("references")) {
      const auto file = asString(reference);
      check(safeFile.match(file).hasMatch(), key);
      const auto path = "references/" + file;
      check(QFile::copy(from + path, to + path), key + ": cannot copy reference");
    }
  }
  skill_manager manager(settings.path());
  manager.setWorkspace(workspace.path());
  check(manager.warning().isEmpty(), manager.warning().toStdString());
  std::map<std::string, Context> pinned;
  for (const auto& [key, info] : commands.items()) {
    const auto name = QString::fromStdString(key);
    const auto item = find(manager, name);
    check(item.value("review").toBool() && !item.value("enabled").toBool() &&
      !manager.select("/" + name + " test").error.isEmpty(), key + ": enabled without review");
    check(manager.setEnabled(item.value("id").toString(), item.value("revision").toString(), true).isEmpty(), key);
    const auto selected = manager.select("/" + name + " test");
    check(selected.error.isEmpty() && selected.command == name && selected.prompt == "test" &&
      selected.snapshots.size() == 1, key + ": selection failed");
    auto& context = pinned[key];
    context.metadata[skills::binding_key] = json(selected.snapshots).dump();
    const auto result = skills::activate(settings.path(), context, {}, false);
    check(result.instructions.size() == 1 && result.instructions.front().role == "user", key + ": trust");
    const auto& body = result.instructions.front().content;
    const auto digest = QCryptographicHash::hash(QByteArray::fromStdString(body), QCryptographicHash::Sha256);
    check(body.size() == info.at("bytes").get<size_t>() &&
      digest.toHex().toStdString() == info.at("sha256").get<std::string>(), key + ": body mismatch");
    std::cout << '/' << key << " OK (" << body.size() << " bytes)\n";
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
  // Change only temporary copies, after all commands have been authorized together.
  for (const auto& [key, info] : commands.items()) {
    const auto file = asString(info.at("references").at(0));
    QFile edit(root + QString::fromStdString(key) + "/references/" + file);
    check(edit.open(QIODevice::Append) && edit.write("\nChanged.\n") == 10, key + ": temporary edit");
  }
  manager.refresh();
  check(manager.warning().isEmpty(), manager.warning().toStdString());
  for (auto& [key, context] : pinned) {
    const auto name = QString::fromStdString(key);
    check(!find(manager, name).value("enabled").toBool() && !manager.select("/" + name + " test").error.isEmpty(),
      key + ": stale revision accepted");
    const auto restored = skills::activate(settings.path(), context, {}, true);
    const auto body = QByteArray::fromStdString(restored.instructions.at(0).content);
    check(QCryptographicHash::hash(body, QCryptographicHash::Sha256).toHex().toStdString() ==
      commands.at(key).at("sha256").get<std::string>(),
      key + ": changed snapshot");
  }
  manager.setWorkspace({});
  for (const auto& item : manager.items()) check(item.toMap().value("source") != "project", "workspace leak");
  std::cout << pinned.size() << " project Skills: activation, revocation, resume and isolation OK; "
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
