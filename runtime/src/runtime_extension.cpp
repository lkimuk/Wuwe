#include "runtime_extension.hpp"

#include <wuwe/common/sha256.hpp>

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

void extension_registry::activate(composite_tool_provider& tools, const QString& data_directory,
  const QString& workspace, bool execution) const {
  for (const auto& extension : extensions()) {
    extension_context context(tools, data_directory, workspace, execution);
    extension->registerExtension(context);
  }
}

std::string extension_registry::digest() const {
  nlohmann::json value = nlohmann::json::array();
  for (const auto& manifest : manifests()) {
    value.push_back({ { "id", manifest.id }, { "name", manifest.name },
      { "version", manifest.version }, { "trusted", manifest.trusted } });
  }
  return common::sha256_hex(value.dump());
}

} // namespace wuwe::runtime
