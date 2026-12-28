#include "workspace_git.hpp"

#include <QDir>
#include <QProcess>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrentRun>

namespace wuwe::runtime {

workspace_git::result workspace_git::inspect(const QString& folder) {
  result info {folder, {}, {}};
  // Resolve Git before selecting the workspace. Never launch a shell, run a
  // project executable, or let an inherited GIT_DIR select a different repo.
  const auto git = QStandardPaths::findExecutable(QStringLiteral("git"));
  if (git.isEmpty()) return info;
  auto env = QProcessEnvironment::systemEnvironment();
  for (const auto& key : env.keys())
    if (key.startsWith("GIT_", Qt::CaseInsensitive)) env.remove(key);
  env.insert("GIT_TERMINAL_PROMPT", "0");
  env.insert("GIT_NO_LAZY_FETCH", "1");
  auto read = [&](const QStringList& args) -> QString {
    QProcess process;
    process.setProcessEnvironment(env);
    process.setStandardInputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start(git, QStringList {"--no-optional-locks", "-C", folder} + args);
    if (!process.waitForFinished(2500)) {
      process.kill();
      process.waitForFinished(500);
      return {};
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) return {};
    return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
  };
  // Git resolves nested folders, submodules and linked worktrees. Watch the
  // per-worktree HEAD, not the common repository's HEAD or the entire tree.
  const auto root = read({"rev-parse", "--is-inside-work-tree", "--absolute-git-dir"});
  if (root.section('\n', 0, 0).trimmed() != "true") return info;
  const auto gitDir = root.section('\n', 1);
  if (!QDir::isAbsolutePath(gitDir) || gitDir.contains('\n')) return info;
  info.headFile = QDir(gitDir).filePath("HEAD");
  const auto ref = read({"symbolic-ref", "--quiet", "HEAD"});
  const QString prefix = QStringLiteral("refs/heads/");
  if (ref.startsWith(prefix)) {
    info.label = ref.mid(prefix.size()); // Also works before the first commit.
  } else if (ref.isEmpty()) {
    const auto commit = read({"rev-parse", "--verify", "--short=10", "HEAD"});
    if (!commit.isEmpty()) info.label = QStringLiteral("HEAD · ") + commit;
  }
  return info;
}

workspace_git::workspace_git(QObject* parent) : QObject(parent) {
  debounce_.setSingleShot(true);
  debounce_.setInterval(150);
  connect(&files_, &QFileSystemWatcher::fileChanged, this, [this] { debounce_.start(); });
  connect(&debounce_, &QTimer::timeout, this, &workspace_git::refresh);
  connect(&query_, &QFutureWatcher<result>::finished, this, [this] {
    busy_ = false;
    const auto info = query_.result();
    if (info.folder == folder_ && !pending_) {
      // Checkout can replace HEAD atomically, dropping the old file watch.
      if (!files_.files().isEmpty()) files_.removePaths(files_.files());
      if (!info.headFile.isEmpty()) files_.addPath(info.headFile);
      publish(info.label);
    }
    if (pending_) refresh();
  });
}

void workspace_git::publish(const QString& label) {
  if (branch_ == label) return;
  branch_ = label;
  emit branchChanged();
}

void workspace_git::setFolder(const QString& folder) {
  if (folder == folder_) return;
  folder_ = folder;
  debounce_.stop();
  if (!files_.files().isEmpty()) files_.removePaths(files_.files());
  publish({});
  refresh();
}

void workspace_git::refresh() {
  pending_ = busy_ && !folder_.isEmpty();
  if (busy_ || folder_.isEmpty()) return;
  busy_ = true;
  query_.setFuture(QtConcurrent::run(&workspace_git::inspect, folder_));
}

} // namespace wuwe::runtime
