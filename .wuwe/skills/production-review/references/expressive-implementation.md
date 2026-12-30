### Generic Expressive Implementation

Prefers language-native, direct, and clear implementation constructs over verbose or ad-hoc code when clarity is preserved.

Module `generic.code_quality.expressive_implementation` · 1.0.0 · adapted from `skills/generic/code_quality/expressive_implementation.skill.yaml` (Apache-2.0).

Prerequisites included here: `generic.code_quality.complexity_reduction`.

#### Use clear language-native constructs

`generic.expression.use_language_native_constructs` · **soft**

- **when**: `artifact_type == "code" and refinement_requested == true`
- **should**: Use language-native constructs that express the operation directly when they preserve clarity, correctness, and maintainability.
- **target**: `implementation_expression`
- **action**: `recommend`
- **rationale**: Expressive constructs reduce boilerplate and make the intent easier to see.

#### Avoid clever expression that hides intent

`generic.expression.avoid_clever_expression` · **soft**

- **when**: `artifact_type == "code"`
- **should_not**: Avoid replacing straightforward code with terse or clever expressions that hide intent, obscure errors, or make debugging harder.
- **target**: `implementation_expression`
- **action**: `discourage`
- **rationale**: Concision is valuable only when it improves or preserves readability.

#### Prefer clear native expression over ad-hoc boilerplate

`generic.expression.preference_clear_native_expression` · **preference**

- **when**: `artifact_type == "code"`
- **prefer**: `clear_language_native_expression`
- **over**:
  - verbose_ad_hoc_boilerplate
- **target**: `implementation_expression`
- **action**: `prefer`

#### Exceptions

```yaml
- id: generic.expression.exception_explicit_steps_for_clarity
  when: user_requested_minimal_code == true or abstraction_would_increase_complexity == true
  allow:
  - explicit_step_by_step_code
  require:
  - Keep the explicit form easy to scan.
  - Avoid hiding important error handling or state changes.
```

#### Verification

```yaml
llm_self_check:
- id: generic.expression.review_clarity
  type: llm_self_check
  applies_to:
  - implementation_expression
  severity: advisory
  prompt: Check whether language-native constructs make the code clearer and whether any terse expression hides important intent or error handling.
```

#### Effective rule examples

```yaml
expressive_refinement:
  task_context:
    artifact_type: code
    refinement_requested: true
  effective_rules:
    soft:
    - Use language-native constructs that express the operation directly when they preserve clarity.
```
