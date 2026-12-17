#ifndef WUWE_AGENT_TOOL_HPP
#define WUWE_AGENT_TOOL_HPP

#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#include <gmp/gmp.hpp>
#include <nlohmann/json.hpp>

#include <wuwe/agent/llm/llm_types.h>
#include <wuwe/agent/tools/tool_contract.hpp>
#include <wuwe/common/wuwe_fwd.h>

WUWE_NAMESPACE_BEGIN

// clang-format off
template<typename T, typename = void>
struct has_static_description : std::false_type {};

template<typename T>
struct has_static_description<T, std::void_t<decltype(&T::description), decltype(T::description)>>
  : std::bool_constant<
      !std::is_member_object_pointer_v<decltype(&T::description)>
      && std::is_convertible_v<decltype(T::description), std::string_view>
    > {};

template<typename T>
inline constexpr bool has_static_description_v = has_static_description<T>::value;

template<typename T>
concept has_instance_description =
  std::default_initializable<T>
  && requires(const T& t) {
       { t.description } -> std::convertible_to<std::string_view>;
     };

template<typename T>
concept has_any_description = has_static_description_v<T> || has_instance_description<T>;

template<typename T>
concept tool_type = std::is_aggregate_v<T>
  && has_any_description<T>
  && requires(const T& t) { t.invoke(); };

template<typename T, typename Context>
concept context_tool_type = std::is_aggregate_v<T>
  && has_any_description<T>
  && requires(const T& t, const Context& context) { t.invoke(context); };

template<typename T>
struct field {
  using value_type = T;

  T value{};
  std::optional<T> default_value{};
  std::string_view description{};

  constexpr operator T&() noexcept { return value; }
  constexpr operator const T&() const noexcept { return value; }

  constexpr T* operator->() noexcept { return &value; }
  constexpr const T* operator->() const noexcept { return &value; }
};

template<typename Tool, std::size_t I>
struct tool_field_traits {};

