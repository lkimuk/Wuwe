#include "runtime_services.hpp"
#include <wuwe/net/default_http_client.h>

namespace wuwe::runtime {
http_response service_http::send(const http_request& input) {
  auto request = input;
  request.follow_redirects = false;
  std::string body;
  bool overflow = false;
  auto response = default_http_client{}.send_stream(request, [&](std::string_view chunk) {
    if (body.size() + chunk.size() > 1024 * 1024) {
      overflow = true;
      return false;
    }
    body.append(chunk);
    return true;
  }, stop_);
  if (overflow) response.error_code = std::make_error_code(std::errc::message_size);
  response.body = std::move(body);
  return response;
}

} // namespace wuwe::runtime
