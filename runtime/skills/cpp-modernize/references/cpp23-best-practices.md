### C++23 Best Practices

C++23 idiom skill for standard library modules, print facilities, C++23 range views, bind_back, unreachable, and expanded constexpr use.

Module `cpp.standard.cpp23.best_practices` · 1.0.0 · adapted from `skills/domain/cpp/standard/cpp23_best_practices.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.standard.cpp20.best_practices`, `cpp.standard.standard_availability`, `cpp.source_structure.source_file_organization`, `cpp.safety.undefined_behavior`.

#### Prefer import std when C++23 standard library modules are available

`cpp23.prefer_import_std_when_modules_are_available` · **soft**

- **when**: `language == "cpp" and standard >= 23 and module_interface == true`
- **should**: Prefer C++23 standard library modules, such as import std, when the project toolchain supports them.
- **target**: `source_structure`
- **action**: `recommend`
- **unless**: `modules_unavailable == true or legacy_include_model_required == true`
- **require**:
  - If modules are not used in C++23 code, explain the toolchain, build, portability, or legacy include constraint.
- **rationale**: Standard library modules reduce repeated parsing and make module-based interfaces practical when toolchain support is present.

#### Export module overload sets consistently

`cpp23.export_module_overloads_consistently` · **soft**

- **when**: `language == "cpp" and standard >= 23 and module_interface == true`
- **should**: Export overload sets consistently from module interfaces so visible overload resolution matches the intended API.
- **target**: `source_structure`
- **action**: `recommend`
- **rationale**: Partially exported overload sets can silently select a different overload from the one callers would expect.

#### Prefer std::print and std::println for formatted output

`cpp23.prefer_print_for_formatted_output` · **soft**

- **when**: `language == "cpp" and standard >= 23 and formatting_output == true`
- **should**: Prefer std::print or std::println for formatted output in C++23 when formatted output is needed.
- **target**: `standard_availability`
- **action**: `recommend`
- **unless**: `logging_framework_required == true or low_level_io_boundary == true`
- **require**:
  - If printf, iostream formatting, or a framework-specific output path is used, keep the choice consistent with the project output policy.
- **rationale**: The C++23 print facilities provide standard, type-safe formatted output.

#### Prefer C++23 range views when they directly express the operation

`cpp23.prefer_standard_range_views_when_clear` · **soft**

- **when**: `language == "cpp" and standard >= 23 and range_operation == true`
- **should**: Prefer C++23 standard range views when they directly express the range operation without obscuring lifetime, complexity, or performance.
- **target**: `standard_availability`
- **action**: `recommend`
- **rationale**: Views such as zip, enumerate, chunk, slide, adjacent, and stride can replace hand-written indexing when their semantics match the task.

#### Use std::unreachable only with a proven invariant

`cpp23.use_unreachable_only_with_proven_invariant` · **soft**

- **when**: `language == "cpp" and standard >= 23`
- **should_not**: Avoid std::unreachable unless execution is proven impossible by a clear invariant.
- **target**: `undefined_behavior`
- **action**: `discourage`
- **require**:
  - State the invariant that makes the path unreachable.
  - Prefer compiler warnings, exhaustive handling, or explicit error handling when reachability is uncertain.
- **rationale**: std::unreachable invokes undefined behavior if control reaches it.

#### Consider std::bind_back for simple trailing argument binding

`cpp23.consider_bind_back_over_bind_for_simple_binding` · **soft**

- **when**: `language == "cpp" and standard >= 23 and callable_binding_required == true`
- **should**: Consider std::bind_back for simple trailing argument binding, while preferring lambdas when they express captures and argument order more clearly.
- **target**: `standard_availability`
- **action**: `recommend`
- **rationale**: bind_back is a narrower C++23 facility than std::bind, but lambdas often remain clearer and more optimizable.

#### Prefer the most precise C++23 facility available

`cpp23.preference_precise_modern_facility` · **preference**

- **when**: `language == "cpp" and standard >= 23`
- **prefer**: `precise_cxx23_facility`
- **over**:
  - legacy_idiom
  - ad_hoc_convention
- **target**: `standard_availability`
- **action**: `prefer`

#### Sources

- jason_turner_cpp23_best_practices:30
- jason_turner_cpp23_best_practices:31
- jason_turner_cpp23_best_practices:42
- jason_turner_cpp23_best_practices:43
- jason_turner_cpp23_best_practices:48
- jason_turner_cpp23_best_practices:53
- jason_turner_cpp23_best_practices:59

#### Source notes

- Source references are traceability anchors only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp23.exception_toolchain_or_portability
  when: modules_unavailable == true or legacy_include_model_required == true
  allow:
  - legacy_include_model
  - pre_cpp23_output_idiom
  require:
  - Explain the toolchain, portability, build, or legacy constraint.
  - Keep C++23-specific assumptions out of portable boundaries.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.standard.cpp23.best_practices.verify.standard_version_idiom_review
  type: llm_self_check
  applies_to:
  - standard_availability
  - source_structure
  - undefined_behavior
  severity: advisory
  prompt: Review whether the C++23 facility is available in the selected toolchain and whether a version-specific fallback or exception is needed.
- id: cpp.standard.cpp23.best_practices.verify_module_export_review
  type: llm_self_check
  applies_to:
  - source_structure
  severity: advisory
  prompt: Check module interfaces for partially exported overload sets or hidden declarations that could alter overload resolution for callers.
```

#### Effective rule examples

```yaml
cpp23_module_api:
  task_context:
    language: cpp
    standard: 23
    module_interface: true
  effective_rules:
    soft:
    - Prefer import std when the project toolchain supports C++23 standard library modules.
    - Export overload sets consistently from module interfaces.
```

#### Authoring notes

- Keep this skill limited to C++23-specific facilities and C++23-specific standard-library idioms.
- General API, safety, allocation, and template guidance belongs in the corresponding domain skills.
