---
name: C++ Verification
command: cpp-verify
description: Select and run focused C++ builds, tests, diagnostics and instrumentation appropriate to the change.
---

Inspect project presets, test targets and CI before choosing checks. Report actual commands, outcomes, unsupported tools and what remains untested. Distinguish a proposed command from an executed check.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Included guidance

- [C++ Standard Availability](references/standard-availability.md)
- [C++ Verification Tooling](references/tooling.md)
- [C++ Verification Execution](references/execution.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
