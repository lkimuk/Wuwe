#include "runtime_context.hpp"
#include "runtime_controller.hpp"
#include "runtime_agent_host_service.hpp"
#include <wuwe/agent/llm/context_compactor.hpp>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QThread>
#include <iostream>

using namespace wuwe;
using namespace wuwe::runtime;

static void check(bool ok, const char* what) {
  if (!ok) throw std::runtime_error(what);
}

struct fixture_client final : llm_client {
  bool fail {};
  std::vector<llm_request> summaries, chats;
  llm_response complete(const llm_request& req) override {
    if (req.messages.front().content.starts_with("Summarize the quoted")) {
      summaries.push_back(req);
      if (fail) return {.error_code = std::make_error_code(std::errc::io_error)};
      return {.content = "Goal: preserve the chosen files. Pending: verify."};
    }
    chats.push_back(req);
    return {.content = "finished", .usage = {.prompt_tokens = 123}};
  }
};

static void wait(controller& ui) {
  QElapsedTimer t;
  t.start();
  while (ui.running() && t.elapsed() < 10000) {
    QCoreApplication::processEvents();
    QThread::msleep(2);
  }
  check(!ui.running(), "timeout");
}

int main(int argc, char** argv) try {
  QCoreApplication app(argc, argv);
  QTemporaryDir dir;
  check(dir.isValid(), "temp");
  auto client = std::make_shared<fixture_client>();
  auto service = std::make_shared<agent_host_service>(client);
  auto host = std::make_shared<host_backend>(service,
    agent::core::agent_execution_context{.application_id = "test", .agent_id = "desktop"},
    context_profile{client, dir.filePath("desktop.ini").toStdString(), "model"});
  auto store = std::make_shared<file_session_store>(dir.filePath("sessions"));
  auto sessions = std::make_shared<session_manager>(store);
  const auto id = sessions->activeSessionId();
  const QString text(22000, 'z');
  sessions->updateActive([&](auto& record) {
    record.messages = {{"user", "original"}, {"tool", "private label"}, {"assistant", text},
      {"user", "recent"}, {"assistant", "keep me"}};
  });
  controller ui(host, sessions);
  check(ui.contextUsage()["reference"].toBool() && ui.contextUsage()["window"].toInt() == 128000, "unknown model");
  ui.updateModelWindow("model", {1048576, llm_window_source::builtin});
  check(ui.contextUsage()["windowSource"] == "builtin" && ui.contextUsage()["window"].toInt() == 1048576 &&
    ui.contextUsage()["limit"].toInt() == (1048576 - 8192) * 9 / 10, "built-in window or threshold missing");
  check(ui.configureContext(128000, 0), "manual override");
  ui.updateModelWindow("model", {8192, llm_window_source::catalog, 256});
  check(ui.contextUsage()["windowSource"] == "manual" && ui.contextUsage()["window"].toInt() == 128000 &&
    ui.contextUsage()["autoWindow"].toInt() == 8192, "catalog clobbered override");
  check(ui.configureContext(0, 0) && ui.contextUsage()["windowSource"] == "catalog" &&
    ui.contextUsage()["window"].toInt() == 8192 && ui.contextUsage()["reserve"].toInt() == 256,
    "restore auto did not use provider limit");
  ui.updateModelWindow("different-model", {400000, llm_window_source::catalog});
  check(ui.contextUsage()["window"].toInt() == 8192, "other model changed active budget");
  check(!ui.createSession().isEmpty() && ui.selectSession(id) && ui.contextUsage()["window"].toInt() == 8192,
    "late metadata displaced the active connection's catalog");
  ui.updateModelWindow("model", {4096, llm_window_source::catalog, 256});
  check(!ui.configureContext(512, 0) && !ui.configureContext(4096, 3900) && ui.configureContext(0, 1024), "limits");
  const auto original = ui.messages();
  ui.setDraftPrompt("follow up");
  client->fail = true;
  ui.submit();
  check(ui.status() == "compacting" && !ui.canSubmit() && ui.createSession().isEmpty(), "busy");
  wait(ui);
  check(!ui.operationError().isEmpty() && client->chats.empty() && ui.messages() == original &&
    ui.draftPrompt() == "follow up" && !store->load(id)->summary.covered, "failure lost chat or dispatched");
  client->fail = false;
  ui.submit();
  ui.cancel();
  wait(ui);
  check(client->chats.empty() && ui.messages() == original && !store->load(id)->summary.covered, "cancel");
  client->summaries.clear();
  ui.submit();
  wait(ui);
  check(ui.status() == "completed" && ui.draftPrompt().isEmpty() && client->chats.size() == 1, "auto did not send exactly once");
  check(client->summaries.size() >= 2, "oversized history not chunked");
  for (const auto& request : client->summaries) {
    const auto& contents = request.messages.back().content;
    check(request.tools.empty() && !request.execution_context && request.messages.size() == 2 &&
      contents.find("private label") == std::string::npos && contents.find("keep me") == std::string::npos &&
      agent::llm::context_budget_manager{}.measure(request).input_total() + *request.max_output_tokens < 4096,
      "summary leaked state, recent messages or exceeded budget");
  }
  const auto& chat = client->chats.back();
  check(chat.messages.size() == 5 && chat.messages[1].role == "assistant" &&
    chat.messages[1].content.find("Goal: preserve") != std::string::npos && chat.messages[2].content == "recent" &&
    chat.messages[3].content == "keep me" && chat.messages[4].content == "follow up" && chat.max_output_tokens == 256 &&
    chat.context_budget && chat.context_budget->context_window_tokens == 4096 &&
    client->summaries.front().max_output_tokens == 256,
    "incorrect projection");
  auto saved = store->load(id);
  check(saved->summary.covered == 3 && saved->summary.count == 1 && saved->messages[2].content == text &&
    saved->last_context["actual"].toInt() == 123 && saved->summary.before > saved->summary.after, "persist");
  controller restarted(host, std::make_shared<session_manager>(store));
  check(restarted.contextUsage()["reference"].toBool(), "automatic detection was persisted as a manual limit");
  restarted.updateModelWindow("model", {4096, llm_window_source::catalog, 256});
  check(restarted.contextUsage()["count"].toInt() == 1 && restarted.contextUsage()["threshold"].toInt() == 1024 &&
    restarted.contextUsage()["window"].toInt() == 4096 && restarted.contextUsage()["compactable"].toBool(), "restart");
  check(restarted.configureContext(4096, -1), "set manual");
  const auto prior = restarted.messages();
  restarted.setDraftPrompt(text);
  restarted.submit();
  check(restarted.canSubmit() && restarted.draftPrompt() == text && restarted.messages() == prior &&
    !restarted.operationError().isEmpty(), "manual limit lost an oversized draft");
  restarted.setDraftPrompt({});
  restarted.compactSession();
  wait(restarted);
  check(restarted.messages() == prior && store->load(id)->summary.count == 2 && client->chats.size() == 1 &&
    client->summaries.back().messages.back().content.find("Goal: preserve") != std::string::npos, "manual re-summary");
  const auto other = restarted.createSession();
  check(!other.isEmpty() && !restarted.contextUsage()["history"].toInt() && restarted.selectSession(id), "chat isolation");
  check(restarted.editUserMessage(0, "new branch"), "edit");
  wait(restarted);
  check(!store->load(id)->summary.covered && client->chats.back().messages.size() == 1, "stale summary after edit");
  llm_request sample;
  sample.tools = {{"mcp_list_tools"}, {"utc_time"}};
  sample.messages = {{.role = "system", .content = "private instructions", .context_source = llm_context_source::skill}};
  auto usage = context::report(sample, {}, {"review"});
  check(usage["mcp"] > 0 && usage["tools"] > 0 && usage["skills"] > 0 && usage["skillNames"][0] == "review" &&
    usage.dump().find("private instructions") == std::string::npos, "category or privacy");
  std::vector<chat_message> tiny{{.role = "user", .content = "hi"}, {.role = "assistant", .content = "ok"}};
  check(!agent::llm::compact_history(*client, tiny, 4096), "accepted a larger summary");
  // A mixed UTF-8 turn may span many chunks, including a split near a 4-byte character.
  std::string unicode;
  for (int i = 0; i < 3500; ++i) unicode += "汉字🌍";
  tiny.back().content = unicode;
  client->summaries.clear();
  check(bool(agent::llm::compact_history(*client, tiny, 4096)), "Unicode chunking failed");
  std::string combined;
  for (auto& part : client->summaries) {
    const auto& body = part.messages.back().content;
    check(nlohmann::json(body).dump().size() > 0, "broken UTF-8");
    const auto start = body.find("\nassistant: ");
    if (start != std::string::npos) combined += body.substr(start + 12);
  }
  check(combined == unicode, "Unicode characters lost or duplicated");
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
