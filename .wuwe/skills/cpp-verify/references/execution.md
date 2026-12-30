### C++ Verification Execution

Execution workflow for discovering, running, and reporting proportionate C++ verification after code changes.

Module `cpp.verification.execution` · 1.0.0 · adapted from `skills/domain/cpp/verification/execution.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.verification.tooling`.

#### Discover project verification entrypoints

`cpp.verify.execution.discover_verification_entrypoints` · **soft**

- **when**: `language == "cpp" and task_type in ["write_code", "refactor_code", "modernize_code"]`
- **should**: Discover the project-supported build, test, and verification entrypoints before choosing validation commands for a C++ code change.
- **target**: `verification_execution`
- **action**: `recommend`
- **verification**:
  - verification_entrypoints_discovered
- **rationale**: Project scripts, CMake presets, ctest, CI files, and documentation often define the correct validation path more accurately than ad-hoc commands.

#### Run relevant low-cost checks after code changes

`cpp.verify.execution.run_relevant_low_cost_checks` · **soft**

- **when**: `language == "cpp" and task_type in ["write_code", "refactor_code", "modernize_code"]`
- **should**: Run the most relevant low-cost tests or build checks after a C++ code change when the local environment supports them.
- **target**: `verification_execution`
- **action**: `recommend`
- **verification**:
  - relevant_checks_run
- **rationale**: Targeted verification catches regressions without turning every small change into a full CI run.

#### Report verification commands and results

`cpp.verify.execution.report_commands_and_results` · **soft**

- **when**: `language == "cpp" and task_type in ["write_code", "refactor_code", "modernize_code", "review_code"]`
- **should**: Report which verification commands were run, their outcomes, and any important limitations.
- **target**: `verification_execution`
- **action**: `recommend`
- **verification**:
  - verification_results_reported
- **rationale**: Users need to know what was actually verified, not only what would be useful to verify.

#### Explain checks that could not be run

`cpp.verify.execution.explain_unrun_checks` · **soft**

- **when**: `language == "cpp" and task_type in ["write_code", "refactor_code", "modernize_code", "review_code"]`
- **should**: Explain any relevant verification checks that were not run because of missing tools, missing configuration, excessive cost, sandbox limits, or platform constraints.
- **target**: `verification_execution`
- **action**: `recommend`
- **verification**:
  - unrun_checks_explained
- **rationale**: Clear non-execution reasons preserve trust and identify follow-up work.

#### Prioritize targeted tests for risky changes

`cpp.verify.execution.prioritize_targeted_tests_for_risky_changes` · **soft**

- **when**: `language == "cpp" and task_type in ["write_code", "refactor_code", "modernize_code"] and (safety_critical == true or hot_path == true or performance_critical == true or lifetime_sensitive == true or concurrent == true)`
- **should**: Prioritize targeted tests or focused build checks for risky C++ changes before broader or more expensive verification.
- **target**: `verification_execution`
- **action**: `recommend`
- **verification**:
  - risky_change_targeted_tests
- **rationale**: Risky changes need direct feedback near the affected behavior before spending time on broad matrices.

#### Use sanitizer or static analysis for memory and UB risk

`cpp.verify.execution.use_sanitizer_or_static_analysis_for_memory_risk` · **soft**

- **when**: `language == "cpp" and task_type in ["write_code", "refactor_code", "modernize_code"] and (safety_critical == true or lifetime_sensitive == true or parameter_kind == "contiguous_range" or concurrent == true)`
- **should**: Prefer an available sanitizer, static analysis, or warning-based check when the change touches lifetime, bounds, concurrency, or undefined behavior risk.
- **target**: `verification_execution`
- **action**: `recommend`
- **verification**:
  - memory_risk_tool_check
- **rationale**: Memory and UB risks are easy to miss in normal tests and benefit from instrumentation or static analysis.

#### Inspect fuzzing path for untrusted input changes

`cpp.verify.execution.inspect_fuzzing_for_untrusted_inputs` · **soft**

- **when**: `language == "cpp" and task_type in ["write_code", "refactor_code", "modernize_code", "review_code"] and (untrusted_input == true or parser_like_input == true)`
- **should**: Check whether a fuzzing harness or malformed-input test path exists, and run it when it is local, relevant, and reasonably bounded.
- **target**: `verification_execution`
- **action**: `recommend`
- **verification**:
  - fuzzing_path_checked
- **rationale**: Parser-like and untrusted-input code benefits disproportionately from fuzzing, especially with sanitizers enabled.

#### Prefer targeted verification before full matrices

`cpp.verify.execution.preference_targeted_before_full_matrix` · **preference**

- **when**: `language == "cpp" and task_type in ["write_code", "refactor_code", "modernize_code"]`
- **prefer**: `targeted_verification`
- **over**:
  - full_matrix_by_default
- **target**: `verification_execution`
- **action**: `prefer`
- **rationale**: Local agent work should run focused checks first and reserve full matrices for high-risk, release, CI, or explicitly requested validation.

#### Sources

- jason_turner_cpp23_best_practices:14
- jason_turner_cpp23_best_practices:15
- jason_turner_cpp23_best_practices:16
- jason_turner_cpp23_best_practices:17
- jason_turner_cpp23_best_practices:19
- jason_turner_cpp23_best_practices:22

#### Source notes

- Source references are traceability anchors only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.verify.execution.exception_unavailable_or_too_expensive
  when: tool_unavailable == true or platform_constraint == true or verification_cost_excessive == true
  allow:
  - verification_not_run
  require:
  - Explain why the check was not run.
  - Report the closest lower-cost or available check that was run instead.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.verification.execution.verify.execution_report_review
  type: llm_self_check
  applies_to:
  - verification_execution
  severity: advisory
  prompt: Check that final output reports actual verification commands, results, skipped checks, and reasons proportionate to the C++ change risk.
```

#### Effective rule examples

```yaml
cpp_change:
  task_context:
    language: cpp
    task_type: write_code
  effective_rules:
    soft:
    - Discover project-supported verification entrypoints before choosing validation commands.
    - Run relevant low-cost tests or build checks when the local environment supports them.
risky_cpp_change:
  task_context:
    language: cpp
    task_type: refactor_code
    safety_critical: true
    parameter_kind: contiguous_range
  effective_rules:
    soft:
    - Prioritize targeted tests or focused build checks for risky C++ changes.
    - Prefer an available sanitizer, static analysis, or warning-based check for lifetime, bounds, concurrency, or UB risk.
```

#### Authoring notes

- This skill owns agent execution behavior for verification after code changes.
- It does not require every tool on every task; verification must be proportional to risk, local availability, and user intent.
- Tool capability inventory remains in cpp.verification.tooling.
