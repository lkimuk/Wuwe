#pragma once

#include "runtime_skill_package.hpp"
#include <QJsonObject>
#include <QObject>
#include <QUrl>
#include <functional>
#include <stop_token>

namespace wuwe {
class llm_client;
namespace runtime {
class skill_manager final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList items READ items NOTIFY changed)
  Q_PROPERTY(QString warning READ warning NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
  using client_factory = std::function<std::shared_ptr<llm_client>()>;
  explicit skill_manager(QString directory,
    const agent::skills::skill_registry* extensions = nullptr, client_factory client = {});
  ~skill_manager() override {
    stop_.request_stop();
  }
  void setWorkspace(const QString& root);
  QVariantList items() const;
  QString warning() const {
    return warning_;
  }
  bool busy() const {
    return busy_;
  }
  Q_INVOKABLE void refresh();
  Q_INVOKABLE QString publish(const QVariantMap& draft);
  Q_INVOKABLE QString setEnabled(const QString& id, const QString& revision, bool enabled);
  Q_INVOKABLE QString setModelSelectable(const QString& id, const QString& revision, bool allowed);
  Q_INVOKABLE QString setModelChoices(const QVariantList& versions, bool allowed);
  Q_INVOKABLE QString resetBuiltin(const QString& id, const QString& revision);
  Q_INVOKABLE QString exportFile(const QString& id, const QUrl& file) const;
  Q_INVOKABLE QString exportFolder(const QString& id, const QUrl& parent) const;
  Q_INVOKABLE QVariantMap importFile(const QUrl& file) const;
  Q_INVOKABLE QVariantList history(const QString& id) const;
  Q_INVOKABLE QString remove(const QString& id, const QString& revision);
  Q_INVOKABLE void preview(const QVariantMap& draft, const QString& sample, bool create);
  Q_INVOKABLE void cancelPreview();
  Q_INVOKABLE QString match(const QString& text) const;
  struct selection {
    QString command, prompt, error;
    std::vector<std::string> snapshots;
    bool creator = false;
    std::size_t entry_tokens = 0;
    skills::catalog_keys catalog;
  };
  selection select(const QString& text);
signals:
  void changed();
  void busyChanged();
  void previewed(const QVariantMap& draft, const QString& answer, const QString& error);
  void createRequested(const QString& description);

private:
  struct entry {
    skills::Package package;
    QVariantMap fields;
    QString preference;
  };
  void add(skills::Package package, const QString& source);
  QString persist(const QJsonObject& state);
  const entry* find(const QString& id) const;
  QString directory_, workspace_, warning_;
  const agent::skills::skill_registry* extensions_;
  client_factory client_;
  QList<entry> entries_;
  // Immutable embedded resources: do not reparse the engineering library on every prompt.
  QList<skills::Package> builtins_;
  QStringList builtin_warnings_;
  QJsonObject state_;
  bool invalid_ = false, busy_ = false;
  std::stop_source stop_;
  quint64 generation_ = 0;
};
} // namespace runtime
} // namespace wuwe
