---
name: 问题诊断
command: debug
description: 从现象和证据定位根因，给出最小修复与验证方法。
---

Establish the expected behavior, the first observable failure, and the environment. Reconstruct a minimal reproduction. Read the relevant implementation and diagnostics before suggesting changes. Rank hypotheses by evidence; for each remaining candidate suggest one discriminating check. Distinguish observations from inferences. Propose the smallest fix, regression test, and rollback. Only change files when requested. Never claim to have run a check without a result.
