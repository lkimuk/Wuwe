### Generic Complexity Reduction

Reduces accidental implementation complexity while preserving the effective complexity required by the problem.

Module `generic.code_quality.complexity_reduction` · 1.0.0 · adapted from `skills/generic/code_quality/complexity_reduction.skill.yaml` (Apache-2.0).

#### Preserve observable behavior during refinement

`generic.complexity.preserve_observable_behavior` · **hard**

- **when**: `artifact_type == "code" and behavior_preservation_required == true`
- **must**: Preserve the existing observable behavior while reducing complexity unless the task explicitly asks for a behavior change.
- **target**: `behavior_preservation`
- **action**: `require`
- **rationale**: Refactoring and quality refinement should improve structure without changing what users or callers observe.

#### Remove accidental complexity

`generic.complexity.remove_accidental_complexity` · **soft**

- **when**: `artifact_type == "code" and refinement_requested == true`
- **should**: Remove accidental complexity that does not contribute to correctness, extensibility, performance, or clarity.
- **target**: `complexity`
- **action**: `recommend`
- **rationale**: Code should preserve necessary problem complexity while avoiding unnecessary implementation noise.

#### Keep useful complexity where it carries meaning

`generic.complexity.keep_useful_structure` · **soft**

- **when**: `artifact_type == "code" and refinement_requested == true`
- **should**: Keep complexity that represents real domain rules, safety constraints, performance needs, or important extension points.
- **target**: `complexity`
- **action**: `recommend`
- **rationale**: The goal is not to make code smaller at all costs; it is to separate useful structure from accidental noise.

#### Avoid unnecessary abstraction

`generic.complexity.avoid_over_abstraction` · **soft**

- **when**: `artifact_type == "code"`
- **should_not**: Avoid introducing abstractions that increase conceptual overhead without improving reuse, clarity, testability, or extension.
- **target**: `abstraction`
- **action**: `discourage`
- **rationale**: Abstraction is useful only when it reduces net complexity.

#### Prefer effective complexity over accidental complexity

`generic.complexity.preference_effective_over_accidental` · **preference**

- **when**: `artifact_type == "code"`
- **prefer**: `effective_complexity`
- **over**:
  - accidental_complexity
- **target**: `complexity`
- **action**: `prefer`
- **rationale**: Necessary complexity should remain visible, while accidental complexity should be removed or hidden behind clearer structure.

#### Exceptions

```yaml
- id: generic.complexity.exception_minimal_or_throwaway
  when: minimal_example == true or throwaway_script == true or user_requested_minimal_code == true
  allow:
  - minimal_structure
  require:
  - Keep the implementation clear even when avoiding broader refinement.
  - Do not introduce reusable abstractions for intentionally tiny examples.
```

#### Verification

```yaml
llm_self_check:
- id: generic.complexity.review_net_complexity
  type: llm_self_check
  applies_to:
  - complexity
  - behavior_preservation
  severity: advisory
  prompt: Check whether the refinement removes accidental complexity while preserving useful domain, safety, performance, and extension complexity.
```

#### Effective rule examples

```yaml
production_refinement:
  task_context:
    artifact_type: code
    refinement_requested: true
  effective_rules:
    hard:
    - Preserve observable behavior unless a behavior change is explicitly requested.
    soft:
    - Remove accidental complexity that does not contribute to correctness, extensibility, performance, or clarity.
```

#### Authoring notes

- Keep this skill language-independent; language-specific syntax belongs in domain skills.
- Keep task-analysis phrases in English; multilingual matching should come from semantic embeddings, not duplicated keyword lists.
