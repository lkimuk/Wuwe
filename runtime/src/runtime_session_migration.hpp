#pragma once

#include "runtime_session_manager.hpp"

#include <QVariantList>
#include <QString>

namespace wuwe::runtime {

// Converts a consumer's existing role/content history into Runtime's durable
// session representation. Unsupported UI-only metadata is intentionally omitted.
class session_migration final {
public:
  static session_record from_messages(QString id, QString title, QString conversation_id,
    const QVariantList& messages, QString workspace = {}, bool execution = false);
  static QVariantList to_messages(const session_record& session);
};

} // namespace wuwe::runtime
