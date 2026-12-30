### Git Conflict and Review Workflow

Resolve merge conflicts carefully and prepare changes for collaborative review.

Module `git.collaboration.conflict_and_review` · 1.0.0 · adapted from `skills/domain/git/collaboration/conflict_and_review.skill.yaml` (Apache-2.0).

Prerequisites included here: `git.workflow.working_tree_safety`.

#### Remove markers and preserve intent

`git.conflict.remove_markers_and_preserve_intent` · **hard**

- **when**: `domain == "git" and git_conflict_resolution_requested == true`
- **must**: Resolve conflict markers by understanding both sides of the change, preserving the intended behavior, and removing all conflict markers before considering the merge or rebase complete.
- **target**: `conflict_resolution`
- **action**: `require`
- **rationale**: Conflict resolution is a semantic merge, not a mechanical deletion task.

#### Inspect both sides of conflicts

`git.conflict.inspect_both_sides` · **soft**

- **when**: `domain == "git" and git_conflict_resolution_requested == true`
- **should**: Inspect ours, theirs, and the surrounding code before choosing a conflict resolution, especially when both sides changed related behavior.
- **target**: `conflict_resolution`
- **action**: `recommend`
- **rationale**: The correct resolution often combines intent from both branches.

#### Avoid blind ours or theirs resolution

`git.conflict.avoid_blind_ours_theirs` · **soft**

- **when**: `domain == "git" and git_conflict_resolution_requested == true`
- **should_not**: Avoid resolving conflicts by blindly choosing ours or theirs unless the user explicitly asks for that strategy and the discarded side is understood.
- **target**: `conflict_resolution`
- **action**: `discourage`
- **rationale**: Mechanical conflict resolution can silently remove important behavior.

#### Summarize review scope

`git.review.summarize_review_scope` · **soft**

- **when**: `domain == "git" and (git_pull_request_requested == true or task_type == "prepare_pull_request")`
- **should**: For pull requests or merge requests, summarize the branch purpose, main files changed, risk areas, and verification performed.
- **target**: `review_readiness`
- **action**: `recommend`
- **rationale**: Reviewers need context, risk, and validation information to review efficiently.

#### Keep review diff focused

`git.review.keep_pr_diff_reviewable` · **soft**

- **when**: `domain == "git" and (git_pull_request_requested == true or task_type == "prepare_pull_request")`
- **should**: Keep pull request diffs focused by separating unrelated cleanup, generated artifacts, formatting churn, and dependency updates when practical.
- **target**: `review_scope`
- **action**: `recommend`
- **rationale**: Focused diffs reduce review time and integration risk.

#### Check PR readiness

`git.review.check_pr_readiness` · **soft**

- **when**: `domain == "git" and git_pull_request_requested == true`
- **should**: Check that the branch contains only relevant commits, messages are understandable, generated junk and secrets are absent, and available tests or build checks have been run or explicitly reported as skipped.
- **target**: `review_readiness`
- **action**: `recommend`
- **rationale**: Pull requests should provide reviewers with a focused diff and validation context.

#### Match PR title style

`git.review.match_pr_title_style` · **soft**

- **when**: `domain == "git" and git_pull_request_requested == true`
- **should**: Make the pull request title follow the repository's visible style, using the same concise type-and-scope style as commit messages when applicable.
- **target**: `review_title`
- **action**: `recommend`
- **rationale**: PR titles become durable review and release metadata.

#### Prefer reviewable diffs

`git.review.preference_reviewable_diff` · **preference**

- **when**: `domain == "git" and (git_pull_request_requested == true or task_type == "prepare_pull_request")`
- **prefer**: `focused_reviewable_diff`
- **over**:
  - mixed_unreviewable_diff
- **target**: `review_scope`
- **action**: `prefer`

#### Verification

```yaml
llm_self_check:
- id: git.conflict.review_resolution
  type: llm_self_check
  applies_to:
  - conflict_resolution
  severity: required
  prompt: Check that conflict markers are gone, both sides' intent was considered, and relevant tests or inspections were identified after resolution.
```
