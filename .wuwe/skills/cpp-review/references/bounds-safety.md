### C++ Bounds Safety

Bounds and range access policy for safe C++ indexing, pointer use, and range abstractions.

Module `cpp.safety.bounds_safety` · 1.0.0 · adapted from `skills/domain/cpp/safety/bounds_safety.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.safety.undefined_behavior`.

#### Do not use unchecked bounds access when range safety is not proven

`cpp.bounds.no_unproven_unchecked_access` · **hard**

- **when**: `language == "cpp"`
- **must_not**: Do not use unchecked bounds access unless the valid range is proven by a clear invariant.
- **target**: `bounds_safety`
- **action**: `forbid`
- **rationale**: Indexing or pointer access must be guarded by a proven range invariant.

#### Prefer range-aware abstractions

`cpp.bounds.prefer_range_abstractions` · **soft**

- **when**: `language == "cpp"`
- **should**: Prefer range-aware abstractions that keep pointer and extent information together.
- **target**: `bounds_safety`
- **action**: `recommend`
- **rationale**: Containers, iterators, algorithms, and views communicate extent better than raw pointer arithmetic.

#### Prefer std::span for non-owning contiguous ranges in C++20

`cpp.bounds.prefer_span_for_contiguous_ranges_cpp20` · **soft**

- **when**: `language == "cpp" and standard >= 20 and parameter_kind == "contiguous_range" and ownership_required == false`
- **should**: Use std::span to keep pointer and extent together for non-owning contiguous range access in C++20 and later.
- **target**: `contiguous_range_parameter`
- **action**: `recommend`
- **rationale**: std::span couples pointer and extent for non-owning contiguous data.
- **require**:
  - Do not recommend std::span for C++17 tasks unless a project-approved compatibility abstraction exists.

#### Avoid raw pointer arithmetic unless justified

`cpp.bounds.avoid_pointer_arithmetic` · **soft**

- **when**: `language == "cpp"`
- **should_not**: Avoid raw pointer arithmetic unless a localized, justified invariant proves it safe.
- **target**: `bounds_safety`
- **action**: `discourage`
- **rationale**: Pointer arithmetic hides range invariants and is hard for tools and reviewers to validate.
- **unless**: `hot_path == true`
- **require**:
  - If raw pointer arithmetic is used, state the bounds invariant and keep the operation localized.
  - Use range-aware abstractions outside the justified low-level section.

#### Prefer algorithms or views for range logic when they fit

`cpp.bounds.prefer_algorithms_or_views_for_range_logic` · **soft**

- **when**: `language == "cpp" and range_operation == true`
- **should**: Prefer standard algorithms, ranges, or views when they directly express the range logic and preserve clear lifetime and complexity.
- **target**: `bounds_safety`
- **action**: `recommend`
- **rationale**: Algorithms and views often remove hand-written indexing and boundary checks while making intent reviewable.

#### Do not reuse stateful views when the source can change

`cpp.bounds.do_not_reuse_stateful_views_when_source_can_change` · **soft**

- **when**: `language == "cpp" and range_operation == true`
- **should_not**: Avoid reusing range views across source mutations or lifetime changes unless the view's state, caching, and invalidation behavior are proven.
- **target**: `bounds_safety`
- **action**: `discourage`
- **rationale**: Views can hold state or cached iterators, so reuse can produce surprising results or dangling access when the underlying range changes.

#### Prefer explicit range intent over pointer conventions

`cpp.bounds.preference_range_intent` · **preference**

- **when**: `language == "cpp"`
- **prefer**: `range_extent_type`
- **over**:
  - pointer_convention
- **target**: `parameter_passing`
- **action**: `prefer`

#### Sources

- cpp_core_guidelines:Bounds.1
- cpp_core_guidelines:Bounds.2
- cpp_core_guidelines:Bounds.3
- cpp_core_guidelines:F.24
- jason_turner_cpp23_best_practices:48
- jason_turner_cpp23_best_practices:49
- jason_turner_cpp23_best_practices:50
- jason_turner_cpp23_best_practices:51

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.bounds.exception_hot_path_pointer_arithmetic
  when: hot_path == true
  allow:
  - raw_pointer_arithmetic
  require:
  - Explain the measured hot-path reason.
  - State the bounds invariant.
  - Keep the unsafe operation localized.
```

#### Verification

```yaml
static_checks:
- id: cpp.safety.bounds_safety.verify.cppcoreguidelines_pro_bounds_pointer_arithmetic
  type: static_analysis
  applies_to:
  - bounds_safety
  - contiguous_range_parameter
  - parameter_passing
  severity: warning
  check: cppcoreguidelines-pro-bounds-pointer-arithmetic
sanitizers:
- id: cpp.safety.bounds_safety.verify.address_sanitizer
  type: sanitizer
  applies_to:
  - bounds_safety
  - contiguous_range_parameter
  - parameter_passing
  severity: error
  tool: address_sanitizer
llm_self_check:
- id: cpp.safety.bounds_safety.verify.bounds_invariant_review
  type: llm_self_check
  applies_to:
  - bounds_safety
  - contiguous_range_parameter
  - parameter_passing
  severity: advisory
  prompt: Check whether range bounds are proven or represented by range-aware abstractions.
```

#### Effective rule examples

```yaml
cpp20_span_input:
  task_context:
    language: cpp
    standard: 20
    parameter_kind: contiguous_range
  effective_rules:
    soft:
    - Prefer std::span for non-owning contiguous range input.
    - Prefer algorithms or views for range logic when they directly express the operation.
```

#### Authoring notes

- This skill covers bounds safety; string-like input is handled separately by standard-version API skills.
