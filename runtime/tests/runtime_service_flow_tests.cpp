#include "runtime_controller.hpp"
#include "runtime_desktop.hpp"
#include "runtime_settings.hpp"
#include "service_settings.hpp"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QThread>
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
  ui.setWorkspaceFactory([&](const QString& folder, bool execution) {
    return configured_backend(profile, dir.path(), folder, execution, nullptr, nullptr);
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
  live.setWorkspaceFactory([&](const QString& folder, bool execution) -> std::shared_ptr<backend> {
    ++reloads;
    if (!models.issue().isEmpty()) return {};
    return configured_backend(models.current(), liveDir.path(), folder, execution, nullptr, nullptr);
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
  pending_approval_requires_original_key();
  return 0;
} catch (const std::exception& error) {
  qCritical("Service flow failed: %s", error.what());
  return 1;
}
