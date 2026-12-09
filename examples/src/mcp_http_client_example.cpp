// Connects a Wuwe agent to the remote Floo MCP server over Streamable HTTP.
//
// Floo (https://getfloo.com) builds and runs production web apps with your
// agent: hosting, Postgres, auth, scheduled jobs and storage, managed
// through MCP. Its MCP server is remote, so there is no local process to
// host with mcp_process_client: this example POSTs JSON-RPC directly to
// https://api.getfloo.com/mcp using Wuwe's http_client, mirroring the
// request surface of mcp_stdio_client (initialize, tools/list, tools/call).
//
// Set FLOO_KEY to a Floo API key before running:
//
//   FLOO_KEY=<your Floo API key> ./mcp_http_client_example
//   FLOO_KEY=<your Floo API key> ./mcp_http_client_example list_apps
//
// With no argument the example initializes and lists the Floo tools. With
// an argument it also calls that tool with empty arguments, for example
// list_orgs or list_apps. See https://getfloo.com/docs/guides/mcp

#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include <wuwe/agent/mcp/mcp_protocol.hpp>
#include <wuwe/net/default_http_client.h>
#include <wuwe/net/http_client.h>

namespace mcp = wuwe::agent::mcp;

std::string env_value(const char* name, std::string fallback = {}) {
#if defined(_MSC_VER)
  char* value {};
  std::size_t size {};
  if (_dupenv_s(&value, &size, name) != 0 || !value) {
    return fallback;
  }
  std::string result(value);
  std::free(value);
  return result;
#else
  const auto* value = std::getenv(name);
  return value ? std::string(value) : std::move(fallback);
#endif
}

// Minimal MCP client for a remote Streamable HTTP server: one JSON-RPC
// message per POST, the bearer key on every request, and the session id
// returned by initialize echoed back on later requests when present.
class mcp_http_client {
public:
  mcp_http_client(std::string url, std::string bearer_token,
    std::shared_ptr<wuwe::http_client> http = std::make_shared<wuwe::default_http_client>())
      : url_(std::move(url)), bearer_token_(std::move(bearer_token)), http_(std::move(http)) {
  }

  mcp::json request(std::string method, mcp::json params = mcp::json::object()) {
    const auto id = next_id_++;
    return post(mcp::make_request(id, std::move(method), std::move(params)), id);
  }

  void notify(std::string method, mcp::json params = mcp::json::object()) {
    post(mcp::make_notification(std::move(method), std::move(params)), {});
  }

  mcp::json initialize(mcp::mcp_client_info info = {},
    mcp::json capabilities = mcp::json::object(),
    std::string protocol_version = std::string(mcp::default_protocol_version)) {
    if (!mcp::supports_protocol_version(protocol_version)) {
      throw std::invalid_argument("unsupported MCP protocol version: " + protocol_version);
    }
    mcp::json client_info = mcp::json::object();
    if (!info.name.empty()) {
      client_info["name"] = std::move(info.name);
    }
    if (!info.version.empty()) {
      client_info["version"] = std::move(info.version);
    }

    auto result = request("initialize",
      {
        { "protocolVersion", std::move(protocol_version) },
        { "clientInfo", std::move(client_info) },
        { "capabilities", std::move(capabilities) },
      });
    notify("notifications/initialized");
    return result;
  }

  mcp::json list_tools(mcp::json params = mcp::json::object()) {
    return request("tools/list", std::move(params));
  }

  mcp::json call_tool(std::string name, mcp::json arguments = mcp::json::object()) {
    return request("tools/call",
      {
        { "name", std::move(name) },
        { "arguments", std::move(arguments) },
      });
  }

private:
  mcp::json post(const std::string& body, const mcp::json& expected_id) {
    wuwe::http_request request {
      .method = "POST",
      .url = url_,
      .headers = {
        { "Content-Type", "application/json" },
        { "Accept", "application/json, text/event-stream" },
        { "Authorization", "Bearer " + bearer_token_ },
      },
      .body = body,
    };
    if (!session_id_.empty()) {
      request.headers.emplace_back("Mcp-Session-Id", session_id_);
    }

    const auto response = http_->send(request);
    if (response.error_code) {
      throw std::runtime_error("Floo MCP request failed: " + response.error_code.message());
    }
    if (const auto session_id = wuwe::find_http_header(response.headers, "Mcp-Session-Id")) {
      session_id_ = std::string(*session_id);
    }
    if (response.status_code < 200 || response.status_code >= 300) {
      throw std::runtime_error(
        "Floo MCP server returned HTTP " + std::to_string(response.status_code));
    }
    if (expected_id.is_null() || response.body.empty()) {
      return mcp::json::object();
    }
    return mcp::json::parse(unwrap_event_stream(response.body));
  }

  // A Streamable HTTP server may answer with a plain JSON body or with an
  // SSE stream whose data lines carry the JSON-RPC messages.
  static std::string unwrap_event_stream(const std::string& body) {
    if (body.rfind("data:", 0) != 0 && body.find("\ndata:") == std::string::npos) {
      return body;
    }
    std::string payload;
    std::size_t offset = 0;
    while (offset < body.size()) {
      const auto end = body.find('\n', offset);
      const auto line = body.substr(offset, end == std::string::npos ? end : end - offset);
      if (line.rfind("data:", 0) == 0) {
        payload = line.substr(5);
        if (!payload.empty() && payload.front() == ' ') {
          payload.erase(payload.begin());
        }
      }
      if (end == std::string::npos) {
        break;
      }
      offset = end + 1;
    }
    return payload;
  }

  std::string url_;
  std::string bearer_token_;
  std::shared_ptr<wuwe::http_client> http_;
  std::string session_id_;
  int next_id_ { 1 };
};

int main(int argc, char** argv) {
  const auto floo_key = env_value("FLOO_KEY");
  if (floo_key.empty()) {
    std::cerr << "Set FLOO_KEY to a Floo API key before running this example.\n";
    return 2;
  }

  try {
    mcp_http_client client("https://api.getfloo.com/mcp", floo_key);

    const auto initialized = client.initialize({
      .name = "wuwe-mcp-http-client-example",
      .version = std::string(wuwe::framework_version),
    });
    std::cout << "Connected to Floo MCP server: " << initialized.dump(2) << '\n';

    const auto tools = client.list_tools();
    std::cout << "Floo tools: " << tools.dump(2) << '\n';

    if (argc > 1) {
      const auto result = client.call_tool(argv[1]);
      std::cout << "tools/call " << argv[1] << ": " << result.dump(2) << '\n';
    }
  }
  catch (const std::exception& ex) {
    std::cerr << "[FAIL] " << ex.what() << '\n';
    return 1;
  }

  return 0;
}
