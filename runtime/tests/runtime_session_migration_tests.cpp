#include "runtime_session_migration.hpp"

#include <QCoreApplication>
#include <QTemporaryDir>
#include <stdexcept>

using namespace wuwe::runtime;

static void require(bool value, const char* message) {
  if (!value) throw std::runtime_error(message);
}

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  QTemporaryDir temp;
  require(temp.isValid(), "temporary directory");
  auto store = std::make_shared<file_session_store>(temp.path());
  session_manager manager(store);
  const QVariantList messages = {
    QVariantMap{{"role", "user"}, {"content", "hello"}},
    QVariantMap{{"role", "tool"}, {"content", "hidden"}},
    QVariantMap{{"role", "assistant"}, {"content", "world"}},
  };
  const auto record = session_migration::from_messages("reark-session", "Imported", "reark-conversation", messages);
  require(record.messages.size() == 2, "filter presentation-only messages");
  require(manager.upsert(record, true), "upsert migrated session");
  require(manager.activeSessionId() == "reark-session", "activate migrated session");
  const auto active = manager.active();
  require(active && active->messages.size() == 2, "persist migrated messages");
  const auto roundtrip = session_migration::to_messages(*active);
  require(roundtrip.size() == 2 && roundtrip.at(1).toMap().value("content") == "world", "roundtrip messages");
  return 0;
}
