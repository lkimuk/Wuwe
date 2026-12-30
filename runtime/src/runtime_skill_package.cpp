#include "runtime_skill_package.hpp"
#include "runtime_workspace.hpp"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>
#include <stdexcept>
#include <wuwe/agent/skills/directory_skill_loader.hpp>
#include <wuwe/common/sha256.hpp>

namespace wuwe::runtime::skills {
namespace {
using json = nlohmann::json;
using Trust = agent::core::content_trust_level;
constexpr int maxText = 64 * 1024;
constexpr int maxSnapshot = 2 * 1024 * 1024;
QString str(const std::string& s) {
  return QString::fromStdString(s);
}
QString field(const QVariantMap& draft, const char* name) {
  return draft.value(name).toString().trimmed();
}
QString digest(const std::string& bytes) {
  return str(common::sha256_hex(bytes));
}

QString pathIn(const QString& root, const QString& relative) {
  const auto path = checked_path(QFileInfo(root).filesystemFilePath(), relative.toStdString());
  return QFileInfo(path).filePath();
}

QString textOf(const Package& package) {
  QStringList text;
  for (const auto& id : package->manifest().instruction_resources)
    text << str(package->find_resource(id)->content);
  for (const auto& [id, resource] : package->resources()) {
    if (resource.descriptor.kind == sdk::skill_resource_kind::template_ ||
        resource.descriptor.kind == sdk::skill_resource_kind::knowledge) {
      if (resource.descriptor.media_type.starts_with("text/"))
        text << "## " + str(resource.descriptor.path) + "\n" + str(resource.content);
    }
  }
  return text.join("\n\n");
}

void checkText(const QString& text) {
  if (text.isEmpty() || text.contains(QChar::Null) || text.toUtf8().size() > maxText)
    throw std::invalid_argument("Expected 1–65536 bytes of UTF-8 text");
}
} // namespace

QString readMarkdown(const QString& path) {
  QFile file(path);
  if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly))
    throw std::runtime_error("Cannot open Markdown file");
  const auto bytes = file.read(maxText + 1);
  if (file.error() != QFileDevice::NoError || !bytes.isValidUtf8() || bytes.size() > maxText)
    throw std::invalid_argument("Invalid or oversized Markdown file");
  const auto text = QString::fromUtf8(bytes).replace("\r\n", "\n").trimmed();
  checkText(text);
  return text;
}

QVariantMap parseMarkdown(QString text, const QString& fallback) {
  QVariantMap draft;
  if (text.startsWith("---\n")) {
    const auto end = text.indexOf("\n---\n", 4);
    if (end < 0)
      throw std::invalid_argument("Missing closing front matter delimiter");
    for (const auto& line : text.mid(4, end - 4).split('\n', Qt::SkipEmptyParts)) {
      const auto key = line.section(':', 0, 0).trimmed();
      if (!line.contains(':') ||
          !QStringList { "name", "command", "description", "keywords", "tools" }.contains(key) ||
          draft.contains(key))
        throw std::invalid_argument("Unsupported or duplicate Markdown field");
      draft[key] = line.section(':', 1).trimmed();
    }
    text = text.mid(end + 5).trimmed();
  }
  checkText(text);
  if (field(draft, "name").isEmpty())
    draft["name"] = fallback;
  if (field(draft, "command").isEmpty())
    draft["command"] = fallback.toLower();
  if (field(draft, "description").isEmpty())
    draft["description"] = field(draft, "name");
  draft["body"] = text;
  return draft;
}

QString markdown(const QVariantMap& draft) {
  QString text = "---\n";
  for (const auto key : { "name", "command", "description", "keywords", "tools" })
    text += QString::fromLatin1(key) + ": " + field(draft, key).simplified() + "\n";
  text += "---\n" + field(draft, "body") + "\n";
  checkText(text);
  return text;
}

