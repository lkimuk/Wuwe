---
name: CMake Targets
command: cmake-targets
description: Review target boundaries, transitive usage requirements, compiler options and generated sources.
---

Follow a consumer from target_link_libraries to its effective compile and link commands. Check private versus public requirements and rebuild generated outputs after changing their inputs.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Included guidance

- [CMake Target Model](references/target-model.md)
- [CMake Usage Requirements](references/usage-requirements.md)
- [CMake Compiler Options](references/compiler-options.md)
- [CMake Sources Options and Modules](references/sources-options-modules.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
