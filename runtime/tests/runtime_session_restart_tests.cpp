#include "runtime_session_manager.hpp"

#include <QCoreApplication>
#include <QTemporaryDir>

#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
  if (!condition)
    throw std::runtime_error(message);
}

void persistence_survives_manager_recreation() {
  QTemporaryDir directory;
  require(directory.isValid(), "temporary directory should be valid");
  auto store = std::make_shared<wuwe::runtime::file_session_store>(directory.path());
  int argc = 1;
  char name[] = "session-restart-tests";
  char* argv[] = { name, nullptr };
  QCoreApplication application(argc, argv);

  auto first = std::make_shared<wuwe::runtime::session_manager>(store);
  const auto first_id = first->activeSessionId();
  first->updateActive([](auto& session) {
    session.title = "First";
    session.messages.push_back({ "user", "remember me" });
  });
  const auto second_id = first->create("Second");
  first->select(first_id);

  auto restarted = std::make_shared<wuwe::runtime::session_manager>(store);
  require(restarted->sessions().size() == 2, "restart should restore both sessions");
  require(restarted->select(first_id), "restored first session should be selectable");
  const auto restored = restarted->active();
  require(restored && restored->title == "First" && restored->messages.size() == 1,
    "restart should restore the first session content");
  require(restarted->select(second_id), "restored second session should be selectable");
  require(restarted->active()->title == "Second", "second session should keep its identity");
  auto third = std::make_shared<wuwe::runtime::session_manager>(store);
  require(
    third->activeSessionId() == second_id, "restart should restore the last selected session");
}
} // namespace

int main() {
  try {
    persistence_survives_manager_recreation();
    return 0;
  }
  catch (const std::exception& error) {
    qCritical("%s", error.what());
    return 1;
  }
}