namespace detail {

using json = nlohmann::json;

template<typename T> inline constexpr bool is_optional_v = false;
template<typename U> inline constexpr bool is_optional_v<std::optional<U>> = true;

template<typename T> inline constexpr bool is_vector_v = false;
template<typename U> inline constexpr bool is_vector_v<std::vector<U>> = true;

template<typename T> inline constexpr bool is_field_v = false;
template<typename U> inline constexpr bool is_field_v<field<U>> = true;

template<typename T> struct unwrap_field { using type = T; };
template<typename T> struct unwrap_field<field<T>> { using type = T; };
template<typename T> using unwrap_field_t = unwrap_field<T>::type;

template<typename Tool, std::size_t I>
concept field_has_description = requires { tool_field_traits<Tool, I>::description; };

template<typename Tool, std::size_t I>
concept field_has_default_value = requires { tool_field_traits<Tool, I>::default_value(); };

template<typename T, bool = std::is_enum_v<T>>
struct reflectable_enum_traits : std::false_type {};

template<typename T>
struct reflectable_enum_traits<T, true> : std::bool_constant<(gmp::enum_count<T>() > 0)> {};

template<typename T>
inline constexpr bool is_reflectable_enum_v = reflectable_enum_traits<T>::value;

template<typename T, std::size_t I>
inline constexpr bool is_instance_description_member_v =
  std::default_initializable<T>
  && (gmp::member_names<T>()[I] == "description")
  && std::is_convertible_v<gmp::member_type_t<I, T>, std::string_view>;

template<typename T, std::size_t I>
inline constexpr bool is_tool_parameter_member_v = !is_instance_description_member_v<T, I>;

template<typename T, std::size_t I>
std::string tool_parameter_name() {
  constexpr auto member_names = gmp::member_names<T>();
  return std::string(member_names[I]);
}

template<typename T>
auto tool_prototype() -> std::optional<T> {
  if constexpr (std::default_initializable<T>) {
    return T {};
  }
  else {
    return std::nullopt;
  }
}

template<typename T>
std::string type_name_string() {
  return std::string(gmp::type_name<T>().to_string_view());
}

inline std::string unqualified_type_name(std::string name) {
  const auto namespace_pos = name.rfind("::");
  if (namespace_pos != std::string::npos) {
    name = name.substr(namespace_pos + 2);
  }

  constexpr std::string_view struct_prefix = "struct ";
  constexpr std::string_view class_prefix = "class ";
  if (name.rfind(struct_prefix, 0) == 0) {
    name.erase(0, struct_prefix.size());
  }
  else if (name.rfind(class_prefix, 0) == 0) {
    name.erase(0, class_prefix.size());
  }

  return name;
}

template<typename T>
std::string tool_name_string() {
  return unqualified_type_name(type_name_string<T>());
}

template<typename T>
  requires(std::is_aggregate_v<T> && has_any_description<T>)
std::string get_description() {
  if constexpr (has_static_description_v<T>) {
    return std::string(T::description);
  }
  else {
    return std::string(T{}.description);
  }
}

template<typename T>
json build_json_schema();

template<typename T>
json build_json_value(T&& value) {
  using value_type = std::remove_cvref_t<T>;

  if constexpr (is_field_v<value_type>) {
    return build_json_value(value.value);
  }
  else if constexpr (is_optional_v<value_type>) {
    if (!value.has_value()) {
      return nullptr;
    }
    return build_json_value(*std::forward<T>(value));
  }
  else if constexpr (is_vector_v<value_type>) {
    auto result = json::array();
    for (auto&& item : value) {
      result.push_back(build_json_value(item));
    }
    return result;
  }
  else if constexpr (std::is_same_v<value_type, std::string>) {
    return value;
  }
  else if constexpr (std::is_same_v<value_type, std::string_view>) {
    return std::string(value);
  }
  else if constexpr (std::is_same_v<value_type, const char*> || std::is_same_v<value_type, char*>) {
    return value == nullptr ? json(nullptr) : json(value);
  }
  else if constexpr (std::is_same_v<value_type, bool> || std::is_integral_v<value_type> || std::is_floating_point_v<value_type>) {
    return value;
  }
  else if constexpr (std::is_enum_v<value_type>) {
    if constexpr (is_reflectable_enum_v<value_type>) {
      constexpr auto enum_names = gmp::enum_names<value_type>();
      const auto index = static_cast<std::size_t>(value);
      if (index < enum_names.size()) {
        return std::string(enum_names[index]);
      }
      return std::to_string(static_cast<std::underlying_type_t<value_type>>(value));
    }
    else {
      return static_cast<std::underlying_type_t<value_type>>(value);
    }
  }
  else if constexpr (std::is_aggregate_v<value_type>) {
    auto result = json::object();
    gmp::for_each_member(std::forward<T>(value), [&](auto&& mem_name, auto&& mem_value) {
      result[std::string(mem_name)] = build_json_value(std::forward<decltype(mem_value)>(mem_value));
    });
    return result;
  }
  else if constexpr (requires { json(std::forward<T>(value)); }) {
    return json(std::forward<T>(value));
  }
  else {
    std::ostringstream out;
    out << std::forward<T>(value);
    return out.str();
  }
}

template<typename T>
  requires(std::is_aggregate_v<T> && has_any_description<T>)
json build_object_json_schema() {
  auto properties = json::object();
  auto required = json::array();

  constexpr auto member_names = gmp::member_names<T>();
  const auto default_object = tool_prototype<T>();

  [&]<std::size_t... Is>(std::index_sequence<Is...>) {
    (([&]() {
      if constexpr (!is_tool_parameter_member_v<T, Is>) {
        return;
      }

      using member_type = gmp::member_type_t<Is, T>;
      using schema_type = unwrap_field_t<member_type>;

      auto field_schema = build_json_schema<schema_type>();
      if constexpr (is_field_v<member_type>) {
        if (default_object.has_value()) {
          const auto& member = gmp::member_ref<Is>(*default_object);
          if (!member.description.empty()) {
            field_schema["description"] = member.description;
          }
          if (member.default_value.has_value()) {
            field_schema["default"] = build_json_value(*member.default_value);
          }
        }
      }
      else if constexpr (field_has_description<T, Is>) {
        field_schema["description"] = tool_field_traits<T, Is>::description;
      }

      if constexpr (!is_field_v<member_type> && field_has_default_value<T, Is>) {
        field_schema["default"] = build_json_value(tool_field_traits<T, Is>::default_value());
      }

      properties[tool_parameter_name<T, Is>()] = std::move(field_schema);

      if constexpr (is_field_v<member_type>) {
        if (default_object.has_value()) {
          const auto& member = gmp::member_ref<Is>(*default_object);
          if (!member.default_value.has_value() && !is_optional_v<schema_type>) {
            required.push_back(tool_parameter_name<T, Is>());
          }
        }
        else if constexpr (!is_optional_v<schema_type>) {
          required.push_back(tool_parameter_name<T, Is>());
        }
      }
      else if constexpr (!is_optional_v<member_type> && !field_has_default_value<T, Is>) {
        required.push_back(tool_parameter_name<T, Is>());
      }
    }()), ...);
  }(std::make_index_sequence<member_names.size()>{});

  return json {
    { "type", "object" },
    { "properties", std::move(properties) },
    { "required", std::move(required) },
    { "additionalProperties", false }
  };
}

template<typename T>
json build_json_schema() {
  using value_type = std::remove_cvref_t<T>;

  if constexpr (is_field_v<value_type> || is_optional_v<value_type>) {
    return build_json_schema<typename value_type::value_type>();
  }
  else if constexpr (is_vector_v<value_type>) {
    return json {
      { "type", "array" },
      { "items", build_json_schema<typename value_type::value_type>() }
    };
  }
  else if constexpr (std::is_same_v<value_type, std::string>) {
    return json { { "type", "string" } };
  }
  else if constexpr (std::is_same_v<value_type, bool>) {
    return json { { "type", "boolean" } };
  }
  else if constexpr (std::is_integral_v<value_type>) {
    return json { { "type", "integer" } };
  }
  else if constexpr (std::is_floating_point_v<value_type>) {
    return json { { "type", "number" } };
  }
  else if constexpr (std::is_aggregate_v<value_type>) {
    return build_object_json_schema<value_type>();
  }
  else if constexpr (is_reflectable_enum_v<value_type>) {
    auto enum_values = json::array();
    for (const auto enum_name : gmp::enum_names<value_type>()) {
      enum_values.push_back(enum_name);
    }
    return json {
      { "type", "string" },
      { "enum", std::move(enum_values) }
    };
  }
  else {
    return json { { "type", "object" } };
  }
}

inline std::string dump_json_compact(const json& j) {
  return j.dump(-1, ' ', false, json::error_handler_t::replace);
}

template<typename T>
  requires(std::is_aggregate_v<T> && has_any_description<T>)
llm_tool make_tool() {
  return {
    .name = tool_name_string<T>(),
    .description = get_description<T>(),
    .parameters_json_schema = dump_json_compact(build_object_json_schema<T>())
  };
}

template<typename T>
std::string tool_result_to_string(T&& value) {
  using value_type = std::remove_cvref_t<T>;

  if constexpr (std::is_same_v<value_type, std::string>) {
    return std::forward<T>(value);
  }
  else if constexpr (std::is_same_v<value_type, std::string_view>) {
    return std::string(value);
  }
  else if constexpr (std::is_same_v<value_type, const char*> || std::is_same_v<value_type, char*>) {
    return value == nullptr ? std::string() : std::string(value);
  }
  else {
    return dump_json_compact(build_json_value(std::forward<T>(value)));
  }
}

template<typename... Tools>
std::string available_tool_names() {
  std::ostringstream out;
  std::size_t index = 0;
  ((out << (index++ == 0 ? "" : ", ") << tool_name_string<Tools>()), ...);
  return out.str();
}

template<typename Enum>
Enum parse_reflectable_enum(const json& json_value) {
  if (json_value.is_string()) {
    const auto enum_name = json_value.get<std::string>();
    constexpr auto enum_names = gmp::enum_names<Enum>();
    for (std::size_t i = 0; i < enum_names.size(); ++i) {
      if (enum_names[i] == enum_name) {
        return static_cast<Enum>(i);
      }
    }

    std::ostringstream message;
    message << "invalid enum value '" << enum_name << "', expected one of: ";
    for (std::size_t i = 0; i < enum_names.size(); ++i) {
      if (i != 0) {
        message << ", ";
      }
      message << enum_names[i];
    }
    throw std::invalid_argument(message.str());
  }

  return static_cast<Enum>(json_value.get<std::underlying_type_t<Enum>>());
}

template<typename T>
void validate_object_keys(const json& json_value) {
  constexpr auto member_names = gmp::member_names<T>();

  for (const auto& [key, _] : json_value.items()) {
    bool found = false;
    [&]<std::size_t... Is>(std::index_sequence<Is...>) {
      (((is_tool_parameter_member_v<T, Is> && tool_parameter_name<T, Is>() == key)
          ? found = true
          : found),
        ...);
    }(std::make_index_sequence<member_names.size()> {});

    if (!found) {
      std::ostringstream message;
      message << "unexpected field '" << key << "'";
      if constexpr (member_names.size() > 0) {
        message << ", expected fields: ";
        bool first = true;
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
          (([&] {
            if constexpr (is_tool_parameter_member_v<T, Is>) {
              if (!first) {
                message << ", ";
              }
              message << tool_parameter_name<T, Is>();
              first = false;
            }
          }()),
            ...);
        }(std::make_index_sequence<member_names.size()> {});
      }
      throw std::invalid_argument(message.str());
    }
  }
}

