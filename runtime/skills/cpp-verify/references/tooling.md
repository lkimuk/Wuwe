### C++ Verification Tooling

Verification skill for C++ tests, warnings, static analysis, sanitizers, fuzzing, CI matrices, multiple compilers, and build/package tooling.

Module `cpp.verification.tooling` · 1.0.0 · adapted from `skills/domain/cpp/verification/tooling.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.standard.standard_availability`.

#### Require a single test command

`cpp.verify.require_single_test_command` · **soft**

- **when**: `language == "cpp" and task_type == "review_code"`
- **should**: Provide or preserve a single command that runs the relevant C++ test suite.
- **target**: `verification`
- **action**: `recommend`
- **verification**:
  - test_command_available
- **rationale**: Tests that require ad-hoc manual steps are less likely to be run during implementation, review, or CI.

#### Enable actionable compiler warnings

`cpp.verify.enable_compiler_warnings` · **soft**

- **when**: `language == "cpp" and task_type == "review_code"`
- **should**: Enable actionable compiler warnings appropriate for the selected compiler and standard mode.
- **target**: `verification`
- **action**: `recommend`
- **verification**:
  - compiler_warnings_enabled
- **rationale**: Compiler warnings are the first static analysis layer and often catch real portability, lifetime, and initialization bugs.

#### Use static analysis for enforceable checks

`cpp.verify.use_static_analysis` · **soft**

- **when**: `language == "cpp" and task_type == "review_code"`
- **should**: Use static analysis tools such as clang-tidy, cppcheck, CodeQL, or project-specific checks for enforceable C++ risks.
- **target**: `verification`
- **action**: `recommend`
- **verification**:
  - static_analysis_configured
- **rationale**: Static analysis turns recurring code review findings into repeatable checks.

#### Use sanitizers for memory and UB risks

`cpp.verify.use_sanitizers_for_memory_and_ub` · **soft**

- **when**: `language == "cpp" and task_type == "review_code"`
- **should**: Run sanitizer builds for memory, lifetime, undefined behavior, and concurrency risks when supported by the toolchain.
- **target**: `verification`
- **action**: `recommend`
- **verification**:
  - sanitizer_builds_configured
- **rationale**: ASan, UBSan, TSan, and related tools expose failures that ordinary unit tests and static checks may miss.

#### Cover debug, release, and sanitizer modes

`cpp.verify.cover_debug_release_and_sanitizer_modes` · **soft**

- **when**: `language == "cpp" and task_type == "review_code"`
- **should**: Cover Debug, Release, and sanitizer-enabled configurations when risk or platform support justifies the matrix cost.
- **target**: `verification`
- **action**: `recommend`
- **verification**:
  - build_matrix_review
- **rationale**: Optimizers can expose or hide different classes of undefined behavior, and sanitizer instrumentation changes runtime behavior.

#### Use multiple compilers when portability matters

`cpp.verify.use_multiple_compilers_when_portability_matters` · **soft**

- **when**: `language == "cpp" and task_type == "review_code"`
- **should**: Test with more than one supported compiler when portability, standard conformance, or cross-platform behavior matters.
- **target**: `verification`
- **action**: `recommend`
- **verification**:
  - compiler_matrix_review
- **rationale**: Different compilers diagnose different issues and exercise different interpretations of the standard.

#### Add fuzzing for untrusted or parser-like inputs

`cpp.verify.add_fuzzing_for_untrusted_or_parser_inputs` · **soft**

- **when**: `language == "cpp" and task_type == "review_code"`
- **should**: Add fuzzing or mutation-style testing for parsers, binary inputs, protocol inputs, or public APIs that consume malformed or untrusted data.
- **target**: `verification`
- **action**: `recommend`
- **verification**:
  - fuzzing_review
- **rationale**: Fuzzing explores input combinations humans are unlikely to write by hand, especially when paired with sanitizers.

#### Use build generators and package managers deliberately

`cpp.verify.use_build_generators_and_package_managers` · **soft**

- **when**: `language == "cpp" and task_type == "review_code"`
- **should**: Use build generators and package managers deliberately to make build, dependency, and CI behavior reproducible.
- **target**: `verification`
- **action**: `recommend`
- **verification**:
  - build_dependency_tooling_review
- **rationale**: CMake, Meson, Bazel, vcpkg, Conan, or CPM-style tooling can reduce platform-specific drift when managed as part of the project contract.

#### Prefer repeatable tooling over manual verification

`cpp.verify.preference_repeatable_tooling` · **preference**

- **when**: `language == "cpp" and task_type == "review_code"`
- **prefer**: `repeatable_tooling`
- **over**:
  - manual_verification
- **target**: `verification`
- **action**: `prefer`
- **rationale**: Repeatable tool commands make verification observable, automatable, and reviewable.

#### Sources

- jason_turner_cpp23_best_practices:14
- jason_turner_cpp23_best_practices:15
- jason_turner_cpp23_best_practices:16
- jason_turner_cpp23_best_practices:17
- jason_turner_cpp23_best_practices:18
- jason_turner_cpp23_best_practices:19
- jason_turner_cpp23_best_practices:20
- jason_turner_cpp23_best_practices:21
- jason_turner_cpp23_best_practices:22
- jason_turner_cpp23_best_practices:23
- jason_turner_cpp23_best_practices:24

#### Source notes

- Source references are traceability anchors only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.verify.exception_tool_unavailable
  when: tool_unavailable == true or platform_constraint == true
  allow:
  - reduced_verification_matrix
  require:
  - Explain which tool or platform constraint prevents the check.
  - Keep the closest available verification path documented.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.verification.tooling.verify.tooling_plan_review
  type: llm_self_check
  applies_to:
  - verification
  severity: advisory
  prompt: Review whether tests, warnings, static analysis, sanitizers, and CI coverage are proportionate to the task risk and selected C++ standard.
```

#### Effective rule examples

```yaml
verification_task:
  task_context:
    language: cpp
    task_type: review_code
  effective_rules:
    soft:
    - Provide or preserve a single command that runs the relevant C++ test suite.
    - Run sanitizer builds for memory, lifetime, undefined behavior, and concurrency risks when supported by the toolchain.
```

#### Authoring notes

- This skill owns cross-cutting verification strategy only.
- Concrete safety, lifetime, bounds, and resource risks remain owned by their semantic skills.
- Do not put API design or implementation style preferences in this skill.
