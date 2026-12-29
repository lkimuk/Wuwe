#pragma once

#include <QObject>
#include <QVariantMap>
#include <functional>

class MarkdownRenderer;
class QProcess;
namespace wuwe::runtime { class controller; }

// Desktop-only, user-initiated actions. Never register this as a model tool.
class TerminalLauncher final : public QObject {
  Q_OBJECT
public:
  using Starter = std::function<bool(QProcess&)>;
  TerminalLauncher(wuwe::runtime::controller& runtime, MarkdownRenderer& renderer, Starter starter = {});

  static bool isCommand(const QString& language, const QString& code);
  Q_INVOKABLE QVariantMap review(int row, int block);
  Q_INVOKABLE QString confirm();
  Q_INVOKABLE void cancel();

private:
  QVariantMap resolve(int row, int block) const;
  wuwe::runtime::controller& runtime_;
  MarkdownRenderer& renderer_;
  Starter starter_;
  QVariantMap pending_;
};
