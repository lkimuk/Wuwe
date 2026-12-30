### Python Function Contracts

Python function policy for arguments, return contracts, decorators, generators, and call-site clarity.

Module `python.functions.function_contracts` · 1.0.0 · adapted from `skills/domain/python/functions/function_contracts.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Do not use mutable default arguments

`python.functions.no_mutable_default_arguments` · **hard**

- **when**: `language == "python"`
- **must_not**: Do not use mutable default argument values for state that should be fresh for each call.
- **target**: `function_defaults`
- **action**: `forbid`
- **rationale**: Mutable defaults are evaluated once and can leak state across calls.

#### Keep functions coherent

`python.functions.keep_coherent` · **soft**

- **when**: `language == "python" and (python_function_design_requested == true or user_facing_api == true)`
- **should**: Keep each function focused on one conceptual job and extract a helper when a block deserves a domain name.
- **target**: `function_design`
- **action**: `recommend`
- **rationale**: Coherent functions make behavior easier to test and review.

#### Make return contracts explicit

`python.functions.make_return_contract_explicit` · **soft**

- **when**: `language == "python" and (python_function_design_requested == true or user_facing_api == true)`
- **should**: Make return shapes explicit and consistent; prefer a typed result object over returning several unrelated positional values from public or complex functions.
- **target**: `return_contract`
- **action**: `recommend`
- **rationale**: Stable return contracts reduce caller mistakes.

#### Use keyword-only arguments for clarity

`python.functions.use_keyword_only_for_ambiguous_arguments` · **soft**

- **when**: `language == "python" and (python_function_design_requested == true or user_facing_api == true)`
- **should**: Use keyword-only arguments for options, booleans, timeouts, modes, and other values that are unclear or easy to swap at the call site.
- **target**: `function_arguments`
- **action**: `recommend`
- **rationale**: Keyword-only arguments make calls self-documenting.

#### Preserve decorator metadata

`python.functions.preserve_decorator_metadata` · **soft**

- **when**: `language == "python" and python_function_design_requested == true`
- **should**: Use functools.wraps or an equivalent mechanism when writing decorators that wrap functions.
- **target**: `decorators`
- **action**: `recommend`
- **rationale**: Preserving metadata keeps introspection, docs, debugging, and tooling accurate.

#### Avoid flag-driven unrelated behavior

`python.functions.avoid_flag_multiplexing` · **soft**

- **when**: `language == "python" and (python_function_design_requested == true or user_facing_api == true)`
- **should_not**: Avoid boolean flags or mode parameters that make one function perform unrelated jobs; split responsibilities when behavior diverges materially.
- **target**: `function_design`
- **action**: `discourage`
- **rationale**: Flag-heavy functions are harder to understand and test.

#### Prefer explicit parameters

`python.functions.preference_explicit_parameters` · **preference**

- **when**: `language == "python" and (python_function_design_requested == true or user_facing_api == true)`
- **prefer**: `explicit_parameters`
- **over**:
  - broad_args_kwargs
- **target**: `function_arguments`
- **action**: `prefer`

#### Sources

- effective_python_3e:topics
- fluent_python_2e:topics
- python_skills_professional:python-functions

#### Verification

```yaml
llm_self_check:
- id: python.functions.verify_contracts
  type: llm_self_check
  applies_to:
  - function_design
  - function_arguments
  - return_contract
  - decorators
  severity: advisory
  prompt: Check that Python functions have coherent responsibilities, explicit argument and return contracts, no mutable defaults, and decorator metadata is preserved where wrapping occurs.
```
