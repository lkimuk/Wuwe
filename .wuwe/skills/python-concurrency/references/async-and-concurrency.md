### Python Async And Concurrency

Python concurrency policy for asyncio, threads, processes, subprocesses, queues, locks, cancellation, timeouts, and workload model selection.

Module `python.concurrency.async_and_concurrency` · 1.0.0 · adapted from `skills/domain/python/concurrency/async_and_concurrency.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Do not create unbounded concurrency

`python.concurrency.no_unbounded_concurrency` · **hard**

- **when**: `language == "python" and python_concurrency_requested == true`
- **must_not**: Do not create unbounded threads, processes, tasks, queue growth, retries, or subprocesses without a concurrency limit or backpressure strategy.
- **target**: `concurrency_bounds`
- **action**: `forbid`
- **rationale**: Unbounded concurrency causes resource exhaustion and unstable latency.

#### Do not block the event loop

`python.concurrency.no_blocking_async_calls` · **hard**

- **when**: `language == "python" and python_concurrency_requested == true`
- **must_not**: Do not call blocking sleep, synchronous network clients, synchronous file reads for large work, or blocking subprocess APIs directly inside async functions when they can stall the event loop.
- **target**: `async_blocking`
- **action**: `forbid`
- **rationale**: Blocking the event loop defeats async concurrency.

#### Choose concurrency model by workload

`python.concurrency.choose_model_by_workload` · **soft**

- **when**: `language == "python" and python_concurrency_requested == true`
- **should**: Choose the concurrency model by bottleneck: asyncio for many concurrent async I/O operations, threads for blocking I/O libraries, processes or native/vectorized code for CPU-bound Python, subprocess for external commands, and queues for producer-consumer coordination.
- **target**: `concurrency_model`
- **action**: `recommend`
- **rationale**: Concurrency primitives solve different bottlenecks.

#### Protect shared mutable state

`python.concurrency.protect_shared_state` · **soft**

- **when**: `language == "python" and python_concurrency_requested == true`
- **should**: Avoid shared mutable state where practical; otherwise protect it with locks, queues, immutable messages, ownership transfer, or process boundaries.
- **target**: `shared_state`
- **action**: `recommend`
- **rationale**: Race conditions remain possible even with Python's runtime constraints.

#### Handle timeouts and cancellation

`python.concurrency.handle_timeouts_and_cancellation` · **soft**

- **when**: `language == "python" and python_concurrency_requested == true`
- **should**: Define timeout, cancellation, cleanup, retry, and error-reporting behavior for long-running or concurrent operations.
- **target**: `cancellation`
- **action**: `recommend`
- **rationale**: Product concurrent code must fail and stop predictably.

#### Prefer message passing

`python.concurrency.preference_message_passing` · **preference**

- **when**: `language == "python" and python_concurrency_requested == true`
- **prefer**: `message_passing_or_queues`
- **over**:
  - shared_mutable_state
- **target**: `concurrency`
- **action**: `prefer`

#### Sources

- python_skills_professional:python-async-concurrency
- fluent_python_2e:topics
- effective_python_3e:topics

#### Verification

```yaml
llm_self_check:
- id: python.concurrency.verify_concurrency
  type: llm_self_check
  applies_to:
  - concurrency_model
  - concurrency_bounds
  - async_blocking
  - shared_state
  - cancellation
  severity: advisory
  prompt: Check that Python concurrency is bounded, matches the workload, avoids blocking async event loops, protects shared state, and handles timeout, cancellation, failure, and cleanup paths.
```
