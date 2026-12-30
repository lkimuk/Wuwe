### CMake Target Model

Model CMake projects around explicit targets rather than global directory state.

Module `cmake.project.target_model` · 1.0.0 · adapted from `skills/domain/cmake/project/target_model.skill.yaml` (Apache-2.0).

#### Prefer target-local build state

`cmake.target_model.prefer_targets_over_globals` · **hard**

- **when**: `domain == "cmake" and (
  cmake_target_model_requested == true or
  cmake_usage_requirements_requested == true or
  cmake_compiler_options_requested == true or
  cmake_source_management_requested == true or
  cmake_generated_files_requested == true or
  cmake_dependency_requested == true or
  cmake_distribution_requested == true
)`
- **must**: Express include directories, compile definitions, compile features, compile options, link options, sources, and dependencies on the specific targets that need them rather than through broad directory-global state.
- **target**: `target_model`
- **action**: `require`
- **rationale**: Modern CMake is organized around target properties and usage requirements.

#### Use namespaced target aliases

`cmake.target_model.use_namespaced_aliases` · **soft**

- **when**: `domain == "cmake" and (
  cmake_target_model_requested == true or
  cmake_dependency_requested == true or
  cmake_distribution_requested == true
)`
- **should**: Provide namespaced aliases for project libraries that are consumed by other targets or packages, so dependency origins and diagnostics remain clear.
- **target**: `target_naming`
- **action**: `recommend`
- **rationale**: Namespaced targets make package and dependency boundaries explicit.

#### Keep top-level CMakeLists focused

`cmake.target_model.keep_top_level_small` · **soft**

- **when**: `domain == "cmake" and (
  cmake_target_model_requested == true or
  cmake_options_modules_requested == true
)`
- **should**: Keep the top-level CMakeLists focused on project metadata, options, high-level target composition, and subdirectories; move reusable logic into functions or modules when it has a clear responsibility.
- **target**: `project_structure`
- **action**: `recommend`
- **rationale**: A focused top level makes nested projects and maintenance easier.

#### Avoid surprising parent or consumer state

`cmake.target_model.avoid_mutating_consumer_state` · **soft**

- **when**: `domain == "cmake" and (
  cmake_target_model_requested == true or
  cmake_compiler_options_requested == true or
  cmake_source_management_requested == true or
  cmake_generated_files_requested == true or
  cmake_options_modules_requested == true
)`
- **should_not**: Avoid changing global variables, compiler flags, policies, or cache entries in ways that surprise parent projects or downstream consumers.
- **target**: `global_state`
- **action**: `discourage`
- **rationale**: CMake projects are often embedded, packaged, or consumed by other projects.

#### Prefer target properties

`cmake.target_model.preference_target_properties` · **preference**

- **when**: `domain == "cmake" and (
  cmake_target_model_requested == true or
  cmake_usage_requirements_requested == true or
  cmake_compiler_options_requested == true or
  cmake_source_management_requested == true or
  cmake_generated_files_requested == true or
  cmake_dependency_requested == true or
  cmake_distribution_requested == true
)`
- **prefer**: `target_properties_and_usage_requirements`
- **over**:
  - global_directory_flags
- **target**: `target_model`
- **action**: `prefer`

#### Verification

```yaml
llm_self_check:
- id: cmake.target_model.review_global_state
  type: llm_self_check
  applies_to:
  - target_model
  - global_state
  severity: advisory
  prompt: Check whether build requirements are attached to targets rather than leaked through global variables or directory-wide commands.
```
