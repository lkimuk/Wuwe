#include "runtime_services.hpp"
#include <QElapsedTimer>
#include <QProcess>
#include <wuwe/agent/mcp/mcp_protocol.hpp>
#include <wuwe/agent/tools/json_schema.hpp>
#include <stdexcept>

namespace wuwe::runtime {
namespace {
namespace mcp = agent::mcp;
using json = mcp::json;
constexpr auto maxBytes = 1024 * 1024;

void require(bool ok) {
  if (!ok) throw std::runtime_error("MCP exchange failed");
}

// One short-lived session per explicitly approved operation. No persistent
// credentials, reconnection or automatic retry of a potentially mutating call.
class connection {
public:
  connection(const QVariantMap& server, std::stop_token stop) : stop_(stop) {
    timer_.start();
    require(!stop_.stop_requested());
    if (server.value("type") == "http") {
      url_ = server.value("url").toString().toStdString();
      require(!url_.empty());
      return;
    }
    QProcessEnvironment environment;
    const auto system = QProcessEnvironment::systemEnvironment();
    auto names = server.value("passEnv").toStringList();
    names << "PATH" << "SystemRoot" << "TEMP" << "TMP" << "TMPDIR";
    for (const auto& name : names)
      if (system.contains(name)) environment.insert(name, system.value(name));
    process_.setProcessEnvironment(environment);
    process_.setStandardErrorFile(QProcess::nullDevice());
    process_.setWorkingDirectory(server.value("cwd").toString());
    process_.start(server.value("command").toString(), server.value("args").toStringList());
    require(process_.waitForStarted(3000));
  }

  ~connection() {
    if (process_.state() != QProcess::NotRunning) {
      process_.closeWriteChannel();
      if (!process_.waitForFinished(300)) {
        process_.kill();
        process_.waitForFinished(1000);
      }
    }
  }

  void initialize(bool probe) {
    const auto result = request("initialize", {{"protocolVersion", std::string(mcp::default_protocol_version)},
      {"capabilities", json::object()}, {"clientInfo", {{"name", "wuwe-runtime"}, {"version", "1.0"}}}});
    version_ = result.at("protocolVersion").get<std::string>();
    require(mcp::supports_protocol_version(version_) && result.at("serverInfo").is_object() &&
      result.at("capabilities").is_object());
    if (!probe) {
      require(result.at("capabilities").contains("tools"));
      exchange(mcp::make_notification("notifications/initialized"), true);
    }
  }

  json request(const std::string& method, const json& params) {
    const auto payload = mcp::make_request(++id_, method, params);
    auto message = exchange(payload, false);
    require(!message.contains("error") && message.at("result").is_object());
    return std::move(message.at("result"));
  }

private:
  int remaining() const {
    const int ms = 20000 - static_cast<int>(timer_.elapsed());
    require(!stop_.stop_requested() && ms > 0);
    return (std::min)(ms, 8000);
  }

  bool matches(const json& message) const {
    return message.is_object() && message.value("jsonrpc", "") == "2.0" &&
      message.contains("id") && message.at("id") == id_ && !message.contains("method");
  }

  json exchange(const std::string& payload, bool notification) {
    const auto timeout = remaining();
    if (url_.empty()) {
      auto line = QByteArray::fromStdString(payload) + '\n';
      require(process_.write(line) == line.size());
      const auto deadline = timer_.elapsed() + timeout;
      while (process_.bytesToWrite() > 0) {
        require(remaining() > 0 && timer_.elapsed() < deadline && process_.state() == QProcess::Running);
        process_.waitForBytesWritten(100);
      }
      if (notification) return {};
      qsizetype consumed = 0;
      while (timer_.elapsed() < deadline) {
        remaining();
        require(consumed + process_.bytesAvailable() <= maxBytes);
        if (!process_.canReadLine()) {
          require(process_.state() != QProcess::NotRunning);
          process_.waitForReadyRead(100);
          continue;
        }
        auto bytes = process_.readLine();
        consumed += bytes.size();
        auto message = json::parse(bytes.toStdString());
        if (matches(message)) return message;
      }
      throw std::runtime_error("MCP timeout");
    }
    http_request req{.method = "POST", .url = url_,
      .headers = {{"Content-Type", "application/json"}, {"Accept", "application/json, text/event-stream"}},
      .body = payload, .timeout = timeout};
    if (!version_.empty()) req.headers.emplace_back("MCP-Protocol-Version", version_);
    if (!session_.empty()) req.headers.emplace_back("Mcp-Session-Id", session_);
    auto response = service_http(stop_).send(req);
    require(!response.error_code && response.status_code >= 200 && response.status_code < 300);
    if (notification) return {};
    if (id_ == 1) {
      if (const auto value = find_http_header(response.headers, "Mcp-Session-Id")) {
        require(!value->empty() && value->size() <= 1024 && std::all_of(value->begin(), value->end(),
          [](unsigned char c) { return c >= 33 && c <= 126; }));
        session_ = *value;
      }
    }
    auto message = json::parse(response.body, nullptr, false);
    if (matches(message)) return message;
    QByteArray data;
    for (const auto& line : QByteArray::fromStdString(response.body + "\n\n").split('\n')) {
      if (line.startsWith("data:")) data += line.mid(5) + '\n';
      else if (line.trimmed().isEmpty() && !data.isEmpty()) {
        message = json::parse(data.toStdString(), nullptr, false);
        if (matches(message)) return message;
        data.clear();
      }
    }
    throw std::runtime_error("Missing MCP response");
  }

  std::stop_token stop_;
  QElapsedTimer timer_;
  QProcess process_;
  std::string url_, version_, session_;
  int id_ = 0;
};
} // namespace

bool probe_mcp(const QVariantMap& server) {
  connection session(server, {});
  session.initialize(true);
  return true;
}

std::string invoke_mcp(const QVariantMap& server, bool list, const std::string& arguments, std::stop_token stop) {
  const auto args = json::parse(arguments);
  connection session(server, stop);
  session.initialize(false);
  auto tools = json::array();
  auto params = json::object();
  for (int page = 0; ; ++page) {
    require(page < 8);
    const auto result = session.request("tools/list", params);
    require(result.at("tools").is_array());
    for (const auto& tool : result.at("tools")) {
      require(tools.size() < 256 && tool.at("name").is_string() && tool.at("inputSchema").is_object());
      tools.push_back({{"name", tool.at("name")}, {"description", tool.value("description", "")},
        {"inputSchema", tool.at("inputSchema")}});
    }
    const auto cursor = result.value("nextCursor", "");
    if (cursor.empty()) break;
    params["cursor"] = cursor;
  }
  if (list) {
    auto catalog = tools.dump();
    require(catalog.size() <= 65536);
    return catalog;
  }
  const auto& name = args.at("name");
  const auto& inputs = args.at("arguments");
  require(name.is_string() && inputs.is_object());
  const auto found = std::find_if(tools.begin(), tools.end(), [&](const auto& t) { return t.at("name") == name; });
  require(found != tools.end() && agent::tools::json_schema_validator{}.validate(inputs, found->at("inputSchema")).valid());
  const auto result = session.request("tools/call", {{"name", name}, {"arguments", inputs}});
  require(!result.value("isError", false));
  auto output = json::object();
  if (result.contains("structuredContent")) output["structuredContent"] = result.at("structuredContent");
  if (result.contains("content")) {
    for (const auto& part : result.at("content"))
      if (part.value("type", "") == "text" && part.at("text").is_string()) output["text"].push_back(part.at("text"));
  }
  auto text = output.dump();
  require(text.size() <= 65536);
  return text;
}
} // namespace wuwe::runtime
