---
name: Python Packaging
command: python-packaging
description: Inspect Python project metadata, dependency groups, build isolation and installed command entry points.
references: on-demand
---

Identify the existing package manager and supported versions. Validate a built artifact from outside the source directory in a disposable environment; do not publish it.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [Pythonic Baseline](references/pythonic-baseline.md)
- [Python Project Packaging](references/project-packaging.md)
- [Python CLI Applications](references/cli-applications.md)
- [Python Testing Practices](references/testing-practices.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
