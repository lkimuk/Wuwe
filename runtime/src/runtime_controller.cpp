#include "runtime_controller.hpp"
#include "runtime_interaction_projection.hpp"
#include "runtime_context.hpp"
#include <QJsonDocument>
#include <wuwe/agent/llm/context_token_estimator.hpp>
#include "runtime_plan_projection.hpp"
#include "runtime_plan_snapshot.hpp"
#include "prompt_suggestion.hpp"
#include "runtime_skills.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QPointer>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QRegularExpression>
#include <QDir>
#include <QUuid>
#include <QVariantMap>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <utility>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#else
#include <sys/stat.h>
#endif

namespace wuwe::runtime {
namespace {
// Re-check the actual directory, not its display name or changeable contents.
// A missing, redirected or unverifiable folder never matches saved trust.
QString folderIdentity(const QString& root) {
  const QFileInfo info(root);
  if (root.isEmpty() || !info.isAbsolute() || root.startsWith("//") || info.isRoot() ||
      !info.isDir() || info.canonicalFilePath() != root) return {};
#ifdef Q_OS_WIN
  const auto path = info.filesystemFilePath();
  const auto handle = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
    FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
  if (handle == INVALID_HANDLE_VALUE) return {};
  BY_HANDLE_FILE_INFORMATION file{};
  const bool ok = GetFileInformationByHandle(handle, &file);
  CloseHandle(handle);
  if (!ok || !(file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
      (file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) || (!file.nFileIndexHigh && !file.nFileIndexLow)) return {};
  return QStringLiteral("win1:%1:%2:%3:%4:%5").arg(file.dwVolumeSerialNumber).arg(file.nFileIndexHigh)
    .arg(file.nFileIndexLow).arg(file.ftCreationTime.dwHighDateTime).arg(file.ftCreationTime.dwLowDateTime);
#else
  struct stat file{};
  if (::lstat(QFile::encodeName(root).constData(), &file) != 0 || !S_ISDIR(file.st_mode) || !file.st_ino) return {};
  return QStringLiteral("unix1:%1:%2:%3").arg(qulonglong(file.st_dev)).arg(qulonglong(file.st_ino))
    .arg(info.birthTime().toMSecsSinceEpoch());
#endif
}
} // namespace

controller::controller(
  std::shared_ptr<backend> backend, std::shared_ptr<session_manager> sessions, QObject* parent)
    : QObject(parent), default_backend_(std::move(backend)), sessions_(std::move(sessions)) {
  if (!sessions_)
    throw std::invalid_argument("controller requires a session manager");
  connect(sessions_.get(), &session_manager::sessionsChanged, this, &controller::sessionsChanged);
  connect(sessions_.get(),
    &session_manager::activeSessionChanged,
    this,
    &controller::activeSessionChanged);
  connect(&git_, &workspace_git::branchChanged, this, &controller::gitBranchChanged);
  connect(&git_, &workspace_git::branchesReady, this, &controller::gitBranchesReady);
  connect(this, &controller::statusChanged, this, [this] {
    git_.setFolder(workspaceConnected() ? workspace_ : QString{});
    if (skills_) skills_->setWorkspace(workspaceConnected() ? workspace_ : QString{});
  });
  poll_timer_.setSingleShot(true);
  connect(&poll_timer_, &QTimer::timeout, this, &controller::schedulePoll);
  restore();
}

void controller::setSkills(skill_manager* manager) {
  skills_ = manager;
  if (skills_) skills_->setWorkspace(workspaceConnected() ? workspace_ : QString{});
}

QString controller::draftPrompt() const {
  return draft_prompt_;
}

void controller::setPromptSuggestionsEnabled(bool enabled) {
  if (suggestions_enabled_ == enabled) return;
  suggestions_enabled_ = enabled;
  dismissPromptSuggestion();
}

void controller::suggestion_state::receive(const agent::host::host_event& event) {
  pending = !run_id.empty() && run_id == event.run_id ? prompt_suggestion_from_event(event) : std::nullopt;
}

bool controller::suggestion_state::finish(const QString& question) {
  run_id.clear();
  auto hint = std::exchange(pending, std::nullopt);
  if (!hint) return false;
  auto text = QString::fromStdString(*hint);
  if (text == question) return false;
  visible = std::move(text);
  return true;
}

void controller::dismissPromptSuggestion() {
  const bool changed = !suggestion_.visible.isEmpty();
  suggestion_ = {};
  if (changed) emit promptSuggestionChanged();
}

void controller::setDraftPrompt(const QString& value) {
  if (draft_prompt_ == value)
    return;
  draft_prompt_ = value;
  if (!value.isEmpty()) dismissPromptSuggestion();
  emit draftPromptChanged();
}

namespace {
constexpr qint64 maxImageBytes = 20 * 1024 * 1024;
}

void controller::setImageDirectory(const QString& directory) {
  if (!image_directory_.isEmpty() || directory.isEmpty()) return;
  image_directory_ = directory;
  connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this] { clearImages(true); });
  emit messagesChanged();
}

QUrl controller::imageUrl(const QString& id) const {
  static const QRegularExpression valid(QStringLiteral("^[a-f0-9]{32}$"));
  if (image_directory_.isEmpty() || id.size() != 32 || !valid.match(id).hasMatch()) return {};
  const QFileInfo file(QDir(image_directory_).filePath(id + ".png"));
  if (file.isSymLink()) return {};
  return QUrl::fromLocalFile(file.absoluteFilePath());
}

