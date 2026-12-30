### Generic Implementation Polish

Raises components from working code to finished components with clear contracts, edge-case handling, explicit errors, and useful review hooks.

Module `generic.code_quality.implementation_polish` · 1.0.0 · adapted from `skills/generic/code_quality/implementation_polish.skill.yaml` (Apache-2.0).

Prerequisites included here: `generic.code_quality.complexity_reduction`.

#### Complete the component contract

`generic.polish.complete_component_contract` · **soft**

- **when**: `artifact_type == "code" and refinement_requested == true`
- **should**: Make each component feel complete by clarifying its public contract, expected inputs, outputs, failure behavior, and ownership of important state.
- **target**: `implementation_polish`
- **action**: `recommend`
- **rationale**: A finished component should be understandable and usable without relying on hidden assumptions.

#### Handle boundary conditions and errors explicitly

`generic.polish.handle_boundaries_and_errors` · **soft**

- **when**: `artifact_type == "code" and refinement_requested == true`
- **should**: Handle important boundary conditions and failure paths explicitly rather than leaving them as implicit assumptions.
- **target**: `implementation_polish`
- **action**: `recommend`
- **rationale**: Production-quality code should make edge cases and error behavior reviewable.

#### Replace temporary implementation details

`generic.polish.replace_temporary_implementation_details` · **soft**

- **when**: `artifact_type == "code" and temporary_component == true`
- **should**: Replace hard-coded paths, magic numbers, temporary variables, and one-off wiring with named constants, configuration, or reusable component boundaries when useful.
- **target**: `implementation_polish`
- **action**: `recommend`
- **rationale**: Temporary details become maintenance hazards when they remain in reusable code.

#### Prefer finished components over temporary assembly

`generic.polish.preference_finished_component` · **preference**

- **when**: `artifact_type == "code"`
- **prefer**: `finished_component`
- **over**:
  - temporary_assembly
- **target**: `implementation_polish`
- **action**: `prefer`

#### Exceptions

```yaml
- id: generic.polish.exception_prototype_or_minimal_example
  when: minimal_example == true or throwaway_script == true
  allow:
  - prototype_level_polish
  require:
  - Keep prototype limitations obvious.
  - Avoid presenting prototype-level code as production-ready.
```

#### Verification

```yaml
llm_self_check:
- id: generic.polish.review_finished_component_quality
  type: llm_self_check
  applies_to:
  - implementation_polish
  severity: advisory
  prompt: Check whether each component has a clear contract, handles relevant edge cases, states error behavior, and avoids hidden temporary assumptions.
```

#### Effective rule examples

```yaml
production_polish:
  task_context:
    artifact_type: code
    refinement_requested: true
  effective_rules:
    soft:
    - Make each component feel complete by clarifying contracts, edge cases, and failure behavior.
```
