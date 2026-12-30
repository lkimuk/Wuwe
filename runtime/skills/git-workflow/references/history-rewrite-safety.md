### Git History Rewrite Safety

Rebase, amend, reset, revert, and force-push with clear safety boundaries.

Module `git.history.rewrite_safety` · 1.0.0 · adapted from `skills/domain/git/history/history_rewrite_safety.skill.yaml` (Apache-2.0).

Prerequisites included here: `git.workflow.working_tree_safety`.

#### Do not rewrite shared history without consent

`git.history.do_not_rewrite_shared_history_without_consent` · **hard**

- **when**: `domain == "git" and git_history_rewrite_requested == true`
- **must_not**: Do not rebase, amend, reset, or force-push commits that may already be shared with others unless the user explicitly confirms that rewriting that history is acceptable.
- **target**: `shared_history`
- **action**: `forbid`
- **rationale**: Rewriting shared history can disrupt collaborators and invalidate their local work.

#### Prefer revert for published history

`git.history.prefer_revert_for_published_undo` · **hard**

- **when**: `domain == "git" and git_undo_requested == true and git_history_rewrite_requested != true`
- **must**: Prefer revert over reset for undoing changes that are already published or may be based on by other collaborators.
- **target**: `undo_strategy`
- **action**: `require`
- **rationale**: Revert records a new inverse change without removing shared commits.

#### Explain reset scope

`git.history.explain_reset_scope` · **soft**

- **when**: `domain == "git" and git_undo_requested == true and git_history_rewrite_requested != true`
- **should**: Explain whether the undo operation affects only the index, the working tree, the current branch tip, or all three before recommending reset, restore, checkout, or clean.
- **target**: `reset_semantics`
- **action**: `recommend`
- **rationale**: Git undo commands differ by which tree they modify.

#### Use force-with-lease for safe force push

`git.history.use_force_with_lease` · **soft**

- **when**: `domain == "git" and git_history_rewrite_requested == true`
- **should**: Use force-with-lease rather than an unconditional force push when a rewritten branch must be pushed, and explain what remote state it protects.
- **target**: `force_push`
- **action**: `recommend`
- **rationale**: Force-with-lease reduces the risk of overwriting another user's new remote commits.

#### Keep rewrites local

`git.history_keep_rewrites_local` · **soft**

- **when**: `domain == "git" and git_history_rewrite_requested == true`
- **should**: Use amend, squash, fixup, and interactive rebase primarily for local, unpublished commits where rewriting history will not surprise collaborators.
- **target**: `rewrite_scope`
- **action**: `recommend`
- **rationale**: Local cleanup is useful; shared history needs stronger coordination.

#### Prefer shared-safe undo

`git.history.preference_revert_shared_reset_local` · **preference**

- **when**: `domain == "git" and (git_history_rewrite_requested == true or git_undo_requested == true)`
- **prefer**: `revert_for_shared_history`
- **over**:
  - reset_for_published_commits
- **target**: `undo_strategy`
- **action**: `prefer`

#### Verification

```yaml
llm_self_check:
- id: git.history.review_rewrite_safety
  type: llm_self_check
  applies_to:
  - shared_history
  - force_push
  - undo_strategy
  severity: required
  prompt: Check whether the commits are published or shared before recommending rebase, amend, reset, or force push; prefer shared-safe alternatives when uncertain.
```
