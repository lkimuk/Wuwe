---
name: C++ Low Latency
command: cpp-low-latency
description: Review hot paths, allocation, data layout, concurrency and latency trade-offs against a measurable budget.
references: on-demand
---

Name the workload, latency percentile and budget. Trace allocation, copies and blocking on the critical path. Compare a baseline and a change under equivalent conditions. The pack preference below applies only to proven hot paths and never overrides safety.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Pack preference: cpp.low_latency

```yaml
- id: cpp.low_latency.preference.performance_when_safe
  when: hot_path == true
  prefer: performance
  over: readability
  target: hot_path
  rationale: In hot paths, performance can outrank readability only when safety and defined behavior are preserved.
  action: prefer
  require:
  - Preserve safety, ownership, lifetime clarity, and defined behavior.
  - Justify lower-level hot-path idioms with measured or expected latency benefit.
```

## Available on demand

- [C++ Undefined Behavior Safety](references/undefined-behavior.md)
- [C++ Ownership And Lifetime Safety](references/ownership-and-lifetime.md)
- [C++ Hot Path Performance](references/hot-path.md)
- [C++ RAII Resource Management](references/raii.md)
- [C++ Allocation Control](references/allocation-control.md)
- [C++ Data Race Safety](references/data-race-safety.md)
- [C++ Standard Availability](references/standard-availability.md)
- [C++17 Best Practices](references/cpp17-best-practices.md)
- [C++20 Best Practices](references/cpp20-best-practices.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
