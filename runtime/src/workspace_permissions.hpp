#pragma once

#include <string_view>

namespace wuwe::runtime {

// A per-run decision, never a tool catalog selector.
enum class workspace_mode { manual, automatic };

// Only current is used for new desktop runs. Other catalogs preserve old
// Host identities for recovery or explicitly restricted SDK consumers.
enum class workspace_catalog {
  current, legacy_files, legacy_commands, legacy_auto, legacy_system_path, legacy_developer_path
};

constexpr bool has_workspace_policy(workspace_catalog catalog) noexcept {
  return catalog == workspace_catalog::current || catalog == workspace_catalog::legacy_developer_path ||
    catalog == workspace_catalog::legacy_system_path;
}

inline constexpr char workspace_mode_key[] = "runtime.workspaceMode";
// Persisted runs with the original "auto" snapshot granted edits only.
inline constexpr char auto_commands_mode[] = "auto_commands";

constexpr bool automatic_edits(std::string_view mode) noexcept {
  return mode == "auto" || mode == auto_commands_mode;
}

constexpr bool project_edit(std::string_view name) noexcept {
  return name == "write_file" || name == "replace_text" || name == "create_directory";
}

} // namespace wuwe::runtime
