#include "runtime_controller.hpp"
#include "runtime_desktop.hpp"
#include "runtime_settings.hpp"
#include "runtime_skills.hpp"
#include "service_settings.hpp"
#include <wuwe/agent/runtime/sqlite_agent_run_store.hpp>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QThread>
#include <algorithm>
#include <cstdio>
#include <stdexcept>

using namespace wuwe::runtime;
using json = nlohmann::json;

namespace {
void check(bool value, const char* why) {
  if (!value) throw std::runtime_error(why);
}

template<class Predicate> void until(Predicate ready) {
  QElapsedTimer timer;
  timer.start();
  while (!ready()) {
    check(timer.elapsed() < 12000, "fixture timed out");
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    QThread::msleep(2);
  }
}

json rpc(const json& request) {
  const auto method = request.at("method").get<std::string>();
  json result;
  if (method == "initialize") {
    result = {{"protocolVersion", "2025-06-18"}, {"capabilities", {{"tools", json::object()}}},
      {"serverInfo", {{"name", "fixture"}, {"version", "1"}}}};
  } else if (method == "tools/list") {
    result = json::parse(R"({"tools":[{"name":"lookup","description":"look up a key","inputSchema":{"type":"object","properties":{"key":{"type":"string"}},"required":["key"]}}]})");
  } else {
    check(method == "tools/call" && request.at("params").at("name") == "lookup" &&
      request.at("params").at("arguments").at("key") == "orchid", "MCP arguments changed");
    result = json::parse(R"({"content":[{"type":"text","text":"MCP_REPLY"}],"_meta":{"private":"DO_NOT_FORWARD"}})");
  }
  return {{"jsonrpc", "2.0"}, {"id", request.at("id")}, {"result", result}};
}

int child() {
  char line[8192];
  bool initialized = false;
  while (std::fgets(line, sizeof(line), stdin)) {
    const auto request = json::parse(line);
    if (request.at("method") == "notifications/initialized") { initialized = true; continue; }
    if (!initialized && request.at("method") != "initialize") return 2;
    std::puts(rpc(request).dump().c_str());
    std::fflush(stdout);
  }
  return 0;
}

struct fixture : QTcpServer {
  int embeddings = 0, handshakes = 0, calls = 0, parsed = 0;
  bool valid = true;
  std::vector<json> chat;
  std::string tool;
  json arguments;
  std::vector<std::pair<std::string, json>> sequence;
  std::size_t next = 0;

