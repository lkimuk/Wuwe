#include "runtime_controller.hpp"
#include "runtime_desktop.hpp"
#include "runtime_extension.hpp"
#include <wuwe/agent/skills/skill_registry.hpp>
#include <QDir>
#include <QGuiApplication>
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStandardPaths>
#include <QThreadPool>

int main(int argc, char* argv[]) try {
  QGuiApplication application(argc, argv);
  const auto root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  if (root.isEmpty() || !QDir().mkpath(root))
    return EXIT_FAILURE;
  QLockFile lock(root + "/runtime.lock");
  lock.setStaleLockTime(0);
  if (!lock.tryLock()) {
    qCritical("Cannot lock Runtime data directory. Check for another running instance.");
    return EXIT_FAILURE;
  }
  wuwe::runtime::extension_registry extensions;
  wuwe::agent::skills::skill_registry skills;
  auto backend = wuwe::runtime::desktop_backend(root, {}, false, &extensions, &skills);
  auto store = std::make_shared<wuwe::runtime::file_session_store>(root + "/sessions");
  auto sessions = std::make_shared<wuwe::runtime::session_manager>(std::move(store));
  wuwe::runtime::controller runtime(backend, sessions);
  runtime.setWorkspaceFactory([root, &extensions, &skills](const QString& workspace, bool execution) {
    return wuwe::runtime::desktop_backend(root, workspace, execution, &extensions, &skills);
  });
  QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty(QStringLiteral("runtime"), &runtime);
  engine.rootContext()->setContextProperty(QStringLiteral("extensionPanels"), extensions.panelModels());

  QObject::connect(
    &engine,
    &QQmlApplicationEngine::objectCreationFailed,
    &application,
    [] { QCoreApplication::exit(EXIT_FAILURE); },
    Qt::QueuedConnection);
  engine.loadFromModule("Wuwe.Runtime", "Main");

  const auto result = application.exec();
  QThreadPool::globalInstance()->waitForDone();
  return result;
}
catch (...) {
  qCritical("Runtime could not initialize provider or local storage.");
  return EXIT_FAILURE;
}
