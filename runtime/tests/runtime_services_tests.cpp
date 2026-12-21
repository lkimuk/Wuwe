#include "service_settings.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <cstdio>
#include <stdexcept>

using wuwe::runtime::service_settings;

void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

int main(int argc, char** argv) try {
  QCoreApplication app(argc, argv);
  const QByteArray hello = R"({"jsonrpc":"2.0","id":1,"result":{"protocolVersion":"2025-06-18","capabilities":{},"serverInfo":{"name":"fixture","version":"1"}}})";
  if (app.arguments().contains("--fixture")) {
    char line[4096];
    if (!std::fgets(line, sizeof(line), stdin) || !QByteArray(line).contains("initialize") ||
        qEnvironmentVariableIsSet("WUWE_RUNTIME_EMBEDDING_API_KEY") || qgetenv("TEST_MCP_ENV") != "ok") return 1;
    std::puts(hello.constData());
    return 0;
  }
  QTemporaryDir dir;
  check(dir.isValid(), "temporary directory");
  qputenv("WUWE_RUNTIME_EMBEDDING_API_KEY", "synthetic-secret");
  qputenv("TEST_MCP_ENV", "ok");
  qputenv("NO_PROXY", "127.0.0.1");
  QTcpServer server;
  check(server.listen(QHostAddress::LocalHost), "loopback");
  const auto base = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
  int requests = 0;
  bool safe = true;
  QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
    auto* socket = server.nextPendingConnection();
    QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
      const auto request = socket->peek(16384);
      if (!request.contains("\r\n\r\n") || !request.endsWith('}')) return;
      socket->readAll();
      ++requests;
      const bool embed = request.startsWith("POST /v1/embeddings ");
      safe &= !request.toLower().contains("authorization:") &&
        (embed ? request.contains("Wuwe Runtime connection test") :
          request.startsWith("POST /mcp ") && request.contains("initialize") && !request.contains("tools/call"));
      const QByteArray body = embed ? QByteArray(R"({"data":[{"index":0,"embedding":[1,2]}]})") : hello;
      socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
        + QByteArray::number(body.size()) + "\r\n\r\n" + body);
      socket->disconnectFromHost();
    });
  });
  service_settings settings(dir.path());
  check(!settings.saveKnowledgeSettings("https://x:y@example.org", "demo", true, {}).isEmpty(), "URL credentials");
  check(!settings.saveKnowledgeSettings(base, "demo", false, "file:///x").isEmpty(), "Tika scheme");
  check(settings.saveKnowledgeSettings(base + "/v1", "demo", false, base).isEmpty(), "save knowledge");
  QVariantMap stdio{{"id", "local"}, {"type", "stdio"}, {"command", app.applicationFilePath()},
    {"args", QStringList{"--fixture"}}, {"passEnv", QStringList{"TEST_MCP_ENV"}}, {"cwd", dir.path()}};
  check(settings.saveMcpServer({}, stdio).isEmpty(), "stdio save");
  check(!settings.saveMcpServer({}, stdio).isEmpty(), "duplicate name");
  stdio["passEnv"] = QStringList{"KEY=synthetic-secret"};
  check(!settings.saveMcpServer("local", stdio).isEmpty(), "literal secret");
  QVariantMap http{{"id", "web"}, {"type", "http"}, {"url", base + "/mcp"}};
  check(settings.saveMcpServer({}, http).isEmpty(), "http save");
  settings.testMcpServer("web");
  check(!settings.testing() && requests == 0, "disabled server started");
  check(settings.setMcpServerEnabled("web", true).isEmpty() && settings.setMcpServerEnabled("local", true).isEmpty(), "enable");
  service_settings restored(dir.path());
  check(!restored.serversInvalid() && restored.mcpServers().size() == 2 && restored.knowledge() == settings.knowledge(), "reload");
  for (const auto& id : {QString{}, QStringLiteral("web"), QStringLiteral("local")}) {
    QEventLoop wait;
    bool success = false;
    QObject::connect(&restored, id.isEmpty() ? &service_settings::embeddingTested : &service_settings::mcpTested,
      &wait, [&](bool ok, const QString&) { success = ok; wait.quit(); });
    QTimer::singleShot(14000, &wait, &QEventLoop::quit);
    if (id.isEmpty()) restored.testEmbedding();
    else restored.testMcpServer(id);
    if (restored.testing()) wait.exec();
    check(success && !restored.testing(), id.isEmpty() ? "embedding probe" : id == "web" ? "http probe" : "stdio probe");
  }
  check(safe && requests == 2, "unexpected network request");
  http["id"] = "renamed";
  check(restored.saveMcpServer("web", http).isEmpty(), "edit");
  restored.testMcpServer("renamed");
  check(!restored.testing(), "edit retained enablement");
  check(restored.removeMcpServer("renamed").isEmpty() && restored.resetKnowledgeSettings().isEmpty(), "delete/reset");
  service_settings reset(dir.path());
  check(reset.mcpServers().size() == 1 && reset.knowledge().value("tikaUrl").toString().isEmpty(), "reset persisted");
  for (const auto* name : {"knowledge.json", "mcp.json"}) {
    QFile file(dir.filePath(name));
    check(file.open(QIODevice::ReadOnly) && !file.readAll().contains("synthetic-secret"), "credential persisted");
  }
  QFile bad(dir.filePath("mcp.json"));
  check(bad.open(QIODevice::WriteOnly) && bad.write("{broken") == 7, "invalid fixture");
  bad.close();
  service_settings invalid(dir.path());
  check(invalid.serversInvalid() && !invalid.saveMcpServer({}, http).isEmpty() && bad.size() == 7, "corruption overwritten");
  return 0;
} catch (const std::exception& error) {
  qCritical("Service settings test failed: %s", error.what());
  return 1;
}
