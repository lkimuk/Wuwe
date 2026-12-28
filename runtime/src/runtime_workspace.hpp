#pragma once

#include <QString>
#include <wuwe/agent/tools/tool.hpp>

namespace wuwe::runtime {
// Register an immutable catalog on a single desktop Host. Returns the scope
// fingerprint used to isolate durable continuations across policy changes.
std::string register_workspace(composite_tool_provider& tools, const QString& data_directory,
  const QString& root, bool execution);
} // namespace wuwe::runtime
