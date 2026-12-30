### Generic Hierarchy Cleanup

Clarifies component hierarchy, dependency direction, and call chains while discouraging cycles and unclear layering.

Module `generic.architecture.hierarchy_cleanup` · 1.0.0 · adapted from `skills/generic/architecture/hierarchy_cleanup.skill.yaml` (Apache-2.0).

Prerequisites included here: `generic.code_quality.complexity_reduction`.

#### Clarify component hierarchy and layers

`generic.hierarchy.clarify_layers` · **soft**

- **when**: `artifact_type == "code" and unclear_hierarchy == true`
- **should**: Clarify component hierarchy so higher-level code depends on stable lower-level services or data abstractions through clear interfaces.
- **target**: `hierarchy`
- **action**: `recommend`
- **rationale**: Clear layers make call chains easier to follow and reduce accidental coupling.

#### Keep dependency direction stable

`generic.hierarchy.keep_dependency_direction_stable` · **soft**

- **when**: `artifact_type == "code" and refinement_requested == true`
- **should**: Keep dependency direction stable and avoid designs where low-level components unexpectedly depend on high-level orchestration details.
- **target**: `dependency_direction`
- **action**: `recommend`
- **rationale**: Stable dependency direction makes components easier to test, reuse, and replace.

#### Avoid circular dependencies

`generic.hierarchy.avoid_cycles` · **soft**

- **when**: `artifact_type == "code"`
- **should_not**: Avoid introducing circular dependencies between components or layers unless a project constraint explicitly requires them.
- **target**: `dependency_direction`
- **action**: `discourage`
- **rationale**: Cycles make build order, initialization, testing, and reasoning harder.

#### Prefer clear call chains over hidden coupling

`generic.hierarchy.preference_clear_call_chain` · **preference**

- **when**: `artifact_type == "code"`
- **prefer**: `clear_call_chain`
- **over**:
  - hidden_cross_layer_coupling
- **target**: `hierarchy`
- **action**: `prefer`

#### Exceptions

```yaml
- id: generic.hierarchy.exception_framework_boundary
  when: legacy_interface_required == true or abstraction_would_increase_complexity == true
  allow:
  - local_layer_violation
  require:
  - Explain the boundary or compatibility reason.
  - Keep the violation localized and avoid spreading the dependency cycle.
```

#### Verification

```yaml
llm_self_check:
- id: generic.hierarchy.review_dependency_direction
  type: llm_self_check
  applies_to:
  - hierarchy
  - dependency_direction
  severity: advisory
  prompt: Check whether component layers, dependency direction, and call chains are clear and whether any cycle is justified and localized.
```

#### Effective rule examples

```yaml
hierarchy_refinement:
  task_context:
    artifact_type: code
    unclear_hierarchy: true
  effective_rules:
    soft:
    - Clarify component hierarchy and keep dependency direction stable.
```
