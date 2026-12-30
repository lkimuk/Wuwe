#pragma once

#include <map>
#include <memory>
#include <QString>
#include <QVariantMap>
#include <wuwe/agent/llm/llm_types.h>
#include <wuwe/agent/skills/skill_activation.hpp>

namespace wuwe::runtime::skills {
namespace sdk = agent::skills;
using Package = sdk::skill_package_ptr;
inline constexpr auto binding_key = "wuwe.runtime.skill_packages";
inline constexpr auto fingerprint_key = "wuwe.runtime.skill_fingerprint";

// Authoring format: a small, single-line front matter subset, not a YAML interpreter.
QVariantMap parseMarkdown(QString text, const QString& fallback);
QString markdown(const QVariantMap& draft);
Package build(
  const QVariantMap& draft, const QString& id, const QString& version, bool trusted = false);
QVariantMap describe(const Package& package);
// Estimated first-turn cost including the run-local reference tool, not its files.
std::size_t entryTokens(const Package& package);
Package readFolder(const QString& root, const QString& relative, const QString& id);
QStringList folders(const QString& root, const QString& relative);
QString readMarkdown(const QString& path);

// Keys are SHA-256 of the entire frozen representation including the trust decision.
QString freeze(const QString& directory, const Package& package);
Package thaw(const QString& directory, const QString& key);
// A run-local reader. Durable tool results contain only reference names; the
// provider-facing copy resolves them against this activation's pinned bytes.
struct reference_reader {
  static constexpr auto name = "read_skill_reference";
  std::map<std::string, std::string> files;
  [[nodiscard]] std::vector<agent::tools::tool_descriptor> descriptors() const;
  [[nodiscard]] llm_tool_result invoke(const agent::tools::tool_invocation& call) const;
  void expand(llm_request& request) const;
};

struct activation {
  std::shared_ptr<const reference_reader> reader;
  std::vector<chat_message> instructions;
  std::vector<std::string> tools;
  bool restricted = false;
  std::vector<std::string> instruction_names;
};
activation activate(const QString& directory, agent::core::agent_execution_context& context,
  const std::vector<agent::tools::tool_descriptor>& tools, bool resume);
} // namespace wuwe::runtime::skills
