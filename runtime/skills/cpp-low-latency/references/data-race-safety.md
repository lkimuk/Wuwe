### C++ Data Race Safety

Concurrency skill for avoiding data races and making shared mutable state explicit.

Module `cpp.concurrency.data_race_safety` · 1.0.0 · adapted from `skills/domain/cpp/concurrency/data_race_safety.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.safety.undefined_behavior`.

#### Avoid data races

`cpp.concurrent.no_data_race` · **hard**

- **when**: `language == "cpp" and concurrent == true`
- **must_not**: Avoid data races in C++ code that accesses shared mutable state.
- **target**: `data_race`
- **action**: `forbid`
- **rationale**: A data race is undefined behavior and invalidates program reasoning.

#### Make shared mutable state explicit

`cpp.concurrent.make_shared_state_explicit` · **soft**

- **when**: `language == "cpp" and concurrent == true`
- **should**: Make shared mutable state explicit and visible at the ownership or synchronization boundary.
- **target**: `concurrency_safety`
- **action**: `recommend`
- **rationale**: Shared state should be easy to identify, guard, and review.

#### Prefer synchronization primitives or message passing

`cpp.concurrent.prefer_sync_or_messages` · **soft**

- **when**: `language == "cpp" and concurrent == true`
- **should**: Prefer synchronization primitives or message passing when data is shared across threads.
- **target**: `concurrency_safety`
- **action**: `recommend`
- **rationale**: Threads need an explicit coordination model.

#### Avoid exposing unsynchronized shared state

`cpp.concurrent.avoid_exposed_unsynchronized_state` · **soft**

- **when**: `language == "cpp" and concurrent == true`
- **should_not**: Avoid exposing shared mutable state without a synchronization strategy.
- **target**: `concurrency_safety`
- **action**: `discourage`
- **rationale**: Public unsynchronized mutable state makes correct use unlikely.

#### Prefer isolated state over shared mutable state

`cpp.concurrent.preference_isolated_state` · **preference**

- **when**: `language == "cpp" and concurrent == true`
- **prefer**: `isolated_state_or_message_passing`
- **over**:
  - shared_mutable_state
- **target**: `concurrency_safety`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:CP.1
- cpp_core_guidelines:CP.2
- cpp_core_guidelines:CP.3

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Verification

```yaml
sanitizers:
- id: cpp.concurrency.data_race_safety.verify.thread_sanitizer
  type: sanitizer
  applies_to:
  - concurrency_safety
  - data_race
  severity: error
  tool: thread_sanitizer
llm_self_check:
- id: cpp.concurrency.data_race_safety.verify.data_race_review
  type: llm_self_check
  applies_to:
  - concurrency_safety
  - data_race
  severity: advisory
  prompt: Review shared mutable state, synchronization, and data-race risks.
- id: cpp.concurrency.data_race_safety.verify.shared_state_review
  type: llm_self_check
  applies_to:
  - concurrency_safety
  - data_race
  severity: advisory
  prompt: Review shared mutable state, synchronization, and data-race risks.
```

#### Effective rule examples

```yaml
threaded_review:
  task_context:
    language: cpp
    concurrent: true
  effective_rules:
    hard:
    - Avoid data races.
```

#### Authoring notes

- Concurrency rules become active when task semantics mention threads or shared state.
