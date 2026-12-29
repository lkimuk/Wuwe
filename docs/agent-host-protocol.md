---
id: agent-host-protocol
title: Agent Host protocol
description: Expose Wuwe runs through a versioned, transport-neutral service contract.
---

# Agent Host protocol

The Agent Host protocol is the stable boundary between Wuwe's C++ runtime and an
application-owned HTTP server, sidecar, IPC bridge, or in-process service. It is
not an HTTP server and does not impose routes, authentication, deployment, or UI.

The public API is split into three layers:

- `host_protocol.hpp` defines the versioned envelope, operations, negotiation,
  correlation, idempotency, and structured errors;
- `host_service.hpp` defines typed service requests and results;
- `host_dispatcher.hpp` validates and maps JSON envelopes to an
  `agent_host_service` implementation.

This keeps Wuwe Core independent of a product while allowing non-C++ consumers to
share one wire contract.

## Operations

| Operation | Typed request | Purpose |
| --- | --- | --- |
| `create_run` | `create_run_request` | Submit a caller-identified run and input |
| `get_run` | `get_run_request` | Read the public run view |
| `cancel_run` | `cancel_run_request` | Cancel using an expected revision |
| `resolve_approval` | `resolve_approval_request` | Approve or deny a suspended run |
| `resume_run` | `resume_run_request` | Reclaim an approved continuation |
| `respond_interaction` | `respond_interaction_request` | Validate and resume a waiting question, proposal or draft review |
| `submit_feedback` | `submit_feedback_request` | Save or replace a rating on a completed answer without model execution |
| `steer_run` | `steer_run_request` | Queue text for the next model boundary of a running conversation |
| `list_events` | `list_events_request` | Read events after an exclusive sequence cursor |

Mutating operations require an idempotency key. Revision-bearing operations use
optimistic concurrency. `create_run` requires a caller-assigned `context.run_id`,
so retry and correlation do not depend on a process-local generated identifier.

The dispatcher verifies that a required idempotency key is present; the Service
owns its durable semantics. Keys should be scoped by authenticated principal and
operation. Repeating the same key with the same canonical request must replay the
original outcome, while reusing it with a different request must return `conflict`.
A durable Service must persist the idempotency record and state mutation atomically.

## Envelope

```json
{
  "protocolVersion": "2026-07-01",
  "requestId": "request-42",
  "idempotencyKey": "operation-42",
  "operation": "cancel_run",
  "metadata": {},
  "body": {
    "runId": "run-42",
    "expectedRevision": 7,
    "reason": "cancelled by operator"
  }
}
```

`host_request_from_json()` rejects a missing or unsupported version, missing
correlation, missing mutation idempotency, unknown operation, malformed body, and
invalid revision before calling application code. `host_response_from_json()`
performs the corresponding client-side validation.

`host_dispatcher::dispatch_json()` is exception-safe. Validation errors become
`invalid_request`; unsupported versions report the supported set; service errors
such as `not_found`, `conflict`, or `unavailable` remain typed. Unexpected
exceptions are converted to a generic `internal` error rather than exposing
implementation details.

## Service implementation

Applications implement `agent_host_service`. The implementation can compose
`agent_run_runtime`, an LLM runner, a queue, a database adapter, and product policy.
The protocol does not own authentication or authorization: authenticate the
transport first and authorize each typed operation in the service.

Runtime continuation tokens are bearer secrets and never cross the Host protocol.
`get_run` returns `run_view`, which omits continuation payloads, admitted tool-result
state, and internal idempotency data. `resolve_approval` and `resume_run` identify a
pending action by `approvalId`; after authorization, the Service maps that identifier
to the internal continuation token. Keep tokens out of logs, event attributes,
execution-context metadata, and model-visible content. Wuwe's execution-context
serialization and projection omit sensitive metadata names by default, and durable
run creation rejects them.

`host_dispatcher` is stateless after construction and may be called concurrently.
Its referenced `agent_host_service` must therefore be thread-safe or serialize its
own operations. Response `result` values and event `data` are intentionally
application-visible extension points; the Service must sanitize them before return
and must not place credentials, continuation data, or internal authorization state
inside them. The same rule applies to typed error messages, details, and metadata;
the dispatcher additionally replaces `internal` Service error text, details, and
metadata with a generic public error.

