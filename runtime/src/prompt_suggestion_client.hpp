#pragma once

#include "prompt_suggestion.hpp"
#include <memory>
#include <mutex>
#include <wuwe/agent/llm/llm_client.h>

namespace wuwe::runtime {

// Apply to the provider-facing copy before context budgeting. Does not change
// structured-output requests. Custom prompt builders can use the instructions directly.
void prepare_prompt_suggestions(llm_request& request);

// Use one adapter per sequential run, not per shared provider. The adapter
// filters responses; request preparation is explicit so it never copies images
// or inserts instructions into a durable conversation/continuation.
class prompt_suggestion_client final : public llm_client {
public:
  explicit prompt_suggestion_client(std::shared_ptr<llm_client> provider);
  bool supports_streaming() const noexcept override;
  llm_provider_capabilities capabilities() const noexcept override;
  using llm_client::complete;
  llm_response complete(const llm_request& request) override;
  llm_response complete(const llm_request& request, std::stop_token stop) override;
  llm_response complete_stream(const llm_request& request, const llm_stream_callbacks& callbacks,
    std::stop_token stop = {}) override;

  // Consume at most once, only for the last successful call's exact visible answer.
  [[nodiscard]] std::optional<std::string> take(std::string_view answer);

private:
  void reset();
  void remember(
    const llm_response& response, std::optional<std::string> hint, std::stop_token stop);
  std::shared_ptr<llm_client> provider_;
  std::mutex mutex_;
  std::optional<prompt_suggestion_result> candidate_;
};

} // namespace wuwe::runtime
