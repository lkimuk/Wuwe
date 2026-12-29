#pragma once

#include <QProcessEnvironment>
#include <QString>
#include <chrono>
#include <map>
#include <string>

namespace wuwe::runtime {

// Only settings that can be represented by process-wide proxy variables.
struct system_proxy {
  QString servers;
  QString bypass;
};

system_proxy local_system_proxy();

struct workspace_environment {
  std::map<std::string, std::string> variables;
  std::chrono::milliseconds maximum {std::chrono::minutes(30)};

  // Classification is a time hint, never an authorization decision.
  std::chrono::milliseconds timeout(const QString& command) const;
  static workspace_environment resolve(const QString& root, const QProcessEnvironment& parent,
    const system_proxy& proxy);
};

} // namespace wuwe::runtime
