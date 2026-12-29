#pragma once

#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QStringList>
#include <optional>

namespace wuwe::runtime {

// Local desktop metadata only. Neither the session store nor the model receives it.
class workspace_git final : public QObject {
  Q_OBJECT
public:
  explicit workspace_git(QObject* parent = nullptr);
  void setFolder(const QString& folder);
  void refresh();
  static std::optional<QStringList> localBranches(const QString& folder);
  QString branch() const { return branch_; }

signals:
  void branchChanged();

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
  QFileSystemWatcher files_;
  QFutureWatcher<result> query_;
  QTimer debounce_;
  bool pending_ {};
  bool busy_ {};
};

} // namespace wuwe::runtime
