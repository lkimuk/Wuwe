#include "service_settings.hpp"
#include "runtime_settings.hpp"
#include <QDir>
#include "runtime_services.hpp"
#include <QFile>
#include <QFutureWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QtConcurrent/QtConcurrentRun>

namespace wuwe::runtime {
namespace {
constexpr int maxBytes = 1024 * 1024;
const QVariantMap defaults{{"baseUrl", "https://api.openai.com"}, {"model", "text-embedding-3-small"},
  {"requireKey", true}, {"tikaUrl", ""}};

QJsonObject readObject(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly) || file.size() > maxBytes) return {};
  return QJsonDocument::fromJson(file.read(maxBytes + 1)).object();
}

bool writeObject(const QString& path, const QJsonObject& object) {
  const auto data = QJsonDocument(object).toJson();
  QSaveFile file(path);
  return data.size() <= maxBytes && file.open(QIODevice::WriteOnly) &&
    file.write(data) == data.size() && file.commit();
}

bool validUrl(const QString& url) {
  if (url.isEmpty()) return true;
  // Knowledge, Tika and MCP retain their own HTTPS/loopback-only policy.
  const QUrl parsed(url, QUrl::StrictMode);
  const auto host = parsed.host();
  const bool local = host == "localhost" || host == "127.0.0.1" || host == "::1";
  return (parsed.scheme() == "https" || local) &&
    provider_settings{"OpenAICompatible", "service", url}.endpointError().isEmpty();
}

bool validKnowledge(const QVariantMap& item) {
  if (item.size() != defaults.size()) return false;
  for (auto it = defaults.begin(); it != defaults.end(); ++it)
    if (item.value(it.key()).metaType() != it.value().metaType()) return false;
  const auto model = item.value("model").toString();
  return validUrl(item.value("baseUrl").toString()) && validUrl(item.value("tikaUrl").toString()) &&
    model.size() <= 256 && !model.contains(QChar::Null) && !model.contains('\n') && !model.contains('\r');
}

int findServer(const QVariantList& servers, const QString& id) {
  for (int i = 0; i < servers.size(); ++i)
    if (servers[i].toMap().value("id").toString().compare(id, Qt::CaseInsensitive) == 0) return i;
  return -1;
}

bool singleLine(const QString& value) {
  return !value.trimmed().isEmpty() && value.size() <= 4096 && !value.contains(QChar::Null) &&
    !value.contains('\n') && !value.contains('\r');
}

QString validateServer(const QVariantMap& item) {
  const auto id = item.value("id").toString();
  if (!singleLine(id) || id.size() > 80) return service_settings::tr("Enter a server name (up to 80 characters).");
  if (item.value("type") == "http") {
    const auto url = item.value("url").toString();
    if (url.isEmpty() || !validUrl(url)) return service_settings::tr("Use HTTPS or local loopback HTTP without credentials, query or fragment.");
    return {};
  }
  if (item.value("type") != "stdio" || !singleLine(item.value("command").toString()))
    return service_settings::tr("Enter an executable, with arguments on separate rows.");
  const auto cwd = item.value("cwd").toString();
  if (!cwd.isEmpty() && (!singleLine(cwd) || !QDir::isAbsolutePath(cwd)))
    return service_settings::tr("Use an absolute working directory or leave it empty.");
  const auto args = item.value("args").toList();
  const auto env = item.value("passEnv").toList();
  if (args.size() > 128 || env.size() > 64) return service_settings::tr("Too many arguments or environment variables.");
  for (const auto& arg : args)
    if (arg.metaType().id() != QMetaType::QString || !singleLine(arg.toString())) return service_settings::tr("Invalid argument.");
  static const QRegularExpression variable("^[A-Za-z_][A-Za-z_0-9]{0,127}$");
  QStringList seen;
  for (const auto& key : env) {
    const auto name = key.toString();
    if (key.metaType().id() != QMetaType::QString || !variable.match(name).hasMatch() ||
        seen.contains(name, Qt::CaseInsensitive)) return service_settings::tr("Use unique environment variable names, not values.");
    seen.append(name);
  }
  return {};
}
} // namespace

