#pragma once

#include "runtime_backend.hpp"
#include <QString>

namespace wuwe::runtime {
// The caller holds an exclusive lock on the application data directory.
std::shared_ptr<backend> desktop_backend(const QString& directory, const QString& workspace = {}, bool execution = false);
} // namespace wuwe::runtime
