#ifndef WUWE_RUNTIME_SESSION_MANAGER_HPP
#define WUWE_RUNTIME_SESSION_MANAGER_HPP

#include "runtime_session.hpp"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace wuwe::runtime {

class session_manager final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList sessions READ sessions NOTIFY sessionsChanged)
  Q_PROPERTY(QString activeSessionId READ activeSessionId NOTIFY activeSessionChanged)

public:
  explicit session_manager(std::shared_ptr<session_store> store, QObject* parent = nullptr);

  [[nodiscard]] QVariantList sessions() const;
  [[nodiscard]] QString activeSessionId() const;
  [[nodiscard]] std::shared_ptr<const session_record> active() const;
  [[nodiscard]] bool contains(const QString& id) const;

  Q_INVOKABLE QString create(const QString& title = {});
  QString createWorkspace(const QString& title, const QString& folder, bool execution);
  Q_INVOKABLE bool select(const QString& id);
  bool rename(const QString& id, const QString& title);
  QVariantList search(const QString& query) const;
  QStringList imageIds(const QString& id) const;
  // Returns false for missing sessions or runs awaiting completion/recovery.
  Q_INVOKABLE bool remove(const QString& id);

  // Imports an application-owned identity while preserving Runtime's durable
  // session format. Used by consumers migrating an existing session catalog.
  bool upsert(const session_record& session, bool make_active = false);

  void updateActive(std::function<void(session_record&)> update);

signals:
  void sessionsChanged();
  void activeSessionChanged();

private:
  void refresh();
  static QString makeId();
  static QVariantMap toVariant(const session_record& session);

  std::shared_ptr<session_store> store_;
  mutable std::mutex mutex_;
  std::vector<session_record> sessions_;
  QString active_session_id_;
};

} // namespace wuwe::runtime

#endif // WUWE_RUNTIME_SESSION_MANAGER_HPP
