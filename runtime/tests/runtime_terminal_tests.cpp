#include "markdown_renderer.hpp"
#include "runtime_controller.hpp"
#include "terminal_launcher.hpp"
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QThread>
#include <iostream>
#include <stdexcept>

using namespace wuwe::runtime;

static void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

static void until(auto predicate, const char* message) {
  QElapsedTimer timer;
  timer.start();
  while (!predicate()) {
    check(timer.elapsed() < 5000, message);
    QCoreApplication::processEvents();
    QThread::msleep(4);
  }
}

static QQuickItem* visible(QQuickItem* root, const QString& name) {
  if (!root || !root->isVisible()) return nullptr;
  if (root->objectName() == name) return root;
  for (auto child : root->childItems())
    if (auto hit = visible(child, name)) return hit;
  return nullptr;
}

#ifdef Q_OS_WIN
// Opt in by hand: opens real, self-closing consoles. Ordinary CTest never launches a shell.
static void probeConsoles(const QTemporaryDir& temp, MarkdownRenderer& renderer) {
  const auto dir = temp.filePath("project & 中文");
  check(QDir().mkpath(dir), "Missing probe directory");
  auto sessions = std::make_shared<session_manager>(std::make_shared<file_session_store>(temp.filePath("probe")));
  sessions->createWorkspace("Console probe", QFileInfo(dir).canonicalFilePath(), workspace_mode::manual);
  sessions->updateActive([](session_record& record) {
    record.messages = {{"assistant", "```powershell\n[IO.File]::WriteAllText((Join-Path $PWD 'ps.txt'),"
      "\"$([Console]::IsInputRedirected) $([Console]::IsOutputRedirected) 中文 & ok\"); exit\n```", 0, "completed"},
      {"assistant", "```cmd\n(echo test)>\"cmd output.txt\" & exit\n```", 0, "completed"}};
  });
  auto host = std::make_shared<unavailable_backend>();
  controller ui(host, sessions);
  ui.setWorkspaceFactory([&](const QString&, workspace_catalog) { return host; });
  check(ui.reconnectWorkspace(), "Probe workspace unavailable");
  TerminalLauncher terminal(ui, renderer);
  for (int i = 0; i < 2; ++i) {
    const auto request = terminal.review(i, 0);
    check(!request.isEmpty() && terminal.confirm().isEmpty(), "Could not open a new console");
    QFile file(dir + (i == 0 ? "/ps.txt" : "/cmd output.txt"));
    until([&] { return file.size() > 0; }, "Shell did not write output in the project");
    check(file.open(QIODevice::ReadOnly), "Could not read shell output");
    check(QString::fromUtf8(file.readAll()).trimmed() == (i == 0 ? "False False 中文 & ok" : "test"),
      "Console I/O redirected or command changed");
  }
}
#endif

