#pragma once

#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QStringList>
#include <optional>

namespace wuwe::runtime {

// HEAD and the branch picker are local. Nothing is sent when browsing branches.
class workspace_git final : public QObject {
  Q_OBJECT
public:
  explicit workspace_git(QObject* parent = nullptr);
  void setFolder(const QString& folder);
  void refresh();
  void loadBranches();
  bool hasBranch(const QString& name) const { return branches_.contains(name); }
  static std::optional<QStringList> localBranches(const QString& folder);
  QString branch() const { return branch_; }

signals:
  void branchChanged();
  void branchesReady(const QStringList& branches, bool ok);

private:
  struct result {
    QString folder;
    QString headFile;
    QString label;
  };
  static result inspect(const QString& folder);
  void publish(const QString& label);
  QString folder_;
  QString branch_;
  QStringList branches_;
  bool listing_ {};
  bool listAgain_ {};
  QFileSystemWatcher files_;
  QFutureWatcher<result> query_;
  QTimer debounce_;
  bool pending_ {};
  bool busy_ {};
};

} // namespace wuwe::runtime
