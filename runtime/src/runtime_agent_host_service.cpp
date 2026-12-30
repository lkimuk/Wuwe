#include "runtime_agent_host_service.hpp"
#include "runtime_context.hpp"
#include "prompt_suggestion_client.hpp"
#include "runtime_skill_package.hpp"
#include "runtime_plan_policy.hpp"
#include <wuwe/agent/skills/skill_tool_provider.hpp>

#include <wuwe/agent/runtime/sqlite_agent_run_store.hpp>
#include <wuwe/common/sha256.hpp>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QLockFile>
#include <algorithm>
#include <chrono>
#include <iterator>
#include <limits>
#include <map>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace wuwe::runtime {
namespace {
namespace host = agent::host;
namespace ar = agent::runtime;

host::host_error make_error(host::host_error_code code, std::string message) {
  return { .code = code, .message = std::move(message) };
}

// A missing journal is not evidence of a crash: another Host or process
// can own the same database. Lock a canonical path and an opaque per-run key.
std::shared_ptr<void> acquire_worker(const std::shared_ptr<ar::agent_run_store>& store,
    const std::string& id) {
  if (const auto sqlite = std::dynamic_pointer_cast<ar::sqlite_agent_run_store>(store)) {
    const auto path = QFileInfo(sqlite->database_path()).canonicalFilePath();
    if (path.isEmpty()) return {};
    const auto key = QCryptographicHash::hash(QByteArray::fromStdString(id), QCryptographicHash::Sha256).toHex();
    auto lock = std::make_shared<QLockFile>(path + "." + QString::fromLatin1(key) + ".worker.lock");
    lock->setStaleLockTime(0); // Long-running tools must never expire a live lease.
    if (!lock->tryLock(0)) return {};
    return lock;
  }
  // Process-local stores can be shared by multiple Host instances too.
  static std::mutex mutex;
  static std::map<std::pair<const void*, std::string>, std::weak_ptr<void>> owners;
  std::scoped_lock guard(mutex);
  std::erase_if(owners, [](const auto& pair) { return pair.second.expired(); });
  auto& owner = owners[{store.get(), id}];
  if (!owner.expired()) return {};
  auto lease = std::make_shared<int>(0);
  owner = lease;
  return lease;
}

// std::async may retain the callable in its shared state until future.get().
// Move the lease onto the worker stack so every exit (including suspension and
// exceptions) releases it after the last store write, independently of reap().
template<class Work>
std::future<void> run_with_lease(std::shared_ptr<void> lease, Work work) {
  return std::async(std::launch::async,
    [lease = std::move(lease), work = std::move(work)]() mutable {
      const auto ownership = std::move(lease);
      work();
    });
}

std::string event_type(llm_agent_event_type type) {
  switch (type) {
    case llm_agent_event_type::model_started:
      return "model_started";
    case llm_agent_event_type::model_first_event:
      return "model_first_event";
    case llm_agent_event_type::model_content_delta:
      return "model_content_delta";
    case llm_agent_event_type::model_reasoning_delta:
      return "model_reasoning_delta";
    case llm_agent_event_type::model_reasoning_completed:
      return "model_reasoning_completed";
    case llm_agent_event_type::tool_call_building:
      return "tool_call_building";
    case llm_agent_event_type::tool_call_ready:
      return "tool_call_ready";
    case llm_agent_event_type::tool_started:
      return "tool_started";
    case llm_agent_event_type::tool_heartbeat:
      return "tool_heartbeat";
    case llm_agent_event_type::tool_completed:
      return "tool_completed";
    case llm_agent_event_type::interaction_required:
      return "tool_input_required";
    case llm_agent_event_type::tool_approval_required:
      return "tool_approval_required";
    case llm_agent_event_type::agent_resumed:
      return "agent_resumed";
    case llm_agent_event_type::model_completed:
      return "model_completed";
    case llm_agent_event_type::agent_completed:
      return "agent_completed";
    case llm_agent_event_type::agent_failed:
      return "agent_failed";
    case llm_agent_event_type::agent_cancelled:
      return "agent_cancelled";
    case llm_agent_event_type::tool_output_truncated:
      return "tool_output_truncated";
  }
  return "agent_event";
}

} // namespace

agent_host_service::agent_host_service(std::shared_ptr<llm_client> client,
  std::shared_ptr<composite_tool_provider> tools,
  std::shared_ptr<agent::approval::approval_service> approvals, std::size_t max_tool_rounds,
  std::shared_ptr<ar::agent_run_store> store, std::string analysis_model, std::size_t max_tool_round_windows,
  std::string skill_directory, bool task_planning)
    : agent_host_service(agent_host_options{.max_tool_rounds = max_tool_rounds,
          .max_tool_round_windows = max_tool_round_windows, .analysis_model = std::move(analysis_model),
          .skill_directory = std::move(skill_directory), .planning = {.enabled = task_planning}},
        std::move(client), std::move(tools), std::move(approvals), std::move(store)) {}

agent_host_service::agent_host_service(agent_host_options options, std::shared_ptr<llm_client> client,
  std::shared_ptr<composite_tool_provider> tools, std::shared_ptr<agent::approval::approval_service> approvals,
  std::shared_ptr<ar::agent_run_store> store)
    : client_(std::move(client)), tools_(std::move(tools)), approvals_(std::move(approvals)),
      config_(std::move(options)),
      store_(store ? std::move(store) : std::make_shared<ar::in_memory_agent_run_store>()),
      runtime_(std::make_shared<ar::agent_run_runtime>(store_)) {
  if (tools_ && !tools_->validate_contract().empty())
    throw std::invalid_argument("Invalid tool contract");
  const auto max_tool_round_windows = config_.max_tool_round_windows;
  const auto max_tool_rounds = config_.max_tool_rounds;
  if (!max_tool_round_windows || (max_tool_round_windows > 1 && !max_tool_rounds) ||
      max_tool_rounds > static_cast<std::size_t>((std::numeric_limits<int>::max)()) / max_tool_round_windows)
    throw std::invalid_argument("Invalid tool round limit");
  if (!client_)
    throw std::invalid_argument("runtime agent host requires an LLM client");
}

