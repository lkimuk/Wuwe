#pragma once

#include <QObject>
#include <QStringList>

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
  Q_PROPERTY(QStringList providers READ providers CONSTANT)
  Q_PROPERTY(QString provider READ provider CONSTANT)
  Q_PROPERTY(QString model READ model CONSTANT)
  Q_PROPERTY(QString endpoint READ endpoint CONSTANT)
  Q_PROPERTY(QString issue READ issue CONSTANT)
  Q_PROPERTY(bool managed READ managed CONSTANT)
  Q_PROPERTY(QString version READ version CONSTANT)
  Q_PROPERTY(bool restartRequired READ restartRequired NOTIFY saved)
public:
  explicit desktop_settings(const QString& directory);
  QStringList providers() const;
  QString provider() const { return managed_ ? QString() : current_.provider; }
  QString model() const { return managed_ ? QString() : current_.model; }
  QString endpoint() const { return managed_ ? QString() : current_.endpoint; }
  QString issue() const { return issue_; }
  bool managed() const { return managed_; }
  bool restartRequired() const { return saved_; }
  QString version() const;
  const provider_settings& current() const { return current_; }
  Q_INVOKABLE QString keyVariable(const QString& provider) const;
  Q_INVOKABLE QString save(const QString& provider, const QString& model, const QString& endpoint);
signals:
  void saved();
private:
  QString path_, issue_;
  provider_settings current_;
  bool managed_ {}, saved_ {};
};
} // namespace wuwe::runtime
