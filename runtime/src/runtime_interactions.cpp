#include "runtime_controller.hpp"
#include "runtime_interaction_projection.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QPointer>
#include <QUuid>
#include <QtConcurrent/QtConcurrentRun>

#include <utility>

namespace wuwe::runtime {
namespace ar = agent::runtime;
namespace {
QString str(const std::string& s) {
  return QString::fromStdString(s);
}

// Worker only. Even a successful receipt may have been superseded. Read once
// after an ambiguous write; never retry against a newer revision automatically.
std::optional<feedback_state> readFeedbackAfterWrite(backend& service, const std::string& runId,
  const std::string& conversation, std::uint64_t revision,
  const std::optional<ar::human_feedback>& change) {
  if (change) {
    try {
      (void)service.submitFeedback({ runId, conversation, revision, *change });
    }
    catch (...) { // A lost acknowledgment is resolved by the same read below.
    }
  }
  try {
    return service.readFeedback(runId, conversation);
  }
  catch (...) {
    return std::nullopt;
  }
}
} // namespace

// Live writes run off the UI thread. A missing receipt means the write may
// have committed: poll the current journal cursor, never replay the request.
template<class Submit, class Apply>
void controller::dispatchWrite(Submit submit, Apply apply) {
  const auto generation = beginDispatch();
  (void)QtConcurrent::run([guard = QPointer<controller>(this),
                            generation,
                            service = backend_,
                            submit = std::move(submit),
                            apply = std::move(apply)] {
    std::optional<decltype(submit(*service))> result;
    try {
      result.emplace(submit(*service));
    }
    catch (...) { // Reconcile an ambiguous write with the same read as a known result.
    }
    QMetaObject::invokeMethod(
      QCoreApplication::instance(),
      [guard, generation, apply, result = std::move(result)] {
        if (!guard || !guard->finishDispatch(generation))
          return;
        if (result)
          apply(*guard, *result);
        if (!guard || generation != guard->generation_)
          return;
        if (guard->cancel_requested_)
          guard->cancel();
        else
          guard->schedulePoll();
      },
      Qt::QueuedConnection);
  });
}

QVariantMap controller::interaction() const {
  if (!interaction_)
    return {};
  return QJsonDocument::fromJson(QByteArray::fromStdString(nlohmann::json(*interaction_).dump()))
    .toVariant()
    .toMap();
}

void controller::respond(const QString& id, const QVariantMap& response) {
  if (!running_ || !interaction_ || str(interaction_->id) != id || poll_in_flight_ ||
      save_pending_ || status_ != "waiting_for_input")
    return;
  if (!workspaceFolderMatches()) {
    setOperationError(tr("Restore the original project folder to resume this task."));
    return;
  }
  agent::host::respond_interaction_request request { active_run_id_.toStdString(),
    sessions_->active()->conversation_id.toStdString(),
    revision_,
    interaction_->id };
  try {
    const auto bytes = QJsonDocument::fromVariant(response).toJson(QJsonDocument::Compact);
    request.response = nlohmann::json::parse(bytes.toStdString()).get<ar::interaction_response>();
    ar::validate(*interaction_, request.response);
  }
  catch (const std::exception&) {
    setOperationError(tr("Check your answers. Each text response must fit in 4 KiB."));
    return;
  }
  status_ = "resuming";
  setOperationError({});
  // Only a fresh view can consume the editor or reveal another question.
  dispatchWrite(
    [request = std::move(request)](backend& host) { return host.submitResponse(request); },
    [](controller& ui, const auto& result) {
      if (const auto* error = result.error_if()) {
        if (error->details.contains("reason") &&
            error->details.at("reason") == "interaction_response_too_large")
          ui.setOperationError(
            tr("Your reply exceeds the model budget. Shorten it and try again."));
        else if (error->message == "Cannot verify pinned skill")
          ui.setOperationError(
            tr("The original skill is unavailable. Restore its snapshot or stop the run."));
        else
          ui.setOperationError(tr("Could not resume. Refreshing the task."));
      }
      else if (ui.cancel_requested_) {
        // Stop can race the claim. Use its revision, never its status or a journal cursor.
        const auto& claim = *result.value_if();
        if (claim.run_id == ui.active_run_id_.toStdString() && claim.revision > ui.revision_)
          ui.revision_ = claim.revision;
      }
    });
  emit statusChanged();
}

bool controller::canSteer() const {
  return running_ && status_ == "running" && !interaction_ && !approval_ && !save_pending_ &&
         !cancel_requested_ && !queued_input_ && backend_ && backend_->supportsSteering() &&
         !active_run_id_.isEmpty() && draft_images_.isEmpty();
}

void controller::steer() {
  if (!canSteer() || draft_prompt_.trimmed().isEmpty())
    return;
  if (!workspaceFolderMatches()) {
    setOperationError(tr("Restore the original project folder to resume this task."));
    return;
  }
  const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
  const auto text = draft_prompt_.trimmed();
  agent::host::steer_run_request request { active_run_id_.toStdString(),
    sessions_->active()->conversation_id.toStdString(),
    { id.toStdString(), text.toStdString() } };
  if (!ar::valid_run_input(request.input)) {
    setOperationError(tr("Use a shorter instruction (up to 16 KiB)."));
    return;
  }
  // Save the outbox before admission. A receipt alone is not evidence of dispatch.
  session_message message { "user", text, QDateTime::currentMSecsSinceEpoch(), "queued" };
  message.input_id = id;
  try {
    sessions_->updateActive([&](session_record& record) {
      record.messages = messages_;
      record.messages.push_back(message);
    });
  }
  catch (...) {
    setOperationError(
      tr("Cannot save the message. Nothing was sent. Check storage and try again."));
    return;
  }
  messages_.push_back(std::move(message));
  queued_input_ = std::move(request);
  setDraftPrompt({});
  setOperationError({});
  if (!poll_in_flight_)
    sendQueuedInput();
  present();
}

void controller::sendQueuedInput() {
  auto request = std::move(*queued_input_);
  queued_input_.reset();
  if (status_ != "running" || interaction_ || approval_) {
    if (interactions::markUnsent(messages_, str(request.input.id))) {
      save();
      emit messagesChanged();
    }
    return;
  }
  const auto id = str(request.input.id);
  dispatchWrite([request = std::move(request)](backend& host) { return host.submitInput(request); },
    [id](controller& ui, const auto& result) {
      // A receipt (even a duplicate) confirms admission, never dispatch.
      if (!result && interactions::markUnsent(ui.messages_, id)) {
        ui.setOperationError(tr("Instruction not accepted. Check the chat before sending again."));
        ui.save();
        emit ui.messagesChanged();
      }
    });
  emit statusChanged(); // Re-enable the editor even if the next poll has no events.
}

void controller::loadFeedback(int index, const QString& runId, bool useCorrection) {
  syncFeedback(index, runId, std::nullopt, useCorrection);
}

void controller::rate(
  int index, const QString& runId, const QString& kind, const QString& comment) {
  ar::human_feedback change;
  try {
    change = ar::make_human_feedback(kind.toStdString(), comment.trimmed().toStdString());
  }
  catch (const std::exception&) {
    setOperationError(tr("Check your feedback. Use up to 4 KiB of text."));
    return;
  }
  syncFeedback(index, runId, std::move(change), false);
}

void controller::syncFeedback(
  int index, const QString& runId, std::optional<ar::human_feedback> change, bool useCorrection) {
  if (!canSubmit() || saving_feedback_ || !backend_->supportsFeedback() || index < 0 ||
      static_cast<std::size_t>(index) >= messages_.size())
    return;
  const auto& row = messages_[index];
  if (row.role != "assistant" || runId.isEmpty() || row.run_id != runId ||
      row.host_identity != str(backend_->identity()) || (change && !row.run_revision))
    return;
  // Snapshot the target before emitting signals: a synchronous slot can switch chats.
  auto work = [guard = QPointer<controller>(this),
                service = backend_,
                generation = generation_,
                index,
                runId,
                conversation = sessions_->active()->conversation_id.toStdString(),
                revision = row.run_revision,
                change = std::move(change),
                useCorrection]() mutable {
    auto current =
      readFeedbackAfterWrite(*service, runId.toStdString(), conversation, revision, change);
    QMetaObject::invokeMethod(
      QCoreApplication::instance(),
      [guard,
        generation,
        service,
        index,
        runId,
        revision,
        change = std::move(change),
        current = std::move(current),
        useCorrection] {
        if (!guard)
          return;
        guard->saving_feedback_ = false;
        emit guard->feedbackChanged();
        if (guard && generation == guard->generation_ && service == guard->backend_)
          guard->applyFeedbackResult(index, runId, revision, change, current, useCorrection);
      },
      Qt::QueuedConnection);
  };
  saving_feedback_ = true;
  setOperationError({});
  emit feedbackChanged();
  (void)QtConcurrent::run(std::move(work));
}

void controller::applyFeedbackResult(int index, const QString& runId, std::uint64_t revision,
  const std::optional<ar::human_feedback>& change, const std::optional<feedback_state>& current,
  bool useCorrection) {
  if (!canSubmit() || static_cast<std::size_t>(index) >= messages_.size())
    return;
  auto& target = messages_[index];
  if (target.run_id != runId || target.run_revision != revision)
    return;
  if (!current || current->revision < revision ||
      (change && current->revision == revision && current->value != change)) {
    setOperationError(change
                        ? tr("Could not verify the saved feedback. Your draft is still here.")
                        : tr("Could not load feedback. Check the original model and try again."));
    return;
  }
  const bool changed = interactions::applyFeedback(target, current->revision, current->value);
  const auto kind = target.feedback_kind;
  const auto comment = target.feedback_comment;
  if (changed) {
    save();
    emit messagesChanged();
  }
  if (change) {
    if (current->value == change)
      emit feedbackSaved();
    else
      emit feedbackConflict(kind, comment);
  }
  else if (useCorrection) {
    if (kind == "correction" && draftPrompt().isEmpty())
      setDraftPrompt(tr("Please revise the answer using this correction: %1").arg(comment));
    else if (kind != "correction")
      setOperationError(tr("This correction has changed. Review the latest feedback."));
  }
  else if (!savePending()) {
    emit feedbackReady(index, runId, kind, comment);
  }
}
} // namespace wuwe::runtime
