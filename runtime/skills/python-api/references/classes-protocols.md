### Python Classes And Protocols

Python object-model policy for classes, dataclasses, inheritance, composition, protocols, ABCs, properties, and special methods.

Module `python.classes.classes_protocols` · 1.0.0 · adapted from `skills/domain/python/classes/classes_protocols.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Prefer functions for simple interfaces

`python.classes.prefer_functions_for_simple_interfaces` · **soft**

- **when**: `language == "python" and python_classes_protocols_requested == true`
- **should**: Prefer functions, callables, or small modules over classes when no persistent state, protocol participation, or cohesive object behavior is needed.
- **target**: `class_design`
- **action**: `recommend`
- **rationale**: Not every Python abstraction needs a class.

#### Use dataclasses for lightweight data

`python.classes.use_dataclasses_for_lightweight_data` · **soft**

- **when**: `language == "python" and python_classes_protocols_requested == true`
- **should**: Use dataclasses or similar domain objects for lightweight structured data with clear fields, while avoiding broad bags of optional fields with weak invariants.
- **target**: `data_model`
- **action**: `recommend`
- **rationale**: Dataclasses are strongest when they communicate a compact schema.

#### Prefer composition over inheritance

`python.classes.prefer_composition` · **soft**

- **when**: `language == "python" and python_classes_protocols_requested == true`
- **should**: Prefer composition for sharing behavior and use inheritance only when substitutability is real, intended, and tested.
- **target**: `object_model`
- **action**: `recommend`
- **rationale**: Python inheritance hierarchies become fragile when they do not model substitution.

#### Use protocols for behavior-based interfaces

`python.classes.use_protocols_for_behavior` · **soft**

- **when**: `language == "python" and python_classes_protocols_requested == true`
- **should**: Use Protocol, ABC, or a small documented interface when callers need substitutable behavior; prefer Protocol for structural contracts and ABCs when nominal runtime behavior or shared implementation matters.
- **target**: `interface_design`
- **action**: `recommend`
- **rationale**: Python APIs often benefit from structural behavior contracts.

#### Avoid subclassing concrete built-ins casually

`python.classes.avoid_concrete_builtin_subclassing` · **soft**

- **when**: `language == "python" and python_classes_protocols_requested == true`
- **should_not**: Avoid subclassing concrete built-ins such as dict, list, or str unless the behavior is deliberately tested; prefer composition, collections wrapper types, or relevant ABCs.
- **target**: `object_model`
- **action**: `discourage`
- **rationale**: Concrete built-in subclasses can bypass overridden methods in surprising ways.

#### Match special method expectations

`python.classes.special_methods_match_protocols` · **soft**

- **when**: `language == "python" and python_classes_protocols_requested == true`
- **should**: Implement special methods only to participate in Python protocols and keep their behavior consistent with built-in expectations for repr, str, len, iteration, containment, equality, and hashing.
- **target**: `data_model`
- **action**: `recommend`
- **rationale**: Special methods should make objects feel native, not hide side effects.

#### Prefer composition over inheritance

`python.classes.preference_composition_over_inheritance` · **preference**

- **when**: `language == "python" and python_classes_protocols_requested == true`
- **prefer**: `composition`
- **over**:
  - unnecessary_inheritance
- **target**: `object_model`
- **action**: `prefer`

#### Sources

- fluent_python_2e:topics
- effective_python_3e:topics
- python_skills_professional:python-classes-protocols

#### Verification

```yaml
llm_self_check:
- id: python.classes.verify_object_model
  type: llm_self_check
  applies_to:
  - class_design
  - object_model
  - interface_design
  - data_model
  severity: advisory
  prompt: Check that classes are justified by cohesive behavior, dataclasses have clear schemas, inheritance represents substitutability, and special methods follow Python protocol expectations.
```
