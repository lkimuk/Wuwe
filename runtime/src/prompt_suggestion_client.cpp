// Adapted from ReArk AgentReliableLlmClient (1adb583) as a per-run decorator.
#include "prompt_suggestion_client.hpp"

#include <stdexcept>
#include <utility>

namespace wuwe::runtime {
namespace {
bool structured(const llm_request& request) {
  return request.response_format.has_value() || request.json_schema_output.has_value();
}

bool incomplete(const llm_response& response) {
  const auto& reason = response.finish_reason;
  return reason == "length" || reason == "max_tokens" || reason == "MAX_TOKENS" ||
         reason == "content_filter" || reason == "SAFETY" || reason == "RECITATION" ||
         response.stop_reason == "incomplete_stream" ||
         response.stop_reason == "output_limit_reached" ||
         response.stop_reason == "content_filtered";
}
} // namespace

void prepare_prompt_suggestions(llm_request& request) {
  if (structured(request))
    return;
  const auto instruction = prompt_suggestion_instructions();
  auto& messages = request.messages;
  if (!messages.empty() && messages.front().role == "system") {
    auto& text = messages.front().content;
    if (!text.ends_with(instruction))
      text.append("\n\n").append(instruction);
  }
  else {
    messages.insert(
      messages.begin(), chat_message { .role = "system", .content = std::string(instruction) });
  }
}

prompt_suggestion_client::prompt_suggestion_client(std::shared_ptr<llm_client> provider)
    : provider_(std::move(provider)) {
  if (!provider_)
    throw std::invalid_argument("Prompt suggestions require an LLM client");
}

bool prompt_suggestion_client::supports_streaming() const noexcept {
  return provider_->supports_streaming();
}

llm_provider_capabilities prompt_suggestion_client::capabilities() const noexcept {
  return provider_->capabilities();
}

void prompt_suggestion_client::reset() {
  std::scoped_lock lock(mutex_);
  candidate_.reset();
}

void prompt_suggestion_client::remember(
  const llm_response& response, std::optional<std::string> hint, std::stop_token stop) {
  if (!hint || !response || !response.tool_calls.empty() || stop.stop_requested() ||
      incomplete(response))
    return;
  std::scoped_lock lock(mutex_);
  candidate_ = prompt_suggestion_result { response.content, std::move(hint) };
}

std::optional<std::string> prompt_suggestion_client::take(std::string_view answer) {
  std::scoped_lock lock(mutex_);
  auto candidate = std::exchange(candidate_, std::nullopt);
  if (!candidate || candidate->content != answer)
    return {};
  return std::move(candidate->suggestion);
}

llm_response prompt_suggestion_client::complete(const llm_request& request) {
  return complete(request, {});
}

llm_response prompt_suggestion_client::complete(const llm_request& request, std::stop_token stop) {
  reset();
  auto response = provider_->complete(request, stop);
  if (!structured(request)) {
    auto parsed = prompt_suggestion_decoder::decode(response.content);
    response.content = std::move(parsed.content);
    remember(response, std::move(parsed.suggestion), stop);
  }
  return response;
}

llm_response prompt_suggestion_client::complete_stream(
  const llm_request& request, const llm_stream_callbacks& callbacks, std::stop_token stop) {
  reset();
  if (structured(request))
    return provider_->complete_stream(request, callbacks, stop);

  using type = llm_stream_event_type;
  prompt_suggestion_decoder decoder;
  std::string streamed;
  std::size_t visible = 0;
  auto forward = [&](std::string text) {
    visible += text.size();
    if (callbacks.on_event && !text.empty())
      callbacks.on_event({ .type = type::content_delta, .content_delta = std::move(text) });
  };
  auto guarded = callbacks;
  guarded.on_event = [&](const llm_stream_event& event) {
    if (event.type == type::content_delta) {
      streamed += event.content_delta;
      forward(decoder.feed(event.content_delta));
    }
    else if (callbacks.on_event && event.type != type::done && event.type != type::error) {
      if (!event.response)
        callbacks.on_event(event);
      else {
        auto copy = event;
        copy.response->content = prompt_suggestion_decoder::decode(copy.response->content).content;
        callbacks.on_event(copy);
      }
    }
  };
  auto response = provider_->complete_stream(request, guarded, stop);
  auto result = decoder.finish();
  if (response && !stop.stop_requested())
    forward(std::move(result.content));
  // A provider can revise the final snapshot or send no deltas. Reuse the
  // streamed parse only on an exact byte match; filtering only removes a suffix.
  if (response && !stop.stop_requested() && streamed == response.content) {
    response.content.resize(visible);
  }
  else {
    result = prompt_suggestion_decoder::decode(response.content);
    response.content = std::move(result.content);
  }
  remember(response, std::move(result.suggestion), stop);
  if (callbacks.on_event)
    callbacks.on_event({ .type = response ? type::done : type::error,
      .response = response,
      .error_code = response.error_code,
      .message = response ? std::string {} : response.content });
  return response;
}
} // namespace wuwe::runtime
