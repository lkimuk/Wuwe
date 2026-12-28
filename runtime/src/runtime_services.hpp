#pragma once

#include <QString>
#include <QVariantMap>
#include <stop_token>
#include <wuwe/net/http_client.h>

namespace wuwe {
class composite_tool_provider;
namespace runtime {
// Shared transport for probes, document processing and approved calls.
class service_http final : public http_client {
public:
  explicit service_http(std::stop_token stop = {}) : stop_(stop) {}
  http_response send(const http_request& input) override;
private:
  std::stop_token stop_;
};

bool probe_mcp(const QVariantMap& server);
std::string invoke_mcp(const QVariantMap& server, bool list, const std::string& arguments, std::stop_token stop);
int probe_embedding(const QVariantMap& settings);
bool has_knowledge(const QString& root, const QVariantMap& settings);
bool clear_knowledge(const QString& root, const QVariantMap& settings);
int index_document(const QString& root, const QVariantMap& settings, const QString& file);
std::string search_knowledge(const QString& root, const QVariantMap& settings, const std::string& query, std::stop_token stop);
std::string register_services(composite_tool_provider& tools, const QString& root);
} // namespace runtime
} // namespace wuwe