Package build(const QVariantMap& draft, const QString& id, const QString& version, bool trusted) {
  const auto command = field(draft, "command");
  static const QRegularExpression valid("^[a-z][a-z0-9_-]{0,47}$");
  if (!valid.match(command).hasMatch())
    throw std::invalid_argument("Use a short lowercase command, e.g. weekly-report");
  const auto body = field(draft, "body");
  checkText(body);
  sdk::skill_manifest manifest;
  auto& d = manifest.descriptor;
  d.id = id.toStdString();
  d.version = sdk::semantic_version::parse(version.toStdString());
  d.name = field(draft, "name").simplified().toStdString();
  d.description = field(draft, "description").simplified().toStdString();
  if (d.name.size() > 256 || d.description.size() > 1024 || field(draft, "keywords").size() > 512)
    throw std::invalid_argument("Skill name, description or keywords too long");
  manifest.metadata["command"] = command.toStdString();
  manifest.metadata["keywords"] = field(draft, "keywords").simplified().toStdString();
  const auto tools = field(draft, "tools");
  if (tools == "none")
    manifest.metadata["tools"] = "none";
  else if (!tools.isEmpty()) {
    for (const auto& tool : tools.split(QRegularExpression("[,，\\s]+"), Qt::SkipEmptyParts))
      manifest.tools.push_back({ .name = tool.toStdString() });
    if (manifest.tools.empty() || tools.size() > 1024)
      throw std::invalid_argument("Invalid tool list");
  }
  const auto content = body.toStdString();
  sdk::skill_resource_descriptor resource { "main",
    "SKILL.md",
    sdk::skill_resource_kind::instructions,
    "text/markdown",
    content.size(),
    common::sha256_hex(content) };
  manifest.resources.push_back(resource);
  manifest.instruction_resources.push_back(resource.id);
  std::map<std::string, sdk::skill_resource> resources { { resource.id,
    { resource, content, resource.sha256 } } };
  return std::make_shared<sdk::skill_package>(std::move(manifest),
    sdk::skill_provenance { .trust = trusted ? Trust::application_trusted : Trust::user_supplied },
    std::move(resources));
}

QVariantMap describe(const Package& package) {
  const auto& manifest = package->manifest();
  const auto& d = package->descriptor();
  const auto meta = [&](const char* name) {
    auto it = manifest.metadata.find(name);
    return it == manifest.metadata.end() ? QString {} : str(it->second);
  };
  QStringList tools;
  for (const auto& tool : manifest.tools)
    tools << str(tool.name);
  auto command = meta("command");
  if (command.isEmpty())
    command = str(d.id).section('.', -1).toLower();
  return { { "id", str(d.id) },
    { "name", str(d.name) },
    { "description", str(d.description) },
    { "version", str(d.version.string()) },
    { "command", command },
    { "keywords", meta("keywords") },
    { "tools", meta("tools") == "none" ? QStringLiteral("none") : tools.join(", ") },
    { "body", textOf(package) } };
}

