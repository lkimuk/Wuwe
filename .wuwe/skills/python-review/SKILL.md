---
name: Python Code Review
command: python-review
description: Review Python control flow, naming, imports, resource handling, annotations and tests.
references: on-demand
---

Check project conventions and supported Python versions. Trace behavior through imports, errors and cleanup. Use type and test guidance only where relevant; avoid unrelated packaging or framework changes.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [Pythonic Baseline](references/pythonic-baseline.md)
- [Python Readability And Naming](references/readability-and-naming.md)
- [Python Data Model And Control Flow](references/data-model-and-control-flow.md)
- [Python Resources And Errors](references/resources-and-errors.md)
- [Python Static Typing](references/static-typing.md)
- [Python Testing Practices](references/testing-practices.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