int main(int argc, char** argv) try {
  QGuiApplication app(argc, argv);
  QTemporaryDir temp;
  check(temp.isValid(), "Temporary directory unavailable");
  MarkdownRenderer renderer;
#ifdef Q_OS_WIN
  if (argc == 2 && QByteArray(argv[1]) == "--probe-consoles") {
    probeConsoles(temp, renderer);
    return 0;
  }
#endif
  check(argc == 2, "Expected Main.qml path");
  const auto command = [&](const QString& text) {
    return renderer.renderBlocks(text, false).value(0).toMap().value("command").toBool();
  };
  for (const auto text : {"```bash\nfirst\nsecond\n```", "```sh\n\n```", "```bash\nx\n```oops",
           "```bash\nx", "```bash\n$ echo hello\n```", "```sh\nx\tfoo\n```", "```python\nx\n```",
           "```\necho hello\n```", "```console\nfoo\n```", "```shell script\nx\n```"})
    check(!command(text), "Offered to run an invalid or ambiguous snippet");
  for (auto c : {0, 0x1b, 0x200b, 0x202e, 0x2028, 0x2067})
    check(!command("```sh\necho " + QString(QChar(c)) + "x\n```"), "Invisible character in runnable snippet");
  check(!command("```sh\n" + QString(4097, 'a') + "\n```"), "Unbounded command");
#if defined(Q_OS_WIN) || defined(Q_OS_LINUX)
  check(command("~~~ShElL\r\necho one\r\n~~~") && command("```BASH\nx\n````"), "Shell fence not detected");
#ifdef Q_OS_WIN
  const QString language = "powershell";
  const QString code = "Write-Output 'a & b <tag> 中文'";
  check(command("```cmd\nver\n```") && !command("```zsh\nfoo\n```"), "Windows shell mapping");
#else
  const QString language = "bash";
  const QString code = "printf '%s' 'a & b <tag> 中文'";
#endif
  const auto answer = "Example:\n\n```" + language + "\n" + code + "\n```";
  auto sessions = std::make_shared<session_manager>(std::make_shared<file_session_store>(temp.filePath("sessions")));
  const auto ordinary = sessions->activeSessionId();
  const auto populate = [&](session_record& record) {
    record.messages = {{"user", answer}, {"assistant", answer, 0, "failed"}, {"assistant", answer, 0, "completed"}};
  };
  sessions->updateActive(populate);
  const auto folder = temp.filePath("demo & spaces");
  check(QDir().mkpath(folder), "Cannot create project");
  const auto project = sessions->createWorkspace("Example", QFileInfo(folder).canonicalFilePath(), workspace_mode::automatic);
  sessions->updateActive(populate);
  check(sessions->select(ordinary), "Cannot select fixture chat");
  auto host = std::make_shared<unavailable_backend>();
  controller ui(host, sessions);
  ui.setWorkspaceFactory([&](const QString&, workspace_catalog) { return host; });
  int launches = 0;
  bool succeed = true;
  qputenv("WUWE_RUNTIME_API_KEY", "fixture");
  TerminalLauncher terminal(ui, renderer, [&](QProcess& process) {
    ++launches;
    check(process.arguments().last() == code, "Command differs from preview");
    check(process.processEnvironment().contains("PATH") && !process.processEnvironment().contains("WUWE_RUNTIME_API_KEY"),
      "Terminal environment leaked a key or lost PATH");
    check(QDir(process.workingDirectory()) == QDir(ui.workspace().isEmpty() ? QDir::homePath() : ui.workspace()), "Wrong directory");
    return succeed;
  });
  check(!terminal.confirm().isEmpty() && terminal.review(0, 1).isEmpty() && terminal.review(1, 1).isEmpty() &&
    terminal.review(2, 0).isEmpty() && terminal.review(-1, 1).isEmpty(), "Invalid source accepted");
  QQmlApplicationEngine engine;
  auto context = engine.rootContext();
  context->setContextProperty("runtime", &ui);
  context->setContextProperty("terminalLauncher", &terminal);
  context->setContextProperty("markdownRenderer", &renderer);
  context->setContextProperty("extensionPanels", QVariantList{});
  context->setContextProperty("desktopLayoutUrl", QUrl::fromLocalFile(temp.filePath("desktop.ini")));
  engine.load(QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
  check(!engine.rootObjects().isEmpty(), "Main.qml failed");
  auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
  auto find = [&](const QString& name) { return visible(window->contentItem(), name); };
  auto click = [&](const QString& name) {
    auto item = find(name);
    check(item && item->isEnabled() && QMetaObject::invokeMethod(item, "clicked"), "Button inaccessible");
  };
  until([&] { return find("runCodeBlock"); }, "Run button missing");
  check(find("copyCodeBlock") && !visible(find("agentMessage1"), "runCodeBlock"), "Run offered for failed reply");
  click("runCodeBlock");
  until([&] { return find("terminalCommandPreview"); }, "Command review missing");
  check(launches == 0 && find("terminalCommandPreview")->property("text") == code, "Wrong preview or premature execution");
  click("cancelTerminalCommand");
  check(!terminal.confirm().isEmpty() && launches == 0, "Cancel did not revoke launch");
  click("runCodeBlock");
#ifdef Q_OS_LINUX
  if (!find("confirmTerminalCommand")) {
    check(!terminal.confirm().isEmpty() && !launches, "Unavailable shell launched");
    return 0;
  }
#endif
  click("confirmTerminalCommand");
  check(launches == 1 && !terminal.confirm().isEmpty() && launches == 1, "Reused approval");
  click("runCodeBlock");
  check(ui.selectSession(project) && !terminal.confirm().isEmpty() && !find("confirmTerminalCommand") &&
    terminal.review(2, 1).isEmpty(), "Stale or disconnected command accepted");
  check(ui.reconnectWorkspace(true), "Cannot reconnect fixture");
  until([&] { return find("runCodeBlock"); }, "Missing project command");
  click("runCodeBlock");
  check(launches == 1 && find("confirmTerminalCommand"), "Auto mode skipped manual review");
  succeed = false;
  click("confirmTerminalCommand");
  check(launches == 2 && !find("confirmTerminalCommand") && find("cancelTerminalCommand"), "Launch failure not shown");
  click("cancelTerminalCommand");
  check(ui.selectSession(ordinary) && ui.selectSession(project), "Cannot return to the project");
  controller restored(host, std::make_shared<session_manager>(
    std::make_shared<file_session_store>(temp.filePath("sessions"))));
  restored.setWorkspaceFactory([&](const QString&, workspace_catalog) { return host; });
  TerminalLauncher reopened(restored, renderer, [&](QProcess&) { ++launches; return true; });
  check(restored.workspaceConnected() && reopened.review(2, 1).value("code") == code && launches == 2,
    "Restart did not restore the command action or ran a command without confirmation");
  until([&] { return find("runCodeBlock"); }, "Return to project lost terminal button");
  click("runCodeBlock");
  ui.disconnectWorkspace();
  check(!terminal.confirm().isEmpty() && launches == 2 && !find("runCodeBlock"), "Disconnect did not revoke launch");
#endif
  return 0;
} catch (const std::exception& ex) {
  std::cerr << ex.what() << '\n';
  return 1;
}
