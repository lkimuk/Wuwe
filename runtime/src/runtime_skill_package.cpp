#include "runtime_skill_package.hpp"
#include "runtime_workspace.hpp"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>
#include <stdexcept>
#include <limits>
#include <set>
#include <wuwe/agent/llm/context_budget.hpp>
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

constexpr auto deferred = "wuwe.runtime.references.v1";

QString textOf(const Package& package, bool includeReferences = true) {
  QStringList text;
  for (const auto& id : package->manifest().instruction_resources)
    text << str(package->find_resource(id)->content);
  for (const auto& [id, resource] : package->resources()) {
    if (resource.descriptor.kind == sdk::skill_resource_kind::template_ ||
        (includeReferences && resource.descriptor.kind == sdk::skill_resource_kind::knowledge)) {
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
          !QStringList { "name", "command", "description", "keywords", "tools", "references", "category" }.contains(key) ||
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
  if (!field(draft, "category").isEmpty()) text += "category: " + field(draft, "category").simplified() + "\n";
  if (field(draft, "references") == "on-demand") text += "references: on-demand\n";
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
  const auto category = field(draft, "category");
  if (!category.isEmpty()) {
    if (!QStringList{"general", "cpp", "cmake", "python", "git", "engineering"}.contains(category))
      throw std::invalid_argument("Invalid Skill category");
    manifest.metadata["category"] = category.toStdString();
  }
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
  const auto files = draft.value("files").toMap();
  if (!files.isEmpty()) {
    static const QRegularExpression validFile("\\A(references|templates)/[a-zA-Z0-9][a-zA-Z0-9_.-]{0,95}\\.md\\z");
    std::set<QString> names;
    int references = 0, templates = 0;
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
      const auto& path = it.key();
      if (!validFile.match(path).hasMatch() || !names.insert(path.toCaseFolded()).second)
        throw std::invalid_argument("Use a unique Markdown filename in references/ or templates/");
      const bool ref = path.startsWith("references/");
      if (++(ref ? references : templates) > 16) throw std::invalid_argument("Too many Skill files");
      const auto text = it.value().toString().trimmed();
      checkText(text);
      auto raw = text.toStdString();
      sdk::skill_resource_descriptor desc{(ref ? "ref" : "template") + std::to_string(100 + resources.size()), path.toStdString(),
        ref ? sdk::skill_resource_kind::knowledge : sdk::skill_resource_kind::template_,
        "text/markdown", raw.size(), common::sha256_hex(raw)};
      manifest.resources.push_back(desc);
      resources.emplace(desc.id, sdk::skill_resource{desc, std::move(raw), desc.sha256});
    }
    if (templates) manifest.metadata["wuwe.runtime.editor.v1"] = "1";
    if (references) {
      if (!tools.isEmpty() || command == "plan" || command == "skill-creator")
        throw std::invalid_argument("On-demand references require normal chat permissions");
      manifest.metadata[deferred] = "1";
    }
  }
  auto result = std::make_shared<sdk::skill_package>(std::move(manifest),
    sdk::skill_provenance { .trust = trusted ? Trust::application_trusted : Trust::user_supplied },
    std::move(resources));
  if (!files.isEmpty()) checkText(textOf(result));
  return result;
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
  QVariantMap files;
  if (package->find_resource("main") && (manifest.metadata.contains(deferred) ||
      manifest.metadata.contains("wuwe.runtime.editor.v1"))) {
    for (const auto& [_, resource] : package->resources()) {
      const auto& path = resource.descriptor.path;
      if (path.starts_with("references/") || path.starts_with("templates/"))
        files.insert(str(path), str(resource.content));
    }
  }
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
    { "category", meta("category") },
    { "files", files },
    { "entry", files.isEmpty() ? textOf(package) : str(package->find_resource("main")->content) },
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

namespace {
// Both formats use identical resource ordering and limits. Only the compiled
// resource namespace is trusted; disk paths still go through checked_path.
Package markdownFolder(const QString& name, const QString& id, bool trusted, const auto& locate) {
  auto draft = parseMarkdown(readMarkdown(locate(QStringLiteral("SKILL.md"))), name);
  const auto mode = field(draft, "references");
  if (!mode.isEmpty() && mode != "on-demand")
    throw std::invalid_argument("Expected references: on-demand");
  const bool lazy = mode == "on-demand";
  if (lazy && (!field(draft, "tools").isEmpty() || field(draft, "command") == "plan"))
    throw std::invalid_argument("On-demand references require an unrestricted Markdown skill");
  QVariantMap files;
  bool hasReferences = false;
  for (const auto& sub : { QStringLiteral("references"), QStringLiteral("templates") }) {
    QDirIterator it(locate(sub), { "*.md" }, QDir::Files);
    int count = 0;
    while (it.hasNext()) {
      if (++count > 16) throw std::invalid_argument("Too many reference files");
      it.next();
      const auto path = sub + '/' + it.fileName();
      files.insert(path, readMarkdown(locate(path)));
      if (sub == "references") hasReferences = true;
    }
  }
  if (lazy && !hasReferences) throw std::invalid_argument("Missing on-demand references");
  // Existing inline Markdown folders must not silently acquire a reader tool.
  if (!lazy && hasReferences) {
    auto text = field(draft, "body");
    for (auto it = files.cbegin(); it != files.cend(); ++it)
      text += "\n\n## " + it.key() + "\n" + it.value().toString();
    draft["body"] = text;
  } else draft["files"] = files;
  return build(draft, id, "1.0.0", trusted);
}
} // namespace

Package readBuiltin(const QString& name) {
  static const QRegularExpression valid("\\A[a-z][a-z0-9_-]{0,47}\\z");
  if (!valid.match(name).hasMatch()) throw std::invalid_argument("Invalid built-in Skill name");
  const QDir folder(":/wuwe/skills/" + name);
  return markdownFolder(name, "org.wuwe." + name, true,
    [&](const QString& file) { return folder.filePath(file); });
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
  return markdownFolder(QFileInfo(QDir::cleanPath(path)).fileName(), id, false,
    [&](const QString& file) { return pathIn(root, relative + '/' + file); });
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

namespace {
std::shared_ptr<const reference_reader> readerFor(const Package& package) {
  if (!package->manifest().metadata.contains(deferred)) return {};
  auto reader = std::make_shared<reference_reader>();
  for (const auto& [_, resource] : package->resources()) {
    const auto& desc = resource.descriptor;
    if (desc.kind == sdk::skill_resource_kind::knowledge && desc.media_type == "text/markdown" &&
        desc.path.starts_with("references/"))
      reader->files.emplace(desc.path, resource.content);
  }
  if (reader->files.empty()) throw std::invalid_argument("Missing pinned references");
  return reader;
}
} // namespace

bool modelSelectable(const Package& package) {
  const auto& m = package->manifest();
  const auto command = m.metadata.find("command");
  // Only standalone, guidance-only Skills. A late tool call cannot retroactively
  // narrow the tools already offered or satisfy an SDK dependency contract.
  return command != m.metadata.end() && command->second != "plan" && command->second != "skill-creator" &&
    !m.descriptor.deprecated && !m.metadata.contains("tools") && m.tools.empty() &&
    m.capabilities.empty() && m.knowledge.empty() && m.dependencies.empty() &&
    !m.instruction_resources.empty() && !m.descriptor.description.empty() &&
    m.descriptor.description.size() <= 1024 && m.descriptor.name.size() <= 256;
}

void model_catalog::add(const std::string& command, const Package& package) {
  static const QRegularExpression valid("\\A[a-z][a-z0-9_-]{0,63}\\z");
  if (!modelSelectable(package) || entries_.size() >= limit || !valid.match(str(command)).hasMatch())
    throw std::invalid_argument("Invalid model-selectable Skill");
  const auto& original = package->manifest().metadata.at("command");
  const bool personalAlias = command == "personal-" + original && package->descriptor().id == "personal." + original;
  if (command != original && !personalAlias && command != "project-" + original && command != "installed-" + original)
    throw std::invalid_argument("Skill command changed");
  checkText(textOf(package));
  auto reader = readerFor(package);
  auto text = textOf(package, !reader).toStdString();
  if (text.empty() || !entries_.emplace(command, candidate{package->descriptor().name,
        package->descriptor().description, std::move(text), std::move(reader)}).second)
    throw std::invalid_argument("Empty or duplicate Skill");
}

std::size_t entryTokens(const Package& package) {
  const auto reader = readerFor(package);
  const auto content = textOf(package, !reader).toStdString();
  const agent::llm::heuristic_context_token_estimator estimator;
  const auto tools = reader ? estimator.estimate_tool(reader->descriptors().front().model_tool()) : 0;
  return tools + (content.empty() ? 0 : estimator.estimate_message({ .role =
    agent::core::trusted_for_system_message(package->provenance().trust) ? "system" : "user", .content = content }));
}

std::vector<agent::tools::tool_descriptor> reference_reader::descriptors() const {
  auto paths = json::array();
  for (const auto& [path, _] : files) paths.push_back(path);
  return {{ .name = name,
    .description = "Read one relevant Markdown reference from this turn's pinned Skill. "
                   "Use the exact listed path. Older references may be omitted to fit context.",
    .input_schema = {{"type", "object"}, {"additionalProperties", false}, {"required", {"path"}},
      {"properties", {{"path", {{"type", "string"}, {"enum", std::move(paths)}}}}}},
    .side_effect = agent::tools::tool_side_effect::read,
    .idempotency = agent::tools::tool_idempotency::idempotent }};
}

llm_tool_result reference_reader::invoke(const agent::tools::tool_invocation& call) const {
  const auto args = json::parse(call.arguments_json, nullptr, false);
  if (call.name != name || !args.is_object() || args.size() != 1 || !args.contains("path") ||
      !args.at("path").is_string() || !files.contains(args.at("path").get_ref<const std::string&>()))
    return { .content = "Choose a listed Skill reference.",
      .error_code = std::make_error_code(std::errc::invalid_argument),
      .error_category = agent::tools::tool_error_category::invalid_input };
  // Record a receipt, not the reviewed text, in the store and continuation.
  return { .content = args.at("path").get<std::string>(), .metadata = {{"skill_reference", "1"}} };
}

void reference_reader::expand(llm_request& request) const {
  // Measure after injecting the entry, schemas and other instructions. Never
  // drop user history, edit tool-call pairs or cut a rule ahead of its exceptions.
  const auto usage = agent::llm::context_budget_manager{}.measure(request);
  const auto window = request.context_budget ? request.context_budget->context_window_tokens
                                             : (std::numeric_limits<std::size_t>::max)();
  const auto available = window - (std::min)(window, usage.reserved_output);
  auto room = available - (std::min)(available, usage.input_total());
  const agent::llm::heuristic_context_token_estimator estimator;
  std::set<std::string> seen;
  for (auto it = request.messages.rbegin(); it != request.messages.rend(); ++it) {
    if (it->role != "tool" || it->name != name || !it->tool_call_id) continue;
    const auto file = files.find(it->content);
    if (file == files.end()) continue; // e.g. a rejected call
    const auto& [path, body] = *file;
    const auto cost = estimator.estimate_text(body) + 2;
    if (seen.insert(path).second && cost <= room) {
      it->content += "\n\n" + body;
      it->context_source = llm_context_source::skill;
      room -= cost;
    } else {
      // Keep a compact receipt even when a duplicate or older document no longer fits.
      it->content = "Omitted";
    }
  }
}

activation activate(const QString& directory, agent::core::agent_execution_context& context,
  const std::vector<agent::tools::tool_descriptor>& tools, bool resume) {
  if (context.metadata.contains(catalog_key)) {
    const auto keys = json::parse(context.metadata.at(catalog_key));
    if (directory.isEmpty() || context.metadata.contains(binding_key) || !keys.is_object() ||
        keys.empty() || keys.size() > model_catalog::limit)
      throw std::invalid_argument("Invalid Skill catalog binding");
    for (const auto& tool : tools)
      if (tool.name == model_catalog::name || tool.name == reference_reader::name)
        throw std::invalid_argument("Conflicting Skill catalog tool");
    const auto fingerprint = "catalog-v1:" + common::sha256_hex(keys.dump());
    if (resume && context.metadata.at(fingerprint_key) != fingerprint)
      throw std::invalid_argument("Skill catalog changed");
    auto catalog = std::make_shared<model_catalog>();
    for (const auto& [command, key] : keys.items())
      catalog->add(command, thaw(directory, str(key.get<std::string>())));
    context.metadata[fingerprint_key] = fingerprint;
    return { .catalog = std::move(catalog) };
  }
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
    if (auto reader = readerFor(package)) {
      if (out.restricted || result.packages.size() != 1 ||
          std::any_of(tools.begin(), tools.end(), [](const auto& tool) {
            return tool.name == reference_reader::name;
          }))
        throw std::invalid_argument("Skill reference tool unavailable or conflicting");
      for (const auto& [_, body] : reader->files) total += body.size();
      out.reader = std::move(reader);
    }
    const auto content = textOf(package, !out.reader).toStdString();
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
