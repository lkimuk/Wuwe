// Ported from ReArk ReArkPromptBuilderTest (1adb583), with Wuwe literal-line cases.
#include "prompt_suggestion_client.hpp"
#include <QByteArrayView>
#include <iostream>
#include <wuwe/agent/host/host_service.hpp>

#define CHECK(condition) \
  do { \
    if (!(condition)) { \
      std::cerr << "Failed at line " << __LINE__ << ": " #condition "\n"; \
      return 1; \
    } \
  } while (false)

namespace {
using namespace wuwe::runtime;

struct scripted_provider final : wuwe::llm_client {
  wuwe::llm_response result;
  std::string delta;
  bool supports_streaming() const noexcept override {
    return true;
  }
  wuwe::llm_response complete(const wuwe::llm_request&) override {
    return result;
  }
  wuwe::llm_response complete_stream(const wuwe::llm_request&,
    const wuwe::llm_stream_callbacks& callbacks, std::stop_token) override {
    if (callbacks.on_event) {
      using type = wuwe::llm_stream_event_type;
      if (!delta.empty())
        callbacks.on_event({ .type = type::content_delta, .content_delta = delta });
      callbacks.on_event({ .type = type::reasoning_done, .response = result });
      callbacks.on_event({ .type = type::done, .response = result });
    }
    return result;
  }
};

int client_contract() {
  wuwe::llm_request request;
  request.messages.push_back({ .role = "system", .content = "Domain policy" });
  prepare_prompt_suggestions(request);
  const auto instructions = request.messages.front().content;
  prepare_prompt_suggestions(request);
  CHECK(request.messages.size() == 1 && instructions.starts_with("Domain policy\n\n") &&
        instructions.ends_with(prompt_suggestion_instructions()) &&
        request.messages.front().content == instructions);
  auto source = std::make_shared<scripted_provider>();
  prompt_suggestion_client client(source);
  const std::string tagged = "Done\n<wuwe-next>Next</wuwe-next>";
  source->result.content = tagged;
  CHECK(client.supports_streaming() && client.complete(request).content == "Done");
  CHECK(client.take("Done") == "Next" && !client.take("Done"));
  client.complete(request);
  CHECK(!client.take("Different") && !client.take("Done"));
  client.complete(request);
  source->result.content = "Done";
  client.complete(request);
  CHECK(!client.take("Done"));
  source->result.content = tagged;
  source->delta = "Preview\n<wuwe-next>Stale</wuwe-next>";
  wuwe::llm_stream_callbacks callbacks;
  int terminals = 0;
  bool leaked = false;
  callbacks.on_event = [&](const wuwe::llm_stream_event& event) {
    leaked |= event.content_delta.find('<') != std::string::npos ||
              (event.response && event.response->content.find('<') != std::string::npos);
    if (event.type == wuwe::llm_stream_event_type::done)
      ++terminals;
  };
  CHECK(
    client.complete_stream(request, callbacks).content == "Done" && client.take("Done") == "Next");
  source->delta.clear();
  CHECK(
    client.complete_stream(request, callbacks).content == "Done" && client.take("Done") == "Next");
  CHECK(terminals == 2 && !leaked);
  source->delta = tagged;
  std::stop_source stop;
  stop.request_stop();
  client.complete_stream(request, {}, stop.get_token());
  CHECK(!client.take("Done"));
  source->result.error_code = std::make_error_code(std::errc::timed_out);
  CHECK(!client.complete(request) && !client.take("Done"));
  source->result.error_code.clear();
  request = {};
  request.response_format = "json_object";
  prepare_prompt_suggestions(request);
  CHECK(
    request.messages.empty() && client.complete(request).content == tagged && !client.take("Done"));
  CHECK(client.complete_stream(request, {}).content == tagged && !client.take("Done"));
  wuwe::agent::host::host_event event;
  event.type = "assistant_message";
  event.data = { { "promptSuggestion", 1 } };
  CHECK(!prompt_suggestion_from_event(event));
  set_prompt_suggestion(event, " /approve");
  CHECK(!prompt_suggestion_from_event(event));
  set_prompt_suggestion(event, "Next");
  CHECK(prompt_suggestion_from_event(event) == "Next");
  event.type = "tool_started";
  CHECK(!prompt_suggestion_from_event(event));
  return 0;
}
} // namespace

