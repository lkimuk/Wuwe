### C++17 Best Practices

C++17 idiom skill for vocabulary types, filesystem, optional values, closed alternatives, and scoped control flow.

Module `cpp.standard.cpp17.best_practices` · 1.0.0 · adapted from `skills/domain/cpp/standard/cpp17_best_practices.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.standard.standard_availability`.

#### Prefer std::string_view for read-only string parameters

`cpp17.prefer_string_view_for_read_only_string_parameters` · **soft**

- **when**: `language == "cpp" and standard >= 17 and parameter_kind == "read_only_string" and ownership_required == false`
- **should**: Treat std::string_view as the C++17 standard vocabulary type for non-owning read-only string-like input.
- **target**: `string_parameter`
- **action**: `recommend`
- **unless**: `abi_boundary == true or c_api_boundary == true or null_terminated_required == true or legacy_interface_required == true`
- **require**:
  - If const char* is used, justify null-termination, ABI, C API, or legacy requirements.
- **rationale**: std::string_view represents non-owning string-like input; it is not a general range type.

#### Prefer std::optional for normal absence

`cpp17.prefer_optional_for_normal_absence` · **soft**

- **when**: `language == "cpp" and standard >= 17 and value_may_be_absent == true and absence_is_not_error == true`
- **should**: Prefer std::optional for normal absence when absence is not an error.
- **target**: `api_design`
- **action**: `recommend`
- **rationale**: optional makes normal absence explicit without sentinel values.

#### Prefer std::variant for closed alternatives

`cpp17.prefer_variant_for_closed_alternatives` · **soft**

- **when**: `language == "cpp" and standard >= 17 and alternatives_are_closed == true`
- **should**: Prefer std::variant for closed alternatives that are known at compile time.
- **target**: `type_safety`
- **action**: `recommend`
- **rationale**: variant models closed alternatives without open inheritance or manual tags.

#### Prefer std::filesystem for path operations

`cpp17.prefer_filesystem_for_paths` · **soft**

- **when**: `language == "cpp" and standard >= 17 and operation_involves_filesystem_path == true`
- **should**: Prefer std::filesystem for portable path operations in C++17 and later.
- **target**: `standard_availability`
- **action**: `recommend`
- **rationale**: filesystem provides portable path vocabulary and operations.

#### Prefer if/switch initializer for limited-scope temporaries

`cpp17.prefer_if_switch_initializer` · **soft**

- **when**: `language == "cpp" and standard >= 17 and temporary_needed_only_for_condition == true`
- **should**: Prefer if or switch initializers for temporaries whose lifetime should be limited to the condition.
- **target**: `source_structure`
- **action**: `recommend`
- **rationale**: Initializers reduce variable scope and clarify lifetime.

#### Prefer C++17 vocabulary types over ad-hoc conventions

`cpp17.preference_modern_vocabulary_types` · **preference**

- **when**: `language == "cpp" and standard >= 17`
- **prefer**: `cxx17_vocabulary_type`
- **over**:
  - ad_hoc_convention
- **target**: `api_design`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:F.16
- cpp_core_guidelines:F.21
- cpp_core_guidelines:SL.str.2
- cpp_core_guidelines:Enum.5

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp17.exception_abi_or_legacy_interface
  when: abi_boundary == true or c_api_boundary == true or legacy_interface_required == true
  allow:
  - legacy_parameter_type
  require:
  - Explain the boundary or compatibility requirement.
  - Convert to modern vocabulary types internally when practical.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.standard.cpp17.best_practices.verify.standard_version_idiom_review
  type: llm_self_check
  applies_to:
  - api_design
  - source_structure
  - standard_availability
  severity: advisory
  prompt: Review standard-version idiom review for this skill.
- id: cpp.standard.cpp17.best_practices.verify.interface_intent_review
  type: llm_self_check
  applies_to:
  - api_design
  - source_structure
  - standard_availability
  severity: advisory
  prompt: Review interface intent review for this skill.
```

#### Effective rule examples

```yaml
cpp17_string_view_task:
  task_context:
    language: cpp
    standard: 17
    parameter_kind: read_only_string
  effective_rules:
    soft:
    - Prefer std::string_view for read-only string-like input.
```

#### Authoring notes

- Do not recommend std::span for string-like input; std::string_view carries string intent.
