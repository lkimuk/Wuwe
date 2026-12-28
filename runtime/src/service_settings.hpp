#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

namespace wuwe::runtime {

// Application-owned settings. The QML boundary carries no credential values.
class service_settings final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantMap knowledge READ knowledge NOTIFY knowledgeChanged)
  Q_PROPERTY(QVariantList mcpServers READ mcpServers NOTIFY serversChanged)
  Q_PROPERTY(bool knowledgeInvalid READ knowledgeInvalid NOTIFY knowledgeChanged)
  Q_PROPERTY(bool serversInvalid READ serversInvalid CONSTANT)
  Q_PROPERTY(bool hasKnowledge READ hasKnowledge NOTIFY knowledgeChanged)
  Q_PROPERTY(bool testing READ testing NOTIFY testingChanged)
public:
  explicit service_settings(const QString& directory);
  QVariantMap knowledge() const { return knowledge_; }
  QVariantList mcpServers() const { return servers_; }
  bool knowledgeInvalid() const { return knowledge_invalid_; }
  bool serversInvalid() const { return servers_invalid_; }
  bool hasKnowledge() const;
  Q_INVOKABLE void importKnowledge(const QUrl& file);
  Q_INVOKABLE QString clearKnowledge();
  bool testing() const { return testing_; }
  Q_INVOKABLE QString saveKnowledgeSettings(const QString& baseUrl, const QString& model,
    bool requireKey, const QString& tikaUrl);
  Q_INVOKABLE QString resetKnowledgeSettings();
  Q_INVOKABLE void testEmbedding();
  Q_INVOKABLE void testMcpServer(const QString& id);
  Q_INVOKABLE QString saveMcpServer(const QString& original, const QVariantMap& draft);
  Q_INVOKABLE QString setMcpServerEnabled(const QString& id, bool enabled);
  Q_INVOKABLE QString removeMcpServer(const QString& id);
signals:
  void knowledgeChanged();
  void importFinished(bool success, const QString& message);
  void serversChanged();
  void testingChanged();
  void mcpTested(bool success, const QString& message);
  void embeddingTested(bool success, const QString& message);
private:
  QString persistServers(const QVariantList& servers);
  QString root_;
  QString knowledge_path_, servers_path_;
  QVariantMap knowledge_;
  QVariantList servers_;
  bool knowledge_invalid_ {}, servers_invalid_ {}, testing_ {};
};
} // namespace wuwe::runtime