bool controller::stageImage(const QByteArray& png) {
  if (running_ || save_pending_ || !active_run_id_.isEmpty() || image_directory_.isEmpty() ||
      draft_images_.size() >= 8 || png.isEmpty() || !QDir().mkpath(image_directory_)) return false;
  qint64 total = png.size();
  for (const auto& id : draft_images_) total += QFileInfo(imageUrl(id).toLocalFile()).size();
  if (total > maxImageBytes) return false;
  const auto id = QUuid::createUuid().toString(QUuid::Id128);
  QSaveFile file(imageUrl(id).toLocalFile());
  if (!file.open(QIODevice::WriteOnly) || file.write(png) != png.size() || !file.commit()) return false;
  draft_images_.append(id);
  dismissPromptSuggestion();
  emit draftImagesChanged();
  return true;
}

void controller::removeImages(const QStringList& ids) {
  for (const auto& id : ids) {
    const auto path = imageUrl(id).toLocalFile();
    if (!path.isEmpty()) QFile::remove(path);
  }
}

void controller::clearImages(bool discard) {
  if (draft_images_.isEmpty()) return;
  if (discard) removeImages(draft_images_);
  draft_images_.clear();
  emit draftImagesChanged();
}

void controller::discardImage(int index) {
  if (index < 0 || index >= draft_images_.size()) return;
  removeImages({draft_images_.takeAt(index)});
  emit draftImagesChanged();
}

QVariantList controller::messages() const {
  QVariantList result;
  for (const auto& m : messages_)
    result.append(QVariantMap { { "role", m.role }, { "content", m.content }, { "imageIds", m.image_ids }, { "timestamp", m.timestamp },
      { "state", m.state }, { "toolName", m.tool_name }, { "startedAt", m.started_at },
      { "interactionPrompt", m.interaction_prompt }, { "taskPlan", m.task_plan }, { "inputId", m.input_id }, { "runId", m.run_id }, { "feedbackKind", m.feedback_kind },
      { "feedbackComment", m.feedback_comment }, { "canRate", !m.run_id.isEmpty() && backend_ && backend_->supportsFeedback() &&
        m.host_identity == QString::fromStdString(backend_->identity()) } });
  if (!partial_.isEmpty() && status_ != "cancelled")
    result.append(QVariantMap { { "role", "assistant" }, { "content", partial_ }, { "streaming", running_ } });
  return result;
}

bool controller::running() const noexcept {
  return running_;
}

void controller::setOperationError(const QString& message) {
  if (operation_error_ == message) return;
  operation_error_ = message;
  emit operationErrorChanged();
}

QVariantList controller::sessions() const {
  return sessions_->sessions();
}

QString controller::activeSessionId() const {
  return sessions_->activeSessionId();
}

QString controller::approvalText() const {
  if (!approval_)
    return {};
  const auto prefix = workspace_.isEmpty() ? QString{} : workspace_ + "\n";
  return prefix + QString::fromStdString(approval_->tool_name + " — " + approval_->reason);
}

bool controller::approved() const {
  return approval_ && approval_->resolution == agent::runtime::approval_resolution::approved;
}

QString controller::workspaceDisplayPath(const QUrl& folder) const {
  return QDir::toNativeSeparators(folder.isEmpty() ? workspace_ : folder.toLocalFile());
}

QString controller::permissionMode() const {
  if (workspace_.isEmpty()) return {};
  return mode_ == workspace_mode::automatic ? QStringLiteral("auto") : QStringLiteral("manual");
}

bool controller::setPermissionMode(const QString& mode) {
  if (workspace_.isEmpty() || !canSubmit() || (mode != "manual" && mode != "auto"))
    return false;
  const auto next = mode == "auto" ? workspace_mode::automatic : workspace_mode::manual;
  if (mode_ == next) return true;
  try {
    // Persist before publishing. The next run snapshots this choice; the
    // connection, catalog, draft, suggestions and conversation stay intact.
    sessions_->updateActive([&](session_record& session) { session.permission_mode = next; });
    mode_ = next;
    setOperationError({});
    emit statusChanged();
    return true;
  } catch (...) {
    setOperationError(tr("Cannot change permissions. Check storage and program settings."));
    return false;
  }
}

void controller::setWorkspaceFactory(workspace_factory factory) {
  factory_ = std::move(factory);
  // The initial restore precedes desktop Host configuration. Revisit only
  // the selected project, never open every saved project at startup.
  if (factory_ && !workspace_.isEmpty() && !backend_ && !running_ && !save_pending_)
    restore(true);
}

void controller::loadGitBranches() {
  if (workspace_.isEmpty() || !workspaceConnected() || !workspaceFolderMatches() || gitBranch().isEmpty()) {
    emit gitBranchesReady({}, false);
    return;
  }
  git_.loadBranches();
}

bool controller::draftBranchSwitch(const QString& branch) {
  if (!canSubmit() || workspace_.isEmpty() || !workspaceFolderMatches() || gitBranch().isEmpty() ||
      branch == gitBranch() || !git_.hasBranch(branch)) return false;
  // A branch name is repository data, never a shell command. Only prepare a
  // visible draft; submission and tool approvals stay on the normal chat path.
  const auto request = tr("Switch to the local Git branch “%1”. Keep my uncommitted changes and stop if there is a conflict.")
    .arg(branch);
  setDraftPrompt(draft_prompt_.isEmpty() ? request : draft_prompt_ + "\n" + request);
  return true;
}

