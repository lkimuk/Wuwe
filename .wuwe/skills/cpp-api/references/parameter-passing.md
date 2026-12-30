### C++ Parameter Passing

Parameter passing policy for values, references, views, ownership types, and output parameters.

Module `cpp.api_design.parameter_passing` · 1.0.0 · adapted from `skills/domain/cpp/api_design/parameter_passing.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.api_design.interface_intent`.

#### Use value for cheap copyable types

`cpp.param.use_value_for_cheap_copy` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Pass cheap copyable values by value when ownership is not transferred and copying is inexpensive.
- **target**: `parameter_passing`
- **action**: `recommend`
- **rationale**: Small cheap values make ownership and mutation simple.

#### Use const reference for expensive objects when no better view type exists

`cpp.param.use_const_ref_when_no_view` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should**: Use const references for expensive read-only objects when no more precise view type exists.
- **target**: `parameter_passing`
- **action**: `recommend`
- **rationale**: const reference avoids copies while preserving read-only intent when a vocabulary view is not appropriate.

#### Use std::string_view for read-only string-like input in C++17+

`cpp.param.use_string_view_for_read_only_string_cpp17` · **soft**

- **when**: `language == "cpp" and standard >= 17 and parameter_kind == "read_only_string" and ownership_required == false`
- **should**: Prefer std::string_view for non-owning read-only string-like input in C++17 and later.
- **target**: `string_parameter`
- **action**: `recommend`
- **rationale**: std::string_view communicates non-owning string observation without requiring a specific string owner.
- **unless**: `abi_boundary == true or c_api_boundary == true or null_terminated_required == true or legacy_interface_required == true`
- **require**:
  - If const char* or another lower-level string form is used, explain the ABI, C API, null-termination, or legacy requirement.
  - Keep lower-level string forms at the boundary and convert internally when practical.

#### Use std::span for non-owning contiguous range input in C++20+

`cpp.param.use_span_for_contiguous_range_cpp20` · **soft**

- **when**: `language == "cpp" and standard >= 20 and parameter_kind == "contiguous_range" and ownership_required == false`
- **should**: Prefer std::span for non-owning contiguous range input in C++20 and later.
- **target**: `contiguous_range_parameter`
- **action**: `recommend`
- **rationale**: std::span represents pointer plus extent as one non-owning range value.
- **unless**: `abi_boundary == true or c_api_boundary == true or legacy_interface_required == true`
- **require**:
  - If pointer-and-size is used instead of std::span, explain the ABI, C API, or legacy requirement.
  - Keep pointer-and-size forms at the boundary and preserve the extent invariant.

#### Avoid output parameters unless justified

`cpp.param.avoid_output_parameters` · **soft**

- **when**: `language == "cpp" and designing_api == true`
- **should_not**: Avoid output parameters unless an existing API, ABI boundary, or performance constraint justifies them.
- **target**: `parameter_passing`
- **action**: `discourage`
- **rationale**: Return values and structured results usually express output more clearly.
- **unless**: `abi_boundary == true or c_api_boundary == true`
- **require**:
  - If an output parameter is used, explain the ABI, C API, or performance constraint.
  - Prefer return values or structured results when the boundary constraint does not apply.

#### Prefer vocabulary parameter types over ad-hoc conventions

`cpp.param.preference_vocabulary_types` · **preference**

- **when**: `language == "cpp" and designing_api == true`
- **prefer**: `standard_vocabulary_type`
- **over**:
  - pointer_convention
- **target**: `parameter_passing`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:F.16
- cpp_core_guidelines:F.18
- cpp_core_guidelines:F.20
- cpp_core_guidelines:F.24

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.param.exception_abi_or_c_boundary
  when: abi_boundary == true or c_api_boundary == true
  allow:
  - raw_pointer_parameter
  - pointer_and_size
  - output_parameter
  require:
  - State the ABI or C boundary reason.
  - Convert to clearer internal types when possible.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.api_design.parameter_passing.verify.parameter_passing_review
  type: llm_self_check
  applies_to:
  - contiguous_range_parameter
  - parameter_passing
  - string_parameter
  severity: advisory
  prompt: Review parameter passing review for this skill.
- id: cpp.api_design.parameter_passing.verify.standard_version_idiom_review
  type: llm_self_check
  applies_to:
  - contiguous_range_parameter
  - parameter_passing
  - string_parameter
  severity: advisory
  prompt: Review standard-version idiom review for this skill.
```

#### Effective rule examples

```yaml
cpp17_string:
  task_context:
    language: cpp
    standard: 17
    parameter_kind: read_only_string
  effective_rules:
    soft:
    - Prefer std::string_view for read-only string-like input.
```

#### Authoring notes

- std::string_view is string-like input; std::span is contiguous range input.
