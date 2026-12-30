### C++ Thread Pools And Executors

Concurrency skill for thread pools, executor abstractions, work queues, backpressure, shutdown, cancellation, and worker error propagation.

Module `cpp.concurrency.thread_pools_executors` · 1.0.0 · adapted from `skills/domain/cpp/concurrency/thread_pools_executors.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.concurrency.thread_lifetime`, `cpp.concurrency.tasks_and_futures`.

#### Require executor capacity and shutdown contract

`cpp.executor.require_capacity_and_shutdown_contract` · **hard**

- **when**: `language == "cpp" and uses_thread_pool_or_executor == true`
- **must**: Bound queued work or define explicit backpressure, and define shutdown behavior: whether queued work is drained or discarded, how workers are stopped and joined, and which API calls are valid after shutdown begins.
- **target**: `executor_contract`
- **action**: `require`
- **rationale**: Thread pools fail in production when overload, pending work, shutdown order, and worker lifetime are implicit.

#### Define task completion, failure, and cancellation channels

`cpp.executor.define_completion_failure_cancellation` · **soft**

- **when**: `language == "cpp" and uses_thread_pool_or_executor == true`
- **should**: Define how submitted work reports completion, propagates failure, and observes cooperative cancellation or stop requests.
- **target**: `executor_task_outcome`
- **action**: `recommend`
- **rationale**: Background work needs observable success, failure, and stop behavior for callers and operations teams.

#### Preserve worker liveness and capacity

`cpp.executor.preserve_worker_liveness` · **soft**

- **when**: `language == "cpp" and uses_thread_pool_or_executor == true`
- **should**: Size worker count and queue depth by workload, and avoid unbounded blocking, nested waits on the same executor, or blocking I/O unless capacity, timeout, and deadlock behavior are explicitly handled.
- **target**: `executor_liveness`
- **action**: `recommend`
- **rationale**: A useful executor is a capacity control boundary, not only a thread factory; worker starvation and nested waits can deadlock the pool.

#### Prefer explicit executor boundaries

`cpp.executor.preference_explicit_executor_boundary` · **preference**

- **when**: `language == "cpp" and uses_thread_pool_or_executor == true`
- **prefer**: `explicit_executor_boundary`
- **over**:
  - ad_hoc_background_threads
- **target**: `concurrency_model`
- **action**: `prefer`

#### Sources

- rainer_grimm_concurrency_modern_cpp:various_job_workflows
- rainer_grimm_concurrency_modern_cpp:best_practices
- cpp_core_guidelines:CP.4
- cpp_core_guidelines:CP.23

#### Source notes

- Source references are traceability anchors only; rules are reconstructed into concise project-owned guidance.

#### Exceptions

```yaml
- id: cpp.executor.exception_unbounded_internal_queue
  when: bounded_queue_impractical == true
  allow:
  - unbounded_internal_queue
  require:
  - Explain why bounding is impractical.
  - Add monitoring, admission control, or upstream throttling.
  - State memory and shutdown behavior under overload.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.concurrency.thread_pools_executors.verify.executor_review
  type: llm_self_check
  applies_to:
  - executor_contract
  - executor_task_outcome
  - executor_liveness
  severity: advisory
  prompt: Review thread pool and executor code for bounded submission, backpressure, shutdown, task completion/failure/cancellation channels, worker blocking, nested waits, and capacity sizing.
```

#### Effective rule examples

```yaml
thread_pool:
  task_context:
    language: cpp
    uses_thread_pool_or_executor: true
  effective_rules:
    hard:
    - Bound queued work or define explicit backpressure, and define drain, discard, stop, join, and post-shutdown API behavior.
```

#### Authoring notes

- This skill owns production executor boundaries. Result values remain owned by tasks_and_futures; container API shape remains owned by concurrent_data_structures.
- Keep this skill dormant for ordinary std::async, condition_variable queue, coroutine, or raw std::thread tasks unless thread pool or executor semantics are explicit.
