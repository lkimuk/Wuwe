### C++ Thread Lifetime

Thread lifetime skill for owned threads, joining, detaching, and C++20 jthread guidance.

Module `cpp.concurrency.thread_lifetime` · 1.0.0 · adapted from `skills/domain/cpp/concurrency/thread_lifetime.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.concurrency.data_race_safety`, `cpp.safety.ownership_and_lifetime`.

#### Ensure owned std::thread is joined or detached safely

`cpp.thread.no_unmanaged_thread_lifetime` · **hard**

- **when**: `language == "cpp" and creates_owned_thread == true`
- **must**: Ensure every owned std::thread is joined or safely detached before destruction.
- **target**: `thread_lifetime`
- **action**: `require`
- **rationale**: Destroying a joinable std::thread terminates the program and unmanaged threads can outlive required state.

#### Make thread ownership explicit

`cpp.thread.make_ownership_explicit` · **soft**

- **when**: `language == "cpp" and creates_owned_thread == true`
- **should**: Make thread ownership and shutdown responsibility explicit.
- **target**: `thread_lifetime`
- **action**: `recommend`
- **rationale**: The code should show which object or scope is responsible for stopping and joining a thread.

#### Prefer std::jthread in C++20 when the current scope owns the thread

`cpp.thread.prefer_jthread_cpp20` · **soft**

- **when**: `language == "cpp" and standard >= 20 and creates_owned_thread == true`
- **should**: Prefer std::jthread for owned thread lifetime in C++20 when cooperative cancellation or scoped joining is useful.
- **target**: `thread_lifetime`
- **action**: `recommend`
- **rationale**: std::jthread joins automatically and supports cooperative cancellation.
- **require**:
  - Do not recommend std::jthread for C++17 tasks unless a project-approved compatibility abstraction exists.

#### Avoid detached threads unless justified

`cpp.thread.avoid_detached_threads` · **soft**

- **when**: `language == "cpp" and creates_owned_thread == true`
- **should_not**: Avoid detached threads unless the lifetime, cancellation, and ownership model are explicitly justified.
- **target**: `thread_lifetime`
- **action**: `discourage`
- **rationale**: Detached threads often obscure ownership, shutdown ordering, and lifetime dependencies.
- **unless**: `detached_thread_required == true`
- **require**:
  - If a detached thread is used, explain shutdown, cancellation, and lifetime guarantees.
  - Do not let detached work reference stack objects or other short-lived state.

#### Prefer scoped thread ownership

`cpp.thread.preference_scoped_thread_owner` · **preference**

- **when**: `language == "cpp" and creates_owned_thread == true`
- **prefer**: `scoped_thread_owner`
- **over**:
  - detached_thread
- **target**: `thread_lifetime`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:CP.23
- cpp_core_guidelines:CP.25
- cpp_core_guidelines:CP.26

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.thread.exception_detached_background_task
  when: detached_thread_required == true
  allow:
  - detached_thread
  require:
  - Explain shutdown and lifetime guarantees.
  - Avoid references to stack or short-lived objects.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.concurrency.thread_lifetime.verify.thread_lifetime_review
  type: llm_self_check
  applies_to:
  - thread_lifetime
  severity: advisory
  prompt: Review thread ownership, joining, detaching, and cancellation responsibilities.
- id: cpp.concurrency.thread_lifetime.verify.exception_justification_review
  type: llm_self_check
  applies_to:
  - thread_lifetime
  severity: advisory
  prompt: Review thread ownership, joining, detaching, and cancellation responsibilities.
```

#### Effective rule examples

```yaml
owned_thread:
  task_context:
    language: cpp
    standard: 20
    creates_owned_thread: true
  effective_rules:
    soft:
    - Prefer std::jthread for owned thread lifetime.
```

#### Authoring notes

- Thread lifetime combines ownership and concurrency semantics; keep both active.