template<typename T>
T tool_json_get(const json& json_value);

template<std::size_t I, typename T>
gmp::member_type_t<I, T> tool_object_member_get(const json& object) {
  using member_type = gmp::member_type_t<I, T>;
  using schema_type = unwrap_field_t<member_type>;
  const std::string key = tool_parameter_name<T, I>();
  const auto it = object.find(key);
  const auto prototype = tool_prototype<T>();

  if constexpr (is_instance_description_member_v<T, I>) {
    if (prototype.has_value()) {
      return gmp::member_ref<I>(*prototype);
    }
    else {
      return member_type {};
    }
  }

  if constexpr (!is_field_v<member_type> && field_has_default_value<T, I>) {
    if (it == object.end() || it->is_null()) {
      return tool_field_traits<T, I>::default_value();
    }
  }

  if constexpr (is_field_v<member_type>) {
    member_type result {};

    if (prototype.has_value()) {
      const auto& member = gmp::member_ref<I>(*prototype);
      result.description = member.description;
      result.default_value = member.default_value;
    }

    if (it == object.end() || it->is_null()) {
      if (result.default_value.has_value()) {
        result.value = *result.default_value;
        return result;
      }
      if constexpr (is_optional_v<schema_type>) {
        result.value = std::nullopt;
        return result;
      }

      std::ostringstream message;
      message << "missing required field '" << key << "'";
      throw std::invalid_argument(message.str());
    }

    result.value = tool_json_get<schema_type>(*it);
    return result;
  }
  else if constexpr (is_optional_v<member_type>) {
    if (it == object.end() || it->is_null()) {
      return std::nullopt;
    }
    return tool_json_get<typename member_type::value_type>(*it);
  }
  else {
    if (it == object.end()) {
      std::ostringstream message;
      message << "missing required field '" << key << "'";
      throw std::invalid_argument(message.str());
    }
    return tool_json_get<member_type>(*it);
  }
}

