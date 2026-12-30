### C++ Generic Constraints

Template skill for clear generic constraints, C++20 concepts, readable C++17 fallback constraints, and understandable diagnostics.

Module `cpp.templates.generic_constraints` · 1.0.0 · adapted from `skills/domain/cpp/templates/generic_constraints.skill.yaml` (Apache-2.0).

Prerequisites included here: `cpp.standard.standard_availability`.

#### Prefer concepts in C++20 when constraints are part of the interface

`cpp.templates.prefer_concepts_cpp20` · **soft**

- **when**: `language == "cpp" and standard >= 20 and template_constraints_required == true`
- **unless**: `compatibility_with_cpp17_required == true`
- **should**: Prefer C++20 concepts and requires-clauses over SFINAE or std::enable_if when template constraints are part of the public interface.
- **target**: `template_constraints`
- **action**: `prefer`
- **prefer**: `concepts`
- **over**:
  - sfinae
  - std::enable_if
  - unconstrained_templates
- **require**:
  - If SFINAE or std::enable_if is used in C++20 code, explain the compatibility requirement.
  - Keep constraints visible near the template interface.
- **rationale**: Concepts make generic requirements visible, improve diagnostics, and reduce accidental overload participation.

#### Use readable SFINAE or type traits in pre-C++20 code

`cpp.templates.cpp17.prefer_readable_sfinae` · **soft**

- **when**: `language == "cpp" and standard < 20 and template_constraints_required == true`
- **should**: Use readable SFINAE, std::enable_if, or type traits when template constraints are required in pre-C++20 code.
- **target**: `template_constraints`
- **action**: `recommend`
- **require**:
  - Keep constraints close to the template interface.
  - Avoid obscure substitution tricks when a clearer trait, helper alias, or overload structure is available.
- **rationale**: Pre-C++20 code cannot use standard concepts, but constraints should still express semantic requirements clearly.

#### Avoid unconstrained templates when constraints are semantically required

`cpp.templates.avoid_unconstrained_templates` · **soft**

- **when**: `language == "cpp" and template_constraints_required == true`
- **should_not**: Avoid exposing unconstrained template interfaces when the valid argument set has meaningful semantic requirements.
- **target**: `template_constraints`
- **action**: `discourage`
- **rationale**: Unconstrained templates can produce unclear errors and accidental overload participation.

#### Keep template diagnostics understandable

`cpp.templates.keep_diagnostics_understandable` · **soft**

- **when**: `language == "cpp" and template_constraints_required == true`
- **should**: Structure generic constraints so invalid arguments fail with actionable diagnostics near the template interface.
- **target**: `template_diagnostics`
- **action**: `recommend`
- **rationale**: Generic code should fail in ways that help users understand violated requirements.

#### Extract template abstraction for type or policy variation

`cpp.templates.extract_template_for_type_or_policy_variation` · **soft**

- **when**: `language == "cpp" and cpp_template_abstraction_candidate == true`
- **should**: Extract a template function, template class, constrained overload, or policy parameter when similar C++ implementations share most control or data flow and differ only by a small number of type or policy decisions.
- **target**: `template_abstraction`
- **action**: `recommend`
- **require**:
  - Keep variation points explicit and named.
  - Keep diagnostics understandable near the template interface.
  - Prefer concepts or requires-clauses in C++20 when constraints are part of the public interface.
- **rationale**: A well-scoped template abstraction removes duplicated structure while making type and policy variation reviewable.

#### Avoid template abstraction for incidental similarity

`cpp.templates.avoid_template_abstraction_for_incidental_similarity` · **soft**

- **when**: `language == "cpp"`
- **should_not**: Avoid introducing a template abstraction when the similarity is incidental, variation points are unclear, or the resulting API and diagnostics become harder to understand than the specialized implementations.
- **target**: `template_abstraction`
- **action**: `discourage`
- **rationale**: Template abstraction is useful only when it reduces net complexity without hiding intent or producing confusing errors.

#### Prefer if constexpr over SFINAE for internal compile-time branching

`cpp.templates.prefer_if_constexpr_over_sfinae_for_internal_branching` · **soft**

- **when**: `language == "cpp" and standard >= 17 and template_constraints_required == true`
- **should**: Prefer if constexpr for internal compile-time branching when overload participation does not need to be constrained.
- **target**: `template_constraints`
- **action**: `recommend`
- **rationale**: if constexpr keeps compile-time branching local and more readable than substitution-based control flow.

