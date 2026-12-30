#include "runtime_skills.hpp"
#include <QDir>
#include <QFile>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <wuwe/agent/llm/llm_client.h>
#include <wuwe/common/sha256.hpp>

static void initializeSkills() {
  Q_INIT_RESOURCE(runtime_skills);
}

namespace wuwe::runtime {
namespace {
namespace sdk = agent::skills;
QString str(const std::string& value) {
  return QString::fromStdString(value);
}
QString pref(const QString& scope, const QString& id) {
  return str(common::sha256_hex((scope + '\n' + id).toStdString()));
}
QString sourceId(const QString& scope, const QString& folder) {
  return scope + '.' + folder.toLower();
}
QString revisionOf(const skills::Package& package) {
  return str(package->provenance().content_sha256);
}
constexpr int maxState = 1024 * 1024;
constexpr auto personal = "personal";
constexpr auto installed = "installed";
constexpr auto project = "project";
constexpr auto builtin = "builtin";
constexpr auto extension = "extension";
QString domain(const QString& command) {
  const auto prefix = command.section('-', 0, 0);
  if (prefix == "cpp" || prefix == "cmake" || prefix == "python" || prefix == "git") return prefix;
  if (command == "refactor" || command == "production-review") return "engineering";
  return "general";
}
QString overrideKey(const QString& id) { return "override." + id; }
} // namespace

skill_manager::skill_manager(
  QString directory, const sdk::skill_registry* extensions, client_factory client)
    : directory_(std::move(directory)), extensions_(extensions), client_(std::move(client)) {
  static const bool initialized = [] {
    initializeSkills();
    return true;
  }();
  Q_UNUSED(initialized);
  const QDir resources(":/wuwe/skills");
  for (const auto& name : resources.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
    try {
      builtins_.append(skills::readBuiltin(name));
    } catch (const std::exception& e) {
      builtin_warnings_ << name + ": " + QString::fromUtf8(e.what());
    }
  }
  refresh();
}

void skill_manager::setWorkspace(const QString& root) {
  if (root == workspace_)
    return;
  workspace_ = root;
  cancelPreview();
  refresh();
}

const skill_manager::entry* skill_manager::find(const QString& id) const {
  for (const auto& item : entries_)
    if (item.fields.value("id").toString() == id)
      return &item;
  return nullptr;
}

QVariantList skill_manager::items() const {
  QVariantList result;
  for (const auto& item : entries_)
    result << item.fields;
  return result;
}

void skill_manager::add(skills::Package package, const QString& source) {
  auto fields = skills::describe(package);
  auto command = fields.value("command").toString();
  // The UI keeps the original command and preference key. A local override has
  // its own SDK identity and must never satisfy a dependency on a trusted package.
  if (source == builtin) fields["id"] = "org.wuwe." + command;
  const auto id = fields.value("id").toString();
  if (fields.value("category").toString().isEmpty()) fields["category"] = domain(command);
  fields["customized"] = source == builtin && !agent::core::trusted_for_system_message(package->provenance().trust);
  fields["customizable"] = source == builtin;
  fields["engineeringLibrary"] = source == builtin && domain(command) != "general";
  static const QRegularExpression valid("^[a-z][a-z0-9_-]{0,47}$");
  if (!valid.match(command).hasMatch() || find(id) ||
      fields.value("body").toString().toUtf8().size() > 65536)
    throw std::invalid_argument("Invalid command, duplicate skill ID or oversized text");
  for (const auto& item : entries_) {
    if (item.fields.value("command") == command) {
      command = source + '-' + command;
      break;
    }
  }
  for (const auto& item : entries_)
    if (item.fields.value("command") == command)
      throw std::invalid_argument("Duplicate command");
  if (source != builtin && command == "skill-creator" && !find("org.wuwe.skill-creator"))
    throw std::invalid_argument("Reserved creator command");
  const auto key = pref(source == project ? workspace_ : source, id);
  const auto revision = revisionOf(package);
  const bool review =
    source == project || source == installed ||
    (source == extension && !agent::core::trusted_for_system_message(package->provenance().trust));
  fields["source"] = source;
  fields["scope"] = key;
  fields["command"] = command;
  fields["revision"] = revision;
  fields["enabled"] = !invalid_ && (review ? state_.value(key).toString() == revision
                                           : state_.value(key).toBool(true));
  fields["review"] = review;
  // A separate, revision-bound grant: old enablement never opts a Skill into ordinary chats.
  const bool selectable = source != extension && (source == personal || source == builtin ||
    package->provenance().origin == sdk::skill_origin_kind::embedded) && skills::modelSelectable(package);
  fields["canSelect"] = selectable;
  fields["modelSelectable"] = selectable && fields.value("enabled").toBool() &&
    state_.value("model." + key).toString() == revision;
  fields["autoMatch"] =
    source == personal && state_.value(id).toObject().value("autoMatch").toBool();
  entries_.push_back({ std::move(package), std::move(fields), key });
}

void skill_manager::refresh() {
  entries_.clear();
  state_ = {};
  invalid_ = false;
  QStringList warnings;
  QFile file(directory_ + "/skills/index.json");
  if (file.exists()) {
    QJsonDocument input;
    if (file.open(QIODevice::ReadOnly) && file.size() <= maxState)
      input = QJsonDocument::fromJson(file.read(maxState));
    invalid_ = !input.isObject();
    if (invalid_)
      warnings << tr("Cannot read the skill index. Restore it before saving.");
    else
      state_ = input.object();
  }
  const auto attempt = [&](const QString& label, auto fn) {
    try {
      fn();
    }
    catch (const std::exception& e) {
      warnings << label + ": " + QString::fromUtf8(e.what());
    }
  };
  warnings.append(builtin_warnings_);
  for (const auto& package : builtins_) {
    const auto id = str(package->descriptor().id);
    const auto key = overrideKey(id);
    if (state_.contains(key)) {
      try {
        const auto versions = state_.value(key).toObject().value("versions").toArray();
        if (versions.isEmpty()) throw std::invalid_argument("Empty customization");
        const auto local = skills::thaw(directory_, versions.last().toString());
        const auto& command = package->manifest().metadata.at("command");
        if (local->descriptor().id != "customized." + command ||
            local->manifest().metadata.at("command") != command ||
            agent::core::trusted_for_system_message(local->provenance().trust) ||
            skills::describe(local)["tools"] != skills::describe(package)["tools"])
          throw std::invalid_argument("Invalid customization");
        add(local, builtin);
        continue;
      } catch (const std::exception& e) {
        warnings << id + ": " + QString::fromUtf8(e.what());
      }
    }
    attempt(id, [&] { add(package, builtin); });
  }
  if (extensions_) {
    for (const auto& p : extensions_->snapshot().packages()) {
      if (!p->descriptor().id.starts_with("personal.") &&
          !p->descriptor().id.starts_with("project.") && !find(str(p->descriptor().id)))
        attempt(str(p->descriptor().id), [&] { add(p, extension); });
    }
  }
  for (auto it = state_.constBegin(); it != state_.constEnd(); ++it) {
    if (!it.key().startsWith("personal."))
      continue;
    attempt(it.key(), [&] {
      const auto versions = it.value().toObject().value("versions").toArray();
      if (versions.isEmpty())
        throw std::invalid_argument("Missing skill history");
      auto package = skills::thaw(directory_, versions.last().toString());
      if (package->descriptor().id != it.key().toStdString() ||
          agent::core::trusted_for_system_message(package->provenance().trust))
        throw std::invalid_argument("Skill identity mismatch");
      add(package, personal);
    });
  }
  const auto scan = [&](const QString& root, const QString& relative, const QString& source) {
    attempt(relative, [&] {
      for (const auto& folder : skills::folders(root, relative)) {
        attempt(folder, [&] {
          auto package =
            skills::readFolder(root, relative + '/' + folder, sourceId(source, folder));
          if (package->descriptor().id.starts_with("org.wuwe.") ||
              package->descriptor().id.starts_with("personal."))
            throw std::invalid_argument("Reserved skill ID");
          add(package, source);
        });
      }
    });
  };
  scan(directory_, "skills/personal", installed);
  if (!workspace_.isEmpty())
    scan(workspace_, ".wuwe/skills", project);
  warning_ = warnings.join('\n');
  emit changed();
}

QString skill_manager::persist(const QJsonObject& state) {
  if (invalid_)
    return tr("Cannot read the skill index. Restore it before saving.");
  const auto bytes = QJsonDocument(state).toJson(QJsonDocument::Compact);
  QSaveFile output(directory_ + "/skills/index.json");
  if (bytes.size() > maxState || !QDir().mkpath(directory_ + "/skills") ||
      !output.open(QIODevice::WriteOnly) || output.write(bytes) != bytes.size() || !output.commit())
    return tr("Cannot save the skill index.");
  refresh();
  return {};
}

QString skill_manager::publish(const QVariantMap& draft) try {
  const auto command = draft.value("command").toString().trimmed();
  if (draft.value("autoMatch").toBool()) {
    const auto phrases = draft.value("keywords").toString().split(QRegularExpression("[,，;；]"));
    if (std::none_of(phrases.begin(), phrases.end(), [](const QString& phrase) {
          return phrase.trimmed().size() >= 2;
        }))
      return tr("Enter a trigger phrase of at least two characters.");
  }
  const auto editing = draft.value("id").toString();
  if (!editing.isEmpty()) refresh();
  if (editing.startsWith("org.wuwe.")) {
    const auto* old = find(editing);
    if (!old || !old->fields.value("customizable").toBool() || old->fields.value("command") != command ||
        old->fields.value("revision") != draft.value("revision") ||
        old->fields.value("tools").toString() != draft.value("tools").toString())
      return tr("Reload this skill before saving.");
    auto next = state_;
    const auto key = overrideKey(editing);
    auto versions = next.value(key).toObject().value("versions").toArray();
    const auto local = skills::build(draft, "customized." + command, "1.1." + QString::number(versions.size()));
    versions.append(skills::freeze(directory_, local));
    next[key] = QJsonObject{{"versions", versions}};
    next.remove("model." + old->preference);
    return persist(next);
  }
  const auto id = editing.isEmpty() ? "personal." + command : editing;
  auto saved = draft;
  if (!editing.isEmpty()) {
    const auto* old = find(id);
    if (!old || old->fields.value("source") != personal || old->fields.value("revision") != draft.value("revision"))
      return tr("Reload this skill before saving.");
    // Desktop upgrades can turn the public command into a personal- alias.
    // Keep the original package identity and history when saving a new version.
    const auto original = str(old->package->manifest().metadata.at("command"));
    if (command != old->fields.value("command").toString() && command != original)
      return tr("Copy the skill to change its command.");
    saved["command"] = original;
  } else {
    if (state_.contains(id)) return tr("Reload this skill before saving.");
    for (const auto& item : entries_)
      if (item.fields.value("command") == command)
        return tr("Command already in use.");
  }
  auto next = state_;
  auto versions = state_.value(id).toObject().value("versions").toArray();
  const auto package = skills::build(saved, id, "1.0." + QString::number(versions.size()));
  versions.append(skills::freeze(directory_, package));
  next[id] =
    QJsonObject { { "versions", versions }, { "autoMatch", draft.value("autoMatch").toBool() } };
  return persist(next);
}
catch (const std::exception& e) {
  return QString::fromUtf8(e.what());
}

QString skill_manager::setEnabled(const QString& id, const QString& revision, bool enabled) {
  const auto* item = find(id);
  if (!item || revision != revisionOf(item->package))
    return tr("Reload this skill before saving.");
  auto next = state_;
  next[item->preference] =
    item->fields.value("review").toBool() && enabled ? QJsonValue(revision) : QJsonValue(enabled);
  if (!enabled) next.remove("model." + item->preference);
  return persist(next);
}

QString skill_manager::setModelSelectable(const QString& id, const QString& revision, bool allowed) {
  return setModelChoices({QVariantMap{{"id", id}, {"revision", revision}}}, allowed);
}

QString skill_manager::setModelChoices(const QVariantList& versions, bool allowed) {
  refresh();
  auto next = state_;
  // Validate the entire reviewed set before one atomic write. Never infer new
  // grants from the current filter after a workspace or revision change.
  for (const auto& value : versions) {
    const auto selected = value.toMap();
    const auto* item = find(selected.value("id").toString());
    if (!item || selected.value("revision").toString() != revisionOf(item->package) ||
        !item->fields.value("enabled").toBool() || !item->fields.value("canSelect").toBool() ||
        (selected.contains("scope") && selected.value("scope").toString() != item->preference))
      return tr("Reload this skill before saving.");
    const auto key = "model." + item->preference;
    if (allowed) next[key] = revisionOf(item->package);
    else next.remove(key);
  }
  const auto count = std::count_if(entries_.begin(), entries_.end(), [&](const auto& item) {
    return item.fields.value("enabled").toBool() && item.fields.value("canSelect").toBool() &&
      next.value("model." + item.preference).toString() == revisionOf(item.package);
  });
  if (allowed && count > skills::model_catalog::limit)
    return tr("Allow at most %1 Skills for model selection.").arg(skills::model_catalog::limit);
  return next == state_ ? QString{} : persist(next);
}

QString skill_manager::resetBuiltin(const QString& id, const QString& revision) {
  refresh();
  const auto* item = find(id);
  if (!item || !item->fields.value("customized").toBool() || revision != revisionOf(item->package))
    return tr("Reload this skill before saving.");
  auto next = state_;
  next.remove(overrideKey(id));
  next.remove("model." + item->preference);
  return persist(next);
}

QString skill_manager::remove(const QString& id, const QString& revision) {
  const auto* item = find(id);
  if (!item || item->fields.value("source") != personal || revision != revisionOf(item->package))
    return tr("Reload this skill before saving.");
  auto next = state_;
  next.remove(id);
  next.remove(item->preference);
  next.remove("model." + item->preference);
  return persist(next); // Snapshots can still be pinned by an approval in another chat.
}

QVariantList skill_manager::history(const QString& id) const {
  QVariantList result;
  const auto keyName = id.startsWith("org.wuwe.") ? overrideKey(id) : id;
  for (auto key : state_.value(keyName).toObject().value("versions").toArray()) {
    try {
      result.prepend(skills::describe(skills::thaw(directory_, key.toString())));
    }
    catch (...) {
      result.prepend(QVariantMap { { "version", tr("Unavailable") } });
    }
  }
  return result;
}

QString skill_manager::exportFile(const QString& id, const QUrl& url) const try {
  auto item = find(id);
  if (!item || !url.isLocalFile() || !url.toLocalFile().endsWith(".md", Qt::CaseInsensitive))
    return tr("Choose a local Markdown file.");
  const auto bytes = skills::markdown(item->fields).toUtf8();
  QSaveFile file(url.toLocalFile());
  if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
    return tr("Cannot write the Markdown file.");
  return {};
}
catch (const std::exception& e) {
  return QString::fromUtf8(e.what());
}

QString skill_manager::exportFolder(const QString& id, const QUrl& parent) const try {
  const auto* item = find(id);
  if (!item || !parent.isLocalFile()) return tr("Choose a local folder.");
  auto draft = item->fields;
  const auto files = draft.value("files").toMap();
  const auto command = draft.value("command").toString();
  QDir folder(parent.toLocalFile());
  if (!folder.exists() || folder.exists(command)) return tr("Choose a folder without a subfolder named %1.").arg(command);
  draft["body"] = draft.value("entry");
  // Validate names again, including for imported or extension-provided metadata.
  (void)skills::build(draft, "export.skill", "1.0.0");
  QTemporaryDir stage(folder.filePath(".skill-XXXXXX"));
  if (!stage.isValid()) return tr("Cannot write the Markdown file.");
  const auto write = [&](const QString& relative, const QString& text) {
    QFile file(stage.filePath(relative));
    const auto bytes = text.toUtf8();
    if (!QDir().mkpath(QFileInfo(file).absolutePath()) || !file.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
        file.write(bytes) != bytes.size() || !file.flush()) throw std::runtime_error("Cannot export Skill");
  };
  for (auto it = files.cbegin(); it != files.cend(); ++it) {
    write(it.key(), it.value().toString());
    if (it.key().startsWith("references/")) draft["references"] = "on-demand";
  }
  write("SKILL.md", skills::markdown(draft));
  if (!folder.rename(stage.path(), command)) return tr("Cannot write the Markdown file.");
  stage.setAutoRemove(false);
  return {};
} catch (const std::exception& e) {
  return QString::fromUtf8(e.what());
}

QVariantMap skill_manager::importFile(const QUrl& url) const try {
  const QFileInfo file(url.toLocalFile());
  if (!url.isLocalFile() || file.suffix().toLower() != "md")
    throw std::invalid_argument("Choose a Markdown file");
  if (file.fileName() == "SKILL.md") {
    const auto dir = file.dir();
    if (QFileInfo::exists(dir.filePath("skill.json")))
      throw std::invalid_argument("Install strict packages in skills/personal instead");
    auto result = skills::describe(skills::readFolder(dir.absolutePath(), ".", "draft.import"));
    result.remove("id");
    return result;
  }
  return skills::parseMarkdown(skills::readMarkdown(file.filePath()), file.completeBaseName());
}
catch (const std::exception& e) {
  return { { "error", QString::fromUtf8(e.what()) } };
}

QString skill_manager::match(const QString& text) const {
  if (text.startsWith('/'))
    return {};
  QString best;
  qsizetype score = 0;
  auto take = [&](const QString& command, const QString& phrase) {
    if (phrase.size() < 2 || !text.contains(phrase, Qt::CaseInsensitive))
      return;
    if (phrase.size() > score) {
      best = command;
      score = phrase.size();
    }
    else if (phrase.size() == score && best != command)
      best.clear();
  };
  for (const auto& item : entries_) {
    if (!item.fields.value("enabled").toBool())
      continue;
    const auto command = item.fields.value("command").toString();
    if (!item.fields.value("autoMatch").toBool() && command != "skill-creator")
      continue;
    for (const auto& phrase :
      item.fields.value("keywords").toString().split(QRegularExpression("[,，;；]")))
      take(command, phrase.trimmed());
    if (command == "skill-creator") {
      static const QRegularExpression intent(
        "(?:创建|新建|制作|做).{0,32}(?:技能|skill)|(?:create|make) (?:a |an )?.{0,32}skill\\b",
        QRegularExpression::CaseInsensitiveOption);
      if (intent.match(text).hasMatch())
        return command;
    }
  }
  return best;
}

skill_manager::selection skill_manager::select(const QString& text) try {
  // Recheck grants and package revisions before offering any catalog to a new run.
  if (!text.startsWith('/') && match(text).isEmpty() &&
      std::none_of(entries_.begin(), entries_.end(), [](const auto& item) {
        return item.fields.value("modelSelectable").toBool();
      }))
    return { .prompt = text };
  refresh();
  selection result { .prompt = text };
  static const QRegularExpression slash("^/([a-z][a-z0-9_-]*)(?:\\s+|$)");
  const auto token = slash.match(text);
  const auto name = token.hasMatch() ? token.captured(1) : match(text);
  if (name.isEmpty()) {
    if (text.startsWith('/')) return result;
    skills::model_catalog catalog;
    for (const auto& item : entries_) {
      if (!item.fields.value("modelSelectable").toBool()) continue;
      if (result.catalog.size() >= skills::model_catalog::limit)
        return { .error = tr("Allow at most %1 Skills for model selection.").arg(skills::model_catalog::limit) };
      const auto command = item.fields.value("command").toString().toStdString();
      catalog.add(command, item.package);
      result.catalog.emplace(command, skills::freeze(directory_, item.package).toStdString());
    }
    if (!result.catalog.empty()) result.entry_tokens = catalog.entryTokens();
    return result;
  }
  const entry* selected = nullptr;
  sdk::skill_registry available;
  for (const auto& item : entries_) {
    if (item.fields.value("command") == name)
      selected = &item;
    if (item.fields.value("enabled").toBool() && !available.register_package(item.package))
      return { .error = tr("Conflicting skill versions.") };
  }
  if (!selected || !selected->fields.value("enabled").toBool())
    return { .error = tr("Unknown or disabled skill: /%1").arg(name) };
  result.command = name;
  if (token.hasMatch())
    result.prompt = text.mid(token.capturedLength()).trimmed();
  if (name == "skill-creator") {
    result.creator = true;
    return result;
  }
  if (result.prompt.isEmpty())
    result.prompt = selected->fields.value("description").toString();
  const auto& d = selected->package->descriptor();
  const auto resolution = sdk::skill_resolver().resolve(available.snapshot(),
    { .roots = { { d.id, sdk::version_requirement::exact(d.version) } },
      .limits = { .max_skills = 32 } });
  if (!resolution)
    return { .error = tr("Check skill dependencies and enabled versions.") };
  for (const auto& item : resolution.skills) {
    result.entry_tokens += skills::entryTokens(item.package);
    result.snapshots.push_back(skills::freeze(directory_, item.package).toStdString());
  }
  return result;
}
catch (...) {
  return { .error = tr("Cannot verify the skill. Nothing was sent.") };
}

void skill_manager::cancelPreview() {
  if (!busy_)
    return;
  stop_.request_stop();
  ++generation_;
  busy_ = false;
  emit busyChanged();
}

void skill_manager::preview(const QVariantMap& draft, const QString& sample, bool create) try {
  if (busy_)
    return;
  const auto* creator = find("org.wuwe.skill-creator");
  if (sample.trimmed().isEmpty() || sample.size() > 24000 ||
      (create && (!creator || !creator->fields.value("enabled").toBool())))
    throw std::invalid_argument("Check your input and enable /skill-creator to generate a draft");
  auto client = client_ ? client_() : nullptr;
  if (!client)
    throw std::invalid_argument("Configure a model first");
  // A preview never joins the conversation, gets tools or writes a skill.
  llm_request request;
  if (create)
    request.messages.push_back({ .role = creator->fields.value("customized").toBool() ? "user" : "system",
      .content = creator->fields.value("body").toString().toStdString() });
  else {
    const auto package = skills::build(draft, "preview.skill", "1.0.0");
    request.messages.push_back({ .role = "user",
      .content = skills::describe(package).value("body").toString().toStdString(),
      .context_source = llm_context_source::skill });
  }
  request.messages.push_back({ .role = "user", .content = sample.toStdString() });
  stop_ = {};
  busy_ = true;
  emit busyChanged();
  auto* watcher = new QFutureWatcher<QString>(this);
  connect(watcher,
    &QFutureWatcher<QString>::finished,
    this,
    [this, watcher, create, generation = ++generation_] {
      watcher->deleteLater();
      if (generation != generation_)
        return;
      busy_ = false;
      emit busyChanged();
      auto text = watcher->result().trimmed();
      if (text.isEmpty()) {
        emit previewed({}, {}, tr("Model request failed. Check your connection."));
        return;
      }
      if (!create) {
        emit previewed({}, text, {});
        return;
      }
      if (text.startsWith("```") && text.endsWith("```"))
        text = text.section('\n', 1, -2);
      const auto parsed = QJsonDocument::fromJson(text.toUtf8()).object();
      QVariantMap fields;
      for (const auto key : { "name", "description", "command", "keywords", "body" })
        fields[key] = parsed.value(key).toString();
      if (fields.value("body").toString().isEmpty())
        fields["body"] = text;
      fields["tools"] = "none";
      fields["generated"] = true;
      emit previewed(fields, {}, {});
    });
  watcher->setFuture(
    QtConcurrent::run([client, request = std::move(request), stop = stop_.get_token()] {
      try {
        auto response = client->complete(request, stop);
        if (!response.error_code && response.content.size() <= 65536)
          return str(response.content);
      }
      catch (...) {
      }
      return QString {};
    }));
}
catch (const std::exception& e) {
  emit previewed({}, {}, QString::fromUtf8(e.what()));
}
} // namespace wuwe::runtime
