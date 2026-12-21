#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

namespace wuwe::runtime {
// Public connection metadata only. Credentials are resolved when building the Host.
struct provider_settings {
  QString provider, model, endpoint;
  QString validationError() const;
  QString keyVariable() const;
  static provider_settings environment();
};

class desktop_settings final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList modelProfiles READ modelProfiles NOTIFY saved)
  Q_PROPERTY(QString selectedModelProfileId READ selectedModelProfileId NOTIFY saved)
  Q_PROPERTY(bool testing READ testing NOTIFY testingChanged)
  Q_PROPERTY(QStringList providers READ providers CONSTANT)
  Q_PROPERTY(QString provider READ provider CONSTANT)
  Q_PROPERTY(QString model READ model CONSTANT)
  Q_PROPERTY(QString endpoint READ endpoint CONSTANT)
  Q_PROPERTY(QString issue READ issue NOTIFY issueChanged)
  Q_PROPERTY(bool managed READ managed CONSTANT)
  Q_PROPERTY(QString version READ version CONSTANT)
  Q_PROPERTY(bool restartRequired READ restartRequired NOTIFY saved)
public:
  explicit desktop_settings(const QString& directory);
  QStringList providers() const;
  QVariantList modelProfiles() const { return profiles_; }
  QString selectedModelProfileId() const { return selected_; }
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
  bool restartRequired() const { return saved_; }
  QString version() const;
  const provider_settings& current() const { return current_; }
  Q_INVOKABLE QString keyVariable(const QString& provider) const;
  Q_INVOKABLE QString save(const QString& provider, const QString& model, const QString& endpoint);
signals:
  void saved();
  void testingChanged();
  void connectionTested(bool success, const QString& message);
  void issueChanged();
private:
  enum class problem { none, invalidFile, invalidProfile, missingKey };
  problem problem_ {problem::none};
  QString persist(const QVariantList& profiles, const QString& selected);
  QString path_, selected_;
  QVariantList profiles_;
  bool testing_ {};
  provider_settings current_;
  bool managed_ {}, saved_ {};
};
} // namespace wuwe::runtime
