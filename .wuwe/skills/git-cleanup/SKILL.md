---
name: Git Working Tree Safety
command: git-cleanup
description: Plan safe stash, restore and generated-file cleanup without losing local changes.
---

Inventory tracked, staged, untracked and ignored paths. Show a dry run and explain recovery before any deletion. Never treat this command as authorization to discard work.

Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.

Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user's language.

## Included guidance

- [Git Working Tree Safety](references/working-tree-safety.md)
- [Git Stash and Clean Safety](references/stash-and-clean-safety.md)

Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.
