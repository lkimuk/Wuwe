#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <nlohmann/json.hpp>
#include <wuwe/agent/tools/tool.hpp>
#include <wuwe/agent/skills/skill_registry.hpp>
#include <wuwe/agent/skills/directory_skill_loader.hpp>

#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace wuwe::runtime {

struct extension_permissions {
  bool workspace_read { true };
  bool workspace_write { false };
  bool execution { false };
  bool network { false };
};

struct extension_manifest {
  std::string id;
  std::string name;
  std::string version;
  std::string description;
  extension_permissions permissions;
  std::string skill_root;
  bool trusted { false };
};

struct agent_profile {
  std::string id;
  std::string display_name;
  std::string system_prompt;
  nlohmann::json metadata = nlohmann::json::object();
};

struct extension_panel {
  std::string id;
  std::string title;
  std::string qml_uri;
  nlohmann::json metadata = nlohmann::json::object();
};

struct extension_command {
  std::string id;
  std::string title;
  std::string description;
  bool requires_workspace { false };
};

class extension_context final {
public:
  composite_tool_provider& tools() noexcept { return tools_; }
  const QString& dataDirectory() const noexcept { return data_directory_; }
  const QString& workspace() const noexcept { return workspace_; }
  bool executionEnabled() const noexcept { return execution_; }
  const extension_permissions& permissions() const noexcept { return permissions_; }
  const QString& domainDataDirectory() const noexcept { return domain_data_directory_; }
  agent::skills::skill_registry& skills() noexcept { return skills_; }

private:
  friend class extension_registry;
  extension_context(composite_tool_provider& tools, QString data_directory,
    QString workspace, bool execution, extension_permissions permissions,
    QString domain_data_directory, agent::skills::skill_registry& skills)
      : tools_(tools), data_directory_(std::move(data_directory)),
        workspace_(std::move(workspace)), execution_(execution),
        permissions_(std::move(permissions)), domain_data_directory_(std::move(domain_data_directory)),
        skills_(skills) {}

  composite_tool_provider& tools_;
  QString data_directory_;
  QString workspace_;
  bool execution_ { false };
  extension_permissions permissions_;
  QString domain_data_directory_;
  agent::skills::skill_registry& skills_;
};

class runtime_extension {
public:
  virtual ~runtime_extension() = default;
  virtual extension_manifest manifest() const = 0;
  virtual void registerExtension(extension_context& context) = 0;
  virtual std::vector<agent_profile> profiles() const { return {}; }
  virtual std::vector<extension_panel> panels() const { return {}; }
  virtual std::vector<extension_command> commands() const { return {}; }
};

using runtime_extension_ptr = std::shared_ptr<runtime_extension>;

class extension_registry final {
public:
  void registerExtension(runtime_extension_ptr extension);
  bool unregisterExtension(const std::string& id);
  std::vector<runtime_extension_ptr> extensions() const;
  std::vector<extension_manifest> manifests() const;
  std::vector<agent_profile> profiles() const;
  std::vector<extension_panel> panels() const;
  std::vector<extension_command> commands() const;
  QVariantList panelModels() const;

  std::vector<agent::skills::skill_load_result> loadSkills(
    const QString& root, const QString& relative_path, agent::skills::skill_registry& skills) const;

  // Activates all registered extensions into one Host tool scope. Extensions
  // are invoked in registration order and cannot replace another extension's
  // descriptor without an explicit conflict error from the tool catalog.
  void activate(composite_tool_provider& tools, const QString& data_directory,
    const QString& workspace, bool execution, agent::skills::skill_registry* skills = nullptr) const;

  [[nodiscard]] std::string digest() const;

private:
  mutable std::mutex mutex_;
  std::vector<runtime_extension_ptr> extensions_;
};

} // namespace wuwe::runtime
