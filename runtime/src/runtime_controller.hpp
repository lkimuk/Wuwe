#ifndef WUWE_RUNTIME_CONTROLLER_HPP
#define WUWE_RUNTIME_CONTROLLER_HPP

#include "runtime_backend.hpp"
#include "runtime_session_manager.hpp"
#include "workspace_git.hpp"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QHash>
#include <QVariantList>
#include <cstdint>
#include <functional>
#include <memory>
#include <stop_token>

namespace wuwe::runtime {
namespace context { struct history; }

class skill_manager;
class controller final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantMap contextUsage READ contextUsage NOTIFY contextChanged)
  Q_PROPERTY(QString workspace READ workspace NOTIFY statusChanged)
  Q_PROPERTY(QString gitBranch READ gitBranch NOTIFY gitBranchChanged)
  Q_PROPERTY(QString permissionMode READ permissionMode NOTIFY statusChanged)
  Q_PROPERTY(bool legacyWorkspace READ legacyWorkspace NOTIFY statusChanged)
  Q_PROPERTY(bool workspaceConnected READ workspaceConnected NOTIFY statusChanged)
  Q_PROPERTY(QString draftPrompt READ draftPrompt WRITE setDraftPrompt NOTIFY draftPromptChanged)
  Q_PROPERTY(QString promptSuggestion READ promptSuggestion NOTIFY promptSuggestionChanged)
  Q_PROPERTY(QStringList draftImages READ draftImages NOTIFY draftImagesChanged)
  Q_PROPERTY(QVariantList messages READ messages NOTIFY messagesChanged)
  Q_PROPERTY(bool running READ running NOTIFY runningChanged)
  Q_PROPERTY(bool savePending READ savePending NOTIFY savePendingChanged)
  Q_PROPERTY(bool readPending READ readPending NOTIFY statusChanged)
  Q_PROPERTY(bool canSubmit READ canSubmit NOTIFY statusChanged)
  Q_PROPERTY(QVariantMap interaction READ interaction NOTIFY statusChanged)
  Q_PROPERTY(bool canSteer READ canSteer NOTIFY statusChanged)
  Q_PROPERTY(bool savingFeedback READ savingFeedback NOTIFY feedbackChanged)
  Q_PROPERTY(QString approvalText READ approvalText NOTIFY statusChanged)
  Q_PROPERTY(bool approved READ approved NOTIFY statusChanged)
  Q_PROPERTY(QString status READ status NOTIFY statusChanged)
  Q_PROPERTY(QString operationError READ operationError NOTIFY operationErrorChanged)
  Q_PROPERTY(QVariantList sessions READ sessions NOTIFY sessionsChanged)
  Q_PROPERTY(QString activeSessionId READ activeSessionId NOTIFY activeSessionChanged)

