### C++ Standard Availability

Hard guardrail preventing unavailable C++ standard library facilities and version-incompatible recommendations.

Module `cpp.standard.standard_availability` · 1.0.0 · adapted from `skills/domain/cpp/standard/standard_availability.skill.yaml` (Apache-2.0).

#### Do not use C++20-only facilities in C++17 tasks

`cpp.standard.no_cpp20_facility_in_cpp17` · **hard**

- **when**: `language == "cpp" and selected_standard_is_known == true and standard < 20`
- **must_not**: Do not use C++20-only facilities when the selected standard is C++17.
- **target**: `standard_availability`
- **action**: `forbid`
- **unless**: `polyfill_allowed == true or third_party_backport_allowed == true`
- **require**:
  - If a newer facility is suggested, provide an approved polyfill or C++17 fallback.
- **rationale**: Generated code must compile under the selected project standard.

#### Do not recommend unavailable standard-library facilities

`cpp.standard.no_unavailable_library_recommendation` · **hard**

- **when**: `language == "cpp" and selected_standard_is_known == true`
- **must_not**: Do not recommend standard-library facilities unavailable in the selected C++ standard.
- **target**: `standard_availability`
- **action**: `forbid`
- **unless**: `polyfill_allowed == true or third_party_backport_allowed == true`
- **require**:
  - Match recommendations to the selected C++ standard.
- **rationale**: Advice that cannot be used under the selected standard creates repair work.

#### Do not use C++23-only facilities before C++23

`cpp.standard.no_cpp23_facility_before_cpp23` · **hard**

- **when**: `language == "cpp" and selected_standard_is_known == true and standard < 23`
- **must_not**: Do not use C++23-only facilities when the selected standard is earlier than C++23.
- **target**: `standard_availability`
- **action**: `forbid`
- **unless**: `polyfill_allowed == true or third_party_backport_allowed == true`
- **require**:
  - If a C++23 facility is suggested, provide an approved polyfill or a fallback that compiles under the selected standard.
- **rationale**: C++23 modules, print facilities, range views, and other C++23-only facilities must not be assumed in earlier standards.

#### Provide version-appropriate fallbacks when useful

`cpp.standard.provide_version_appropriate_fallback` · **soft**

- **when**: `language == "cpp" and selected_standard_is_known == true`
- **should**: Provide a version-appropriate fallback when recommending a facility that may be unavailable.
- **target**: `standard_availability`
- **action**: `recommend`
- **rationale**: When modernizing across standards, include the fallback that actually compiles.

#### Prefer available standard facilities

`cpp.standard.preference_available_facility` · **preference**

- **when**: `language == "cpp" and selected_standard_is_known == true`
- **prefer**: `available_standard_facility`
- **over**:
  - unavailable_or_unapproved_facility
- **target**: `standard_availability`
- **action**: `prefer`

#### Sources

- cpp_reference:language_standard_versions
- cpp_core_guidelines:In.0

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.standard.exception_project_polyfill
  when: polyfill_allowed == true or third_party_backport_allowed == true
  allow:
  - backported_standard_facility
  require:
  - Name the approved polyfill or backport.
  - Keep fallback behavior clear.
```

#### Verification

```yaml
compiler_warnings:
- id: cpp.standard.standard_availability.verify.unavailable_standard_features
  type: compiler_check
  applies_to:
  - standard_availability
  severity: warning
  check: unavailable standard features
llm_self_check:
- id: cpp.standard.standard_availability.verify.standard_version_idiom_review
  type: llm_self_check
  applies_to:
  - standard_availability
  severity: advisory
  prompt: Verify that recommended facilities are available in the selected C++ standard.
```

#### Effective rule examples

```yaml
cpp17_task:
  task_context:
    language: cpp
    standard: 17
  effective_rules:
    hard:
    - Do not use C++20-only facilities unless an approved backport exists.
```

#### Authoring notes

- This skill is a hard guardrail; version-specific skills provide soft idiom recommendations.