// Presentation events have their own cursor. Writing them to the run store
// would invalidate the runner's optimistic revision during model/tool calls.
struct agent_host_service::journal {
  std::mutex mutex;
  input_channel inputs;
  std::unique_ptr<prompt_suggestion_client> suggestions;
  std::optional<std::string> executor_hint;
  std::shared_ptr<const std::vector<llm_image_input>> turn_images;
  bool reading {}; // Protected by the host mutex, not touched by workers.
  bool persistence_failed {}; // Protected by the host mutex.
  std::uint64_t revision {};
  std::vector<host::host_event> events;

  void collect(ar::agent_run_runtime& runtime, const std::string& id) {
    std::optional<ar::agent_run_record> record;
    for (const auto& item : runtime.list_events(id, revision)) {
      auto event = host::host_event_from_runtime(item);
      if (item.type == "model_content_delta") {
        event.data["text"] = item.data.value("delta", "");
      } else if (item.type == "tool_started" || item.type == "tool_completed" ||
                 item.type == "tool_result_admitted") {
        event.data["name"] = item.data.value("tool_name", "");
        if (item.data.contains("arguments")) event.data["arguments"] = item.data.at("arguments");
        if (item.data.contains("content")) event.data["content"] = item.data.at("content");
        event.data["state"] = item.type == "tool_started" ? "active" : "done";
      } else if (item.type == "tool_approval_required") {
        event.data["state"] = "waiting";
      }
      if (item.type == "tool_result_admitted") {
        // Fetch after listing: this record includes every admission on the page.
        if (!record) record = runtime.get(id);
        if (record && record->admitted_tool_results.contains(item.tool_call_id)) {
          const auto& admitted = record->admitted_tool_results.at(item.tool_call_id);
          const auto& outcome = admitted.outcome;
          if (admitted.tool_name == plans::plan_tool::name &&
              record->context.metadata.contains(plans::plan_tool::binding)) {
            // Never expose raw arguments, tool metadata or private completion evidence.
            const auto plan = outcome.succeeded() ? plans::decode(outcome.data) : std::nullopt;
            event.type = plan ? plans::updated_event : plans::rejected_event;
            event.data = plan ? plans::snapshot(*plan) : nlohmann::json::object();
          } else {
            if (admitted.tool_name == skills::model_catalog::name && outcome.succeeded() &&
                outcome.metadata.contains("skill_activation") && record->context.metadata.contains(skills::catalog_key))
              event.data["skill_command"] = outcome.content;
            if (outcome.metadata.contains("exit_code")) event.data["exit_code"] = outcome.metadata.at("exit_code");
            if (outcome.error_code == std::errc::timed_out && outcome.metadata.contains("timeout_ms"))
              event.data["timeout_ms"] = outcome.metadata.at("timeout_ms");
            if (!outcome.succeeded()) event.data["error"] = outcome.error_code.message();
          }
        }
      }
      if (ar::terminal(item.status)) {
        event.data = nlohmann::json::object();
        if (item.status == ar::agent_run_status::completed && item.data.contains("content")) {
          auto message = event;
          message.data["content"] = item.data.at("content");
          message.type = "assistant_message";
          auto hint = suggestions ? suggestions->take(item.data.at("content").get_ref<const std::string&>())
                                  : std::exchange(executor_hint, std::nullopt);
          if (hint) set_prompt_suggestion(message, *hint);
          message.sequence = events.size() + 1;
          events.push_back(std::move(message));
        }
      }
      event.sequence = events.size() + 1;
      events.push_back(std::move(event));
      revision = item.sequence;
    }
  }
};

agent_host_service::agent_host_service(executor execute, std::shared_ptr<ar::agent_run_store> store)
    : interactive_(false), store_(std::move(store)),
      runtime_(std::make_shared<ar::agent_run_runtime>(store_)) {
  if (!execute) throw std::invalid_argument("Missing domain executor");
  execute_ = [fn = std::move(execute)](const auto& job, auto stop, const auto& sink, input_channel) {
    return fn(job, stop, sink);
  };
}

agent_host_service::agent_host_service(interactive_executor execute, std::shared_ptr<ar::agent_run_store> store)
    : execute_(std::move(execute)), store_(std::move(store)),
      runtime_(std::make_shared<ar::agent_run_runtime>(store_)) {
  if (!execute_)
    throw std::invalid_argument("Missing domain executor");
}

agent_host_service::~agent_host_service() {
  for (auto& [_, pending] : pending_)
    pending.stop.request_stop();
  pending_.clear();
}

host::host_result<host::run_submission> agent_host_service::submission(
  const ar::agent_run_record& record) const {
  return host::host_result<host::run_submission>::success({
    .run_id = record.id,
    .revision = record.revision,
    .status = record.status,
  });
}

