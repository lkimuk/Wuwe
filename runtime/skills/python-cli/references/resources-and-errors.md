### Python Resources And Errors

Python safety policy for resource lifetime, context managers, exceptions, and explicit failure behavior.

Module `python.safety.resources_and_errors` · 1.0.0 · adapted from `skills/domain/python/safety/resources_and_errors.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Do not silently swallow broad exceptions

`python.safety.no_silent_broad_exception` · **hard**

- **when**: `language == "python"`
- **must_not**: Do not catch broad exceptions and silently continue unless the task explicitly requires best-effort behavior and the failure is observable through logging, return state, or documented policy.
- **target**: `exceptions`
- **action**: `forbid`
- **rationale**: Silent failures hide data loss and make debugging unreliable.

#### Do not leak external resources

`python.safety.no_unmanaged_external_resource` · **hard**

- **when**: `language == "python"`
- **must_not**: Do not leave files, sockets, locks, subprocess handles, temporary resources, or transactions without a clear close, release, rollback, or cleanup path.
- **target**: `resource_lifetime`
- **action**: `forbid`
- **rationale**: Python garbage collection is not a substitute for explicit resource lifetime.

#### Use context managers for scoped resources

`python.safety.use_context_managers` · **soft**

- **when**: `language == "python"`
- **should**: Use context managers for scoped resources such as files, locks, transactions, temporary directories, and managed connections.
- **target**: `resource_lifetime`
- **action**: `recommend`
- **rationale**: Context managers make cleanup visible and exception-safe.

#### Catch specific exceptions

`python.safety.catch_specific_exceptions` · **soft**

- **when**: `language == "python"`
- **should**: Catch the narrowest practical exception type, handle it at the layer that can recover or add useful context, and preserve traceback context when re-raising.
- **target**: `exceptions`
- **action**: `recommend`
- **rationale**: Specific exception handling keeps failure modes understandable.

#### Make failure behavior explicit

`python.safety.make_failure_contract_explicit` · **soft**

- **when**: `language == "python"`
- **should**: Document or encode important failure behavior, including whether an API raises, returns None or a sentinel, retries, logs, or performs partial work.
- **target**: `error_model`
- **action**: `recommend`
- **rationale**: Callers need to know how to handle failed operations safely.

#### Prefer context managers over manual cleanup

`python.safety.preference_context_manager_over_manual_cleanup` · **preference**

- **when**: `language == "python"`
- **prefer**: `context_manager`
- **over**:
  - manual_cleanup_convention
- **target**: `resource_lifetime`
- **action**: `prefer`

#### Sources

- https://gist.github.com/ruimaranhao/4e18cbe3dad6f68040c32ed6709090a3
- effective_python_3e:topics

#### Verification

```yaml
llm_self_check:
- id: python.safety.verify_resources_and_errors
  type: llm_self_check
  applies_to:
  - resource_lifetime
  - exceptions
  - error_model
  severity: advisory
  prompt: Check that resources are scoped and cleaned up, exceptions are specific, broad catches are not silent, and public failure behavior is explicit.
```
