#include "runtime_controller.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QVariantMap>

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>

namespace {

using wuwe::runtime::backend;
using wuwe::runtime::run_callback;
using wuwe::runtime::run_request;
using wuwe::runtime::run_snapshot;

class fake_session_store final : public wuwe::runtime::session_store {
public:
  std::vector<wuwe::runtime::session_record> records;
  bool failSave {}, failSelection {};
  QString failRemoval;
  QString active;
  std::vector<wuwe::runtime::session_record> list() const override {
    return records;
  }
  std::shared_ptr<wuwe::runtime::session_record> load(const QString& id) const override {
    for (const auto& record : records)
      if (record.id == id)
        return std::make_shared<wuwe::runtime::session_record>(record);
    return {};
  }
  QString lastActiveSessionId() const override {
    return active;
  }
  void setLastActiveSessionId(const QString& id) override {
    if (failSelection) throw std::runtime_error("selection failed");
    active = id;
  }
  void save(const wuwe::runtime::session_record& session) override {
    if (failSave) throw std::runtime_error("write failed");
    for (auto& record : records)
      if (record.id == session.id) {
        record = session;
        return;
      }
    records.push_back(session);
  }
  void remove(const QString& id) override {
    if (id == failRemoval) throw std::runtime_error("file locked");
    std::erase_if(records, [&](const auto& record) { return record.id == id; });
  }
};

class fake_backend final : public backend {
public:
  int submissions {};
  run_request submitted;
  std::string cancelled_id;
  std::uint64_t cancelled_revision {};
  run_callback submit_callback;
  run_callback poll_callback;
  run_callback cancel_callback;
  std::uint64_t last_poll_sequence {};

  void submit(run_request request, run_callback callback) override {
    ++submissions;
    submitted = std::move(request);
    submit_callback = std::move(callback);
  }

  void poll(const std::string&, std::uint64_t after_sequence, run_callback callback) override {
    last_poll_sequence = after_sequence;
    poll_callback = std::move(callback);
  }

