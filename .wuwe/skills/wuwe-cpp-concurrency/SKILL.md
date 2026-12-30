---
name: Wuwe Runtime Worker Lifecycle
command: wuwe-cpp-concurrency
description: Review Wuwe Host cancellation, worker ownership and lease lifetime against historical regressions.
references: on-demand
---

Review Wuwe only. Use `read_skill_reference` with a listed path to inspect relevant historical cases. Verify current behavior independently; do not report past fixes as active defects. State what was tested and what remains unverified. Answer in the user's language.

For Wuwe, start at `runtime/src/runtime_agent_host_service.cpp` and its header. Distinguish Stop, executor acknowledgement, the terminal write and actual exit. Check stale owners on resume, Qt thread affinity, queued callbacks and event-loop progress. From a configured test build run `ctest -R '^wuwe_runtime_(backend|controller|agent_host)_tests$' --no-tests=error --output-on-failure` with the correct configuration.

Fixed cases, not current findings: [cancellation conflicts](references/cancellation-conflicts.md), [worker ownership](references/worker-ownership.md), [async lease lifetime](references/async-lease-lifetime.md).
