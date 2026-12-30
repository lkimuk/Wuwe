---
name: Git Workflow
command: git-workflow
description: Inspect branch state, synchronization, conflicts, review readiness and safe history changes.
references: on-demand
---

Read branch, upstream, status, staged and unstaged diffs first. Distinguish shared history from local work. A request for advice or a PR draft is not permission to rewrite, push, merge or publish. Confirm destructive or outward-facing steps separately.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [Git Working Tree Safety](references/working-tree-safety.md)
- [Git Branching and Sync Workflow](references/branching-and-sync.md)
- [Git Conflict and Review Workflow](references/conflict-and-review.md)
- [Git History Rewrite Safety](references/history-rewrite-safety.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
