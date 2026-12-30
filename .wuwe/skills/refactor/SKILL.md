---
name: Behavior-Preserving Refactoring
command: refactor
description: Group related state and behavior, clarify dependency direction and extract shared structure only where justified.
references: on-demand
---

Map dependencies and observable behavior first. Compare the reasons each duplicate changes. Keep incidental similarity local. Plan small independently verifiable steps and check for cycles after each move.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [Generic Complexity Reduction](references/complexity-reduction.md)
- [Generic Component Grouping](references/component-grouping.md)
- [Generic Hierarchy Cleanup](references/hierarchy-cleanup.md)
- [Generic Duplication Extraction](references/duplication-extraction.md)
- [Generic Parameterized Abstraction](references/parameterized-abstraction.md)
- [Generic Expressive Implementation](references/expressive-implementation.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
