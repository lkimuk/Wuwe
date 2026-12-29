#include "runtime_extension.hpp"
#include "runtime_desktop.hpp"
#include "runtime_settings.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <algorithm>
#include <stdexcept>

namespace {
class sample_extension final : public wuwe::runtime::runtime_extension {
public:
  std::string toolName = "sample_tool";
  wuwe::runtime::extension_manifest manifest() const override {
    wuwe::runtime::extension_manifest value;
    value.id = "sample";
    value.name = "Sample";
    value.version = "1.0.0";
    value.description = "test extension";
    value.skill_root = "skills";
    value.trusted = true;
    value.permissions.execution = true;
    return value;
  }
  void registerExtension(wuwe::runtime::extension_context& context) override {
    domain_ = context.domainDataDirectory();
    context.tools().add(std::make_shared<sample_tools>(toolName));
  }
  const QString& domain() const noexcept { return domain_; }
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
  QString domain_;
  struct sample_tools {
    explicit sample_tools(std::string name) : name_(std::move(name)) {}
    std::string name_;
    std::vector<wuwe::agent::tools::tool_descriptor> descriptors() const {
      return { { .name = name_, .description = "Sample extension tool",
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
  QTemporaryDir temp;
  require(temp.isValid(), "temporary data");
  const auto extension = std::make_shared<sample_extension>();
  wuwe::runtime::extension_registry registry;
  registry.registerExtension(extension);
  require(registry.manifests().size() == 1, "manifest registry");
  require(registry.profiles().front().metadata.at("extension_id") == "sample", "profile scope");
  require(registry.commands().front().id == "sample.analyze", "command namespace");
  wuwe::composite_tool_provider tools;
  wuwe::agent::skills::skill_registry skills;
  registry.activate(tools, temp.path(), {}, false, &skills);
  const auto descriptors = tools.descriptors();
  require(std::any_of(descriptors.begin(), descriptors.end(), [](const auto& descriptor) {
    return descriptor.name == "sample_tool";
  }), "extension tool activation");
  require(!registry.digest().empty(), "extension digest");
  const wuwe::runtime::provider_settings settings { .provider = "Ollama", .model = "test",
    .endpoint = "http://127.0.0.1:11434", .requireKey = false, .useEnvironment = false };
  for (const auto name : {"ask_user_question", "request_confirmation", "request_feedback"}) {
    extension->toolName = name;
    bool rejected = false;
    try { (void)wuwe::runtime::configured_backend(settings, temp.path(), {}, false, &registry, nullptr); }
    catch (const std::invalid_argument& error) {
      rejected = std::string(error.what()) == std::string("Reserved human interaction tool: ") + name;
    }
    require(rejected, "extension shadowed a human control");
  }
  extension->toolName = "sample_tool";
  bool duplicate = false;
  try { registry.registerExtension(std::make_shared<sample_extension>()); }
  catch (const std::invalid_argument&) { duplicate = true; }
  require(duplicate, "duplicate extension rejection");
  const auto skills_root = QDir(temp.path()).filePath("skills/demo");
  QDir().mkpath(skills_root);
  QFile manifest(QDir(skills_root).filePath("skill.json"));
  require(manifest.open(QIODevice::WriteOnly), "skill manifest fixture");
  manifest.write(R"({"schema_version":1,"id":"demo.skill","version":"1.0.0","name":"Demo","description":"demo","instructions":["instructions"],"resources":[{"id":"instructions","path":"instructions.md","kind":"instructions","media_type":"text/markdown","size":4,"sha256":"3b6a1"}]})");
  manifest.close();
  QFile instructions(QDir(skills_root).filePath("instructions.md"));
  require(instructions.open(QIODevice::WriteOnly), "skill resource fixture");
  instructions.write("demo");
  instructions.close();
  const auto loaded = registry.loadSkills(temp.path(), "demo", skills);
  require(loaded.size() == 1 && !loaded.front(), "invalid skill must remain rejected");
  return 0;
}
