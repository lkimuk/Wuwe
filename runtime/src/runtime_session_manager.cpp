#include "runtime_session_manager.hpp"

#include <QUuid>
#include <QFileInfo>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace wuwe::runtime {

session_manager::session_manager(std::shared_ptr<session_store> store, QObject* parent)
    : QObject(parent), store_(std::move(store)) {
  if (!store_)
    throw std::invalid_argument("session manager requires a store");
  refresh();
  if (sessions_.empty())
    create(QStringLiteral("New session"));
  else {
    const auto persisted = store_->lastActiveSessionId();
    const auto found = std::find_if(sessions_.begin(), sessions_.end(), [&](const auto& session) {
      return session.id == persisted;
    });
    active_session_id_ = found != sessions_.end() ? persisted : sessions_.front().id;
  }
}

QVariantMap session_manager::toVariant(const session_record& session) {
  QString title = session.title;
  if (title == "New session" || title.isEmpty()) {
    const auto first = std::find_if(session.messages.begin(), session.messages.end(),
      [](const auto& message) { return message.role == "user"; });
    if (first != session.messages.end()) {
      title = first->content.left(128).simplified();
      if (title.isEmpty() && !first->image_ids.isEmpty()) title = tr("Image");
    } else if (!session.workspace.isEmpty()) {
      title = tr("New chat");
    }
  }
  return {
    { QStringLiteral("id"), session.id },
    { QStringLiteral("folder"), QFileInfo(session.workspace).fileName() },
    { QStringLiteral("workspace"), session.workspace },
    { QStringLiteral("workspaceUrl"), QUrl::fromLocalFile(session.workspace) },
    { QStringLiteral("pending"), !session.active_run_id.isEmpty() },
    { QStringLiteral("title"), title },
    { QStringLiteral("conversationId"), session.conversation_id },
    { QStringLiteral("status"), session.status },
    { QStringLiteral("messageCount"), static_cast<qulonglong>(session.messages.size()) },
  };
}

QVariantList session_manager::sessions() const {
  std::scoped_lock lock(mutex_);
  QVariantList result;
  for (const auto& session : sessions_)
    result.append(toVariant(session));
  return result;
}

QString session_manager::activeSessionId() const {
  std::scoped_lock lock(mutex_);
  return active_session_id_;
}

std::shared_ptr<const session_record> session_manager::active() const {
  std::scoped_lock lock(mutex_);
  const auto found = std::find_if(sessions_.begin(), sessions_.end(), [&](const auto& session) {
    return session.id == active_session_id_;
  });
  if (found == sessions_.end())
    return {};
  return std::make_shared<const session_record>(*found);
}

bool session_manager::contains(const QString& id) const {
  std::scoped_lock lock(mutex_);
  return std::any_of(
    sessions_.begin(), sessions_.end(), [&](const auto& session) { return session.id == id; });
}

bool session_manager::containsWorkspace(const QString& folder) const {
  if (folder.isEmpty()) return false;
  std::scoped_lock lock(mutex_);
  return std::any_of(sessions_.begin(), sessions_.end(), [&](const auto& session) {
    return session.workspace == folder;
  });
}

bool session_manager::trustsWorkspace(const QString& folder, const QString& folderId) const {
  if (folder.isEmpty() || folderId.isEmpty()) return false;
  std::scoped_lock lock(mutex_);
  return std::any_of(sessions_.begin(), sessions_.end(), [&](const auto& chat) {
    return chat.workspace == folder && chat.permission_mode && chat.trusted_folder_id == folderId;
  });
}

