---
name: C++ Library API Design
command: cpp-api
description: Design C++ library contracts for ownership, parameters, errors and version-appropriate vocabulary types.
references: on-demand
---

Start with caller examples, the supported standard and compatibility constraints. Show lifetime, nullability, transfer and error semantics in signatures. Do not recommend newer facilities just because they appear below.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [C++ Core Baseline](references/language-baseline.md)
- [C++ Ownership And Lifetime Safety](references/ownership-and-lifetime.md)
- [C++ Interface Intent](references/interface-intent.md)
- [C++ Ownership In Interfaces](references/ownership-in-interfaces.md)
- [C++ Parameter Passing](references/parameter-passing.md)
- [C++ Error Model](references/error-model.md)
- [C++ Standard Availability](references/standard-availability.md)
- [C++17 Best Practices](references/cpp17-best-practices.md)
- [C++20 Best Practices](references/cpp20-best-practices.md)
- [C++ Source File Organization](references/source-file-organization.md)
- [C++ Undefined Behavior Safety](references/undefined-behavior.md)
- [C++23 Best Practices](references/cpp23-best-practices.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
