### Git Branching and Sync Workflow

Use clear branches and safe synchronization when collaborating through Git.

Module `git.workflow.branching_and_sync` · 1.0.0 · adapted from `skills/domain/git/workflow/branching_and_sync.skill.yaml` (Apache-2.0).

Prerequisites included here: `git.workflow.working_tree_safety`.

#### Confirm target branch before integration

`git.branch.confirm_target_branch` · **hard**

- **when**: `domain == "git" and task_type in ["manage_branch", "sync_branch", "prepare_pull_request", "resolve_conflict", "rewrite_history"]`
- **must**: Identify the current branch and intended target branch before merging, rebasing, pushing, or preparing a pull request.
- **target**: `branch_target`
- **action**: `require`
- **rationale**: Branch operations can affect shared history and review scope.

#### Do not push directly to protected branches casually

`git.branch.do_not_push_directly_to_protected_branch` · **hard**

- **when**: `domain == "git" and (git_protected_branch_sensitive == true or git_release_branch_requested == true)`
- **must_not**: Do not push directly to protected, main, master, or release branches unless the user explicitly requests that workflow and the target branch is confirmed.
- **target**: `protected_branch`
- **action**: `forbid`
- **rationale**: Protected and release branches usually represent shared integration state.

#### Keep work on a topic branch

`git.branch.keep_work_on_topic_branch` · **soft**

- **when**: `domain == "git" and task_type in ["manage_branch", "sync_branch", "prepare_pull_request"]`
- **should**: Keep feature, fix, experiment, and cleanup work on a focused topic branch rather than mixing it directly into a long-lived integration branch.
- **target**: `branch_structure`
- **action**: `recommend`
- **rationale**: Topic branches make changes easier to review, abandon, or integrate.

#### Use clear branch names

`git.branch.use_clear_branch_names` · **soft**

- **when**: `domain == "git" and task_type in ["manage_branch", "sync_branch", "prepare_pull_request"]`
- **should**: Use short branch names that communicate the change type and purpose, following the repository's existing naming convention when one is visible.
- **target**: `branch_naming`
- **action**: `recommend`
- **rationale**: Predictable branch names make collaboration and cleanup easier.

#### Keep release branches focused

`git.branch.keep_release_branches_focused` · **soft**

- **when**: `domain == "git" and git_release_branch_requested == true`
- **should**: Keep release branches limited to version, changelog, release notes, build metadata, and narrowly approved fixes; do not mix unrelated feature work into them.
- **target**: `release_branch`
- **action**: `recommend`
- **rationale**: Release branches should stay easy to audit and stabilize.

#### Fetch before integrating

`git.branch_fetch_before_integrating` · **soft**

- **when**: `domain == "git" and task_type in ["sync_branch", "prepare_pull_request", "rewrite_history"]`
- **should**: Fetch and inspect upstream state before merging, rebasing, or pushing so the operation is based on current remote history.
- **target**: `synchronization`
- **action**: `recommend`
- **rationale**: Local branch names can lag behind remote references.

#### Use fast-forward-only pulls for mainline updates

`git.branch.use_ff_only_for_mainline_pull` · **soft**

- **when**: `domain == "git" and task_type in ["manage_branch", "sync_branch"]`
- **should**: Prefer fast-forward-only pulls when updating a local copy of a shared mainline branch so unexpected merge commits are not created accidentally.
- **target**: `synchronization`
- **action**: `recommend`
- **rationale**: Mainline updates should not silently change history shape.

#### Choose merge or rebase intentionally

`git.branch_choose_merge_or_rebase_intentionally` · **soft**

- **when**: `domain == "git" and task_type in ["sync_branch", "prepare_pull_request", "rewrite_history"]`
- **should**: Choose merge when preserving branch topology is useful, and choose rebase only when a linear local history is desired and rewriting those commits is safe.
- **target**: `integration_strategy`
- **action**: `recommend`
- **rationale**: Merge and rebase express different history shapes and collaboration tradeoffs.

#### Prefer topic branches

`git.branch.preference_topic_branch_over_mainline_work` · **preference**

- **when**: `domain == "git" and task_type in ["manage_branch", "sync_branch", "prepare_pull_request"]`
- **prefer**: `focused_topic_branch`
- **over**:
  - mixed_mainline_work
- **target**: `branch_structure`
- **action**: `prefer`

#### Verification

```yaml
llm_self_check:
- id: git.branch.review_integration_plan
  type: llm_self_check
  applies_to:
  - branch_target
  - integration_strategy
  severity: advisory
  prompt: Check that the current branch, target branch, upstream state, and chosen merge or rebase strategy are explicit before changing history.
```
