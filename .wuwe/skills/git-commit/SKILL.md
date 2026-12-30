---
name: Git Commit Review
command: git-commit
description: Review staged changes, split unrelated work and draft commit messages that match each diff.
references: on-demand
---

Separate the index from unstaged and untracked work. Check recent subjects and inspect each proposed patch. A message request does not authorize a commit or amend. Preserve unrelated work and verify the resulting scope.

Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Available on demand

- [Git Working Tree Safety](references/working-tree-safety.md)
- [Git Commit Hygiene](references/commit-hygiene.md)
- [Git History Rewrite Safety](references/history-rewrite-safety.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
