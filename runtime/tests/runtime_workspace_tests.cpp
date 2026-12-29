#include "runtime_workspace.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QStandardPaths>
#include <iostream>
#include <future>

using namespace wuwe;
using namespace wuwe::runtime;
using json = nlohmann::json;
namespace fs = std::filesystem;

static void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

static json invoke(composite_tool_provider& tools, std::string name, const json& args) {
  auto result = tools.invoke(name, args.dump());
  if (!result.succeeded()) throw std::runtime_error(name + ": " + result.content);
  return json::parse(result.content);
}

int main(int argc, char** argv) try {
  QCoreApplication app(argc,argv);
  QTemporaryDir temp;
  check(temp.isValid(), "temporary directory");
  const auto root = temp.filePath("sample project");
  const auto data = temp.filePath("data");
  check(QDir().mkpath(root) && QDir().mkpath(data), "fixture folders");
  composite_tool_provider files;
  const auto scope = register_workspace(files,data,root,workspace_catalog::legacy_files);
  check(files.descriptors().size() == 8 && files.validate_contract().empty(), "file catalog");
  for (const auto& d : files.descriptors()) {
    const bool write = d.name == "write_file" || d.name == "replace_text" || d.name == "create_directory";
    check((d.approval == agent::tools::tool_approval_mode::always) == write, "file approval policy");
  }
  check(!files.invoke("run_shell", "{}").succeeded(), "execution unexpectedly exposed");
  bool denied = false;
  try { register_workspace(files,data,temp.path(),workspace_catalog::legacy_files); } catch (const std::invalid_argument&) { denied=true; }
  check(denied,"host data overlap");
  invoke(files,"create_directory",{{"path","docs"}});
  const json create = {{"path","docs/a.txt"},{"content","alpha beta"}};
  invoke(files,"write_file",create);
  check(!files.invoke("write_file",create.dump()).succeeded(),"silent overwrite");
  auto read = invoke(files,"read_file",{{"path","docs/a.txt"}});
  check(read.at("content") == "alpha beta" && read.at("path") == "docs/a.txt", "read or relative path");
  auto info = invoke(files,"file_info",{{"path","docs/a.txt"},{"include_revision",true}});
  check(info.at("revision") == read.at("revision"), "file revision");
  json edit = {{"path","docs/a.txt"},{"old_text","alpha"},{"new_text","gamma"},{"expected_revision",read.at("revision")}};
  invoke(files,"replace_text",edit);
  edit["old_text"]="gamma";
  check(!files.invoke("replace_text",edit.dump()).succeeded(), "stale revision");
  check(invoke(files,"search_text",{{"path","docs"},{"query","gamma"}}).at("matches").size()==1,"text search");
  check(invoke(files,"glob_files",{{"path","docs"},{"pattern","*.txt"}}).at("entries").size()==1,"glob");
  check(invoke(files,"list_directory",{{"path","."}}).at("entries").size()==1,"list");
  for (auto path : {std::string("../outside"), temp.filePath("outside").toStdString(), std::string("docs/a.txt:stream"), std::string("docs/../../outside")}) {
    check(!files.invoke("write_file",json({{"path",path},{"content","bad"}}).dump()).succeeded(),"path escape");
  }
  check(!QFile::exists(temp.filePath("outside")), "outside modified");
  auto file = QFileInfo(root+"/docs/a.txt").filesystemFilePath();
  auto alias = QFileInfo(temp.filePath("alias")).filesystemFilePath();
  fs::create_hard_link(file,alias);
  check(!files.invoke("read_file", R"({"path":"docs/a.txt"})").succeeded(), "hard link read");
  check(!files.invoke("search_text",R"({"path":"docs","query":"gamma"})").succeeded(), "hard link search");
  fs::remove(alias);
  std::error_code error;
  fs::create_directory_symlink(QFileInfo(data).filesystemFilePath(), QFileInfo(root+"/link").filesystemFilePath(),error);
  if (!error) check(!files.invoke("write_file", R"({"path":"link/test","content":"fail"})").succeeded(),"symlink write");
  else std::cout << "Symlink creation unavailable: " << error.message() << '\n';

  qunsetenv("WUWE_RUNTIME_PROGRAMS");
  qunsetenv("WUWE_RUNTIME_MAX_COMMAND_SECONDS");
  auto python = QStandardPaths::findExecutable("python3");
#ifdef _WIN32
  python = QStandardPaths::findExecutable("python.exe");
#endif
  if (python.isEmpty()) {
    std::cerr << "Python 3 needed for the execution tests\n";
    return 77;
  }
  qputenv("WUWE_RUNTIME_PYTHON",python.toLocal8Bit());
  qputenv("WUWE_RUNTIME_API_KEY","test-marker");
  composite_tool_provider tools;
  const auto legacyScope = register_workspace(tools,data,root,workspace_catalog::legacy_commands);
  check(legacyScope != scope, "execution policy shares identity");
  composite_tool_provider current, historical;
  const auto fullScope = register_workspace(current, data, root);
  // Keep the wall-clock check out of the fast suite; exercise the real default without timeout_ms.
  if (app.arguments().contains("--long-command")) {
    const auto result = invoke(current, "run_python_snippet", {{"code", "import time; time.sleep(16); print('finished')"}});
    check(result.at("elapsed_ms").get<int>() >= 15000 && result.at("stdout").get<std::string>().starts_with("finished"),
      "Default command deadline still limited to 15 seconds");
    std::cout << "Default command completed in " << result.at("elapsed_ms") << " ms\n";
    return 0;
  }
  const auto oldAuto = register_workspace(historical, data, root, workspace_catalog::legacy_auto);
  composite_tool_provider previous;
  const auto oldDeveloper = register_workspace(previous, data, root, workspace_catalog::legacy_developer_path);
  check(fullScope != legacyScope && oldAuto != fullScope && oldDeveloper != fullScope && oldAuto != oldDeveloper &&
    previous.descriptor_digest() == historical.descriptor_digest(),
    "Legacy recovery fingerprint leaked into executable descriptors");
  for (const auto& d : tools.descriptors()) check(d.name != "git_branches", "legacy catalog changed");
  const auto approvals = workspace_approvals(current, current.descriptors());
  using kind = agent::approval::approval_decision_kind;
  check(approvals->decide({.metadata = {{"tool_name", "run_shell"}}}).kind == kind::needs_manual_review,
    "Missing mode authorized commands");
  check(approvals->decide({.metadata = {{"tool_name", "run_unregistered"},
    {"context.metadata.runtime.workspaceMode", auto_commands_mode}}}).kind == kind::denied, "Unknown tool authorized");
  const auto noCommands = workspace_approvals(current, files.descriptors());
  check(noCommands->decide({.metadata = {{"tool_name", "run_python_snippet"},
    {"context.metadata.runtime.workspaceMode", auto_commands_mode}}}).kind == kind::needs_manual_review,
    "A non-built-in Python tool inherited command permission");
  for (const auto* mode : {"manual", "auto", auto_commands_mode, "unknown"}) {
    using approval = agent::tools::tool_approval_mode;
    check(current.validate_contract().empty(), "invalid workspace contract");
    int edits = 0, reviewed = 0, queries = 0;
    for (const auto& d : current.descriptors()) {
      const auto decision = approvals->decide({.metadata = {{"tool_name", d.name},
        {"context.metadata.runtime.workspaceMode", mode}}});
      if (d.name == "write_file" || d.name == "replace_text" || d.name == "create_directory") {
        check(d.approval == approval::always && decision.kind == (automatic_edits(mode)
          ? kind::approved : kind::needs_manual_review), "incorrect edit approval");
        ++edits;
      } else if (d.name.starts_with("run_")) {
        check(d.approval == approval::always && decision.kind == (std::string_view(mode) == auto_commands_mode
          ? kind::approved : kind::needs_manual_review), "incorrect command approval");
        ++reviewed;
      } else if (d.name == "git_branches") {
        check(d.approval == approval::never && d.side_effect == agent::tools::tool_side_effect::read,
          "branch query must be read-only");
        ++queries;
      }
    }
    check(edits == 3 && reviewed == 3 && queries == 1, "incomplete workspace tool catalog");
  }
  auto autoEdit = [&](const std::string& name, const std::string& args) {
    for (const auto& d : current.descriptors()) {
      if (d.name == name) return current.invoke({.name = name, .arguments_json = args, .descriptor = d,
        .context = {.metadata = {{workspace_mode_key, auto_commands_mode}}}});
    }
    throw std::runtime_error("missing edit tool");
  };
  check(!autoEdit("write_file", create.dump()).succeeded() &&
    !autoEdit("replace_text", edit.dump()).succeeded() &&
    !autoEdit("write_file", R"({"path":"../outside","content":"bad"})").succeeded() &&
    !autoEdit("create_directory", R"({"path":".git"})").succeeded(), "Auto bypassed file protections");
  if (!QStandardPaths::findExecutable("git").isEmpty()) {
#ifdef _WIN32
    QFile shadow(root + "/git.cmd");
    check(shadow.open(QIODevice::WriteOnly) && shadow.write("@echo shadowed\r\n") > 0, "Git shadow fixture");
    shadow.close();
#endif
    const auto version = invoke(current, "run_shell", {{"command", "git --version"}});
    check(version.at("exit_code") == 0 && version.at("stdout").get<std::string>().starts_with("git version"),
      "Shell cannot find the installed Git or invoked a project-local shadow");
    check(!current.invoke("git_branches", "{}").succeeded(), "non-repo reported zero branches");
    const auto git = root + "/.git";
    check(QDir().mkpath(git + "/objects") && QDir().mkpath(git + "/refs/heads/feature") &&
      QDir().mkpath(git + "/refs/remotes/origin"), "git fixture");
    auto writeRef = [&](const QString& name, const QByteArray& ref) {
      QFile out(git + "/" + name);
      check(out.open(QIODevice::WriteOnly) && out.write(ref) == ref.size(), "git ref fixture");
    };
    writeRef("HEAD", "ref: refs/heads/main\n");
    check(invoke(current, "git_branches", json::object()).at("count") == 0, "unborn branch counted");
    for (const auto* name : {"refs/heads/main", "refs/heads/feature/report", "refs/remotes/origin/main"})
      writeRef(name, "0123456789abcdef0123456789abcdef01234567\n");
    check(!autoEdit("write_file", R"({"path":".git/config","content":"bad"})").succeeded(),
      "Auto edited Git metadata");
    auto result = invoke(current, "git_branches", json::object());
    check(result.at("count") == 2 && result.at("branches") == json::array({"feature/report", "main"}) &&
      result.at("truncated") == false, "local branches did not match");
    check(!current.invoke("git_branches", R"({"path":".."})").succeeded(), "unexpected git arguments");
    QFile packed(git + "/packed-refs");
    check(packed.open(QIODevice::WriteOnly), "packed branch fixture");
    for (int i = 100; i < 360; ++i)
      check(packed.write("0123456789abcdef0123456789abcdef01234567 refs/heads/topic-" +
        QByteArray::number(i) + "\n") > 0, "write packed branch");
    packed.close();
    const auto many = invoke(current, "git_branches", json::object());
    check(many.at("count") == 262 && many.at("branches").size() == 256 && many.at("truncated") == true,
      "branch display limit changed total count");
  }
#ifdef _WIN32
  const auto tempCheck = invoke(current, "run_shell", {{"command", "if not defined TEMP exit /b 1"}});
  check(tempCheck.at("exit_code") == 0, "Missing temporary directory for MSBuild");
#endif
  const auto missing = current.invoke("run_shell", R"({"command":"wuwe_missing_command_8b915"})");
  check(!missing.succeeded() && missing.metadata.contains("exit_code") &&
    !json::parse(missing.content).at("stderr").get<std::string>().empty(), "Lost command error diagnostics");
  if (!QStandardPaths::findExecutable("cmake").isEmpty()) {
    const auto version = invoke(current, "run_shell", {{"command", "cmake --version"}});
    check(version.at("stdout").get<std::string>().starts_with("cmake version"), "Shell cannot find CMake");
  }
  check(tools.validate_contract().empty(),"execution contract");
  std::size_t commands=0;
  for (const auto& d : tools.descriptors()) {
    if (!d.name.starts_with("run_")) continue;
    ++commands;
    check(d.approval == agent::tools::tool_approval_mode::always,"execution approval");
  }
  check(commands==3,"missing execution tool");
#ifdef _WIN32
  auto process = invoke(tools,"run_process",{{"executable","where.exe"},{"arguments",{"cmd.exe"}}});
  check(process.at("stdout").get<std::string>().find("cmd.exe")!=std::string::npos,"argv output");
#else
  auto process = invoke(tools,"run_process",{{"executable","echo"},{"arguments",{"one two"}}});
  check(process.at("stdout")=="one two\n","argv output");
#endif
  check(!tools.invoke("run_process", R"({"executable":"unknown"})").succeeded(),"unlisted program");
  check(!tools.invoke("run_shell", R"({"command":"echo rejected","workdir":".."})").succeeded(),"outside workdir");
  check(!tools.invoke("run_shell", R"({"command":"echo rejected","environment":{"A":"B"}})").succeeded(),"environment override");
  auto shell = invoke(tools,"run_shell",{{"command","echo workspace-test"}});
  check(shell.at("stdout").get<std::string>().find("workspace-test")!=std::string::npos,"shell output");
  auto py = invoke(tools,"run_python_snippet",{{"code","import os,sys;print(sys.flags.isolated,os.getenv('WUWE_RUNTIME_API_KEY'),open('docs/a.txt').read())"}});
  check(py.at("stdout").get<std::string>().find("1 None gamma beta")!=std::string::npos,"environment isolation or cwd");
  auto failed = tools.invoke("run_python_snippet", json{{"code", "raise SystemExit(7)"}}.dump());
  check(!failed.succeeded() && failed.metadata.at("exit_code")=="7", "nonzero exit");
  auto timeout = current.invoke("run_python_snippet", json{{"code", "import time; time.sleep(5)"}, {"timeout_ms", 100}}.dump());
  check(!timeout.succeeded() && json::parse(timeout.content).at("termination_reason")=="timed_out" &&
    timeout.metadata.at("timeout_ms") == "100", "timeout enforcement");
  auto output = invoke(tools,"run_python_snippet",json{{"code", "print('x'*1000)"}, {"max_stdout_bytes", 64}});
  check(output.at("stdout_truncated")==true && output.at("stdout").get<std::string>().size()<=64, "output limit");
  std::stop_source stop;
  auto task = std::async(std::launch::async,[&]{return current.invoke("run_python_snippet",json{{"code", "import time; time.sleep(8)"}, {"timeout_ms", 60000}}.dump(),stop.get_token());});
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  stop.request_stop();
  check(task.wait_for(std::chrono::seconds(3))==std::future_status::ready && !task.get().succeeded(), "cancellation");
  return 0;
} catch(const std::exception& e) {
  std::cerr<<e.what()<<'\n';
  return 1;
}