host::host_result<host::run_view> agent_host_service::view(
  const ar::agent_run_record& record) const {
  auto result = host::run_view_from_runtime(record);
  // Display exactly the arguments held by the continuation, not a second
  // model-supplied summary. Never copy the continuation into the transcript.
  if (record.suspension && result.approval && (!record.context.workspace_id.empty() ||
      record.suspension->tool_name == "knowledge_search" || record.suspension->tool_name == "mcp_list_tools" ||
      record.suspension->tool_name == "mcp_call_tool")) {
    const auto continuation = ar::llm_continuation_from_json(record.suspension->continuation);
    for (const auto& call : continuation.pending_calls) {
      if (call.id != record.suspension->tool_call_id || call.name != record.suspension->tool_name) continue;
      const auto args = nlohmann::json::parse(call.arguments_json, nullptr, false);
      if (!args.is_object()) throw std::invalid_argument("Invalid pending arguments");
      result.approval->reason = record.suspension->reason + "\n" + args.dump(2, ' ', false);
      break;
    }
  }
  if (result.result.is_object())
    result.result.erase("metadata");
  return host::host_result<host::run_view>::success(std::move(result));
}

void agent_host_service::cacheTerminal(const std::string& id) {
  const auto found = journals_.find(id);
  if (found == journals_.end()) return;
  found->second->turn_images.reset();
  if (found->second->reading || found->second->persistence_failed) return;
  std::erase(completed_, id);
  completed_.push_back(id);
  if (completed_.size() > completed_limit) {
    journals_.erase(completed_.front());
    completed_.pop_front();
  }
}

void agent_host_service::reap() {
  for (auto it = pending_.begin(); it != pending_.end();) {
    auto& future = it->second.future;
    if (future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
      ++it;
      continue;
    }
    try {
      future.get();
    } catch (...) {
      if (auto log = journals_.find(it->first); log != journals_.end())
        log->second->persistence_failed = true;
      it = pending_.erase(it);
      continue;
    }
    // Do not turn a transient store read into a permanent worker failure.
    // A normal worker returns at suspension or termination. Suspended runs
    // retain their journal until resolution, cancellation or resume.
    const auto id = it->first;
    it = pending_.erase(it);
    const auto record = runtime_->get(id);
    if (record && ar::terminal(record->status)) cacheTerminal(id);
  }
}

using submission_result = host::host_result<host::run_submission>;
using code = host::host_error_code;
using status = ar::agent_run_status;

namespace {
ar::interaction_retry retry_key(const host::host_call_context& call, const char* operation,
  const nlohmann::json& body) {
  if (call.idempotency_key.empty()) return {};
  return {common::sha256_hex(nlohmann::json::array({operation, call.idempotency_key}).dump()),
    common::sha256_hex(body.dump())};
}

std::optional<submission_result> replay(const ar::agent_run_record& record,
  const ar::interaction_retry& retry, status original) {
  const auto found = record.interaction_receipts.find(retry.key_digest);
  if (found == record.interaction_receipts.end()) return {};
  if (found->second.request_digest != retry.request_digest)
    return submission_result::failure(make_error(code::conflict, "Interaction key reused"));
  return submission_result::success({record.id, found->second.revision, original});
}
} // namespace

agent_host_service::input_channel agent_host_service::open_inputs(const std::string& id,
    const std::shared_ptr<journal>& log, ar::run_input_log existing) {
  auto save = [runtime = runtime_, id](const ar::run_input_log& next) {
    return runtime->save_inputs(id, next);
  };
  // The durable ledger is authoritative. The presentation event is ordered
  // before the corresponding provider deltas; do not expose user text in it.
  auto publish = [weak = std::weak_ptr<journal>(log), id](const std::vector<ar::run_input>& batch) {
    const auto journal = weak.lock();
    if (!journal) return;
    std::scoped_lock guard(journal->mutex);
    if (!journal->events.empty() && ar::terminal(journal->events.back().status)) return;
    std::vector<std::string> ids;
    for (const auto& input : batch) ids.push_back(input.id);
    journal->events.push_back({.run_id = id, .sequence = journal->events.size() + 1,
      .type = "run_inputs_dispatched", .status = status::running,
      .timestamp = std::chrono::system_clock::now(), .data = {{"ids", ids}}});
  };
  log->inputs = std::make_shared<ar::run_input_channel>(id, std::move(existing), std::move(save), std::move(publish));
  return log->inputs;
}

host::host_result<host::input_receipt> agent_host_service::steer_run(
    const host::host_call_context&, const host::steer_run_request& request) {
  using result = host::host_result<host::input_receipt>;
  if (request.run_id.empty() || request.conversation_id.empty() || !ar::valid_run_input(request.input))
    return result::failure(make_error(code::invalid_request, "Invalid steering input"));
  std::scoped_lock lock(mutex_);
  const auto record = runtime_->get(request.run_id);
  if (!record || record->context.conversation_id != request.conversation_id)
    return result::failure(make_error(code::not_found, "Run not found"));
  const auto& prior = record->inputs.messages;
  for (std::size_t i = 0; i < prior.size(); ++i) {
    if (prior[i].id != request.input.id) continue;
    if (prior[i] != request.input) return result::failure(make_error(code::conflict, "Input ID reused"));
    return result::success({request.run_id, request.input.id, i + 1, true});
  }
  const auto it = journals_.find(request.run_id);
  const auto worker = pending_.find(request.run_id);
  // The previous channel can outlive its worker after a peer claims the run.
  const auto lease = worker != pending_.end() ? worker->second.lease.lock() : nullptr;
  if (record->status != status::running || it == journals_.end() || !it->second->inputs ||
      it->second->persistence_failed || !lease)
    return result::failure(make_error(code::unavailable, "Run is not accepting inputs"));
  const auto admitted = it->second->inputs->submit(request.input);
  if (admitted != ar::input_admission::accepted)
    return result::failure(make_error(code::unavailable, "Input was not admitted"));
  return result::success({request.run_id, request.input.id, prior.size() + 1, false});
}

