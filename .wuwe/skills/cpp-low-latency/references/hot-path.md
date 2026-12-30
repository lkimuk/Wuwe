### C++ Hot Path Performance

Low-latency hot-path policy that permits performance-sensitive choices only when safety is preserved.

Module `cpp.performance.hot_path` · 1.0.0 · adapted from `skills/domain/cpp/performance/hot_path.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.safety.undefined_behavior`, `cpp.safety.ownership_and_lifetime`.

#### In hot paths, preserve safety when choosing lower-level idioms

`cpp.hot_path.preserve_safety` · **soft**

- **when**: `language == "cpp" and hot_path == true`
- **should**: In hot paths, choose performance-sensitive idioms only when safety, ownership, and lifetime clarity are preserved.
- **target**: `hot_path`
- **action**: `recommend`
- **rationale**: Hot-path code may optimize aggressively, but safety and defined behavior remain mandatory.
- **require**:
  - Preserve safety, ownership clarity, lifetime clarity, and defined behavior.
  - Justify lower-level idioms with measured or expected hot-path benefit.

#### Minimize unnecessary allocation in hot paths

`cpp.hot_path.minimize_allocation` · **soft**

- **when**: `language == "cpp" and hot_path == true`
- **should_not**: Avoid unnecessary dynamic allocation, especially in hot paths or allocation-sensitive code.
- **target**: `allocation`
- **action**: `discourage`
- **rationale**: Allocation can add latency variance and hidden synchronization.

#### Avoid unnecessary copies in hot paths

`cpp.hot_path.avoid_unnecessary_copies` · **soft**

- **when**: `language == "cpp" and hot_path == true`
- **should_not**: Avoid unnecessary copies in hot paths unless the copy is intentional and justified.
- **target**: `hot_path`
- **action**: `discourage`
- **rationale**: Copies in critical loops should be intentional and measured.

#### Prefer cache-friendly data layout when relevant

`cpp.hot_path.prefer_cache_friendly_layout` · **soft**

- **when**: `language == "cpp" and hot_path == true`
- **should**: Prefer cache-friendly data layout when it is relevant to measured hot-path performance.
- **target**: `hot_path`
- **action**: `recommend`
- **rationale**: Memory layout can dominate latency in performance-critical code.

#### Prefer performance over readability only in safe hot paths

`cpp.hot_path.preference_performance_when_safe` · **preference**

- **when**: `language == "cpp" and hot_path == true`
- **prefer**: `performance`
- **over**:
  - readability
- **target**: `hot_path`
- **action**: `prefer`
- **rationale**: Performance can outrank local readability only when safety and invariants remain clear.
- **require**:
  - Performance may outrank readability only when safety and invariants remain clear.
  - Lower-level hot-path idioms require justification.

#### Sources

- cpp_core_guidelines:Per.1
- cpp_core_guidelines:Per.3
- cpp_core_guidelines:Per.15

#### Source notes

- Source references are for traceability only; rules are reconstructed into project-owned C++ Skill guidance.

#### Exceptions

```yaml
- id: cpp.hot_path.exception_lower_level_idiom
  when: hot_path == true
  allow:
  - lower_level_idiom_with_justification
  require:
  - Explain the measured or expected latency reason.
  - State safety and lifetime invariants.
  - Preserve defined behavior.
```

#### Verification

```yaml
static_checks:
- id: cpp.performance.hot_path.verify.performance_unnecessary_copy_initialization
  type: static_analysis
  applies_to:
  - allocation
  - hot_path
  severity: warning
  check: performance-unnecessary-copy-initialization
llm_self_check:
- id: cpp.performance.hot_path.verify.hot_path_tradeoff_review
  type: llm_self_check
  applies_to:
  - allocation
  - hot_path
  severity: advisory
  prompt: Review whether allocation choices are justified by task context and measured needs.
- id: cpp.performance.hot_path.verify.exception_justification_review
  type: llm_self_check
  applies_to:
  - allocation
  - hot_path
  severity: advisory
  prompt: Review whether allocation choices are justified by task context and measured needs.
```

#### Effective rule examples

```yaml
low_latency_queue:
  task_context:
    language: cpp
    hot_path: true
  effective_rules:
    soft:
    - Minimize unnecessary allocation and copies in hot paths.
    preference:
    - Prefer performance over readability only when safety is preserved.
```

#### Authoring notes

- This skill does not weaken safety skills; it only changes valid tradeoff ordering in hot paths.