service_settings::service_settings(const QString& directory)
    : root_(directory), knowledge_path_(QDir(directory).filePath("knowledge.json")),
      servers_path_(QDir(directory).filePath("mcp.json")), knowledge_(defaults) {
  if (QFile::exists(knowledge_path_)) {
    const auto item = readObject(knowledge_path_).toVariantMap();
    if (validKnowledge(item)) knowledge_ = item;
    else knowledge_invalid_ = true;
  }
  if (!QFile::exists(servers_path_)) return;
  servers_invalid_ = true;
  const auto root = readObject(servers_path_);
  if (root.size() != 1 || !root.value("mcpServers").isObject()) return;
  const auto entries = root.value("mcpServers").toObject();
  if (entries.size() > 64) return;
  QVariantList loaded;
  for (auto it = entries.begin(); it != entries.end(); ++it) {
    const auto obj = it.value().toObject();
    if (!obj.value("enabled").isBool() || findServer(loaded, it.key()) >= 0) return;
    if (obj.value("type").toString() == "http") {
      if (obj.size() != 3 || !obj.value("url").isString()) return;
    } else if (obj.size() != 6 || !obj.value("args").isArray() || !obj.value("passEnv").isArray() ||
               !obj.value("command").isString() || !obj.value("cwd").isString()) return;
    auto item = obj.toVariantMap();
    item.insert("id", it.key());
    if (!validateServer(item).isEmpty()) return;
    loaded.append(item);
  }
  servers_ = loaded;
  servers_invalid_ = false;
}

QString service_settings::saveKnowledgeSettings(const QString& baseUrl, const QString& model,
  bool requireKey, const QString& tikaUrl) {
  if (testing_) return tr("Wait for the current operation to finish.");
  const QVariantMap next{{"baseUrl", baseUrl.trimmed()}, {"model", model.trimmed()},
    {"requireKey", requireKey}, {"tikaUrl", tikaUrl.trimmed()}};
  if (!validKnowledge(next)) return tr("Check the model name and URLs. Use HTTPS or loopback HTTP without credentials.");
  if (!writeObject(knowledge_path_, QJsonObject::fromVariantMap(next))) return tr("Cannot save knowledge settings.");
  knowledge_ = next;
  knowledge_invalid_ = false;
  emit knowledgeChanged();
  return {};
}

QString service_settings::resetKnowledgeSettings() {
  return saveKnowledgeSettings(defaults.value("baseUrl").toString(), defaults.value("model").toString(), true, {});
}

void service_settings::testEmbedding() {
  if (testing_) return;
  auto base = knowledge_.value("baseUrl").toString();
  const auto model = knowledge_.value("model").toString();
  const bool auth = knowledge_.value("requireKey").toBool();
  if (knowledge_invalid_ || base.isEmpty() || model.isEmpty()) {
    emit embeddingTested(false, tr("Save a service address and model first."));
    return;
  }
  if (auth && qEnvironmentVariableIsEmpty("WUWE_RUNTIME_EMBEDDING_API_KEY")) {
    emit embeddingTested(false, tr("Set WUWE_RUNTIME_EMBEDDING_API_KEY before testing."));
    return;
  }
  auto* watcher = new QFutureWatcher<int>(this);
  connect(watcher, &QFutureWatcher<int>::finished, this, [this, watcher] {
    const auto dimensions = watcher->result();
    watcher->deleteLater();
    testing_ = false;
    emit testingChanged();
    emit embeddingTested(dimensions > 0, dimensions > 0 ? tr("Connected · %1 dimensions").arg(dimensions)
      : tr("Embedding test failed. Check the service, model and credentials."));
  });
  testing_ = true;
  emit testingChanged();
  watcher->setFuture(QtConcurrent::run([settings = knowledge_] {
    try { return probe_embedding(settings); } catch (...) { return 0; }
  }));
}

bool service_settings::hasKnowledge() const {
  return !knowledge_invalid_ && has_knowledge(root_, knowledge_);
}

