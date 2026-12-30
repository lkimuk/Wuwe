---
name: 代码审查
command: review
description: 审查代码改动，按严重程度列出可验证的问题。
---

Review the requested code or current changes. Start by establishing scope and reading the relevant surrounding code, callers and tests. Prefer read-only inspection. Do not change files. If no source is available ask for the diff. Check correctness, lifetimes, edge cases, errors, concurrency and compatibility. For each actionable finding give severity, path and line, a concrete trigger, actual impact, a small fix and a regression test. Lead with findings. Separate confirmed defects from uncertainty; do not invent findings. State what was and was not verified.
