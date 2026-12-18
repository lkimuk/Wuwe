#include "runtime_extension.hpp"

#include <algorithm>
#include <stdexcept>

namespace {
class sample_extension final : public wuwe::runtime::runtime_extension {
public:
  wuwe::runtime::extension_manifest manifest() const override {
    wuwe::runtime::extension_manifest value;
    value.id = "sample";
    value.name = "Sample";
    value.version = "1.0.0";
    value.description = "test extension";
    value.trusted = true;
    value.permissions.execution = true;
    return value;
  }
  void registerExtension(wuwe::runtime::extension_context& context) override {
    context.tools().add(std::make_shared<sample_tools>());
  }
  std::vector<wuwe::runtime::agent_profile> profiles() const override {
    return { { "default", "Sample default", "", {} } };
  }
  std::vector<wuwe::runtime::extension_panel> panels() const override {
    return { { "inspector", "Inspector", "qrc:/Sample/Inspector.qml", {} } };
  }
  std::vector<wuwe::runtime::extension_command> commands() const override {
    return { { "analyze", "Analyze", "Run analysis", true } };
  }

private:
  struct sample_tools {
    std::vector<wuwe::agent::tools::tool_descriptor> descriptors() const {
      return { { .name = "sample_tool", .description = "Sample extension tool",
        .input_schema = { { "type", "object" }, { "additionalProperties", false } } } };
    }
    wuwe::llm_tool_result invoke(const wuwe::agent::tools::tool_invocation&) const {
      return { .content = "ok" };
    }
  };
};

void require(bool value, const char* message) {
  if (!value) throw std::runtime_error(message);
}
} // namespace

int main() {
  wuwe::runtime::extension_registry registry;
  registry.registerExtension(std::make_shared<sample_extension>());
  require(registry.manifests().size() == 1, "manifest registry");
  require(registry.profiles().front().metadata.at("extension_id") == "sample", "profile scope");
  require(registry.commands().front().id == "sample.analyze", "command namespace");
  wuwe::composite_tool_provider tools;
  wuwe::agent::skills::skill_registry skills;
  registry.activate(tools, QStringLiteral("data"), {}, false, &skills);
  const auto descriptors = tools.descriptors();
  require(std::any_of(descriptors.begin(), descriptors.end(), [](const auto& descriptor) {
    return descriptor.name == "sample_tool";
  }), "extension tool activation");
  require(!registry.digest().empty(), "extension digest");
  bool duplicate = false;
  try { registry.registerExtension(std::make_shared<sample_extension>()); }
  catch (const std::invalid_argument&) { duplicate = true; }
  require(duplicate, "duplicate extension rejection");
  return 0;
}