template<typename T>
T tool_json_get(const json& json_value) {
  using value_type = std::remove_cvref_t<T>;

  if constexpr (is_field_v<value_type>) {
    value_type result {};
    result.value = tool_json_get<typename value_type::value_type>(json_value);
    return result;
  }
  else if constexpr (is_optional_v<value_type>) {
    using inner_type = typename value_type::value_type;
    if (json_value.is_null()) {
      return std::nullopt;
    }
    return tool_json_get<inner_type>(json_value);
  }
  else if constexpr (is_vector_v<value_type>) {
    using inner_type = typename value_type::value_type;
    if (!json_value.is_array()) {
      throw std::invalid_argument("type must be array");
    }
    value_type values;
    values.reserve(json_value.size());
    for (const auto& item : json_value) {
      values.push_back(tool_json_get<inner_type>(item));
    }
    return values;
  }
  else if constexpr (is_reflectable_enum_v<value_type>) {
    return parse_reflectable_enum<value_type>(json_value);
  }
  else if constexpr (std::is_aggregate_v<value_type> && !std::is_same_v<value_type, std::string>) {
    if (!json_value.is_object()) {
      throw std::invalid_argument("type must be object");
    }
    validate_object_keys<value_type>(json_value);
    return [&]<std::size_t... Is>(std::index_sequence<Is...>) {
      return value_type { tool_object_member_get<Is, value_type>(json_value)... };
    }(std::make_index_sequence<gmp::member_count<value_type>()> {});
  }
  else {
    return json_value.get<value_type>();
  }
}