public:
  explicit controller(std::shared_ptr<backend> backend, std::shared_ptr<session_manager> sessions,
    QObject* parent = nullptr);

  ~controller() override { compact_stop_.request_stop(); }
  QVariantMap contextUsage() const;
  void updateModelWindow(std::string key, llm_model_window window);
  Q_INVOKABLE bool configureContext(int window, int threshold);
  Q_INVOKABLE void compactSession();
  [[nodiscard]] QString draftPrompt() const;
  void setDraftPrompt(const QString& value);
  QString promptSuggestion() const { return suggestion_.visible; }
  void setPromptSuggestionsEnabled(bool enabled);
  Q_INVOKABLE void dismissPromptSuggestion();
  void setSkills(skill_manager* manager);
  void setImageDirectory(const QString& directory);
  QStringList draftImages() const { return draft_images_; }
  bool stageImage(const QByteArray& png);
  Q_INVOKABLE void discardImage(int index);
  Q_INVOKABLE QUrl imageUrl(const QString& id) const;
  Q_INVOKABLE QVariantList searchChats(const QString& query) const { return sessions_->search(query); }
  Q_INVOKABLE bool renameSession(const QString& id, const QString& title);
  [[nodiscard]] QVariantList messages() const;
  [[nodiscard]] bool running() const noexcept;
  [[nodiscard]] QString status() const { return compacting_ ? QStringLiteral("compacting") : status_; }
  [[nodiscard]] QString operationError() const { return operation_error_; }
  [[nodiscard]] QVariantList sessions() const;
  [[nodiscard]] QString activeSessionId() const;

  using workspace_factory = std::function<std::shared_ptr<backend>(const QString&, workspace_catalog)>;
  void reloadModel();
  void invalidateServices() { refresh_services_ = true; }
  void setWorkspaceFactory(workspace_factory factory);
  Q_INVOKABLE bool trustedProject(const QUrl& folder) const;
  bool workspaceFolderMatches() const;
  QString workspace() const { return workspace_; }
  QString permissionMode() const;
  bool legacyWorkspace() const { return legacy_session_; }
  Q_INVOKABLE bool setPermissionMode(const QString& mode);
  bool workspaceConnected() const { return workspace_.isEmpty() || backend_ != nullptr; }
  QString gitBranch() const { return git_.branch(); }
  Q_INVOKABLE void refreshGitBranch() { git_.refresh(); }
  Q_INVOKABLE void loadGitBranches();
  Q_INVOKABLE bool draftBranchSwitch(const QString& branch);
  Q_INVOKABLE QString workspaceDisplayPath(const QUrl& folder) const;
  Q_INVOKABLE bool createProjectChat(const QUrl& folder);
  Q_INVOKABLE bool openWorkspace(const QUrl& folder, bool fromComposer = false);
  Q_INVOKABLE bool reconnectWorkspace(bool confirmAuto = false);
  Q_INVOKABLE void disconnectWorkspace();
  bool savePending() const { return save_pending_; }
  Q_INVOKABLE void retrySave();
  bool readPending() const { return read_pending_; }
  Q_INVOKABLE void retryRead();
  bool canSubmit() const {
    return !save_pending_ && backend_ && !running_ && active_run_id_.isEmpty();
  }
  QVariantMap interaction() const;
  bool canSteer() const;
  bool savingFeedback() const { return saving_feedback_; }
  Q_INVOKABLE void respond(const QString& interactionId, const QVariantMap& response);
  Q_INVOKABLE void steer();
  Q_INVOKABLE void loadFeedback(int row, const QString& runId, bool useCorrection = false);
  Q_INVOKABLE void rate(int row, const QString& runId, const QString& kind, const QString& comment);
  QString approvalText() const;
  bool approved() const;
  Q_INVOKABLE void decide(bool allow);
  Q_INVOKABLE void submit();
  Q_INVOKABLE bool editUserMessage(int row, const QString& text);
  Q_INVOKABLE void cancel();
  Q_INVOKABLE QString createSession(const QString& title = {}, bool keepDraft = false);
  Q_INVOKABLE bool selectSession(const QString& id);
  Q_INVOKABLE bool removeSession(const QString& id);

signals:
  void contextChanged();
  void feedbackChanged();
  void feedbackSaved();
  void feedbackReady(int row, const QString& runId, const QString& kind, const QString& comment);
  void feedbackConflict(const QString& kind, const QString& comment);
  void gitBranchChanged();
  void gitBranchesReady(const QStringList& branches, bool ok);
  void draftPromptChanged();
  void draftImagesChanged();
  void promptSuggestionChanged();
  void messagesChanged();
  void runningChanged();
  void savePendingChanged();
  void statusChanged();
  void operationErrorChanged();
  void sessionsChanged();
  void activeSessionChanged();

