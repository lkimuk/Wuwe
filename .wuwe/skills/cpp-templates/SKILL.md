---
name: C++ Generic Constraints
command: cpp-templates
description: Review template constraints, detection, overload participation, variation points and diagnostics.
---

Identify intended valid and invalid instantiations. Check overload ambiguity and substitution failures in the actual standard mode. Prefer a smaller non-template boundary when variation is incidental.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Included guidance

- [C++ Standard Availability](references/standard-availability.md)
- [C++ Generic Constraints](references/generic-constraints.md)
- [C++17 Best Practices](references/cpp17-best-practices.md)
- [C++20 Best Practices](references/cpp20-best-practices.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
