### C++ Allocation Control

Allocation policy for avoiding unnecessary dynamic allocation and using capacity planning where appropriate.

Module `cpp.performance.allocation_control` · 1.0.0 · adapted from `skills/domain/cpp/performance/allocation_control.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.resource_management.raii`.

#### Avoid unnecessary dynamic allocation

`cpp.alloc.avoid_unnecessary_dynamic_allocation` · **soft**

- **when**: `language == "cpp" and (allocation_sensitive == true or hot_path == true or performance_critical == true)`
- **should_not**: Avoid unnecessary dynamic allocation and make any required allocation policy explicit in allocation-sensitive code.
- **target**: `allocation`
- **action**: `discourage`
- **rationale**: Allocation adds cost, failure paths, and sometimes latency variance.
- **unless**: `custom_allocator_required == true`
- **require**:
  - If custom allocation is used, explain the ownership, lifetime, and performance reason.
  - Keep allocator-specific code localized behind a clear abstraction.

#### Prefer automatic storage when lifetime is local

`cpp.alloc.prefer_automatic_storage_when_lifetime_is_local` · **soft**

- **when**: `language == "cpp" and (allocation_sensitive == true or hot_path == true or performance_critical == true)`
- **should**: Prefer automatic storage for local objects when lifetime and size make it appropriate.
- **target**: `allocation`
- **action**: `recommend`
- **rationale**: Local automatic objects simplify ownership and give optimizers more opportunity to remove unnecessary storage.

#### Reserve capacity when size is known

`cpp.alloc.reserve_when_size_known` · **soft**

- **when**: `language == "cpp" and expected_size_known == true`
- **should**: Reserve capacity when the required size is known or can be cheaply estimated.
- **target**: `allocation`
- **action**: `recommend`
- **rationale**: Reserving can avoid repeated reallocations.

#### Prefer array or vector for contiguous storage

`cpp.alloc.prefer_array_or_vector_for_locality` · **soft**

- **when**: `language == "cpp" and (allocation_sensitive == true or hot_path == true or performance_critical == true)`
- **should**: Prefer std::array for fixed-size data and std::vector for dynamic contiguous data when their semantics fit.
- **target**: `allocation`
- **action**: `recommend`
- **rationale**: Contiguous storage is cache-friendly, optimizer-friendly, and easier to reason about than node-based storage in many hot or allocation-sensitive paths.

#### Localize custom allocation strategies

`cpp.alloc.localize_custom_allocation_strategy` · **soft**

- **when**: `language == "cpp" and custom_allocator_required == true`
- **should**: Keep PMR or custom allocator usage localized behind a clear ownership and lifetime boundary.
- **target**: `allocation`
- **action**: `recommend`
- **rationale**: Custom allocation can be valuable in hotspots, but spreading allocation policy through ordinary code increases coupling and lifetime risk.

#### Avoid initializer_list for non-trivial allocation-sensitive data

`cpp.alloc.avoid_initializer_list_for_non_trivial_hot_data` · **soft**

- **when**: `language == "cpp" and (allocation_sensitive == true or hot_path == true or performance_critical == true)`
- **should_not**: Avoid std::initializer_list construction for non-trivial or move-only element types when copies, moves, or allocations matter.
- **target**: `allocation`
- **action**: `discourage`
- **rationale**: initializer_list elements are const, which can force copies or prevent moving for non-trivial element types.

#### Avoid unnecessary type erasure in hot paths

`cpp.alloc.avoid_unnecessary_type_erasure_in_hot_paths` · **soft**

- **when**: `language == "cpp" and hot_path == true`
- **should_not**: Avoid unnecessary std::function or similar type-erased call wrappers in hot paths unless their allocation and dispatch costs are acceptable.
- **target**: `hot_path`
- **action**: `discourage`
- **rationale**: Type erasure can add indirect calls, larger objects, and possible dynamic allocation in latency-sensitive code.

#### Avoid premature optimization outside hot paths

`cpp.alloc.avoid_premature_optimization` · **soft**

- **when**: `language == "cpp" and allocation_sensitive == true and hot_path != true`
- **should_not**: Avoid allocation-focused micro-optimizations outside hot paths unless there is evidence of value.
- **target**: `allocation`
- **action**: `discourage`
- **rationale**: Allocation changes should preserve clarity unless there is a performance reason.

#### Prefer clarity outside hot paths

`cpp.alloc.preference_clarity_outside_hot_path` · **preference**

- **when**: `language == "cpp" and allocation_sensitive == true and hot_path != true`
- **prefer**: `maintainability`
- **over**:
  - micro_optimization
- **target**: `allocation`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:Per.14
- cpp_core_guidelines:Per.15
- cpp_core_guidelines:SL.con.2
- jason_turner_cpp23_best_practices:32
- jason_turner_cpp23_best_practices:34
- jason_turner_cpp23_best_practices:35
- jason_turner_cpp23_best_practices:59
- jason_turner_cpp23_best_practices:60

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.alloc.exception_allocator_policy
  when: custom_allocator_required == true
  allow:
  - custom_allocation_strategy
  require:
  - Explain allocator ownership and lifetime.
  - Keep allocation policy visible.
```

#### Verification

```yaml
static_checks:
- id: cpp.performance.allocation_control.verify.performance_unnecessary_copy_initialization
  type: static_analysis
  applies_to:
  - allocation
  severity: warning
  check: performance-unnecessary-copy-initialization
llm_self_check:
- id: cpp.performance.allocation_control.verify.allocation_review
  type: llm_self_check
  applies_to:
  - allocation
  severity: advisory
  prompt: Review whether allocation choices are justified by task context and measured needs.
```

#### Effective rule examples

```yaml
hot_path_alloc:
  task_context:
    language: cpp
    hot_path: true
  effective_rules:
    soft:
    - Avoid unnecessary dynamic allocation.
    - Prefer std::array for fixed-size data and std::vector for dynamic contiguous data when their semantics fit.
```

#### Authoring notes

- Allocation guidance should be stricter in hot paths and more conservative elsewhere.
