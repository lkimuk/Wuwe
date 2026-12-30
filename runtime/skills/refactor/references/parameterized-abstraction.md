### Generic Parameterized Abstraction

Extracts shared structure with small variations into parameterized, strategy, or policy-style abstractions without binding to a specific programming language.

Module `generic.refactoring.parameterized_abstraction` · 1.0.0 · adapted from `skills/generic/refactoring/parameterized_abstraction.skill.yaml` (Apache-2.0).

Prerequisites included here: `generic.refactoring.duplication_extraction`.

#### Extract shared structure with explicit variation points

`generic.parameterized.extract_shared_structure` · **soft**

- **when**: `artifact_type == "code" and similar_logic_with_small_variation == true`
- **should**: Extract shared control flow or data flow into a parameterized abstraction when multiple implementations differ only in a small number of decisions.
- **target**: `parameterized_abstraction`
- **action**: `recommend`
- **rationale**: Variation points are easier to review when they are explicit rather than copied across mostly identical implementations.

#### Name variation points clearly

`generic.parameterized.keep_variation_named` · **soft**

- **when**: `artifact_type == "code" and similar_logic_with_small_variation == true`
- **should**: Give variation points clear names so callers can understand what changes between implementations.
- **target**: `parameterized_abstraction`
- **action**: `recommend`
- **rationale**: Parameterization should make differences clearer, not hide them behind cryptic switches.

#### Avoid parameterization that creates boolean soup

`generic.parameterized.avoid_boolean_soup` · **soft**

- **when**: `artifact_type == "code"`
- **should_not**: Avoid replacing clear specialized logic with a parameterized abstraction whose many flags or modes make behavior harder to understand.
- **target**: `parameterized_abstraction`
- **action**: `discourage`
- **rationale**: Parameterization is useful only when it clarifies shared structure and variation.

#### Prefer explicit variation points over duplicated structure

`generic.parameterized.preference_explicit_variation` · **preference**

- **when**: `artifact_type == "code" and similar_logic_with_small_variation == true`
- **prefer**: `explicit_variation_point`
- **over**:
  - duplicated_structure_with_hidden_differences
- **target**: `parameterized_abstraction`
- **action**: `prefer`

#### Exceptions

```yaml
- id: generic.parameterized.exception_specialization_clearer
  when: abstraction_would_increase_complexity == true
  allow:
  - specialized_implementation
  require:
  - Explain why the specialized form is clearer than a parameterized abstraction.
  - Keep the specialized implementations small and intentionally separate.
```

#### Verification

```yaml
llm_self_check:
- id: generic.parameterized.review_variation_points
  type: llm_self_check
  applies_to:
  - parameterized_abstraction
  severity: advisory
  prompt: Check whether the abstraction captures shared structure cleanly and whether each variation point is explicit, named, and easy to reason about.
```

#### Effective rule examples

```yaml
similar_implementations:
  task_context:
    artifact_type: code
    similar_logic_with_small_variation: true
  effective_rules:
    soft:
    - Extract shared structure into a parameterized abstraction when implementations differ only in a small number of decisions.
```