  fixture() {
    check(listen(QHostAddress::LocalHost), "loopback");
    connect(this, &QTcpServer::newConnection, this, [this] {
      auto* socket = nextPendingConnection();
      connect(socket, &QTcpSocket::readyRead, socket, [this, socket, data = QByteArray{}]() mutable {
        data += socket->readAll();
        const auto split = data.indexOf("\r\n\r\n");
        if (split < 0) return;
        const auto headers = data.left(split).toLower();
        int length = headers.startsWith("get /api/tags ") ? 0 : -1;
        for (const auto& line : headers.split('\n'))
          if (line.startsWith("content-length:")) length = line.mid(15).trimmed().toInt();
        if (length < 0 || data.size() < split + 4 + length) return;
        QByteArray body, type = "application/json", extra;
        try {
          const auto raw = data.mid(split + 4, length).toStdString();
          if (headers.startsWith("get /api/tags ")) {
            body = R"({"models":[{"name":"alpha"},{"name":"gamma"}]})";
          } else if (headers.startsWith("post /v1/chat/completions ")) {
            chat.push_back(json::parse(raw));
            type = "text/event-stream";
            if (tool == "local_time") {
              tool.clear();
              body = R"(data: {"id":"reply","object":"chat.completion.chunk","model":"beta","choices":[{"index":0,"delta":{"role":"assistant","tool_calls":[{"index":0,"id":"clock","type":"function","function":{"name":"local_time","arguments":"{}"}}]},"finish_reason":"tool_calls"}]})";
            } else {
              body = R"(data: {"id":"reply","object":"chat.completion.chunk","model":"beta","choices":[{"index":0,"delta":{"role":"assistant","content":"finished"},"finish_reason":"stop"}]})";
            }
            body += "\n\ndata: [DONE]\n\n";
          } else if (headers.startsWith("put /tika ")) {
            ++parsed;
            valid &= raw == "test pdf";
            body = "PARSED_DOCUMENT";
          } else if (headers.startsWith("post /v1/embeddings ")) {
            ++embeddings;
            valid &= !headers.contains("authorization:");
            const auto input = json::parse(raw).at("input");
            json vectors = json::array();
            for (std::size_t i = 0; i < (input.is_array() ? input.size() : 1); ++i)
              vectors.push_back({{"index", i}, {"embedding", {1.0, 0.0}}});
            body = QByteArray::fromStdString(json{{"data", vectors}}.dump());
          } else if (headers.startsWith("post /mcp ")) {
            const auto request = json::parse(raw);
            if (request.at("method") == "initialize") {
              ++handshakes;
              extra = "Mcp-Session-Id: opaque-session\r\n";
            } else {
              valid &= headers.contains("mcp-session-id: opaque-session") && headers.contains("mcp-protocol-version: 2025-06-18");
            }
            if (request.at("method") == "tools/call") ++calls;
            if (request.contains("id")) {
              body = QByteArray::fromStdString(rpc(request).dump());
              if (request.at("method") == "tools/list") {
                type = "text/event-stream";
                body = "data: " + body + "\n\n";
              }
            }
          } else {
            check(headers.startsWith("post /api/chat "), "unexpected endpoint");
            valid &= raw.find("opaque-session") == std::string::npos && raw.find("DO_NOT_FORWARD") == std::string::npos &&
              raw.find("--child") == std::string::npos;
            chat.push_back(json::parse(raw));
            json message = {{"role", "assistant"}, {"content", "finished"}};
            if (next < sequence.size() && !chat.back().value("tools", json::array()).empty()) {
              tool = sequence[next].first;
              arguments = sequence[next++].second;
            }
            if (!tool.empty()) {
              message["content"] = "";
              message["tool_calls"] = json::array({{{"id", "call_" + std::to_string(chat.size())},
                {"function", {{"name", tool}, {"arguments", arguments}}}}});
              tool.clear();
            }
            type = "application/x-ndjson";
            body = QByteArray::fromStdString(json{{"message", message}, {"done", true}}.dump()) + '\n';
          }
        } catch (...) { valid = false; }
        socket->write("HTTP/1.1 200 OK\r\nContent-Type: " + type + "\r\n" + extra +
          "Connection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        socket->disconnectFromHost();
      });
    });
  }
};

void live_task_plan() {
  QTemporaryDir data;
  fixture server;
  provider_settings profile {
    "Ollama", "fixture", QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())
  };
  profile.analysisModel = "analysis";
  auto open = [&] {
    auto sessions = std::make_shared<session_manager>(
      std::make_shared<file_session_store>(data.filePath("sessions")));
    return std::make_unique<controller>(
      configured_backend(profile, data.path(), {}, false, nullptr, nullptr), sessions);
  };
  auto steps = [](controller& ui) {
    return ui.messages().first().toMap()["taskPlan"].toMap()["steps"].toList();
  };
  server.sequence = { { "update_plan",
                        { { "action", "start" },
                          { "goal", "Clock comparison" },
                          { "steps", { "UTC", "Compare" } } } },
    { "utc_time", json::object() },
    { "update_plan",
      { { "action", "complete" }, { "step", 1 }, { "result", "private observation" } } },
    { "update_plan",
      { { "action", "revise" }, { "step", 2 }, { "steps", { "Local clock", "Verify" } } } },
    { "local_time", json::object() },
    { "update_plan", { { "action", "complete" }, { "step", 2 }, { "result", "Compared times" } } },
    { "update_plan",
      { { "action", "complete" }, { "step", 3 }, { "result", "Verified offset" } } } };
  {
    auto ui = open();
    ui->setDraftPrompt("Check both clocks and verify the offset");
    ui->submit();
    until([&] { return !ui->approvalText().isEmpty() || !ui->running(); });
    const auto rows = steps(*ui);
    check(ui->approvalText().contains("local_time") && server.chat.size() == 5 &&
            rows.size() == 3 && rows[0].toMap()["status"] == "completed" &&
            rows[1].toMap()["status"] == "running" && rows[2].toMap()["status"] == "pending",
      "Plan did not reach the expected approval");
    check(server.chat[0].at("tools").dump().find("update_plan") != std::string::npos &&
            server.chat[1].at("model") == "fixture" && server.chat[2].at("model") == "analysis",
      "Plan control changed model routing");
    for (const auto& row : ui->messages())
      check(row.toMap()["toolName"] != "update_plan", "Plan control leaked into activity");
  }
  {
    auto ui = open();
    until([&] { return !ui->approvalText().isEmpty() || !ui->running(); });
    check(server.chat.size() == 5 && steps(*ui).size() == 3 && !ui->approvalText().isEmpty(),
      "Resume lost or replayed the plan");
    ui->decide(true);
    until([&] { return !ui->running(); });
    check(ui->status() == "completed" && server.chat.size() == 8, "Resume or final answer failed");
    const auto rows = steps(*ui);
    check(rows.size() == 3, "Final plan missing");
    for (const auto& step : rows)
      check(step.toMap()["status"] == "completed", "Unfinished step");
  }
  auto ui = open();
  check(steps(*ui).size() == 3 && steps(*ui).last().toMap()["status"] == "completed",
    "History lost the plan");
  QFile file(data.filePath("sessions/" + ui->activeSessionId() + ".json"));
  check(file.open(QIODevice::ReadOnly) && !file.readAll().contains("private observation"),
    "Private plan data in session");
  file.close();
  check(ui->canSubmit(), "Reopened history is locked");
  ui->setDraftPrompt("hello");
  ui->submit();
  until([&] { return !ui->running(); });
  check(ui->status() == "completed" && server.chat.size() == 9, "Simple answer did not use exactly one request");
  check(server.chat.back().at("messages").dump().find("Clock comparison") == std::string::npos,
    "Simple answer inherited a plan");
  server.sequence.push_back({ "update_plan",
    { { "action", "start" }, { "goal", "Unfinished" }, { "steps", { "A", "B" } } } });
  check(!ui->createSession().isEmpty(), "New conversation");
  ui->setDraftPrompt("Start work");
  ui->submit();
  until([&] { return !ui->running(); });
  check(server.chat.size() == 12 && steps(*ui).size() == 2 &&
          steps(*ui).first().toMap()["status"] == "running",
    "Early answer either looped or marked work completed");

  // A confirmation resumes the same step; it must not grant tool approval.
  check(!ui->createSession().isEmpty(), "New confirmation conversation");
  server.sequence = {
    { "update_plan",
      { { "action", "start" }, { "goal", "Compare" }, { "steps", { "Confirm", "Clock" } } } },
    { "request_confirmation", { { "prompt", "Compare both clocks?" } } },
    { "update_plan", { { "action", "complete" }, { "step", 1 }, { "result", "Confirmed" } } },
    { "local_time", json::object() }
  };
  server.next = 0;
  ui->setDraftPrompt("Compare clocks");
  ui->submit();
  until([&] { return !ui->interaction().isEmpty() || !ui->running(); });
  check(!ui->interaction().isEmpty() && steps(*ui).size() == 2, "Plan missing at question");
  ui->respond(ui->interaction()["id"].toString(), { { "action", "confirm" } });
  until([&] { return !ui->approvalText().isEmpty() || !ui->running(); });
  check(ui->approvalText().contains("local_time") &&
          steps(*ui).first().toMap()["status"] == "completed",
    "Response lost progress or bypassed approval");
  const auto beforeCancel = server.chat.size();
  ui->cancel();
  until([&] { return !ui->running(); });
  check(ui->status() == "cancelled" && server.chat.size() == beforeCancel &&
          steps(*ui).size() == 2 && steps(*ui).last().toMap()["status"] != "completed",
    "Cancellation advanced or replayed a step");

