#include "runtime_workspace.hpp"
#include "workspace_environment.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <future>
#include <iostream>
#include <stdexcept>

using namespace wuwe;
using namespace wuwe::runtime;
using namespace std::chrono_literals;
using json = nlohmann::json;

namespace {
void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

void policy_tests(const QString& root, const QString& home) {
  QProcessEnvironment parent;
  parent.insert("HOME", home);
  parent.insert("XDG_CONFIG_HOME", root);
  parent.insert("WUWE_RUNTIME_API_KEY", "synthetic-secret");
  parent.insert("GIT_CONFIG_GLOBAL", "untrusted");
  parent.insert("GIT_ASKPASS", "untrusted");
  parent.insert("PATH", root);
  const system_proxy system {"http=127.0.0.1:18080;https=localhost:18081", "<local>;*.example.test;10.*;192.168.*"};
  auto policy = workspace_environment::resolve(root, parent, system);
  const auto& env = policy.variables;
  check(env.at("http_proxy") == "http://127.0.0.1:18080" && env.at("https_proxy") == "http://localhost:18081",
    "Per-protocol system proxy mapping");
  check(env.at("no_proxy") == "localhost,127.0.0.1,::1,example.test,10.0.0.0/8,192.168.0.0/16", "Bypass rules");
  check(env.contains("HOME") && !env.contains("XDG_CONFIG_HOME") && !env.contains("PATH") &&
    !env.contains("WUWE_RUNTIME_API_KEY") && !env.contains("GIT_CONFIG_GLOBAL") && !env.contains("GIT_ASKPASS"),
    "Environment leaked parent settings or trusted a workspace-local profile");
  check(policy.timeout("echo hello") == 2min && policy.timeout("git.exe push") == 5min &&
    policy.timeout("curl -I https://example.test") == 5min && policy.timeout("cmake --build out") == 15min &&
    policy.timeout("MSBuild.exe target") == 15min && policy.maximum == 30min, "Wrong command defaults");
  parent.insert("HTTPS_PROXY", "socks5h://localhost:1080");
  parent.insert("NO_PROXY", "one.test,localhost");
  parent.insert("WUWE_RUNTIME_MAX_COMMAND_SECONDS", "40");
  auto explicitPolicy = workspace_environment::resolve(root, parent, system);
  check(explicitPolicy.variables.at("https_proxy") == "socks5h://localhost:1080" &&
    explicitPolicy.variables.at("no_proxy") == "localhost,127.0.0.1,::1,one.test" &&
    explicitPolicy.maximum == 40s && explicitPolicy.timeout("cmake") == 40s, "Explicit override or host cap ignored");
  parent.insert("WUWE_RUNTIME_MAX_COMMAND_SECONDS", "-1");
  parent.insert("HTTPS_PROXY", "http://fixture:secret@localhost:8000");
  parent.insert("HTTP_PROXY", "https://localhost/path?token=secret");
  auto filtered = workspace_environment::resolve(root, parent, system);
  check(!filtered.variables.contains("http_proxy") && !filtered.variables.contains("https_proxy") &&
    filtered.maximum == 30min, "Forwarded an authenticated proxy or accepted an invalid cap");
  QProcessEnvironment all;
  all.insert("ALL_PROXY", "socks5://127.0.0.1:1080");
  auto shared = workspace_environment::resolve(root, all, system);
  check(!shared.variables.contains("https_proxy") && shared.variables.contains("all_proxy"), "System overrode ALL_PROXY");
  all.insert("NO_PROXY", "*");
  check(workspace_environment::resolve(root, all, system).variables.at("no_proxy") == "*",
    "Wildcard proxy bypass must cover all destinations");
  auto simple = workspace_environment::resolve(root, {}, {"127.0.0.1:8080", {}});
  check(simple.variables.at("http_proxy") == simple.variables.at("https_proxy"), "Single system proxy ignored");
}

std::string shell(composite_tool_provider& tools, const std::string& command) {
  const auto result = tools.invoke("run_shell", json{{"command", command}, {"timeout_ms", 20000}}.dump());
  if (!result.succeeded()) {
    const auto output = json::parse(result.content, nullptr, false);
    std::cerr << "Failed probe: " << command.substr(0, command.find(' '));
    if (output.is_object()) std::cerr << " termination=" << output.value("termination_reason", "")
      << " exit=" << output.at("exit_code").dump() << " duration=" << output.value("elapsed_ms", 0);
    std::cerr << '\n';
    throw std::runtime_error("Shell probe failed");
  }
  return json::parse(result.content).at("stdout").get<std::string>();
}

void integration_tests(const QString& data, const QString& root, const QString& home) {
  for (auto key : {"all_proxy", "ALL_PROXY", "http_proxy", "HTTP_PROXY", "https_proxy", "HTTPS_PROXY",
                   "no_proxy", "NO_PROXY", "WUWE_RUNTIME_PROGRAMS", "WUWE_RUNTIME_PYTHON"}) qunsetenv(key);
  qputenv("HOME", home.toLocal8Bit());
  qputenv("USERPROFILE", home.toLocal8Bit());
  qputenv("XDG_CONFIG_HOME", home.toLocal8Bit());
  qputenv("WUWE_RUNTIME_API_KEY", "synthetic-secret");
  qputenv("WUWE_RUNTIME_MAX_COMMAND_SECONDS", "60");
  QFile config(home + "/.gitconfig");
  check(config.open(QIODevice::WriteOnly) && config.write("[http \"https://fixture.invalid/\"]\n\tproxy = http://127.0.0.1:17833\n") > 0,
    "Cannot create temporary Git configuration");
  config.close();
  QTcpServer proxy;
  check(proxy.listen(QHostAddress::LocalHost), "Cannot bind local proxy");
  const auto address = "http://127.0.0.1:" + QByteArray::number(proxy.serverPort());
  qputenv("http_proxy", address);
  qputenv("no_proxy", "localhost,127.0.0.1");
  composite_tool_provider tools, changed, legacy;
  const auto id = register_workspace(tools, data, root);
  qputenv("http_proxy", "http://127.0.0.1:1");
  check(register_workspace(changed, data, root) != id, "Changed proxy silently reused pending Host");
  register_workspace(legacy, data, root, workspace_catalog::legacy_developer_path);
  for (const auto& tool : tools.descriptors()) {
    if (!tool.name.starts_with("run_")) continue;
    check(tool.input_schema.at("properties").at("timeout_ms").at("maximum") == 60000 &&
      tool.description.find("127.0.0.1") == std::string::npos, "Invalid schema or disclosed proxy");
  }
  for (const auto& tool : legacy.descriptors())
    if (tool.name == "run_shell") check(tool.input_schema.at("properties").at("timeout_ms").at("maximum") == 15000,
      "Old approval acquired a longer timeout");
  check(!tools.invoke("run_shell", R"({"command":"echo test","timeout_ms":60001})").succeeded(), "Timeout cap bypass");
  check(!tools.invoke("run_shell", R"({"command":"echo test","environment":{"HTTPS_PROXY":"bad"}})").succeeded(),
    "Tool supplied a proxy override");
#ifdef _WIN32
  check(shell(tools, "if defined WUWE_RUNTIME_API_KEY echo leaked").empty(), "Parent API key leaked");
#else
  check(shell(tools, "printf '%s' \"$WUWE_RUNTIME_API_KEY\"").empty(), "Parent API key leaked");
#endif
  if (!QStandardPaths::findExecutable("git").isEmpty())
    check(shell(tools, "git config --get-urlmatch http.proxy https://fixture.invalid/").find(":17833") != std::string::npos,
      "Git failed to load URL-specific proxy from its profile");
  if (QStandardPaths::findExecutable("curl").isEmpty()) return;
  // The destination is reserved and never resolved. Only the local proxy may answer.
  auto call = std::async(std::launch::async, [&] {
    return shell(tools, "curl -q -sS --max-time 6 http://fixture.invalid/status");
  });
  check(proxy.waitForNewConnection(6000), "curl did not use the local proxy");
  auto socket = proxy.nextPendingConnection();
  check(socket, "Missing local proxy connection");
  QByteArray request;
  while (!request.contains("\r\n\r\n")) {
    check(request.size() < 16384 && (socket->bytesAvailable() || socket->waitForReadyRead(3000)),
      "Incomplete proxy request");
    request += socket->readAll();
  }
  check(request.startsWith("GET http://fixture.invalid/status "), "Proxy did not receive expected request");
  const QByteArray response = "HTTP/1.1 200 OK\r\nContent-Length: 8\r\nConnection: close\r\n\r\nproxy-ok";
  check(socket->write(response) == response.size(), "Failed to queue proxy response");
  // No event loop runs while the main thread waits for the child process.
  while (socket->bytesToWrite()) check(socket->waitForBytesWritten(3000), "Proxy response not sent");
  socket->disconnectFromHost();
  check(call.get() == "proxy-ok", "Proxy response did not reach the tool");
}
} // namespace

