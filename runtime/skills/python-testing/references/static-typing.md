### Python Static Typing

Python typing policy for public contracts, Any containment, TypedDict, Protocol, overloads, casts, and type-checker hygiene.

Module `python.typing.static_typing` · 1.0.0 · adapted from `skills/domain/python/typing/static_typing.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Do not add unexplained type ignores

`python.typing.no_unexplained_type_ignore` · **hard**

- **when**: `language == "python" and python_typing_requested == true`
- **must_not**: Do not add type ignores, broad casts, or Any annotations merely to silence a type checker without a local reason or validation boundary.
- **target**: `typing`
- **action**: `forbid`
- **rationale**: Type suppression without justification creates fake safety.

#### Type public and external boundaries first

`python.typing.type_public_boundaries_first` · **soft**

- **when**: `language == "python" and (python_typing_requested == true or user_facing_api == true)`
- **should**: Prioritize type hints for public functions, constructors, dataclasses, protocols, async APIs, library APIs, external input/output boundaries, and complex return values.
- **target**: `typing`
- **action**: `recommend`
- **rationale**: Boundary types provide the highest contract value.

#### Contain Any at boundaries

`python.typing.contain_any` · **soft**

- **when**: `language == "python" and python_typing_requested == true`
- **should**: Keep Any at untyped boundaries, validate or narrow it promptly, and avoid letting Any leak through core logic or public APIs.
- **target**: `typing`
- **action**: `recommend`
- **rationale**: Any is a boundary escape hatch, not a design model.

#### Model external dictionary data explicitly

`python.typing.model_external_dicts` · **soft**

- **when**: `language == "python" and python_typing_requested == true`
- **should**: Use TypedDict, dataclasses, or validated domain objects for dictionary- shaped external data instead of passing dict[str, Any] through domain logic.
- **target**: `external_data`
- **action**: `recommend`
- **rationale**: Explicit models make validation and optional fields visible.

#### Use overloads selectively

`python.typing.use_overloads_selectively` · **soft**

- **when**: `language == "python" and python_typing_requested == true`
- **should**: Use overloads only when the return type truly depends on argument shape; prefer simpler unions, generics, or separate functions when they are clearer.
- **target**: `typing`
- **action**: `recommend`
- **rationale**: Overloads should clarify call contracts, not mimic every implementation branch.

#### Prefer validation over cast

`python.typing.preference_validation_over_cast` · **preference**

- **when**: `language == "python" and python_typing_requested == true`
- **prefer**: `validation_or_narrowing`
- **over**:
  - unchecked_cast
- **target**: `typing`
- **action**: `prefer`

#### Sources

- effective_python_3e:topics
- fluent_python_2e:topics
- python_skills_professional:python-typing
- pep:484
- pep:544

#### Verification

```yaml
llm_self_check:
- id: python.typing.verify_static_typing
  type: llm_self_check
  applies_to:
  - typing
  - external_data
  severity: advisory
  prompt: Check that type hints clarify contracts, Any is contained, casts and type ignores are justified, and external dictionary-shaped data is modeled explicitly.
```
