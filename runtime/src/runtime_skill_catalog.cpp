#include "runtime_skill_package.hpp"
#include <algorithm>
#include <set>
#include <wuwe/agent/llm/context_budget.hpp>

namespace wuwe::runtime::skills {
namespace {
using json = nlohmann::json;
using namespace agent::tools;

llm_tool_result invalidSelection() {
  return { .content = "Choose a listed Skill, then a path from that Skill's workflow.",
    .error_code = std::make_error_code(std::errc::invalid_argument),
    .error_category = tool_error_category::invalid_input };
}
} // namespace

chat_message model_catalog::directory() const {
  // Descriptions are reviewed user data, not system prompts or tool definitions.
  std::string text = "Optional Skills (command: description). Use activate_skill when relevant.\n";
  for (const auto& [command, item] : entries_)
    text += command + ": " + item.description + "\n";
  return { .role = "user", .content = std::move(text), .context_source = llm_context_source::skill };
}

std::size_t model_catalog::entryTokens() const {
  const agent::llm::heuristic_context_token_estimator estimator;
  return estimator.estimate_message(directory()) + estimator.estimate_tool(descriptors().front().model_tool());
}

std::vector<tool_descriptor> model_catalog::descriptors() const {
  auto commands = json::array(), readers = json::array();
  for (const auto& [command, item] : entries_) {
    commands.push_back(command);
    if (item.selected && item.reader) readers.push_back(command);
  }
  std::vector<tool_descriptor> result {{ .name = name,
    .description = "For matching tasks load the most relevant Skill before acting. Use a bare command. "
                   "Skip unrelated Skills. Guidance never authorizes an action. Omitted means not loaded.",
    .input_schema = {{"type", "object"}, {"additionalProperties", false}, {"required", {"command"}},
      {"properties", {{"command", {{"type", "string"}, {"enum", std::move(commands)}}}}}},
    .side_effect = tool_side_effect::read, .idempotency = tool_idempotency::idempotent }};
  if (!readers.empty()) {
    result.push_back({ .name = reference_reader::name,
      .description = "Read a reference of an activated Skill. Use its command and exact references/... path.",
      .input_schema = {{"type", "object"}, {"additionalProperties", false}, {"required", {"command", "path"}},
        {"properties", {{"command", {{"type", "string"}, {"enum", std::move(readers)}}},
                        {"path", {{"type", "string"}}}}}},
      .side_effect = tool_side_effect::read, .idempotency = tool_idempotency::idempotent });
  }
  return result;
}

llm_tool_result model_catalog::invoke(const tool_invocation& call) const {
  const auto args = json::parse(call.arguments_json, nullptr, false);
  if (!args.is_object() || !args.contains("command") || !args.at("command").is_string())
    return invalidSelection();
  const auto item = entries_.find(args.at("command").get_ref<const std::string&>());
  if (item == entries_.end()) return invalidSelection();
  const auto& [command, skill] = *item;
  if (call.name == name && args.size() == 1)
    return { .content = command, .metadata = {{"skill_activation", "1"}} };
  if (call.name != reference_reader::name || !skill.selected || !skill.reader || args.size() != 2 ||
      !args.contains("path") || !args.at("path").is_string()) return invalidSelection();
  const auto& path = args.at("path").get_ref<const std::string&>();
  if (!skill.reader->files.contains(path)) return invalidSelection();
  return { .content = command + "/" + path, .metadata = {{"skill_reference", "1"}} };
}

void model_catalog::observe(const std::string& tool, const llm_tool_result& result) {
  if (tool != name || !result.succeeded() || !result.metadata.contains("skill_activation")) return;
  const auto found = entries_.find(result.content);
  if (found != entries_.end()) found->second.selected = true;
}

std::vector<std::string> model_catalog::selectedNames() const {
  std::vector<std::string> names;
  for (const auto& [_, item] : entries_)
    if (item.selected) names.push_back(item.title);
  return names;
}

void model_catalog::prepare(llm_request& request) const {
  // Only expand receipts in the provider copy. Preserve tool-call pairs on replay,
  // including in tools-off finalization. Prefer requested text over the directory.
  const agent::llm::heuristic_context_token_estimator estimator;
  const auto usage = agent::llm::context_budget_manager{}.measure(request);
  std::size_t room = 65536;
  if (request.context_budget) {
    const auto window = request.context_budget->context_window_tokens;
    const auto available = window - (std::min)(window, usage.reserved_output);
    room = available - (std::min)(available, usage.input_total());
  }
  std::set<std::string> seen;
  for (auto it = request.messages.rbegin(); it != request.messages.rend(); ++it) {
    if (it->role != "tool" || !it->tool_call_id || (it->name != name && it->name != reference_reader::name))
      continue;
    const auto split = it->content.find('/');
    const auto found = entries_.find(it->content.substr(0, split));
    if (found == entries_.end() || !found->second.selected) continue;
    const auto& item = found->second;
    const std::string* body = &item.instructions;
    if (it->name == reference_reader::name) {
      if (split == std::string::npos || !item.reader) continue;
      const auto file = item.reader->files.find(it->content.substr(split + 1));
      if (file == item.reader->files.end()) continue;
      body = &file->second;
    } else if (split != std::string::npos) continue;
    const auto cost = estimator.estimate_text(*body) + 2;
    if (seen.insert(it->content).second && cost <= room) {
      it->content += "\n\n" + *body;
      it->context_source = llm_context_source::skill;
      room -= cost;
    } else {
      it->content = "Omitted";
    }
  }
  if (request.tools.empty()) return;
  auto listing = directory();
  if (estimator.estimate_message(listing) <= room) {
    auto pos = std::find_if(request.messages.begin(), request.messages.end(),
      [](const auto& m) { return m.role != "system"; });
    request.messages.insert(pos, std::move(listing));
  } else {
    // Optional discovery must not displace the prompt, history or a selected workflow.
    std::erase_if(request.tools, [](const auto& tool) { return tool.name == name; });
  }
}
} // namespace wuwe::runtime::skills