int main() {
  using Decoder = wuwe::runtime::prompt_suggestion_decoder;
  const auto verify = [](const std::string& input,
                        const std::string& expected,
                        std::optional<std::string> hint = {}) {
    auto result = Decoder::decode(input);
    if (result.content != expected || result.suggestion != hint)
      return false;
    for (size_t split = 0; split <= input.size(); ++split) {
      Decoder stream;
      std::string visible = stream.feed(std::string_view(input).substr(0, split));
      if (!expected.starts_with(visible) ||
          !QByteArrayView(visible.data(), visible.size()).isValidUtf8())
        return false;
      visible += stream.feed(std::string_view(input).substr(split));
      const auto tail = stream.finish();
      visible += tail.content;
      if (visible != expected || tail.suggestion != hint)
        return false;
    }
    Decoder bytes;
    std::string text;
    for (char c : input) {
      auto part = bytes.feed(std::string_view(&c, 1));
      if (!QByteArrayView(part.data(), part.size()).isValidUtf8())
        return false;
      text += part;
    }
    auto tail = bytes.finish();
    return text + tail.content == expected && tail.suggestion == hint;
  };
  CHECK(verify("OK\r\n<wuwe-next>检查签名</wuwe-next>\r\n", "OK", "检查签名"));
  CHECK(verify("OK\n<wuwe-next>Check again</wuwe-next>", "OK", "Check again"));
  CHECK(verify("完成\n<wuwe-next>检查一下</wuwe-next>  ", "完成", "检查一下"));
  CHECK(verify("OK\n<wuwe-next>broken", "OK"));
  CHECK(verify("OK\n<wuwe-next></wuwe-next>", "OK"));
  CHECK(verify("OK\n<wuwe-next>one</wuwe-next>\n<wuwe-next>two</wuwe-next>", "OK"));
  CHECK(verify("OK\n<wuwe-next>one</wuwe-next>\nmore", "OK\n<wuwe-next>one</wuwe-next>\nmore"));
  CHECK(verify("OK\n<wuwe-next>/approve</wuwe-next>", "OK"));
  CHECK(verify("OK\n<wuwe-next>bad\ttext</wuwe-next>", "OK"));
  CHECK(verify("OK\n<wuwe-next>" + std::string(600, 'a') + "</wuwe-next>", "OK"));
  for (const std::string plain : { "",
         "\n\n",
         " <wuw",
         "normal <wuwe-next>x</wuwe-next>",
         "```xml\n<wuwe-next>x</wuwe-next>\n```",
         "  ~~~\n<wuwe-next>x</wuwe-next>\n  ~~~\n",
         "    <wuwe-next>literal</wuwe-next>",
         "\t\n\r\n  \n" })
    CHECK(verify(plain, plain));
  CHECK(verify("OK\n<wuwe-next>\xe2\x80\x8b"
               "hidden</wuwe-next>",
    "OK"));
  CHECK(verify("OK\n<wuwe-next>!run</wuwe-next>", "OK"));
  CHECK(verify("OK\n<wuwe-next>\xff</wuwe-next>", "OK"));
  CHECK(verify("<wuwe-next>No body</wuwe-next>", ""));
  CHECK(verify("OK\n<wuwe-next>Next</wuwe-next>\n\n", "OK", "Next"));
  for (const std::string literal : { "  <wuwe-next>literal</wuwe-next>",
         "A\r\n<wuwe-next>literal</wuwe-next>\r\nB",
         "A\n<wuwe-next>literal</wuwe-next>\n\nB",
         "A\n<wuwe-next>literal\nB" })
    CHECK(verify(literal, literal));
  // Both regressions previously reduced the entire body to just A, newline, B.
  const std::string repeated = "A\n<wuwe-next>one</wuwe-next>\n<wuwe-next>two</wuwe-next>\nB";
  const std::string longLine = "A\n<wuwe-next>" + std::string(520, 'a') + "</wuwe-next>\nB";
  for (const auto& literal :
    { repeated,
      longLine,
      repeated + "\r\n" + longLine,
      std::string("A\r\n<wuwe-next>中文</wuwe-next>\r\n\r\n<wuwe-next>Two</wuwe-next>\n下文") }) {
    CHECK(verify(literal, literal));
    CHECK(verify(literal + "\n<wuwe-next>Next</wuwe-next>", literal, "Next"));
  }
  CHECK(verify("OK\n<wuwe-next>one</wuwe-next>\r\n\r\n<wuwe-next>two</wuwe-next>", "OK"));
  CHECK(verify("```md\n<wuwe-next>literal</wuwe-next>\n```\n<wuwe-next>Next</wuwe-next>",
    "```md\n<wuwe-next>literal</wuwe-next>\n```",
    "Next"));
  CHECK(verify(" \n\t\n<wuwe-next>Next</wuwe-next>", " \n\t"));
  CHECK(verify("OK\n<wuwe-next>继续</wuwe-next>\n", "OK", "继续"));
  return client_contract();
}