template<tool_type T>
llm_tool_result invoke_reflected_tool(const std::string& arguments_json) {
  try {
    const auto args = json::parse(arguments_json.empty() ? "{}" : arguments_json);
    const auto tool = tool_json_get<T>(args);
    return { .content = tool_result_to_string(tool.invoke()) };
  }
  catch (const std::exception& ex) {
    return { .content = "invalid arguments for tool '" + tool_name_string<T>() + "': " + ex.what(),
      .error_code = std::make_error_code(std::errc::invalid_argument),
      .error_category = agent::tools::tool_error_category::invalid_input };
  }
}

template<typename T>
bool try_invoke_tool(const std::string& expected_name, const std::string& name,
  const std::string& arguments_json, llm_tool_result& result) {
  if (expected_name != name) {
    return false;
  }
  result = invoke_reflected_tool<T>(arguments_json);
  return true;
}

} // namespace detail

// clang-format on

template<typename T>
  requires(std::is_aggregate_v<T> && has_any_description<T>)
llm_tool make_llm_tool() {
  return detail::make_tool<T>();
}

template<typename T>
struct tool_contract {
  [[nodiscard]] static agent::tools::tool_descriptor descriptor() {
    return agent::tools::descriptor_from_llm_tool(make_llm_tool<T>());
  }
};

template<typename T>
[[nodiscard]] agent::tools::tool_descriptor make_tool_descriptor() {
  auto descriptor = tool_contract<T>::descriptor();
  const auto model_tool = make_llm_tool<T>();
  if (descriptor.name.empty()) {
    descriptor.name = model_tool.name;
  }
  if (descriptor.description.empty()) {
    descriptor.description = model_tool.description;
  }
  if (descriptor.input_schema.is_object() && descriptor.input_schema.empty()) {
    descriptor.input_schema = nlohmann::json::parse(
      model_tool.parameters_json_schema.empty() ? "{}" : model_tool.parameters_json_schema);
  }
  agent::tools::validate_tool_descriptor(descriptor);
  return descriptor;
}

template<typename T>
T parse_tool_arguments(const nlohmann::json& arguments) {
  return detail::tool_json_get<T>(arguments);
}

template<typename T>
T parse_tool_arguments(std::string_view arguments_json) {
  const auto arguments =
    nlohmann::json::parse(arguments_json.empty() ? "{}" : std::string(arguments_json));
  return parse_tool_arguments<T>(arguments);
}

template<typename T>
T parse_tool_arguments(const char* arguments_json) {
  return parse_tool_arguments<T>(std::string_view(arguments_json == nullptr ? "" : arguments_json));
}

template<tool_type T>
llm_tool_result invoke_reflected_tool(std::string_view arguments_json) {
  return detail::invoke_reflected_tool<T>(std::string(arguments_json));
}

template<typename T, typename Context>
  requires context_tool_type<T, Context>
llm_tool_result invoke_reflected_tool(std::string_view arguments_json, const Context& context) {
  try {
    const auto tool = parse_tool_arguments<T>(arguments_json);
    return tool.invoke(context);
  }
  catch (const std::exception& ex) {
    return {
      .content = "invalid arguments for tool '" + detail::tool_name_string<T>() + "': " + ex.what(),
      .error_code = std::make_error_code(std::errc::invalid_argument),
      .error_category = agent::tools::tool_error_category::invalid_input,
    };
  }
}

template<typename... Tools>
struct tool_provider {
  std::vector<llm_tool> tools() const {
    return { make_tool_descriptor<Tools>().model_tool()... };
  }

  std::vector<agent::tools::tool_descriptor> descriptors() const {
    return { make_tool_descriptor<Tools>()... };
  }

  [[nodiscard]] agent::tools::tool_provider_capabilities contract_capabilities(
    std::string_view) const noexcept {
    // The reflected provider currently dispatches invoke() from parsed model
    // arguments. Its tool_invocation overload is an adapter, not evidence that
    // the reflected tool consumes context, idempotency keys, or heartbeats.
    return {};
  }

