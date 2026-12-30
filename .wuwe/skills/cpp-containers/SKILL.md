---
name: C++ Concurrent Containers
command: cpp-containers
description: Review compound operations, lock scope, safe access and ownership in concurrent containers.
references: on-demand
---

Trace an operation from lookup through the last use of its result. Try two clients interleaving a check and an update. Identify what remains protected after a lock is released and how invalidation is communicated.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [C++ Undefined Behavior Safety](references/undefined-behavior.md)
- [C++ Data Race Safety](references/data-race-safety.md)
- [C++ Ownership And Lifetime Safety](references/ownership-and-lifetime.md)
- [C++ RAII Resource Management](references/raii.md)
- [C++ Synchronization And Locks](references/synchronization-and-locks.md)
- [C++ Interface Intent](references/interface-intent.md)
- [C++ Concurrent Data Structures](references/concurrent-data-structures.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
