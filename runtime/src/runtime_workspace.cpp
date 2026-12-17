#include "runtime_workspace.hpp"
#include <wuwe/agent/filesystem/filesystem_tools.hpp>
#include <wuwe/agent/filesystem/local_filesystem_backend.hpp>
#include <wuwe/agent/process/local_process_backend.hpp>
#include <wuwe/agent/process/process_tools.hpp>
#include <wuwe/common/sha256.hpp>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <algorithm>
#include <filesystem>
#include <set>
#ifdef _WIN32
#include <qt_windows.h>
#endif

namespace wuwe::runtime {
namespace {
namespace fs = std::filesystem;
namespace files = agent::filesystem;
namespace proc = agent::process;
using namespace agent::tools;
using json = nlohmann::json;

llm_tool_result rejected(std::string message) {
  return {.content=std::move(message), .error_code=std::make_error_code(std::errc::permission_denied),
    .error_category=tool_error_category::permission_denied};
}

bool linked(const fs::path& path) {
#ifdef _WIN32
  const auto attributes = GetFileAttributesW(path.c_str());
  if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return true;
#endif
  const auto state = fs::symlink_status(path);
  return fs::is_symlink(state) || (fs::is_regular_file(state) && fs::hard_link_count(path) != 1) ||
    (fs::exists(state) && !fs::is_regular_file(state) && !fs::is_directory(state));
}

// Reject path aliases before passing the same bytes to the framework. Its
// canonical-root checks still apply when the actual operation is performed.
fs::path checked_path(const fs::path& root, const std::string& value) {
  if (value.empty() || value.find('\0') != std::string::npos || value.find(':') != std::string::npos)
    throw std::invalid_argument("Invalid path");
  fs::path path(value);
  if (path.has_root_path() || path != fs::u8path(value) || fs::canonical(root) != root || linked(root))
    throw std::invalid_argument("Invalid workspace path");
  auto current = root;
  for (const auto& component : path) {
    if (component == "." || component.empty()) continue;
    if (component == "..") throw std::invalid_argument("Parent traversal");
#ifdef _WIN32
    auto name = QString::fromStdWString(component.native()).toUpper();
    const auto stem = name.section('.', 0, 0).trimmed();
    if (name.endsWith('.') || name.endsWith(' ') || stem == "NUL" || stem == "CON" || stem == "PRN" ||
        stem == "AUX" || stem == "CONIN$" || stem == "CONOUT$" ||
        (stem.size() == 4 && (stem.startsWith("LPT") || stem.startsWith("COM")) && stem.back().isNumber()))
      throw std::invalid_argument("Invalid Windows path");
#endif
    current /= component;
    if (linked(current)) throw std::invalid_argument("Linked resource");
  }
  return current;
}

class workspace_files {
public:
  explicit workspace_files(const fs::path& root)
    : runtime_(files::make_local_filesystem_backend(), files::filesystem_policy{
        .root=root, .allow_write=true, .allow_create_directory=true,
        // Authorization belongs to the runner so it can suspend and resume.
        .require_approval_for_write=false, .max_read_bytes=256*1024, .max_write_bytes=128*1024,
        .max_search_total_bytes=16*1024*1024, .max_search_output_bytes=128*1024,
        .max_search_results=200, .max_search_depth=32, .max_pattern_bytes=512}), provider_(runtime_) {
    for (const auto& tool : provider_.tools()) {
      auto d = descriptor_from_llm_tool(tool);
      if (d.name == "read_file" || d.name == "list_directory" || d.name == "file_info" ||
          d.name == "search_text" || d.name == "glob_files") {
        d.side_effect = tool_side_effect::read;
      } else if (d.name == "write_file" || d.name == "replace_text" || d.name == "create_directory") {
        d.side_effect = tool_side_effect::write;
        d.approval = tool_approval_mode::always;
        if (d.name == "write_file") d.description += " Without expected_revision only new files may be created.";
        if (d.name == "replace_text") d.input_schema["required"].push_back("expected_revision");
      } else continue;
      catalog_.push_back(std::move(d));
    }
  }
  const auto& descriptors() const { return catalog_; }
  llm_tool_result invoke(const tool_invocation& call) {
    try {
      auto args = json::parse(call.arguments_json);
      const auto& policy = runtime_.policy();
      const auto path = checked_path(policy.root, args.at("path").get<std::string>());
      if (call.name == "search_text" || call.name == "glob_files" ||
          (call.name == "list_directory" && args.value("recursive", false))) {
        // Windows junctions and hard-linked files are not necessarily symlinks.
        std::size_t count = 0;
        for (fs::recursive_directory_iterator it(path), end; it != end; ++it) {
          if (call.stop_token.stop_requested() || ++count > policy.max_directory_entries ||
              it.depth() > static_cast<int>(policy.max_search_depth) || linked(it->path()))
            return rejected("Traversal stopped: linked entry, cancellation or scan limit. Select a smaller directory.");
        }
      }
      if (call.name == "write_file" && !args.contains("expected_revision")) args["create_new"] = true;
      if (call.name == "replace_text" && !args.contains("expected_revision"))
        return rejected("Read the file first and supply expected_revision.");
      if ((call.name == "write_file" || call.name == "file_info") && fs::is_regular_file(path) &&
          fs::file_size(path) > policy.max_read_bytes) return rejected("File exceeds workspace size limit.");
      return provider_.invoke(call.name, args.dump(), call.stop_token);
    } catch (const std::exception&) { return rejected("Invalid, linked or inaccessible workspace path."); }
  }
private:
  files::filesystem_runtime runtime_;
  files::filesystem_tool_provider provider_;
  std::vector<tool_descriptor> catalog_;
};

QString trusted_program(const QString& name, const QString& root) {
  const QFileInfo file(name);
  const auto path = file.canonicalFilePath();
  if (file.isRelative() || !file.isFile() || !file.isExecutable() || path.isEmpty() ||
      path.startsWith(root + '/', Qt::CaseInsensitive))
    throw std::invalid_argument("Expected an absolute executable outside the workspace");
  return path;
}

class workspace_commands {
public:
  explicit workspace_commands(const QString& root) {
    proc::process_policy policy;
    policy.working_directory_root = QFileInfo(root).filesystemFilePath();
    policy.allow_shell = true;
    policy.require_approval_for_shell = false; // Per-call approval is enforced by the runner.
    policy.max_limits.timeout = std::chrono::seconds(15);
    policy.max_limits.max_stdout_bytes = policy.max_limits.max_stderr_bytes = 65536;
    policy.max_limits.max_stdin_bytes = policy.max_limits.max_argument_bytes = 16384;
#ifdef _WIN32
    const auto system = qEnvironmentVariable("SystemRoot");
    policy.base_environment["SystemRoot"] = system.toStdString();
    policy.base_environment["PATH"] = (system + "\\System32").toStdString();
    const auto fallback = system + "/System32/where.exe";
#else
    policy.base_environment["PATH"] = "/usr/bin:/bin";
    const auto fallback = QStringLiteral("/bin/echo");
#endif
    auto programs = qEnvironmentVariable("WUWE_RUNTIME_PROGRAMS").split(QDir::listSeparator(), Qt::SkipEmptyParts);
    if (programs.isEmpty()) programs << fallback;
    QStringList names;
    for (const auto& program : programs) {
      const QFileInfo file(trusted_program(program, root));
      if (names.contains(file.fileName(), Qt::CaseInsensitive)) throw std::invalid_argument("Duplicate executable");
      names.append(file.fileName());
      policy.allowed_executables.push_back(file.filesystemFilePath());
      identity_.push_back(file.filePath().toStdString());
    }
    auto interpreter = qEnvironmentVariable("WUWE_RUNTIME_PYTHON");
    if (!interpreter.isEmpty()) {
      python_ = trusted_program(interpreter, root);
      identity_.push_back(python_.toStdString());
      policy.allowed_executables.push_back(QFileInfo(python_).filesystemFilePath());
    }
    runtime_ = std::make_unique<proc::process_runtime>(proc::make_local_process_backend(), std::move(policy));
    provider_ = std::make_unique<proc::process_tool_provider>(*runtime_,proc::process_tool_options{.expose_shell_tool=true});
    for (const auto& tool : provider_->tools()) {
      auto d = descriptor_from_llm_tool(tool);
      d.input_schema["properties"].erase("environment");
      if (d.name == "run_process") {
        d.input_schema["properties"]["executable"]["enum"] = json::array();
        for (const auto& name : names) d.input_schema["properties"]["executable"]["enum"].push_back(name.toStdString());
        d.description += " Available programs: " + names.join(", ").toStdString();
      }
      d.side_effect = tool_side_effect::write;
      d.approval = tool_approval_mode::always;
      d.description += " Not sandboxed: may access other folders and the network. Output goes to the model.";
      catalog_.push_back(std::move(d));
    }
    if (!python_.isEmpty()) {
      auto d = catalog_.front();
      d.name = "run_python_snippet";
      d.description = "Run Python in isolated interpreter mode. Not sandboxed: may access other folders and the network. Output goes to the model.";
      auto& props = d.input_schema["properties"];
      props.erase("executable");
      props.erase("arguments");
      props["code"] = {{"type","string"},{"minLength",1},{"maxLength",12000}};
      d.input_schema["required"] = {"code"};
      catalog_.push_back(std::move(d));
    }
  }
  const auto& descriptors() const { return catalog_; }
  const auto& identity() const { return identity_; }
  llm_tool_result invoke(const tool_invocation& call) {
    try {
      auto args = json::parse(call.arguments_json);
      const auto& root = runtime_->policy().working_directory_root;
      checked_path(root, args.value("workdir", "."));
      if (args.contains("environment")) return rejected("Environment overrides disabled");
      if (call.name == "run_python_snippet" && !python_.isEmpty()) {
        // Use the same process policy, job cancellation, environment and I/O limits as argv execution.
        args["executable"] = python_.toStdString();
        args["arguments"] = json::array({"-I", "-S", "-X", "utf8", "-c", args.at("code")});
        args.erase("code");
      } else if (call.name == "run_process") {
        const auto& allowed = catalog_.front().input_schema.at("properties").at("executable").at("enum");
        if (std::find(allowed.begin(),allowed.end(),args.at("executable")) == allowed.end())
          return rejected("Program not allowed");
      } else if (call.name != "run_shell") return rejected("Unknown execution tool");
      auto result = provider_->invoke(call.name == "run_python_snippet" ? "run_process" : call.name,
        args.dump(),call.stop_token);
      const auto output = json::parse(result.content,nullptr,false);
      if (output.is_object() && output.contains("exit_code") && output.at("exit_code").is_number_integer()) {
        auto code = output.at("exit_code").get<int>();
        result.metadata["exit_code"] = std::to_string(code);
        if (code != 0 && !result.error_code) result.error_code = std::make_error_code(std::errc::io_error);
      }
      return result;
    } catch (const std::exception&) { return rejected("Invalid workspace command or working directory."); }
  }
private:
  QString python_;
  std::unique_ptr<proc::process_runtime> runtime_;
  std::unique_ptr<proc::process_tool_provider> provider_;
  std::vector<tool_descriptor> catalog_;
  std::vector<std::string> identity_;
};
} // namespace

std::string register_workspace(composite_tool_provider& tools, const QString& data_directory,
  const QString& root, bool execution) {
  const QFileInfo info(root);
  const auto data = QFileInfo(data_directory).canonicalFilePath();
  if (!info.isDir() || info.isRoot() || root.startsWith("//") || root != info.canonicalFilePath() ||
      data.isEmpty() || (root + '/').startsWith(data + '/', Qt::CaseInsensitive) ||
      (data + '/').startsWith(root + '/', Qt::CaseInsensitive))
    throw std::invalid_argument("Invalid workspace or overlap with application data");
  tools.add(std::make_shared<workspace_files>(info.filesystemFilePath()));
  json scope = json::array({root.toStdString(),execution});
  if (execution) {
    auto commands = std::make_shared<workspace_commands>(root);
    scope.push_back(commands->identity());
    tools.add(std::move(commands));
  }
  scope.push_back(tools.descriptor_digest());
  return common::sha256_hex(scope.dump());
}
} // namespace wuwe::runtime