  llm_tool_result invoke(const std::string& name, const std::string& arguments_json) const {
    llm_tool_result result {
      .content = "tool not found: " + name +
                 ". Available tools: " + detail::available_tool_names<Tools...>(),
      .error_code = std::make_error_code(std::errc::function_not_supported),
      .error_category = agent::tools::tool_error_category::not_found,
    };

    (detail::try_invoke_tool<Tools>(
       detail::tool_name_string<Tools>(), name, arguments_json, result) ||
      ...);
    return result;
  }

  llm_tool_result invoke(const agent::tools::tool_invocation& invocation) const {
    return invoke(invocation.name, invocation.arguments_json);
  }
};

template<>
struct tool_provider<> {
  std::vector<llm_tool> tools() const {
    return {};
  }

  std::vector<agent::tools::tool_descriptor> descriptors() const {
    return {};
  }

  [[nodiscard]] agent::tools::tool_provider_capabilities contract_capabilities(
    std::string_view) const noexcept {
    return {};
  }

  llm_tool_result invoke(const std::string& name, const std::string&) const {
    return { .content = "tool not found: " + name,
      .error_code = std::make_error_code(std::errc::function_not_supported),
      .error_category = agent::tools::tool_error_category::not_found };
  }

  llm_tool_result invoke(const agent::tools::tool_invocation& invocation) const {
    return invoke(invocation.name, invocation.arguments_json);
  }
};

class composite_tool_provider {
public:
  composite_tool_provider() = default;

  template<typename... ToolProviders>
  explicit composite_tool_provider(std::shared_ptr<ToolProviders>... providers) {
    (add(std::move(providers)), ...);
  }

  template<typename ToolProvider>
  void add(std::shared_ptr<ToolProvider> provider) {
    if (!provider) {
      throw std::invalid_argument("composite_tool_provider requires non-null providers");
    }
    providers_.push_back({
      .descriptors =
        [provider] {
          if constexpr (requires { provider->descriptors(); }) {
            return provider->descriptors();
          }
          else {
            std::vector<agent::tools::tool_descriptor> output;
            for (const auto& tool : provider->tools()) {
              output.push_back(agent::tools::descriptor_from_llm_tool(tool));
            }
            return output;
          }
        },
      .invoke =
        [provider](const agent::tools::tool_invocation& invocation) {
          if constexpr (requires { provider->invoke(invocation); }) {
            return provider->invoke(invocation);
          }
          else if constexpr (requires {
                               provider->invoke(
                                 invocation.name, invocation.arguments_json, invocation.stop_token);
                             }) {
            return provider->invoke(
              invocation.name, invocation.arguments_json, invocation.stop_token);
          }
          else {
            return provider->invoke(invocation.name, invocation.arguments_json);
          }
        },
      .capabilities =
        [provider](const std::string& name) {
          return agent::tools::resolve_tool_provider_capabilities(*provider, name);
        },
      .compensate =
        [provider](
          const agent::tools::tool_invocation& invocation, const llm_tool_result& outcome) {
          if constexpr (requires {
                          {
                            provider->compensate(invocation, outcome)
                            } -> std::convertible_to<llm_tool_result>;
                        }) {
            return provider->compensate(invocation, outcome);
          }
          else {
            return llm_tool_result {
              .content = "tool provider does not support compensation",
              .error_code = std::make_error_code(std::errc::function_not_supported),
              .error_category = agent::tools::tool_error_category::internal,
            };
          }
        },
    });
  }

  std::vector<llm_tool> tools() const {
    std::vector<llm_tool> result;
    for (const auto& descriptor : descriptors()) {
      result.push_back(descriptor.model_tool());
    }
    return result;
  }

  std::vector<agent::tools::tool_descriptor> descriptors() const {
    std::vector<agent::tools::tool_descriptor> result;
    std::vector<std::string> seen_names;
    for (const auto& provider : providers_) {
      for (auto descriptor : provider.descriptors()) {
        if (contains_name(seen_names, descriptor.name)) {
          continue;
        }
        seen_names.push_back(descriptor.name);
        result.push_back(std::move(descriptor));
      }
    }
    return result;
  }

  [[nodiscard]] agent::tools::tool_catalog_snapshot catalog_snapshot() const {
    return agent::tools::make_tool_catalog_snapshot(descriptors());
  }

  [[nodiscard]] std::string descriptor_digest() const {
    return catalog_snapshot().digest;
  }

  llm_tool_result invoke(
    const std::string& name, const std::string& arguments_json) const {
    return invoke(name, arguments_json, {});
  }

