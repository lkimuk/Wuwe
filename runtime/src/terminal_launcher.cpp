#include "terminal_launcher.hpp"
#include "markdown_renderer.hpp"
#include "runtime_controller.hpp"
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <utility>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace {
// Resolve only known interpreters, never a program named by a Markdown tag
// or an executable found in the current project.
QString interpreter(const QString& language) {
#ifdef Q_OS_WIN
  const auto system = QDir::fromNativeSeparators(qEnvironmentVariable("SystemRoot")) + "/System32/";
  const auto programs = QDir::fromNativeSeparators(qEnvironmentVariable("ProgramFiles"));
  if (language == "powershell" || language == "ps1") return system + "WindowsPowerShell/v1.0/powershell.exe";
  if (language == "pwsh") return programs + "/PowerShell/7/pwsh.exe";
  if (language == "cmd" || language == "bat" || language == "batch") return system + "cmd.exe";
  if (language == "bash" || language == "sh") return programs + "/Git/bin/" + language + ".exe";
#elif defined(Q_OS_LINUX)
  if (language == "bash" || language == "sh" || language == "zsh") return "/bin/" + language;
  if (language == "pwsh" || language == "powershell" || language == "ps1") return "/usr/bin/pwsh";
#else
  Q_UNUSED(language);
#endif
  return {};
}

QProcessEnvironment terminalEnvironment() {
  const auto system = QProcessEnvironment::systemEnvironment();
  QProcessEnvironment env;
  // Keep the user's CLI search path, but don't forward provider keys, startup
  // hooks (e.g. BASH_ENV) or the rest of the desktop's private environment.
  for (const auto key : {"PATH", "HOME", "USER", "LANG", "LC_CTYPE", "TMPDIR", "DISPLAY", "WAYLAND_DISPLAY",
         "XDG_RUNTIME_DIR", "XAUTHORITY", "DBUS_SESSION_BUS_ADDRESS", "SystemRoot", "WINDIR", "TEMP", "TMP",
         "USERPROFILE", "USERNAME", "APPDATA", "LOCALAPPDATA", "ProgramFiles", "ProgramFiles(x86)",
         "ProgramData", "PATHEXT", "ComSpec", "HOMEDRIVE", "HOMEPATH"}) {
    if (system.contains(key)) env.insert(key, system.value(key));
  }
#ifdef Q_OS_WIN
  env.insert("NoDefaultCurrentDirectoryInExePath", "1");
#endif
  return env;
}

void configure(QProcess& process, const QVariantMap& review) {
  const auto shell = review.value("shell").toString();
  const auto code = review.value("code").toString();
  process.setWorkingDirectory(review.value("directory").toString());
  process.setProcessEnvironment(terminalEnvironment());
  QStringList args;
  const auto name = QFileInfo(shell).completeBaseName().toLower();
  if (name == "powershell" || name == "pwsh") {
    args = {"-NoLogo", "-NoProfile", "-NoExit", "-Command", code};
  } else if (name == "cmd") {
#ifdef Q_OS_WIN
    // cmd.exe uses its own quoting, not the Windows C runtime argv rules.
    process.setNativeArguments("/D /V:OFF /S /K \"" + code + "\"");
#endif
  } else {
    // Pass the reviewed command as data, not part of the wrapper script.
    // Keep the console open for inspection and further input after it exits.
    args = {"-c", R"("$0" -c "$1"; exec "$0" -i)", shell, code};
  }
#ifdef Q_OS_WIN
  process.setProgram(shell);
  process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* options) {
    options->flags &= ~(CREATE_NO_WINDOW | DETACHED_PROCESS);
    options->flags |= CREATE_NEW_CONSOLE;
    options->inheritHandles = false;
    options->startupInfo->dwFlags &= ~(STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW);
  });
#else
  process.setProgram(review.value("terminal").toString());
  args = QStringList{"-e", shell} + args;
#endif
  process.setArguments(args);
}
} // namespace

TerminalLauncher::TerminalLauncher(wuwe::runtime::controller& runtime, MarkdownRenderer& renderer, Starter starter)
    : runtime_(runtime), renderer_(renderer), starter_(std::move(starter)) {
  connect(&runtime_, &wuwe::runtime::controller::activeSessionChanged, this, &TerminalLauncher::cancel);
  connect(&runtime_, &wuwe::runtime::controller::messagesChanged, this, &TerminalLauncher::cancel);
  connect(&runtime_, &wuwe::runtime::controller::statusChanged, this, [this] {
    if (!runtime_.workspaceConnected() || runtime_.running()) cancel();
  });
}

bool TerminalLauncher::isCommand(const QString& language, const QString& code) {
  if (code.size() > 4096 || code.trimmed().isEmpty() || interpreter(language).isEmpty()) return false;
  // Don't present invisible controls, bidi overrides, prompts or pasted transcripts as commands.
  static const QRegularExpression unsafe(R"([\p{Cc}\p{Cf}\p{Zl}\p{Zp}]|^\s*(?:\$ |#|>>>|PS [^>]*>|[A-Za-z]:\\[^>]*>))");
  return code.isValidUtf16() && !code.contains(unsafe);
}

QVariantMap TerminalLauncher::resolve(int row, int block) const {
  if (runtime_.running() || !runtime_.workspaceConnected() || runtime_.legacyWorkspace() ||
      !runtime_.workspaceFolderMatches()) return {};
  const auto message = runtime_.messages().value(row).toMap();
  if (message.value("role") != "assistant" || message.value("state") != "completed" ||
      message.value("streaming").toBool()) return {};
  const auto snippet = renderer_.renderBlocks(message.value("content").toString(), true).value(block).toMap();
  if (!snippet.value("command").toBool()) return {};
  const auto shell = interpreter(snippet.value("language").toString());
  const auto directory = runtime_.workspace().isEmpty() ? QFileInfo(QDir::homePath()).canonicalFilePath() : runtime_.workspace();
  const QFileInfo folder(directory);
  if (!folder.isDir() || !folder.isAbsolute() || folder.canonicalFilePath() != directory) return {};
  QVariantMap result{{"session", runtime_.activeSessionId()}, {"row", row}, {"block", block},
    {"directory", QDir::toNativeSeparators(directory)}, {"shell", QDir::toNativeSeparators(shell)},
    {"code", snippet.value("code")}};
  if (!QFileInfo(shell).isExecutable()) result.insert("error", tr("Shell not found. Install it or copy the command."));
#ifdef Q_OS_LINUX
  const QString terminal = QFileInfo::exists("/usr/bin/x-terminal-emulator")
    ? "/usr/bin/x-terminal-emulator" : "/usr/bin/xterm";
  result.insert("terminal", terminal);
  if (!QFileInfo(terminal).isExecutable()) result.insert("error", tr("No supported terminal found. Copy the command instead."));
#endif
  return result;
}

QVariantMap TerminalLauncher::review(int row, int block) {
  pending_ = resolve(row, block);
  return pending_;
}

QString TerminalLauncher::confirm() {
  // A click authorizes this one immutable snapshot, not the next turn or another chat.
  const auto request = std::exchange(pending_, QVariantMap{});
  if (request.isEmpty() || request.contains("error") ||
      request != resolve(request.value("row").toInt(), request.value("block").toInt()))
    return tr("The message, shell or working folder changed. Review the command again.");
  QProcess process;
  configure(process, request);
  if (starter_ ? starter_(process) : process.startDetached()) return {};
  return tr("Could not open the terminal. Check the shell and working folder.");
}

void TerminalLauncher::cancel() {
  pending_.clear();
}