QStringList folders(const QString& root, const QString& relative) {
  QStringList names;
  const auto base = pathIn(root, relative);
  QDirIterator it(base, QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
  while (it.hasNext()) {
    if (names.size() >= 128)
      throw std::runtime_error("Too many skill folders");
    it.next();
    names << it.fileName();
  }
  names.sort();
  return names;
}

Package readFolder(const QString& root, const QString& relative, const QString& id) {
  const auto path = pathIn(root, relative);
  if (QFileInfo::exists(path + "/skill.json")) {
    sdk::directory_skill_loader loader({ .root = QFileInfo(root).filesystemFilePath(),
      .max_resource_bytes = maxText,
      .max_package_bytes = 512 * 1024 });
    // The SDK requires portable separators even on Windows.
    const auto utf8 = relative.toStdString();
    auto loaded = loader.load(std::u8string(utf8.begin(), utf8.end()));
    if (!loaded)
      throw std::invalid_argument(loaded.message);
    return loaded.package;
  }
  auto draft = parseMarkdown(readMarkdown(pathIn(root, relative + "/SKILL.md")),
    QFileInfo(QDir::cleanPath(path)).fileName());
  auto text = field(draft, "body");
  for (const auto& sub : { QStringLiteral("references"), QStringLiteral("templates") }) {
    const auto child = relative + '/' + sub;
    QDirIterator files(pathIn(root, child), { "*.md" }, QDir::Files);
    QStringList names;
    while (files.hasNext()) {
      if (names.size() == 16)
        throw std::invalid_argument("Too many reference files");
      files.next();
      names << files.fileName();
    }
    names.sort();
    for (const auto& name : names) {
      text += "\n\n## " + sub + '/' + name + "\n" + readMarkdown(pathIn(root, child + '/' + name));
      checkText(text);
    }
  }
  draft["body"] = text;
  return build(draft, id, "1.0.0");
}

// Never write a path supplied by a package. Preserve the original verified digest
// (directory manifests need not have canonical JSON whitespace) inside the sealed bytes.
QString freeze(const QString& directory, const Package& package) {
  const auto& provenance = package->provenance();
  json data { { "manifest", sdk::skill_manifest_to_json(package->manifest()) },
    { "digest", provenance.content_sha256 },
    { "trusted", agent::core::trusted_for_system_message(provenance.trust) },
    { "resources", json::object() } };
  for (const auto& [id, resource] : package->resources())
    data["resources"][id] = QByteArray::fromStdString(resource.content).toBase64().toStdString();
  const auto bytes = data.dump();
  if (bytes.size() > maxSnapshot)
    throw std::invalid_argument("Skill snapshot too large");
  const auto key = digest(bytes);
  const auto base = directory + "/skills/snapshots";
  const auto path = base + '/' + key;
  if (QFileInfo::exists(path)) {
    thaw(directory, key);
    return key;
  }
  QSaveFile out(path);
  if (!QDir().mkpath(base) || !out.open(QIODevice::WriteOnly) ||
      out.write(bytes.data(), bytes.size()) != qint64(bytes.size()) || !out.commit())
    throw std::runtime_error("Cannot save skill snapshot");
  return key;
}

Package thaw(const QString& directory, const QString& key) {
  static const QRegularExpression valid("\\A[a-f0-9]{64}\\z");
  if (!valid.match(key).hasMatch())
    throw std::invalid_argument("Invalid skill snapshot key");
  QFile file(pathIn(directory, "skills/snapshots/" + key));
  if (!file.open(QIODevice::ReadOnly))
    throw std::runtime_error("Skill snapshot unavailable");
  const auto bytes = file.read(maxSnapshot + 1).toStdString();
  if (bytes.size() > maxSnapshot || digest(bytes) != key)
    throw std::runtime_error("Skill snapshot changed");
  auto data = json::parse(bytes);
  auto manifest = sdk::skill_manifest_from_json(data.at("manifest"));
  std::map<std::string, sdk::skill_resource> resources;
  for (const auto& d : manifest.resources) {
    const auto raw = QByteArray::fromBase64(
      QByteArray::fromStdString(data.at("resources").at(d.id).get<std::string>()));
    resources.emplace(d.id, sdk::skill_resource { d, raw.toStdString(), d.sha256 });
  }
  return std::make_shared<sdk::skill_package>(std::move(manifest),
    sdk::skill_provenance { .origin = sdk::skill_origin_kind::local,
      .content_sha256 = data.at("digest").get<std::string>(),
      .trust = data.at("trusted").get<bool>() ? Trust::application_trusted : Trust::user_supplied },
    std::move(resources));
}

activation activate(const QString& directory, agent::core::agent_execution_context& context,
  const std::vector<agent::tools::tool_descriptor>& tools, bool resume) {
  sdk::skill_resolution_result resolved { .success = true };
  const auto keys = json::parse(context.metadata.at(binding_key));
  if (directory.isEmpty() || !keys.is_array() || keys.empty() || keys.size() > 32)
    throw std::invalid_argument("Invalid skill binding");
  for (const auto& key : keys)
    resolved.skills.push_back({ thaw(directory, str(key.get<std::string>())) });
  sdk::skill_runtime_catalog catalog { .tools = tools };
  for (const auto& tool : tools)
    if (tool.name == "knowledge_search")
      catalog.knowledge_sources.insert("runtime");
  auto result = sdk::skill_activator().activate(
    { .resolution = std::move(resolved), .catalog = std::move(catalog), .context = context });
  if (!result) {
    for (const auto& d : result.diagnostics)
      if (d.severity == sdk::skill_diagnostic_severity::error)
        throw std::invalid_argument(d.message);
    throw std::invalid_argument("Cannot activate skill");
  }
  if (resume && context.metadata.at(fingerprint_key) != result.fingerprint)
    throw std::invalid_argument("Skill activation changed");
  context.metadata[fingerprint_key] = result.fingerprint;
  activation out;
  out.tools = result.tool_names();
  size_t total = 0;
  for (const auto& package : result.packages) {
    const auto& manifest = package->manifest();
    const auto command = manifest.metadata.find("command");
    const auto policy = manifest.metadata.find("tools");
    // Frozen versions of the built-in /plan predate its tools:none declaration.
    // Apply the same empty provider scope to those versions and on resume.
    const bool proposal = command != manifest.metadata.end() && command->second == "plan";
    if (proposal || (policy != manifest.metadata.end() && policy->second == "none")) {
      if (!out.tools.empty())
        throw std::invalid_argument("Conflicting skill tool requirements");
      out.restricted = true;
    }
    out.restricted |= !manifest.tools.empty();
    const auto content = textOf(package).toStdString();
    total += content.size();
    if (total > maxText)
      throw std::invalid_argument("Skill context exceeds 64 KiB");
    if (!content.empty()) {
      out.instruction_names.push_back(package->descriptor().name);
      out.instructions.push_back(
        { .role = agent::core::trusted_for_system_message(package->provenance().trust) ? "system"
                                                                                       : "user",
          .content = content,
          .context_source = llm_context_source::skill });
    }
  }
  std::stable_partition(out.instructions.begin(), out.instructions.end(), [](const auto& m) {
    return m.role == "system";
  });
  return out;
}
} // namespace wuwe::runtime::skills
