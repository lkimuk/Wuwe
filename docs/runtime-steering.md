# Steering a running conversation

`agent_host_service::steer_run` is an optional, text-only Host operation. It does not start another worker, modify an approval, cancel a tool or interrupt an HTTP stream. Supply `runId`, `conversationId` and `input: {id, text}`. As for other mutations, a wire request needs `requestId` and `idempotencyKey`; use the input ID as the latter. Authorize the caller against the session before dispatch, just as for `get_run`. The conversation ID is a routing check, not an access token.

## Ownership and recovery

1. Save the intent in the caller's outbox before sending. Keep the same ID on ambiguous failure. The Host serializes admissions with the run store and returns the one-based sequence **after** storage accepts the write. Retrying identical content returns that sequence with `duplicate=true`, even after termination. Reusing an ID with different text is a conflict. The default Host implementation rejects steering, as do legacy three-argument executors.
2. For a live run, `run_inputs_dispatched` carries an ordered `ids` array, not the input text. This is a transient presentation boundary before model output. The authoritative `get_run().inputs` ledger is available after restart. Its `dispatched` count divides an immutable ordered prefix from the unread suffix. A receipt is not proof of dispatch; dispatch is not proof that a model followed a request.
3. On completion, reconcile the prefix into conversation history by ID. After cancellation, failure, timeout or an interrupted process, treat the prefix as possibly acted upon. **Never automatically replay it.** Keep the unread suffix for the next turn. Reconcile before releasing the next-turn queue. If a store is inaccessible, hold the affected messages for review, not automatic retry. Messages admitted during the last model/finish race are either in that ledger or rejected by the terminal store transaction.
4. The in-memory store survives only for its lifetime. SQLite stores user text in the run document, with the same access and retention requirements as chat history. Input generations are distinct from execution revisions; ordinary updates merge the current ledger under the same transaction. A third-party store must implement `save_inputs` with equivalent compare-and-swap and merge semantics or steering remains unavailable. No model state, tool arguments or hidden reasoning are added to input events.

## Runner boundaries

The built-in Host connects its run channel automatically for identified conversations. An interactive domain executor receives a fourth argument (`input_channel`); forward it to exactly one `reasoning_run_options::inputs` or `llm_agent_run_options::inputs` for the matching run. For a standalone runner, the owner must seal the channel and reconcile its snapshot after the worker exits. Do not share it across subagents or independent attempts.

The runner samples pending input after the complete tool batch (including a resumed batch) or after a normal answer. It appends user messages to the canonical request before provider preparation. Input IDs are local metadata, not provider fields. Budget fitting protects these messages and fails if they cannot fit. A batch is marked dispatched only after preparation, context fitting and model budget admission, immediately before provider dispatch. Retries reuse that request. Tool-budget finalizers do not acquire new steering input. Programmatic continuations take precedence and retain their own limits.

The channel accepts at most 32 messages of 16 KiB each per run, with up to four extra answer-boundary continuations by default. Simple and ReAct reasoning accept steering. Plans, reflection retries and guarded reasoning defer inputs rather than bypassing their input policy. A waiting approval is not a steering boundary. Do not interpret an input as consent or as a way to undo a tool already dispatched.

Rebuild SDK consumers when upgrading: the C++ options, view and message layouts have changed. Existing JSON documents without `run_inputs` remain readable. Run `wuwe_runtime_steering_tests` and `wuwe_runtime_agent_host_tests` for the Host, codec, budget and recovery contracts.

## Worker ownership and Memory

Use `wuwe::runtime::agent_host_service::recover_run(store, expected_context)` when reopening an outbox. Supply the run ID and matching application, tenant, user, agent, conversation and workspace identifiers. Missing or mismatched records return no value. A nonterminal result is **not** permission to release the unread suffix. Approval and resume states are not orphaned model executions.

SQLite Host workers take a per-run `QLockFile` beside the canonical database before starting or resuming. A recovery caller must acquire that same lock before cancelling an abandoned created/running record by revision. Age alone never expires a lock. Use a local filesystem and upgrade all writers together; raw Runner users and older Hosts that do not acquire this lease must not share a live database with recovery callers. Process-local stores coordinate by shared store instance. Other custom durable stores remain read-only during recovery.

With Runner Memory enabled, a successful dispatch observes the preceding ordinary answer (if any) and only the new user batch, in order. Assistant and request persistence flags apply independently. Budget rejection, duplicate admission, provider-internal retries and restoring an existing prefix do not re-observe the batch. Memory is not a transactional participant in the run store: the ledger remains authoritative after process failure.