  check(!ui->createSession().isEmpty(), "New decline conversation");
  server.next = 0;
  server.sequence.resize(2);
  ui->setDraftPrompt("Compare clocks");
  ui->submit();
  until([&] { return !ui->interaction().isEmpty() || !ui->running(); });
  check(!ui->interaction().isEmpty(), "Expected confirmation");
  const auto beforeDecline = server.chat.size();
  ui->respond(ui->interaction()["id"].toString(), { { "action", "decline" } });
  until([&] { return !ui->running(); });
  check(server.chat.size() == beforeDecline + 1 && ui->status() == "completed",
    "Plan reminder continued after user declined");
}

void project_tool_rounds() {
  QTemporaryDir data, project;
  fixture server;
  provider_settings profile{"Ollama", "fixture", QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())};
  auto sessions = std::make_shared<session_manager>(std::make_shared<file_session_store>(data.filePath("sessions")));
  controller ui({}, sessions);
  ui.setWorkspaceFactory([&](const QString& folder, workspace_catalog catalog) {
    return configured_backend(profile, data.path(), folder, catalog, nullptr, nullptr);
  });
  check(ui.openWorkspace(QUrl::fromLocalFile(project.path())) && ui.setPermissionMode("auto"), "Project fixture");
  const auto run = [&] {
    server.next = 0;
    server.chat.clear();
    ui.setDraftPrompt("Inspect the project and report what you verified.");
    ui.submit();
    until([&] { return !ui.running() || !ui.approvalText().isEmpty(); });
    check(server.valid && !server.chat.empty() && ui.status() == "completed" && ui.approvalText().isEmpty() &&
      ui.messages().last().toMap()["content"] == "finished", "Tool loop failed before producing an answer");
  };
  if (!QStandardPaths::findExecutable("git").isEmpty()) {
    const auto git = project.filePath(".git");
    check(QDir().mkpath(git + "/objects") && QDir().mkpath(git + "/refs/heads"), "Create Git fixture");
    QFile head(git + "/HEAD"), version(project.filePath("VERSION"));
    check(head.open(QIODevice::WriteOnly) && head.write("ref: refs/heads/main\n") > 0 &&
      version.open(QIODevice::WriteOnly) && version.write("fixture-version\n") > 0, "Project files");
    head.close();
    version.close();
    server.sequence = {{"git_branches", json::object()}, {"list_directory", {{"path", "."}}},
      {"read_file", {{"path", "VERSION"}}}, {"run_shell", {{"command", "git --version"}}},
      {"run_shell", {{"command", "git status --porcelain"}}}, {"run_shell", {{"command", "git diff --stat"}}},
      {"run_shell", {{"command", "git rev-parse --is-inside-work-tree"}}},
      {"run_shell", {{"command", "git symbolic-ref --short HEAD"}}},
      {"run_shell", {{"command", "git status --short --branch"}}}};
    run();
    const auto& messages = server.chat.back().at("messages");
    const auto& last = messages.back();
    for (const auto& message : messages) {
      if (message.at("role") != "tool") continue;
      const auto result = json::parse(message.at("content").get<std::string>(), nullptr, false);
      check(!result.is_discarded() && (!result.is_object() || result.value("ok", true)),
        "A project tool failed before the final status query");
    }
    check(server.chat.size() == 10 && last.at("role") == "tool" &&
      last.dump().find("?? VERSION") != std::string::npos && !server.chat.back().at("tools").empty(),
      "Git status failed or a useful multi-round task stopped early");
  }
  server.sequence = { { "update_plan",
                        { { "action", "start" },
                          { "goal", "Write and verify" },
                          { "steps", { "Create report", "Read back" } } } },
    { "write_file", { { "path", "plan-result.txt" }, { "content", "verified content" } } },
    { "update_plan", { { "action", "complete" }, { "step", 1 }, { "result", "Created report" } } },
    { "read_file", { { "path", "plan-result.txt" } } },
    { "update_plan",
      { { "action", "complete" }, { "step", 2 }, { "result", "Content matches" } } } };
  run();
  check(server.chat.front().at("messages").front().at("role") == "system" &&
          server.chat.front().at("messages").front().at("content").get<std::string>().find("update_plan") != std::string::npos,
    "Project model missing automatic planning instructions");
  QFile report(project.filePath("plan-result.txt"));
  check(
    report.open(QIODevice::ReadOnly) && report.readAll() == "verified content" &&
      server.chat.size() == 6 &&
      server.chat.at(4).at("messages").back().dump().find("verified content") != std::string::npos,
    "Planned work did not execute the project write and verification");
  const auto completed = sessions->active();
  const auto planned = std::find_if(completed->messages.rbegin(),
    completed->messages.rend(),
    [](const auto& m) { return m.role == "user"; });
  check(planned != completed->messages.rend() &&
          planned->task_plan.value("steps").toList().size() == 2 &&
          planned->task_plan.value("steps").toList().last().toMap()["status"] == "completed",
    "Project plan did not advance");

  // Four errors are enough. The next proposed write must never reach the provider or disk.
  server.sequence.assign(4, {"read_file", {{"path", "missing.txt"}}});
  server.sequence.emplace_back("write_file", json{{"path", "not-run.txt"}, {"content", "not executed"}});
  run();
  const auto& final = server.chat.back();
  check(server.chat.size() == 6 && !final.contains("tools") && !final.contains("tool_choice") &&
    final.at("messages").back().at("role") == "user" && final.dump().find("not-run.txt") == std::string::npos &&
    final.dump().find("missing.txt") != std::string::npos && !QFile::exists(project.filePath("not-run.txt")),
    "Final answer lost evidence, advertised tools or executed the excess request");
  // Deliberately return a call even when no tools were advertised. Auto must
  // not grant an execution capability to a proposal-only turn.
  skill_manager skills(data.path());
  ui.setSkills(&skills);
  server.sequence.clear();
  server.chat.clear();
  server.tool = "write_file";
  server.arguments = {{"path", "proposal.txt"}, {"content", "do not execute"}};
  ui.setDraftPrompt("/plan propose a change");
  ui.submit();
  until([&] { return !ui.running() || !ui.approvalText().isEmpty(); });
  check(server.chat.size() == 1 && server.chat.front().value("tools", json::array()).empty() &&
      ui.status() == "failed" && ui.approvalText().isEmpty() && !QFile::exists(project.filePath("proposal.txt")),
    "Plan-only turn allowed a workspace edit");
  ui.setSkills(nullptr);
}

