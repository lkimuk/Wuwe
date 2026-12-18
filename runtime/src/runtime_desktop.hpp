#pragma once

#include "runtime_backend.hpp"
#include "runtime_extension.hpp"
#include <wuwe/agent/skills/skill_registry.hpp>
#include <QString>

namespace wuwe::runtime {
// The caller holds an exclusive lock on the application data directory.
// Extensions are activated once while the Host tool scope is built.
std::shared_ptr<backend> desktop_backend(const QString& directory, const QString& workspace = {},
  bool execution = false, const extension_registry* extensions = nullptr,
  agent::skills::skill_registry* skills = nullptr);
} // namespace wuwe::runtime
