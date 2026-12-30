### CMake Dependency and Package Management

Integrate CMake dependencies through imported targets, package config files, and controlled vendoring.

Module `cmake.dependencies.package_management` · 1.0.0 · adapted from `skills/domain/cmake/dependencies/package_management.skill.yaml` (Apache-2.0).

Prerequisites included here: `cmake.project.usage_requirements`.

#### Prefer imported targets for dependencies

`cmake.dependencies.prefer_targets_for_dependencies` · **hard**

- **when**: `domain == "cmake" and cmake_dependency_requested == true`
- **must**: Prefer dependency consumption through imported targets or well-defined project targets rather than raw include directories, library paths, or manually assembled compiler and linker flags.
- **target**: `dependency_targets`
- **action**: `require`
- **rationale**: Target-based dependency usage preserves usage requirements and package boundaries.

#### Prefer package discovery for installed packages

`cmake.dependencies.find_package_first_for_installed_packages` · **soft**

- **when**: `domain == "cmake" and cmake_dependency_requested == true`
- **should**: Use find_package with config packages or maintained find modules when a dependency is expected to be provided by the system, package manager, or toolchain.
- **target**: `package_discovery`
- **action**: `recommend`
- **rationale**: Package discovery keeps dependency ownership outside the project when appropriate.

#### Pin fetched source dependencies

`cmake.dependencies.pin_fetched_content` · **soft**

- **when**: `domain == "cmake" and cmake_dependency_requested == true`
- **should**: Pin FetchContent or ExternalProject dependencies to explicit versions, tags, commits, or verified archives; avoid floating branches for reproducible builds.
- **target**: `dependency_reproducibility`
- **action**: `recommend`
- **rationale**: Unpinned source dependencies make builds difficult to reproduce and audit.

#### Choose vendoring mechanism intentionally

`cmake.dependencies.choose_fetchcontent_or_externalproject_intentionally` · **soft**

- **when**: `domain == "cmake" and cmake_dependency_requested == true`
- **should**: Use FetchContent for dependencies that should participate in the same configure and build graph, and use ExternalProject-style superbuilds only when isolation or non-CMake build steps are needed.
- **target**: `dependency_strategy`
- **action**: `recommend`
- **rationale**: FetchContent and ExternalProject solve different integration problems.

#### Prefer imported targets

`cmake.dependencies.preference_imported_targets` · **preference**

- **when**: `domain == "cmake" and cmake_dependency_requested == true`
- **prefer**: `imported_or_project_targets`
- **over**:
  - raw_paths_and_flags
- **target**: `dependency_targets`
- **action**: `prefer`
