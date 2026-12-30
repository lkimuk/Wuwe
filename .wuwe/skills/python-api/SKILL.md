---
name: Python API Design
command: python-api
description: Design function, class, protocol and typing contracts for Python callers.
references: on-demand
---

Start with a minimal caller and failure case. Check defaults, mutability, decorators, type narrowing, protocol boundaries and compatibility. Compare the old and new public signatures.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [Pythonic Baseline](references/pythonic-baseline.md)
- [Python Interfaces And Typing](references/interfaces-and-typing.md)
- [Python Classes And Protocols](references/classes-protocols.md)
- [Python Function Contracts](references/function-contracts.md)
- [Python Static Typing](references/static-typing.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
