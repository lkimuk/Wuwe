---
name: C++ Coroutines and Execution
command: cpp-execution
description: Review coroutine suspension, task results, cancellation, executors and parallel execution policies.
references: on-demand
---

Track the coroutine frame, captures, resumption context and final destruction. Account for rejected work, exception delivery, cancellation and side effects under each execution policy.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [C++ Undefined Behavior Safety](references/undefined-behavior.md)
- [C++ Data Race Safety](references/data-race-safety.md)
- [C++ Ownership And Lifetime Safety](references/ownership-and-lifetime.md)
- [C++ Thread Lifetime](references/thread-lifetime.md)
- [C++ Standard Availability](references/standard-availability.md)
- [C++ Coroutines And Advanced Execution](references/coroutines-and-execution.md)
- [C++ Error Model](references/error-model.md)
- [C++ Tasks And Futures](references/tasks-and-futures.md)
- [C++ Thread Pools And Executors](references/thread-pools-executors.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
