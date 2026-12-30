### C++ Type Safety

Type-safety policy for casts, conversions, enums, and type-expressive C++ design.

Module `cpp.safety.type_safety` · 1.0.0 · adapted from `skills/domain/cpp/safety/type_safety.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.safety.undefined_behavior`.

#### Avoid unsafe casts

`cpp.type.no_unsafe_cast` · **hard**

- **when**: `language == "cpp"`
- **must_not**: Avoid unsafe casts that bypass the C++ type system or object lifetime rules.
- **target**: `type_safety`
- **action**: `forbid`
- **rationale**: Casts that bypass the type system must not be used to make invalid code compile.
- **unless**: `abi_boundary == true`
- **require**:
  - If a cast is required at an ABI boundary, justify it and preserve object lifetime and aliasing rules.

#### Prefer type-safe abstractions

`cpp.type.prefer_type_safe_abstractions` · **soft**

- **when**: `language == "cpp"`
- **should**: Prefer type-safe abstractions that encode domain meaning instead of primitive conventions.
- **target**: `type_safety`
- **action**: `recommend`
- **rationale**: Strong types, variants, optionals, and enums make invalid states harder to express.

#### Avoid narrowing conversions unless explicit and justified

`cpp.type.avoid_narrowing_without_justification` · **soft**

- **when**: `language == "cpp"`
- **should_not**: Avoid narrowing conversions unless they are explicit and justified.
- **target**: `type_safety`
- **action**: `discourage`
- **rationale**: Narrowing can silently lose information and should be visible at the conversion site.
- **unless**: `abi_boundary == true`
- **require**:
  - If narrowing is required at an ABI boundary, make the conversion explicit and justify the range assumption.

#### Prefer scoped enum where appropriate

`cpp.type.prefer_scoped_enum` · **soft**

- **when**: `language == "cpp"`
- **should**: Prefer scoped enums when enumerators should not leak into the surrounding scope.
- **target**: `type_safety`
- **action**: `recommend`
- **rationale**: Scoped enums avoid implicit integer conversions and name leakage.

#### Avoid boolean trap parameters in interfaces

`cpp.type.avoid_boolean_trap_parameters` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should_not**: Avoid boolean parameters whose meaning is unclear at the call site or easy to swap with another boolean.
- **target**: `interface_intent`
- **action**: `discourage`
- **rationale**: Scoped enums, named option types, or domain-specific types make calls more self-documenting and harder to misuse.

#### Prevent easily swappable same-type parameters

`cpp.type.prevent_easily_swappable_parameters` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Use stronger domain types or grouped value objects when adjacent same-typed parameters are easy to pass in the wrong order.
- **target**: `interface_intent`
- **action**: `recommend`
- **rationale**: Stronger types make accidental parameter transposition visible to the compiler or at the call site.

#### Prefer domain-specific types over primitive conventions

`cpp.type.preference_domain_types` · **preference**

- **when**: `language == "cpp"`
- **prefer**: `domain_specific_type`
- **over**:
  - primitive_convention
- **target**: `interface_intent`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:Type.1
- cpp_core_guidelines:Type.2
- cpp_core_guidelines:ES.46
- cpp_core_guidelines:Enum.3
- jason_turner_cpp23_best_practices:28
- jason_turner_cpp23_best_practices:54

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.type.exception_abi_boundary
  when: abi_boundary == true
  allow:
  - narrow_abi_type
  - legacy_enum
  require:
  - Keep conversion at the boundary.
  - Validate range or representation assumptions.
```

#### Verification

```yaml
static_checks:
- id: cpp.safety.type_safety.verify.cppcoreguidelines_pro_type_reinterpret_cast
  type: static_analysis
  applies_to:
  - interface_intent
  - type_safety
  severity: warning
  check: cppcoreguidelines-pro-type-reinterpret-cast
compiler_warnings:
- id: cpp.safety.type_safety.verify.narrowing_conversion_warnings
  type: compiler_check
  applies_to:
  - interface_intent
  - type_safety
  severity: warning
  check: narrowing conversion warnings
llm_self_check:
- id: cpp.safety.type_safety.verify.type_safety_review
  type: llm_self_check
  applies_to:
  - interface_intent
  - type_safety
  severity: advisory
  prompt: Check whether interface intent is expressed through types rather than comments alone.
```

#### Effective rule examples

```yaml
type_review:
  task_context:
    language: cpp
    task_type: review_code
  effective_rules:
    soft:
    - Avoid narrowing conversions unless explicit and justified.
    - Prefer domain-specific types over primitive conventions when values have distinct meanings.
```

#### Authoring notes

- Treat casts as design pressure; prefer making the intended type relationship explicit.
