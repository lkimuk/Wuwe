#pragma once

#include "workspace_permissions.hpp"
#include <QString>
#include <filesystem>
#include <vector>
#include <wuwe/agent/tools/tool.hpp>
#include <wuwe/agent/approval/approval_service.hpp>

namespace wuwe::runtime {
std::filesystem::path checked_path(const std::filesystem::path& root, const std::string& relative);
// Catalogs identify a tool contract, never the permission choice of a chat.
std::string register_workspace(composite_tool_provider& tools, const QString& data_directory,
  const QString& root, workspace_catalog catalog = workspace_catalog::current);
std::string workspace_digest(const composite_tool_provider& tools, workspace_catalog catalog);
std::shared_ptr<agent::approval::approval_service> workspace_approvals(const composite_tool_provider& tools,
  const std::vector<agent::tools::tool_descriptor>& builtins);
} // namespace wuwe::runtime
