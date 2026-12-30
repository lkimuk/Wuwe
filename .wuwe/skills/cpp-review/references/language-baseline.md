### C++ Core Baseline

Minimal baseline activation policy for modern C++ tasks.

Module `cpp.core.baseline` · 1.0.0 · adapted from `skills/domain/cpp/base/language_baseline.skill.yaml` (Apache-2.0).

#### Use the selected modern C++ context

`cpp.core.require_modern_cpp_context` · **hard**

- **when**: `language == "cpp"`
- **must**: Use the selected modern C++ standard and project context when generating or modifying C++ code.
- **target**: `standard_availability`
- **action**: `require`
- **rationale**: Use modern C++ conventions for C++17 and later tasks.

#### Prefer standard library facilities first

`cpp.core.prefer_standard_library` · **soft**

- **when**: `language == "cpp"`
- **should**: Prefer standard-library facilities before custom utilities unless task context requires otherwise.
- **target**: `standard_availability`
- **action**: `recommend`
- **rationale**: Prefer the standard library before custom utilities unless task context requires otherwise.

#### Prefer clarity over cleverness

`cpp.core.preference.clarity_over_cleverness` · **preference**

- **when**: `language == "cpp"`
- **prefer**: `clarity`
- **over**:
  - cleverness
- **target**: `source_structure`
- **action**: `prefer`

#### Authoring notes

- Keep this baseline small; put safety, standard-version, and source-structure policy in dedicated C++ skills.