bool controller::trustedProject(const QUrl& folder) const {
  if (!folder.isLocalFile() || !folder.host().isEmpty()) return false;
  const auto root = folder.toLocalFile();
  return sessions_->trustsWorkspace(root, folderIdentity(root));
}

bool controller::workspaceFolderMatches() const {
  if (workspace_.isEmpty()) return true;
  const auto it = connections_.constFind(activeSessionId());
  return it != connections_.cend() && !it->folderId.isEmpty() && it->folderId == folderIdentity(workspace_);
}

bool controller::createProjectChat(const QUrl& folder) {
  return openWorkspaceImpl(folder, workspace_entry::saved_project);
}

bool controller::openWorkspace(const QUrl& folder, bool fromComposer) {
  return openWorkspaceImpl(folder, fromComposer ? workspace_entry::composer : workspace_entry::picker);
}

bool controller::openWorkspaceImpl(const QUrl& folder, workspace_entry entry) {
  if (save_pending_ || running_ || !factory_ || !folder.isLocalFile() || !folder.host().isEmpty()) return false;
  const QFileInfo info(folder.toLocalFile());
  try {
    const auto root = info.canonicalFilePath();
    const auto folderId = folderIdentity(root);
    if (folderId.isEmpty()) throw std::runtime_error("Invalid folder");
    if (entry == workspace_entry::saved_project &&
        (root != folder.toLocalFile() || !sessions_->trustsWorkspace(root, folderId)))
      throw std::runtime_error("Unknown or replaced project");
    const bool fromComposer = entry == workspace_entry::composer;
    auto connection = factory_(root, workspace_catalog::current);
    if (!connection || folderIdentity(root) != folderId) throw std::runtime_error("Workspace unavailable");
    // Only an unused ordinary chat can acquire its first scope in place.
    // Never transfer history, pending runs or permissions across projects.
    QString id;
    if (fromComposer && workspace_.isEmpty() && messages_.empty() && active_run_id_.isEmpty()) {
      id = activeSessionId();
      sessions_->updateActive([&](session_record& session) {
        session.workspace = root;
        session.permission_mode = workspace_mode::manual;
        session.trusted_folder_id = folderId;
        session.stay_disconnected = false;
      });
    } else {
      id = sessions_->createWorkspace({}, root, workspace_mode::manual, folderId);
    }
    connections_.insert(id, workspace_connection { std::move(connection), {}, folderId });
    restore(fromComposer);
    return true;
  } catch (...) {
    setOperationError(tr("Cannot open workspace. Check the folder, provider and program configuration."));
    return false;
  }
}

void controller::connectWorkspace(const session_record& record, const QString& folderId) {
  if (folderId.isEmpty() || (!record.active_run_id.isEmpty() && !record.trusted_folder_id.isEmpty() &&
      record.trusted_folder_id != folderId)) throw std::runtime_error("Workspace changed");
  auto current = factory_(record.workspace, workspace_catalog::current);
  if (!current) throw std::runtime_error("Workspace unavailable");
  // A pending turn may predate the unified catalog. Only its original Host
  // may resume it; never submit a new turn through a compatibility Host.
  std::shared_ptr<backend> recovery;
  if (!record.active_run_id.isEmpty() && record.host_identity != QString::fromStdString(current->identity())) {
    const auto matching = [&](workspace_catalog catalog) {
      auto host = factory_(record.workspace, catalog);
      if (host && record.host_identity != QString::fromStdString(host->identity())) host.reset();
      return host;
    };
    if (!record.permission_mode) {
      recovery = matching(record.execution_enabled
        ? workspace_catalog::legacy_commands : workspace_catalog::legacy_files);
    } else {
      recovery = matching(workspace_catalog::legacy_developer_path);
      if (!recovery) recovery = matching(workspace_catalog::legacy_system_path);
      if (!recovery && *record.permission_mode == workspace_mode::automatic)
        recovery = matching(workspace_catalog::legacy_auto);
    }
  }
  if (folderIdentity(record.workspace) != folderId) throw std::runtime_error("Workspace changed");
  if (record.trusted_folder_id != folderId || record.stay_disconnected || !record.permission_mode) {
    sessions_->updateActive([&](session_record& session) {
      if (session.active_run_id.isEmpty() && !session.permission_mode) {
        session.permission_mode = workspace_mode::manual;
        session.execution_enabled = false;
      }
      session.trusted_folder_id = folderId;
      session.stay_disconnected = false;
    });
  }
  connections_.insert(record.id, workspace_connection { std::move(current), std::move(recovery), folderId });
}