void pending_workspace_recovery(workspace_catalog original, bool editsOnly = false) {
  QTemporaryDir data, project;
  fixture server;
  const auto folder = QFileInfo(project.path()).canonicalFilePath();
  provider_settings profile{"Ollama", "fixture", QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())};
  auto factory = [&](const QString& root, workspace_catalog catalog) {
    return configured_backend(profile, data.path(), root, catalog, nullptr, nullptr);
  };
  const auto reopen = [&] {
    return std::make_shared<session_manager>(std::make_shared<file_session_store>(data.filePath("sessions")));
  };
  const bool oldScope = original == workspace_catalog::legacy_files || original == workspace_catalog::legacy_commands;
  const auto current = factory(folder, workspace_catalog::current)->identity();
  QString id;
  {
    auto sessions = reopen();
    id = oldScope ? sessions->createWorkspace({}, folder, original == workspace_catalog::legacy_commands)
                  : sessions->createWorkspace({}, folder, workspace_mode::automatic);
    controller first({}, sessions);
    first.setWorkspaceFactory([&](const QString& root, workspace_catalog) { return factory(root, original); });
    check(first.reconnectWorkspace(!oldScope), "Cannot prepare old Host");
    server.tool = "local_time";
    server.arguments = json::object();
    first.setDraftPrompt("clock");
    first.submit();
    until([&] { return !first.approvalText().isEmpty() || !first.running(); });
    check(first.approvalText().contains("local_time"), "Original run did not suspend");
    // Reproduce pre-migration session JSON with a real SQLite continuation.
    if (oldScope || editsOnly) sessions->updateActive([&](auto& row) {
      row.trusted_folder_id.clear();
      if (oldScope) {
        row.permission_mode.reset();
        row.execution_enabled = original == workspace_catalog::legacy_commands;
      }
    });
    check((sessions->active()->host_identity == QString::fromStdString(current)) ==
      (original == workspace_catalog::current), "Wrong original Host");
  }
  auto sessions = reopen();
  if (editsOnly) {
    // Reproduce the previous desktop's durable Auto snapshot in the temporary store.
    const auto file = data.filePath("runs-" + QString::fromStdString(current) + ".sqlite");
    wuwe::agent::runtime::sqlite_agent_run_store store(QFileInfo(file).filesystemFilePath());
    auto run = store.load(sessions->active()->active_run_id.toStdString());
    check(run && run->context.metadata.at(workspace_mode_key) == auto_commands_mode, "Missing policy snapshot");
    run->context.metadata[workspace_mode_key] = "auto";
    check(bool(store.update(run->revision, *run, {.type = "fixture"})), "Cannot prepare old Auto snapshot");
  }
  if (original == workspace_catalog::current && !editsOnly) {
    // The same model and credentials alone cannot recover an approval under a different proxy.
    const auto oldProxy = qgetenv("https_proxy");
    qputenv("https_proxy", "http://127.0.0.1:17991");
    controller changed({}, sessions);
    changed.setWorkspaceFactory(factory);
    check(changed.workspaceConnected(), "Cannot reconnect with a different proxy");
    check(!changed.canSubmit() && !changed.running() && changed.approvalText().isEmpty() && server.chat.size() == 1,
      "A pending task resumed under a different network route");
    check(changed.operationError().contains("proxy"), "Missing proxy recovery guidance");
    if (oldProxy.isNull()) qunsetenv("https_proxy");
    else qputenv("https_proxy", oldProxy);
  }
  controller recovered({}, sessions);
  recovered.setWorkspaceFactory(factory);
  if (oldScope) {
    check(!recovered.workspaceConnected() && recovered.reconnectWorkspace(), "Legacy recovery requires consent");
  } else if (editsOnly) {
    check(!recovered.workspaceConnected() && !recovered.reconnectWorkspace() && recovered.reconnectWorkspace(true),
      "An older Auto preference restored command access without confirmation");
  } else {
    check(recovered.workspaceConnected() && recovered.permissionMode() == "auto",
      "Confirmed Auto project did not reconnect to its pending run");
  }
  until([&] { return !recovered.approvalText().isEmpty() || !recovered.running(); });
  check(recovered.approvalText().contains("local_time") && server.chat.size() == 1 &&
    !recovered.setPermissionMode("auto"), "Pending turn was lost, replayed or upgraded");
  if (editsOnly) {
    server.tool = "run_shell";
    server.arguments = {{"command", "echo old-snapshot"}};
    recovered.decide(true); // Only the pre-existing clock request.
    until([&] { return !recovered.running() || !recovered.approvalText().isEmpty(); });
    check(recovered.approvalText().contains("old-snapshot") && server.chat.size() == 2,
      "Reconnecting upgraded the command rights of an unfinished run");
    recovered.decide(false);
    until([&] { return !recovered.running(); });
  } else if (original == workspace_catalog::current) {
    // After a restart, the resumed run must still use its saved Auto snapshot.
    server.tool = "write_file";
    server.arguments = {{"path", "resumed.txt"}, {"content", "fixture"}};
    recovered.decide(true);
    until([&] { return !recovered.running() || !recovered.approvalText().isEmpty(); });
    check(recovered.status() == "completed" && QFile::exists(project.filePath("resumed.txt")),
      "Resuming lost the original approval policy");
  } else {
    recovered.decide(false);
    until([&] { return !recovered.running(); });
  }
  check(recovered.canSubmit() && recovered.activeSessionId() == id && !recovered.legacyWorkspace() &&
    sessions->active()->permission_mode == (oldScope ? workspace_mode::manual : workspace_mode::automatic),
    "Session did not finish migration");
  server.tool = "run_shell";
  server.arguments = {{"command", "echo pending-fixture"}};
  recovered.setDraftPrompt("request a command");
  recovered.submit();
  until([&] { return !recovered.approvalText().isEmpty() || !recovered.running(); });
  check(sessions->active()->host_identity == QString::fromStdString(current) &&
    server.chat.back().at("tools").dump().find("git_branches") != std::string::npos,
    "Compatibility catalog leaked into a new turn");
  if (oldScope) {
    check(recovered.approvalText().contains("pending-fixture"), "Manual migration granted commands");
    recovered.decide(false);
    until([&] { return !recovered.running(); });
  } else {
    check(recovered.status() == "completed" && recovered.approvalText().isEmpty() &&
      server.chat.back().at("messages").back().dump().find("pending-fixture") != std::string::npos,
      "Confirmed Auto failed to run a command after reconnect");
  }
}

