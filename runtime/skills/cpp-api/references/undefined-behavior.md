### C++ Undefined Behavior Safety

Hard safety policy preventing undefined behavior and invalid object use in C++ output.

Module `cpp.safety.undefined_behavior` · 1.0.0 · adapted from `skills/domain/cpp/safety/undefined_behavior.skill.yaml` (Apache-2.0).

#### Avoid undefined behavior

`cpp.ub.no_undefined_behavior` · **hard**

- **when**: `language == "cpp"`
- **must_not**: Avoid undefined behavior in generated or modified C++ code.
- **target**: `undefined_behavior`
- **action**: `forbid`
- **rationale**: Output that relies on undefined behavior cannot be considered correct or portable.

#### Do not access objects outside their valid lifetime

`cpp.ub.no_invalid_lifetime_access` · **hard**

- **when**: `language == "cpp"`
- **must_not**: Do not access objects outside their valid lifetime.
- **target**: `resource_lifetime`
- **action**: `forbid`
- **rationale**: Lifetime violations are a primary source of memory safety failures.

#### Avoid invalid casts

`cpp.ub.no_invalid_cast` · **hard**

- **when**: `language == "cpp"`
- **must_not**: Avoid invalid casts that break object lifetime, aliasing, or type safety.
- **target**: `type_safety`
- **action**: `forbid`
- **rationale**: Casts that violate object type, alignment, or lifetime rules create undefined behavior.
- **unless**: `low_level_boundary == true`
- **require**:
  - If a low-level cast or intrinsic is required, justify the boundary and preserve defined behavior.
  - Do not use low-level casts to bypass ownership, lifetime, or aliasing rules.

#### Do not rely on null this or null reference checks

`cpp.ub.no_null_this_or_reference_checks` · **hard**

- **when**: `language == "cpp"`
- **must_not**: Do not rely on checks for this being null or a reference denoting null.
- **target**: `undefined_behavior`
- **action**: `forbid`
- **rationale**: Calling a member on a null object or forming a null reference is already outside the valid object model; optimizers may remove such checks.

#### Guard signed integer overflow when it can occur

`cpp.ub.guard_signed_overflow` · **soft**

- **when**: `language == "cpp"`
- **should**: Guard signed arithmetic when overflow can occur or would affect correctness.
- **target**: `undefined_behavior`
- **action**: `recommend`
- **rationale**: Arithmetic with untrusted or extreme values should either use checked logic or a wider/unsigned model.

#### Avoid use-after-move unless the moved-from state is explicitly valid

`cpp.ub.use_after_move_only_when_valid` · **soft**

- **when**: `language == "cpp"`
- **should_not**: Avoid using moved-from objects unless the moved-from state is explicitly valid for the operation.
- **target**: `resource_lifetime`
- **action**: `discourage`
- **rationale**: Moved-from objects should be reassigned, destroyed, or used only through documented valid operations.

#### Initialize non-const non-auto values

`cpp.ub.initialize_non_const_non_auto_values` · **soft**

- **when**: `language == "cpp"`
- **should**: Initialize non-const, non-auto local values before use.
- **target**: `undefined_behavior`
- **action**: `recommend`
- **rationale**: Reading an uninitialized object can invoke undefined behavior and may be missed by compilers without the right warnings or optimization level.

#### Avoid default switch labels when exhaustiveness should be checked

`cpp.ub.avoid_default_switch_when_exhaustiveness_matters` · **soft**

- **when**: `language == "cpp" and enum_exhaustiveness_required == true`
- **should_not**: Avoid a default label in switches over closed enumerations when compiler diagnostics should catch newly added enumerators.
- **target**: `undefined_behavior`
- **action**: `discourage`
- **rationale**: Omitting default lets compiler warnings report unhandled enumeration values while explicit fallbacks can remain visible after the switch.

#### Prefer safety over performance by default

`cpp.ub.preference_safety_first` · **preference**

- **when**: `language == "cpp"`
- **prefer**: `safety`
- **over**:
  - performance
- **target**: `undefined_behavior`
- **action**: `prefer`
- **rationale**: Performance tradeoffs must not weaken correctness or defined behavior unless a valid exception is justified.

#### Sources

- cpp_core_guidelines:P.8
- cpp_core_guidelines:ES.65
- cpp_core_guidelines:ES.100
- cpp_core_guidelines:Type.4
- jason_turner_cpp23_best_practices:11
- jason_turner_cpp23_best_practices:12
- jason_turner_cpp23_best_practices:13
- jason_turner_cpp23_best_practices:46
- jason_turner_cpp23_best_practices:53

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.ub.exception_low_level_boundary
  when: low_level_boundary == true
  allow:
  - low_level_cast_with_invariant
  require:
  - State the representation or ABI invariant.
  - Keep the unsafe operation isolated.
  - Provide a safer wrapper for ordinary callers.
```

#### Verification

```yaml
static_checks:
- id: cpp.safety.undefined_behavior.verify.cppcoreguidelines_pro_type_reinterpret_cast
  type: static_analysis
  applies_to:
  - resource_lifetime
  - type_safety
  - undefined_behavior
  severity: warning
  check: cppcoreguidelines-pro-type-reinterpret-cast
sanitizers:
- id: cpp.safety.undefined_behavior.verify.undefined_behavior_sanitizer
  type: sanitizer
  applies_to:
  - resource_lifetime
  - type_safety
  - undefined_behavior
  severity: error
  tool: undefined_behavior_sanitizer
- id: cpp.safety.undefined_behavior.verify.address_sanitizer
  type: sanitizer
  applies_to:
  - resource_lifetime
  - type_safety
  - undefined_behavior
  severity: error
  tool: address_sanitizer
llm_self_check:
- id: cpp.safety.undefined_behavior.verify.undefined_behavior_review
  type: llm_self_check
  applies_to:
  - resource_lifetime
  - type_safety
  - undefined_behavior
  severity: advisory
  prompt: Check whether resource and object lifetimes are clear and exception-safe.
```

#### Effective rule examples

```yaml
safe_generation:
  task_context:
    language: cpp
    task_type: write_code
  effective_rules:
    hard:
    - Avoid undefined behavior and invalid object lifetime access.
    - Do not rely on null this or null reference checks.
```

#### Authoring notes

- Keep this skill strict; exceptions belong at low-level boundaries with explicit invariants.