QString session_manager::makeId() {
  return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

void session_manager::refresh() {
  sessions_ = store_->list();
}

QString session_manager::create(const QString& title) {
  return createWorkspace(title, {}, false);
}

QString session_manager::createWorkspace(const QString& title, const QString& folder, bool execution) {
  return createWorkspaceRecord(title, folder, execution, std::nullopt);
}

QString session_manager::createWorkspace(const QString& title, const QString& folder, workspace_mode mode,
    const QString& trustedFolderId) {
  return createWorkspaceRecord(title, folder, false, mode, trustedFolderId);
}

QString session_manager::createWorkspaceRecord(const QString& title, const QString& folder, bool execution,
  std::optional<workspace_mode> mode, const QString& trustedFolderId) {
  session_record session {
    .id = makeId(),
    .title = title.isEmpty() ? QStringLiteral("New session") : title,
    .conversation_id = makeId(),
  };
  session.workspace = folder;
  session.permission_mode = mode;
  session.trusted_folder_id = trustedFolderId;
  session.execution_enabled = execution;
  upsert(session, true);
  return session.id;
}

bool session_manager::select(const QString& id) {
  std::unique_lock lock(mutex_);
  const auto found = std::find_if(
    sessions_.begin(), sessions_.end(), [&](const auto& session) { return session.id == id; });
  if (found == sessions_.end() || active_session_id_ == id)
    return found != sessions_.end();
  store_->setLastActiveSessionId(id);
  active_session_id_ = id;
  lock.unlock();
  emit activeSessionChanged();
  return true;
}

QStringList session_manager::imageIds(const QString& id) const {
  std::scoped_lock lock(mutex_);
  QStringList ids;
  for (const auto& chat : sessions_)
    if (chat.id == id)
      for (const auto& row : chat.messages) ids.append(row.image_ids);
  return ids;
}

bool session_manager::rename(const QString& id, const QString& title) {
  const auto name = title.simplified();
  if (name.isEmpty() || name.size() > 128) return false;
  std::unique_lock lock(mutex_);
  const auto found = std::find_if(sessions_.begin(), sessions_.end(), [&](const auto& row) { return row.id == id; });
  if (found == sessions_.end() || !found->active_run_id.isEmpty()) return false;
  auto updated = *found;
  updated.title = name;
  store_->save(updated);
  *found = std::move(updated);
  lock.unlock();
  emit sessionsChanged();
  return true;
}

QVariantList session_manager::search(const QString& query) const {
  std::scoped_lock lock(mutex_);
  QVariantList results;
  const auto term = query.trimmed();
  for (const auto& chat : sessions_) {
    if (chat.messages.empty() && chat.workspace.isEmpty() && chat.active_run_id.isEmpty()) continue;
    auto row = toVariant(chat);
    if (!term.isEmpty()) {
      QString snippet;
      for (const auto& message : chat.messages) {
        if (message.role != "user" && message.role != "assistant") continue;
        const auto at = message.content.indexOf(term, 0, Qt::CaseInsensitive);
        if (at < 0) continue;
        const auto start = std::max<qsizetype>(0, at - 42);
        snippet = message.content.mid(start, term.size() + 114).simplified();
        if (start) snippet.prepend(QStringLiteral("…"));
        break;
      }
      if (snippet.isEmpty() && !row["title"].toString().contains(term, Qt::CaseInsensitive) &&
          !chat.workspace.contains(term, Qt::CaseInsensitive)) continue;
      row.insert("snippet", snippet);
    }
    if (!chat.messages.empty()) row.insert("updatedAt", chat.messages.back().timestamp);
    results.append(row);
  }
  return results;
}

bool session_manager::remove(const QString& id) {
  std::unique_lock lock(mutex_);
  const auto found = std::find_if(
    sessions_.begin(), sessions_.end(), [&](const auto& session) { return session.id == id; });
  // Even a cancelled run can still own a recovery cursor. Check the target
  // under the same lock as removal, before writing any replacement or selection.
  if (found == sessions_.end() || !found->active_run_id.isEmpty())
    return false;
  const bool changed = active_session_id_ == id;
  if (!changed) {
    store_->remove(id);
    sessions_.erase(found);
  } else {
    // Prepare the successor before the only irreversible operation.
    const bool replace = sessions_.size() == 1;
    session_record replacement;
    if (replace) {
      replacement.id = makeId();
      replacement.title = QStringLiteral("New session");
      replacement.conversation_id = makeId();
      store_->save(replacement);
    }
    const auto next = replace ? replacement.id : (found == sessions_.begin() ? sessions_[1] : sessions_[0]).id;
    try {
      store_->setLastActiveSessionId(next);
      store_->remove(id);
    } catch (...) {
      // Separate files cannot commit together. Undo preparatory writes where possible.
      try { store_->setLastActiveSessionId(id); } catch (...) {}
      if (replace) {
        try { store_->remove(next); } catch (...) {}
      }
      throw;
    }
    if (replace) *found = std::move(replacement);
    else sessions_.erase(found);
    active_session_id_ = next;
  }
  lock.unlock();
  emit sessionsChanged();
  if (changed)
    emit activeSessionChanged();
  return true;
}

bool session_manager::upsert(const session_record& session, bool make_active) {
  if (session.id.isEmpty() || session.conversation_id.isEmpty()) return false;
  std::unique_lock lock(mutex_);
  auto found = std::find_if(sessions_.begin(), sessions_.end(), [&](const auto& item) {
    return item.id == session.id;
  });
  store_->save(session);
  if (make_active && active_session_id_ != session.id) {
    try {
      store_->setLastActiveSessionId(session.id);
    } catch (...) {
      if (found == sessions_.end()) store_->remove(session.id);
      else store_->save(*found);
      throw;
    }
  }
  if (found == sessions_.end()) sessions_.insert(sessions_.begin(), session);
  else *found = session;
  if (make_active) active_session_id_ = session.id;
  lock.unlock();
  emit sessionsChanged();
  if (make_active) emit activeSessionChanged();
  return true;
}

void session_manager::updateActive(std::function<void(session_record&)> update) {
  if (!update)
    return;
  std::unique_lock lock(mutex_);
  const auto found = std::find_if(sessions_.begin(), sessions_.end(), [&](const auto& session) {
    return session.id == active_session_id_;
  });
  if (found == sessions_.end())
    return;
  auto copy = *found;
  update(copy);
  store_->save(copy);
  *found = std::move(copy);
  lock.unlock();
  emit sessionsChanged();
}

} // namespace wuwe::runtime
