### Pythonic Baseline

Baseline Python policy for readable, explicit, idiomatic code generation, review, refactoring, and API design.

Module `python.core.pythonic_baseline` · 1.0.0 · adapted from `skills/domain/python/base/pythonic_baseline.skill.yaml` (Apache-2.0).

#### Preserve observable behavior during Python refinement

`python.core.preserve_behavior` · **hard**

- **when**: `language == "python" and refinement_requested == true`
- **must**: Preserve the existing observable behavior unless the task explicitly asks for a behavior change.
- **target**: `behavior_preservation`
- **action**: `require`
- **rationale**: Refactoring and best-practice cleanup must not silently change semantics.

#### Do not hide validation failures

`python.core.do_not_disable_validation` · **hard**

- **when**: `language == "python"`
- **must_not**: Do not disable, delete, skip, xfail, or weaken tests, lint rules, type checks, or validation gates merely to make a Python change appear to pass.
- **target**: `validation_integrity`
- **action**: `forbid`
- **rationale**: Product-quality changes preserve the signal from validation.

#### Prefer explicit readable Python

`python.core.prefer_explicit_readable_code` · **soft**

- **when**: `language == "python"`
- **should**: Prefer explicit, readable Python that makes control flow, data flow, and important assumptions easy to see.
- **target**: `readability`
- **action**: `recommend`
- **rationale**: Python code is usually read more often than it is written.

#### Use Python-native constructs

`python.core.use_language_native_idioms` · **soft**

- **when**: `language == "python"`
- **should**: Use Python-native constructs such as iteration, unpacking, context managers, comprehensions, generators, and standard-library helpers when they express the operation directly.
- **target**: `pythonic_idioms`
- **action**: `recommend`
- **rationale**: Idiomatic Python reduces incidental code while keeping intent visible.

#### Inspect project conventions before changing Python code

`python.core.inspect_project_conventions` · **soft**

- **when**: `language == "python"`
- **should**: Inspect the existing Python version, package layout, dependency manager, formatter, linter, type checker, test runner, and nearby code style before making non-trivial edits.
- **target**: `project_conventions`
- **action**: `recommend`
- **rationale**: Python projects vary widely; product-level changes should align with the repo.

#### Prefer the standard library first

`python.core.prefer_standard_library_first` · **soft**

- **when**: `language == "python"`
- **should**: Prefer standard-library modules and existing project dependencies before adding new runtime dependencies.
- **target**: `dependencies`
- **action**: `recommend`
- **rationale**: Avoiding unnecessary dependencies improves portability and maintenance.

#### Keep import-time behavior light

`python.core.keep_import_time_light` · **soft**

- **when**: `language == "python"`
- **should**: Keep module import time free of expensive I/O, network calls, subprocess launches, environment mutation, and application execution; put executable work behind functions, entry points, or main guards.
- **target**: `import_time_behavior`
- **action**: `recommend`
- **rationale**: Import-safe modules are easier to test, reuse, and package.

#### Avoid clever or overly dense Python

`python.core.avoid_clever_density` · **soft**

- **when**: `language == "python"`
- **should_not**: Do not compress logic into clever one-liners, nested expressions, or advanced language features when simpler statements would be clearer.
- **target**: `readability`
- **action**: `discourage`
- **rationale**: Pythonic code values clarity over compactness.

#### Validate at the appropriate level

`python.core.validate_appropriate_level` · **soft**

- **when**: `language == "python"`
- **should**: Run or recommend the project-native validation appropriate to the change, such as affected tests for local logic, full tests and type checks for public API changes, build or install smoke tests for packaging, and targeted stress, benchmark, or security tests for high-risk changes.
- **target**: `validation`
- **action**: `recommend`
- **rationale**: Validation should scale with the risk and blast radius of the change.

#### Prefer readability over cleverness

`python.core.preference_readability_over_cleverness` · **preference**

- **when**: `language == "python"`
- **prefer**: `readability`
- **over**:
  - cleverness
- **target**: `implementation_style`
- **action**: `prefer`

#### Sources

- https://gist.github.com/sloria/7001839
- https://gist.github.com/ruimaranhao/4e18cbe3dad6f68040c32ed6709090a3
- pep:20
- pep:8
- pep:257
- fluent_python_2e:topics
- effective_python_3e:topics
- python_skills_professional:python-core

#### Source notes

- Gist guidance, PEP references, and local book topic outlines were compressed into project-owned AI execution rules.

#### Verification

```yaml
llm_self_check:
- id: python.core.verify_readability
  type: llm_self_check
  applies_to:
  - readability
  - pythonic_idioms
  severity: advisory
  prompt: Check that the Python code is explicit, readable, idiomatic, and does not hide important behavior in clever expressions. Also check that existing project tooling was respected and validation results were reported honestly.
```
