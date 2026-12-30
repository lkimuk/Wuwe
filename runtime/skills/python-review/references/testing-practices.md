### Python Testing Practices

Python testing policy for isolated, descriptive, behavior-focused unit and functional tests.

Module `python.testing.testing_practices` · 1.0.0 · adapted from `skills/domain/python/testing/testing_practices.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Do not leave incomplete tests passing

`python.testing.no_incomplete_passing_tests` · **hard**

- **when**: `language == "python" and python_testing_requested == true`
- **must_not**: Do not leave incomplete, placeholder, skipped, or xfailed tests passing as if the behavior were verified.
- **target**: `testing`
- **action**: `forbid`
- **rationale**: Passing placeholders create false confidence and are easy to forget.

#### Name tests by behavior

`python.testing.write_behavior_named_tests` · **soft**

- **when**: `language == "python" and python_testing_requested == true`
- **should**: Use descriptive test names that state the behavior, condition, and expected outcome clearly enough to reduce comment-only explanations.
- **target**: `tests`
- **action**: `recommend`
- **rationale**: Test names are executable documentation.

#### Keep tests isolated

`python.testing.keep_tests_isolated` · **soft**

- **when**: `language == "python" and python_testing_requested == true`
- **should**: Keep tests isolated from real networks, production databases, clocks, random sources, and process-global state unless the task is explicitly an integration test.
- **target**: `tests`
- **action**: `recommend`
- **rationale**: Isolated tests are faster, more reliable, and easier to debug.

#### Prefer focused unit tests

`python.testing.prefer_focused_unit_tests` · **soft**

- **when**: `language == "python" and python_testing_requested == true`
- **should**: Prefer focused unit tests for small behavior and add scenario or functional tests for user-visible flows where integration matters.
- **target**: `tests`
- **action**: `recommend`
- **rationale**: Good Python test suites balance fast feedback with realistic coverage.

#### Cover boundaries and failures

`python.testing.cover_boundaries_and_failures` · **soft**

- **when**: `language == "python" and python_testing_requested == true`
- **should**: Cover boundary cases, error paths, empty inputs, optional values, resource cleanup, and public contract behavior, not only the happy path.
- **target**: `tests`
- **action**: `recommend`
- **rationale**: Best-practice tests verify the behavior most likely to regress.

#### Prefer deterministic tests

`python.testing.preference_deterministic_tests` · **preference**

- **when**: `language == "python" and python_testing_requested == true`
- **prefer**: `deterministic_isolated_tests`
- **over**:
  - environment_dependent_tests
- **target**: `tests`
- **action**: `prefer`

#### Sources

- https://gist.github.com/sloria/7001839
- https://gist.github.com/ruimaranhao/4e18cbe3dad6f68040c32ed6709090a3
- effective_python_3e:topics

#### Verification

```yaml
llm_self_check:
- id: python.testing.verify_test_quality
  type: llm_self_check
  applies_to:
  - tests
  - testing
  severity: advisory
  prompt: Check that Python tests are behavior-named, isolated, deterministic, and cover important boundary and failure behavior.
```
