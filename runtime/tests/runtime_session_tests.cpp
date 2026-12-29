#include "runtime_session_manager.hpp"

#include <QCoreApplication>
#include <QTemporaryDir>
#include <QUrl>
#include <QFile>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

#include <stdexcept>

namespace {

void require(bool condition, const char* message) {
  if (!condition)
    throw std::runtime_error(message);
}

void file_store_round_trips_and_manager_switches() {
  QTemporaryDir directory;
  require(directory.isValid(), "temporary session directory should be valid");
  auto store = std::make_shared<wuwe::runtime::file_session_store>(directory.path());
  wuwe::runtime::session_record record {
    .id = "session-1",
    .title = "Research",
    .conversation_id = "conversation-1",
    .status = "completed",
    .messages = { { "user", "hello" }, { "assistant", "world" } },
  };
  store->save(record);
  const auto loaded = store->load(record.id);
  require(loaded && loaded->title == record.title && loaded->messages.size() == 2,
    "session store should preserve session metadata and messages");

  int argc = 1;
  char name[] = "session-tests";
  char* argv[] = { name, nullptr };
  QCoreApplication application(argc, argv);
  record.messages.push_back({"tool", "done", 1250, "completed", "clock", 1100});
  record.messages.push_back({"system", "stopped", 1300, "cancelled", {}, 1000});
  store->save(record);
  const auto history = store->load(record.id);
  require(history->messages[2].tool_name == "clock" && history->messages[2].started_at == 1100 &&
          history->messages[3].state == "cancelled" && history->messages[3].timestamp == 1300,
    "public timeline did not survive disk roundtrip");
  QFile legacy(directory.filePath("legacy.json"));
  require(legacy.open(QIODevice::WriteOnly), "legacy fixture");
  legacy.write(R"({"id":"legacy","conversationId":"old","messages":[{"role":"assistant","content":"old"}]})");
  legacy.close();
  const auto old = store->load("legacy");
  require(old && old->messages[0].state.isEmpty() && !old->messages[0].timestamp, "legacy message changed");
  using mode = wuwe::runtime::workspace_mode;
  require(!old->permission_mode && old->workspaceMode() == mode::manual && !old->execution_enabled, "Legacy session without a grant acquired commands");
  old->execution_enabled = true;
  store->save(*old);
  require(store->load("legacy")->execution_enabled && !store->load("legacy")->permission_mode, "Old command catalog changed");
  require(legacy.open(QIODevice::WriteOnly), "Invalid policy fixture");
  legacy.write(R"({"id":"legacy","conversationId":"old","executionEnabled":true,"permissionMode":"unknown"})");
  legacy.close();
  require(!store->load("legacy")->execution_enabled && !store->load("legacy")->permission_mode, "Unknown mode inherited commands");
  store->remove("legacy");
  auto manager = std::make_shared<wuwe::runtime::session_manager>(store);
  require(manager->sessions().size() == 1, "manager should load persisted sessions");
  manager->updateActive([](auto& session) {
    session.active_run_id = "pending";
    session.status = "waiting_for_approval";
  });
  const auto selection = store->lastActiveSessionId();
  require(!manager->remove(record.id) && manager->activeSessionId() == record.id &&
    store->lastActiveSessionId() == selection && store->list().size() == 1 &&
    store->load(record.id)->active_run_id == "pending", "pending last chat was replaced");
  const auto second = manager->create("Second");
  require(manager->activeSessionId() == second, "new session should become active");
  wuwe::runtime::session_manager reopened(store);
  int changes = 0;
  QObject::connect(&reopened, &wuwe::runtime::session_manager::sessionsChanged, [&] { ++changes; });
  require(!reopened.remove(record.id) && changes == 0 && reopened.contains(record.id) &&
    reopened.activeSessionId() == second && store->lastActiveSessionId() == second &&
    store->load(record.id)->active_run_id == "pending", "inactive pending chat removed after restart");
  require(manager->select(record.id) && manager->activeSessionId() == record.id,
    "manager should switch sessions");
  manager->updateActive([](auto& session) { session.status = "cancelled"; });
  require(!manager->remove(record.id) && store->load(record.id)->active_run_id == "pending" &&
    store->lastActiveSessionId() == record.id, "cancelled chat removed before final event read");
  manager->updateActive([](auto& session) {
    session.active_run_id.clear();
    session.title = "Renamed";
  });
  require(store->load(record.id)->title == "Renamed", "manager updates should persist immediately");
#ifdef Q_OS_WIN
  const auto path = directory.filePath(record.id + ".json").toStdWString();
  HANDLE handle = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  require(handle != INVALID_HANDLE_VALUE, "cannot lock session fixture");
  bool refused = false;
  try { manager->remove(record.id); } catch (const std::runtime_error&) { refused = true; }
  CloseHandle(handle);
  require(refused && store->load(record.id) && manager->contains(record.id) &&
    store->lastActiveSessionId() == record.id && manager->activeSessionId() == record.id,
    "locked session removed or selection advanced");
#endif
  require(manager->remove(record.id), "manager should remove an existing session");
  require(manager->activeSessionId() == second,
    "removing the active session should select the remaining session");
  require(store->lastActiveSessionId() == second, "active session selection should be persisted");

  const auto project = directory.filePath("demo #1");
  const auto projectChat = manager->createWorkspace({}, project, false);
  require(manager->sessions().first().toMap()["title"] == "New chat", "Untitled project chat missing");
  manager->updateActive([](auto& session) { session.messages.push_back({"user", "Review the build"}); });
  manager->createWorkspace("Custom title", project, false);
  wuwe::runtime::session_manager restored(store);
  const auto matches = restored.search("demo #1");
  require(matches.size() == 2, "Folder search lost project chats after restart");
  for (const auto& match : matches) {
    const auto row = match.toMap();
    require(row["folder"] == "demo #1" && row["workspace"] == project &&
      row["workspaceUrl"].toUrl().toLocalFile() == project, "Project identity or local URL lost");
    require(row["title"] == (row["id"] == projectChat ? "Review the build" : "Custom title"),
      "Project chat title should use the first prompt unless manually named");
  }
}

} // namespace

int main() {
  try {
    file_store_round_trips_and_manager_switches();
    return 0;
  }
  catch (const std::exception& error) {
    qCritical("%s", error.what());
    return 1;
  }
}
