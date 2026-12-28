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
  const auto scope = register_workspace(files,data,root,false);
  check(files.descriptors().size() == 8 && files.validate_contract().empty(), "file catalog");
  for (const auto& d : files.descriptors()) {
    const bool write = d.name == "write_file" || d.name == "replace_text" || d.name == "create_directory";
    check((d.approval == agent::tools::tool_approval_mode::always) == write, "file approval policy");
  }
  check(!files.invoke("run_shell", "{}").succeeded(), "execution unexpectedly exposed");
  bool denied = false;
  try { register_workspace(files,data,temp.path(),false); } catch (const std::invalid_argument&) { denied=true; }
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
  check(register_workspace(tools,data,root,true) != scope, "execution policy shares identity");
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
  auto timeout = tools.invoke("run_python_snippet", json{{"code", "import time; time.sleep(5)"}, {"timeout_ms", 100}}.dump());
  check(!timeout.succeeded() && json::parse(timeout.content).at("termination_reason")=="timed_out", "timeout enforcement");
  auto output = invoke(tools,"run_python_snippet",json{{"code", "print('x'*1000)"}, {"max_stdout_bytes", 64}});
  check(output.at("stdout_truncated")==true && output.at("stdout").get<std::string>().size()<=64, "output limit");
  std::stop_source stop;
  auto task = std::async(std::launch::async,[&]{return tools.invoke("run_python_snippet",json{{"code", "import time; time.sleep(8)"}}.dump(),stop.get_token());});
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  stop.request_stop();
  check(task.wait_for(std::chrono::seconds(3))==std::future_status::ready && !task.get().succeeded(), "cancellation");
  return 0;
} catch(const std::exception& e) {
  std::cerr<<e.what()<<'\n';
  return 1;
}
