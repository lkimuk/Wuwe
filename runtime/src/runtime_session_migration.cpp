#include "runtime_session_migration.hpp"

#include <QUuid>

namespace wuwe::runtime {

session_record session_migration::from_messages(QString id, QString title, QString conversation_id,
  const QVariantList& messages, QString workspace, bool execution) {
  session_record result;
  result.id = id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : std::move(id);
  result.title = title.isEmpty() ? QStringLiteral("New session") : std::move(title);
  result.conversation_id = conversation_id.isEmpty()
    ? QUuid::createUuid().toString(QUuid::WithoutBraces) : std::move(conversation_id);
  result.workspace = std::move(workspace);
  result.execution_enabled = execution;
  for (const auto& value : messages) {
    const auto map = value.toMap();
    const auto role = map.value(QStringLiteral("role")).toString();
    const auto content = map.value(QStringLiteral("content"), map.value(QStringLiteral("text"))).toString();
    if ((role == QStringLiteral("user") || role == QStringLiteral("assistant")) && !content.isEmpty())
      result.messages.push_back({ role, content });
  }
  return result;
}

QVariantList session_migration::to_messages(const session_record& session) {
  QVariantList result;
  for (const auto& message : session.messages)
    result.push_back(QVariantMap{{"role", message.role}, {"content", message.content}});
  return result;
}

} // namespace wuwe::runtime
