#include "runtime_session_manager.hpp"

#include <QUuid>
#include <QFileInfo>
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
    if (first != session.messages.end()) title = first->content.left(128).simplified();
  }
  return {
    { QStringLiteral("id"), session.id },
    { QStringLiteral("folder"), QFileInfo(session.workspace).fileName() },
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

QString session_manager::makeId() {
  return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

void session_manager::refresh() {
  sessions_ = store_->list();
}

QString session_manager::create(const QString& title) {
  session_record session {
    .id = makeId(),
    .title = title.isEmpty() ? QStringLiteral("New session") : title,
    .conversation_id = makeId(),
  };
  std::unique_lock lock(mutex_);
  store_->save(session);
  sessions_.insert(sessions_.begin(), session);
  active_session_id_ = session.id;
  store_->setLastActiveSessionId(active_session_id_);
  lock.unlock();
  emit sessionsChanged();
  emit activeSessionChanged();
  return session.id;
}

bool session_manager::select(const QString& id) {
  std::unique_lock lock(mutex_);
  const auto found = std::find_if(
    sessions_.begin(), sessions_.end(), [&](const auto& session) { return session.id == id; });
  if (found == sessions_.end() || active_session_id_ == id)
    return found != sessions_.end();
  active_session_id_ = id;
  store_->setLastActiveSessionId(active_session_id_);
  lock.unlock();
  emit activeSessionChanged();
  return true;
}

bool session_manager::remove(const QString& id) {
  std::unique_lock lock(mutex_);
  const auto found = std::find_if(
    sessions_.begin(), sessions_.end(), [&](const auto& session) { return session.id == id; });
  if (found == sessions_.end())
    return false;
  store_->remove(id);
  sessions_.erase(found);
  const bool changed = active_session_id_ == id;
  if (changed) {
    if (sessions_.empty()) {
      session_record replacement {
        .id = makeId(),
        .title = QStringLiteral("New session"),
        .conversation_id = makeId(),
      };
      store_->save(replacement);
      sessions_.push_back(replacement);
      active_session_id_ = replacement.id;
      store_->setLastActiveSessionId(active_session_id_);
    }
    else {
      active_session_id_ = sessions_.front().id;
      store_->setLastActiveSessionId(active_session_id_);
    }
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
  if (found == sessions_.end()) sessions_.insert(sessions_.begin(), session);
  else *found = session;
  store_->save(session);
  if (make_active) {
    active_session_id_ = session.id;
    store_->setLastActiveSessionId(active_session_id_);
  }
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