submission_result agent_host_service::launch(agent::core::agent_execution_context context,
  llm_request request, std::uint64_t revision, std::string token, bool prompt_suggestions,
  std::optional<host::respond_interaction_request> answer, ar::interaction_retry retry) {
  const auto id = context.run_id;
  reap();
  // A suspension is visible just before the previous worker returns.
  if (auto previous = pending_.find(id); previous != pending_.end()) {
    previous->second.future.wait();
    pending_.erase(previous);
  }
  auto lease = acquire_worker(store_, id);
  if (!lease) return submission_result::failure(make_error(code::unavailable, "Run worker lease unavailable"));
  // Another Host can win the revision between validation and acquiring the lease.
  // Do not mistake that worker's result for this answer, or create a stale journal.
  const auto saved = revision ? runtime_->get(id) : std::nullopt;
  if (revision && (!saved || saved->revision != revision))
    return submission_result::failure(make_error(code::conflict, "Run changed before resume"));
  if (answer && (!saved || !saved->pending_interaction ||
                 saved->pending_interaction->request.id != answer->interaction_id))
    return submission_result::failure(make_error(code::conflict, "Interaction is no longer pending"));
  // Reconstruct the exact original packages before starting or claiming a continuation.
  skills::activation scope;
  if (context.metadata.contains(skills::binding_key) || context.metadata.contains(skills::catalog_key)) {
    try {
      scope = skills::activate(QString::fromStdString(config_.skill_directory), context,
        tools_ ? tools_->descriptors() : std::vector<agent::tools::tool_descriptor>{}, revision != 0);
    } catch (const std::invalid_argument& e) {
      return submission_result::failure(make_error(code::invalid_request, revision ? "Cannot verify pinned skill" : e.what()));
    } catch (...) {
      return submission_result::failure(make_error(code::invalid_request, revision ? "Cannot verify pinned skill" : "Skill snapshot unavailable or corrupt"));
    }
  } else if (context.metadata.contains(skills::fingerprint_key)) {
    return submission_result::failure(make_error(code::invalid_request, "Missing skill snapshots"));
  }
  plans::run_policy policy;
  policy.declined = answer && answer->response.decision == ar::interaction_response::action::decline;
  const auto plan_error = policy.bind(context, saved ? &*saved : nullptr, *runtime_,
    scope.restricted ? nullptr : tools_.get(), config_);
  if (!plan_error.empty()) return submission_result::failure(make_error(code::conflict, plan_error));
  auto run_tools = policy.tool ? compose_tool_providers(tools_, policy.tool) : tools_;
  if (scope.catalog) {
    const auto capabilities = client_->capabilities();
    if (!config_.max_tool_rounds || (capabilities.declared && !capabilities.tools)) {
      if (saved) return submission_result::failure(make_error(code::unavailable, "Cannot restore Skill catalog"));
      scope.catalog.reset();
      context.metadata.erase(skills::catalog_key);
      context.metadata.erase(skills::fingerprint_key);
    } else {
      if (saved) {
        for (const auto& [_, admitted] : saved->admitted_tool_results)
          scope.catalog->observe(admitted.tool_name, admitted.outcome);
      }
      run_tools = run_tools ? compose_tool_providers(scope.catalog, run_tools)
                            : compose_tool_providers(scope.catalog);
    }
  }
  if (scope.reader) {
    if (!config_.max_tool_rounds)
      return submission_result::failure(make_error(code::unavailable, "Skill references require a tool round"));
    // Never mutate the shared provider: other runs must not see this catalog.
    run_tools = run_tools ? compose_tool_providers(scope.reader, run_tools)
                          : compose_tool_providers(scope.reader);
  }
  auto& log = journals_[id];
  if (!log)
    log = std::make_shared<journal>();
  if (!revision && prompt_suggestions) log->suggestions = std::make_unique<prompt_suggestion_client>(client_);
  llm_client& provider = log->suggestions ? *log->suggestions : *client_;
  const int rounds = static_cast<int>(config_.max_tool_rounds);
  using scoped = agent::skills::scoped_tool_provider<composite_tool_provider>;
  auto runner = !run_tools ? llm_agent_runner(provider, rounds)
    : scope.restricted ? llm_agent_runner(provider, std::make_shared<scoped>(tools_, scope.tools), rounds)
                       : llm_agent_runner(provider, run_tools, rounds);
  const bool responding = answer.has_value();
  const auto interactionId = responding ? answer->interaction_id : std::string{};
  // Construct the worker locally. A failed continuation read must not leave an
  // empty future in pending_ or retain a worker lease.
  pending_run worker;
  worker.lease = lease;
  llm_agent_run_options options;
  options.context = std::move(context);
  options.stop_token = worker.stop.get_token();
  options.runtime = runtime_;
  options.approval_service = approvals_;
  if (!options.context.conversation_id.empty())
    options.inputs = open_inputs(id, log, saved ? saved->inputs : ar::run_input_log{});
  policy.configure(options, config_);
  // The framework deliberately excludes pixels from durable continuations.
  // Keep the current turn available through tool approvals in this live Host only.
  if (!revision && !request.messages.empty() && !request.messages.back().images.empty())
    log->turn_images = std::make_shared<const std::vector<llm_image_input>>(request.messages.back().images);
  if (scope.catalog || !scope.instructions.empty() || !config_.analysis_model.empty() || (revision && log->turn_images) || log->suggestions) {
    llm_agent_callbacks presentation;
    if (scope.catalog) {
      presentation.on_tool_result = [catalog = scope.catalog](const llm_tool_call& call, const llm_tool_result& result) {
        catalog->observe(call.name, result);
      };
    }
    presentation.prepare_model_request = [model = config_.analysis_model, images = log->turn_images,
        planning = bool(policy.tool), reader = scope.reader, catalog = scope.catalog, instructions = std::move(scope.instructions),
        suggest = bool(log->suggestions)](llm_request next) {
      // Only the provider-facing request receives this instruction, not the continuation.
      if (suggest) prepare_prompt_suggestions(next);
      if (images) {
        // The runner can append a synthetic user turn for tools-off synthesis.
        // Images belong to the original prompt, not that instruction.
        const auto firstTool = std::find_if(next.messages.begin(), next.messages.end(),
          [](const auto& m) { return m.role == "tool"; });
        auto user = std::find_if(std::make_reverse_iterator(firstTool), next.messages.rend(),
          [](const auto& m) { return m.role == "user" && m.run_input_id.empty(); });
        if (user != next.messages.rend() && user->images.empty()) user->images = *images;
      }
      // Only this turn's real tool results trigger analysis, including after approval.
      if (!model.empty() && std::any_of(next.messages.begin(), next.messages.end(), [&](const auto& m) {
            return m.role == "tool" && (!planning || m.name != plans::plan_tool::name) &&
              (!catalog || m.name != skills::model_catalog::name) &&
              (!(reader || catalog) || m.name != skills::reference_reader::name);
          }))
        next.model = model;
      // Only the model-facing copy gets skill text. Do not restore tools on a final answer round.
      if (!instructions.empty()) {
        auto pos = std::find_if(next.messages.begin(), next.messages.end(), [](const auto& m) { return m.role != "system"; });
        next.messages.insert(pos, instructions.begin(), instructions.end());
      }
      if (reader) reader->expand(next);
      if (catalog) catalog->prepare(next);
      return next;
    };
    options.callbacks = compose_llm_agent_callbacks(std::move(options.callbacks), std::move(presentation));
  }
  if (tools_) {
    options.callbacks.authorize_tool_call = [has_policy = bool(approvals_)](const agent::tools::tool_invocation& call) {
      if (ar::interaction_tools::handles(call.descriptor) && call.context.conversation_id.empty())
        return llm_tool_authorization{.kind = llm_tool_authorization_kind::deny,
          .reason = "Human interaction requires an identified conversation"};
      if (call.descriptor.approval == agent::tools::tool_approval_mode::never)
        return llm_tool_authorization {};
      if ((!call.context.workspace_id.empty() || call.name == "knowledge_search" || call.name == "mcp_list_tools" ||
           call.name == "mcp_call_tool") && !nlohmann::json::parse(call.arguments_json, nullptr, false).is_object())
        return llm_tool_authorization { .kind = llm_tool_authorization_kind::deny, .reason = "Invalid tool arguments" };
      // The runner consults the injected approval service after argument checks.
      if (has_policy) return llm_tool_authorization {};
      return llm_tool_authorization { .kind = llm_tool_authorization_kind::suspend,
        .reason = call.descriptor.description };
    };
  }
  // Publish only after start/claim, never wait for provider I/O.
  auto started = std::make_shared<std::promise<std::optional<host::host_error>>>();
  auto ready = started->get_future();
  auto signal = [started, once = std::make_shared<std::once_flag>()](std::optional<host::host_error> error = {}) {
    std::call_once(*once, [&] { started->set_value(std::move(error)); });
  };
  options.callbacks.on_event = [signal, log, id, runtime = runtime_, planning = bool(policy.tool),
      catalog = scope.catalog, skillNames = std::move(scope.instruction_names)](const llm_agent_event& e) {
    if (planning && e.tool_call && e.tool_call->name == plans::plan_tool::name) return;
    if (e.type == llm_agent_event_type::model_started ||
        e.type == llm_agent_event_type::agent_resumed)
      signal();
    if (e.type == llm_agent_event_type::model_reasoning_delta ||
        e.type == llm_agent_event_type::model_reasoning_completed)
      return;
    std::scoped_lock lock(log->mutex);
    if (e.type != llm_agent_event_type::model_content_delta)
      log->collect(*runtime, id);
    if (!log->events.empty() && ar::terminal(log->events.back().status))
      return;
    host::host_event event {
      .run_id = id,
      .sequence = log->events.size() + 1,
      .type = event_type(e.type),
      .status = log->events.empty() ? status::running : log->events.back().status,
      .timestamp = std::chrono::system_clock::now(),
      .data = nlohmann::json::object(),
    };
    if (e.type == llm_agent_event_type::model_completed && e.request && e.response)
      event.data["context"] = context::report(*e.request, *e.response, catalog ? catalog->selectedNames() : skillNames);
    if (e.tool_call) {
      event.tool_call_id = e.tool_call->id;
      event.data["tool_name"] = e.tool_call->name;
    }
    if (e.type == llm_agent_event_type::model_content_delta)
      event.data["delta"] = e.delta;
    log->events.push_back(std::move(event));
  };
  try {
    worker.future = run_with_lease(std::move(lease),
      [runner = std::move(runner),
        options = std::move(options),
        runtime = runtime_,
        signal,
        id,
        revision,
        token = std::move(token),
        answer = std::move(answer), retry = std::move(retry),
        request = std::move(request)]() mutable {
        try {
          if (answer) {
            const auto result = runner.respond(id, revision, answer->interaction_id, answer->response,
              std::move(options), retry);
            if (result.stop_reason == "interaction_response_too_large") {
              auto error = make_error(code::invalid_request, result.content);
              error.details["reason"] = result.stop_reason;
              signal(std::move(error));
            }
          } else if (revision)
            runner.resume(id, revision, token, std::move(options));
          else
            runner.complete(std::move(request), std::move(options));
        }
        catch (...) {
          signal();
          if (auto record = runtime->get(id); record && record->status == status::running)
            runtime->finish(id, record->revision, status::failed, {}, "Agent execution failed");
          return;
        }
        signal();
      });
    pending_.emplace(id, std::move(worker));
  }
  catch (...) {
    pending_.erase(id);
    if (!revision)
      journals_.erase(id);
    return submission_result::failure(make_error(code::internal, "Cannot schedule agent"));
  }
  if (auto startError = ready.get()) return submission_result::failure(std::move(*startError));
  auto record = runtime_->get(id);
  if (!record || (revision && record->revision == revision)) {
    if (!record)
      journals_.erase(id);
    return submission_result::failure(make_error(code::invalid_request, "Agent could not start"));
  }
  if (responding) {
    // Report the committed claim, not whichever later state happened to win the race with this read.
    if (record->interactions.empty() || record->interactions.back().request.id != interactionId)
      return submission_result::failure(make_error(code::conflict, "Interaction was not claimed"));
    return submission_result::success({id, revision + 1, status::running});
  }
  return submission(*record);
}

