#include "runtime_desktop.hpp"
#include "runtime_settings.hpp"
#include "runtime_services.hpp"
#include "runtime_workspace.hpp"
#include "runtime_agent_host_service.hpp"
#include <algorithm>
#include <stdexcept>
#include <QDateTime>
#include <QDir>
#include <QTimeZone>
#include <wuwe/agent/llm/llm_provider_factory.h>
#include <wuwe/agent/llm/llm_provider_registry.h>
#include <wuwe/agent/runtime/interaction_tools.hpp>
#include <wuwe/agent/runtime/sqlite_agent_run_store.hpp>
#include <wuwe/common/sha256.hpp>

namespace wuwe::runtime {
namespace {
class desktop_tools {
public:
  std::vector<agent::tools::tool_descriptor> descriptors() const {
    using namespace agent::tools;
    const nlohmann::json empty = { { "type", "object" },
      { "properties", nlohmann::json::object() },
      { "additionalProperties", false } };
    return { { .name = "utc_time",
               .description = "Get the current UTC date and time in ISO 8601.",
               .input_schema = empty },
      { .name = "local_time",
        .description = "Share this computer's local time and time zone with the model.",
        .input_schema = empty,
        .side_effect = tool_side_effect::read,
        .approval = tool_approval_mode::always },
      { .name = "sha256_text",
        .description = "Compute the SHA-256 digest of UTF-8 text.",
        .input_schema = { { "type", "object" },
          { "properties", { { "text", { { "type", "string" }, { "maxLength", 65536 } } } } },
          { "required", { "text" } },
          { "additionalProperties", false } },
        .idempotency = tool_idempotency::idempotent } };
  }

