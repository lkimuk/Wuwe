### Python Project Packaging

Python packaging policy for project layout, pyproject.toml, dependency management, build backends, entry points, and reproducible installs.

Module `python.packaging.project_packaging` · 1.0.0 · adapted from `skills/domain/python/packaging/project_packaging.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Do not switch Python packaging tools casually

`python.packaging.do_not_switch_tools_casually` · **hard**

- **when**: `language == "python" and python_packaging_requested == true`
- **must_not**: Do not change package manager, build backend, lockfile strategy, supported Python versions, package name, or public entry points unless the task explicitly asks for that change.
- **target**: `packaging_tooling`
- **action**: `forbid`
- **rationale**: Packaging tool changes affect installation, CI, release, and users.

#### Do not assume global Python installs

`python.packaging.no_global_install_assumption` · **hard**

- **when**: `language == "python" and python_packaging_requested == true`
- **must_not**: Do not rely on global interpreter packages or global pip installs for reproducible project behavior.
- **target**: `environment`
- **action**: `forbid`
- **rationale**: Product Python projects need isolated, reproducible environments.

#### Follow existing packaging tooling

`python.packaging.follow_existing_packaging_tool` · **soft**

- **when**: `language == "python" and python_packaging_requested == true`
- **should**: Follow the project's existing packaging and dependency toolchain, such as pyproject.toml, requirements files, Poetry, uv, PDM, Hatch, setuptools, tox, nox, or lockfiles.
- **target**: `packaging_tooling`
- **action**: `recommend`
- **rationale**: One source of packaging truth reduces environment drift.

#### Declare runtime metadata

`python.packaging.declare_runtime_metadata` · **soft**

- **when**: `language == "python" and python_packaging_requested == true`
- **should**: Keep package metadata explicit, including supported Python versions, runtime dependencies, optional development dependencies, readme, license, and entry points where relevant.
- **target**: `package_metadata`
- **action**: `recommend`
- **rationale**: Clear metadata improves installability and release quality.

#### Separate runtime and development dependencies

`python.packaging.separate_runtime_and_dev_deps` · **soft**

- **when**: `language == "python" and python_packaging_requested == true`
- **should**: Separate runtime dependencies from development, test, lint, build, and type-check dependencies.
- **target**: `dependencies`
- **action**: `recommend`
- **rationale**: Consumers should not inherit project development tooling unnecessarily.

#### Smoke test builds and imports

`python.packaging.smoke_test_builds` · **soft**

- **when**: `language == "python" and python_packaging_requested == true`
- **should**: For packaging changes, run or recommend a build, install, and import smoke test using project-native tooling.
- **target**: `validation`
- **action**: `recommend`
- **rationale**: Packaging can pass unit tests while failing installation.

#### Prefer existing packaging toolchain

`python.packaging.preference_existing_toolchain` · **preference**

- **when**: `language == "python" and python_packaging_requested == true`
- **prefer**: `existing_project_toolchain`
- **over**:
  - new_packaging_toolchain
- **target**: `packaging_tooling`
- **action**: `prefer`

#### Sources

- python_skills_professional:python-packaging
- effective_python_3e:topics

#### Verification

```yaml
llm_self_check:
- id: python.packaging.verify_packaging
  type: llm_self_check
  applies_to:
  - packaging_tooling
  - dependencies
  - package_metadata
  severity: advisory
  prompt: Check that packaging changes preserve the existing toolchain, avoid global install assumptions, separate dependency scopes, and include an install/build smoke-test plan when relevant.
```