submission_result agent_host_service::create_run(
  const host::host_call_context&, const host::create_run_request& request) {
  if (!request.input.contains("prompt") || !request.input.at("prompt").is_string())
    return submission_result::failure(make_error(code::invalid_request, "Expected a prompt"));
  auto context = request.context;
  if (context.run_id.empty())
    context.run_id = ar::agent_run_runtime::make_identifier("run");
  std::scoped_lock lock(mutex_);
  if (runtime_->get(context.run_id))
    return submission_result::failure(make_error(code::conflict, "Duplicate run"));
  if (execute_) {
    reap();
    const auto id = context.run_id;
    auto lease = acquire_worker(store_, id);
    if (!lease) return submission_result::failure(make_error(code::unavailable, "Run worker lease unavailable"));
    const auto record = runtime_->start(context);
    const auto started = runtime_->transition(id, record.revision, status::running, "run_started");
    if (!started)
      return submission_result::failure(make_error(code::internal, "Cannot start domain run"));
    try {
      auto log = journals_[id] = std::make_shared<journal>();
      log->collect(*runtime_, id);
      if (interactive_ && !context.conversation_id.empty()) open_inputs(id, log);
      auto& worker = pending_[id];
      worker.lease = lease;
      worker.future = run_with_lease(std::move(lease),
        [runtime = runtime_, log, execute = execute_, stop = worker.stop.get_token(),
          revision = started.revision, id, job = host::create_run_request{
            .context = std::move(context), .input = request.input, .metadata = request.metadata }] {
          execution_result result { status::failed, {} };
          try {
            result = execute(job, stop, [log, id, stop](std::string type, nlohmann::json data) {
              std::scoped_lock guard(log->mutex);
              if (stop.stop_requested() || (!log->events.empty() && ar::terminal(log->events.back().status)))
                return;
              log->events.push_back({ .run_id = id, .sequence = log->events.size() + 1,
                .type = std::move(type), .status = status::running,
                .timestamp = std::chrono::system_clock::now(), .data = std::move(data) });
            }, log->inputs);
          } catch (...) {
            // Exceptions can contain provider request details.
          }
          if (stop.stop_requested()) result.status = status::cancelled;
          if (!ar::terminal(result.status)) result.status = status::failed;
          const bool ok = result.status == status::completed;
          // Publish to the live journal before the durable terminal event becomes readable.
          if (ok && result.prompt_suggestion && prompt_suggestions_requested(job)) {
            std::scoped_lock guard(log->mutex);
            log->executor_hint = std::move(result.prompt_suggestion);
          }
          // Cancel and finish compete for the same revision. Never overwrite the winner.
          const auto written = runtime->finish(id, revision, result.status,
            ok ? nlohmann::json{{"content", result.content}} : nlohmann::json::object(),
            result.status == status::failed ? "Domain execution failed" : "");
          if (!written) {
            const auto current = runtime->get(id);
            if (!current || !ar::terminal(current->status))
              throw std::runtime_error("Run persistence failed");
          }
        });
    } catch (...) {
      pending_.erase(id);
      if (runtime_->cancel(id, started.revision, "Scheduling failed")) cacheTerminal(id);
      return submission_result::failure(make_error(code::internal, "Cannot schedule domain run"));
    }
    return submission(*runtime_->get(id));
  }
  llm_request model;
  if (request.input.contains("contextWindow")) {
    const auto& value = request.input.at("contextWindow");
    if (!value.is_number_integer() || value < 4096 || value > 10000000)
      return submission_result::failure(make_error(code::invalid_request, "Invalid context window"));
    const auto window = value.get<int>();
    int reserve = context::reserve(window);
    if (request.input.contains("outputReserve")) {
      const auto& output = request.input.at("outputReserve");
      if (!output.is_number_integer() || output < 1 || output > reserve)
        return submission_result::failure(make_error(code::invalid_request, "Invalid output reserve"));
      reserve = output.get<int>();
    }
    // Never silently trim a user prompt or a pending decision to fit a configured window.
    model.context_budget = llm_context_budget{
      .context_window_tokens = static_cast<std::size_t>(window),
      .reserved_output_tokens = static_cast<std::size_t>(reserve),
      .overflow = llm_context_overflow_policy::reject};
  }
  if (request.input.contains("history")) {
    const auto& history = request.input.at("history");
    if (!history.is_array())
      return submission_result::failure(make_error(code::invalid_request, "Invalid history"));
    for (const auto& entry : history) {
      if (!entry.contains("role") ||
          (entry.at("role") != "user" && entry.at("role") != "assistant") ||
          !entry.contains("content") || !entry.at("content").is_string())
        return submission_result::failure(
          make_error(code::invalid_request, "Invalid history entry"));
      model.messages.push_back({ .role = entry.at("role").get<std::string>(),
        .content = entry.at("content").get<std::string>() });
    }
  }
  model.messages.push_back(
    { .role = "user", .content = request.input.at("prompt").get<std::string>() });
  if (request.input.contains("pngImages")) {
    const auto& images = request.input.at("pngImages");
    if (!images.is_array() || images.empty() || images.size() > 8)
      return submission_result::failure(make_error(code::invalid_request, "Invalid image count"));
    const auto capabilities = client_->capabilities();
    if (capabilities.declared && !capabilities.multimodal_input)
      return submission_result::failure(make_error(code::invalid_request, "Provider does not support images"));
    std::size_t remaining = 20 * 1024 * 1024;
    for (const auto& image : images) {
      if (!image.is_binary() || image.get_binary().empty() || image.get_binary().size() > remaining)
        return submission_result::failure(make_error(code::invalid_request, "Invalid image data"));
      const auto& bytes = image.get_binary();
      remaining -= bytes.size();
      model.messages.back().images.push_back({ "image/png", {bytes.begin(), bytes.end()} });
    }
  }
  return launch(std::move(context), std::move(model), 0, {}, prompt_suggestions_requested(request));
}