## Event streaming

`list_events(run_id, after_sequence)` is the protocol primitive for polling and
SSE reconnect. An HTTP adapter can use the event sequence as the SSE `id`, resume
from `Last-Event-ID`, and call `list_events` again when `hasMore` is true. The
dispatcher validates limits and rejects event pages whose cursor moves backwards
or skips records, whose events are not strictly ordered, or whose run identity does
not match the request. A non-empty page returns the last event sequence as its next
exclusive cursor; an empty page preserves the requested cursor and cannot claim
that more events are immediately available.

Wuwe deliberately does not define an authentication scheme or HTTP route layout.
Those are deployment concerns; the protocol DTOs and error semantics remain the
same for REST, JSON-RPC, named pipes, or an embedded host.

## Human input and feedback

The built-in desktop Host registers `runtime::interaction_tools`. SDK hosts opt in by
adding that provider to a `composite_tool_provider` and using a durable runner. A
restricted Skills catalog still decides which tools are visible. Existing Host
implementations return `unavailable` unless they implement these operations.

A model calls **one** interaction tool in its own round. Mixed batches fail before
any action runs. A pending `get_run` has status `waiting_for_input`, no approval,
and an `interaction` object with a server-generated `id`, `kind` and either
`questions` or `prompt`. Never infer consent from text or display a form based on
ordinary model output. Here is an example `respond_interaction` body:

```json
{
  "runId": "run-37", "conversationId": "chat-2", "expectedRevision": 3,
  "interactionId": "interaction-8",
  "response": {"action":"answer", "answers":[{"selected":["SQLite"]}, {"text":"local-index"}]}
}
```

| Tool | Arguments | Allowed response |
| --- | --- | --- |
| `ask_user_question` | `questions`: 1–4 objects with `prompt` and optionally `choices` (2–8 distinct strings), `multiple`, `allowOther`, `recommended` (one exact label) | `answer` with one ordered `{selected, text}` per question. Omitted choices require free text. Custom text counts as one choice. |
| `request_confirmation` | `prompt`: concrete proposal | `confirm` or `revise` with nonblank `revision` |
| `request_feedback` | `prompt`: draft to review | `feedback` with a `feedback` object as below |

All three accept `{"action":"decline"}`. This tells the model the user declined;
it does not terminate the run. Use `cancel_run` to stop. A new model round must
pass ordinary policy checks regardless of the response. Text answers, change
requests and comments are limited to 4096 UTF-8 bytes each. Prompt limits are
2048 bytes per question, 256 per choice and 8192 for a proposal or draft.
The built-in Host rejects a reply that would be truncated by tool-output limits
with `invalid_request` and `details.reason = interaction_response_too_large`.
The pending form, revision and retry ledger remain unchanged.

The built-in Host scopes these two operations' idempotency keys by run and
operation. It persists the key and request digests with the mutation. Matching
retries replay the original committed revision; changed bodies conflict. Scope
keys by authenticated principal in the transport. In-process callers that omit
the key have revision checks but no receipt replay.

On success the Host returns a `run_submission`. Fetch the current view before
rendering another control: the worker may already have suspended again. Validate
the caller against the original run and conversation **before** dispatch. A
conversation ID is not authentication. A stale revision or wrong interaction
cannot advance the run. After an ambiguous failure, read `get_run` and check
`interactions` by request ID before retrying. Interaction events contain identity
and kind, not answers. Treat the view, chat, and run database as private data.

`submit_feedback` accepts `runId`, `conversationId`, `expectedRevision` and
`feedback: {kind, comment}`. The kind is `positive`, `negative`, `correction` or
`preference`; the latter two require a comment. The latest rating is in the
completed view's `feedback`; changing it advances the revision and adds a
`feedback_recorded` event, never another assistant turn. A draft review goes to
the model, but a final rating does not. For offline learning, include
`<wuwe/agent/learning/interaction_adapter.hpp>` and explicitly call
`learning::import_feedback(experience_store, run_record, target)` in the trusted
application. Import identity includes the learning target, run and interaction (or
final rating). Reimporting updates that target only. Serialize imports to the same
store: the generic experience store does not guarantee atomic upsert. No training,
activation or automatic resubmission is implied.