  llm_tool_result invoke(const agent::tools::tool_invocation& call) const {
    if (call.name == "utc_time")
      return { .content = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString() };
    if (call.name == "local_time")
      return { .content = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString() + " " +
                          QTimeZone::systemTimeZoneId().toStdString() };
    if (call.name == "sha256_text")
      return { .content = common::sha256_hex(
                 nlohmann::json::parse(call.arguments_json).at("text").get<std::string>()) };
    return { .error_code = std::make_error_code(std::errc::function_not_supported) };
  }
};
} // namespace

std::shared_ptr<backend> desktop_backend(const QString& directory, const QString& workspace, bool execution,
  const extension_registry* extensions, agent::skills::skill_registry* skills) {
  return configured_backend(provider_settings::environment(), directory, workspace, execution, extensions, skills);
}

std::shared_ptr<backend> configured_backend(const provider_settings& settings, const QString& directory,
  const QString& workspace, bool execution, const extension_registry* extensions,
  agent::skills::skill_registry* skills) {
  return configured_backend(settings, directory, workspace,
    execution ? workspace_catalog::legacy_commands : workspace_catalog::legacy_files, extensions, skills);
}

static std::shared_ptr<llm_client> configured_client(const provider_settings& settings, std::string& identity) {
  if (!settings.validationError().isEmpty()) return {};
  const auto provider = settings.provider.toStdString();
  const auto model = settings.model.toStdString();
  const auto* info = find_llm_provider(provider);
  llm_client_config config;
  config.model = model;
  config.base_url = settings.endpoint.toStdString();
  config.load_api_key_from_environment = false;
  config.require_api_key = settings.needsKey();
  config.api_key = settings.resolveKey().toStdString();
  if ((config.require_api_key || !settings.protectedKey.isEmpty()) && config.api_key.empty()) return {};
  config = normalize_llm_client_config(*info, std::move(config));
  // Custom gateways have no model capability catalogue. The Chat Completions
  // transport supports image_url; let the explicitly selected model decide.
  if (provider == "OpenAICompatible") config.capabilities_override->multimodal_input = true;
  identity =
    common::sha256_hex(nlohmann::json::array({ provider, model, config.base_url }).dump());
  if (!settings.analysisModel.isEmpty() || !settings.protectedKey.isEmpty())
    identity = common::sha256_hex(nlohmann::json::array({identity, settings.analysisModel.toStdString(),
      settings.profileId.toStdString(), settings.protectedKey.toStdString()}).dump());
  // Bind the store to the exact key handed to the client, not a second environment read.
  // Version anonymous access too: legacy identities did not distinguish it from a keyed run.
  if (settings.protectedKey.isEmpty() && !settings.keyVariable().isEmpty())
    identity = common::sha256_hex(identity + ":auth-v1:" + common::sha256_hex(config.api_key));
  return make_llm_client(provider, std::move(config));
}

std::shared_ptr<llm_client> preview_client(const provider_settings& settings) {
  std::string identity;
  return configured_client(settings, identity);
}

std::shared_ptr<backend> configured_backend(const provider_settings& settings, const QString& directory,
  const QString& workspace, workspace_catalog catalog, const extension_registry* extensions,
  agent::skills::skill_registry* skills) {
  std::string identity;
  auto client = configured_client(settings, identity);
  if (!client)
    return std::make_shared<unavailable_backend>();
  auto tools = compose_tool_providers(std::make_shared<desktop_tools>());
  std::string scope;
  if (!workspace.isEmpty()) {
    scope = register_workspace(*tools, directory, workspace, catalog);
    identity = common::sha256_hex(identity + scope);
  }
  // Snapshot provenance before extensions or services can add tools, especially
  // when the built-in Python interpreter is not configured.
  const bool use_policy = !workspace.isEmpty() && has_workspace_policy(catalog);
  const auto builtins = use_policy ? tools->descriptors() : std::vector<agent::tools::tool_descriptor>{};
  if (extensions) {
    extensions->activate(*tools, directory, workspace, catalog == workspace_catalog::legacy_commands, skills);
    identity = common::sha256_hex(identity + extensions->digest() + workspace_digest(*tools, catalog));
  }
  const auto services = register_services(*tools, directory);
  if (!services.empty()) identity = common::sha256_hex(identity + services + workspace_digest(*tools, catalog));
  // Composite providers resolve duplicates in registration order. Never let a
  // regular extension/service silently replace a human-only control transfer.
  const auto interactions = std::make_shared<agent::runtime::interaction_tools>();
  const auto catalogTools = tools->descriptors();
  for (const auto& control : interactions->descriptors()) {
    if (std::any_of(catalogTools.begin(), catalogTools.end(),
          [&](const auto& tool) { return tool.name == control.name; }))
      throw std::invalid_argument("Reserved human interaction tool: " + control.name);
  }
  const auto path =
    QDir(directory).filePath("runs-" + QString::fromStdString(identity) + ".sqlite");
  auto store =
    std::make_shared<agent::runtime::sqlite_agent_run_store>(QFileInfo(path).filesystemFilePath());
  // These control transfers do not grant project capabilities. Add them after
  // computing the workspace identity so existing pending runs stay recoverable.
  tools->add(interactions);
  auto approvals = use_policy ? workspace_approvals(*tools, builtins) : nullptr;
  // Project work spans multiple tool rounds even without MCP or knowledge services.
  const bool project = !workspace.isEmpty() &&
    (catalog == workspace_catalog::current || catalog == workspace_catalog::legacy_developer_path);
  const auto rounds = (project || services.empty()) ? 4u : 8u;
  agent_host_options options{
    .max_tool_rounds = rounds,
    .max_tool_round_windows = project ? 8u : 1u,
    .analysis_model = settings.analysisModel.toStdString(),
    .skill_directory = directory.toStdString(),
    .planning = {.enabled = true},
  };
  auto service = std::make_shared<agent_host_service>(std::move(options), client, tools, approvals, store);
  return std::make_shared<host_backend>(service,
    agent::core::agent_execution_context {
      .application_id = "wuwe-runtime", .workspace_id = scope, .agent_id = identity },
    context_profile{std::move(client), QDir(directory).filePath("desktop.ini").toStdString(),
      settings.contextKey(), settings.contextWindow()});
}
} // namespace wuwe::runtime
