### C++ Coroutines And Advanced Execution

Advanced concurrency skill for C++20 coroutines, async workflows, parallel algorithms, and coordination primitives that should stay dormant unless the task explicitly needs them.

Module `cpp.concurrency.coroutines_and_execution` · 1.0.0 · adapted from `skills/domain/cpp/concurrency/coroutines_and_execution.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.concurrency.data_race_safety`, `cpp.concurrency.thread_lifetime`, `cpp.standard.standard_availability`.

#### Require coroutine lifetime and execution contract

`cpp.coroutine.require_lifetime_execution_contract` · **hard**

- **when**: `language == "cpp" and uses_coroutines == true`
- **must**: Ensure coroutine frames, awaiters, promises, and continuations cannot reference expired state; define where work resumes, how cancellation or stop requests are observed, and who owns unfinished coroutine work.
- **target**: `coroutine_lifetime`
- **action**: `require`
- **rationale**: Suspension separates lexical scope from execution lifetime, making dangling captures, resume-context bugs, and shutdown leaks easy to miss.

#### Avoid unsafe side effects in parallel algorithm callbacks

`cpp.parallel.no_unsafe_side_effects` · **hard**

- **when**: `language == "cpp" and uses_parallel_algorithms == true`
- **must_not**: Do not use parallel algorithm callbacks that mutate shared state without a safe reduction, partitioning, synchronization, or ownership strategy.
- **target**: `parallel_algorithm_safety`
- **action**: `forbid`
- **rationale**: Parallel execution policies can run callbacks concurrently and expose data races or ordering assumptions.

#### Prefer proven coroutine abstractions

`cpp.coroutine.prefer_library_abstractions` · **soft**

- **when**: `language == "cpp" and uses_coroutines == true`
- **should**: Prefer project-approved coroutine/task/generator abstractions over custom promise types and awaiters unless the low-level behavior is required and reviewed.
- **target**: `coroutine_abstraction`
- **action**: `recommend`
- **rationale**: Correct promise, awaiter, allocation, exception, and destruction behavior is subtle and easy to get wrong.

#### Define coroutine failure, allocation, and destruction behavior

`cpp.coroutine.define_failure_allocation_destruction` · **soft**

- **when**: `language == "cpp" and uses_coroutines == true`
- **should**: Define exception propagation, cancellation cleanup, coroutine-frame allocation, and destruction behavior for suspended and completed coroutines.
- **target**: `coroutine_execution`
- **action**: `recommend`
- **rationale**: Coroutine frames can outlive the call site and fail or deallocate on a different execution path than ordinary stack code.

#### Prefer pure callbacks or explicit reductions

`cpp.parallel_prefer_pure_or_reduction_callbacks` · **soft**

- **when**: `language == "cpp" and uses_parallel_algorithms == true`
- **should**: Prefer pure callbacks, thread-local accumulation, standard reductions, or independent output ranges for parallel algorithms.
- **target**: `parallel_algorithm_safety`
- **action**: `recommend`
- **rationale**: Parallel algorithms are most reliable when callback effects are local or expressed as reductions.

#### Choose execution policy by semantics

`cpp.parallel.choose_policy_by_semantics` · **soft**

- **when**: `language == "cpp" and uses_parallel_algorithms == true`
- **should**: Choose sequenced, parallel, or vectorized execution policies based on callback side effects, ordering assumptions, exception behavior, iterator validity, and measured workload size.
- **target**: `parallel_execution_policy`
- **action**: `recommend`
- **rationale**: More parallelism is not automatically safer or faster; par_unseq imposes stricter assumptions than ordinary parallel execution.

#### Prefer high-level async abstractions

`cpp.coroutine.preference_high_level_async` · **preference**

- **when**: `language == "cpp" and uses_coroutines == true`
- **prefer**: `project_async_abstraction`
- **over**:
  - custom_coroutine_protocol
- **target**: `coroutine_abstraction`
- **action**: `prefer`

#### Sources

- rainer_grimm_concurrency_modern_cpp:coroutines
- rainer_grimm_concurrency_modern_cpp:parallel_algorithms
- rainer_grimm_concurrency_modern_cpp:best_practices

#### Source notes

- Source references are traceability anchors only; rules are reconstructed into concise project-owned guidance.

#### Exceptions

```yaml
- id: cpp.coroutine.exception_custom_awaiter
  when: custom_coroutine_protocol_required == true
  allow:
  - custom_awaiter_or_promise_type
  require:
  - Explain ownership of the coroutine frame and suspended work.
  - Define exception, cancellation, and destruction behavior.
  - Review allocation and resume-thread assumptions.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.concurrency.coroutines_and_execution.verify.coroutine_review
  type: llm_self_check
  applies_to:
  - coroutine_lifetime
  - coroutine_execution
  - coroutine_abstraction
  - parallel_algorithm_safety
  - parallel_execution_policy
  severity: advisory
  prompt: Review coroutine and parallel execution code for frame lifetime, captures, scheduler/resume context, cancellation, exception paths, allocation behavior, and shared-state side effects.
```

#### Effective rule examples

```yaml
coroutine_task:
  task_context:
    language: cpp
    standard: 20
    uses_coroutines: true
  effective_rules:
    hard:
    - Require a coroutine lifetime, resume, cancellation, and unfinished-work ownership contract.
```

#### Authoring notes

- This is a post-core concurrency skill. Keep it dormant for ordinary mutex, thread, queue, and atomic tasks unless coroutine or parallel algorithm semantics are explicit.
