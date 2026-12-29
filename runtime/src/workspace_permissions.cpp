#include "runtime_workspace.hpp"
#include <map>
#include <set>
#include <string>

namespace wuwe::runtime {
namespace {
class workspace_approval_service final : public agent::approval::approval_service {
public:
  workspace_approval_service(const composite_tool_provider& tools,
    const std::vector<agent::tools::tool_descriptor>& builtins) {
    for (const auto& tool : tools.descriptors()) descriptions_.emplace(tool.name, tool.description);
    for (const auto& tool : builtins) {
      const auto& name = tool.name;
      if (name == "run_shell" || name == "run_process" || name == "run_python_snippet")
        commands_.insert(name);
    }
  }

  agent::approval::approval_decision decide(const agent::approval::approval_request& request) override {
    using decision = agent::approval::approval_decision_kind;
    const auto& attributes = request.metadata;
    const auto name = attributes.find("tool_name");
    if (name == attributes.end() || !descriptions_.contains(name->second))
      return { .kind = decision::denied, .reason = "Unknown workspace tool" };

    // Only the Host's durable execution context selects Auto. Neither the
    // prompt, tool arguments nor a model-provided description is authoritative.
    const auto mode = attributes.find(std::string("context.metadata.") + workspace_mode_key);
    if (mode != attributes.end() &&
        ((automatic_edits(mode->second) && project_edit(name->second)) ||
         (mode->second == auto_commands_mode && commands_.contains(name->second))))
      return { .kind = decision::approved };
    return { .kind = decision::needs_manual_review, .reason = descriptions_.at(name->second) };
  }

private:
  std::map<std::string, std::string> descriptions_;
  std::set<std::string> commands_;
};
} // namespace

std::shared_ptr<agent::approval::approval_service> workspace_approvals(const composite_tool_provider& tools,
  const std::vector<agent::tools::tool_descriptor>& builtins) {
  return std::make_shared<workspace_approval_service>(tools, builtins);
}
} // namespace wuwe::runtime
