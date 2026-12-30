### Generic Duplication Extraction

Extracts duplicated logic when repeated code expresses the same responsibility and can be shared without adding harmful coupling.

Module `generic.refactoring.duplication_extraction` · 1.0.0 · adapted from `skills/generic/refactoring/duplication_extraction.skill.yaml` (Apache-2.0).

Prerequisites included here: `generic.code_quality.complexity_reduction`.

#### Extract common logic when responsibility is the same

`generic.duplication.extract_common_logic` · **soft**

- **when**: `artifact_type == "code" and duplicated_logic == true`
- **should**: Extract duplicated logic into a shared function, class, strategy, helper, or language-appropriate abstraction when the repeated code expresses the same responsibility.
- **target**: `duplication`
- **action**: `recommend`
- **rationale**: Repeated responsibility increases maintenance cost and makes future changes error-prone.

#### Do not extract incidental similarity

`generic.duplication.keep_incidental_similarity_local` · **soft**

- **when**: `artifact_type == "code"`
- **should_not**: Avoid extracting code only because it looks similar when the duplicated fragments represent different responsibilities or are likely to change independently.
- **target**: `duplication`
- **action**: `discourage`
- **rationale**: False abstraction can couple unrelated behavior and make future changes harder.

#### Prefer shared responsibility extraction over copy-paste maintenance

`generic.duplication.preference_shared_responsibility` · **preference**

- **when**: `artifact_type == "code" and duplicated_logic == true`
- **prefer**: `shared_responsibility_abstraction`
- **over**:
  - copy_paste_maintenance
- **target**: `duplication`
- **action**: `prefer`

#### Exceptions

```yaml
- id: generic.duplication.exception_readability_or_independent_change
  when: duplication_is_intentional_for_readability == true or abstraction_would_increase_complexity == true
  allow:
  - local_duplication
  require:
  - Explain why extraction would reduce clarity or introduce unnecessary coupling.
  - Keep duplicated code small and easy to compare.
```

#### Verification

```yaml
llm_self_check:
- id: generic.duplication.review_extraction_value
  type: llm_self_check
  applies_to:
  - duplication
  - abstraction
  severity: advisory
  prompt: Check whether duplicated logic represents the same responsibility and whether extraction reduces maintenance cost without creating false coupling.
```

#### Effective rule examples

```yaml
duplicated_logic:
  task_context:
    artifact_type: code
    duplicated_logic: true
  effective_rules:
    soft:
    - Extract duplicated logic when the repeated code expresses the same responsibility.
```
