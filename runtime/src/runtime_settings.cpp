#include "runtime_settings.hpp"
#include "profile_secret.hpp"
#include "runtime_context.hpp"
#include <nlohmann/json.hpp>
#include <wuwe/common/sha256.hpp>
#include <QRegularExpression>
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
#include <QSettings>
#include <QUrl>
#include <wuwe/agent/llm/llm_provider_registry.h>

namespace wuwe::runtime {
provider_settings provider_settings::environment() {
  return {qEnvironmentVariable("WUWE_RUNTIME_PROVIDER").trimmed(),
    qEnvironmentVariable("WUWE_RUNTIME_MODEL").trimmed(),
    qEnvironmentVariable("WUWE_RUNTIME_BASE_URL").trimmed()};
}

std::string provider_settings::contextKey() const {
  // Match existing desktop.ini keys, including saved manual overrides.
  return common::sha256_hex(nlohmann::json::array({provider.toStdString(), endpoint.toStdString(),
    model.toStdString(), analysisModel.toStdString()}).dump());
}

llm_model_window provider_settings::contextWindow(const std::vector<llm_model_info>& catalog) const {
  const auto chat = resolve_llm_model_window(provider.toStdString(), model.toStdString(), catalog);
  if (analysisModel.isEmpty() || analysisModel == model) return chat;
  // A tool loop can switch models while sharing one request budget.
  const auto analysis = resolve_llm_model_window(provider.toStdString(), analysisModel.toStdString(), catalog);
  auto result = chat.tokens <= analysis.tokens ? chat : analysis;
  if (!result.tokens) {
    // One unknown peer: never raise a smaller known limit. A larger known
    // limit cannot establish a hard cap for the pair, so use the UI reference.
    const auto known = chat.tokens ? chat : analysis;
    if (known.tokens && known.tokens <= context::default_window) result = known;
  }
  result.max_output_tokens = chat.max_output_tokens && analysis.max_output_tokens
    ? (std::min)(chat.max_output_tokens, analysis.max_output_tokens)
    : (std::max)(chat.max_output_tokens, analysis.max_output_tokens);
  return result;
}

QString provider_settings::keyVariable() const {
  if (provider == "OpenAICompatible") return QStringLiteral("WUWE_RUNTIME_API_KEY");
  const auto* info = find_llm_provider(provider.toStdString());
  if (!info || !info->api_key_required || info->api_key_env_names.empty()) return {};
  return QString::fromStdString(info->api_key_env_names.front());
}

bool provider_settings::needsKey() const {
  return requireKey && provider != "Ollama";
}

QByteArray provider_settings::keyContext() const {
  // This label is part of the saved key format, not the desktop display name.
  return QJsonDocument(QJsonArray{"Wuwe Runtime", profileId, provider, endpoint}).toJson(QJsonDocument::Compact);
}

QByteArray provider_settings::resolveKey() const {
  if (!protectedKey.isEmpty()) return unprotect_key(protectedKey, keyContext());
  const auto variable = keyVariable();
  return useEnvironment && needsKey() && !variable.isEmpty() ? qgetenv(variable.toLatin1().constData()) : QByteArray{};
}

QString provider_settings::endpointError() const {
  const auto* info = find_llm_provider(provider.toStdString());
  if (!info) return desktop_settings::tr("Select a model provider.");
  if (endpoint.isEmpty()) return info->base_url_required ? desktop_settings::tr("Enter the provider base URL first.") : QString{};
  if (useEnvironment && provider != "Ollama" && provider != "OpenAICompatible")
    return desktop_settings::tr("This provider uses a fixed endpoint.");
  const QUrl url(endpoint, QUrl::StrictMode);
  if (!url.isValid() || url.host().isEmpty() || endpoint.size() > 2048 || endpoint.contains('\\') ||
      (url.scheme() != "https" && url.scheme() != "http"))
    return desktop_settings::tr("Enter a valid HTTP or HTTPS base URL.");
  if (url.authority().contains('@') || url.hasQuery() || url.hasFragment())
    return desktop_settings::tr("Remove credentials, query parameters and fragments from the base URL.");
  const bool local = url.host() == "localhost" || url.host() == "127.0.0.1" || url.host() == "::1";
  // A manually entered model key belongs to this endpoint. Never implicitly
  // forward a process-wide credential to a remote plaintext endpoint.
  if (useEnvironment && url.scheme() == "http" && !local)
    return desktop_settings::tr("For remote HTTP, enter the model key directly instead of using an environment variable.");
  return {};
}

QString provider_settings::validationError() const {
  const auto error = endpointError();
  if (!error.isEmpty()) return error;
  if (model.trimmed().isEmpty()) return desktop_settings::tr("Select a chat model or enter its ID manually.");
  const auto invalid = [](const QString& id) {
    return id.size() > 256 || id.contains(QChar::Null) || id.contains('\r') || id.contains('\n');
  };
  if (invalid(model) || invalid(analysisModel))
    return desktop_settings::tr("Enter a single model name (up to 256 characters).");
  return {};
}

namespace {
constexpr int maxProfileBytes = 1024 * 1024;
constexpr int maxProfiles = 64;
bool nonChatModel(const QString& id) {
  static const QRegularExpression pattern("(^|/)(tts-|whisper-|dall-e|sora-)|embed|rerank|moderation|content[-_]safety|text[-_]to[-_]speech",
    QRegularExpression::CaseInsensitiveOption);
  return pattern.match(id).hasMatch();
}
provider_settings connection(const QVariantMap& item) {
  return {item.value("provider").toString(), item.value("model").toString(), item.value("endpoint").toString(),
    item.value("analysisModel").toString(), item.value("id").toString(), item.value("protectedKey").toString(),
    item.value("requireKey", item.value("provider") != "Ollama").toBool(), item.value("useEnvironment", true).toBool()};
}
provider_settings activeConnection(const QVariantMap& item) {
  auto result = connection(item);
  if (item.contains("chatModel")) result.model = item.value("chatModel").toString();
  return result;
}
int indexOf(const QVariantList& profiles, const QString& id) {
  for (int i = 0; i < profiles.size(); ++i)
    if (profiles[i].toMap().value("id").toString() == id) return i;
  return -1;
}
}

QString desktop_settings::setPromptSuggestionsEnabled(bool enabled) {
  if (enabled == promptSuggestionsEnabled_) return {};
  QSettings storage(desktopPath_, QSettings::IniFormat);
  storage.setValue("Agent/PromptSuggestions", enabled);
  storage.sync();
  const bool saved = storage.status() == QSettings::NoError;
  if (saved) promptSuggestionsEnabled_ = enabled;
  emit promptSuggestionsEnabledChanged(promptSuggestionsEnabled_);
  return saved ? QString{} : tr("Cannot save settings. Check the application data folder.");
}

desktop_settings::desktop_settings(const QString& directory)
    : path_(QDir(directory).filePath("provider.json")), desktopPath_(QDir(directory).filePath("desktop.ini")) {
  promptSuggestionsEnabled_ = QSettings(desktopPath_, QSettings::IniFormat)
    .value("Agent/PromptSuggestions", true).toBool();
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
    } else if ((object.value("version").toInt() != 2 && object.value("version").toInt() != 3) || !object.value("profiles").isArray() ||
               !object.value("selected").isString() || object.size() != 3) return;
    if (records.size() > maxProfiles) return;
    QVariantList loaded;
    QStringList names;
    for (const auto& record : records) {
      auto item = record.toObject();
      if (object.value("version").toInt() < 3) {
        if (item.size() != 5) return;
        item.insert("analysisModel", QString{});
        item.insert("requireKey", item.value("provider").toString() != "Ollama");
        item.insert("protectedKey", QString{});
        item.insert("useEnvironment", true);
      }
      const auto id = item.value("id").toString();
      const auto name = item.value("name").toString();
      if (item.contains("chatModel") && (!item.value("chatModel").isString() ||
          !activeConnection(item.toVariantMap()).validationError().isEmpty())) return;
      if (item.size() != (item.contains("chatModel") ? 10 : 9) || !item.value("analysisModel").isString() || !item.value("protectedKey").isString() ||
          !item.value("requireKey").isBool() || !item.value("useEnvironment").isBool() || !item.value("provider").isString() || !item.value("model").isString() ||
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
    if (active >= 0) current_ = activeConnection(loaded[active].toMap());
  }
  validateCurrent();
}

void desktop_settings::validateCurrent() {
  if (!current_.validationError().isEmpty()) {
    current_ = {};
    problem_ = problem::invalidProfile;
    return;
  }
  problem_ = (current_.needsKey() || !current_.protectedKey.isEmpty()) && current_.resolveKey().isEmpty()
    ? problem::missingKey : problem::none;
}

QString desktop_settings::issue() const {
  switch (problem_) {
  case problem::invalidFile: return tr("Invalid provider settings. Replace them in Settings.");
  case problem::invalidProfile:
    return managed_ ? tr("Invalid environment profile. Check provider, model and endpoint.")
                    : tr("Choose a provider and model in Settings.");
  case problem::missingKey:
    return current_.useEnvironment ? tr("Set %1 in the environment and restart.").arg(current_.keyVariable())
      : tr("Edit the model connection and enter a replacement API key.");
  case problem::none: return {};
  }
  return {};
}

QVariantList desktop_settings::modelProfiles() const {
  QVariantList result;
  for (const auto& entry : profiles_) {
    auto item = entry.toMap();
    item.insert("hasKey", !item.take("protectedKey").toString().isEmpty());
    result.append(item);
  }
  return result;
}

QVariantList desktop_settings::modelProviders() const {
  QVariantList options;
  for (const auto& info : list_llm_providers()) {
    const auto id = QString::fromStdString(info.id);
    options.append(QVariantMap{{"id", id}, {"displayName", QString::fromStdString(info.display_name)},
      {"baseUrl", defaultEndpoint(id)}, {"requireKey", info.api_key_required && id != "OpenAICompatible"},
      {"model", info.recommended_models.empty() ? QString{} : QString::fromStdString(info.recommended_models.front())}});
  }
  return options;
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
  auto next = connection(profiles_.value(indexOf(profiles_, id)).toMap());
  if (next.provider != provider || next.endpoint != endpoint) next = {};
  next.provider = provider.trimmed();
  next.model = model.trimmed();
  next.endpoint = endpoint.trimmed();
  return storeProfile(id, name, next);
}

provider_settings desktop_settings::draft(const QString& id, const QVariantMap& fields) const {
  auto next = connection(fields);
  next.profileId = id;
  next.model = next.model.trimmed();
  next.analysisModel = next.analysisModel.trimmed();
  next.endpoint = next.endpoint.trimmed();
  const auto previous = connection(profiles_.value(indexOf(profiles_, id)).toMap());
  if (next.provider == "OpenAICompatible" && next.endpoint != previous.endpoint) {
    // Accept pasted API routes as well as the base URL. Never change the authority.
    const QUrl url(next.endpoint, QUrl::StrictMode);
    if (url.isValid() && !url.host().isEmpty() && !url.hasQuery() && !url.hasFragment()) {
      while (next.endpoint.endsWith('/')) next.endpoint.chop(1);
      for (const auto& suffix : {QStringLiteral("/chat/completions"), QStringLiteral("/models")}) {
        if (next.endpoint.endsWith(suffix)) {
          next.endpoint.chop(suffix.size());
          break;
        }
      }
    }
  }
  if (next.endpoint == defaultEndpoint(next.provider)) next.endpoint.clear();
  next.protectedKey.clear();
  next.useEnvironment = fields.value("useEnvironment").toBool() && next.needsKey();
  if (!next.useEnvironment && !fields.value("clearKey").toBool() && next.keyContext() == previous.keyContext())
    next.protectedKey = previous.protectedKey;
  return next;
}

QString desktop_settings::addressError(const QVariantMap& fields) const {
  return draft({}, fields).endpointError();
}

QString desktop_settings::saveConnection(const QString& id, const QString& name, const QVariantMap& fields, const QString& key) {
  auto next = draft(id, fields);
  const auto validation = next.validationError();
  if (!validation.isEmpty()) return validation;
  if (nonChatModel(next.model) || nonChatModel(next.analysisModel))
    return tr("Choose text-generation models for chat and analysis, not embeddings, speech or reranking models.");
  if (id.isEmpty()) next.profileId = QUuid::createUuid().toString(QUuid::WithoutBraces);
  if (!key.isEmpty()) {
    if (key.size() > 4096 || key.contains(QChar::Null) || key.contains('\r') || key.contains('\n') || key.trimmed().isEmpty())
      return tr("Enter a valid single-line API key.");
    next.useEnvironment = false;
    next.protectedKey = protect_key(key.trimmed(), next.keyContext());
    if (next.protectedKey.isEmpty()) return tr("Secure storage is unavailable. Use an environment variable instead.");
  }
  if (next.needsKey() && !next.useEnvironment && next.resolveKey().isEmpty())
    return tr("Enter an API key or select an environment variable.");
  return storeProfile(id, name, next);
}

QString desktop_settings::storeProfile(const QString& id, const QString& name, const provider_settings& next) {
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
  const auto key = !id.isEmpty() ? id : !next.profileId.isEmpty() ? next.profileId
    : QUuid::createUuid().toString(QUuid::WithoutBraces);
  QVariantMap item{{"id", key}, {"name", label}, {"provider", next.provider},
    {"model", next.model}, {"endpoint", next.endpoint}, {"analysisModel", next.analysisModel},
    {"requireKey", next.needsKey()}, {"protectedKey", next.protectedKey}, {"useEnvironment", next.useEnvironment}};
  if (id.isEmpty()) {
    if (profiles.size() >= maxProfiles) return tr("Too many profiles.");
    profiles.append(item);
  } else {
    const int index = indexOf(profiles, id);
    if (index < 0) return tr("Profile not found.");
    // The composer selection belongs to this endpoint and default model, not the label.
    const auto previous = profiles[index].toMap();
    if (previous.contains("chatModel") && previous.value("provider") == next.provider &&
        previous.value("endpoint") == next.endpoint && previous.value("model") == next.model)
      item.insert("chatModel", previous.value("chatModel"));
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
  const auto data = QJsonDocument(QJsonObject{{"version", 3}, {"selected", selected},
    {"profiles", QJsonArray::fromVariantList(profiles)}}).toJson();
  QSaveFile file(path_);
  if (data.size() > maxProfileBytes || !file.open(QIODevice::WriteOnly) ||
      file.write(data) != data.size() || !file.commit()) return tr("Cannot save settings. Check the application data folder.");
  profiles_ = profiles;
  selected_ = selected;
  const auto next = activeConnection(profiles_.value(indexOf(profiles_, selected_)).toMap());
  if (next != current_ || problem_ == problem::invalidFile) {
    auto prior = current_;
    prior.model = next.model;
    const bool catalogChanged = prior != next;
    if (catalogChanged) {
      chatStop_.request_stop();
      chatModels_.clear();
      chatCatalog_.clear();
      loadingChatModels_ = false;
    }
    current_ = next;
    validateCurrent();
    if (catalogChanged) emit chatCatalogChanged();
    emit connectionChanged();
    emit issueChanged();
  }
  emit saved();
  return {};
}

namespace {
llm_model_list_result catalog(const provider_settings& profile, const QString& key, std::stop_token stop) {
  llm_client_config config;
  config.base_url = profile.endpoint.toStdString();
  config.load_api_key_from_environment = false;
  config.timeout = 10000;
  config.require_api_key = profile.needsKey();
  config.api_key = key.isEmpty() ? profile.resolveKey().toStdString() : key.trimmed().toStdString();
  if ((config.require_api_key || !profile.protectedKey.isEmpty()) && config.api_key.empty())
    throw std::invalid_argument("Missing API key");
  return list_llm_models(profile.provider.toStdString(), std::move(config), {}, stop);
}
QStringList chatModelIds(const llm_model_list_result& result) {
  if (result.error_code) return {};
  QStringList models;
  for (const auto& model : result.models) {
    const auto name = QString::fromStdString(model.id);
    if (name.size() > 256 || name.contains('\n') || name.contains('\r') || name.contains(QChar::Null) ||
        nonChatModel(name)) continue;
    models.append(name);
  }
  models.sort(Qt::CaseInsensitive);
  return models;
}
}

void desktop_settings::loadChatModels() {
  if (!managed_ && !selected_.isEmpty()) fetchCatalog();
}

void desktop_settings::detectModelWindow() {
  // Reuse a picker result when only the model changed. Never automatically
  // send a saved key to a remote plaintext endpoint on startup.
  emit modelWindowChanged();
  if (!chatCatalog_.empty()) return;
  const QUrl url(current_.endpoint);
  if (url.scheme() == "http" && url.host() != "localhost" && url.host() != "127.0.0.1" && url.host() != "::1") return;
  fetchCatalog();
}

void desktop_settings::fetchCatalog() {
  if (problem_ != problem::none || loadingChatModels_) return;
  chatStop_ = std::stop_source{};
  const auto token = chatStop_.get_token();
  auto* watcher = new QFutureWatcher<llm_model_list_result>(this);
  connect(watcher, &QFutureWatcher<llm_model_list_result>::finished, this, [this, watcher, token] {
    watcher->deleteLater();
    if (token.stop_requested()) return;
    auto result = watcher->result();
    if (!result.error_code) {
      if (!managed_) chatModels_ = chatModelIds(result);
      chatCatalog_ = std::move(result.models);
      emit modelWindowChanged();
    }
    loadingChatModels_ = false;
    emit chatCatalogChanged();
  });
  loadingChatModels_ = true;
  emit chatCatalogChanged();
  watcher->setFuture(QtConcurrent::run([profile = current_, token] {
    try { return catalog(profile, {}, token); }
    catch (...) { return llm_model_list_result{.error_code = std::make_error_code(std::errc::io_error)}; }
  }));
}

QString desktop_settings::selectChatModel(const QString& profileId, const QString& model) {
  const auto index = indexOf(profiles_, profileId);
  if (index < 0 || profileId != selected_) return tr("Profile not found.");
  if (model == current_.model) return {};
  if (!chatModels_.contains(model)) return tr("Select a model from the current catalog.");
  auto profiles = profiles_;
  auto item = profiles[index].toMap();
  if (item.value("model") == model) item.remove("chatModel");
  else item.insert("chatModel", model);
  profiles[index] = item;
  return persist(profiles, selected_);
}

void desktop_settings::cancelDiscovery() {
  ++discoveryGeneration_;
  discoveryStop_.request_stop();
}

void desktop_settings::discoverModels(const QString& id, const QVariantMap& fields, const QString& key) {
  cancelDiscovery();
  auto profile = draft(id, fields);
  const auto error = profile.endpointError();
  if (managed_ || !error.isEmpty() || key.contains('\r') || key.contains('\n') || key.contains(QChar::Null)) {
    emit modelsDiscovered({}, error.isEmpty() ? tr("Check the connection settings.") : error);
    return;
  }
  if (profile.needsKey() && key.isEmpty() && profile.resolveKey().isEmpty()) {
    emit modelsDiscovered({}, tr("Enter an API key to load models automatically."));
    return;
  }
  discoveryStop_ = std::stop_source{};
  auto* watcher = new QFutureWatcher<llm_model_list_result>(this);
  connect(watcher, &QFutureWatcher<llm_model_list_result>::finished, this,
    [this, watcher, generation = discoveryGeneration_] {
      watcher->deleteLater();
      if (generation != discoveryGeneration_) return;
      const auto result = watcher->result();
      if (result.error_code) {
        emit modelsDiscovered({}, result.http_status == 401 || result.http_status == 403
          ? tr("Authentication failed. Check the API key and endpoint.")
          : tr("Unable to load the catalog. Enter model IDs manually or retry."));
        return;
      }
      const auto models = chatModelIds(result);
      emit modelsDiscovered(models, models.empty() ? tr("No models found. Enter model IDs manually.")
        : tr("Loaded %1 models.").arg(models.size()));
    });
  watcher->setFuture(QtConcurrent::run([profile, key, token = discoveryStop_.get_token()] {
    try { return catalog(profile, key, token); }
    catch (...) { return llm_model_list_result{.error_code = std::make_error_code(std::errc::io_error)}; }
  }));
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
      const auto result = catalog(profile, {}, {});
      return result.error_code ? -1 : static_cast<int>(result.models.size());
    } catch (...) { return -1; }
  }));
}
} // namespace wuwe::runtime