void pending_approval_requires_original_key() {
  QTemporaryDir dir;
  check(dir.isValid(), "credential fixture directory");
  fixture server;
  server.tool = "local_time";
  provider_settings profile{"OpenAICompatible", "beta",
    QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())};
  const auto connectHost = [&] {
    return configured_backend(profile, dir.path(), {}, false, nullptr, nullptr);
  };
  const auto reopen = [&] {
    return std::make_shared<session_manager>(std::make_shared<file_session_store>(dir.filePath("sessions")));
  };
  qputenv("WUWE_RUNTIME_API_KEY", "fixture-account-a");
  QString runId;
  {
    auto sessions = reopen();
    controller first(connectHost(), sessions);
    first.setDraftPrompt("Use the local clock");
    first.submit();
    until([&] { return !first.approvalText().isEmpty() || !first.running(); });
    runId = sessions->active()->active_run_id;
    check(!runId.isEmpty() && !first.approvalText().isEmpty() && server.chat.size() == 1,
      "expected a pending approval");
    check(!sessions->active()->host_identity.contains("fixture-account-a"), "key exposed in session");
  }
  profile.requireKey = false;
  const auto anonymous = connectHost()->identity();
  check(!anonymous.empty() && QString::fromStdString(anonymous) != reopen()->active()->host_identity,
    "anonymous access inherited a keyed run");
  qputenv("WUWE_RUNTIME_API_KEY", "fixture-account-b");
  check(connectHost()->identity() == anonymous, "unused environment key changed the anonymous host");
  profile.requireKey = true;
  {
    auto sessions = reopen();
    controller other(connectHost(), sessions);
    check(!other.running() && !other.canSubmit() && !other.operationError().isEmpty() &&
      sessions->active()->active_run_id == runId, "pending run accepted a different API key");
    other.decide(true);
    check(server.chat.size() == 1, "sent saved turn to another account");
  }
  qputenv("WUWE_RUNTIME_API_KEY", "fixture-account-a");
  controller original(connectHost(), reopen());
  until([&] { return !original.approvalText().isEmpty() || !original.running(); });
  check(!original.approvalText().isEmpty() && server.chat.size() == 1, "original approval not restored");
  original.decide(true);
  until([&] { return !original.running(); });
  check(original.status() == "completed" && server.chat.size() == 2, "original key failed to resume");
  qunsetenv("WUWE_RUNTIME_API_KEY");
}
} // namespace

