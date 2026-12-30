### Python Data Model And Control Flow

Pythonic policy for comparisons, truthiness, loops, comprehensions, generators, containers, and data modeling.

Module `python.quality.data_model_and_control_flow` · 1.0.0 · adapted from `skills/domain/python/quality/data_model_and_control_flow.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Use truthiness intentionally

`python.quality.use_truthiness_intentionally` · **soft**

- **when**: `language == "python"`
- **should**: Use truthiness for ordinary emptiness checks, use is None for None checks, and avoid comparing values directly to True, False, or None.
- **target**: `comparisons`
- **action**: `recommend`
- **rationale**: Python's truth-value protocol is expressive when None is handled explicitly.

#### Prefer simple comprehensions

`python.quality.prefer_comprehensions_when_simple` · **soft**

- **when**: `language == "python"`
- **should**: Prefer list, set, dict comprehensions or generator expressions for simple mapping and filtering, but use an explicit loop when branching, mutation, error handling, or nesting would make the expression hard to read.
- **target**: `control_flow`
- **action**: `recommend`
- **rationale**: Comprehensions are good for direct transformations, not hidden workflows.

#### Prefer iteration protocols

`python.quality.prefer_iteration_protocols` · **soft**

- **when**: `language == "python"`
- **should**: Iterate directly over containers, items, enumerate, zip, and generators instead of managing indexes manually unless indexes are the real domain data.
- **target**: `iteration`
- **action**: `recommend`
- **rationale**: Python iteration protocols make common traversal clearer and safer.

#### Choose standard collection types by semantics

`python.quality.choose_standard_collections` · **soft**

- **when**: `language == "python"`
- **should**: Choose standard collection and data-model tools by semantics, such as dict for lookup, set for membership, tuple for fixed records, dataclass for simple value objects, and collections helpers for specialized needs.
- **target**: `data_model`
- **action**: `recommend`
- **rationale**: Built-in and standard-library types communicate intent and avoid custom code.

#### Stream data with generators when appropriate

`python.quality.stream_with_generators` · **soft**

- **when**: `language == "python"`
- **should**: Use generators or iterators for large, lazy, or streaming data flows when materializing a full list is unnecessary.
- **target**: `memory_use`
- **action**: `recommend`
- **rationale**: Lazy iteration can improve memory behavior without adding much complexity.

#### Prefer clear loops over dense expressions

`python.quality.preference_clear_loop_over_dense_expression` · **preference**

- **when**: `language == "python"`
- **prefer**: `clear_explicit_loop`
- **over**:
  - dense_nested_expression
- **target**: `control_flow`
- **action**: `prefer`

#### Sources

- https://gist.github.com/ruimaranhao/4e18cbe3dad6f68040c32ed6709090a3
- fluent_python_2e:topics
- effective_python_3e:topics

#### Verification

```yaml
llm_self_check:
- id: python.quality.verify_data_and_control_flow
  type: llm_self_check
  applies_to:
  - comparisons
  - control_flow
  - iteration
  - data_model
  severity: advisory
  prompt: Check for mutable default arguments, unclear truthiness checks, overly dense comprehensions, unnecessary indexes, and custom data structures that duplicate standard Python tools.
```