QString controller::restoreWorkspace(const session_record& record) {
  if (record.workspace.isEmpty() || !factory_) return {};
  if (record.stay_disconnected) {
    connections_.remove(record.id);
    return tr("Workspace disconnected");
  }
  const auto folderId = folderIdentity(record.workspace);
  if (folderId.isEmpty() || (!record.trusted_folder_id.isEmpty() && record.trusted_folder_id != folderId)) {
    connections_.remove(record.id);
    if (folderId.isEmpty()) return tr("Project folder is missing or inaccessible. Check its location.");
    if (!record.active_run_id.isEmpty()) return tr("Restore the original project folder to resume this task.");
    return tr("Project folder replaced. Reconnect to trust the new folder.");
  }
  const auto cached = connections_.constFind(record.id);
  if (cached != connections_.cend() && cached->folderId == folderId) return {};
  connections_.remove(record.id);
  // Only idle Manual chats may share a sibling's folder trust. A previous
  // Auto preference, pending run or legacy catalog is not a grant.
  if (!record.permission_mode || (record.trusted_folder_id.isEmpty() &&
      (record.workspaceMode() != workspace_mode::manual || !record.active_run_id.isEmpty() ||
       !sessions_->trustsWorkspace(record.workspace, folderId))))
    return tr("Reconnect once to trust this project.");
  try {
    connectWorkspace(record, folderId);
    return {};
  } catch (...) {
    return tr("Cannot reconnect. Check folder and configuration.");
  }
}

bool controller::reconnectWorkspace(bool confirmAuto) {
  if (save_pending_ || running_ || !factory_ || workspace_.isEmpty() || backend_) return false;
  // Older Auto chats granted project edits only. A saved preference alone must
  // never activate unattended commands; require the explicit Auto reconnect.
  if (mode_ == workspace_mode::automatic && !confirmAuto) return false;
  try {
    connectWorkspace(*sessions_->active(), folderIdentity(workspace_));
    restore(true);
    return workspaceConnected();
  } catch (...) {
    setOperationError(tr("Cannot reconnect. Check folder and configuration."));
    return false;
  }
}

void controller::disconnectWorkspace() {
  if (save_pending_ || running_ || workspace_.isEmpty()) return;
  try {
    sessions_->updateActive([](session_record& session) { session.stay_disconnected = true; });
  } catch (...) {
    setOperationError(tr("Could not save the disconnect. Check storage and try again."));
    return;
  }
  connections_.remove(activeSessionId());
  restore(true);
}

void controller::reloadModel() {
  dismissPromptSuggestion();
  if (!factory_) return;
  // A run and its approvals belong to one Host through the final durable write.
  model_change_pending_ = running_ || save_pending_;
  if (model_change_pending_) return;
  connections_.clear();
  default_backend_.reset();
  try {
    default_backend_ = factory_({}, workspace_catalog::current);
    refresh_services_ = false;
  } catch (...) {
    // Never silently keep submitting to the previous endpoint on failure.
    refresh_services_ = true;
    backend_.reset();
    restoreContext();
    setOperationError(tr("Cannot load the model connection. Check settings and try again."));
    present();
    return;
  }
  restore(true);
}

void controller::restore(bool keepDraft) {
  dismissPromptSuggestion();
  ++generation_;
  poll_timer_.stop();
  const auto record = sessions_->active();
  workspace_ = record->workspace;
  mode_ = record->workspaceMode();
  legacy_session_ = !workspace_.isEmpty() && !record->permission_mode;
  messages_ = record->messages;
  summary_ = record->summary;
  last_context_ = record->last_context;
  active_run_id_ = record->active_run_id;
  QString connectionError = restoreWorkspace(*record);
  const auto connection = connections_.value(record->id);
  backend_ = workspace_.isEmpty() ? default_backend_ : connection.current;
  if (!active_run_id_.isEmpty() && connection.recovery) backend_ = connection.recovery;
  status_ = record->status;
  revision_ = record->revision;
  pending_plan_.clear();
  event_sequence_ = 0; // A fresh host rebuilds the presentation journal from durable events.
  partial_.clear();
  approval_.reset();
  interaction_.reset();
  queued_input_.reset();
  cancel_requested_ = poll_in_flight_ = false;
  read_pending_ = false;
  recovering_ = running_ = !active_run_id_.isEmpty();
  // History belongs to the chat. Only unfinished runs need their original Host.
  const bool wrongHost = recovering_ && (!backend_ || record->host_identity != QString::fromStdString(backend_->identity()));
  if (!workspaceConnected()) {
    running_ = recovering_ = false;
    if (connectionError.isEmpty()) connectionError = tr("Workspace disconnected");
  } else if (wrongHost) {
    running_ = recovering_ = false;
    connectionError = workspace_.isEmpty()
      ? tr("Restore the original provider, model and credentials to recover this run.")
      : tr("To resume this task, restore the original model, credentials and command settings, including the proxy, then reconnect.");
  } else if (recovering_) {
    if (status_ != "cancelled") status_ = "recovering";
    poll_timer_.start(0);
  }
  else if (status_ == "submitting" || status_ == "running" || status_ == "waiting_for_approval" || status_ == "waiting_for_input") {
    status_ = "interrupted";
    messages_.push_back({ "system", tr("Run interrupted."), 0, status_ });
    save();
  }
  restoreContext();
  setOperationError(connectionError);
  if (!keepDraft) { setDraftPrompt({}); clearImages(true); }
  present();
}

void controller::present() {
  emit messagesChanged();
  emit statusChanged();
  emit runningChanged();
}

