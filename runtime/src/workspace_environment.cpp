#include "workspace_environment.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>
#include <algorithm>

namespace wuwe::runtime {
using namespace std::chrono_literals;
namespace {

// Proxy endpoints are visible to child programs. Never copy a password, token,
// URL path or query string into that environment or a tool descriptor.
QString proxy_endpoint(QString value) {
  value = value.trimmed();
  if (value.isEmpty() || value.size() > 2048 || value.contains('@') || value.contains('%')) return {};
  if (!value.contains("://")) value.prepend("http://");
  const QUrl url(value, QUrl::StrictMode);
  const auto scheme = url.scheme();
  if (!url.isValid() || url.host().isEmpty() || url.port() == 0 || url.hasQuery() || url.hasFragment() ||
      (!url.path().isEmpty() && url.path() != "/") || (scheme != "http" && scheme != "https" &&
      scheme != "socks4" && scheme != "socks4a" && scheme != "socks5" && scheme != "socks5h")) return {};
  return QString::fromLatin1(url.toEncoded(QUrl::RemovePath));
}

QString windows_endpoint(const QString& servers, const QString& protocol) {
  if (!servers.contains('=')) return servers;
  for (const auto& entry : servers.split(';', Qt::SkipEmptyParts)) {
    if (entry.section('=', 0, 0).trimmed().compare(protocol, Qt::CaseInsensitive) == 0)
      return entry.section('=', 1);
  }
  return {};
}

QString bypass_rule(QString entry) {
  entry = entry.trimmed();
  // Windows <local> (all unqualified names) has no general NO_PROXY equivalent.
  if (entry.isEmpty() || entry.startsWith('<') || entry.contains('@') || entry.contains("://")) return {};
  if (entry.startsWith("*.")) entry.remove(0, 2);
  if (entry.endsWith(".*")) {
    const auto parts = entry.chopped(2).split('.');
    if (parts.size() > 3) return {};
    for (const auto& part : parts) {
      bool ok = false;
      const int octet = part.toInt(&ok);
      if (!ok || octet < 0 || octet > 255) return {};
    }
    return parts.join('.') + QString(".0").repeated(4 - parts.size()) + '/' + QString::number(parts.size() * 8);
  }
  if (entry != "*" && entry.contains('*')) return {};
  return entry;
}

void add_proxies(std::map<std::string, std::string>& out, const QProcessEnvironment& parent,
    const system_proxy& system) {
  const auto setting = [&](const QString& key) {
    return parent.value(key, parent.value(key.toUpper()));
  };
  const auto all = setting("all_proxy");
  bool use_system = false;
  for (const QString key : {QStringLiteral("http_proxy"), QStringLiteral("https_proxy"), QStringLiteral("all_proxy")}) {
    auto endpoint = setting(key);
    if (endpoint.isEmpty() && key != "all_proxy" && all.isEmpty()) {
      endpoint = windows_endpoint(system.servers, key.section('_', 0, 0));
      use_system |= !endpoint.isEmpty();
    }
    const auto safe = proxy_endpoint(endpoint);
    if (!safe.isEmpty()) out[key.toStdString()] = safe.toStdString();
  }
  const auto bypass = setting("no_proxy");
  const auto rules = bypass.isEmpty() && use_system ? system.bypass : bypass;
  QStringList hosts {"localhost", "127.0.0.1", "::1"};
  for (const auto& item : rules.split(QRegularExpression("[;,\\s]+"), Qt::SkipEmptyParts)) {
    const auto rule = bypass_rule(item);
    // curl recognizes the wildcard only when it is the entire NO_PROXY value.
    if (rule == "*") {
      out["no_proxy"] = "*";
      return;
    }
    if (!rule.isEmpty()) hosts.append(rule);
  }
  hosts.removeDuplicates();
  out["no_proxy"] = hosts.join(',').toStdString();
}
} // namespace

system_proxy local_system_proxy() {
#ifdef Q_OS_WIN
  QSettings settings(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings"),
    QSettings::NativeFormat);
  if (settings.value("ProxyEnable").toBool())
    return {settings.value("ProxyServer").toString(), settings.value("ProxyOverride").toString()};
#endif
  return {};
}

workspace_environment workspace_environment::resolve(const QString& root, const QProcessEnvironment& parent,
    const system_proxy& proxy) {
  workspace_environment result;
  auto& out = result.variables;
  // Git resolves global and URL-specific settings itself, including explicit
  // proxy exceptions. Never parse a user's gitconfig or forward GIT_* overrides.
  auto directory = [&](const char* key) {
    const auto path = parent.value(QString::fromLatin1(key));
    if (!QDir::isAbsolutePath(path) || path.isEmpty()) return;
    const QFileInfo info(path);
    const auto canonical = info.canonicalFilePath();
    if (!info.isDir() || canonical.isEmpty() || (canonical + '/').startsWith(root + '/', Qt::CaseInsensitive)) return;
    out[key] = QDir::toNativeSeparators(canonical).toStdString();
  };
  directory("HOME");
  directory("XDG_CONFIG_HOME");
#ifdef Q_OS_WIN
  directory("USERPROFILE");
  directory("APPDATA");
  directory("LOCALAPPDATA");
  if (!out.contains("HOME") && out.contains("USERPROFILE")) out["HOME"] = out.at("USERPROFILE");
#endif
  add_proxies(out, parent, proxy);
  bool ok = false;
  const auto seconds = parent.value("WUWE_RUNTIME_MAX_COMMAND_SECONDS").toInt(&ok);
  if (ok && seconds >= 1 && seconds <= 7200) result.maximum = std::chrono::seconds(seconds);
  return result;
}

std::chrono::milliseconds workspace_environment::timeout(const QString& command) const {
  // Don't try to parse arbitrary shell code. These defaults only apply when
  // timeout_ms is omitted; the host cap and cancellation always apply.
  static const QRegularExpression build(R"(\b(cmake|ctest|msbuild|ninja|make|gmake|gradle|mvn|cargo|dotnet|npm|pnpm|yarn|build|package)\b)",
    QRegularExpression::CaseInsensitiveOption);
  static const QRegularExpression network(R"(\b(git|curl|wget|gh|ssh|scp|rsync|pip|pip3)\b|https?://)",
    QRegularExpression::CaseInsensitiveOption);
  const auto duration = command.contains(build) ? 15min : command.contains(network) ? 5min : 2min;
  return (std::min)(maximum, std::chrono::duration_cast<std::chrono::milliseconds>(duration));
}

} // namespace wuwe::runtime