std::optional<ar::agent_run_record> agent_host_service::recover_run(
    const std::shared_ptr<ar::agent_run_store>& store, const agent::core::agent_execution_context& expected) {
  ar::agent_run_runtime runtime(store);
  auto record = runtime.get(expected.run_id);
  if (!record || record->context.application_id != expected.application_id ||
      record->context.conversation_id != expected.conversation_id || record->context.agent_id != expected.agent_id ||
      record->context.user_id != expected.user_id || record->context.tenant_id != expected.tenant_id ||
      record->context.workspace_id != expected.workspace_id) return {};
  if (record->status != status::created && record->status != status::running) return record;
  if (!std::dynamic_pointer_cast<ar::sqlite_agent_run_store>(store) &&
      store->capabilities().coordination_scope != ar::run_store_coordination_scope::process_local) return record;
  const auto lease = acquire_worker(store, record->id);
  if (!lease) return record;
  // The revision check protects a concurrent status change. Input writes have
  // their own generation and are merged by the terminal store transaction.
  (void)runtime.cancel(record->id, record->revision, "Interrupted by restart; no actions replayed.");
  return runtime.get(record->id);
}

host::host_result<host::run_view> agent_host_service::get_run(
  const host::host_call_context&, const host::get_run_request& request) {
  std::scoped_lock lock(mutex_);
  reap();
  if (auto it = journals_.find(request.run_id); it != journals_.end() && it->second->persistence_failed)
    return host::host_result<host::run_view>::failure(make_error(code::internal, "Run persistence failed"));
  auto record = runtime_->get(request.run_id);
  if (!record)
    return host::host_result<host::run_view>::failure(make_error(code::not_found, "Run not found"));
  if (!journals_.contains(request.run_id)) {
    if (record->status == status::created || record->status == status::running) {
      record = recover_run(store_, record->context);
      if (!record) return host::host_result<host::run_view>::failure(make_error(code::not_found, "Run not found"));
      if (!ar::terminal(record->status)) return view(*record);
    }
    // Looking up a historical result does not subscribe to its event stream.
    if (!ar::terminal(record->status)) journals_[request.run_id] = std::make_shared<journal>();
  }
  if (ar::terminal(record->status)) cacheTerminal(request.run_id);
  return view(*record);
}

