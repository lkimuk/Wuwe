### C++ RAII Resource Management

Resource-management skill requiring RAII, exception-safe cleanup, and explicit ownership.

Module `cpp.resource_management.raii` · 1.0.0 · adapted from `skills/domain/cpp/resource_management/raii.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.safety.ownership_and_lifetime`.

#### Require deterministic release for acquired resources

`cpp.raii.no_leaked_owned_resource` · **hard**

- **when**: `language == "cpp"`
- **must_not**: Do not acquire resources without binding them to a deterministic owner or release path.
- **target**: `resource_lifetime`
- **action**: `forbid`
- **rationale**: Every owned resource must be released by a deterministic owner.

#### Prefer RAII for resource acquisition and release

`cpp.raii.prefer_raii` · **soft**

- **when**: `language == "cpp"`
- **should**: Prefer RAII and standard ownership types over manual resource release when resource ownership is required.
- **target**: `resource_lifetime`
- **action**: `recommend`
- **rationale**: RAII keeps cleanup tied to object lifetime and works under exceptions.

#### Avoid naked new and delete in application code

`cpp.raii.avoid_naked_new_delete` · **soft**

- **when**: `language == "cpp"`
- **should_not**: Avoid naked new and delete in application code; use standard owners, containers, or RAII wrappers instead.
- **target**: `ownership`
- **action**: `discourage`
- **rationale**: Direct allocation and release split ownership and make errors easy.
- **unless**: `custom_allocator_required == true`
- **require**:
  - If manual allocation primitives are required, hide them behind an owning abstraction.
  - Document cleanup and exception behavior.

#### Prefer standard ownership types and containers

`cpp.raii.prefer_standard_owners` · **soft**

- **when**: `language == "cpp"`
- **should**: Prefer standard ownership types and containers for owned resources.
- **target**: `ownership`
- **action**: `recommend`
- **rationale**: Standard containers and smart pointers encode common ownership patterns.
- **unless**: `custom_allocator_required == true`
- **require**:
  - If standard owners are not used, provide an equivalent owner with deterministic cleanup.

#### Ensure cleanup is exception-safe

`cpp.raii.ensure_exception_safe_cleanup` · **soft**

- **when**: `language == "cpp"`
- **should**: Ensure cleanup remains exception-safe and does not rely on fragile manual release paths.
- **target**: `resource_lifetime`
- **action**: `recommend`
- **rationale**: Error paths must not bypass cleanup.

#### Prefer the rule of zero

`cpp.raii.prefer_rule_of_zero` · **soft**

- **when**: `language == "cpp"`
- **should**: Prefer the rule of zero by composing standard owners and value types instead of writing special member functions.
- **target**: `resource_lifetime`
- **action**: `recommend`
- **rationale**: Types without custom ownership logic are easier to move, copy, destroy, and audit for exception safety.

#### Follow the rule of five for manual resource owners

`cpp.raii.follow_rule_of_five_for_manual_resources` · **soft**

- **when**: `language == "cpp" and manual_lifetime_control == true`
- **should**: Define or delete the relevant copy, move, and destructor operations when a type must manually manage a resource.
- **target**: `resource_lifetime`
- **action**: `recommend`
- **require**:
  - Explain why manual resource management is required.
  - Preserve exception-safe cleanup and clear ownership transfer.
- **rationale**: Manual resource owners must make copy and move behavior explicit to avoid leaks, double release, or dangling access.

#### Prefer make_unique or make_shared for dynamic ownership

`cpp.raii.prefer_make_unique_or_make_shared` · **soft**

- **when**: `language == "cpp" and ownership_required == true`
- **should**: Prefer std::make_unique for exclusive dynamic ownership and std::make_shared only when shared ownership is genuinely required.
- **target**: `ownership`
- **action**: `recommend`
- **rationale**: Factory helpers make ownership construction explicit and reduce naked allocation sites.

#### Prefer single explicit ownership

`cpp.raii.preference_single_owner` · **preference**

- **when**: `language == "cpp"`
- **prefer**: `single_explicit_owner`
- **over**:
  - distributed_manual_cleanup
- **target**: `ownership`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:R.1
- cpp_core_guidelines:R.5
- cpp_core_guidelines:R.11
- cpp_core_guidelines:E.6
- jason_turner_cpp23_best_practices:39
- jason_turner_cpp23_best_practices:40
- jason_turner_cpp23_best_practices:58

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.raii.exception_low_level_allocator
  when: custom_allocator_required == true
  allow:
  - manual_allocation_primitive
  require:
  - Hide manual allocation behind an owning abstraction.
  - Provide clear cleanup and exception behavior.
```

#### Verification

```yaml
static_checks:
- id: cpp.resource_management.raii.verify.cppcoreguidelines_owning_memory
  type: static_analysis
  applies_to:
  - ownership
  - resource_lifetime
  severity: warning
  check: cppcoreguidelines-owning-memory
sanitizers:
- id: cpp.resource_management.raii.verify.leak_sanitizer
  type: sanitizer
  applies_to:
  - ownership
  - resource_lifetime
  severity: error
  tool: leak_sanitizer
- id: cpp.resource_management.raii.verify.address_sanitizer
  type: sanitizer
  applies_to:
  - ownership
  - resource_lifetime
  severity: error
  tool: address_sanitizer
llm_self_check:
- id: cpp.resource_management.raii.verify.resource_cleanup_review
  type: llm_self_check
  applies_to:
  - ownership
  - resource_lifetime
  severity: advisory
  prompt: Check whether ownership transfer, storage, and borrowing are explicit and justified.
```

#### Effective rule examples

```yaml
safe_generation:
  task_context:
    language: cpp
  effective_rules:
    soft:
    - Prefer RAII and standard owners over manual cleanup.
    - Prefer the rule of zero unless the type must manually own a resource.
```

#### Authoring notes

- RAII is a resource rule, not only a memory rule; apply it to files, locks, handles, and threads.
