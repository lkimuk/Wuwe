### Python CLI Applications

Python CLI policy for argparse, main(argv), exit codes, logging, entry points, subprocess orchestration, and import-safe script structure.

Module `python.cli.cli_applications` · 1.0.0 · adapted from `skills/domain/python/cli/cli_applications.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Do not execute CLI work at import time

`python.cli.no_work_at_import_time` · **hard**

- **when**: `language == "python" and python_cli_requested == true`
- **must_not**: Do not execute CLI work at import time: do not parse arguments, perform I/O, start subprocesses, mutate the environment, or run the command merely because a CLI module was imported.
- **target**: `import_time_behavior`
- **action**: `forbid`
- **rationale**: CLI modules must be import-safe and testable.

#### Use main argv and explicit exit codes

`python.cli.use_main_argv` · **soft**

- **when**: `language == "python" and python_cli_requested == true`
- **should**: Structure CLIs around parse_args(argv) and main(argv) returning an explicit process exit code, with execution guarded by if __name__ == "__main__".
- **target**: `cli_structure`
- **action**: `recommend`
- **rationale**: argv injection and explicit exits make CLIs testable.

#### Separate parsing from business logic

`python.cli.separate_parsing_from_business_logic` · **soft**

- **when**: `language == "python" and python_cli_requested == true`
- **should**: Keep argument parsing, configuration loading, and process exit handling separate from the business function that performs the work.
- **target**: `cli_structure`
- **action**: `recommend`
- **rationale**: Business logic should be callable from tests and other APIs.

#### Use logging for diagnostics

`python.cli.use_logging_for_diagnostics` · **soft**

- **when**: `language == "python" and python_cli_requested == true`
- **should**: Use print or stdout for intended command output and logging or stderr for diagnostics, progress, and errors.
- **target**: `cli_output`
- **action**: `recommend`
- **rationale**: Clear output channels help scripting and automation.

#### Define package entry points

`python.cli.define_entry_points_for_packages` · **soft**

- **when**: `language == "python" and python_cli_requested == true`
- **should**: For packaged CLIs, expose stable project entry points through packaging metadata instead of relying only on ad hoc script paths.
- **target**: `packaging`
- **action**: `recommend`
- **rationale**: Entry points improve installation and invocation consistency.

#### Prefer testable main

`python.cli.preference_testable_main` · **preference**

- **when**: `language == "python" and python_cli_requested == true`
- **prefer**: `main_argv_entrypoint`
- **over**:
  - import_time_script_execution
- **target**: `cli_structure`
- **action**: `prefer`

#### Sources

- python_skills_professional:python-cli
- effective_python_3e:topics

#### Verification

```yaml
llm_self_check:
- id: python.cli.verify_cli
  type: llm_self_check
  applies_to:
  - cli_structure
  - cli_output
  - import_time_behavior
  severity: advisory
  prompt: Check that the CLI is import-safe, has injectable argv, separates parsing from business logic, returns meaningful exit codes, and can be tested through parse_args or main.
```
