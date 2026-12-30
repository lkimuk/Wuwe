---
name: CMake Presets and Testing
command: cmake-testing
description: Configure reproducible presets, toolchains, CTest, optional analysis and sanitizers.
references: on-demand
---

Match generator, toolchain and configuration to CI. Confirm tests are discovered and executed, not just built. Compare the default build with opt-in diagnostics and check that flags do not leak to consumers.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [CMake Target Model](references/target-model.md)
- [CMake Testing and Analysis](references/testing-and-analysis.md)
- [CMake Presets and Toolchains](references/presets-toolchains.md)
- [CMake Compiler Options](references/compiler-options.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
