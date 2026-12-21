#include "runtime_settings.hpp"
#include "service_settings.hpp"
#include "runtime_controller.hpp"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QFile>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QEventLoop>
#include <stdexcept>

using namespace wuwe::runtime;

int main(int argc, char** argv) try {
  QGuiApplication app(argc, argv);
  QTemporaryDir dir;
  auto check = [](bool ok, const char* why) { if (!ok) throw std::runtime_error(why); };
  check(dir.isValid(), "temporary directory");
  for (const auto* name : {"WUWE_RUNTIME_PROVIDER", "WUWE_RUNTIME_MODEL", "WUWE_RUNTIME_BASE_URL"})
    qunsetenv(name);
  qputenv("WUWE_RUNTIME_API_KEY", "synthetic-key");
  desktop_settings settings(dir.path());
  check(!settings.managed() && !settings.issue().isEmpty(), "first launch");
  for (auto bad : {"", "http://example.org", "https://user:pass@example.org", "https://host/?key=x",
                   "https://host/#token", "file:///tmp", "http://localhost.example.org"})
    check(!settings.save("OpenAICompatible", "example", bad).isEmpty(), "invalid endpoint accepted");
  check(!settings.save("OpenAI", "m", "https://other.example").isEmpty(), "fixed endpoint overridden");
  check(settings.save("OpenAICompatible", "example", "http://127.0.0.1:18080").isEmpty() &&
    settings.current().provider == "OpenAICompatible" && settings.issue().isEmpty(), "first profile not applied");
  QFile file(dir.filePath("provider.json"));
  check(file.open(QIODevice::ReadOnly) && !file.readAll().contains("synthetic-key"), "key in profile");
  file.close();
  qunsetenv("WUWE_RUNTIME_API_KEY");
  qputenv("OPENAI_API_KEY", "wrong-provider");
  desktop_settings missing(dir.path());
  check(missing.issue().contains("WUWE_RUNTIME_API_KEY"), "wrong key fallback");
  qputenv("WUWE_RUNTIME_BASE_URL", "https://new.example");
  desktop_settings partial(dir.path());
  check(partial.managed() && !partial.issue().isEmpty() && !partial.save("Ollama", "x", {}).isEmpty(),
    "environment mixed with disk");
  qunsetenv("WUWE_RUNTIME_BASE_URL");
  check(file.open(QIODevice::WriteOnly) && file.write("{broken") == 7, "corrupt fixture");
  file.close();
  desktop_settings repair(dir.path());
  check(!repair.issue().isEmpty(), "corrupt settings accepted");
  auto sessions = std::make_shared<session_manager>(std::make_shared<file_session_store>(dir.filePath("sessions")));
  controller ui({}, sessions);
  service_settings services(dir.path());
  QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty("serviceSettings", &services);
  engine.rootContext()->setContextProperty("runtime", &ui);
  engine.rootContext()->setContextProperty("extensionPanels", QVariantList{});
  engine.rootContext()->setContextProperty("desktopLayoutUrl", QUrl::fromLocalFile(dir.filePath("desktop.ini")));
  engine.rootContext()->setContextProperty("desktopSettings", &repair);
  engine.load(QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
  check(!engine.rootObjects().isEmpty(), "settings shell");
  auto control = [&](const char* name) {
    auto* item = engine.rootObjects().first()->findChild<QObject*>(name);
    check(item != nullptr, "settings control missing");
    return item;
  };
  check(control("windowTitleBar")->property("height").toInt() == 32 &&
    control("appMenuBar")->property("count").toInt() == 2 &&
    control("titleDragArea")->property("width").toInt() > 0, "missing window chrome");
  auto* menu = control("fileMenu");
  check(QMetaObject::invokeMethod(menu, "open") && menu->property("visible").toBool(), "file menu unavailable");
  QMetaObject::invokeMethod(menu, "close");
  QCoreApplication::processEvents();
  check(control("preferencesMenu")->property("count").toInt() == 4 &&
    control("themeMenu")->property("count").toInt() == 3 &&
    control("languageMenu")->property("count").toInt() == 3, "incomplete preferences hierarchy");
  auto* window = engine.rootObjects().first();
  const auto oldTheme = window->property("themeMode");
  const auto oldLanguage = window->property("languageMode");
  for (auto* name : {"lightTheme", "darkTheme", "systemTheme", "englishLanguage", "chineseLanguage", "systemLanguage"}) {
    auto* action = control(name);
    check(QMetaObject::invokeMethod(action, "trigger") && action->property("checked").toBool(),
      "preference selection not checked");
  }
  check(window->property("themeMode") == "system" && window->property("languageMode") == "system",
    "system preference not applied");
  window->setProperty("themeMode", oldTheme);
  window->setProperty("languageMode", oldLanguage);
  auto* preferences = control("preferencesDialog");
  check(QMetaObject::invokeMethod(control("preferencesAction"), "trigger") &&
    preferences->property("visible").toBool(), "File preferences action");
  QMetaObject::invokeMethod(preferences, "close");
  QCoreApplication::processEvents();
  auto* composer = control("agentComposer");
  check(composer->property("height").toInt() == 130 && !control("sendMessage")->property("enabled").toBool(),
    "first-run composer");
  const auto width = composer->property("width").toInt();
  QMetaObject::invokeMethod(control("toggleHistory"), "clicked");
  QCoreApplication::processEvents();
  check(composer->property("width").toInt() != width, "sidebar did not resize conversation");
  QMetaObject::invokeMethod(control("toggleHistory"), "clicked");
  check(QMetaObject::invokeMethod(control("modelSelector"), "clicked"), "open model settings");
  QCoreApplication::processEvents();
  check(preferences->property("width").toInt() >= 780 && control("settingsNavigation") &&
    control("modelProfilesList")->property("count").toInt() == 0, "missing model settings page");
  auto* nav = control("settingsNavigation");
  check(nav->property("count").toInt() == 4, "settings categories");
  nav->setProperty("currentIndex", 1);
  QCoreApplication::processEvents();
  check(control("embeddingModel")->property("visible").toBool(), "knowledge page");
  check(control("importKnowledge")->property("enabled").toBool() &&
    !control("clearKnowledge")->property("visible").toBool(), "initial import state");
  control("embeddingModel")->setProperty("text", "test-embedding");
  check(!control("importKnowledge")->property("enabled").toBool(), "unsaved import allowed");
  QMetaObject::invokeMethod(control("saveKnowledge"), "clicked");
  check(services.knowledge().value("model") == "test-embedding", "knowledge form save");
  nav->setProperty("currentIndex", 2);
  QCoreApplication::processEvents();
  check(control("addMcpServer")->property("visible").toBool(), "MCP page");
  QMetaObject::invokeMethod(control("addMcpServer"), "clicked");
  control("mcpName")->setProperty("text", "test");
  control("mcpCommand")->setProperty("text", "not-a-real-program");
  QMetaObject::invokeMethod(control("saveMcpServer"), "clicked");
  QCoreApplication::processEvents();
  check(services.mcpServers().size() == 1 && !services.mcpServers()[0].toMap()["enabled"].toBool(), "MCP form save");
  nav->setProperty("currentIndex", 0);
  check(QMetaObject::invokeMethod(control("newModelButton"), "clicked"), "new model");
  QCoreApplication::processEvents();
  control("modelProfileName")->setProperty("text", "Loopback");
  check(control("providerPicker")->property("currentText") == "Ollama", "initial provider");
  control("modelName")->setProperty("text", "test-model");
  check(QMetaObject::invokeMethod(control("saveSettings"), "clicked") && repair.issue().isEmpty() &&
    window->property("configured").toBool() && window->property("modelLabel") == "test-model", "saved model not shown immediately");
  desktop_settings reopened(dir.path());
  check(reopened.issue().isEmpty() && reopened.model() == "test-model" && reopened.provider() == "Ollama",
    "profile did not survive restart");
  check(reopened.modelProfiles().size() == 1 && !reopened.selectedModelProfileId().isEmpty(), "missing selected profile");
  const auto first = reopened.selectedModelProfileId();
  check(!reopened.saveModelProfile({}, "loopback", "Ollama", "x", {}).isEmpty(), "duplicate name");
  check(reopened.saveModelProfile({}, "Local", "Ollama", "second", {}).isEmpty() && reopened.model() == "test-model",
    "unselected profile changed active Host");
  const auto second = reopened.modelProfiles().last().toMap()["id"].toString();
  check(reopened.selectModelProfile(second).isEmpty() && reopened.model() == "second", "selection");
  check(reopened.saveModelProfile(second, "Renamed", "Ollama", "updated", {}).isEmpty(), "edit");
  desktop_settings selected(dir.path());
  check(selected.model() == "updated" && selected.modelProfiles().size() == 2, "selected profile persisted");
  check(selected.deleteModelProfile(second).isEmpty() && selected.model().isEmpty() && !selected.issue().isEmpty(), "delete");
  desktop_settings deleted(dir.path());
  check(deleted.selectedModelProfileId().isEmpty() && deleted.model().isEmpty() &&
    deleted.selectModelProfile(first).isEmpty(), "implicit fallback after delete");
  check(file.open(QIODevice::WriteOnly), "legacy file");
  file.write(R"({"version":1,"provider":"Ollama","model":"legacy","endpoint":""})");
  file.close();
  desktop_settings legacy(dir.path());
  check(legacy.model() == "legacy" && legacy.modelProfiles().size() == 1 &&
    legacy.saveModelProfile({}, "Extra", "Ollama", "extra", {}).isEmpty(), "legacy import");
  desktop_settings upgraded(dir.path());
  check(upgraded.model() == "legacy" && upgraded.modelProfiles().size() == 2, "legacy migration");
  QTcpServer server;
  check(server.listen(QHostAddress::LocalHost), "loopback server");
  qputenv("NO_PROXY", "127.0.0.1");
  const auto endpoint = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
  check(upgraded.saveModelProfile({}, "Discovery", "Ollama", "local", endpoint).isEmpty(), "test profile");
  bool safeRequest = false;
  QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
    auto* socket = server.nextPendingConnection();
    QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
      const auto request = socket->peek(8192);
      if (!request.contains("\r\n\r\n")) return;
      socket->readAll();
      safeRequest = request.startsWith("GET /api/tags ") && !request.toLower().contains("authorization:");
      const QByteArray data = R"({"models":[{"name":"local"}]})";
      socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
        + QByteArray::number(data.size()) + "\r\n\r\n" + data);
      socket->disconnectFromHost();
    });
  });
  bool success = false;
  QEventLoop wait;
  QObject::connect(&upgraded, &desktop_settings::connectionTested, &wait, [&](bool ok, const QString&) {
    success = ok;
    wait.quit();
  });
  QTimer::singleShot(12000, &wait, &QEventLoop::quit);
  upgraded.testConnection(upgraded.modelProfiles().last().toMap()["id"].toString());
  wait.exec();
  check(safeRequest && success && !upgraded.testing(), "explicit connection test failed");
  return 0;
} catch (const std::exception& error) {
  qCritical("Settings test failed: %s", error.what());
  return 1;
}
