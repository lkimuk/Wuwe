#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <stop_token>
#include <wuwe/agent/llm/llm_model_discovery.h>

namespace wuwe::runtime {
// Only modelProfiles() crosses the QML boundary; it strips protected values.
struct provider_settings {
  QString provider, model, endpoint;
  QString analysisModel, profileId, protectedKey;
  bool requireKey = true, useEnvironment = true;
  bool operator==(const provider_settings&) const = default;
  bool needsKey() const;
  QByteArray keyContext() const;
  QByteArray resolveKey() const;
  QString endpointError() const;
  QString validationError() const;
  QString keyVariable() const;
  std::string contextKey() const;
  llm_model_window contextWindow(const std::vector<llm_model_info>& catalog = {}) const;
  static provider_settings environment();
};

class desktop_settings final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList modelProfiles READ modelProfiles NOTIFY saved)
  Q_PROPERTY(QString selectedModelProfileId READ selectedModelProfileId NOTIFY saved)
  Q_PROPERTY(QStringList chatModels READ chatModels NOTIFY chatCatalogChanged)
  Q_PROPERTY(bool loadingChatModels READ loadingChatModels NOTIFY chatCatalogChanged)
  Q_PROPERTY(bool promptSuggestionsEnabled READ promptSuggestionsEnabled NOTIFY promptSuggestionsEnabledChanged)
  Q_PROPERTY(bool testing READ testing NOTIFY testingChanged)
  Q_PROPERTY(QVariantList modelProviders READ modelProviders CONSTANT)
  Q_PROPERTY(QStringList providers READ providers CONSTANT)
  Q_PROPERTY(QString provider READ provider NOTIFY connectionChanged)
  Q_PROPERTY(QString model READ model NOTIFY connectionChanged)
  Q_PROPERTY(QString endpoint READ endpoint NOTIFY connectionChanged)
  Q_PROPERTY(QString issue READ issue NOTIFY issueChanged)
  Q_PROPERTY(bool managed READ managed CONSTANT)
  Q_PROPERTY(QString version READ version CONSTANT)
public:
  explicit desktop_settings(const QString& directory);
  QStringList providers() const;
  QVariantList modelProfiles() const;
  QVariantList modelProviders() const;
  Q_INVOKABLE QString saveConnection(const QString& id, const QString& name, const QVariantMap& fields, const QString& key);
  Q_INVOKABLE void discoverModels(const QString& id, const QVariantMap& fields, const QString& key);
  Q_INVOKABLE void cancelDiscovery();
  Q_INVOKABLE QString addressError(const QVariantMap& fields) const;
  ~desktop_settings() override { discoveryStop_.request_stop(); chatStop_.request_stop(); }
  QStringList chatModels() const { return chatModels_; }
  bool loadingChatModels() const { return loadingChatModels_; }
  Q_INVOKABLE void loadChatModels();
  void detectModelWindow();
  llm_model_window modelWindow() const { return current_.contextWindow(chatCatalog_); }
  Q_INVOKABLE QString selectChatModel(const QString& profileId, const QString& model);
  QString selectedModelProfileId() const { return selected_; }
  bool promptSuggestionsEnabled() const { return promptSuggestionsEnabled_; }
  Q_INVOKABLE QString setPromptSuggestionsEnabled(bool enabled);
  bool testing() const { return testing_; }
  Q_INVOKABLE QString saveModelProfile(const QString& id, const QString& name, const QString& provider,
    const QString& model, const QString& endpoint);
  Q_INVOKABLE QString selectModelProfile(const QString& id);
  Q_INVOKABLE QString deleteModelProfile(const QString& id);
  Q_INVOKABLE void testConnection(const QString& id);
  Q_INVOKABLE QString defaultEndpoint(const QString& provider) const;
  QString provider() const { return managed_ ? QString() : current_.provider; }
  QString model() const { return managed_ ? QString() : current_.model; }
  QString endpoint() const { return managed_ ? QString() : current_.endpoint; }
  QString issue() const;
  void refreshIssue() { emit issueChanged(); }
  bool managed() const { return managed_; }
  QString version() const;
  const provider_settings& current() const { return current_; }
  Q_INVOKABLE QString keyVariable(const QString& provider) const;
  Q_INVOKABLE QString save(const QString& provider, const QString& model, const QString& endpoint);
signals:
  void chatCatalogChanged();
  void modelWindowChanged();
  void modelsDiscovered(const QStringList& models, const QString& message);
  void saved();
  void connectionChanged();
  void testingChanged();
  void promptSuggestionsEnabledChanged(bool enabled);
  void connectionTested(bool success, const QString& message);
  void issueChanged();
private:
  enum class problem { none, invalidFile, invalidProfile, missingKey };
  problem problem_ {problem::none};
  std::stop_source chatStop_;
  QStringList chatModels_;
  std::vector<llm_model_info> chatCatalog_;
  void fetchCatalog();
  bool loadingChatModels_ {};
  std::stop_source discoveryStop_;
  quint64 discoveryGeneration_ {};
  provider_settings draft(const QString& id, const QVariantMap& fields) const;
  QString storeProfile(const QString& id, const QString& name, const provider_settings& next);
  QString persist(const QVariantList& profiles, const QString& selected);
  QString path_, selected_, desktopPath_;
  bool promptSuggestionsEnabled_ = true;
  QVariantList profiles_;
  bool testing_ {};
  provider_settings current_;
  bool managed_ {};
  void validateCurrent();
};
} // namespace wuwe::runtime
