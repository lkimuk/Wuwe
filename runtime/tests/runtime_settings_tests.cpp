#include "runtime_settings.hpp"
#include "runtime_controller.hpp"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QFile>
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
    settings.restartRequired() && settings.current().provider.isEmpty(), "save mutated active profile");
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
  QQmlApplicationEngine engine;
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
  check(control("providerPicker")->property("currentText") == "Ollama", "initial provider");
  control("modelName")->setProperty("text", "test-model");
  check(QMetaObject::invokeMethod(control("saveSettings"), "clicked") && repair.restartRequired(), "save settings");
  desktop_settings reopened(dir.path());
  check(reopened.issue().isEmpty() && reopened.model() == "test-model" && reopened.provider() == "Ollama",
    "profile did not survive restart");
  return 0;
} catch (const std::exception& error) {
  qCritical("Settings test failed: %s", error.what());
  return 1;
}