void controller::save() try {
  sessions_->updateActive([&](session_record& session) {
    session.messages = messages_;
    session.last_context = last_context_;
    session.summary = summary_;
    session.active_run_id = active_run_id_;
    session.status = status_;
    session.revision = revision_;
    session.event_sequence = event_sequence_;
    if (legacy_session_ && active_run_id_.isEmpty()) {
      session.permission_mode = workspace_mode::manual;
      session.execution_enabled = false;
    }
  });
  if (active_run_id_.isEmpty() && !workspace_.isEmpty()) {
    legacy_session_ = false;
    if (auto it = connections_.find(activeSessionId()); it != connections_.end() && it->recovery) {
      backend_ = it->current;
      it->recovery.reset();
    }
  }
  if (save_pending_) {
    save_pending_ = false;
    emit savePendingChanged();
    emit statusChanged();
  }
} catch (...) {
  // The Host may already have performed an external operation. Retry only the local write.
  if (!save_pending_) {
    save_pending_ = true;
    emit savePendingChanged();
    emit statusChanged();
  }
}

void controller::retrySave() {
  if (!save_pending_) return;
  save();
  if (!save_pending_ && !running_ && model_change_pending_) reloadModel();
}

void controller::retryRead() {
  if (!read_pending_ || save_pending_ || running_ || !backend_ || active_run_id_.isEmpty()) return;
  setOperationError({});
  read_pending_ = false;
  running_ = true;
  if (status_ != "cancelled") status_ = "recovering";
  schedulePoll();
  present();
}

QString controller::createSession(const QString& title, bool keepDraft) {
  try {
    if (save_pending_ || running_)
      return {};
    if (factory_ && refresh_services_) {
      try {
        default_backend_ = factory_({}, workspace_catalog::current);
        refresh_services_ = false;
      } catch (...) {
        setOperationError(tr("Cannot load service configuration."));
        return {};
      }
    }
    const auto id = sessions_->create(title);
    restore(keepDraft);
    return id;
  } catch (...) {
    setOperationError(tr("Cannot create the chat. Check storage and permissions."));
    return {};
  }
}

bool controller::selectSession(const QString& id) {
  try {
    if (!id.isEmpty() && id == activeSessionId()) return true;
    if (save_pending_ || running_ || !sessions_->select(id))
      return false;
    restore();
    return true;
  } catch (...) {
    setOperationError(tr("Cannot switch chats. Check storage and permissions."));
    return false;
  }
}

bool controller::renameSession(const QString& id, const QString& title) {
  if (save_pending_ || running_) return false;
  try {
    return sessions_->rename(id, title);
  } catch (...) {
    setOperationError(tr("Cannot rename the chat. Check storage and try again."));
    return false;
  }
}

bool controller::removeSession(const QString& id) {
  try {
    const bool wasActive = id == activeSessionId();
    const auto images = sessions_->imageIds(id);
    if (save_pending_ || running_ || !sessions_->remove(id))
      return false;
    connections_.remove(id);
    if (wasActive) restore();
    else if (active_run_id_.isEmpty() && workspaceConnected()) setOperationError({});
    removeImages(images);
    return true;
  } catch (...) {
    setOperationError(tr("Cannot delete the chat. Check file access and try again."));
    return false;
  }
}

// Reads and live-run writes share one in-flight slot and session generation.
std::uint64_t controller::beginDispatch() {
  poll_timer_.stop();
  poll_in_flight_ = true;
  return ++generation_;
}

bool controller::finishDispatch(std::uint64_t generation) {
  if (generation_ != generation || !poll_in_flight_)
    return false;
  poll_in_flight_ = false;
  return true;
}

void controller::dispatch(std::function<void(backend&, run_callback)> operation) {
  const auto generation = beginDispatch();
  const QPointer<controller> guard(this);
  auto deliver = [guard, generation](run_snapshot snapshot) {
    QMetaObject::invokeMethod(
      QCoreApplication::instance(),
      [guard, generation, snapshot = std::move(snapshot)]() mutable {
        if (guard && guard->finishDispatch(generation))
          guard->applySnapshot(std::move(snapshot));
      },
      Qt::QueuedConnection);
  };
  (void)QtConcurrent::run([service = backend_, operation = std::move(operation), deliver] {
    try {
      operation(*service, deliver);
    }
    catch (...) {
      deliver({ .status = "offline",
        .error = "Host error. Reopen this session to retry.",
        .preserve_run = true });
    }
  });
}

void controller::submit() {
  const auto prompt = draft_prompt_.trimmed();
  if ((prompt.isEmpty() && draft_images_.isEmpty()) || !canSubmit())
    return;
  submitPrompt(prompt, messages_.size(), true);
}

bool controller::editUserMessage(int row, const QString& text) {
  const auto prompt = text.trimmed();
  if (!canSubmit() || prompt.isEmpty() || row < 0 || static_cast<size_t>(row) >= messages_.size() ||
      messages_[row].role != "user" || !messages_[row].input_id.isEmpty()) return false;
  return submitPrompt(prompt, row, false);
}

