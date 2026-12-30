#include "runtime_extension.hpp"

#include <wuwe/common/sha256.hpp>
#include <QDir>
#include <QFileInfo>
#include <QVariantMap>

#include <algorithm>
#include <stdexcept>

namespace wuwe::runtime {
namespace {
void validate_manifest(const extension_manifest& manifest) {
  if (manifest.id.empty() || manifest.name.empty() || manifest.version.empty())
    throw std::invalid_argument("Runtime extension manifest requires id, name and version");
}
}

void extension_registry::registerExtension(runtime_extension_ptr extension) {
  if (!extension) throw std::invalid_argument("Runtime extension cannot be null");
  const auto manifest = extension->manifest();
  validate_manifest(manifest);
  std::scoped_lock lock(mutex_);
  const auto found = std::find_if(extensions_.begin(), extensions_.end(), [&](const auto& item) {
    return item->manifest().id == manifest.id;
  });
  if (found != extensions_.end())
    throw std::invalid_argument("Duplicate Runtime extension: " + manifest.id);
  extensions_.push_back(std::move(extension));
}

bool extension_registry::unregisterExtension(const std::string& id) {
  std::scoped_lock lock(mutex_);
  const auto old_size = extensions_.size();
  std::erase_if(extensions_, [&](const auto& extension) { return extension->manifest().id == id; });
  return extensions_.size() != old_size;
}

std::vector<runtime_extension_ptr> extension_registry::extensions() const {
  std::scoped_lock lock(mutex_);
  return extensions_;
}

std::vector<extension_manifest> extension_registry::manifests() const {
  std::vector<extension_manifest> result;
  for (const auto& extension : extensions()) result.push_back(extension->manifest());
  return result;
}

std::vector<agent_profile> extension_registry::profiles() const {
  std::vector<agent_profile> result;
  for (const auto& extension : extensions()) {
    const auto manifest = extension->manifest();
    for (auto profile : extension->profiles()) {
      if (profile.id.empty()) throw std::invalid_argument("Extension profile requires id");
      profile.metadata["extension_id"] = manifest.id;
      result.push_back(std::move(profile));
    }
  }
  return result;
}

std::vector<extension_panel> extension_registry::panels() const {
  std::vector<extension_panel> result;
  for (const auto& extension : extensions()) {
    const auto manifest = extension->manifest();
    for (auto panel : extension->panels()) {
      if (panel.id.empty() || panel.qml_uri.empty())
        throw std::invalid_argument("Extension panel requires id and qml_uri");
      panel.metadata["extension_id"] = manifest.id;
      result.push_back(std::move(panel));
    }
  }
  return result;
}

std::vector<extension_command> extension_registry::commands() const {
  std::vector<extension_command> result;
  for (const auto& extension : extensions()) {
    const auto manifest = extension->manifest();
    for (auto command : extension->commands()) {
      if (command.id.empty() || command.title.empty())
        throw std::invalid_argument("Extension command requires id and title");
      command.id = manifest.id + "." + command.id;
      result.push_back(std::move(command));
    }
  }
  return result;
}

QVariantList extension_registry::panelModels() const {
  QVariantList result;
  for (const auto& panel : panels()) {
    QVariantMap item;
    item.insert("id", QString::fromStdString(panel.id));
    item.insert("title", QString::fromStdString(panel.title));
    item.insert("qmlUri", QString::fromStdString(panel.qml_uri));
    item.insert("metadata", QString::fromStdString(panel.metadata.dump()));
    result.push_back(item);
  }
  return result;
}

void extension_registry::activate(composite_tool_provider& tools, const QString& data_directory,
  const QString& workspace, bool execution, agent::skills::skill_registry* skills) const {
  agent::skills::skill_registry local_skills;
  auto& skill_registry = skills ? *skills : local_skills;
  for (const auto& extension : extensions()) {
    const auto manifest = extension->manifest();
    extension_permissions permissions = manifest.permissions;
    if (!manifest.trusted) {
      permissions.execution = false;
      permissions.network = false;
      permissions.workspace_write = false;
    }
    const auto domain = QDir(data_directory).filePath("extensions/" + QString::fromStdString(manifest.id));
    QDir().mkpath(domain);
    // An embedded package defaults to application trust. A non-trusted extension
    // must not acquire that trust by registering an embedded package directly.
    agent::skills::skill_registry staged;
    extension_context context(tools, data_directory, workspace,
      execution && permissions.execution, std::move(permissions), domain, manifest.trusted ? skill_registry : staged);
    extension->registerExtension(context);
    if (!manifest.trusted) {
      for (const auto& package : staged.snapshot().packages()) {
        auto provenance = package->provenance();
        provenance.trust = agent::core::content_trust_level::retrieved_untrusted;
        const auto registered = skill_registry.register_package(std::make_shared<agent::skills::skill_package>(
          package->manifest(), std::move(provenance), package->resources()));
        if (!registered) throw std::invalid_argument(registered.error.message);
      }
    }
  }
}

std::vector<agent::skills::skill_load_result> extension_registry::loadSkills(
  const QString& root, const QString& relative_path, agent::skills::skill_registry& skills) const {
  std::vector<agent::skills::skill_load_result> results;
  for (const auto& extension : extensions()) {
    const auto manifest = extension->manifest();
    if (manifest.skill_root.empty()) continue;
    const auto package_root = QDir(root).filePath(QString::fromStdString(manifest.skill_root));
    agent::skills::directory_skill_loader loader({
      .root = QFileInfo(package_root).filesystemFilePath(),
      .trust = manifest.trusted ? agent::core::content_trust_level::application_trusted
                                : agent::core::content_trust_level::retrieved_untrusted,
    });
    auto result = loader.load(relative_path.toStdString());
    results.push_back(result);
    if (result) {
      auto registered = skills.register_package(result.package);
      if (!registered) results.back().message = registered.error.message;
    }
  }
  return results;
}

std::string extension_registry::digest() const {
  nlohmann::json value = nlohmann::json::array();
  for (const auto& manifest : manifests()) {
    value.push_back({ { "id", manifest.id }, { "name", manifest.name },
      { "version", manifest.version }, { "trusted", manifest.trusted },
      { "skill_root", manifest.skill_root },
      { "permissions", { { "workspace_read", manifest.permissions.workspace_read },
          { "workspace_write", manifest.permissions.workspace_write },
          { "execution", manifest.permissions.execution }, { "network", manifest.permissions.network } } } });
  }
  return common::sha256_hex(value.dump());
}

} // namespace wuwe::runtime
