### C++ Source File Organization

Source organization skill for self-contained headers, include hygiene, and initialization clarity.

Module `cpp.source_structure.source_file_organization` · 1.0.0 · adapted from `skills/domain/cpp/source_structure/source_file_organization.skill.yaml` (Apache-2.0).

#### Keep headers self-contained

`cpp.source.headers_self_contained` · **soft**

- **when**: `language == "cpp"`
- **should**: Keep headers self-contained so they can be included independently.
- **target**: `source_structure`
- **action**: `recommend`
- **rationale**: A header should include what it needs so users can include it reliably.

#### Avoid unnecessary includes

`cpp.source.avoid_unnecessary_includes` · **soft**

- **when**: `language == "cpp"`
- **should_not**: Avoid unnecessary includes; include only what the interface or implementation requires.
- **target**: `source_structure`
- **action**: `discourage`
- **rationale**: Include hygiene reduces build cost and accidental coupling.
- **unless**: `header_only_library == true`
- **require**:
  - For header-only code, include only what the public template or inline implementation requires.

#### Prefer forward declarations where appropriate

`cpp.source.prefer_forward_declarations` · **soft**

- **when**: `language == "cpp"`
- **should**: Prefer forward declarations when they are sufficient and do not obscure the interface.
- **target**: `source_structure`
- **action**: `recommend`
- **rationale**: Forward declarations can reduce dependencies when complete types are not required.

#### Separate interface and implementation when it improves clarity

`cpp.source.separate_interface_when_clearer` · **soft**

- **when**: `language == "cpp"`
- **should**: Separate interface and implementation when it improves clarity or build hygiene.
- **target**: `source_structure`
- **action**: `recommend`
- **rationale**: File organization should help users identify the public contract.
- **unless**: `header_only_library == true`
- **require**:
  - If a header-only design is required, keep dependencies minimal and initialization order explicit.

#### Avoid hidden global initialization dependencies

`cpp.source.avoid_hidden_global_initialization` · **soft**

- **when**: `language == "cpp"`
- **should_not**: Avoid hidden global initialization dependencies across translation units.
- **target**: `source_structure`
- **action**: `discourage`
- **rationale**: Initialization order dependencies are fragile across translation units.

#### Prefer module interfaces when the project supports modules

`cpp.source.prefer_module_interfaces_when_project_supports_modules` · **soft**

- **when**: `language == "cpp" and standard >= 20 and module_interface == true`
- **should**: Prefer module interfaces for exported C++ APIs when the project build and toolchain support modules.
- **target**: `source_structure`
- **action**: `recommend`
- **unless**: `modules_unavailable == true or legacy_include_model_required == true`
- **require**:
  - If headers remain the interface form, explain the build, toolchain, portability, or legacy constraint.
- **rationale**: Modules can reduce repeated parsing and make exported API surfaces more explicit when available.

#### Use inline constexpr for header global constants

`cpp.source.use_inline_constexpr_for_header_globals` · **soft**

- **when**: `language == "cpp" and standard >= 17 and header_global_constant == true`
- **should**: Prefer inline constexpr for global constants defined in headers.
- **target**: `source_structure`
- **action**: `recommend`
- **rationale**: inline constexpr avoids per-translation-unit static duplicates while keeping immutable header constants explicit.

#### Place constexpr interfaces where consumers can use them

`cpp.source.place_constexpr_interfaces_where_consumers_can_use_them` · **soft**

- **when**: `language == "cpp" and compile_time_evaluation_intended == true`
- **should**: Place constexpr-capable pure interface functions in the visible interface unit when consumers are expected to use them in constant evaluation.
- **target**: `source_structure`
- **action**: `recommend`
- **rationale**: Constant-evaluation APIs must be visible to consumers while preserving source organization and build boundaries.

#### Prefer minimal source dependencies

`cpp.source.preference_minimal_dependency` · **preference**

- **when**: `language == "cpp"`
- **prefer**: `minimal_include_dependency`
- **over**:
  - broad_include_dependency
- **target**: `source_structure`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:SF.1
- cpp_core_guidelines:SF.8
- cpp_core_guidelines:SF.10
- cpp_core_guidelines:I.22
- jason_turner_cpp23_best_practices:30
- jason_turner_cpp23_best_practices:31
- jason_turner_cpp23_best_practices:43
- jason_turner_cpp23_best_practices:44

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.source.exception_unity_build_or_header_only
  when: header_only_library == true
  allow:
  - header_implementation
  require:
  - Keep dependencies explicit.
  - Avoid hidden global initialization dependencies.
```

#### Verification

```yaml
static_checks:
- id: cpp.source_structure.source_file_organization.verify.readability_include_order
  type: static_analysis
  applies_to:
  - source_structure
  severity: warning
  check: readability-include-order
llm_self_check:
- id: cpp.source_structure.source_file_organization.verify.source_structure_review
  type: llm_self_check
  applies_to:
  - source_structure
  severity: advisory
  prompt: Review include hygiene, self-contained headers, and initialization dependencies.
```

#### Effective rule examples

```yaml
code_review:
  task_context:
    language: cpp
    task_type: review_code
  effective_rules:
    soft:
    - Keep headers self-contained and avoid unnecessary includes.
    - Prefer module interfaces when the project supports modules.
```

#### Authoring notes

- Source structure rules should remain recommendations unless they affect correctness or build portability.