int main(int argc, char** argv) try {
  QCoreApplication app(argc, argv);
  QTemporaryDir dir;
  check(dir.isValid(), "Temporary directory unavailable");
  const auto data = dir.filePath("data"), root = dir.filePath("project"), home = dir.filePath("profile");
  check(QDir().mkpath(data) && QDir().mkpath(root) && QDir().mkpath(home), "Cannot create fixtures");
  // Explicit opt-in only. Normal CTest uses only the loopback proxy below.
  if (app.arguments().contains("--live-github")) {
    composite_tool_provider tools;
    register_workspace(tools, data, root);
    const auto page = shell(tools, "curl -q -fsSI --max-time 18 -A HTTP-Client https://github.com/");
    check(page.find(" 200") != std::string::npos, "Public HTTPS probe did not return 200");
    std::cout << "run_shell: GitHub HTTPS 200\n";
    const auto refs = shell(tools, "git -c credential.helper= -c http.extraHeader= -c http.userAgent=Git-Client "
      "ls-remote --exit-code https://github.com/git/git.git HEAD");
    check(refs.find("\tHEAD") != std::string::npos, "Public Git HEAD missing");
    std::cout << "run_shell: public git ls-remote OK\n";
    return 0;
  }
  policy_tests(root, home);
  integration_tests(data, root, home);
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
