#include "runtime_interaction_projection.hpp"
#include <QCoreApplication>
#include <algorithm>
#include <utility>

namespace wuwe::runtime::interactions {
namespace ar = agent::runtime;
namespace {
QString str(const std::string& s) {
  return QString::fromStdString(s);
}

// Present only user-provided values, not the model's tool JSON or private state.
QString responseText(const ar::interaction_response& response) {
  using enum ar::interaction_response::action;
  switch (response.decision) {
    case confirm:
      return QCoreApplication::translate("wuwe::runtime::controller", "Confirmed the proposal");
    case decline:
      return QCoreApplication::translate("wuwe::runtime::controller", "Declined");
    case revise:
      return QCoreApplication::translate("wuwe::runtime::controller", "Requested changes: %1")
        .arg(str(response.revision));
    case feedback: {
      const auto& value = *response.feedback;
      using enum agent::core::feedback_kind;
      const auto label = value.kind == positive
                           ? QCoreApplication::translate("wuwe::runtime::controller", "Helpful")
                         : value.kind == negative
                           ? QCoreApplication::translate("wuwe::runtime::controller", "Not helpful")
                         : value.kind == preference
                           ? QCoreApplication::translate("wuwe::runtime::controller", "Preference")
                           : QCoreApplication::translate("wuwe::runtime::controller", "Correction");
      return value.comment.empty() ? label : label + ": " + str(value.comment);
    }
    case answer: {
      QStringList answers;
      for (const auto& item : response.answers) {
        QStringList parts;
        for (const auto& choice : item.selected)
          parts.append(str(choice));
        if (!item.text.empty())
          parts.append(str(item.text));
        answers.append(parts.join(", "));
      }
      return answers.join('\n');
    }
  }
  return {};
}
} // namespace

std::vector<session_message>::reverse_iterator originalPrompt(std::vector<session_message>& rows) {
  return std::find_if(rows.rbegin(), rows.rend(), [](const auto& m) {
    return m.role == "user" && m.input_id.isEmpty();
  });
}

bool markUnsent(std::vector<session_message>& rows, QStringView id) {
  const auto original = originalPrompt(rows);
  if (original == rows.rend() || id.isEmpty())
    return false;
  for (auto it = original.base(); it != rows.end(); ++it) {
    if (it->state == "queued" && it->input_id == id) {
      it->state = "unsent";
      return true;
    }
  }
  return false;
}

bool reconcile(std::vector<session_message>& rows,
  std::span<const ar::interaction_exchange> exchanges,
  const std::optional<ar::run_input_log>& inputs, turn_phase phase, qint64 timestamp) {
  const bool finished = phase == turn_phase::finished;
  bool changed = false;
  const auto original = originalPrompt(rows);
  if (original == rows.rend())
    return false;
  const auto first = static_cast<std::size_t>(original.base() - rows.begin());
  const auto add = [&](const QString& id,
                     const QString& content,
                     const QString& state,
                     const QString& prompt = {},
                     const ar::interaction_exchange* exchange = nullptr) {
    auto pos = std::find_if(rows.begin() + first, rows.end(), [&](const auto& row) {
      return row.input_id == id && (row.state == "answered") == (state == "answered");
    });
    if (pos == rows.end()) {
      session_message row { "user", content, timestamp, state };
      row.input_id = id;
      row.interaction_prompt = prompt;
      if (exchange)
        row.exchange = *exchange;
      const auto end = std::find_if(
        rows.begin() + first, rows.end(), [](const auto& m) { return m.role == "assistant"; });
      rows.insert(end, std::move(row));
      changed = true;
    }
    else if (pos->state != state || pos->content != content || pos->interaction_prompt != prompt ||
             (exchange && pos->exchange != *exchange)) {
      if (exchange)
        pos->exchange = *exchange;
      pos->interaction_prompt = prompt;
      pos->state = state;
      pos->content = content;
      changed = true;
    }
  };
  for (const auto& exchange : exchanges) {
    QStringList prompts;
    for (const auto& q : exchange.request.questions)
      prompts.append(str(q.prompt));
    if (prompts.empty())
      prompts.append(str(exchange.request.prompt));
    add("interaction:" + str(exchange.request.id),
      responseText(exchange.response),
      "answered",
      prompts.join('\n'),
      &exchange);
  }
  if (inputs) {
    const auto& log = *inputs;
    for (std::size_t i = 0; i < log.messages.size(); ++i) {
      const auto& item = log.messages[i];
      add(str(item.id),
        str(item.text),
        i < log.dispatched ? "dispatched"
        : finished         ? "unsent"
                           : "queued");
    }
  }
  if (phase != turn_phase::running) {
    for (auto it = rows.begin() + first; it != rows.end(); ++it) {
      if (it->state != "queued")
        continue;
      if (!finished && inputs &&
          std::any_of(inputs->messages.begin(), inputs->messages.end(), [&](const auto& m) {
            return str(m.id) == it->input_id;
          }))
        continue;
      it->state = "unsent";
      changed = true;
    }
  }
  return changed;
}

bool applyFeedback(
  session_message& row, std::uint64_t revision, const std::optional<ar::human_feedback>& value) {
  const auto kind = value ? str(agent::core::to_string(value->kind)) : QString {};
  const auto comment = value ? str(value->comment) : QString {};
  if (row.run_revision == revision && row.feedback_kind == kind && row.feedback_comment == comment)
    return false;
  row.run_revision = revision;
  row.feedback_kind = kind;
  row.feedback_comment = comment;
  return true;
}
} // namespace wuwe::runtime::interactions
