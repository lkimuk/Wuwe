#include "runtime_controller.hpp"
#include "runtime_context.hpp"
#include <wuwe/agent/llm/context_compactor.hpp>

#include <QDateTime>
#include <QFutureWatcher>
#include <QSettings>
#include <QtConcurrent/QtConcurrentRun>

namespace wuwe::runtime {
namespace {
QString settingsKey(const context_profile& profile) {
  return "Context/" + QString::fromStdString(profile.model_key);
}

QString sourceName(llm_window_source source) {
  switch (source) {
    case llm_window_source::catalog: return "catalog";
    case llm_window_source::input_limit: return "input";
    case llm_window_source::builtin: return "builtin";
    default: return "reference";
  }
}
} // namespace

void controller::updateModelWindow(std::string key, llm_model_window window) {
  // The active workspace and plain chats use the same connection catalog.
  // Never re-create a Host (or disturb an approval) just to update the meter.
  const bool active = backend_ && backend_->contextProfile().model_key == key;
  if (backend_ && !active && !model_change_pending_) return;
  catalog_key_ = std::move(key);
  catalog_window_ = window;
  if (active && !model_change_pending_) {
    detected_window_ = window;
    emit contextChanged();
  }
}

int controller::automaticWindow() const {
  const auto n = detected_window_.tokens;
  return n <= 10000000 && context::validWindow(static_cast<int>(n)) ? static_cast<int>(n) : context::default_window;
}

int controller::effectiveWindow() const {
  if (context_window_) return context_window_;
  // The 128K reference alone must not impose a hard cap on an unknown model.
  const auto n = detected_window_.tokens;
  if (n > 10000000 || !context::validWindow(static_cast<int>(n))) return 0;
  return static_cast<int>(n);
}

int controller::outputReserve(int capacity) const {
  return context::reserve(capacity, detected_window_.max_output_tokens);
}

void controller::restoreContext() {
  context_window_ = compact_threshold_ = 0;
  const auto profile = backend_ ? backend_->contextProfile() : context_profile{};
  detected_window_ = !catalog_key_.empty() && profile.model_key == catalog_key_ ? catalog_window_ : profile.window;
  if (!profile.settings_file.empty()) {
    QSettings settings(QString::fromStdString(profile.settings_file), QSettings::IniFormat);
    const auto values = settings.value(settingsKey(profile)).toList();
    if (values.size() == 2) {
      const int window = values[0].toInt(), threshold = values[1].toInt();
      if (context::validWindow(window)) context_window_ = window;
      // Keep an absolute threshold across refreshes; compactLimit clamps it
      // to a smaller deployment's budget without overwriting the preference.
      if (threshold == -1 || (threshold >= 1024 && threshold <= 10000000)) compact_threshold_ = threshold;
    }
  }
  if (!backend_ || last_context_.value("host").toString() != QString::fromStdString(backend_->identity()))
    last_context_.clear();
  refreshContext();
}

bool controller::configureContext(int window, int threshold) {
  if (!canSubmit() || (window && !context::validWindow(window))) return false;
  const auto capacity = window ? window : automaticWindow();
  if (threshold != -1 && threshold != 0 && (threshold < 1024 || threshold > capacity - outputReserve(capacity)))
    return false;
  const auto profile = backend_->contextProfile();
  if (!profile.client || profile.settings_file.empty()) return false;
  QSettings settings(QString::fromStdString(profile.settings_file), QSettings::IniFormat);
  settings.setValue(settingsKey(profile), QVariantList{window, threshold});
  settings.sync();
  if (settings.status() != QSettings::NoError) return false;
  context_window_ = window;
  compact_threshold_ = threshold;
  emit contextChanged();
  return true;
}

int controller::compactLimit() const {
  const auto capacity = context_window_ ? context_window_ : automaticWindow();
  const auto input = capacity - outputReserve(capacity);
  return compact_threshold_ ? (std::min)(compact_threshold_, input) : input * 9 / 10;
}

void controller::refreshContext() {
  const auto history = context::project(messages_, summary_);
  history_tokens_ = static_cast<qint64>(history.tokens);
  compactable_ = history.canCompact();
  emit contextChanged();
}

QVariantMap controller::contextUsage() const {
  const auto capacity = context_window_ ? context_window_ : automaticWindow();
  const auto profile = backend_ ? backend_->contextProfile() : context_profile{};
  // A completed turn's temporary tool results, Skills and pixels are not replayed
  // next turn. Show that round separately from the projected history.
  // Per-run Skill schemas are priced again for the next selection, not replayed.
  const auto overhead = last_context_.value("system").toLongLong() +
    last_context_.value("tools").toLongLong() + last_context_.value("mcp").toLongLong() -
    last_context_.value("skillToolTokens").toLongLong();
  auto last = last_context_;
  last.remove("host");
  const auto source = context_window_ ? QStringLiteral("manual") : effectiveWindow()
    ? sourceName(detected_window_.source) : QStringLiteral("reference");
  return {{"window", capacity}, {"reference", source == "reference"}, {"reserve", outputReserve(capacity)},
    {"windowSource", source}, {"autoWindow", automaticWindow()}, {"maxOutput", static_cast<qint64>(detected_window_.max_output_tokens)},
    {"threshold", compact_threshold_}, {"limit", compactLimit()}, {"history", history_tokens_},
    {"used", history_tokens_ + overhead}, {"last", last}, {"compactable", compactable_},
    {"supported", bool(profile.client)}, {"configurable", !profile.settings_file.empty()},
    {"compacting", compacting_}, {"count", summary_.count}, {"timestamp", summary_.timestamp},
    {"before", summary_.before}, {"after", summary_.after}};
}

void controller::compactSession() {
  if (!canSubmit() || !compactable_ || !workspaceFolderMatches()) return;
  startCompaction(context::project(messages_, summary_));
}

void controller::startCompaction(context::history history, std::function<void()> resume) {
  auto client = backend_->contextProfile().client;
  if (!client || !history.canCompact()) return;
  const auto covered = history.ends[history.ends.size() - 2]; // leave the newest real pair intact
  history.messages.resize(history.prefixSize());
  const auto window = context_window_ ? context_window_ : automaticWindow();
  compact_stop_ = {};
  setOperationError({});
  compacting_ = running_ = true;
  const auto session = activeSessionId();
  const auto generation = ++generation_;
  emit contextChanged();
  emit statusChanged();
  emit runningChanged();
  using result = std::optional<agent::llm::context_summary>;
  auto* watcher = new QFutureWatcher<result>(this);
  connect(watcher, &QFutureWatcher<result>::finished, this,
    [this, watcher, generation, session, covered, resume = std::move(resume)] {
      watcher->deleteLater();
      if (generation != generation_) return;
      // Keep the controller busy until updateActive has emitted sessionsChanged:
      // a synchronous observer must not switch the target chat mid-commit.
      const bool cancelled = compact_stop_.stop_requested() || model_change_pending_ ||
        session != activeSessionId() || !workspaceFolderMatches();
      const auto output = watcher->result();
      bool saved = false;
      if (!cancelled && output) {
        session_summary next{QString::fromStdString(output->text), covered,
          QDateTime::currentMSecsSinceEpoch(), static_cast<qint64>(output->before),
          static_cast<qint64>(output->after), summary_.count + 1};
        try {
          sessions_->updateActive([&](session_record& record) { record.summary = next; });
          summary_ = std::move(next);
          saved = true;
        } catch (...) {
          setOperationError(tr("Could not save the summary. Chat history is unchanged."));
        }
      } else if (!cancelled) {
        setOperationError(tr("No shorter summary was available. History is unchanged. Retry or use manual mode."));
      }
      refreshContext();
      compacting_ = running_ = false;
      if (model_change_pending_) { reloadModel(); return; }
      if (saved && resume && !compact_stop_.stop_requested()) resume();
      emit contextChanged();
      if (!running_) { emit statusChanged(); emit runningChanged(); }
    });
  watcher->setFuture(QtConcurrent::run([client = std::move(client), prefix = std::move(history.messages),
      window, output = outputReserve(window), stop = compact_stop_.get_token()]() -> result {
    try { return agent::llm::compact_history(*client, prefix, window, stop, output); }
    catch (...) { return {}; }
  }));
}
} // namespace wuwe::runtime
