### C++ Concurrent Data Structures

Concurrency skill for thread-safe container interfaces, invariant preservation, lock granularity, contention, and existing concurrent data-structure libraries.

Module `cpp.concurrency.concurrent_data_structures` · 1.0.0 · adapted from `skills/domain/cpp/concurrency/concurrent_data_structures.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.concurrency.synchronization_and_locks`, `cpp.api_design.interface_intent`.

#### Avoid race-prone check-then-act interfaces

`cpp.concurrent_container.no_check_then_act_interface` · **hard**

- **when**: `language == "cpp" and designs_concurrent_data_structure == true`
- **must_not**: Do not expose thread-safe container APIs that require callers to compose separate check-then-act calls, such as empty followed by pop, to preserve correctness.
- **target**: `concurrent_interface`
- **action**: `forbid`
- **rationale**: State can change between calls, so the race belongs to the interface rather than the caller.

#### Preserve invariants inside public operations

`cpp.concurrent_container.preserve_invariants_inside_public_api` · **soft**

- **when**: `language == "cpp" and designs_concurrent_data_structure == true`
- **should**: Design public operations so each operation preserves the data structure's invariants under concurrent use.
- **target**: `concurrent_interface`
- **action**: `recommend`
- **rationale**: Thread-safe classes should make correct usage the natural usage.

#### Do not expose unsynchronized internals

`cpp.concurrent_container.do_not_expose_internals` · **soft**

- **when**: `language == "cpp" and designs_concurrent_data_structure == true`
- **should_not**: Avoid returning references, iterators, raw pointers, or internal handles that let callers access mutable internals without the container's synchronization protocol.
- **target**: `concurrent_interface`
- **action**: `discourage`
- **rationale**: Leaking internals bypasses the data structure's synchronization boundary.

#### Choose lock granularity by usage pattern

`cpp.concurrent_container.choose_lock_granularity_by_usage` · **soft**

- **when**: `language == "cpp" and designs_concurrent_data_structure == true`
- **should**: Choose coarse-grained locking, fine-grained locking, lock-free algorithms, or sharding based on measured contention, read/write mix, complexity budget, and latency goals.
- **target**: `lock_granularity`
- **action**: `recommend`
- **rationale**: Simpler locking is often correct and maintainable, while finer granularity only pays off for the right workload.

#### Prefer existing concurrent data structures

`cpp.concurrent_container.prefer_existing_library` · **soft**

- **when**: `language == "cpp" and designs_concurrent_data_structure == true`
- **should**: Prefer a proven standard, platform, or project-approved concurrent data structure before implementing custom lock-free or fine-grained containers.
- **target**: `concurrent_data_structure`
- **action**: `recommend`
- **rationale**: Reused concurrent containers reduce algorithmic, memory-reclamation, and ordering risk.

#### Prefer atomic operation APIs

`cpp.concurrent_container.preference_atomic_operation_api` · **preference**

- **when**: `language == "cpp" and designs_concurrent_data_structure == true`
- **prefer**: `atomic_operation_api`
- **over**:
  - check_then_act_api
- **target**: `concurrent_interface`
- **action**: `prefer`

#### Sources

- rainer_grimm_concurrency_modern_cpp:data_structures
- rainer_grimm_concurrency_modern_cpp:best_practices
- cpp_core_guidelines:CP.3

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Verification

```yaml
llm_self_check:
- id: cpp.concurrency.concurrent_data_structures.verify.container_review
  type: llm_self_check
  applies_to:
  - concurrent_interface
  - lock_granularity
  - concurrent_data_structure
  severity: advisory
  prompt: Review concurrent data structures for race-prone interfaces, invariant preservation, exposed internals, lock granularity, contention, and library alternatives.
```

#### Effective rule examples

```yaml
thread_safe_queue:
  task_context:
    language: cpp
    concurrent: true
    designs_concurrent_data_structure: true
  effective_rules:
    hard:
    - Do not expose check-then-act container APIs such as empty followed by pop as the required correctness path.
```

#### Authoring notes

- This skill owns container API shape. Synchronization primitives remain in the lock, condition-variable, and atomic skills.
