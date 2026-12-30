### Generic API Usability

Reduces common-case user burden by preferring simple API flows, reasonable defaults, and clear initialization paths.

Module `generic.code_quality.api_usability` · 1.0.0 · adapted from `skills/generic/code_quality/api_usability.skill.yaml` (Apache-2.0).

Prerequisites included here: `generic.code_quality.complexity_reduction`.

#### Minimize common-case user steps

`generic.api.minimize_user_steps` · **soft**

- **when**: `artifact_type == "code" and user_facing_api == true`
- **should**: Minimize the number of steps required for users or callers to accomplish the common case.
- **target**: `api_usability`
- **action**: `recommend`
- **rationale**: A good API reduces user burden by making the common path simple and explicit.

#### Provide reasonable defaults and initialization

`generic.api.provide_reasonable_defaults` · **soft**

- **when**: `artifact_type == "code" and user_facing_api == true`
- **should**: Provide reasonable defaults, initialization helpers, or higher-level entry points when they reduce setup without removing advanced control.
- **target**: `api_usability`
- **action**: `recommend`
- **rationale**: Defaults should make correct usage easy while still allowing explicit configuration.

#### Hide incidental setup and wiring

`generic.api.hide_incidental_wiring` · **soft**

- **when**: `artifact_type == "code" and user_facing_api == true`
- **should**: Hide incidental setup, wiring, and sequencing behind clear operations when those details are not part of the user's real task.
- **target**: `api_usability`
- **action**: `recommend`
- **rationale**: Users should spend attention on meaningful choices, not internal setup order.

#### Prefer simple common-case usage over exposed internal steps

`generic.api.preference_simple_common_case` · **preference**

- **when**: `artifact_type == "code"`
- **prefer**: `simple_common_case_usage`
- **over**:
  - exposed_internal_steps
- **target**: `api_usability`
- **action**: `prefer`

#### Exceptions

```yaml
- id: generic.api.exception_low_level_or_expert_api
  when: user_requested_minimal_code == true or abstraction_would_increase_complexity == true
  allow:
  - explicit_setup_steps
  require:
  - Keep the required setup order documented or encoded.
  - Do not make the common case harder without a clear reason.
```

#### Verification

```yaml
llm_self_check:
- id: generic.api.review_common_case
  type: llm_self_check
  applies_to:
  - api_usability
  severity: advisory
  prompt: Check whether the API minimizes common-case steps, provides reasonable defaults, and keeps advanced control available when needed.
```

#### Effective rule examples

```yaml
user_facing_api:
  task_context:
    artifact_type: code
    user_facing_api: true
  effective_rules:
    soft:
    - Minimize the number of steps required for users or callers to accomplish the common case.
```