  llm_tool_result invoke(
    const std::string& name, const std::string& arguments_json, std::stop_token stop_token) const {
    auto descriptor = descriptor_for(name).value_or(agent::tools::tool_descriptor {
      .name = name,
    });
    return invoke({
      .name = name,
      .arguments_json = arguments_json,
      .descriptor = std::move(descriptor),
      .stop_token = stop_token,
    });
  }

  llm_tool_result invoke(const agent::tools::tool_invocation& invocation) const {
    for (const auto& provider : providers_) {
      if (!provider_has_tool(provider, invocation.name)) {
        continue;
      }
      return provider.invoke(invocation);
    }

    return {
      .content = "tool not found: " + invocation.name + available_tool_suffix(),
      .error_code = std::make_error_code(std::errc::function_not_supported),
      .error_category = agent::tools::tool_error_category::not_found,
    };
  }

  [[nodiscard]] agent::tools::tool_provider_capabilities contract_capabilities(
    const std::string& name) const {
    for (const auto& provider : providers_) {
      if (provider_has_tool(provider, name))
        return provider.capabilities(name);
    }
    return {};
  }

  [[nodiscard]] std::vector<agent::tools::tool_provider_contract_issue> validate_contract() const {
    std::vector<agent::tools::tool_provider_contract_issue> issues;
    for (const auto& provider : providers_) {
      const auto descriptors = provider.descriptors();
      for (const auto& descriptor : descriptors) {
        const auto provider_issues = agent::tools::validate_tool_provider_contract(
          { descriptor }, provider.capabilities(descriptor.name));
        issues.insert(issues.end(), provider_issues.begin(), provider_issues.end());
      }
    }
    return issues;
  }

  llm_tool_result compensate(
    const agent::tools::tool_invocation& invocation, const llm_tool_result& outcome) const {
    for (const auto& provider : providers_) {
      if (!provider_has_tool(provider, invocation.name))
        continue;
      const auto capabilities = provider.capabilities(invocation.name);
      if (!capabilities.compensation) {
        return {
          .content = "tool provider does not support compensation",
          .error_code = std::make_error_code(std::errc::function_not_supported),
          .error_category = agent::tools::tool_error_category::internal,
        };
      }
      return provider.compensate(invocation, outcome);
    }
    return {
      .content = "tool not found: " + invocation.name + available_tool_suffix(),
      .error_code = std::make_error_code(std::errc::function_not_supported),
      .error_category = agent::tools::tool_error_category::not_found,
    };
  }

private:
  struct provider_entry {
    std::function<std::vector<agent::tools::tool_descriptor>()> descriptors;
    std::function<llm_tool_result(const agent::tools::tool_invocation&)> invoke;
    std::function<agent::tools::tool_provider_capabilities(const std::string&)> capabilities;
    std::function<llm_tool_result(const agent::tools::tool_invocation&, const llm_tool_result&)>
      compensate;
  };

  std::optional<agent::tools::tool_descriptor> descriptor_for(const std::string& name) const {
    for (const auto& descriptor : descriptors()) {
      if (descriptor.name == name) {
        return descriptor;
      }
    }
    return std::nullopt;
  }

  static bool contains_name(const std::vector<std::string>& names, const std::string& name) {
    for (const auto& existing : names) {
      if (existing == name) {
        return true;
      }
    }
    return false;
  }

  static bool provider_has_tool(const provider_entry& provider, const std::string& name) {
    for (const auto& descriptor : provider.descriptors()) {
      if (descriptor.name == name) {
        return true;
      }
    }
    return false;
  }

  std::string available_tool_suffix() const {
    const auto available = tools();
    if (available.empty()) {
      return {};
    }

    std::string suffix = ". Available tools: ";
    for (std::size_t i = 0; i < available.size(); ++i) {
      if (i > 0) {
        suffix += ", ";
      }
      suffix += available[i].name;
    }
    return suffix;
  }

  std::vector<provider_entry> providers_;
};

template<typename... ToolProviders>
std::shared_ptr<composite_tool_provider> compose_tool_providers(
  std::shared_ptr<ToolProviders>... providers) {
  return std::make_shared<composite_tool_provider>(std::move(providers)...);
}

WUWE_NAMESPACE_END

#endif // WUWE_AGENT_TOOL_HPP
