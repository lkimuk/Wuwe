### C++ Error Model

Error-handling policy for explicit propagation, recoverability, and consistent failure models.

Module `cpp.error_handling.error_model` · 1.0.0 · adapted from `skills/domain/cpp/error_handling/error_model.skill.yaml` (Apache-2.0).

#### Use a consistent error model

`cpp.error.use_consistent_error_model` · **soft**

- **when**: `language == "cpp"`
- **should**: Use a consistent error model for recoverable failures across the API or component.
- **target**: `error_propagation`
- **action**: `recommend`
- **rationale**: Mixing exceptions, status codes, and optional results without intent creates unclear failure handling.

#### Make recoverable failure visible to callers

`cpp.error.make_recovery_visible` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Represent recoverable failure visibly through exceptions, result types, or error codes according to project policy.
- **target**: `error_propagation`
- **action**: `recommend`
- **rationale**: APIs should make it clear whether failure is exceptional, expected, or impossible.
- **unless**: `abi_boundary == true or exceptions_disabled == true`
- **require**:
  - If ABI policy or disabled exceptions require error codes, make success and failure states explicit.
  - Keep cleanup exception-safe regardless of the error propagation model.

#### Keep cleanup exception-safe

`cpp.error.keep_cleanup_exception_safe` · **soft**

- **when**: `language == "cpp"`
- **should**: Keep failure paths exception-safe and preserve resource invariants under the selected error model.
- **target**: `resource_lifetime`
- **action**: `recommend`
- **rationale**: Error paths must preserve invariants and resource ownership.

#### Mark recoverable result values nodiscard

`cpp.error.mark_recoverable_results_nodiscard` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Mark recoverable result, status, or error-bearing return values as [[nodiscard]] when ignoring them would likely lose a failure signal.
- **target**: `error_propagation`
- **action**: `recommend`
- **rationale**: Error results are part of the API contract and should not be silently discarded.

#### Centralize repeated exception translation

`cpp.error.centralize_repeated_exception_translation` · **soft**

- **when**: `language == "cpp" and error_handling_required == true`
- **should**: Centralize repeated exception translation or catch-policy code when the same handling appears at multiple boundaries.
- **target**: `error_propagation`
- **action**: `recommend`
- **rationale**: A shared exception translation function keeps boundary behavior consistent and reduces duplicated catch logic.

#### Prefer local recovery when the caller can act

`cpp.error.preference_local_recovery` · **preference**

- **when**: `language == "cpp"`
- **prefer**: `explicit_recoverable_result`
- **over**:
  - hidden_global_error_state
- **target**: `error_propagation`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:E.2
- cpp_core_guidelines:E.3
- cpp_core_guidelines:E.6
- jason_turner_cpp23_best_practices:29
- jason_turner_cpp23_best_practices:57

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.error.exception_abi_no_exceptions
  when: abi_boundary == true or exceptions_disabled == true
  allow:
  - status_code_error_model
  require:
  - State why exceptions are unavailable or inappropriate.
  - Keep error propagation explicit.
```

#### Verification

```yaml
compiler_warnings:
- id: cpp.error_handling.error_model.verify.unreachable_code
  type: compiler_check
  applies_to:
  - error_propagation
  - resource_lifetime
  severity: warning
  check: unreachable code
llm_self_check:
- id: cpp.error_handling.error_model.verify.error_model_review
  type: llm_self_check
  applies_to:
  - error_propagation
  - resource_lifetime
  severity: advisory
  prompt: Review whether recoverable failures are represented consistently and visibly.
```

#### Effective rule examples

```yaml
api_error_model:
  task_context:
    language: cpp
    designing_api: true
  effective_rules:
    soft:
    - Make recoverable failure visible to callers.
    - Mark recoverable result values nodiscard when ignored errors would be bugs.
```

#### Authoring notes

- This skill does not mandate exceptions; it mandates an explicit and consistent failure model.
