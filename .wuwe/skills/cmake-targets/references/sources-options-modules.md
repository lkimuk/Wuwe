### CMake Sources Options and Modules

Keep source lists, project options, generated files, and reusable CMake modules explicit and maintainable.

Module `cmake.project.sources_options_modules` · 1.0.0 · adapted from `skills/domain/cmake/project/sources_options_modules.skill.yaml` (Apache-2.0).

Prerequisites included here: `cmake.project.target_model`.

#### Declare generated outputs

`cmake.sources.generated_outputs_must_be_declared` · **hard**

- **when**: `domain == "cmake" and cmake_generated_files_requested == true`
- **must**: Declare generated files as explicit outputs with accurate dependencies and attach them to targets rather than relying on implicit side effects.
- **target**: `generated_files`
- **action**: `require`
- **rationale**: CMake generators need declared outputs and dependencies to build incrementally and portably.

#### Prefer explicit source lists

`cmake.sources.prefer_explicit_sources` · **soft**

- **when**: `domain == "cmake" and cmake_source_management_requested == true`
- **should**: Prefer explicit target_sources entries for primary project sources and headers, using file sets where appropriate, instead of broad file globbing.
- **target**: `source_lists`
- **action**: `recommend`
- **rationale**: Explicit source lists make build changes visible in review and reliable across generators.

#### Prefix project options

`cmake.options.prefix_project_options` · **soft**

- **when**: `domain == "cmake" and cmake_options_modules_requested == true`
- **should**: Prefix project options and cache variables with the project name and choose defaults that do not surprise parent projects when embedded.
- **target**: `project_options`
- **action**: `recommend`
- **rationale**: Unprefixed cache variables can collide with parent projects and dependencies.

#### Prefer functions over macros

`cmake.modules.prefer_functions_over_macros` · **soft**

- **when**: `domain == "cmake" and cmake_options_modules_requested == true`
- **should**: Prefer functions for reusable CMake logic because they provide scope; use macros only when their textual expansion semantics are truly needed.
- **target**: `cmake_modules`
- **action**: `recommend`
- **rationale**: Macros can leak variables and make build logic harder to reason about.

#### Keep custom commands portable

`cmake.custom_commands.keep_portable` · **soft**

- **when**: `domain == "cmake" and (
  cmake_generated_files_requested == true or
  cmake_options_modules_requested == true
)`
- **should**: Use VERBATIM, accurate DEPENDS, declared OUTPUT, and CMake portable commands where possible for custom commands and custom targets.
- **target**: `custom_commands`
- **action**: `recommend`
- **rationale**: Custom commands are build graph edges and should be portable and reproducible.

#### Prefer explicit sources

`cmake.sources.preference_explicit_sources` · **preference**

- **when**: `domain == "cmake" and cmake_source_management_requested == true`
- **prefer**: `explicit_target_sources`
- **over**:
  - broad_file_glob_for_primary_sources
- **target**: `source_lists`
- **action**: `prefer`