bool controller::submitPrompt(const QString& prompt, std::size_t keep, bool clearDraft) {
  if (!workspaceFolderMatches()) {
    restore(true);
    return false;
  }
  const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
  run_request request { prompt.toStdString(), sessions_->active()->conversation_id.toStdString(),
    id.toStdString() };
  std::size_t skillTokens = 0;
  if (skills_) {
    auto selected = skills_->select(prompt);
    if (!selected.error.isEmpty()) {
      setOperationError(selected.error);
      return false;
    }
    if (selected.creator) {
      emit skills_->createRequested(selected.prompt);
      return false;
    }
    skillTokens = selected.entry_tokens;
    request.skill_catalog = std::move(selected.catalog);
    if (!selected.command.isEmpty()) {
      request.skill_snapshots = std::move(selected.snapshots);
      request.prompt = selected.prompt.toStdString();
    }
  }
  request.prompt_suggestions = suggestions_enabled_;
  if (!workspace_.isEmpty()) request.permission_mode = mode_;
  auto history = context::project(std::span(messages_).first(keep), summary_);
  request.context_window = effectiveWindow();
  if (request.context_window) request.output_reserve = outputReserve(request.context_window);
  // Attach only this turn. Old images never follow a text-only turn or a provider switch.
  const auto ids = clearDraft ? draft_images_ : messages_[keep].image_ids;
  qint64 remaining = maxImageBytes;
  for (const auto& image : ids) {
    QFile file(imageUrl(image).toLocalFile());
    const auto bytes = file.open(QIODevice::ReadOnly) ? file.read(remaining + 1) : QByteArray{};
    if (bytes.isEmpty() || bytes.size() > remaining || !bytes.startsWith("\x89PNG\r\n\x1a\n")) {
      setOperationError(tr("Cannot read the attached image. Nothing was sent."));
      return false;
    }
    remaining -= bytes.size();
    request.png_images.emplace_back(bytes.begin(), bytes.end());
  }
  // Compact before dispatch, never in a live tool/approval loop. Preserve the
  // exact skill snapshots, attachments and draft until the message is saved.
  const auto limit = compactLimit();
  const auto messageTokens = agent::llm::heuristic_context_token_estimator{}.estimate_message(
    {.role = "user", .content = request.prompt});
  // Discovery is optional. Do not reject an otherwise valid prompt just for the catalog.
  if (!request.skill_catalog.empty() && request.context_window &&
      messageTokens + history.tokens + skillTokens > static_cast<std::size_t>(request.context_window - request.output_reserve)) {
    request.skill_catalog.clear();
    skillTokens = 0;
  }
  const auto promptTokens = skillTokens + messageTokens;
  if (clearDraft && history.canCompact() && limit > 0 && backend_->contextProfile().client &&
      contextUsage().value("used").toLongLong() + static_cast<qint64>(promptTokens) >= limit) {
    startCompaction(std::move(history), [this, request = std::move(request), prompt, keep, ids, promptTokens]() mutable {
      if (draft_prompt_.trimmed() == prompt && draft_images_ == ids && canSubmit())
        submitPrepared(std::move(request), prompt, keep, true, ids, context::project(messages_, summary_), promptTokens);
    });
    return true;
  }
  return submitPrepared(std::move(request), prompt, keep, clearDraft, ids, std::move(history), promptTokens);
}

bool controller::submitPrepared(run_request request, const QString& prompt, std::size_t keep,
    bool clearDraft, const QStringList& ids, context::history history, std::size_t promptTokens) {
  if (request.context_window) {
    const auto available = request.context_window - request.output_reserve;
    const auto input = history.tokens + promptTokens;
    if (input > static_cast<std::size_t>(available)) {
      setOperationError(tr("Message and history exceed the input budget. Shorten the message or compact the chat."));
      return false;
    }
  }
  for (auto& message : history.messages)
    request.history.push_back({{"role", message.role}, {"content", std::move(message.content)}});
  const auto id = QString::fromStdString(request.run_id);
  auto candidate = messages_;
  candidate.resize(keep);
  auto summary = summary_;
  if (!history.has_summary) summary = {}; // An edit inside the covered prefix invalidates it.
  candidate.push_back({ "user", prompt, QDateTime::currentMSecsSinceEpoch(), {}, {}, 0, ids });
  try {
    sessions_->updateActive([&](session_record& session) {
      session.summary = summary;
      if (!clearDraft) session.last_context.clear();
      session.messages = candidate;
      session.host_identity = QString::fromStdString(backend_->identity());
      session.active_run_id = id;
      session.status = "submitting";
      session.revision = session.event_sequence = 0;
    });
  } catch (...) {
    setOperationError(tr("Cannot save the message. Nothing was sent. Check storage and try again."));
    return false;
  }
  if (!clearDraft) {
    for (auto i = keep + 1; i < messages_.size(); ++i) removeImages(messages_[i].image_ids);
  }
  dismissPromptSuggestion();
  if (request.prompt_suggestions) suggestion_.run_id = request.run_id;
  messages_ = std::move(candidate);
  summary_ = std::move(summary);
  if (!clearDraft) last_context_.clear();
  active_run_id_ = id;
  pending_plan_.clear();
  revision_ = event_sequence_ = 0;
  running_ = true;
  status_ = "submitting";
  refreshContext();
  setOperationError({});
  if (clearDraft) { setDraftPrompt({}); clearImages(false); }
  dispatch([request = std::move(request)](backend& host, run_callback cb) mutable {
    host.submit(std::move(request), std::move(cb));
  });
  present();
  return true;
}

void controller::cancel() {
  if (compacting_) { compact_stop_.request_stop(); return; }
  if (!running_ || !backend_ || status_ == "cancelled")
    return;
  dismissPromptSuggestion();
  if (poll_in_flight_) {
    cancel_requested_ = true;
    return;
  }
  cancel_requested_ = false;
  setOperationError({});
  approval_.reset();
  interaction_.reset();
  queued_input_.reset();
  status_ = "cancelling";
  dispatch([id = active_run_id_.toStdString(), revision = revision_](
             backend& host, run_callback cb) { host.cancel(id, revision, std::move(cb)); });
  emit statusChanged();
}

