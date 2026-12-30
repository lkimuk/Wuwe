#pragma once

#include "runtime_backend.hpp"
#include "workspace_permissions.hpp"
#include "runtime_extension.hpp"
#include <wuwe/agent/skills/skill_registry.hpp>
#include <QString>

namespace wuwe { class llm_client; }
namespace wuwe::runtime {
struct provider_settings;
std::shared_ptr<llm_client> preview_client(const provider_settings& settings);
std::shared_ptr<backend> configured_backend(const provider_settings& settings, const QString& directory,
  const QString& workspace, workspace_catalog catalog, const extension_registry* extensions,
  agent::skills::skill_registry* skills);
// Existing consumers keep their explicit files-only or commands catalog.
std::shared_ptr<backend> configured_backend(const provider_settings& settings, const QString& directory,
  const QString& workspace, bool execution, const extension_registry* extensions,
  agent::skills::skill_registry* skills);

// The caller holds an exclusive lock on the application data directory.
// Extensions are activated once while the Host tool scope is built.
std::shared_ptr<backend> desktop_backend(const QString& directory, const QString& workspace = {},
  bool execution = false, const extension_registry* extensions = nullptr,
  agent::skills::skill_registry* skills = nullptr);
} // namespace wuwe::runtime
