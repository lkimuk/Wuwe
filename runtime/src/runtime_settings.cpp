#include "runtime_settings.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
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

desktop_settings::desktop_settings(const QString& directory)
    : path_(QDir(directory).filePath("provider.json")) {
  // Never combine an environment endpoint with an unrelated saved profile.
  managed_ = qEnvironmentVariableIsSet("WUWE_RUNTIME_PROVIDER") ||
    qEnvironmentVariableIsSet("WUWE_RUNTIME_MODEL") || qEnvironmentVariableIsSet("WUWE_RUNTIME_BASE_URL");
  QFile file(path_);
  if (managed_) {
    current_ = provider_settings::environment();
  } else if (file.exists()) {
    issue_ = tr("Invalid provider settings. Replace them in Settings.");
    if (!file.open(QIODevice::ReadOnly) || file.size() > 16384) return;
    const auto object = QJsonDocument::fromJson(file.read(16385)).object();
    if (object.size() != 4 || object.value("version").toInt() != 1 || !object.value("endpoint").isString()) return;
    current_ = {object.value("provider").toString(), object.value("model").toString(), object.value("endpoint").toString()};
  }
  issue_ = current_.validationError();
  if (!issue_.isEmpty()) {
    current_ = {};
    if (managed_) issue_ = tr("Invalid environment profile. Check provider, model and endpoint.");
    return;
  }
  const auto key = current_.keyVariable();
  if (!key.isEmpty() && qEnvironmentVariableIsEmpty(key.toLatin1().constData()))
    issue_ = tr("Set %1 in the environment and restart.").arg(key);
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
  if (managed_ || saved_) return tr("Restart before changing the profile.");
  const provider_settings next{provider.trimmed(), model.trimmed(), endpoint.trimmed()};
  const auto error = next.validationError();
  if (!error.isEmpty()) return error;
  const auto data = QJsonDocument(QJsonObject{{"version", 1}, {"provider", next.provider},
    {"model", next.model}, {"endpoint", next.endpoint}}).toJson();
  QSaveFile file(path_);
  if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
    return tr("Cannot save settings. Check the application data folder.");
  saved_ = true;
  emit saved();
  return {};
}
} // namespace wuwe::runtime
