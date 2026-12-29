#pragma once

#include <wuwe/agent/runtime/interaction.hpp>
#include <wuwe/agent/tools/json_schema.hpp>
#include <wuwe/agent/tools/tool_contract.hpp>

namespace wuwe::agent::runtime {

// Register explicitly, just like any other tool provider. These are control
// transfers: a plain synchronous invoke must never invent a human response.
class interaction_tools {
public:
  [[nodiscard]] std::vector<tools::tool_descriptor> descriptors() const {
    using json = nlohmann::json;
    const json prompt = { { "type", "string" },
      { "minLength", 1 },
      { "maxLength", interaction_limits::max_prompt_bytes } };
    const json choice = { { "type", "string" },
      { "minLength", 1 },
      { "maxLength", interaction_limits::max_choice_bytes } };
    auto question = object("prompt",
      { { "type", "string" },
        { "minLength", 1 },
        { "maxLength", interaction_limits::max_question_bytes } });
    auto& props = question["properties"];
    props["choices"] = { { "type", "array" },
      { "minItems", interaction_limits::min_choices },
      { "maxItems", interaction_limits::max_choices },
      { "uniqueItems", true },
      { "items", choice },
      { "description", "Omit for free text. Otherwise supply distinct labels." } };
    props["multiple"] = { { "type", "boolean" }, { "description", "Allow multiple selections." } };
    props["allowOther"] = { { "type", "boolean" }, { "description", "Allow a custom choice." } };
    props["recommended"] = choice;
    props["recommended"]["description"] = "Exact label of one recommended option, if any.";
    const auto questions = object("questions",
      { { "type", "array" },
        { "minItems", 1 },
        { "maxItems", interaction_limits::max_questions },
        { "items", question } });
    const auto single = object("prompt", prompt);
    return { descriptor("ask_user_question",
               "Ask for missing decisions that materially affect the task.",
               questions),
      descriptor("request_confirmation",
        "Present a concrete proposal for confirmation, revision or decline. A decline means do not "
        "proceed.",
        single),
      descriptor("request_feedback",
        "Request a rating or correction on a specific draft when review is needed.",
        single) };
  }

  [[nodiscard]] std::vector<llm_tool> tools() const {
    std::vector<llm_tool> result;
    for (const auto& d : descriptors())
      result.push_back(d.model_tool());
    return result;
  }

  [[nodiscard]] llm_tool_result invoke(const tools::tool_invocation&) const {
    return { .content = "Human interaction requires a durable agent runner",
      .error_code = std::make_error_code(std::errc::operation_not_supported) };
  }

  [[nodiscard]] static bool handles(const tools::tool_descriptor& descriptor) {
    return descriptor.metadata.contains(marker) && descriptor.metadata.at(marker) == "1";
  }

  [[nodiscard]] static interaction_request parse(
    const tools::tool_descriptor& d, const std::string& arguments, const std::string& id) {
    using namespace interaction_detail;
    require(handles(d) && d.side_effect == tools::tool_side_effect::none &&
            d.approval == tools::tool_approval_mode::never &&
            arguments.size() <= interaction_limits::max_arguments_bytes);
    const auto args = nlohmann::json::parse(arguments);
    require(static_cast<bool>(tools::json_schema_validator {}.validate(args, d.input_schema)));
    interaction_request request { .id = id };
    if (d.name == "ask_user_question") {
      args.at("questions").get_to(request.questions);
    }
    else {
      require(d.name == "request_confirmation" || d.name == "request_feedback");
      request.kind = d.name == "request_confirmation" ? interaction_kind::confirmation
                                                      : interaction_kind::feedback;
      args.at("prompt").get_to(request.prompt);
    }
    validate(request);
    return request;
  }

private:
  static constexpr auto marker = "wuwe.human_interaction";
  static nlohmann::json object(const std::string& key, const nlohmann::json& property) {
    return { { "type", "object" },
      { "properties", { { key, property } } },
      { "required", { key } },
      { "additionalProperties", false } };
  }
  static tools::tool_descriptor descriptor(
    std::string name, std::string description, nlohmann::json schema) {
    description += " Call alone, in the user's language. Never request secrets or tool "
                   "permissions. Responses are not authorization.";
    return { .name = std::move(name),
      .description = std::move(description),
      .input_schema = std::move(schema),
      .metadata = { { marker, "1" } } };
  }
};
} // namespace wuwe::agent::runtime
