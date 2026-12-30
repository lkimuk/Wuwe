### Git Commit Hygiene

Create focused, reviewable commits with accurate messages and clean scope.

Module `git.workflow.commit_hygiene` · 1.0.0 · adapted from `skills/domain/git/workflow/commit_hygiene.skill.yaml` (Apache-2.0).

Prerequisites included here: `git.workflow.working_tree_safety`.

#### Match the message to the committed changes

`git.commit.message_must_match_changes` · **hard**

- **when**: `domain == "git" and git_commit_message_requested == true`
- **must**: Make the commit message accurately describe the changes being committed; do not mention work that is not included in the staged diff.
- **target**: `commit_message`
- **action**: `require`
- **rationale**: A commit message is part of the project history and must remain trustworthy.

#### Do not commit arbitrary work in progress

`git.commit.do_not_commit_arbitrary_wip` · **hard**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message"]`
- **must_not**: Do not create a normal commit for incomplete, arbitrary, or mixed work in progress when the user's goal is only to clear the working tree temporarily.
- **target**: `commit_scope`
- **action**: `forbid`
- **rationale**: Project history should communicate coherent project changes, not temporary local state.

#### Keep commits logical

`git.commit.keep_commits_logical` · **soft**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message", "review_git_history"]`
- **should**: Keep each commit focused on one coherent reason for change, separating unrelated edits, generated files, formatting-only changes, and behavior changes when practical.
- **target**: `commit_scope`
- **action**: `recommend`
- **rationale**: Small coherent commits are easier to review, revert, bisect, and explain.

#### Plan focused commits for large or mixed changes

`git.commit.plan_split_for_large_or_mixed_changes` · **soft**

- **when**: `domain == "git" and task_type == "prepare_commit" and (git_atomic_commit_required == true or git_change_count >= 6)`
- **should**: Before staging or committing, create a commit plan that groups the working tree into focused commits by logical concern, then use explicit path or hunk staging for each commit. Do not split tightly coupled implementation, tests, and documentation only because they touch different files.
- **target**: `commit_scope`
- **action**: `recommend`
- **rationale**: Large or mixed working trees need an explicit plan so history stays reviewable without fragmenting coherent changes.

#### Write a useful subject

`git.commit.write_useful_subject` · **soft**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message", "review_git_history"]`
- **should**: Write a short imperative commit subject that names the change, then add a body only when the motivation, tradeoffs, migration notes, or test impact are not obvious from the diff.
- **target**: `commit_message`
- **action**: `recommend`
- **rationale**: Good commit messages explain both what changed and why it matters.

#### Use Conventional Commit format when requested

`git.commit.use_conventional_format_when_requested` · **soft**

- **when**: `domain == "git" and git_conventional_commit_requested == true`
- **should**: Use the form type(scope): subject when the project or user asks for Conventional Commits, choosing a precise type such as feat, fix, docs, refactor, test, chore, build, ci, perf, or revert.
- **target**: `commit_message_format`
- **action**: `recommend`
- **rationale**: Consistent commit types make changelogs and review history easier to scan.

#### Keep subject and body useful

`git.commit.keep_subject_and_body_useful` · **soft**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message", "review_git_history"]`
- **should**: Keep the subject concise and imperative without a trailing period; use the body to explain motivation, tradeoffs, compatibility, migration, or testing details that are not obvious from the diff.
- **target**: `commit_message`
- **action**: `recommend`
- **rationale**: A useful message explains intent without duplicating the patch.

#### Review the staged diff

`git.commit.review_diff_before_commit` · **soft**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message", "review_git_history"]`
- **should**: Review the staged diff before committing, checking that the commit contains the intended paths and no incidental debug output, secrets, generated noise, or unrelated edits.
- **target**: `staged_diff`
- **action**: `recommend`
- **rationale**: The staged diff is the exact content that will become history.

#### Run lightweight checks before committing

`git.commit.run_lightweight_checks_before_commit` · **soft**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message"]`
- **should**: Run or recommend low-cost checks such as whitespace validation and project-appropriate tests or linters before committing when they are available and practical; report checks that were skipped.
- **target**: `commit_verification`
- **action**: `recommend`
- **rationale**: A commit should be easy to review and should not knowingly preserve avoidable breakage.

#### Prefer small reviewable commits

`git.commit.preference_small_reviewable_commits` · **preference**

- **when**: `domain == "git" and task_type in ["prepare_commit", "write_commit_message", "review_git_history"]`
- **prefer**: `small_coherent_commits`
- **over**:
  - large_mixed_commits
- **target**: `commit_scope`
- **action**: `prefer`

#### Verification

```yaml
llm_self_check:
- id: git.commit.review_commit_quality
  type: llm_self_check
  applies_to:
  - commit_scope
  - commit_message
  severity: advisory
  prompt: Check that the commit scope is coherent, the staged diff matches the proposed message, and unrelated changes are not included.
```