void service_settings::importKnowledge(const QUrl& file) {
  if (testing_) return;
  if (knowledge_invalid_ || !file.isLocalFile() || !file.host().isEmpty()) {
    emit importFinished(false, tr("Choose a local document and save valid settings first."));
    return;
  }
  auto* watcher = new QFutureWatcher<int>(this);
  connect(watcher, &QFutureWatcher<int>::finished, this, [this, watcher] {
    const auto count = watcher->result();
    watcher->deleteLater();
    testing_ = false;
    emit testingChanged();
    if (count > 0) emit knowledgeChanged();
    emit importFinished(count > 0, count > 0 ? tr("Indexed %1 passages.").arg(count)
      : tr("Import failed. Check file size, format, embedding service and Tika settings."));
  });
  testing_ = true;
  emit testingChanged();
  watcher->setFuture(QtConcurrent::run([root = root_, settings = knowledge_, path = file.toLocalFile()] {
    try { return index_document(root, settings, path); } catch (...) { return 0; }
  }));
}

QString service_settings::clearKnowledge() {
  if (testing_ || !hasKnowledge() || !clear_knowledge(root_, knowledge_))
    return tr("Cannot clear the index. Close active searches and try again.");
  emit knowledgeChanged();
  return {};
}

void service_settings::testMcpServer(const QString& id) {
  const auto index = findServer(servers_, id);
  if (testing_ || index < 0) return;
  const auto server = servers_[index].toMap();
  if (!server.value("enabled").toBool()) return;
  auto* watcher = new QFutureWatcher<bool>(this);
  connect(watcher, &QFutureWatcher<bool>::finished, this, [this, watcher] {
    const bool ok = watcher->result();
    watcher->deleteLater();
    testing_ = false;
    emit testingChanged();
    emit mcpTested(ok, ok ? tr("MCP handshake successful.") : tr("MCP handshake failed. Check the server configuration."));
  });
  testing_ = true;
  emit testingChanged();
  watcher->setFuture(QtConcurrent::run([server] {
    try { return probe_mcp(server); } catch (...) { return false; }
  }));
}

QString service_settings::saveMcpServer(const QString& original, const QVariantMap& draft) {
  const auto id = draft.value("id").toString().trimmed();
  const int index = findServer(servers_, original);
  if (!original.isEmpty() && index < 0) return tr("Server not found.");
  const int existing = findServer(servers_, id);
  if (existing >= 0 && existing != index) return tr("This server name is already in use.");
  QVariantMap item{{"id", id}, {"type", draft.value("type").toString()}, {"enabled", false}};
  if (item.value("type") == "http") item.insert("url", draft.value("url").toString().trimmed());
  else {
    item.insert("command", draft.value("command").toString().trimmed());
    item.insert("cwd", draft.value("cwd").toString().trimmed());
    item.insert("args", draft.value("args").toList());
    item.insert("passEnv", draft.value("passEnv").toList());
  }
  const auto error = validateServer(item);
  if (!error.isEmpty()) return error;
  auto next = servers_;
  if (index < 0) next.append(item);
  else next[index] = item;
  return persistServers(next);
}

QString service_settings::setMcpServerEnabled(const QString& id, bool enabled) {
  const auto index = findServer(servers_, id);
  if (index < 0) return tr("Server not found.");
  auto next = servers_;
  auto item = next[index].toMap();
  item.insert("enabled", enabled);
  next[index] = item;
  return persistServers(next);
}

QString service_settings::removeMcpServer(const QString& id) {
  const auto index = findServer(servers_, id);
  if (index < 0) return tr("Server not found.");
  auto next = servers_;
  next.removeAt(index);
  return persistServers(next);
}

QString service_settings::persistServers(const QVariantList& servers) {
  if (servers_invalid_ || servers.size() > 64) return tr("Check mcp.json and the 64-server limit.");
  QJsonObject entries;
  for (const auto& server : servers) {
    auto item = server.toMap();
    const auto id = item.take("id").toString();
    entries.insert(id, QJsonObject::fromVariantMap(item));
  }
  if (!writeObject(servers_path_, {{"mcpServers", entries}})) return tr("Cannot save MCP settings.");
  servers_ = servers;
  emit serversChanged();
  return {};
}
} // namespace wuwe::runtime