private:
  enum class workspace_entry { picker, composer, saved_project };
  bool openWorkspaceImpl(const QUrl& folder, workspace_entry entry);
  void connectWorkspace(const session_record& record, const QString& folderId);
  QString restoreWorkspace(const session_record& record);
  void restore(bool keepDraft = false);
  void present();
  void setOperationError(const QString& message);
  void save();
  bool submitPrompt(const QString& prompt, std::size_t keep, bool clearDraft);
  bool submitPrepared(run_request request, const QString& prompt, std::size_t keep, bool clearDraft,
    const QStringList& ids, context::history history, std::size_t promptTokens);
  void restoreContext();
  void refreshContext();
  int compactLimit() const;
  int automaticWindow() const;
  int effectiveWindow() const;
  int outputReserve(int capacity) const;
  std::string catalog_key_;
  llm_model_window catalog_window_;
  llm_model_window detected_window_;
  void startCompaction(context::history history, std::function<void()> resume = {});
  session_summary summary_;
  QVariantMap last_context_;
  qint64 history_tokens_ {};
  bool compactable_ {};
  bool compacting_ {};
  std::stop_source compact_stop_;
  int context_window_ {}; // Manual override; zero follows the selected model.
  int compact_threshold_ {}; // -1 manual; 0 automatic; positive = tokens.
  bool save_pending_ {};
  bool read_pending_ {};
  std::uint64_t beginDispatch();
  bool finishDispatch(std::uint64_t generation);
  void dispatch(std::function<void(backend&, run_callback)> operation);
  template<class Submit, class Apply>
  void dispatchWrite(Submit submit, Apply apply);
  void applySnapshot(run_snapshot snapshot);
  void schedulePoll();
  void sendQueuedInput();
  std::optional<agent::runtime::interaction_request> interaction_;
  std::optional<agent::host::steer_run_request> queued_input_;
  void syncFeedback(int row, const QString& runId, std::optional<agent::runtime::human_feedback> change,
    bool useCorrection);
  void applyFeedbackResult(int row, const QString& runId, std::uint64_t revision,
    const std::optional<agent::runtime::human_feedback>& change,
    const std::optional<feedback_state>& current, bool useCorrection);
  bool saving_feedback_ {};

  skill_manager* skills_ = nullptr;
  workspace_git git_;
  workspace_factory factory_;
  std::shared_ptr<backend> default_backend_;
  struct workspace_connection {
    std::shared_ptr<backend> current;
    std::shared_ptr<backend> recovery; // Only used until a pre-upgrade turn finishes.
    QString folderId;
  };
  QHash<QString, workspace_connection> connections_;
  QString workspace_;
  workspace_mode mode_ {workspace_mode::manual};
  bool legacy_session_ {};
  bool refresh_services_ {};
  bool model_change_pending_ {};
  std::shared_ptr<backend> backend_;
  std::shared_ptr<session_manager> sessions_;
  QString image_directory_;
  QStringList draft_images_;
  void clearImages(bool discard);
  void removeImages(const QStringList& ids);
  QString draft_prompt_;
  bool suggestions_enabled_ = false;
  struct suggestion_state {
    std::string run_id;
    std::optional<std::string> pending;
    QString visible;

    void receive(const agent::host::host_event& event);
    bool finish(const QString& question);
  } suggestion_;
  std::vector<session_message> messages_;
  QString partial_;
  std::optional<agent::host::approval_view> approval_;
  std::uint64_t generation_ {};
  bool cancel_requested_ {};
  bool recovering_ {};
  QVariantMap pending_plan_; // Publish only the latest snapshot after draining an event page chain.
  QString active_run_id_;
  // Local errors must never overwrite the durable run status.
  QString operation_error_;
  QString status_ { QStringLiteral("ready") };
  std::uint64_t revision_ { 0 };
  std::uint64_t event_sequence_ { 0 };
  QTimer poll_timer_;
  bool poll_in_flight_ { false };
  bool running_ { false };
};

} // namespace wuwe::runtime

#endif // WUWE_RUNTIME_CONTROLLER_HPP
