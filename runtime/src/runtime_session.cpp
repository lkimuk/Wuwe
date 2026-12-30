#include "runtime_session.hpp"
#include <wuwe/agent/runtime/interaction.hpp>
#include "runtime_plan_projection.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>
#include <stdexcept>

namespace wuwe::runtime {

namespace {

QJsonObject toJson(const session_record& session) {
  QJsonArray messages;
  for (const auto& message : session.messages) {
    QJsonObject item {
      { QStringLiteral("role"), message.role },
      { QStringLiteral("content"), message.content },
      { QStringLiteral("timestamp"), message.timestamp },
    };
    if (!message.state.isEmpty()) item.insert("state", message.state);
    if (!message.tool_name.isEmpty()) item.insert("toolName", message.tool_name);
    if (message.started_at > 0) item.insert("startedAt", message.started_at);
    if (!message.image_ids.isEmpty()) item.insert("imageIds", QJsonArray::fromStringList(message.image_ids));
    if (!message.input_id.isEmpty()) item.insert("inputId", message.input_id);
    if (!message.interaction_prompt.isEmpty()) item.insert("interactionPrompt", message.interaction_prompt);
    if (message.exchange) {
      const auto bytes = QByteArray::fromStdString(nlohmann::json(*message.exchange).dump());
      item.insert("interactionExchange", QJsonDocument::fromJson(bytes).object());
    }
    if (!message.task_plan.isEmpty()) item.insert("taskPlan", QJsonObject::fromVariantMap(message.task_plan));
    if (!message.run_id.isEmpty()) {
      item.insert("runId", message.run_id);
      item.insert("hostIdentity", message.host_identity);
      item.insert("runRevision", QString::number(message.run_revision));
      if (!message.feedback_kind.isEmpty()) {
        item.insert("feedbackKind", message.feedback_kind);
        item.insert("feedbackComment", message.feedback_comment);
      }
    }
    messages.append(item);
  }
  QJsonObject object {
    { QStringLiteral("id"), session.id },
    { QStringLiteral("title"), session.title },
    { QStringLiteral("conversationId"), session.conversation_id },
    { QStringLiteral("workspace"), session.workspace },
    { QStringLiteral("executionEnabled"), !session.permission_mode && session.execution_enabled },
    { QStringLiteral("hostIdentity"), session.host_identity },
    { QStringLiteral("activeRunId"), session.active_run_id },
    { QStringLiteral("status"), session.status },
    { QStringLiteral("revision"), static_cast<qint64>(session.revision) },
    { QStringLiteral("eventSequence"), static_cast<qint64>(session.event_sequence) },
    { QStringLiteral("messages"), messages },
  };
  if (!session.last_context.isEmpty())
    object.insert("lastContext", QJsonObject::fromVariantMap(session.last_context));
  const auto& summary = session.summary;
  if (summary.covered) object.insert("contextSummary", QJsonObject{
    {"text", summary.text}, {"covered", static_cast<qint64>(summary.covered)},
    {"timestamp", summary.timestamp}, {"before", summary.before}, {"after", summary.after},
    {"count", summary.count}});
  if (session.permission_mode)
    object.insert("permissionMode", *session.permission_mode == workspace_mode::automatic ? "auto" : "manual");
  if (!session.trusted_folder_id.isEmpty()) object.insert("trustedFolderId", session.trusted_folder_id);
  if (session.stay_disconnected) object.insert("stayDisconnected", true);
  return object;
}

session_record fromJson(const QJsonObject& object) {
  session_record session {
    .id = object.value(QStringLiteral("id")).toString(),
    .title = object.value(QStringLiteral("title")).toString(),
    .conversation_id = object.value(QStringLiteral("conversationId")).toString(),
    .active_run_id = object.value(QStringLiteral("activeRunId")).toString(),
    .status = object.value(QStringLiteral("status")).toString(QStringLiteral("ready")),
    .revision = static_cast<std::uint64_t>(object.value(QStringLiteral("revision")).toInteger()),
    .event_sequence =
      static_cast<std::uint64_t>(object.value(QStringLiteral("eventSequence")).toInteger()),
  };
  session.workspace = object.value(QStringLiteral("workspace")).toString();
  session.trusted_folder_id = object.value("trustedFolderId").toString();
  session.stay_disconnected = object.contains("stayDisconnected") && object.value("stayDisconnected").toBool(true);
  session.execution_enabled = object.value(QStringLiteral("executionEnabled")).toBool();
  if (object.contains("permissionMode")) {
    const auto mode = object.value("permissionMode").toString();
    if (mode == "auto") session.permission_mode = workspace_mode::automatic;
    else if (mode == "manual") session.permission_mode = workspace_mode::manual;
    else session.execution_enabled = false; // Unknown policy: never infer a grant.
  }
  session.host_identity = object.value(QStringLiteral("hostIdentity")).toString();
  const auto messages = object.value(QStringLiteral("messages")).toArray();
  session.messages.reserve(messages.size());
  for (const auto& value : messages) {
    const auto message = value.toObject();
    session.messages.push_back({
      .role = message.value(QStringLiteral("role")).toString(),
      .content = message.value(QStringLiteral("content")).toString(),
      .timestamp = message.value(QStringLiteral("timestamp")).toInteger(),
      .state = message.value("state").toString(),
      .tool_name = message.value("toolName").toString(),
      .started_at = message.value("startedAt").toInteger(),
    });
    auto& row = session.messages.back();
    row.input_id = message.value("inputId").toString();
    if (row.role == "user" && row.state == "answered") {
      row.interaction_prompt = message.value("interactionPrompt").toString();
      if (message.value("interactionExchange").isObject()) {
        const auto bytes = QJsonDocument(message.value("interactionExchange").toObject()).toJson(QJsonDocument::Compact);
        try {
          auto exchange = nlohmann::json::parse(bytes.toStdString()).get<agent::runtime::interaction_exchange>();
          if (row.input_id == "interaction:" + QString::fromStdString(exchange.request.id))
            row.exchange = std::move(exchange);
        } catch (const nlohmann::json::exception&) {
          // Invalid optional context never becomes a user instruction.
        } catch (const std::invalid_argument&) {
          // Keep display history even if an older record cannot be decoded.
        }
      }
    }
    if (row.role == "assistant") {
      row.run_id = message.value("runId").toString();
      row.host_identity = message.value("hostIdentity").toString();
      row.run_revision = message.value("runRevision").toString().toULongLong();
      row.feedback_kind = message.value("feedbackKind").toString();
      row.feedback_comment = message.value("feedbackComment").toString();
    }
    if (row.role == "user") {
      if (row.input_id.isEmpty() && message.value("taskPlan").isObject()) {
        row.task_plan = plans::project(message.value("taskPlan").toObject());
      }
      static const QRegularExpression validId(QStringLiteral("^[a-f0-9]{32}$"));
      for (const auto& image : message.value("imageIds").toArray()) {
        if (row.image_ids.size() == 8) break;
        if (validId.match(image.toString()).hasMatch()) row.image_ids.append(image.toString());
      }
    }
  }
  session.last_context = object.value("lastContext").toObject().toVariantMap();
  const auto summary = object.value("contextSummary").toObject();
  const auto end = summary.value("covered").toInteger();
  const auto text = summary.value("text").toString();
  const auto before = summary.value("before").toInteger();
  const auto after = summary.value("after").toInteger();
  const int count = summary.value("count").toInt();
  // Invalid optional snapshots fall back to projecting the original transcript.
  if (end >= 2 && end < messages.size() && session.messages[end - 1].role == "assistant" &&
      !text.trimmed().isEmpty() && text.size() <= 16384 && before > after && after > 0 &&
      count > 0 && count <= end / 2)
    session.summary = {text, static_cast<std::size_t>(end), summary.value("timestamp").toInteger(),
      before, after, count};
  if (session.id.isEmpty() || session.conversation_id.isEmpty())
    throw std::runtime_error("session file is missing required identity");
  return session;
}

} // namespace

file_session_store::file_session_store(QString root_directory)
    : root_directory_(QDir::cleanPath(std::move(root_directory))) {
  if (root_directory_.isEmpty())
    throw std::invalid_argument("session store directory must not be empty");
  if (!QDir().mkpath(root_directory_))
    throw std::runtime_error("failed to create session store directory");
}

void file_session_store::validateId(const QString& id) {
  if (id.isEmpty() || id.contains(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]"))))
    throw std::invalid_argument("invalid session id");
}

QString file_session_store::pathFor(const QString& id) const {
  validateId(id);
  return QDir(root_directory_).filePath(id + QStringLiteral(".json"));
}

std::vector<session_record> file_session_store::list() const {
  std::vector<session_record> sessions;
  const auto entries =
    QDir(root_directory_).entryInfoList({ QStringLiteral("*.json") }, QDir::Files, QDir::Time);
  for (const auto& entry : entries) {
    QFile file(entry.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly))
      continue;
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
      continue;
    try {
      sessions.push_back(fromJson(document.object()));
    }
    catch (const std::exception&) {
      continue;
    }
  }
  return sessions;
}

std::shared_ptr<session_record> file_session_store::load(const QString& id) const {
  QFile file(pathFor(id));
  if (!file.open(QIODevice::ReadOnly))
    return {};
  QJsonParseError error;
  const auto document = QJsonDocument::fromJson(file.readAll(), &error);
  if (error.error != QJsonParseError::NoError || !document.isObject())
    throw std::runtime_error("invalid session file");
  return std::make_shared<session_record>(fromJson(document.object()));
}

void file_session_store::save(const session_record& session) {
  if (session.id.isEmpty() || session.conversation_id.isEmpty())
    throw std::invalid_argument("session requires an id and conversation id");
  const auto path = pathFor(session.id);
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly))
    throw std::runtime_error("failed to open session file for writing");
  const auto bytes = QJsonDocument(toJson(session)).toJson(QJsonDocument::Compact);
  if (file.write(bytes) != bytes.size() || !file.commit())
    throw std::runtime_error("failed to commit session file");
}

QString file_session_store::lastActiveSessionId() const {
  QFile file(QDir(root_directory_).filePath(QStringLiteral("active-session")));
  if (!file.open(QIODevice::ReadOnly))
    return {};
  return QString::fromUtf8(file.readAll()).trimmed();
}

void file_session_store::setLastActiveSessionId(const QString& id) {
  if (!id.isEmpty())
    validateId(id);
  QSaveFile file(QDir(root_directory_).filePath(QStringLiteral("active-session")));
  if (!file.open(QIODevice::WriteOnly) || file.write(id.toUtf8()) != id.toUtf8().size() ||
      !file.commit())
    throw std::runtime_error("failed to persist active session");
}

void file_session_store::remove(const QString& id) {
  if (!QFile::remove(pathFor(id)))
    throw std::runtime_error("failed to remove session file");
}

} // namespace wuwe::runtime
