### C++ Condition Variables

Concurrency skill for condition variables, predicates, notifications, lost wakeups, spurious wakeups, and one-shot notification alternatives.

Module `cpp.concurrency.condition_variables` · 1.0.0 · adapted from `skills/domain/cpp/concurrency/condition_variables.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.concurrency.synchronization_and_locks`.

#### Wait with a predicate

`cpp.condvar.wait_with_predicate` · **hard**

- **when**: `language == "cpp" and uses_condition_variable == true`
- **must**: Wait on condition variables with an explicit predicate or equivalent condition loop that is protected by the same synchronization strategy.
- **target**: `condition_variable`
- **action**: `require`
- **rationale**: Predicates protect against lost wakeups and spurious wakeups.

#### Guard predicate state consistently

`cpp.condvar.guard_predicate_state` · **hard**

- **when**: `language == "cpp" and uses_condition_variable == true`
- **must**: Guard the state tested by the wait predicate with the condition variable's mutex, or document an equivalent atomic protocol with the required memory-ordering contract.
- **target**: `condition_variable`
- **action**: `require`
- **rationale**: Notifications have no durable state; correctness belongs to the guarded predicate state.

#### Protect condition state consistently

`cpp.condvar.protect_condition_state` · **soft**

- **when**: `language == "cpp" and uses_condition_variable == true`
- **should**: Protect the state tested by the wait predicate with the mutex associated with the condition variable, unless the state is deliberately atomic and the memory-ordering contract is documented.
- **target**: `condition_variable`
- **action**: `recommend`
- **rationale**: The notification mechanism has no durable state; correctness belongs to the guarded predicate state.

#### Notify after making the predicate true

`cpp.condvar.notify_after_state_change` · **soft**

- **when**: `language == "cpp" and uses_condition_variable == true`
- **should**: Change the predicate state before notifying waiters, and keep lock ownership during notification only when the invariant requires it.
- **target**: `condition_variable`
- **action**: `recommend`
- **rationale**: Waiters need an observable state transition, not only a notification.

#### Prefer futures for one-shot notification

`cpp.condvar.prefer_future_for_one_shot` · **soft**

- **when**: `language == "cpp" and uses_condition_variable == true and one_shot_notification == true`
- **should**: Prefer std::promise and std::future for one-shot notification or result delivery when a reusable wait queue is not needed.
- **target**: `notification`
- **action**: `recommend`
- **rationale**: Futures carry state, values, and exceptions, avoiding condition-variable wakeup hazards for one-shot workflows.

#### Prefer predicated wait overloads

`cpp.condvar.preference_predicated_wait` · **preference**

- **when**: `language == "cpp" and uses_condition_variable == true`
- **prefer**: `predicated_wait_overload`
- **over**:
  - bare_wait
- **target**: `condition_variable`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:CP.42
- rainer_grimm_concurrency_modern_cpp:best_practices

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Verification

```yaml
llm_self_check:
- id: cpp.concurrency.condition_variables.verify.condvar_review
  type: llm_self_check
  applies_to:
  - condition_variable
  - notification
  severity: advisory
  prompt: Review condition-variable waits for predicates, guarded state, notification ordering, timeout handling, and one-shot alternatives.
```

#### Effective rule examples

```yaml
producer_consumer_queue:
  task_context:
    language: cpp
    concurrent: true
    uses_condition_variable: true
  effective_rules:
    hard:
    - Wait on condition variables with an explicit predicate.
```

#### Authoring notes

- Keep reusable wait queues here; one-shot task/result workflows are also covered by cpp.concurrency.tasks_and_futures.
