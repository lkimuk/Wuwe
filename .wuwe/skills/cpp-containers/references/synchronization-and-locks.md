### C++ Synchronization And Locks

Concurrency skill for mutex ownership, scoped locking, deadlock avoidance, and keeping critical sections small.

Module `cpp.concurrency.synchronization_and_locks` · 1.0.0 · adapted from `skills/domain/cpp/concurrency/synchronization_and_locks.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.concurrency.data_race_safety`, `cpp.resource_management.raii`.

#### Use RAII lock objects for mutex ownership

`cpp.lock.use_raii_lock` · **hard**

- **when**: `language == "cpp" and uses_locks == true`
- **must**: Use RAII lock objects such as std::lock_guard, std::unique_lock, or std::scoped_lock to acquire and release mutexes.
- **target**: `synchronization`
- **action**: `require`
- **rationale**: Manual lock and unlock calls are fragile under exceptions, early returns, and later edits.

#### Do not create unnamed temporary locks

`cpp.lock.no_temporary_unnamed_lock` · **hard**

- **when**: `language == "cpp" and uses_locks == true`
- **must_not**: Do not create unnamed temporary lock objects for a critical section.
- **target**: `synchronization`
- **action**: `forbid`
- **rationale**: An unnamed lock temporary can be destroyed immediately, leaving the intended critical section unsynchronized.

#### Minimize time holding locks

`cpp.lock.minimize_critical_section` · **soft**

- **when**: `language == "cpp" and uses_locks == true`
- **should**: Keep critical sections small; do work that does not require shared-state protection before acquiring the lock or after releasing it.
- **target**: `lock_contention`
- **action**: `recommend`
- **rationale**: Shorter lock ownership reduces contention, latency, and deadlock surface.

#### Avoid calling unknown code while holding a lock

`cpp.lock.avoid_unknown_code_while_locked` · **soft**

- **when**: `language == "cpp" and uses_locks == true`
- **should_not**: Avoid invoking callbacks, virtual dispatch, user-provided functions, I/O, allocation-heavy work, or other unknown code while holding a lock.
- **target**: `deadlock`
- **action**: `discourage`
- **rationale**: Unknown code can re-enter the same lock, take other locks, block for an unbounded time, or change later in ways that break lock ordering.

#### Prefer holding at most one mutex

`cpp.lock.prefer_single_mutex_at_a_time` · **soft**

- **when**: `language == "cpp" and uses_locks == true`
- **should**: Prefer designs that hold at most one mutex at a time.
- **target**: `deadlock`
- **action**: `recommend`
- **rationale**: Multiple simultaneous locks require a global ordering strategy and are much easier to deadlock.

#### Use std::lock or std::scoped_lock for multiple mutexes

`cpp.lock.use_atomic_multi_mutex_locking` · **soft**

- **when**: `language == "cpp" and uses_locks == true and locks_multiple_mutexes == true`
- **should**: Use std::lock with deferred std::unique_lock objects or std::scoped_lock when a scope must acquire multiple mutexes.
- **target**: `deadlock`
- **action**: `recommend`
- **rationale**: Standard multi-mutex locking utilities avoid order-dependent deadlocks that arise from hand-written lock sequences.

#### Prefer scoped locking over manual lock management

`cpp.lock.preference_scoped_locking` · **preference**

- **when**: `language == "cpp" and uses_locks == true`
- **prefer**: `scoped_locking`
- **over**:
  - manual_lock_unlock
- **target**: `synchronization`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:CP.20
- cpp_core_guidelines:CP.21
- cpp_core_guidelines:CP.22
- rainer_grimm_concurrency_modern_cpp:best_practices

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.lock.exception_manual_lock_low_level_adapter
  when: low_level_synchronization_adapter == true
  allow:
  - manual_lock_unlock
  require:
  - Explain why an RAII lock object cannot express the required behavior.
  - Preserve exception-safe unlock behavior.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.concurrency.synchronization_and_locks.verify.lock_review
  type: llm_self_check
  applies_to:
  - synchronization
  - lock_contention
  - deadlock
  severity: advisory
  prompt: Review mutex ownership, named RAII locks, critical-section length, multi-mutex acquisition, and calls made while locks are held.
```

#### Effective rule examples

```yaml
locked_shared_state:
  task_context:
    language: cpp
    concurrent: true
    uses_locks: true
  effective_rules:
    hard:
    - Use RAII lock objects for mutex ownership.
    soft:
    - Keep critical sections small.
```

#### Authoring notes

- This skill owns mutex and lock discipline. Data-race policy stays in cpp.concurrency.data_race_safety.
