### Git Stash and Clean Safety

Save unfinished work and clean generated files without losing local changes.

Module `git.workflow.stash_and_clean_safety` · 1.0.0 · adapted from `skills/domain/git/workflow/stash_and_clean_safety.skill.yaml` (Apache-2.0).

Prerequisites included here: `git.workflow.working_tree_safety`.

#### Dry-run before cleaning

`git.clean.require_dry_run_before_delete` · **hard**

- **when**: `domain == "git" and git_clean_requested == true`
- **must**: Run or recommend a dry-run clean before deleting untracked or ignored files, and require explicit user approval before using commands that remove files from the working tree.
- **target**: `clean_safety`
- **action**: `require`
- **rationale**: Git clean can permanently remove files that are not recoverable from history.

#### Do not clean ignored files casually

`git.clean.do_not_clean_ignored_without_explicit_scope` · **hard**

- **when**: `domain == "git" and git_clean_requested == true`
- **must_not**: Do not clean ignored files or broad generated directories unless the intended scope is explicit and the dry-run output matches expectations.
- **target**: `clean_scope`
- **action**: `forbid`
- **rationale**: Ignored files can include local caches, downloaded artifacts, or private environment data.

#### Prefer stash for unfinished temporary work

`git.stash.prefer_stash_for_unfinished_work` · **soft**

- **when**: `domain == "git" and git_stash_requested == true`
- **should**: Use stash for unfinished work when the goal is only to temporarily clear the working tree; do not create a normal commit for an arbitrary work-in-progress snapshot.
- **target**: `stash_workflow`
- **action**: `recommend`
- **rationale**: Commits should carry logical project history, while stash is better for temporary local state.

#### Include untracked files deliberately

`git.stash.include_untracked_when_needed` · **soft**

- **when**: `domain == "git" and git_stash_requested == true`
- **should**: Decide explicitly whether untracked files belong in the stash, then use a descriptive stash message so the saved work can be recovered later.
- **target**: `stash_scope`
- **action**: `recommend`
- **rationale**: Stashing without naming scope makes recovery and review harder.

#### Prefer stash branch for old entries

`git.stash.prefer_stash_branch_for_old_entries` · **soft**

- **when**: `domain == "git" and git_stash_requested == true`
- **should**: Prefer creating a branch from an older stash entry when the original branch has moved significantly or conflicts are likely.
- **target**: `stash_recovery`
- **action**: `recommend`
- **rationale**: Applying old stashes onto moved history can create unnecessary conflicts.

#### Prefer stash for temporary unfinished state

`git.stash.preference_temporary_state_over_wip_commit` · **preference**

- **when**: `domain == "git" and git_stash_requested == true`
- **prefer**: `descriptive_stash_for_temporary_unfinished_work`
- **over**:
  - vague_wip_commit
- **target**: `stash_workflow`
- **action**: `prefer`

#### Verification

```yaml
llm_self_check:
- id: git.clean.review_destructive_scope
  type: llm_self_check
  applies_to:
  - clean_safety
  - clean_scope
  severity: required
  prompt: Check that any clean or discard operation has an inspected scope, a dry-run when files may be removed, and explicit user approval for destructive deletion.
```
