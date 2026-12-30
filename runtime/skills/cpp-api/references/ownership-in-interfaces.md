### C++ Ownership In Interfaces

Interface ownership policy for unique ownership, shared ownership, borrowing, and nullability.

Module `cpp.api_design.ownership_in_interfaces` · 1.0.0 · adapted from `skills/domain/cpp/api_design/ownership_in_interfaces.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.safety.ownership_and_lifetime`, `cpp.api_design.interface_intent`.

#### Make ownership transfer explicit

`cpp.api.owner.make_transfer_explicit` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Make ownership transfer explicit in the function signature or return type.
- **target**: `ownership_transfer`
- **action**: `recommend`
- **rationale**: Callers and callees should not infer ownership from naming or comments.

#### Use unique_ptr for exclusive ownership transfer

`cpp.api.owner.unique_for_exclusive_transfer` · **soft**

- **when**: `language == "cpp" and ownership_required == true`
- **should**: Use std::unique_ptr when an interface transfers exclusive ownership.
- **target**: `ownership_transfer`
- **action**: `recommend`
- **rationale**: unique_ptr expresses single ownership transfer directly.
- **unless**: `legacy_interface_required == true`
- **require**:
  - If a legacy interface prevents std::unique_ptr, document the ownership transfer contract explicitly.
  - Avoid raw owning pointers outside the legacy boundary.

#### Use shared_ptr only for shared ownership

`cpp.api.owner.shared_only_for_shared_ownership` · **soft**

- **when**: `language == "cpp"`
- **should_not**: Do not use std::shared_ptr unless the interface genuinely shares ownership.
- **target**: `ownership`
- **action**: `discourage`
- **rationale**: shared_ptr should not be used merely for optionality or borrowing.

#### Use raw pointer or reference only for non-owning access

`cpp.api.owner.raw_for_non_owning_only` · **soft**

- **when**: `language == "cpp"`
- **should**: Use raw pointers or references only for non-owning access, with nullability made explicit when relevant.
- **target**: `ownership`
- **action**: `recommend`
- **rationale**: Raw access should not imply ownership.
- **unless**: `legacy_interface_required == true`
- **require**:
  - If legacy code requires a raw owning form, document ownership and cleanup responsibility at the boundary.
  - Prefer non-owning raw pointers or references only when ownership is not transferred.

#### Avoid raw pointer returns with unclear ownership

`cpp.api.owner.avoid_raw_pointer_returns` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should_not**: Avoid returning raw pointers when ownership, optionality, array extent, or cleanup responsibility would be unclear to the caller.
- **target**: `ownership`
- **action**: `discourage`
- **rationale**: Return values, references, optional-like results, smart pointers, or explicit non-owning wrappers make ownership and nullability easier to review.
- **unless**: `abi_boundary == true or c_api_boundary == true or legacy_interface_required == true`
- **require**:
  - If a raw pointer return is required at a boundary, state whether it is owning, borrowed, nullable, single-object, or range-like.
  - Keep boundary raw pointers localized behind clearer internal APIs when practical.

#### Document or encode nullability

`cpp.api.owner.encode_nullability` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Make nullable parameters and return values explicit through type choice, naming, or documented contract.
- **target**: `interface_intent`
- **action**: `recommend`
- **rationale**: Optional pointer-like access must make null validity clear.

#### Prefer exclusive ownership unless sharing is required

`cpp.api.owner.preference_unique_over_shared` · **preference**

- **when**: `language == "cpp"`
- **prefer**: `exclusive_ownership`
- **over**:
  - shared_ownership
- **target**: `ownership`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:F.7
- cpp_core_guidelines:R.30
- cpp_core_guidelines:R.32
- cpp_core_guidelines:R.34
- jason_turner_cpp23_best_practices:33

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.api.owner.exception_legacy_api
  when: legacy_interface_required == true
  allow:
  - legacy_ownership_convention
  require:
  - Preserve legacy compatibility.
  - Add wrapper documentation or adapter types where practical.
```

#### Verification

```yaml
static_checks:
- id: cpp.api_design.ownership_in_interfaces.verify.cppcoreguidelines_owning_memory
  type: static_analysis
  applies_to:
  - interface_intent
  - ownership
  - ownership_transfer
  severity: warning
  check: cppcoreguidelines-owning-memory
llm_self_check:
- id: cpp.api_design.ownership_in_interfaces.verify.ownership_clarity_review
  type: llm_self_check
  applies_to:
  - interface_intent
  - ownership
  - ownership_transfer
  severity: advisory
  prompt: Check whether interface intent is expressed through types rather than comments alone.
- id: cpp.api_design.ownership_in_interfaces.verify.interface_intent_review
  type: llm_self_check
  applies_to:
  - interface_intent
  - ownership
  - ownership_transfer
  severity: advisory
  prompt: Check whether interface intent is expressed through types rather than comments alone.
```

#### Effective rule examples

```yaml
ownership_api:
  task_context:
    language: cpp
    designing_api: true
  effective_rules:
    soft:
    - Use unique_ptr only when exclusive ownership transfer is intended.
    - Avoid raw pointer returns with unclear ownership.
```

#### Authoring notes

- This skill handles ownership in signatures; lifetime safety remains enforced by the safety skill.
