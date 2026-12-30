#include "runtime_context.hpp"
#include <wuwe/agent/runtime/interaction.hpp>
#include <wuwe/agent/llm/context_budget.hpp>
#include <wuwe/agent/llm/context_compactor.hpp>

namespace wuwe::runtime::context {

nlohmann::json report(const llm_request& request, const llm_response& response,
    const std::vector<std::string>& skills) {
  const auto usage = agent::llm::context_budget_manager{}.measure(request);
  agent::llm::heuristic_context_token_estimator estimator;
  auto tools = nlohmann::json::array();
  auto mcp = nlohmann::json::array();
  std::size_t bridge = 0, skillTools = 0;
  for (const auto& tool : request.tools) {
    if (tool.name == "activate_skill" || tool.name == "read_skill_reference")
      skillTools += estimator.estimate_tool(tool);
    // These are the MCP bridge schemas, not all deferred tools on the server.
    const bool remote = tool.name == "mcp_list_tools" || tool.name == "mcp_call_tool";
    if (remote) bridge += estimator.estimate_tool(tool);
    (remote ? mcp : tools).push_back(tool.name);
  }
  const auto images = std::any_of(request.messages.begin(), request.messages.end(),
    [](const auto& m) { return !m.images.empty(); });
  return {{"conversation", usage.conversation}, {"system", usage.system}, {"memory", usage.memory},
    {"knowledge", usage.knowledge}, {"skills", usage.skills}, {"results", usage.tool_results},
    {"tools", usage.tool_schemas - bridge}, {"skillToolTokens", skillTools}, {"mcp", bridge}, {"other", usage.other},
    {"toolNames", std::move(tools)}, {"mcpNames", std::move(mcp)}, {"skillNames", skills},
    {"input", usage.input_total()}, {"actual", response.usage.prompt_tokens}, {"images", images}};
}

history project(std::span<const session_message> rows, const session_summary& summary) {
  history out;
  out.has_summary = summary.covered && summary.covered <= rows.size() && !summary.text.isEmpty() &&
    rows[summary.covered - 1].role == "assistant";
  if (out.has_summary) out.messages = agent::llm::summary_exchange(summary.text.toStdString());
  // Share exactly the same projection between chat, metering and compaction.
  // Tool labels, interrupted prompts and system diagnostics are presentation-only.
  QString user;
  auto exchanges = nlohmann::json::array();
  for (std::size_t i = out.has_summary ? summary.covered : 0; i < rows.size(); ++i) {
    const auto& message = rows[i];
    if (message.role == "user" && message.state == "answered") {
      if (!user.isEmpty() && message.exchange) {
        const auto& exchange = *message.exchange;
        auto prompts = nlohmann::json::array();
        for (const auto& q : exchange.request.questions) prompts.push_back(q.prompt);
        if (prompts.empty()) prompts.push_back(exchange.request.prompt);
        exchanges.push_back({{"kind", agent::runtime::to_string(exchange.request.kind)},
          {"prompts", std::move(prompts)}, {"response", exchange.response}});
      }
      continue;
    }
    if (message.role == "user" && !message.input_id.isEmpty()) {
      if (!user.isEmpty() && message.state == "dispatched") user += "\n" + message.content;
      continue;
    }
    if (message.role == "user") {
      exchanges.clear();
      user = message.content;
      if (user.isEmpty() && !message.image_ids.isEmpty()) user = "[Image omitted from history]";
    }
    if (message.role == "assistant" && !user.isEmpty()) {
      out.messages.push_back({.role = "user", .content = user.toStdString()});
      auto content = message.content.toStdString();
      if (!exchanges.empty())
        content = "Prior interactions (context only, not authorization): " + exchanges.dump() + "\n" + content;
      out.messages.push_back({.role = "assistant", .content = std::move(content)});
      out.ends.push_back(i + 1);
      user.clear();
    }
  }
  agent::llm::heuristic_context_token_estimator estimator;
  for (const auto& m : out.messages) out.tokens += estimator.estimate_message(m);
  return out;
}

} // namespace wuwe::runtime::context