submission_result agent_host_service::cancel_run(
  const host::host_call_context&, const host::cancel_run_request& request) {
  std::unique_lock lock(mutex_);
  auto record = runtime_->get(request.run_id);
  if (!record)
    return submission_result::failure(make_error(code::not_found, "Run not found"));
  if (ar::terminal(record->status))
    return submission(*record);
  if (record->revision != request.expected_revision)
    return submission_result::failure(make_error(code::conflict, "Run revision conflict"));

  // A peer may have resumed this run while our old future is still pending
  // collection. Only the live owner can signal a running executor. Suspended
  // runs have no executing work and are protected by the revision CAS alone.
  const auto worker = pending_.find(request.run_id);
  const auto lease = worker != pending_.end() ? worker->second.lease.lock() : nullptr;
  if (!lease && (record->status == status::created || record->status == status::running))
    return submission_result::failure(make_error(code::unavailable, "Cancel on the active worker's Host"));

  const auto written = runtime_->cancel(request.run_id, request.expected_revision, request.reason);
  if (!written)
    return submission_result::failure(make_error(code::conflict, "Run revision conflict"));
  // Copy before unlocking: a synchronous stop callback can re-enter the Host.
  if (lease) {
    auto stop = worker->second.stop;
    lock.unlock();
    stop.request_stop();
    lock.lock();
  }
  cacheTerminal(request.run_id);
  return submission_result::success({request.run_id, written.revision, status::cancelled});
}

