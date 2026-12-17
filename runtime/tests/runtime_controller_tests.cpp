#include "runtime_controller.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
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
    active = id;
  }
  void save(const wuwe::runtime::session_record& session) override {
    for (auto& record : records)
      if (record.id == session.id) {
        record = session;
        return;
      }
    records.push_back(session);
  }
  void remove(const QString& id) override {
    std::erase_if(records, [&](const auto& record) { return record.id == id; });
  }
};

class fake_backend final : public backend {
public:
  run_request submitted;
  std::string cancelled_id;
  std::uint64_t cancelled_revision {};
  run_callback submit_callback;
  run_callback poll_callback;
  run_callback cancel_callback;
  std::uint64_t last_poll_sequence {};

  void submit(run_request request, run_callback callback) override {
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

void controller_tracks_run_and_event_cursor() {
  int argc = 1;
  char name[] = "runtime-tests";
  char* argv[] = { name, nullptr };
  QCoreApplication application(argc, argv);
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
  backend->cancel_callback({ .run_id = "run-2", .status = "cancelled", .revision = 8 });
  wait_for(std::chrono::milliseconds(1));
  require(!controller.running() && controller.status() == "cancelled",
    "cancelled snapshot should close the run");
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