  void cancel(
    const std::string& run_id, std::uint64_t expected_revision, run_callback callback) override {
    cancelled_id = run_id;
    cancelled_revision = expected_revision;
    cancel_callback = std::move(callback);
  }
};

void require(bool condition, const char* message) {
  if (!condition)
    throw std::runtime_error(message);
}

void process_events() {
  QCoreApplication::processEvents(QEventLoop::AllEvents);
}

void wait_for(std::chrono::milliseconds duration) {
  QElapsedTimer timer;
  timer.start();
  while (timer.elapsed() < duration.count())
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
}

void permission_change_is_atomic() {
  using namespace wuwe::runtime;
  auto store = std::make_shared<fake_session_store>();
  auto sessions = std::make_shared<session_manager>(store);
  QTemporaryDir project;
  const auto id = sessions->createWorkspace({}, QFileInfo(project.path()).canonicalFilePath(), false);
  controller ui({}, sessions);
  auto host = std::make_shared<fake_backend>();
  int connects = 0;
  ui.setWorkspaceFactory([&](const QString&, workspace_catalog catalog) {
    ++connects;
    require(catalog == workspace_catalog::current, "Ordinary migration used recovery catalog");
    return host;
  });
  ui.setDraftPrompt("keep draft");
  store->failSave = true;
  require(!ui.reconnectWorkspace() && !ui.workspaceConnected() && !sessions->active()->permission_mode,
    "Failed migration published the new connection");
  store->failSave = false;
  require(ui.reconnectWorkspace() && ui.permissionMode() == "manual", "Manual reconnect failed");
  store->failSave = true;
  require(!ui.setPermissionMode("auto") && ui.permissionMode() == "manual" &&
    store->load(id)->permission_mode == workspace_mode::manual && ui.canSubmit(), "Failed switch enabled Auto");
  ui.disconnectWorkspace();
  require(ui.workspaceConnected() && !sessions->active()->stay_disconnected && !ui.operationError().isEmpty(),
    "Failed disconnect was presented as durable");
  store->failSave = false;
  require(ui.setPermissionMode("auto") && ui.activeSessionId() == id && ui.draftPrompt() == "keep draft" &&
    connects == 2 && ui.operationError().isEmpty(), "Switch reconnected or reset the active chat");
  ui.submit();
  QThreadPool::globalInstance()->waitForDone();
  require(host->submitted.permission_mode == workspace_mode::automatic && !ui.setPermissionMode("manual"),
    "Run did not retain the selected permission snapshot");
  host->submit_callback({ .status = "completed" });
  process_events();
}

void trusted_projects_reconnect_on_demand() {
  using namespace wuwe::runtime;
  QTemporaryDir data;
  require(data.isValid(), "Temporary directory unavailable");
  const auto base = QFileInfo(data.path()).canonicalFilePath();
  const auto root = base + "/project #1";
  require(QDir().mkdir(root), "Cannot create test project");
  const auto url = QUrl::fromLocalFile(root);
  auto reopen = [&] {
    return std::make_shared<session_manager>(std::make_shared<file_session_store>(base + "/sessions"));
  };
  auto host = std::make_shared<fake_backend>();
  int opened = 0;
  bool offline = false;
  auto factory = [&](const QString& path, workspace_catalog) -> std::shared_ptr<backend> {
    if (!path.isEmpty()) {
      ++opened;
      if (offline) throw std::runtime_error("configuration unavailable");
    }
    return host;
  };
  auto sessions = reopen();
  const auto ordinary = sessions->activeSessionId();
  const auto oldAuto = sessions->createWorkspace({}, root, workspace_mode::automatic);
  const auto sibling = sessions->createWorkspace({}, root, workspace_mode::manual);
  const auto first = sessions->createWorkspace({}, root, workspace_mode::manual);
  sessions->updateActive([](auto& record) { record.messages.push_back({"user", "saved question"}); });
  {
    controller ui(host, sessions);
    ui.setWorkspaceFactory(factory);
    require(!ui.workspaceConnected() && !ui.trustedProject(url) && !ui.createProjectChat(url) && !opened,
      "Remembering a path granted trust");
    require(ui.reconnectWorkspace() && ui.trustedProject(url) && opened == 1, "Cannot establish project trust");
  }
  {
    controller ui(host, reopen());
    ui.setDraftPrompt("keep");
    ui.setWorkspaceFactory(factory);
    require(ui.activeSessionId() == first && ui.workspaceConnected() && ui.canSubmit() && opened == 2 &&
      ui.messages().first().toMap()["content"] == "saved question" && ui.draftPrompt() == "keep" && !host->submissions,
      "Startup did not lazily reconnect the selected chat");
    require(ui.selectSession(sibling) && ui.workspaceConnected() && ui.permissionMode() == "manual" && opened == 3,
      "Manual sibling did not share project trust");
    ui.disconnectWorkspace();
    require(ui.selectSession(oldAuto) && !ui.workspaceConnected() && !ui.reconnectWorkspace() && opened == 3,
      "Sibling inherited Auto consent");
    require(ui.selectSession(first) && ui.workspaceConnected() && opened == 3 && ui.setPermissionMode("auto"),
      "Could not reuse confirmed connection");
  }
  {
    controller ui(host, reopen());
    ui.setWorkspaceFactory(factory);
    require(ui.workspaceConnected() && ui.permissionMode() == "auto" && opened == 4, "Confirmed Auto did not reconnect");
    ui.reloadModel();
    require(ui.workspaceConnected() && opened == 5 && !host->submissions, "Model reload lost the trusted project");
    require(ui.selectSession(sibling) && !ui.workspaceConnected() && opened == 5, "Disconnect forgotten on restart");
    ui.reloadModel();
    require(!ui.workspaceConnected() && ui.reconnectWorkspace() && ui.permissionMode() == "manual", "Disconnect or manual reconnect failed");
    require(ui.selectSession(ordinary) && ui.workspace().isEmpty(), "Non-project chat acquired access");
    offline = true;
    require(ui.selectSession(first) && !ui.workspaceConnected() && !ui.canSubmit() && !ui.operationError().isEmpty(),
      "Failed Host creation left stale access");
    offline = false;
    ui.reloadModel();
    require(ui.workspaceConnected() && ui.operationError().isEmpty(), "Cannot recover from a configuration failure");
    require(ui.selectSession(ordinary), "Could not leave the project");
    QThreadPool::globalInstance()->waitForDone();
    require(QDir().rename(root, base + "/original"), "Cannot move fixture");
    const auto before = opened;
    require(ui.selectSession(first) && !ui.workspaceConnected() && !ui.trustedProject(url) && opened == before,
      "Cached connection revived a missing folder");
    require(QDir().mkdir(root) && ui.selectSession(ordinary) && ui.selectSession(first) && !ui.workspaceConnected() &&
      !ui.createProjectChat(url) && opened == before, "Replacement directory inherited project trust");
    require(ui.reconnectWorkspace(true) && ui.workspaceConnected() && ui.trustedProject(url), "Cannot trust a replacement");
    require(ui.selectSession(sibling) && !ui.workspaceConnected(), "Replacement retargeted an existing chat");
    require(ui.selectSession(first) && ui.workspaceConnected(), "Cannot return to confirmed replacement");
    ui.setDraftPrompt("do not send");
    QThreadPool::globalInstance()->waitForDone();
    require(QDir().rename(root, base + "/replacement") && QDir().mkdir(root), "Cannot replace active folder");
    ui.submit();
    require(!ui.workspaceConnected() && ui.draftPrompt() == "do not send" && !host->submissions,
      "An active chat submitted to a different directory");
  }
  QThreadPool::globalInstance()->waitForDone();
}

void storage_failures_do_not_publish_partial_changes() {
  auto store = std::make_shared<fake_session_store>();
  auto sessions = std::make_shared<wuwe::runtime::session_manager>(store);
  auto backend = std::make_shared<fake_backend>();
  wuwe::runtime::controller ui(backend, sessions);
  const auto first = ui.activeSessionId();
  const auto second = ui.createSession();
  ui.setDraftPrompt("draft");
  store->failSelection = true;
  require(!ui.selectSession(first) && ui.createSession().isEmpty() && ui.activeSessionId() == second &&
    store->records.size() == 2 && sessions->sessions().size() == 2, "failed selection changed catalog");
  store->failSelection = false;
  store->failRemoval = first;
  require(!ui.removeSession(first) && sessions->contains(first), "failed removal disappeared");
  store->failRemoval.clear();
  require(ui.removeSession(first) && ui.draftPrompt() == "draft" && ui.activeSessionId() == second,
    "removing an unrelated session reset the draft");
  store->failRemoval = second;
  require(!ui.removeSession(second) && store->active == second && sessions->contains(second) &&
    store->records.size() == 1 && store->load(second), "failed last removal lost session");
  store->failSave = true;
  ui.submit();
  QThreadPool::globalInstance()->waitForDone();
  require(ui.canSubmit() && ui.messages().isEmpty() && ui.draftPrompt() == "draft" && !backend->submissions,
    "an unsaved turn reached the backend");
  store->failSave = false;
  ui.submit();
  QThreadPool::globalInstance()->waitForDone();
  store->failSave = true;
  backend->submit_callback({ .status = "completed", .events = {
    {.sequence = 1, .type = "assistant_message", .data = {{"content", "answer"}}} } });
  process_events();
  require(ui.savePending() && !ui.running() && !ui.canSubmit() && ui.messages().size() == 2 &&
    ui.createSession().isEmpty() && sessions->active()->messages.size() == 1, "lost unsaved answer");
  ui.retrySave();
  require(ui.savePending(), "failed retry cleared warning");
  store->failSave = false;
  ui.retrySave();
  require(!ui.savePending() && ui.canSubmit() && sessions->active()->messages.size() == 2 &&
    backend->submissions == 1, "retry repeated the request or lost the result");
  store->failSave = true;
  ui.setDraftPrompt("keep");
  require(!ui.editUserMessage(0, "replacement") && ui.draftPrompt() == "keep" && ui.canSubmit() &&
    ui.messages().first().toMap()["content"] == "draft" && ui.messages().last().toMap()["content"] == "answer",
    "failed edit truncated history");
  store->failSave = false;
  ui.submit();
  QThreadPool::globalInstance()->waitForDone();
  require(backend->submissions == 2, "failed edit sent to Host");
  const auto start = std::chrono::system_clock::now();
  backend->submit_callback({ .status = "failed", .error = "fixture", .events = {
    {.sequence = 1, .type = "tool_started", .timestamp = start, .data = {{"tool_name", "clock"}}},
    {.sequence = 2, .type = "tool_result_admitted", .timestamp = start + std::chrono::milliseconds(150),
      .data = {{"tool_name", "clock"}, {"succeeded", false}, {"arguments", "private"}}},
    {.sequence = 3, .type = "run_failed", .status = wuwe::agent::runtime::agent_run_status::failed,
      .timestamp = start + std::chrono::seconds(2)} } });
  process_events();
  const auto messages = ui.messages();
  const auto tool = messages.at(4).toMap();
  require(tool["state"] == "failed" && tool["toolName"] == "clock" && !tool.contains("arguments") &&
    tool["timestamp"].toLongLong() - tool["startedAt"].toLongLong() == 150 &&
    messages.last().toMap()["state"] == "failed" && messages[1].toMap()["state"] == "completed",
    "historical run or public tool state overwritten");
}

void unread_run_survives_navigation() {
  auto store = std::make_shared<fake_session_store>();
  auto sessions = std::make_shared<wuwe::runtime::session_manager>(store);
  auto host = std::make_shared<fake_backend>();
  wuwe::runtime::controller ui(host, sessions);
  const auto original = ui.activeSessionId();
  ui.setDraftPrompt("one request");
  ui.submit();
  QThreadPool::globalInstance()->waitForDone();
  host->submit_callback({.run_id = "pending", .status = "running", .revision = 1});
  wait_for(std::chrono::milliseconds(220));
  QThreadPool::globalInstance()->waitForDone();
  require(bool(host->poll_callback), "missing initial poll");
  host->poll_callback({.status = "running", .error = "private transport error", .preserve_run = true});
  process_events();
  require(!ui.running() && ui.readPending() && ui.status() == "running" && ui.operationError().isEmpty() &&
    !ui.removeSession(original), "read failure allowed removal or exposed transport error");
  const auto other = ui.createSession();
  require(!other.isEmpty() && !ui.removeSession(original) && ui.activeSessionId() == other &&
    store->load(original)->active_run_id == "pending", "inactive run lost during navigation");
  require(ui.selectSession(original), "cannot recover original chat");
  wait_for(std::chrono::milliseconds(30));
  QThreadPool::globalInstance()->waitForDone();
  host->poll_callback({.status = "completed", .revision = 2, .events = {
    {.sequence = 1, .type = "assistant_message", .data = {{"content", "recovered"}}} }});
  process_events();
  require(ui.canSubmit() && ui.messages().last().toMap()["content"] == "recovered" && host->submissions == 1 &&
    ui.removeSession(original), "recovery lost the answer, resubmitted or blocked normal removal");
}

void read_recovery_does_not_repeat_execution() {
  auto store = std::make_shared<fake_session_store>();
  auto sessions = std::make_shared<wuwe::runtime::session_manager>(store);
  auto host = std::make_shared<fake_backend>();
  wuwe::runtime::controller ui(host, sessions);
  ui.setDraftPrompt("unsent");
  require(ui.selectSession(ui.activeSessionId()) && ui.draftPrompt() == "unsent", "same session lost draft");
  std::vector<bool> changes;
  QObject::connect(&ui, &wuwe::runtime::controller::savePendingChanged, [&] { changes.push_back(ui.savePending()); });
  const auto waitPoll = [&] {
    wait_for(std::chrono::milliseconds(220));
    QThreadPool::globalInstance()->waitForDone();
    require(bool(host->poll_callback), "expected a read");
    return std::move(host->poll_callback);
  };
  ui.submit();
  QThreadPool::globalInstance()->waitForDone();
  store->failSave = true;
  host->submit_callback({.run_id = "drain", .status = "running", .revision = 1, .events = {
    {.sequence = 1, .type = "model_content_delta", .data = {{"delta", "preview"}}} }});
  auto poll = waitPoll();
  store->failSave = false;
  // Only the revision changes: neither the message list nor the run state can refresh the binding.
  poll({.status = "running", .revision = 2});
  process_events();
  require(changes == std::vector<bool>{true, false} && !ui.savePending(), "automatic recovery notification lost");
  ui.cancel();
  QThreadPool::globalInstance()->waitForDone();
  host->cancel_callback({.status = "cancelled", .revision = 3, .drain_events = true});
  waitPoll()({.status = "cancelled", .next_sequence = 5, .has_more = true});
  waitPoll()({.status = "failed", .error = "read unavailable"});
  process_events();
  require(ui.messages().size() == 1 && ui.readPending() && !ui.running() && !ui.canSubmit() && ui.status() == "cancelled" &&
    sessions->active()->status == "cancelled" && sessions->active()->active_run_id == "drain",
    "read failure overwrote cancellation");
  const auto pending = ui.activeSessionId();
  require(!ui.removeSession(pending) && store->load(pending)->active_run_id == "drain" && ui.readPending(),
    "controller removed a pending run");
  // An unrelated storage error between two failed reads must not replace a confirmed cancellation.
  store->failSave = true;
  require(ui.createSession().isEmpty() && !ui.operationError().isEmpty() && ui.status() == "cancelled",
    "create error replaced the cancelled run status");
  store->failSave = false;
  ui.retryRead();
  require(ui.operationError().isEmpty(), "retry left a stale operation error");
  waitPoll()({.status = "failed", .error = "Run not found"});
  process_events();
  require(ui.readPending() && ui.status() == "cancelled" && sessions->active()->status == "cancelled" &&
    sessions->active()->active_run_id == "drain" && sessions->active()->event_sequence == 5,
    "second read failure discarded the cancellation or recovery cursor");
  ui.retryRead();
  ui.retryRead();
  auto recovered = waitPoll();
  require(host->last_poll_sequence == 5, "retry reset the event cursor");
  recovered({.status = "cancelled", .revision = 3, .next_sequence = 6});
  process_events();
  require(ui.canSubmit() && !ui.readPending() && sessions->active()->active_run_id.isEmpty() &&
    ui.messages().last().toMap()["state"] == "cancelled" && host->submissions == 1,
    "retry replayed or failed to close cancelled run");
  require(ui.removeSession(pending) && !store->load(pending), "finished session remained protected");
}

void prompt_suggestions_only_survive_the_current_turn() {
  auto host = std::make_shared<fake_backend>();
  auto sessions = std::make_shared<wuwe::runtime::session_manager>(std::make_shared<fake_session_store>());
  wuwe::runtime::controller ui(host, sessions);
  ui.setPromptSuggestionsEnabled(true);
  auto start = [&] {
    ui.setDraftPrompt("question");
    ui.submit();
    QThreadPool::globalInstance()->waitForDone();
    require(ui.running() && host->submitted.prompt_suggestions, "suggestion flag lost");
    return host->submitted.run_id;
  };
  auto answer = [&](const std::string& id, bool more) {
    host->submit_callback({ .run_id = id, .status = "completed", .revision = 2, .has_more = more,
      .events = {{ .run_id = id, .sequence = 1, .type = "assistant_message",
        .data = {{"content", "done"}, {"promptSuggestion", "Next"}} }} });
    wait_for(std::chrono::milliseconds(10));
  };
  const auto id = start();
  answer(id, true);
  require(ui.running() && ui.promptSuggestion().isEmpty(), "premature suggestion");
  QThreadPool::globalInstance()->waitForDone();
  require(bool(host->poll_callback), "missing final page poll");
  host->poll_callback({ .run_id = id, .status = "completed", .revision = 2 });
  wait_for(std::chrono::milliseconds(10));
  require(ui.promptSuggestion() == "Next" && ui.draftPrompt().isEmpty(), "lost paged suggestion");
  const auto late = start();
  ui.setDraftPrompt("my own draft");
  answer(late, false);
  require(ui.promptSuggestion().isEmpty() && ui.draftPrompt() == "my own draft", "late hint overwrote draft");
  const auto optedOut = start();
  ui.setPromptSuggestionsEnabled(false);
  ui.setPromptSuggestionsEnabled(true);
  answer(optedOut, false);
  require(ui.promptSuggestion().isEmpty(), "opt-out revived a pending suggestion");
}

void paged_plan_updates() {
  auto host = std::make_shared<fake_backend>();
  auto sessions =
    std::make_shared<wuwe::runtime::session_manager>(std::make_shared<fake_session_store>());
  wuwe::runtime::controller ui(host, sessions);
  ui.setDraftPrompt("plan");
  ui.submit();
  QThreadPool::globalInstance()->waitForDone();
  const auto id = host->submitted.run_id;
  auto plan = [](const char* goal) {
    return nlohmann::json { { "goal", goal },
      { "steps",
        { { { "title", "read" }, { "status", "running" } },
          { { "title", "write" }, { "status", "pending" } } } } };
  };
  host->submit_callback({ .run_id = id,
    .status = "running",
    .revision = 1,
    .has_more = true,
    .events = { { .run_id = id, .sequence = 1, .type = "plan_updated", .data = plan("old") } } });
  wait_for(std::chrono::milliseconds(30));
  QThreadPool::globalInstance()->waitForDone();
  require(bool(host->poll_callback) && sessions->active()->messages.front().task_plan.isEmpty(),
    "intermediate recovery plan persisted");
  host->poll_callback({ .run_id = id,
    .status = "completed",
    .revision = 2,
    .events = { { .run_id = id, .sequence = 2, .type = "plan_updated", .data = plan("latest") },
      { .run_id = "foreign", .sequence = 3, .type = "plan_updated", .data = plan("wrong") },
      { .run_id = id,
        .sequence = 4,
        .type = "assistant_message",
        .data = { { "content", "ok" } } } } });
  process_events();
  require(
    sessions->active()->messages.front().task_plan.value("goal") == "latest", "latest plan lost");
}

void controller_tracks_run_and_event_cursor() {
  int argc = 1;
  char name[] = "runtime-tests";
  char* argv[] = { name, nullptr };
  QCoreApplication application(argc, argv);
  paged_plan_updates();
  prompt_suggestions_only_survive_the_current_turn();
  permission_change_is_atomic();
  trusted_projects_reconnect_on_demand();
  storage_failures_do_not_publish_partial_changes();
  unread_run_survives_navigation();
  read_recovery_does_not_repeat_execution();
  auto backend = std::make_shared<fake_backend>();
  auto sessions =
    std::make_shared<wuwe::runtime::session_manager>(std::make_shared<fake_session_store>());
  wuwe::runtime::controller controller(backend, sessions);
  controller.setDraftPrompt(QStringLiteral("inspect the workspace"));
  controller.submit();
  require(controller.running() && controller.status() == "submitting",
    "submit should enter submitting state");
  QThreadPool::globalInstance()->waitForDone();
  require(backend->submitted.prompt == "inspect the workspace",
    "submit should pass the prompt to the backend");

  backend->submit_callback({
    .run_id = "run-1",
    .conversation_id = "conversation-1",
    .status = "running",
    .revision = 4,
  });
  wait_for(std::chrono::milliseconds(1));
  require(controller.running() && controller.status() == "running",
    "running submission should remain active");
  wait_for(std::chrono::milliseconds(300));
  QThreadPool::globalInstance()->waitForDone();
  require(backend->poll_callback != nullptr, "running state should schedule a poll");

  backend->poll_callback({
    .run_id = "run-1",
    .status = "completed",
    .revision = 5,
    .next_sequence = 2,
    .events = {
      { .run_id = "run-1", .sequence = 1, .type = "assistant_message",
        .data = { { "content", "done" } } },
    },
  });
  wait_for(std::chrono::milliseconds(1));
  require(!controller.running() && controller.status() == "completed",
    "terminal snapshot should stop the run");
  require(
    controller.messages().size() == 2, "controller should retain the user and assistant messages");
  const auto assistant = controller.messages().at(1).toMap();
  require(
    assistant.value("content").toString() == "done", "assistant event should become a message");

  controller.setDraftPrompt(QStringLiteral("second run"));
  controller.submit();
  QThreadPool::globalInstance()->waitForDone();
  backend->submit_callback({ .run_id = "run-2", .status = "running", .revision = 7 });
  wait_for(std::chrono::milliseconds(1));
  require(controller.running(), "second run should start independently");
  controller.cancel();
  QThreadPool::globalInstance()->waitForDone();
  require(backend->cancelled_id == "run-2" && backend->cancelled_revision == 7,
    "cancel should use the current run revision");
  backend->cancel_callback({ .run_id = "run-2", .status = "running", .error = "unavailable" });
  process_events();
  require(controller.running() && !controller.operationError().isEmpty(),
    "unconfirmed Stop should be visible without closing the run");
  controller.cancel();
  QThreadPool::globalInstance()->waitForDone();
  require(controller.operationError().isEmpty(), "explicit retry kept the previous Stop error");
  backend->cancel_callback({ .run_id = "run-2", .status = "cancelled", .revision = 8 });
  wait_for(std::chrono::milliseconds(1));
  require(!controller.running() && controller.status() == "cancelled",
    "cancelled snapshot should close the run");
  const auto original = controller.activeSessionId();
  controller.createSession();
  require(controller.selectSession(original) && controller.messages().last().toMap()["state"] == "cancelled" &&
    controller.messages().last().toMap()["startedAt"].toLongLong() > 0, "cancelled history lost timing");
}

} // namespace

int main() {
  try {
    controller_tracks_run_and_event_cursor();
    return 0;
  }
  catch (const std::exception& error) {
    qCritical("%s", error.what());
    return 1;
  }
}
