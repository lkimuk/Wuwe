#include "runtime_services.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <mutex>
#include <wuwe/agent/knowledge/knowledge_splitter.hpp>
#include <wuwe/agent/knowledge/sqlite_knowledge_index.hpp>
#include <wuwe/agent/memory/openai_embedding_model.hpp>
#include <wuwe/common/sha256.hpp>

namespace wuwe::runtime {
namespace {
namespace kb = agent::knowledge;
using json = nlohmann::json;

agent::memory::openai_embedding_model embedder(const QVariantMap& settings, std::stop_token stop = {}) {
  auto base = settings.value("baseUrl").toString();
  const auto model = settings.value("model").toString();
  const bool auth = settings.value("requireKey").toBool();
  auto key = auth ? qgetenv("WUWE_RUNTIME_EMBEDDING_API_KEY").toStdString() : std::string{};
  if (base.isEmpty() || model.isEmpty() || (auth && key.empty())) throw std::invalid_argument("Missing embedding configuration");
  while (base.endsWith('/')) base.chop(1);
  if (base.endsWith("/v1")) base.chop(3);
  return agent::memory::openai_embedding_model({.base_url = base.toStdString(), .api_key = std::move(key),
    .model = model.toStdString(), .timeout = 10000, .max_retries = 0}, std::make_shared<service_http>(stop));
}

QByteArray read_document(const QFileInfo& info, QString tika) {
  constexpr int maxText = 256 * 1024;
  const bool text = QStringList{"md", "txt", "markdown"}.contains(info.suffix().toLower());
  const auto limit = text ? maxText : 8 * 1024 * 1024;
  QFile file(info.absoluteFilePath());
  if (!info.isFile() || info.isSymLink() || info.size() > limit || !file.open(QIODevice::ReadOnly))
    throw std::runtime_error("Invalid document");
  auto bytes = file.read(limit + 1);
  if (bytes.size() > limit || file.error() != QFileDevice::NoError) throw std::runtime_error("Read failure");
  if (!text) {
    if (tika.isEmpty() || !QStringList{"pdf", "docx", "pptx", "xlsx"}.contains(info.suffix().toLower()))
      throw std::invalid_argument("Unsupported document");
    while (tika.endsWith('/')) tika.chop(1);
    if (!tika.endsWith("/tika")) tika += "/tika";
    auto response = service_http{}.send({.method = "PUT", .url = tika.toStdString(),
      .headers = {{"Accept", "text/plain"}, {"Content-Type", "application/octet-stream"}},
      .body = bytes.toStdString(), .timeout = 15000});
    if (response.error_code || response.status_code != 200) throw std::runtime_error("Parsing failed");
    bytes = QByteArray::fromStdString(response.body);
  }
  if (bytes.size() > maxText || !bytes.isValidUtf8() || bytes.contains('\0') || bytes.trimmed().isEmpty())
    throw std::invalid_argument("Invalid document text");
  return bytes;
}
} // namespace

int probe_embedding(const QVariantMap& settings) {
  return static_cast<int>(embedder(settings).embed("Wuwe Runtime connection test").size());
}

namespace {
// Serialize short local database operations, never network I/O. SQLite must
// checkpoint any outstanding WAL before an index file can be removed.
std::mutex indexMutex;
QString knowledge_path(const QString& root, const QVariantMap& settings) {
  const auto id = common::sha256_hex(json::array({settings.value("baseUrl").toString().toStdString(),
    settings.value("model").toString().toStdString()}).dump());
  return QDir(root).filePath("knowledge-" + QString::fromStdString(id) + ".sqlite");
}

} // namespace

bool has_knowledge(const QString& root, const QVariantMap& settings) {
  return QFileInfo(knowledge_path(root, settings)).size() > 0;
}

bool clear_knowledge(const QString& root, const QVariantMap& settings) {
  std::unique_lock lock(indexMutex, std::try_to_lock);
  if (!lock) return false;
  const auto path = knowledge_path(root, settings);
  if (!QFileInfo::exists(path) || QFileInfo::exists(path + "-wal") || QFileInfo::exists(path + "-shm")) return false;
  return QFile::remove(path);
}

int index_document(const QString& root, const QVariantMap& settings, const QString& file) {
  const auto client = embedder(settings);
  const QFileInfo info(file);
  const auto bytes = read_document(info, settings.value("tikaUrl").toString());
  const auto title = info.fileName().toStdString();
  const auto id = common::sha256_hex(title + '\0' + bytes.toStdString());
  auto chunks = kb::knowledge_splitter({.max_chars = 2400, .overlap_chars = 160}).split(
    {.id = id, .title = title, .content = bytes.toStdString(), .source_uri = title});
  if (chunks.empty() || chunks.size() > 192) throw std::runtime_error("Invalid chunk count");
  std::vector<std::vector<float>> vectors;
  for (std::size_t i = 0; i < chunks.size();) {
    std::vector<std::string> texts;
    while (texts.size() < 12 && i < chunks.size()) {
      auto& chunk = chunks[i++];
      // The framework splitter uses byte offsets. Trim partial UTF-8 characters at overlaps.
      auto& text = chunk.content;
      while (!text.empty() && (text.front() & 0xc0) == 0x80) text.erase(0, 1);
      for (int n = 0; n < 3 && !QByteArrayView(text.data(), text.size()).isValidUtf8(); ++n) text.pop_back();
      if (text.empty()) throw std::runtime_error("Empty chunk");
      texts.push_back(text);
    }
    auto batch = client.embed_batch(texts);
    if (batch.size() != texts.size()) throw std::runtime_error("Incomplete batch");
    for (auto& vector : batch) {
      if (vector.empty() || (!vectors.empty() && vector.size() != vectors.front().size()))
        throw std::runtime_error("Invalid dimensions");
      vectors.push_back(std::move(vector));
    }
  }
  std::scoped_lock lock(indexMutex);
  kb::sqlite_knowledge_index index(QFileInfo(knowledge_path(root, settings)).filesystemFilePath());
  index.upsert_batch(chunks, vectors);
  return static_cast<int>(chunks.size());
}

std::string search_knowledge(const QString& root, const QVariantMap& settings, const std::string& query, std::stop_token stop) {
  const auto embedding = embedder(settings, stop).embed(query);
  if (stop.stop_requested() || embedding.empty()) throw std::runtime_error("Search cancelled");
  std::scoped_lock lock(indexMutex);
  if (!has_knowledge(root, settings)) throw std::runtime_error("Index cleared");
  kb::sqlite_knowledge_index index(QFileInfo(knowledge_path(root, settings)).filesystemFilePath());
  const auto results = index.search({.text = query, .limit = 5, .minimum_score = 0.15}, embedding);
  auto excerpts = json::array();
  for (const auto& hit : results) {
    const auto& chunk = hit.chunk;
    excerpts.push_back({{"source", chunk.source_uri}, {"start_line", chunk.start_line},
      {"end_line", chunk.end_line}, {"text", chunk.content}});
  }
  return json{{"excerpts", excerpts}}.dump();
}
} // namespace wuwe::runtime
