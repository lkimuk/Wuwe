### Generic Component Grouping

Groups scattered related state, functions, helpers, and decisions into coherent components with clear responsibilities.

Module `generic.refactoring.component_grouping` · 1.0.0 · adapted from `skills/generic/refactoring/component_grouping.skill.yaml` (Apache-2.0).

Prerequisites included here: `generic.code_quality.complexity_reduction`.

#### Group related components by responsibility

`generic.grouping.group_related_components` · **soft**

- **when**: `artifact_type == "code" and scattered_related_logic == true`
- **should**: Group related variables, functions, helpers, and state into coherent components when doing so makes responsibilities clearer.
- **target**: `component_structure`
- **action**: `recommend`
- **rationale**: Related logic is easier to understand when it is organized around stable responsibilities rather than scattered across unrelated functions.

#### Make component boundaries explicit

`generic.grouping.name_component_boundaries` · **soft**

- **when**: `artifact_type == "code" and refinement_requested == true`
- **should**: Group related state, helper functions, and behavior into coherent components with clear responsibilities, names, interfaces, and placement.
- **target**: `component_structure`
- **action**: `recommend`
- **rationale**: A component should reduce navigation cost by making its purpose obvious.

#### Avoid vague bucket components

`generic.grouping.avoid_large_bucket_components` · **soft**

- **when**: `artifact_type == "code"`
- **should_not**: Avoid creating broad utility or manager components that collect unrelated responsibilities under a vague name.
- **target**: `component_structure`
- **action**: `discourage`
- **rationale**: Grouping should clarify responsibilities, not hide unrelated behavior in a larger bucket.

#### Prefer cohesive components over scattered helpers

`generic.grouping.preference_cohesion` · **preference**

- **when**: `artifact_type == "code"`
- **prefer**: `cohesive_component`
- **over**:
  - scattered_helper_logic
- **target**: `component_structure`
- **action**: `prefer`

#### Exceptions

```yaml
- id: generic.grouping.exception_small_local_helpers
  when: minimal_example == true or abstraction_would_increase_complexity == true
  allow:
  - local_helper_logic
  require:
  - Keep local helper logic small and easy to inline mentally.
  - Explain why extraction would increase rather than reduce clarity.
```

#### Verification

```yaml
llm_self_check:
- id: generic.grouping.review_component_cohesion
  type: llm_self_check
  applies_to:
  - component_structure
  severity: advisory
  prompt: Check whether related state and behavior are grouped around clear responsibilities and whether any extracted component has become a vague bucket.
```

#### Effective rule examples

```yaml
scattered_helpers:
  task_context:
    artifact_type: code
    scattered_related_logic: true
  effective_rules:
    soft:
    - Group related variables, functions, helpers, and state into coherent components when it improves responsibility clarity.
```