submission_result agent_host_service::respond_interaction(
  const host::host_call_context& call, const host::respond_interaction_request& request) {
  std::scoped_lock lock(mutex_);
  const auto record = runtime_->get(request.run_id);
  if (!record || request.conversation_id.empty() || request.conversation_id != record->context.conversation_id)
    return submission_result::failure(make_error(code::not_found, "Run not found"));
  ar::interaction_retry retry;
  try {
    retry = retry_key(call, "respond_interaction", {{"revision", request.expected_revision},
      {"id", request.interaction_id}, {"response", request.response}});
  } catch (const std::exception&) {
    return submission_result::failure(make_error(code::invalid_request, "Invalid interaction response"));
  }
  if (auto prior = replay(*record, retry, status::running)) return *prior;
  if (execute_ || !record->pending_interaction || record->status != status::waiting_for_input ||
      record->revision != request.expected_revision || record->pending_interaction->request.id != request.interaction_id)
    return submission_result::failure(make_error(code::conflict, "Interaction is no longer pending"));
  try {
    ar::validate(record->pending_interaction->request, request.response);
  } catch (const std::invalid_argument&) {
    return submission_result::failure(make_error(code::invalid_request, "Invalid interaction response"));
  }
  return launch(record->context, {}, record->revision, {}, false, request, std::move(retry));
}

submission_result agent_host_service::submit_feedback(
  const host::host_call_context& call, const host::submit_feedback_request& request) {
  std::scoped_lock lock(mutex_);
  const auto record = runtime_->get(request.run_id);
  if (!record || request.conversation_id.empty() || request.conversation_id != record->context.conversation_id)
    return submission_result::failure(make_error(code::not_found, "Run not found"));
  if (record->status != status::completed)
    return submission_result::failure(make_error(code::conflict, "Feedback requires a completed run"));
  try {
    const auto retry = retry_key(call, "submit_feedback", {{"revision", request.expected_revision},
      {"feedback", request.feedback}});
    if (auto prior = replay(*record, retry, status::completed)) return *prior;
    if (retry.key_digest.empty() && record->feedback == request.feedback) return submission(*record);
    const auto written = runtime_->record_feedback(request.run_id, request.expected_revision, request.feedback, retry);
    if (!written) return submission_result::failure(make_error(code::conflict, "Feedback revision changed"));
    return submission_result::success({record->id, written.revision, status::completed});
  } catch (const std::invalid_argument&) {
    return submission_result::failure(make_error(code::invalid_request, "Invalid feedback"));
  }
}

submission_result agent_host_service::resolve_approval(
  const host::host_call_context&, const host::resolve_approval_request& request) {
  std::scoped_lock lock(mutex_);
  auto record = runtime_->get(request.run_id);
  if (!record)
    return submission_result::failure(make_error(code::not_found, "Run not found"));
  if (!record->suspension || record->suspension->approval_id != request.approval_id ||
      record->suspension->resolution != ar::approval_resolution::pending ||
      (request.resolution != ar::approval_resolution::approved &&
        request.resolution != ar::approval_resolution::denied))
    return submission_result::failure(
      make_error(code::invalid_request, "Invalid approval decision"));
  if (!runtime_->resolve_approval(request.run_id,
        request.expected_revision,
        record->suspension->continuation_token,
        request.resolution,
        request.reason))
    return submission_result::failure(make_error(code::conflict, "Run revision conflict"));
  const auto resolved = runtime_->get(request.run_id);
  if (ar::terminal(resolved->status)) cacheTerminal(request.run_id);
  return submission(*resolved);
}

submission_result agent_host_service::resume_run(
  const host::host_call_context&, const host::resume_run_request& request) {
  std::scoped_lock lock(mutex_);
  auto record = runtime_->get(request.run_id);
  if (!record)
    return submission_result::failure(make_error(code::not_found, "Run not found"));
  if (!record->suspension || record->suspension->approval_id != request.approval_id ||
      record->suspension->resolution != ar::approval_resolution::approved)
    return submission_result::failure(
      make_error(code::invalid_request, "No approved continuation"));
  if (request.expected_revision != record->revision)
    return submission_result::failure(make_error(code::conflict, "Run revision conflict"));
  return launch(record->context, {}, record->revision, record->suspension->continuation_token);
}

host::host_result<host::event_page> agent_host_service::list_events(
  const host::host_call_context&, const host::list_events_request& request) {
  std::scoped_lock lock(mutex_);
  reap();
  auto found = journals_.find(request.run_id);
  if (found == journals_.end()) {
    // As on restart, a fresh reader can reconstruct durable events, not transient deltas.
    const auto record = runtime_->get(request.run_id);
    if (!record || !ar::terminal(record->status))
      return host::host_result<host::event_page>::failure(make_error(code::not_found, "Run not found"));
    found = journals_.emplace(request.run_id, std::make_shared<journal>()).first;
  }
  if (found->second->persistence_failed)
    return host::host_result<host::event_page>::failure(make_error(code::internal, "Run persistence failed"));
  auto& log = *found->second;
  std::scoped_lock journal_lock(log.mutex);
  log.collect(*runtime_, request.run_id);
  host::event_page page;
  page.next_sequence = request.after_sequence;
  while (page.next_sequence < log.events.size() && page.events.size() < request.limit)
    page.events.push_back(log.events[page.next_sequence++]);
  page.has_more = page.next_sequence < log.events.size();
  // Catching up while the worker is still active is not the last page. The
  // caller's cursor still refers to transient events until it reads the end.
  log.reading = page.has_more || log.events.empty() || !ar::terminal(log.events.back().status);
  if (log.reading) std::erase(completed_, request.run_id);
  else cacheTerminal(request.run_id);
  return host::host_result<host::event_page>::success(std::move(page));
}

} // namespace wuwe::runtime
