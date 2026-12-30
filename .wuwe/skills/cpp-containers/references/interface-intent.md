### C++ Interface Intent

API design skill for expressing ownership, borrowing, mutation, and domain intent through C++ types.

Module `cpp.api_design.interface_intent` · 1.0.0 · adapted from `skills/domain/cpp/api_design/interface_intent.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.safety.ownership_and_lifetime`.

#### Make interfaces hard to misuse

`cpp.api.intent.make_interfaces_hard_to_misuse` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Shape public interfaces so common misuse is difficult or visible at the call site.
- **target**: `api_design`
- **action**: `recommend`
- **rationale**: A good interface prevents callers from accidentally choosing invalid argument order, ownership, lifetime, or failure-handling semantics.

#### Avoid APIs where ordinary misuse invokes undefined behavior

`cpp.api.intent.avoid_misuse_that_invokes_ub` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Prefer API shapes where likely misuse is rejected, visible, or recoverable instead of immediately invoking undefined behavior.
- **target**: `api_design`
- **action**: `recommend`
- **rationale**: Public and internal callers both benefit when invalid inputs are modeled by types, checked contracts, or explicit preconditions.

#### Express interface intent through types

`cpp.api.intent.express_with_types` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Express interface ownership, borrowing, mutation, nullability, and domain intent through C++ types.
- **target**: `interface_intent`
- **action**: `recommend`
- **rationale**: Callers should understand ownership, mutation, optionality, and lifetime from the signature.

#### Avoid APIs that require lifetime or ownership inference from comments

`cpp.api.intent.avoid_comment_only_contract` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should_not**: Avoid APIs that require callers to infer lifetime or ownership semantics only from comments.
- **target**: `api_design`
- **action**: `discourage`
- **rationale**: Comments are useful, but core API contracts should be encoded in types when practical.

#### Prefer standard view and value types when available

`cpp.api.intent.prefer_standard_view_value_types` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Prefer standard view or value types when they accurately express the interface contract.
- **target**: `interface_intent`
- **action**: `recommend`
- **rationale**: Standard vocabulary types are recognizable and reduce custom convention.
- **unless**: `abi_boundary == true`
- **require**:
  - If ABI constraints prevent vocabulary types at the boundary, explain the ABI requirement.
  - Keep boundary-specific forms localized and convert to clearer internal types when practical.

#### Use nodiscard for important non-error results

`cpp.api.intent.use_nodiscard_for_non_error_important_results` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Use [[nodiscard]] on non-error functions, result types, or constructors whose ignored value likely indicates a bug or resource misuse.
- **target**: `interface_intent`
- **action**: `recommend`
- **rationale**: General API results that carry important non-error intent should not be silently discarded; error-bearing results are handled by the error model skill.

#### Prefer explicit interface intent over implicit convention

`cpp.api.intent.preference_explicit_semantics` · **preference**

- **when**: `language == "cpp" and designing_api == true`
- **prefer**: `explicit_interface_intent`
- **over**:
  - implicit_convention
- **target**: `api_design`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:I.4
- cpp_core_guidelines:I.11
- cpp_core_guidelines:F.16
- cpp_core_guidelines:F.21
- jason_turner_cpp23_best_practices:25
- jason_turner_cpp23_best_practices:26
- jason_turner_cpp23_best_practices:29

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.api.intent.exception_stable_abi
  when: abi_boundary == true
  allow:
  - legacy_signature
  require:
  - Keep ABI-shaped types at the boundary.
  - Convert to clearer internal types where possible.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.api_design.interface_intent.verify.interface_intent_review
  type: llm_self_check
  applies_to:
  - api_design
  - interface_intent
  severity: advisory
  prompt: Review interface intent review for this skill.
- id: cpp.api_design.interface_intent.verify.ownership_clarity_review
  type: llm_self_check
  applies_to:
  - api_design
  - interface_intent
  severity: advisory
  prompt: Review ownership clarity review for this skill.
```

#### Effective rule examples

```yaml
library_api:
  task_context:
    language: cpp
    designing_api: true
  effective_rules:
    soft:
    - Make public interfaces hard to misuse.
    - Express ownership, borrowing, mutation, and lifetime intent through types.
```

#### Authoring notes

- Use this skill to make API contracts visible before selecting specific standard-version idioms.
