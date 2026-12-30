### C++ Atomics And Memory Model

Concurrency skill for std::atomic, memory ordering, volatile misuse, lock-free code, and memory-model review discipline.

Module `cpp.concurrency.atomics_memory_model` · 1.0.0 · adapted from `skills/domain/cpp/concurrency/atomics_memory_model.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.concurrency.data_race_safety`, `cpp.standard.standard_availability`.

#### Do not use volatile for thread synchronization

`cpp.atomic.no_volatile_synchronization` · **hard**

- **when**: `language == "cpp" and uses_atomics == true`
- **must_not**: Do not use volatile as a substitute for std::atomic, mutexes, condition variables, or other synchronization primitives.
- **target**: `memory_model`
- **action**: `forbid`
- **rationale**: C++ volatile does not provide inter-thread synchronization semantics.

#### Do not mix atomic and non-atomic access to shared state

`cpp.atomic.no_atomic_nonatomic_mixed_access` · **hard**

- **when**: `language == "cpp" and uses_atomics == true`
- **must_not**: Do not access the same shared object through both atomic and non-atomic operations unless all non-atomic access is proven to happen outside any concurrent lifetime.
- **target**: `data_race`
- **action**: `forbid`
- **rationale**: Mixed unsynchronized access can reintroduce data races and invalidate the intended atomic protocol.

#### Prefer higher-level synchronization first

`cpp.atomic.prefer_higher_level_synchronization` · **soft**

- **when**: `language == "cpp" and uses_atomics == true`
- **should**: Prefer immutable data, thread-local state, message passing, mutexes, condition variables, tasks, or existing concurrent containers before writing custom atomic protocols.
- **target**: `concurrency_model`
- **action**: `recommend`
- **rationale**: Custom memory-order protocols are difficult to implement, maintain, and review correctly.

#### Default to sequential consistency unless weaker ordering is justified

`cpp.atomic.default_to_seq_cst_unless_justified` · **soft**

- **when**: `language == "cpp" and uses_atomics == true`
- **should**: Default to sequentially consistent atomic operations unless a weaker memory order is measured, documented, and reviewed against the invariant it must preserve.
- **target**: `memory_ordering`
- **action**: `recommend`
- **rationale**: Weaker memory ordering trades readability and reviewability for performance only when the protocol is correct.

#### Document atomic invariants and ordering

`cpp.atomic.document_invariant_and_ordering` · **soft**

- **when**: `language == "cpp" and uses_atomics == true`
- **should**: Document the shared invariant, happens-before edges, ownership model, and required memory ordering for non-trivial atomic protocols.
- **target**: `memory_model`
- **action**: `recommend`
- **rationale**: Atomic code is only reviewable when the synchronization contract is explicit.

#### Avoid custom lock-free data structures by default

`cpp.atomic.avoid_custom_lock_free_structures` · **soft**

- **when**: `language == "cpp" and uses_atomics == true and uses_lock_free_algorithm != true`
- **should_not**: Avoid custom lock-free data structures unless the need is measured, the algorithm is well understood, and reclamation, ABA, ordering, and progress guarantees are addressed.
- **target**: `lock_free`
- **action**: `discourage`
- **rationale**: Lock-free data structures are expert-level code and often fail in memory reclamation or ordering details.

#### Prefer simple synchronization protocols

`cpp.atomic.preference_simple_protocols` · **preference**

- **when**: `language == "cpp" and uses_atomics == true`
- **prefer**: `simple_reviewable_synchronization`
- **over**:
  - custom_relaxed_atomic_protocol
- **target**: `memory_model`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:CP.8
- cpp_core_guidelines:CP.50
- rainer_grimm_concurrency_modern_cpp:memory_model
- rainer_grimm_concurrency_modern_cpp:best_practices

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.atomic.exception_relaxed_hot_path_counter
  when: hot_path == true and atomic_counter_only == true
  allow:
  - relaxed_atomic_counter
  require:
  - Explain why ordering is not required beyond atomicity.
  - Keep the relaxed atomic isolated from object lifetime and ownership protocols.
```

#### Verification

```yaml
sanitizers:
- id: cpp.concurrency.atomics_memory_model.verify.thread_sanitizer
  type: sanitizer
  applies_to:
  - data_race
  - memory_model
  severity: error
  tool: thread_sanitizer
llm_self_check:
- id: cpp.concurrency.atomics_memory_model.verify.atomic_review
  type: llm_self_check
  applies_to:
  - memory_model
  - memory_ordering
  - lock_free
  severity: advisory
  prompt: Review atomic code for volatile misuse, mixed atomic/non-atomic access, memory-order justification, invariants, and whether any custom lock-free algorithm requires the dedicated lock-free expert checks.
```

#### Effective rule examples

```yaml
atomic_flag:
  task_context:
    language: cpp
    uses_atomics: true
  effective_rules:
    hard:
    - Do not use volatile as a substitute for synchronization.
    soft:
    - Default to sequentially consistent atomic operations unless weaker ordering is justified.
```

#### Authoring notes

- Keep ordinary data-race guidance in cpp.concurrency.data_race_safety.
- Prefer reviewable protocols over clever memory-order tricks unless the task explicitly requires low-level concurrency.