int main(int argc, char** argv) try {
  QCoreApplication app(argc, argv);
  if (app.arguments().contains("--child")) return child();
  QTemporaryDir dir;
  check(dir.isValid(), "temp");
  fixture server;
  const auto base = "http://127.0.0.1:" + QByteArray::number(server.serverPort());
  qputenv("WUWE_RUNTIME_PROVIDER", "Ollama");
  qputenv("WUWE_RUNTIME_MODEL", "fixture");
  qputenv("WUWE_RUNTIME_BASE_URL", base);
  qputenv("NO_PROXY", "127.0.0.1");
  service_settings settings(dir.path());
  auto sessions = std::make_shared<session_manager>(std::make_shared<file_session_store>(dir.filePath("sessions")));
  controller ui(desktop_backend(dir.path()), sessions);
  auto profile = provider_settings::environment();
  profile.analysisModel = "analysis-fixture";
  int connections = 0;
  ui.setWorkspaceFactory([&](const QString& folder, workspace_catalog catalog) {
    ++connections;
    return configured_backend(profile, dir.path(), folder, catalog, nullptr, nullptr);
  });
  QObject::connect(&settings, &service_settings::knowledgeChanged, &ui, &controller::invalidateServices);
  QObject::connect(&settings, &service_settings::serversChanged, &ui, &controller::invalidateServices);
  check(settings.saveKnowledgeSettings(base, "embed", false, base).isEmpty(), "embedding settings");
  auto import = [&](QString name, const QByteArray& bytes) {
    QFile file(dir.filePath(name));
    check(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size(), "write document");
    file.close();
    bool ok = false;
    const auto signal = QObject::connect(&settings, &service_settings::importFinished, [&](bool result, const QString&) { ok = result; });
    settings.importKnowledge(QUrl::fromLocalFile(file.fileName()));
    until([&] { return !settings.testing(); });
    QObject::disconnect(signal);
    check(ok && settings.hasKnowledge(), "index document");
  };
  import("manual.md", "ORCHID_SOURCE");
  import("manual.pdf", "test pdf");
  check(settings.saveMcpServer({}, {{"id", "web"}, {"type", "http"}, {"url", QString::fromUtf8(base + "/mcp")}}).isEmpty(), "HTTP config");
  check(settings.saveMcpServer({}, {{"id", "local"}, {"type", "stdio"}, {"command", app.applicationFilePath()},
    {"args", QStringList{"--child"}}}).isEmpty(), "stdio config");
  check(settings.setMcpServerEnabled("web", true).isEmpty() && settings.setMcpServerEnabled("local", true).isEmpty(), "enable");
  check(!ui.createSession().isEmpty(), "new chat");
  auto review = [&](std::string name, const json& args) {
    server.tool = name;
    server.arguments = args;
    ui.setDraftPrompt("use a service");
    ui.submit();
    until([&] { return !ui.approvalText().isEmpty() || !ui.running(); });
    check(ui.approvalText().contains(QString::fromStdString(name)), "missing tool approval");
    check(server.chat.back().at("model") == "fixture", "initial request used analysis model");
    check(server.chat.back().at("tools").dump().find(name) != std::string::npos, "missing registered tool");
  };
  auto allow = [&](const char* expected) {
    ui.decide(true);
    until([&] { return !ui.running(); });
    check(ui.status() == "completed", "resume failed");
    check(server.chat.back().at("model") == "analysis-fixture", "tool result did not use analysis model");
    check(server.chat.back().at("messages").back().dump().find(expected) != std::string::npos, expected);
  };
  review("knowledge_search", {{"query", "orchid"}});
  check(ui.approvalText().contains("orchid") && server.embeddings == 2 && server.parsed == 1, "unapproved search");
  allow("ORCHID_SOURCE");
  check(server.chat.back().at("messages").back().dump().find("PARSED_DOCUMENT") != std::string::npos && server.embeddings == 3, "Tika results");
  review("mcp_list_tools", {{"server", "web"}});
  check(server.handshakes == 0, "server launched without approval");
  allow("lookup");
  json args = {{"server", "web"}, {"name", "lookup"}, {"arguments", {{"key", "orchid"}}}};
  review("mcp_call_tool", args);
  check(server.calls == 0 && ui.approvalText().contains("lookup") && ui.approvalText().contains("orchid"), "call preview");
  allow("MCP_REPLY");
  check(server.calls == 1 && server.valid, "unsafe request or duplicate call");
  args["server"] = "local";
  review("mcp_call_tool", args);
  allow("MCP_REPLY");
  args["server"] = "web";
  review("mcp_call_tool", args);
  ui.decide(false);
  until([&] { return !ui.running(); });
  check(server.calls == 1, "denied MCP call executed");
  review("mcp_call_tool", args);
  check(settings.setMcpServerEnabled("web", false).isEmpty(), "disable");
  ui.decide(true);
  until([&] { return !ui.running(); });
  check(server.calls == 1 && server.handshakes == 2, "disabled server reached");
  check(settings.setMcpServerEnabled("web", true).isEmpty(), "reenable");
  check(!ui.createSession().isEmpty(), "combined conversation");
  review("knowledge_search", {{"query", "orchid"}});
  const auto advance = [&](std::string next, json input, const char* expected) {
    server.tool = next;
    server.arguments = std::move(input);
    ui.decide(true);
    until([&] { return !ui.approvalText().isEmpty() || !ui.running(); });
    check(ui.approvalText().contains(QString::fromStdString(next)), "missing next approval");
    check(server.chat.back().at("messages").back().dump().find(expected) != std::string::npos, expected);
  };
  advance("mcp_list_tools", {{"server", "web"}}, "ORCHID_SOURCE");
  advance("mcp_call_tool", args, "lookup");
  check(server.calls == 1, "discovery silently authorized execution");
  allow("MCP_REPLY");
  check(server.calls == 2 && ui.messages().last().toMap().value("content") == "finished", "combined result");
  review("knowledge_search", {{"query", "cancel before invocation"}});
  const auto beforeCancel = server.embeddings;
  ui.cancel();
  until([&] { return !ui.running(); });
  const auto cancelled = ui.messages().last().toMap();
  check(cancelled["state"] == "cancelled" && cancelled["startedAt"].toLongLong() > 0 &&
    cancelled["timestamp"].toLongLong() >= cancelled["startedAt"].toLongLong() &&
    server.embeddings == beforeCancel, "cancel did not drain the terminal event safely");
  check(settings.clearKnowledge().isEmpty() && !settings.hasKnowledge(), "clear index");
  // Use the platform fallback program, not an operator's configured executables.
  qunsetenv("WUWE_RUNTIME_PROGRAMS");
#ifdef _WIN32
  const auto interpreter = QStandardPaths::findExecutable("python.exe");
#else
  const auto interpreter = QStandardPaths::findExecutable("python3");
#endif
  qputenv("WUWE_RUNTIME_PYTHON", interpreter.toLocal8Bit());
  // A new project starts in Manual without pre-approving commands.
  QTemporaryDir project;
  check(project.isValid() && !ui.setPermissionMode("manual") &&
    ui.openWorkspace(QUrl::fromLocalFile(project.path())) && ui.permissionMode() == "manual", "manual default");
  const auto projectId = ui.activeSessionId();
  if (!QStandardPaths::findExecutable("git").isEmpty()) {
    const auto git = project.filePath(".git");
    check(QDir().mkpath(git + "/objects") && QDir().mkpath(git + "/refs/heads"), "branch fixture");
    QFile head(git + "/HEAD"), branch(git + "/refs/heads/review-fixture");
    check(head.open(QIODevice::WriteOnly) && head.write("ref: refs/heads/review-fixture\n") > 0 &&
      branch.open(QIODevice::WriteOnly) && branch.write("0123456789abcdef0123456789abcdef01234567\n") > 0,
      "branch fixture files");
    head.close();
    branch.close();
    server.tool = "git_branches";
    server.arguments = json::object();
    ui.setDraftPrompt("How many local branches?");
    ui.submit();
    until([&] { return !ui.running() || !ui.approvalText().isEmpty(); });
    check(ui.status() == "completed" && ui.approvalText().isEmpty() &&
      server.chat.back().at("messages").back().dump().find("review-fixture") != std::string::npos,
      "Branch result did not reach the model without command approval");
  }
  review("run_shell", {{"command", "echo permission-fixture"}});
  check(ui.approvalText().contains("permission-fixture") && !ui.setPermissionMode("auto") &&
    !ui.setPermissionMode("manual"), "pending command scope changed");
  ui.decide(false);
  until([&] { return !ui.running(); });
  check(ui.activeSessionId() == projectId && !ui.setPermissionMode("unknown"), "invalid mode accepted");
  review("write_file", {{"path", "test.txt"}, {"content", "example"}});
  check(!QFile::exists(project.filePath("test.txt")), "Manual wrote before approval");
  ui.decide(false);
  until([&] { return !ui.running(); });
  check(!QFile::exists(project.filePath("test.txt")), "Denied edit ran");
  const auto oldMessages = ui.messages();
  const auto manualHost = sessions->active()->host_identity;
  const auto manualTools = server.chat.back().at("tools");
  const auto beforeSwitch = connections;
  check(manualTools.dump().find("git_branches") != std::string::npos &&
    manualTools.dump().find("run_shell") != std::string::npos, "Manual is missing workspace tools");
  check(ui.setPermissionMode("auto") && ui.permissionMode() == "auto" && ui.messages() == oldMessages &&
    ui.activeSessionId() == projectId, "Auto changed conversation");
  server.tool = "write_file";
  server.arguments = {{"path", "test.txt"}, {"content", "auto fixture"}};
  ui.setDraftPrompt("create fixture");
  ui.submit();
  until([&] { return !ui.running() || !ui.approvalText().isEmpty(); });
  QFile written(project.filePath("test.txt"));
  check(ui.status() == "completed" && ui.approvalText().isEmpty() &&
    written.open(QIODevice::ReadOnly) && written.readAll() == "auto fixture", "Auto edit did not complete");
  written.close();
  check(connections == beforeSwitch && sessions->active()->host_identity == manualHost &&
    server.chat.back().at("tools") == manualTools &&
    file_session_store(dir.filePath("sessions")).load(projectId)->workspaceMode() == workspace_mode::automatic,
    "Auto changed the Host, tools, or did not persist");
  auto automaticCommand = [&](const char* name, const json& input, const char* expected) {
    const auto before = server.chat.size();
    server.tool = name;
    server.arguments = input;
    ui.setDraftPrompt("run the fixture");
    ui.submit();
    check(!ui.setPermissionMode("manual"), "Changed policy during an automatic command");
    until([&] { return !ui.running() || !ui.approvalText().isEmpty(); });
    const auto& last = server.chat.back().at("messages").back();
    check(ui.status() == "completed" && ui.approvalText().isEmpty() && server.chat.size() == before + 2 &&
      last.at("role") == "tool" && last.dump().find(expected) != std::string::npos &&
      server.chat.back().at("tools") == manualTools, "Auto did not deliver command output to the model");
  };
  automaticCommand("run_shell", {{"command", "echo auto-shell-result"}}, "auto-shell-result");
#ifdef _WIN32
  automaticCommand("run_process", {{"executable", "where.exe"}, {"arguments", {"cmd.exe"}}}, "cmd.exe");
#else
  automaticCommand("run_process", {{"executable", "echo"}, {"arguments", {"auto-process"}}}, "auto-process");
#endif
  if (!interpreter.isEmpty()) {
    automaticCommand("run_python_snippet", {{"code", "print(239 * 11)"}}, "2629");
    automaticCommand("run_python_snippet", {{"code", "import time; time.sleep(5)"}, {"timeout_ms", 100}}, "timed_out");
    const auto timeline = ui.messages();
    check(std::any_of(timeline.begin(), timeline.end(), [](const auto& entry) {
      const auto row = entry.toMap();
      return row["state"] == "failed" && row["content"].toString().contains("timed out after 100 ms");
    }), "Command timeout missing from the timeline");
  }
  const auto beforeMcp = server.handshakes;
  review("mcp_list_tools", {{"server", "web"}});
  check(server.handshakes == beforeMcp, "Auto launched MCP without approval");
  ui.decide(false);
  until([&] { return !ui.running(); });
  check(ui.setPermissionMode("manual"), "Cannot leave Auto");
  review("run_shell", {{"command", "echo back-to-manual"}});
  ui.decide(false);
  until([&] { return !ui.running(); });
  review("create_directory", {{"path", "reviewed"}});
  check(connections == beforeSwitch && sessions->active()->host_identity == manualHost &&
    server.chat.back().at("tools") == manualTools, "Returning to Manual recreated the Host or changed tools");
  ui.decide(false);
  until([&] { return !ui.running(); });
  check(!QFile::exists(project.filePath("reviewed")), "Manual inherited Auto edit permission");
  const auto legacyId = sessions->createWorkspace({}, QFileInfo(project.path()).canonicalFilePath(), false);
  sessions->updateActive([](auto& row) { row.messages.push_back({"user", "old question"}); });
  controller legacy({}, sessions);
  bool unavailable = true;
  legacy.setWorkspaceFactory([&](const QString& folder, workspace_catalog catalog) -> std::shared_ptr<backend> {
    if (unavailable || catalog != workspace_catalog::current) return {};
    return configured_backend(profile, dir.path(), folder, catalog, nullptr, nullptr);
  });
  check(legacy.legacyWorkspace() && !legacy.workspaceConnected() && !legacy.setPermissionMode("auto"),
    "Legacy scope changed without consent");
  legacy.setDraftPrompt("keep this");
  check(!legacy.reconnectWorkspace() && !legacy.canSubmit() && !sessions->active()->permission_mode,
    "Failed reconnect migrated the chat");
  unavailable = false;
  check(legacy.reconnectWorkspace() && !legacy.legacyWorkspace() && legacy.activeSessionId() == legacyId &&
    legacy.draftPrompt() == "keep this" && legacy.permissionMode() == "manual" &&
    legacy.messages().first().toMap()["content"] == "old question", "Legacy in-place switch failed");
  const auto saved = file_session_store(dir.filePath("sessions")).load(legacyId);
  check(saved && saved->permission_mode == workspace_mode::manual, "Manual not persisted");
  server.tool = "run_shell";
  server.arguments = {{"command", "echo migrated-fixture"}};
  legacy.submit();
  until([&] { return !legacy.approvalText().isEmpty() || !legacy.running(); });
  check(legacy.approvalText().contains("migrated-fixture") && server.chat.back().at("tools") == manualTools,
    "Upgraded files-only chat did not receive the full reviewed catalog");
  legacy.decide(false);
  until([&] { return !legacy.running(); });
  // Rebind the production Host without recreating the controller or its sessions.
  qunsetenv("WUWE_RUNTIME_PROVIDER");
  qunsetenv("WUWE_RUNTIME_MODEL");
  qunsetenv("WUWE_RUNTIME_BASE_URL");
  QTemporaryDir liveDir;
  check(liveDir.isValid(), "live profile directory");
  desktop_settings models(liveDir.path());
  controller live({}, std::make_shared<session_manager>(
    std::make_shared<file_session_store>(liveDir.filePath("sessions"))));
  int reloads = 0;
  live.setWorkspaceFactory([&](const QString& folder, workspace_catalog catalog) -> std::shared_ptr<backend> {
    ++reloads;
    if (!models.issue().isEmpty()) return {};
    return configured_backend(models.current(), liveDir.path(), folder, catalog, nullptr, nullptr);
  });
  QObject::connect(&models, &desktop_settings::connectionChanged, &live, &controller::reloadModel);
  live.setDraftPrompt("first draft");
  check(!live.canSubmit() && models.saveModelProfile({}, "A", "Ollama", "alpha", base).isEmpty() &&
    live.canSubmit() && live.draftPrompt() == "first draft", "first save lost draft or requires restart");
  const auto firstProfile = models.selectedModelProfileId();
  fixture secondServer;
  const auto secondBase = QStringLiteral("http://127.0.0.1:%1").arg(secondServer.serverPort());
  check(models.saveConnection({}, "B", {{"provider", "OpenAICompatible"}, {"model", "beta"},
    {"endpoint", secondBase}, {"requireKey", false}}, {}).isEmpty() && reloads == 1, "inactive edit rebound Host");
  const auto secondProfile = models.modelProfiles().last().toMap()["id"].toString();
  server.tool = "local_time";
  server.arguments = json::object();
  live.setImageDirectory(liveDir.filePath("images"));
  const auto png = QByteArray::fromBase64("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+/aZkAAAAASUVORK5CYII=");
  check(live.stageImage(png), "image before approval");
  live.submit();
  until([&] { return !live.approvalText().isEmpty() || !live.running(); });
  check(!live.approvalText().isEmpty() && server.chat.back().at("model") == "alpha", "initial live model");
  check(models.selectModelProfile(secondProfile).isEmpty() && reloads == 1 && live.running(), "switched a suspended run");
  live.decide(true);
  until([&] { return !live.running(); });
  check(server.chat.back().at("model") == "alpha" && reloads == 2 && live.canSubmit() && secondServer.chat.empty(), "run crossed model boundary");
  check(server.chat.back().at("messages")[0].contains("images"), "image lost after approval");
  check(models.selectModelProfile(firstProfile).isEmpty() && live.canSubmit(), "original chat not restored");
  const auto chatId = live.activeSessionId();
  live.setDraftPrompt("continue here");
  models.loadChatModels();
  until([&] { return !models.loadingChatModels(); });
  check(models.selectChatModel(firstProfile, "gamma").isEmpty() && live.canSubmit() &&
    live.activeSessionId() == chatId && live.draftPrompt() == "continue here" && live.operationError().isEmpty(),
    "model switch locked chat or lost draft");
  live.submit();
  until([&] { return !live.running(); });
  const auto& follow = server.chat.back();
  check(follow.at("model") == "gamma" && follow.at("messages").size() == 3 &&
    !follow.at("messages")[0].contains("images") && follow.at("messages")[0].at("content") == "first draft" && follow.at("messages")[1].at("content") == "finished" &&
    follow.at("messages")[2].at("content") == "continue here", "switched model lost context or received tool details");
  check(models.selectChatModel(firstProfile, "alpha").isEmpty() && live.canSubmit(), "switch back locked chat");
  auto reopened = std::make_shared<session_manager>(std::make_shared<file_session_store>(liveDir.filePath("sessions")));
  controller restored(configured_backend(models.current(), liveDir.path(), {}, false, nullptr, nullptr), reopened);
  check(restored.activeSessionId() == chatId && restored.canSubmit(), "reopened chat locked to previous model");
  // The same saved profile is not enough to recover a run created by another model.
  auto pending = std::make_shared<session_manager>(std::make_shared<file_session_store>(liveDir.filePath("pending")));
  pending->updateActive([&](session_record& record) {
    const auto original = reopened->active();
    record.host_identity = original->host_identity;
    record.active_run_id = "pending-gamma";
    record.status = "running";
  });
  controller blocked(configured_backend(models.current(), liveDir.path(), {}, false, nullptr, nullptr), pending);
  check(!blocked.running() && !blocked.canSubmit() &&
    pending->active()->active_run_id == "pending-gamma", "active run moved to a different model");
  live.setDraftPrompt("new provider");
  const auto previousRequests = server.chat.size();
  check(models.selectModelProfile(secondProfile).isEmpty() && live.canSubmit() && live.operationError().isEmpty() &&
    live.draftPrompt() == "new provider" && secondServer.chat.empty(), "profile switch sent history or blocked chat");
  live.submit();
  until([&] { return !live.running(); });
  check(live.status() == "completed" && live.activeSessionId() == chatId && server.chat.size() == previousRequests &&
    secondServer.chat.size() == 1 && secondServer.chat.back().at("model") == "beta", "wrong provider after switch");
  const auto& history = secondServer.chat.back().at("messages");
  check(history.size() == 5 && history[0].at("content") == "first draft" && history[2].at("content") == "continue here" &&
    history[4].at("content") == "new provider", "cross-provider history lost");
  check(!live.createSession().isEmpty() && live.canSubmit(), "new model unavailable");
  live.setDraftPrompt("second draft");
  live.submit();
  until([&] { return !live.running(); });
  check(secondServer.chat.size() == 2 && secondServer.chat.back().at("messages").size() == 1, "new chat leaked old history");
  check(live.stageImage(png) && live.stageImage(png), "Cannot stage multiple images");
  live.setDraftPrompt("describe both");
  live.submit();
  until([&] { return !live.running(); });
  check(secondServer.chat.size() == 3 && live.status() == "completed", "Multimodal request failed");
  const auto& parts = secondServer.chat.back().at("messages").back().at("content");
  check(parts.size() == 3 && parts[0].at("text") == "describe both" && parts[1].at("type") == "image_url" &&
    parts[1].at("image_url").at("url") == "data:image/png;base64," + png.toBase64().toStdString() &&
    parts[1] == parts[2], "OpenAI-compatible request missing images");
  check(models.deleteModelProfile(secondProfile).isEmpty() && !live.canSubmit(), "deleted profile remains active");
  check(server.valid && secondServer.valid, "invalid service traffic");
  live_task_plan();
  project_tool_rounds();
  for (auto catalog : {workspace_catalog::legacy_files, workspace_catalog::legacy_commands,
      workspace_catalog::legacy_auto, workspace_catalog::legacy_system_path,
      workspace_catalog::legacy_developer_path, workspace_catalog::current})
    pending_workspace_recovery(catalog);
  pending_workspace_recovery(workspace_catalog::current, true);
  pending_approval_requires_original_key();
  return 0;
} catch (const std::exception& error) {
  std::fprintf(stderr, "Service flow failed: %s\n", error.what());
  return 1;
}