#### Factor parameter-independent code out of templates

`cpp.templates.factor_parameter_independent_code` · **soft**

- **when**: `language == "cpp" and cpp_template_abstraction_candidate == true`
- **should**: Move code that does not depend on template parameters out of templates when doing so preserves clarity and reduces compile-time or binary cost.
- **target**: `template_abstraction`
- **action**: `recommend`
- **rationale**: Shared non-template helpers can reduce repeated instantiation while still allowing the optimizer to inline when profitable.

#### Prefer named semantic concepts over repeated ad-hoc requires expressions

`cpp.templates.preference_named_concepts` · **preference**

- **when**: `language == "cpp" and standard >= 20 and template_constraints_required == true`
- **prefer**: `named_semantic_concept`
- **over**:
  - repeated_ad_hoc_requires_expression
- **target**: `template_constraints`
- **action**: `prefer`
- **rationale**: Named concepts make repeated semantic requirements reusable, searchable, and easier to understand at API boundaries.

#### Sources

- cpp_core_guidelines:T.10
- cpp_core_guidelines:T.20
- cpp_core_guidelines:T.24
- jason_turner_cpp23_best_practices:36
- jason_turner_cpp23_best_practices:55
- jason_turner_cpp23_best_practices:56

#### Source notes

- Source references are traceability anchors only; rules are reconstructed into project-owned Skill guidance.

#### Exceptions

```yaml
- id: cpp.templates.exception_cpp17_compatibility
  when: compatibility_with_cpp17_required == true
  allow:
  - sfinae
  - std::enable_if
  - type_traits_constraints
  require:
  - Keep constraints readable.
  - Explain the compatibility requirement.
  - Do not recommend C++20 concepts when the task requires C++17 compatibility.
```

#### Verification

```yaml
llm_self_check:
- id: cpp.templates.review_constraints
  type: llm_self_check
  applies_to:
  - template_constraints
  - template_diagnostics
  severity: advisory
  prompt: Check whether template requirements are explicit, readable, and appropriate for the selected C++ standard. In C++20, prefer concepts when constraints are part of the interface. In C++17, ensure SFINAE, std::enable_if, or type traits remain readable and close to the template interface.
- id: cpp.templates.review_standard_version
  type: llm_self_check
  applies_to:
  - standard_availability
  - template_constraints
  severity: warning
  prompt: Verify that C++20 concepts are not recommended for C++17 tasks unless the project explicitly provides a compatibility abstraction or polyfill.
```

#### Effective rule examples

```yaml
cpp20_template_constraints:
  task_context:
    language: cpp
    standard: 20
    template_constraints_required: true
  effective_rules:
    soft:
    - Prefer C++20 concepts and requires-clauses over SFINAE or std::enable_if when template constraints are part of the public interface.
    - Avoid exposing unconstrained template interfaces when the valid argument set has meaningful semantic requirements.
    preference:
    - Prefer named semantic concepts over repeated ad-hoc requires expressions.
cpp17_template_constraints:
  task_context:
    language: cpp
    standard: 17
    template_constraints_required: true
  effective_rules:
    soft:
    - Use readable SFINAE, std::enable_if, or type traits when template constraints are required in pre-C++20 code.
    - Structure generic constraints so invalid arguments fail with actionable diagnostics near the template interface.
  not_expected:
  - Prefer C++20 concepts for C++17 template constraints.
cpp_template_abstraction:
  task_context:
    language: cpp
    standard: 20
    cpp_template_abstraction_candidate: true
    template_constraints_required: true
  effective_rules:
    soft:
    - Extract a template function, template class, constrained overload, or policy parameter when similar C++ implementations share most control or data flow and differ only by a small number of type or policy decisions.
    - Avoid introducing a template abstraction when the similarity is incidental, variation points are unclear, or the resulting API and diagnostics become harder to understand than the specialized implementations.
    - Factor parameter-independent code out of templates when it preserves clarity and reduces repeated instantiation.
```

#### Authoring notes

- Source references are for auditability only; do not mirror C++ Core Guidelines structure mechanically.
- The task_analysis section generates context from text features; it is advisory activation metadata, not policy.
- Do not recommend C++20 concepts for C++17 tasks.
- This skill depends on standard availability checks to prevent C++20-only recommendations in C++17 tasks.
- Keep this Skill focused on generic interface constraints and diagnostics.
