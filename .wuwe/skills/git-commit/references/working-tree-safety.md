### Git Working Tree Safety

Keep Git operations explicit about working tree state, staged changes, and destructive effects.

Module `git.workflow.working_tree_safety` · 1.0.0 · adapted from `skills/domain/git/workflow/working_tree_safety.skill.yaml` (Apache-2.0).

#### Do not discard local work implicitly

`git.working_tree.do_not_discard_local_work` · **hard**

- **when**: `domain == "git"`
- **must_not**: Do not discard, overwrite, reset, clean, checkout away, or otherwise remove local changes unless the user explicitly asks for that destructive operation and the affected paths are known.
- **target**: `local_changes`
- **action**: `forbid`
- **rationale**: Git workflows must protect user work before changing repository state.

#### Do not commit secrets or local paths

`git.working_tree.protect_secrets_and_local_paths` · **hard**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message", "prepare_pull_request", "review_git_history"]`
- **must_not**: Do not stage or commit secrets, tokens, credentials, private keys, machine-local paths, or environment-specific files unless the user explicitly confirms they are intended safe test fixtures.
- **target**: `sensitive_content`
- **action**: `forbid`
- **rationale**: Repository history is durable and widely shared.

#### Inspect state before changing it

`git.working_tree.inspect_before_state_change` · **soft**

- **when**: `domain == "git"`
- **should**: Inspect the working tree and index before committing, switching branches, rebasing, merging, resetting, cleaning, or applying patches.
- **target**: `working_tree`
- **action**: `recommend`
- **rationale**: Git commands often depend on the distinction between worktree, index, and history.

#### Inspect branch and recent history before risky operations

`git.working_tree.inspect_branch_and_recent_history` · **soft**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message", "manage_branch", "sync_branch", "prepare_pull_request", "rewrite_history", "undo_change", "clean_working_tree"]`
- **should**: Inspect the current branch, recent history, and staged diff when they affect the requested Git operation, instead of assuming the branch or index state from the user prompt.
- **target**: `repository_state`
- **action**: `recommend`
- **rationale**: Git branch, index, and history state are often different from the user's mental model.

#### Stage intentionally

`git.working_tree.stage_intentionally` · **soft**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message", "prepare_pull_request", "review_git_history"]`
- **should**: Stage only the paths or hunks that belong to the current logical change, and leave unrelated edits out of the commit.
- **target**: `staging`
- **action**: `recommend`
- **rationale**: Intentional staging produces reviewable, reversible commits.

#### Prefer explicit path selection

`git.working_tree.preference_explicit_over_implicit` · **preference**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message", "prepare_pull_request", "review_git_history"]`
- **prefer**: `explicit_path_or_hunk_selection`
- **over**:
  - broad_implicit_repository_mutation
- **target**: `staging`
- **action**: `prefer`

#### Verification

```yaml
llm_self_check:
- id: git.working_tree.review_local_changes
  type: llm_self_check
  applies_to:
  - working_tree
  - staging
  severity: required
  prompt: Check that the proposed Git operation preserves unrelated local changes and names the affected paths or hunks when staging or modifying state.
```
