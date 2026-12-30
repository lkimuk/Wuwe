### Python Security Boundaries

Python security policy for untrusted input, deserialization, subprocesses, secrets, SQL, paths, archives, templates, and external boundaries.

Module `python.security.security_boundaries` · 1.0.0 · adapted from `skills/domain/python/security/security_boundaries.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Do not execute untrusted input

`python.security.no_eval_exec_for_untrusted_input` · **hard**

- **when**: `language == "python" and python_security_sensitive == true`
- **must_not**: Do not use eval, exec, dynamic import, or generated code execution on untrusted input unless code execution is the explicit product purpose and the authority boundary is documented.
- **target**: `code_execution`
- **action**: `forbid`
- **rationale**: Dynamic execution is a direct code-injection boundary.

#### Do not deserialize untrusted data unsafely

`python.security.no_unsafe_deserialization` · **hard**

- **when**: `language == "python" and python_security_sensitive == true`
- **must_not**: Do not use unsafe deserialization for untrusted data, including pickle, marshal, or unsafe YAML loaders.
- **target**: `deserialization`
- **action**: `forbid`
- **rationale**: Unsafe deserialization can execute code or construct dangerous objects.

#### Do not leak secrets

`python.security.no_secret_leakage` · **hard**

- **when**: `language == "python" and python_security_sensitive == true`
- **must_not**: Do not log, print, serialize, or expose passwords, tokens, private keys, cookies, authorization headers, or credential-bearing URLs.
- **target**: `secrets`
- **action**: `forbid`
- **rationale**: Product code must treat credentials as sensitive by default.

#### Validate external input

`python.security.validate_external_input` · **soft**

- **when**: `language == "python" and external_input_sensitive == true`
- **should**: Validate and normalize external input from CLI args, environment variables, files, archives, JSON, YAML, TOML, HTTP, databases, queues, subprocess output, and templates before trusting it.
- **target**: `input_validation`
- **action**: `recommend`
- **rationale**: Most product security issues start at an unvalidated boundary.

#### Use safe subprocess APIs

`python.security.use_safe_subprocess_apis` · **soft**

- **when**: `language == "python" and python_security_sensitive == true`
- **should**: Use subprocess argument lists with check, explicit capture/text behavior, and no shell=True for user-controlled input.
- **target**: `subprocess`
- **action**: `recommend`
- **rationale**: Argument lists avoid command-string injection.

#### Prevent path traversal

`python.security.prevent_path_escape` · **soft**

- **when**: `language == "python" and python_security_sensitive == true`
- **should**: Resolve and validate user-controlled paths against an allowed root before reading, writing, deleting, extracting, or executing files.
- **target**: `filesystem`
- **action**: `recommend`
- **rationale**: Path normalization and containment checks prevent root escape.

#### Parameterize database queries

`python.security.parameterize_queries` · **soft**

- **when**: `language == "python" and python_security_sensitive == true`
- **should**: Use parameterized database queries or ORM parameter binding instead of string formatting for values.
- **target**: `sql`
- **action**: `recommend`
- **rationale**: Query parameters prevent SQL injection and quoting bugs.

#### Prefer allowlists

`python.security.preference_allowlist_over_dynamic_dispatch` · **preference**

- **when**: `language == "python" and python_security_sensitive == true`
- **prefer**: `allowlisted_dispatch`
- **over**:
  - input_driven_dynamic_execution
- **target**: `security`
- **action**: `prefer`

#### Sources

- python_skills_professional:python-security
- effective_python_3e:topics

#### Verification

```yaml
llm_self_check:
- id: python.security.verify_boundaries
  type: llm_self_check
  applies_to:
  - code_execution
  - deserialization
  - subprocess
  - secrets
  - filesystem
  - input_validation
  severity: error
  prompt: Check untrusted input boundaries for eval/exec, unsafe deserialization, shell command injection, path traversal, SQL formatting, secret leakage, and missing malicious-input tests.
```
