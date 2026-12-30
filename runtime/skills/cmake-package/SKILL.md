---
name: CMake Package Review
command: cmake-package
description: Verify installation, exported targets, dependency discovery and consumption of a relocated SDK.
references: on-demand
---

Review only unless asked to edit. Start from the documented consumer contract. Trace install(EXPORT), config and version files, public headers, compiler features and transitive link inputs. Separate build and install interfaces. Use fresh build trees and an isolated prefix; move the installation so its original path is unavailable. Verify selected configs, imported locations, compile and link paths, then run the consumer tests. Distinguish legitimate external dependencies from leaked paths. Report the first failing step and evidence, not a static guess. Never publish a package as part of review.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [CMake Target Model](references/target-model.md)
- [CMake Usage Requirements](references/usage-requirements.md)
- [CMake Install Export and Package](references/install-export-package.md)
- [CMake Dependency and Package Management](references/package-management.md)

Adapted from ai-policy-runtime (Apache-2.0) for Wuwe Desktop.
