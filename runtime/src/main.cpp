#include "runtime_controller.hpp"
#include "runtime_skills.hpp"
#include "window_chrome.hpp"
#include "markdown_renderer.hpp"
#include "terminal_launcher.hpp"
#include "runtime_settings.hpp"
#include "service_settings.hpp"
#include "runtime_desktop.hpp"
#include "runtime_extension.hpp"
#include <wuwe/agent/skills/skill_registry.hpp>
#include <QCommandLineParser>
#include <QDir>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QQuickStyle>
#include <QTranslator>
#include <QLocale>
#include <cstdio>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif
#include <QGuiApplication>
#include <QIcon>
#include "image_attachments.hpp"
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStandardPaths>
#include <QThreadPool>

namespace {
constexpr char productName[] = "Wuwe Desktop";

int printVersion() {
  std::printf("%s %s\n", productName, WUWE_RUNTIME_VERSION);
  return EXIT_SUCCESS;
}

int startupError(const char* message) {
  qCritical("%s", message);
#ifdef Q_OS_WIN
  if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
    MessageBoxA(nullptr, message, productName, MB_OK | MB_ICONERROR);
#endif
  return EXIT_FAILURE;
}
} // namespace

int main(int argc, char* argv[]) try {
  if (argc == 2 && QByteArray(argv[1]) == "--version") return printVersion();
#ifdef Q_OS_WIN
  // Qt Quick reads this process-wide setting when creating the scene graph.
  // Respect explicit overrides and keep the policy out of the consumer library.
  if (qEnvironmentVariableIsEmpty("QSG_DISTANCEFIELD_ANTIALIASING"))
    qputenv("QSG_DISTANCEFIELD_ANTIALIASING", "gray");
#endif
  QQuickStyle::setStyle("Basic");
  QGuiApplication application(argc, argv);
  application.setApplicationDisplayName(QString::fromLatin1(productName));
  application.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/Wuwe/Runtime/qml/icons/flow.svg")));
  QTranslator translation;
  const bool hasChinese = translation.load(":/i18n/runtime_zh_CN.qm");
  QCoreApplication::setApplicationVersion(QStringLiteral(WUWE_RUNTIME_VERSION));
  QCommandLineParser parser;
  parser.setApplicationDescription(application.applicationDisplayName());
  parser.addHelpOption();
  parser.addOption({"version", "Print the application version and exit."});
  parser.addOption({"smoke-test", "Check embedded QML and temporary storage without contacting a provider."});
  parser.process(application);
  if (parser.isSet("version")) return printVersion();
  const bool smoke = parser.isSet("smoke-test");
  std::unique_ptr<QTemporaryDir> temp;
  if (smoke) {
    temp = std::make_unique<QTemporaryDir>();
    if (!temp->isValid()) return EXIT_FAILURE;
    qputenv("WUWE_RUNTIME_PROVIDER", "Ollama");
    qputenv("WUWE_RUNTIME_MODEL", "offline-check");
    qunsetenv("WUWE_RUNTIME_BASE_URL");
  }
  const auto root = smoke ? temp->path() : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  if (root.isEmpty() || !QDir().mkpath(root))
    return startupError("Cannot create the Wuwe Desktop data directory. Check folder permissions.");
  QLockFile lock(root + "/runtime.lock");
  lock.setStaleLockTime(0);
  if (!lock.tryLock()) {
    return startupError("Cannot lock the Wuwe Desktop data directory. Check for another running instance.");
  }
  wuwe::runtime::extension_registry extensions;
  wuwe::agent::skills::skill_registry skills;
  wuwe::runtime::desktop_settings settings(root);
  auto connectHost = [&](const QString& workspace, wuwe::runtime::workspace_catalog catalog) -> std::shared_ptr<wuwe::runtime::backend> {
    if (!settings.issue().isEmpty()) return {};
    return wuwe::runtime::configured_backend(settings.current(), root, workspace, catalog, &extensions, &skills);
  };
  auto store = std::make_shared<wuwe::runtime::file_session_store>(root + "/sessions");
  auto sessions = std::make_shared<wuwe::runtime::session_manager>(std::move(store));
  auto initial = connectHost({}, wuwe::runtime::workspace_catalog::current);
  wuwe::runtime::skill_manager skillManager(root, &skills, [&settings] {
    return wuwe::runtime::preview_client(settings.current());
  });
  wuwe::runtime::controller runtime(std::move(initial), sessions);
  runtime.setSkills(&skillManager);
  runtime.setImageDirectory(root + "/images");
  ImageAttachments attachments(runtime);
  runtime.setPromptSuggestionsEnabled(settings.promptSuggestionsEnabled());
  QObject::connect(&settings, &wuwe::runtime::desktop_settings::promptSuggestionsEnabledChanged,
    &runtime, &wuwe::runtime::controller::setPromptSuggestionsEnabled);
  QObject::connect(&settings, &wuwe::runtime::desktop_settings::connectionChanged,
    &runtime, &wuwe::runtime::controller::reloadModel);
  if (!smoke) {
    QObject::connect(&settings, &wuwe::runtime::desktop_settings::modelWindowChanged, &runtime, [&] {
      runtime.updateModelWindow(settings.current().contextKey(), settings.modelWindow());
    });
    QObject::connect(&settings, &wuwe::runtime::desktop_settings::connectionChanged,
      &settings, &wuwe::runtime::desktop_settings::detectModelWindow);
    settings.detectModelWindow();
  }
  wuwe::runtime::service_settings services(root);
  QObject::connect(&services, &wuwe::runtime::service_settings::serversChanged,
    &runtime, &wuwe::runtime::controller::invalidateServices);
  QObject::connect(&services, &wuwe::runtime::service_settings::knowledgeChanged,
    &runtime, &wuwe::runtime::controller::invalidateServices);
  WindowChrome chrome;
  MarkdownRenderer markdown;
  TerminalLauncher terminal(runtime, markdown);
  QQmlApplicationEngine engine;
  auto applyLanguage = [&] {
    application.removeTranslator(&translation);
    if (hasChinese && QLocale(engine.uiLanguage()).language() == QLocale::Chinese)
      application.installTranslator(&translation);
    settings.refreshIssue();
    engine.retranslate();
  };
  QObject::connect(&engine, &QQmlEngine::uiLanguageChanged, &engine, applyLanguage);
  applyLanguage();
  engine.rootContext()->setContextProperty(QStringLiteral("desktopLayoutUrl"),
    QUrl::fromLocalFile(QDir(root).filePath("desktop.ini")));
  engine.rootContext()->setContextProperty(QStringLiteral("windowChrome"), &chrome);
  engine.rootContext()->setContextProperty(QStringLiteral("markdownRenderer"), &markdown);
  engine.rootContext()->setContextProperty(QStringLiteral("terminalLauncher"), &terminal);
  engine.rootContext()->setContextProperty(QStringLiteral("serviceSettings"), &services);
  engine.rootContext()->setContextProperty(QStringLiteral("desktopSettings"), &settings);
  engine.rootContext()->setContextProperty(QStringLiteral("runtime"), &runtime);
  engine.rootContext()->setContextProperty(QStringLiteral("desktopSkills"), &skillManager);
  engine.rootContext()->setContextProperty(QStringLiteral("imageAttachments"), &attachments);
  engine.rootContext()->setContextProperty(QStringLiteral("extensionPanels"), extensions.panelModels());

  QObject::connect(
    &engine,
    &QQmlApplicationEngine::objectCreationFailed,
    &application,
    [] { QCoreApplication::exit(EXIT_FAILURE); },
    Qt::QueuedConnection);
  engine.loadFromModule("Wuwe.Runtime", "Main");
  // The desktop has applied its saved language before we report connection errors.
  runtime.setWorkspaceFactory(connectHost);

  if (engine.rootObjects().isEmpty()) return startupError("Cannot load the desktop. Extract the complete package again.");
  if (smoke) {
    if (!runtime.canSubmit() || !engine.rootObjects().first()->findChild<QObject*>("providerSettings") ||
        QDir(root).entryList({"runs-*.sqlite"}, QDir::Files).isEmpty()) return EXIT_FAILURE;
    QTimer::singleShot(200, &application, &QCoreApplication::quit);
  }
  const auto result = application.exec();
  QThreadPool::globalInstance()->waitForDone();
  return result;
}
catch (...) {
  return startupError("Wuwe Desktop could not initialize provider or local storage. Check settings and data access.");
}
