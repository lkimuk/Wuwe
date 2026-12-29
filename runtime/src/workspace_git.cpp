#include "workspace_git.hpp"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrentRun>

namespace wuwe::runtime {

namespace {
// No shell, model-supplied options, inherited GIT_DIR or project executable.
std::optional<QByteArray> readGit(const QString& folder, const QStringList& args) {
  const auto git = QFileInfo(QStandardPaths::findExecutable(QStringLiteral("git"))).canonicalFilePath();
  if (git.isEmpty() || git.startsWith(folder + '/', Qt::CaseInsensitive)) return std::nullopt;
  auto env = QProcessEnvironment::systemEnvironment();
  for (const auto& key : env.keys())
    if (key.startsWith("GIT_", Qt::CaseInsensitive)) env.remove(key);
  env.insert("GIT_TERMINAL_PROMPT", "0");
  env.insert("GIT_NO_LAZY_FETCH", "1");
  QProcess process;
  process.setProcessEnvironment(env);
  process.setStandardInputFile(QProcess::nullDevice());
  process.setStandardErrorFile(QProcess::nullDevice());
  process.start(git, QStringList {"--no-optional-locks", "-C", folder} + args);
  if (!process.waitForFinished(2500)) {
    process.kill();
    process.waitForFinished(500);
    return std::nullopt;
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0 ||
      process.bytesAvailable() > 1024 * 1024) return std::nullopt;
  return process.readAllStandardOutput();
}
} // namespace

std::optional<QStringList> workspace_git::localBranches(const QString& folder) {
  const auto refs = readGit(folder, {"for-each-ref", "--format=%(refname:strip=2)", "refs/heads/"});
  if (!refs) return std::nullopt;
  return QString::fromUtf8(*refs).remove('\r').split('\n', Qt::SkipEmptyParts);
}

workspace_git::result workspace_git::inspect(const QString& folder) {
  result info {folder, {}, {}};
  auto read = [&](const QStringList& args) {
    return QString::fromUtf8(readGit(folder, args).value_or(QByteArray{})).trimmed();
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

void workspace_git::loadBranches() {
  if (folder_.isEmpty()) return;
  if (listing_) {
    listAgain_ = true;
    return;
  }
  listing_ = true;
  const auto folder = folder_;
  auto* watcher = new QFutureWatcher<std::optional<QStringList>>(this);
  connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, folder] {
    watcher->deleteLater();
    listing_ = false;
    if (listAgain_) {
      listAgain_ = false;
      loadBranches();
      return;
    }
    if (folder != folder_) return;
    const auto names = watcher->result();
    branches_ = names.value_or(QStringList{});
    emit branchesReady(branches_, names.has_value());
  });
  watcher->setFuture(QtConcurrent::run(&workspace_git::localBranches, folder));
}

void workspace_git::publish(const QString& label) {
  if (branch_ == label) return;
  branch_ = label;
  emit branchChanged();
}

void workspace_git::setFolder(const QString& folder) {
  if (folder == folder_) return;
  folder_ = folder;
  branches_.clear();
  listAgain_ = false;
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
