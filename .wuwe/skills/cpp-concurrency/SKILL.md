---
name: C++ Concurrency Review
command: cpp-concurrency
description: Trace threads, locks, condition variables, futures, executor shutdown and cancellation.
references: on-demand
---

Review only unless asked to edit. Follow submission, start, cancellation, completion and destruction. Identify the owners, lock order, wait predicates and happens-before edges. Prove a reachable interleaving, check for serialization and distinguish a data race from a logical race. Use gates and bounded waits, not timing luck. Report the location, impact, smallest fix, regression and unverified paths. For atomics or coroutine frames use /cpp-atomics or /cpp-execution separately.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Wuwe checks

For Wuwe, start at `runtime/src/runtime_agent_host_service.cpp` and its header. Distinguish Stop, executor acknowledgement, the terminal write and actual exit. Check stale owners on resume, Qt thread affinity, queued callbacks and event-loop progress. From a configured test build run `ctest -R '^wuwe_runtime_(backend|controller|agent_host)_tests$' --no-tests=error --output-on-failure` with the correct configuration.

Fixed cases, not current findings: [cancellation conflicts](references/cancellation-conflicts.md), [worker ownership](references/worker-ownership.md), [async lease lifetime](references/async-lease-lifetime.md).

## Available on demand

- [C++ Undefined Behavior Safety](references/undefined-behavior.md)
- [C++ Data Race Safety](references/data-race-safety.md)
- [C++ Ownership And Lifetime Safety](references/ownership-and-lifetime.md)
- [C++ Thread Lifetime](references/thread-lifetime.md)
- [C++ RAII Resource Management](references/raii.md)
- [C++ Synchronization And Locks](references/synchronization-and-locks.md)
- [C++ Condition Variables](references/condition-variables.md)
- [C++ Error Model](references/error-model.md)
- [C++ Tasks And Futures](references/tasks-and-futures.md)
- [C++ Thread Pools And Executors](references/thread-pools-executors.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