void controller::decide(bool allow) {
  if (!approval_ || !running_ || poll_in_flight_ || (!allow && approved()))
    return;
  if (allow && !workspaceFolderMatches()) {
    setOperationError(tr("Restore the original project folder to resume this task."));
    return;
  }
  auto approval = std::move(*approval_);
  approval_.reset();
  status_ = allow ? "resuming" : "denying";
  dispatch([id = active_run_id_.toStdString(), revision = revision_, approval, allow](backend& host,
             run_callback cb) { host.decide(id, revision, approval, allow, std::move(cb)); });
  emit statusChanged();
}

void controller::schedulePoll() {
  if (!running_ || !backend_ || poll_in_flight_ || approval_ || (interaction_ && status_ == "waiting_for_input"))
    return;
  dispatch([id = active_run_id_.toStdString(), cursor = event_sequence_](
             backend& host, run_callback cb) { host.poll(id, cursor, std::move(cb)); });
}

void controller::applySnapshot(run_snapshot snapshot) {
  if (status_ == "cancelling" && !snapshot.error.empty() && snapshot.status != "cancelled")
    setOperationError(tr("Could not confirm cancellation. Check the task status before trying again."));
  if (status_ == "resuming" && !interaction_ && !snapshot.error.empty())
    setOperationError(tr("Could not resume. Refreshing the task."));
  if (snapshot.error == "Cannot verify pinned skill")
    setOperationError(tr("The original skill is unavailable. Restore its snapshot or stop the run."));
  if (!snapshot.run_id.empty())
    active_run_id_ = QString::fromStdString(snapshot.run_id);
  const auto previous = revision_;
  revision_ = (std::max)(revision_, snapshot.revision);
  const auto before = messages_.size();
  const auto oldPartial = partial_;
  const auto oldStatus = status_;
  // Cancellation is final even while we drain its presentation events. A read
  // failure pauses the cursor; retry only polls, never replays the operation.
  const bool cancelled = status_ == "cancelled" || snapshot.status == "cancelled";
  const bool missingForm = snapshot.status == "waiting_for_input" && !snapshot.interaction && !snapshot.has_more;
  if (snapshot.preserve_run || missingForm || (cancelled && snapshot.status == "failed")) {
    running_ = cancel_requested_ = false;
    // Never retry a write implicitly when recovering from an ambiguous read.
    queued_input_.reset();
    read_pending_ = !active_run_id_.isEmpty();
    if (cancelled) {
      partial_.clear();
      status_ = "cancelled";
      save();
    }
    // The readPending banner offers a safe retry without exposing raw Host errors.
    if (!save_pending_ && model_change_pending_) reloadModel();
    else present();
    return;
  }
  if (recovering_) {
    // Reconstruct this turn's presentation only, never repeat a tool invocation.
    const auto prompt = interactions::originalPrompt(messages_);
    if (prompt != messages_.rend()) {
      const auto tail = prompt.base();
      messages_.erase(std::remove_if(tail, messages_.end(), [](const auto& m) {
        return m.input_id.isEmpty();
      }), messages_.end());
    }
    recovering_ = false;
  }
  bool planChanged = false;
  qint64 finished = 0;
  for (const auto& event : snapshot.events) {
    if (event.sequence <= event_sequence_)
      continue;
    event_sequence_ = event.sequence;
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
      event.timestamp.time_since_epoch()).count();
    const auto time = millis > 0 ? millis : QDateTime::currentMSecsSinceEpoch();
    if (agent::runtime::terminal(event.status)) finished = time;
    if (event.type == plans::updated_event && !active_run_id_.isEmpty() &&
        event.run_id == active_run_id_.toStdString()) {
      auto plan = plans::project(event.data);
      if (!plan.isEmpty()) pending_plan_ = std::move(plan);
    }
    if (event.type == "model_completed" && event.run_id == active_run_id_.toStdString() &&
        event.data.contains("context") && event.data.at("context").is_object()) {
      const auto bytes = QByteArray::fromStdString(event.data.at("context").dump());
      last_context_ = QJsonDocument::fromJson(bytes).toVariant().toMap();
      last_context_["timestamp"] = time;
      last_context_["host"] = QString::fromStdString(backend_->identity());
      emit contextChanged();
    }
    if (event.type == "model_started")
      partial_.clear();
    if (event.type == "model_content_delta")
      partial_ += QString::fromStdString(event.data.value("delta", ""));
    if (event.type == "assistant_message") {
      partial_.clear();
      // The final snapshot and the terminal event may be on different pages.
      suggestion_.receive(event);
      messages_.push_back({ "assistant", QString::fromStdString(event.data.value("content", "")), time, "completed" });
    }
    if (!workspace_.isEmpty() && (event.type == "approval_required" || event.type == "approval_granted" || event.type == "approval_denied")) {
      const auto label = event.type == "approval_required" ? tr("Review: ") + QString::fromStdString(event.data.value("tool_name", "tool")) :
        (event.type == "approval_granted" ? tr("Approved once") : tr("Denied"));
      messages_.push_back({"tool", label, time, QString::fromStdString(event.type),
        QString::fromStdString(event.data.value("tool_name", ""))});
    }
    if (event.type == "tool_started" || event.type == "tool_completed" ||
        event.type == "tool_result_admitted") {
      partial_.clear();
      const auto name = QString::fromStdString(event.data.value("tool_name", "tool"));
      const bool started = event.type == "tool_started";
      const bool success = event.data.value("succeeded", true);
      const auto state = started ? "started" : success ? "completed" : "failed";
      auto label = (started ? tr("Started: ") : success ? tr("Completed: ") : tr("Failed: ")) + name;
      if (event.data.contains("skill_command"))
        label += " /" + QString::fromStdString(event.data.value("skill_command", ""));
      if (event.data.contains("timeout_ms"))
        label += tr(" (timed out after %1 ms)").arg(QString::fromStdString(event.data.value("timeout_ms", "")));
      else if (event.data.contains("exit_code"))
        label += tr(" (exit %1)").arg(QString::fromStdString(event.data.at("exit_code").get<std::string>()));
      const bool paired = !messages_.empty() && messages_.back().role == "tool" &&
        messages_.back().state == "started" && messages_.back().tool_name == name;
      if (event.type != "tool_completed" || paired || messages_.empty() || messages_.back().role != "tool")
        messages_.push_back({ "tool", label, time, state, name, !started && paired ? messages_.back().timestamp : 0 });
    }
  }
  event_sequence_ = (std::max)(event_sequence_, snapshot.next_sequence);
  const bool draining = snapshot.has_more || snapshot.drain_events;
  // During journal replay a saved plan can be newer than the first page.
  // Publish once, on the original prompt, after the last page arrives.
  if (!draining && !pending_plan_.isEmpty()) {
    const auto prompt = interactions::originalPrompt(messages_);
    if (prompt != messages_.rend() && prompt->task_plan != pending_plan_) {
      prompt->task_plan = std::move(pending_plan_);
      planChanged = true;
    }
    pending_plan_.clear();
  }
  status_ = cancelled ? QStringLiteral("cancelled") : draining ? QStringLiteral("running")
    : QString::fromStdString(snapshot.status);
  running_ = draining || status_ == "created" || status_ == "running" ||
    status_ == "waiting_for_approval" || status_ == "waiting_for_input";
  // Keep the current editor while draining the next waiting view.
  const bool hadInteraction = interaction_.has_value();
  if (status_ == "waiting_for_input") {
    interaction_ = std::move(snapshot.interaction);
    partial_.clear();
  } else if (!(draining && snapshot.status == "waiting_for_input")) {
    interaction_.reset();
  }
  using interactions::turn_phase;
  const auto phase = !running_ ? turn_phase::finished
    : status_ == "waiting_for_input" || status_ == "waiting_for_approval" ? turn_phase::waiting
    : turn_phase::running;
  const bool inputsChanged = interactions::reconcile(messages_, snapshot.interactions,
    snapshot.inputs, phase, QDateTime::currentMSecsSinceEpoch());
  if (cancelled) cancel_requested_ = false;
  if (status_ == "waiting_for_approval") approval_ = snapshot.approval;
  if (!running_) {
    partial_.clear();
    cancel_requested_ = false;
    if (suggestion_.run_id != active_run_id_.toStdString()) dismissPromptSuggestion();
    const auto completedRun = std::exchange(active_run_id_, QString{});
    queued_input_.reset();
    if (!finished) finished = QDateTime::currentMSecsSinceEpoch();
    const auto lastUser = interactions::originalPrompt(messages_);
    const auto start = lastUser == messages_.rend() ? 0 : lastUser->timestamp;
    if (status_ == "completed" && !messages_.empty() && messages_.back().role == "assistant") {
      auto& answer = messages_.back();
      answer.started_at = start;
      answer.run_id = completedRun;
      answer.host_identity = QString::fromStdString(backend_->identity());
      interactions::applyFeedback(answer, revision_, snapshot.feedback);
      if (draft_prompt_.isEmpty() && draft_images_.isEmpty() && lastUser != messages_.rend()) {
        if (suggestion_.finish(lastUser->content)) emit promptSuggestionChanged();
      } else dismissPromptSuggestion();
    } else {
      dismissPromptSuggestion();
      auto text = QString::fromStdString(snapshot.error);
      if (cancelled) text = tr("Run cancelled.");
      else if (text.isEmpty() && status_ != "completed") text = tr("Run failed.");
      messages_.push_back({ "system", text, finished, status_, {}, start });
    }
  }
  if (!running_) refreshContext();
  if (!running_ || approval_ || interaction_ || inputsChanged || planChanged || previous != revision_ || before != messages_.size() ||
      (cancelled && oldStatus != status_))
    save();
  if (!running_ && !save_pending_ && model_change_pending_) {
    reloadModel();
    return;
  }
  if (running_ && cancel_requested_)
    cancel();
  else if (running_ && queued_input_)
    sendQueuedInput();
  else if (running_ && !approval_ && status_ != "waiting_for_input")
    poll_timer_.start(draining ? 0 : 120);
  if (!running_ || before != messages_.size() || oldPartial != partial_ || oldStatus != status_ ||
      approval_ || interaction_ || hadInteraction || inputsChanged || planChanged)
    present();
}

} // namespace wuwe::runtime
