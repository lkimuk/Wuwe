#include "runtime_settings.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUuid>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <wuwe/agent/llm/llm_model_discovery.h>
#include <QSaveFile>
#include <QUrl>
#include <wuwe/agent/llm/llm_provider_registry.h>

namespace wuwe::runtime {
provider_settings provider_settings::environment() {
  return {qEnvironmentVariable("WUWE_RUNTIME_PROVIDER").trimmed(),
    qEnvironmentVariable("WUWE_RUNTIME_MODEL").trimmed(),
    qEnvironmentVariable("WUWE_RUNTIME_BASE_URL").trimmed()};
}

QString provider_settings::keyVariable() const {
  if (provider == "OpenAICompatible") return QStringLiteral("WUWE_RUNTIME_API_KEY");
  const auto* info = find_llm_provider(provider.toStdString());
  if (!info || !info->api_key_required || info->api_key_env_names.empty()) return {};
  return QString::fromStdString(info->api_key_env_names.front());
}

QString provider_settings::validationError() const {
  const auto* info = find_llm_provider(provider.toStdString());
  if (!info || model.trimmed().isEmpty()) return desktop_settings::tr("Choose a provider and model in Settings.");
  if (model.size() > 256 || model.contains(QChar::Null) || model.contains('\r') || model.contains('\n'))
    return desktop_settings::tr("Enter a single model name (up to 256 characters).");
  if (endpoint.isEmpty() && !info->base_url_required) return {};
  if (provider != "Ollama" && provider != "OpenAICompatible")
    return desktop_settings::tr("This provider uses a fixed endpoint.");
  const QUrl url(endpoint, QUrl::StrictMode);
  const bool local = url.host() == "localhost" || url.host() == "127.0.0.1" || url.host() == "::1";
  if (!url.isValid() || url.host().isEmpty() || url.authority().contains('@') || url.hasQuery() ||
      url.hasFragment() || endpoint.size() > 2048 || endpoint.contains('\\') ||
      (url.scheme() != "https" && !(local && url.scheme() == "http")))
    return desktop_settings::tr("Use HTTPS or local loopback HTTP. Omit credentials, query and fragment.");
  return {};
}

namespace {
constexpr int maxProfileBytes = 1024 * 1024;
constexpr int maxProfiles = 64;
provider_settings connection(const QVariantMap& item) {
  return {item.value("provider").toString(), item.value("model").toString(), item.value("endpoint").toString()};
}
int indexOf(const QVariantList& profiles, const QString& id) {
  for (int i = 0; i < profiles.size(); ++i)
    if (profiles[i].toMap().value("id").toString() == id) return i;
  return -1;
}
}

desktop_settings::desktop_settings(const QString& directory)
    : path_(QDir(directory).filePath("provider.json")) {
  // Never combine an environment endpoint with an unrelated saved profile.
  managed_ = qEnvironmentVariableIsSet("WUWE_RUNTIME_PROVIDER") ||
    qEnvironmentVariableIsSet("WUWE_RUNTIME_MODEL") || qEnvironmentVariableIsSet("WUWE_RUNTIME_BASE_URL");
  QFile file(path_);
  if (managed_) {
    current_ = provider_settings::environment();
  } else if (file.exists()) {
    problem_ = problem::invalidFile;
    if (!file.open(QIODevice::ReadOnly) || file.size() > maxProfileBytes) return;
    const auto object = QJsonDocument::fromJson(file.read(maxProfileBytes + 1)).object();
    auto records = object.value("profiles").toArray();
    auto selected = object.value("selected").toString();
    if (object.value("version").toInt() == 1 && object.size() == 4) {
      // Upgrade the legacy single profile only on the next explicit write.
      auto legacy = object;
      legacy.remove("version");
      selected = "default";
      legacy.insert("id", selected);
      legacy.insert("name", object.value("model").toString().left(80));
      records = {legacy};
    } else if (object.value("version").toInt() != 2 || !object.value("profiles").isArray() ||
               !object.value("selected").isString() || object.size() != 3) return;
    if (records.size() > maxProfiles) return;
    QVariantList loaded;
    QStringList names;
    for (const auto& record : records) {
      const auto item = record.toObject();
      const auto id = item.value("id").toString();
      const auto name = item.value("name").toString();
      if (item.size() != 5 || !item.value("provider").isString() || !item.value("model").isString() ||
          !item.value("endpoint").isString() || id.isEmpty() || indexOf(loaded, id) >= 0 ||
          name.trimmed().isEmpty() || name.size() > 80 || names.contains(name, Qt::CaseInsensitive) ||
          !connection(item.toVariantMap()).validationError().isEmpty()) return;
      names.append(name);
      loaded.append(item.toVariantMap());
    }
    const int active = indexOf(loaded, selected);
    if (active < 0 && !selected.isEmpty()) return;
    profiles_ = loaded;
    selected_ = selected;
    if (active >= 0) current_ = connection(loaded[active].toMap());
  }
  if (!current_.validationError().isEmpty()) {
    current_ = {};
    problem_ = problem::invalidProfile;
    return;
  }
  const auto key = current_.keyVariable();
  problem_ = !key.isEmpty() && qEnvironmentVariableIsEmpty(key.toLatin1().constData())
    ? problem::missingKey : problem::none;
}

QString desktop_settings::issue() const {
  switch (problem_) {
  case problem::invalidFile: return tr("Invalid provider settings. Replace them in Settings.");
  case problem::invalidProfile:
    return managed_ ? tr("Invalid environment profile. Check provider, model and endpoint.")
                    : tr("Choose a provider and model in Settings.");
  case problem::missingKey: return tr("Set %1 in the environment and restart.").arg(current_.keyVariable());
  case problem::none: return {};
  }
  return {};
}

QStringList desktop_settings::providers() const {
  QStringList ids;
  for (const auto& provider : list_llm_providers()) ids.append(QString::fromStdString(provider.id));
  return ids;
}
QString desktop_settings::version() const { return QCoreApplication::applicationVersion(); }
QString desktop_settings::keyVariable(const QString& provider) const {
  return provider_settings{provider, {}, {}}.keyVariable();
}
QString desktop_settings::save(const QString& provider, const QString& model, const QString& endpoint) {
  return saveModelProfile(selected_, model.trimmed().left(80), provider, model, endpoint);
}

QString desktop_settings::defaultEndpoint(const QString& provider) const {
  const auto* info = find_llm_provider(provider.toStdString());
  return info ? QString::fromStdString(info->default_base_url) : QString{};
}

QString desktop_settings::saveModelProfile(const QString& id, const QString& name,
  const QString& provider, const QString& model, const QString& endpoint) {
  const provider_settings next{provider.trimmed(), model.trimmed(), endpoint.trimmed()};
  const auto error = next.validationError();
  if (!error.isEmpty()) return error;
  const auto label = name.trimmed();
  if (label.isEmpty() || label.size() > 80) return tr("Enter a profile name (up to 80 characters).");
  for (const auto& entry : profiles_) {
    const auto item = entry.toMap();
    if (item.value("id") != id && item.value("name").toString().compare(label, Qt::CaseInsensitive) == 0)
      return tr("This name is already in use.");
  }
  auto profiles = profiles_;
  const auto key = id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : id;
  const QVariantMap item{{"id", key}, {"name", label}, {"provider", next.provider},
    {"model", next.model}, {"endpoint", next.endpoint}};
  if (id.isEmpty()) {
    if (profiles.size() >= maxProfiles) return tr("Too many profiles.");
    profiles.append(item);
  } else {
    const int index = indexOf(profiles, id);
    if (index < 0) return tr("Profile not found.");
    profiles[index] = item;
  }
  return persist(profiles, selected_.isEmpty() ? key : selected_);
}

QString desktop_settings::selectModelProfile(const QString& id) {
  if (indexOf(profiles_, id) < 0) return tr("Profile not found.");
  return persist(profiles_, id);
}

QString desktop_settings::deleteModelProfile(const QString& id) {
  const int index = indexOf(profiles_, id);
  if (index < 0) return tr("Profile not found.");
  auto profiles = profiles_;
  profiles.removeAt(index);
  return persist(profiles, selected_ == id ? QString{} : selected_);
}

QString desktop_settings::persist(const QVariantList& profiles, const QString& selected) {
  if (managed_) return tr("The launch environment controls this profile.");
  const auto data = QJsonDocument(QJsonObject{{"version", 2}, {"selected", selected},
    {"profiles", QJsonArray::fromVariantList(profiles)}}).toJson();
  QSaveFile file(path_);
  if (data.size() > maxProfileBytes || !file.open(QIODevice::WriteOnly) ||
      file.write(data) != data.size() || !file.commit()) return tr("Cannot save settings. Check the application data folder.");
  profiles_ = profiles;
  selected_ = selected;
  const auto next = connection(profiles_.value(indexOf(profiles_, selected_)).toMap());
  saved_ = next.provider != current_.provider || next.model != current_.model || next.endpoint != current_.endpoint;
  emit saved();
  return {};
}

void desktop_settings::testConnection(const QString& id) {
  const auto index = indexOf(profiles_, id);
  if (managed_ || testing_ || index < 0) return;
  const auto profile = connection(profiles_[index].toMap());
  auto* watcher = new QFutureWatcher<int>(this);
  connect(watcher, &QFutureWatcher<int>::finished, this, [this, watcher] {
    const auto count = watcher->result();
    watcher->deleteLater();
    testing_ = false;
    emit testingChanged();
    emit connectionTested(count >= 0, count >= 0 ? tr("Connection successful. Models: %1").arg(count)
      : tr("Could not list models. Check the service address and credentials."));
  });
  testing_ = true;
  emit testingChanged();
  watcher->setFuture(QtConcurrent::run([profile] {
    try {
      llm_client_config config;
      config.base_url = profile.endpoint.toStdString();
      config.load_api_key_from_environment = false;
      config.timeout = 10000;
      const auto key = profile.keyVariable();
      if (!key.isEmpty()) {
        config.api_key = llm_client_config::load_env_value(key.toStdString().c_str());
        if (config.api_key.empty()) return -1;
      }
      const auto result = list_llm_models(profile.provider.toStdString(), std::move(config));
      return result.error_code ? -1 : static_cast<int>(result.models.size());
    } catch (...) { return -1; }
  }));
}
} // namespace wuwe::runtime
