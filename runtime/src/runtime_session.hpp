#ifndef WUWE_RUNTIME_SESSION_HPP
#define WUWE_RUNTIME_SESSION_HPP

#include "workspace_permissions.hpp"
#include <wuwe/agent/runtime/interaction_types.hpp>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace wuwe::runtime {

struct session_message {
  QString role;
  QString content;
  qint64 timestamp {};
  // Public presentation only. Never persist raw tool arguments, outputs or continuation data.
  QString state;
  QString tool_name;
  qint64 started_at {};
  QStringList image_ids; // Opaque local attachment IDs, never source paths or bytes.
  QString input_id; // A queued steering message or an answered interaction.
  QString run_id;   // Final answers retain their target independently of the current chat turn.
  QString host_identity;
  std::uint64_t run_revision {};
  QString feedback_kind;
  QString feedback_comment;
  QString interaction_prompt; // Display only; never promoted into a user instruction.
  std::optional<agent::runtime::interaction_exchange> exchange; // Public decisions only, never a continuation.
  QVariantMap task_plan; // Public snapshot on the original prompt, never part of model history.
};

struct session_summary {
  QString text;
  std::size_t covered {}; // Exclusive transcript row, never a display message.
  qint64 timestamp {};
  qint64 before {};
  qint64 after {};
  int count {};
};

struct session_record {
  QString id;
  QString title;
  QString conversation_id;
  QString active_run_id;
  QString status { QStringLiteral("ready") };
  std::uint64_t revision { 0 };
  std::uint64_t event_sequence { 0 };
  std::vector<session_message> messages;
  QString host_identity;
  QString workspace;
  bool execution_enabled {false}; // Original SDK scope when no desktop mode was selected.
  // Missing on legacy sessions. The desktop confirms migration on reconnect.
  std::optional<workspace_mode> permission_mode;
  // A path alone is not consent. Disconnect is per chat and survives restart.
  QString trusted_folder_id;
  bool stay_disconnected {false};
  session_summary summary;
  QVariantMap last_context; // Public counts and catalog labels, never model input or output.

  workspace_mode workspaceMode() const noexcept {
    return permission_mode.value_or(workspace_mode::manual);
  }
};

class session_store {
public:
  virtual ~session_store() = default;
  [[nodiscard]] virtual std::vector<session_record> list() const = 0;
  [[nodiscard]] virtual std::shared_ptr<session_record> load(const QString& id) const = 0;
  [[nodiscard]] virtual QString lastActiveSessionId() const = 0;
  virtual void setLastActiveSessionId(const QString& id) = 0;
  virtual void save(const session_record& session) = 0;
  virtual void remove(const QString& id) = 0;
};

class file_session_store final : public session_store {
public:
  explicit file_session_store(QString root_directory);

  [[nodiscard]] std::vector<session_record> list() const override;
  [[nodiscard]] std::shared_ptr<session_record> load(const QString& id) const override;
  [[nodiscard]] QString lastActiveSessionId() const override;
  void setLastActiveSessionId(const QString& id) override;
  void save(const session_record& session) override;
  void remove(const QString& id) override;

private:
  QString pathFor(const QString& id) const;
  static void validateId(const QString& id);

  QString root_directory_;
};

} // namespace wuwe::runtime

#endif // WUWE_RUNTIME_SESSION_HPP
