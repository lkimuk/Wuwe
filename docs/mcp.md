---
id: mcp
title: Model Context Protocol
description: Build MCP servers, clients, process hosts, gateways, and HTTP endpoints.
---

# Model Context Protocol

Wuwe defaults to MCP protocol version `2025-06-18` and retains compatibility with `2024-11-05` for exposing tools and context, consuming external servers, and aggregating multiple process servers behind one host. Initialize requests negotiate an explicitly supported version; unsupported versions receive an error containing the supported-version list. Clients and host entries can select a supported version without changing global state.

Skills integration is explicit. `mcp_skill_tool_provider` binds an allowlisted
set of `(server_id, tool_name, exposed_name)` entries into the normal Wuwe Tool
Contract surface. Activating a Skill never imports every Tool advertised by an MCP
server and never bypasses MCP access policy, capability policy, or approval. See
[Skills](skills.md) for the package and activation boundary.

## Server

`mcp_server` supports:

- initialization and capability negotiation;
- tools, resources, resource templates, prompts, and roots;
- pagination;
- resource subscriptions and list-change notifications;
- logging and progress notifications;
- server-initiated sampling and elicitation requests when the client advertises them;
- request lifecycle tracking, timeouts, access policy, authentication context, and audit callbacks.

## Minimal stdio server

```cpp
struct echo_text {
  static constexpr std::string_view description = "Echo a text string.";
  std::string text;

  std::string invoke() const { return text; }
};

int main() {
  wuwe::tool_provider<echo_text> tools;

  wuwe::agent::mcp::mcp_server server({
    .name = "wuwe-example",
    .version = std::string(wuwe::framework_version),
  });
  server.add_tool_provider(tools);

  wuwe::agent::mcp::mcp_stdio_transport transport;
  return transport.run_stdio(server);
}
```

The stdio transport accepts Content-Length framing and newline-delimited JSON-RPC, and responds with the framing used by the incoming request. Keep stdout reserved for protocol messages.

Resources, templates, prompts, image content, and typed tools are demonstrated in `examples/src/mcp_stdio_example.cpp`.

## Clients and process hosting

| Component | Responsibility |
| --- | --- |
| `mcp_stdio_client` | Client operations over caller-provided streams |
| `mcp_process_client` | Start and communicate with one MCP subprocess |
| `mcp_host_runtime` | Manage multiple process servers, config, health, restart, circuit breaking, async calls, snapshots, and events |
| `mcp_gateway` | Re-export tools, resources, and prompts from running hosted servers with namespaced identifiers |

The host runtime can load server definitions from JSON files, initialize processes, call protocol methods, collect stderr, and expose operational snapshots. The host application owns the user interface, secret handling, process allowlist, and configuration distribution.

`mcp_async_task_registry` provides an in-process lifecycle registry for host-owned background work. Task IDs must be non-empty and unique until `clear_finished()` removes the prior record; timeouts must be non-negative and are measured with a monotonic clock. Cancellation is terminal even if the worker subsequently throws. The registry owns each future separately from the worker's shared task data, so destroying the registry safely waits for outstanding work without creating a self-referential future ownership cycle.

## HTTP

`mcp_http_transport` adapts JSON-RPC requests to an MCP server. `mcp_http_listener` provides a cpp-httplib listener with configurable host, port, MCP path, health path, body limit, CORS policy, and authorization callback.

The listener binds to `127.0.0.1` by default and supports an ephemeral port. Treat broader network exposure as an application security decision; add authentication and transport security outside or around the listener as required.

## Remote HTTP servers

Remote Streamable HTTP servers need no local process to host. `examples/src/mcp_http_client_example.cpp` connects to one directly: it POSTs JSON-RPC to the Floo MCP server at `https://api.getfloo.com/mcp` with Wuwe's `http_client`, mirroring the `mcp_stdio_client` surface (`initialize`, `tools/list`, `tools/call`). Floo builds and runs production web apps with your agent (hosting, Postgres, auth, scheduled jobs, and storage, managed through MCP), so the example lists Floo's tools and can call one, for example `list_apps`:

```bash
FLOO_KEY=<your Floo API key> ./mcp_http_client_example list_apps
```

The key is read from the `FLOO_KEY` environment variable and sent as an `Authorization: Bearer` header on every request; the session id returned by `initialize` is echoed back on later requests when the server provides one. Adapt the URL, header, and client info to connect the same way to any other remote MCP server.

## Security and telemetry

`mcp_access_policy` can restrict tools and resources. `mcp_auth_context` carries host authentication data, and audit callbacks record access decisions.

Host events can be sent to:

- in-memory storage;
- JSON Lines;
- Prometheus text metrics;
- OpenTelemetry-style spans;
- fan-out sinks;
- the common Wuwe agent event sink.

## Knowledge integration

`knowledge_tool_provider` can be registered with `mcp_server` to expose `search_knowledge`. The example `knowledge_mcp_example.cpp` combines a scoped knowledge retriever, an MCP tool, and a cited resource.

See [Host compatibility](mcp-host-compatibility.md) for framing and configuration guidance.
