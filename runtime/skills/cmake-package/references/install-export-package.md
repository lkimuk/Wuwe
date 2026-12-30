### CMake Install Export and Package

Make CMake targets installable, exportable, relocatable, and consumable.

Module `cmake.distribution.install_export_package` · 1.0.0 · adapted from `skills/domain/cmake/distribution/install_export_package.skill.yaml` (Apache-2.0).

Prerequisites included here: `cmake.project.usage_requirements`.

#### Keep installed packages relocatable

`cmake.install.keep_packages_relocatable` · **hard**

- **when**: `domain == "cmake" and cmake_distribution_requested == true`
- **must**: Avoid hard-coding build-tree paths into installed target interfaces; separate build-tree and install-tree paths with appropriate generator expressions and install rules.
- **target**: `relocatable_package`
- **action**: `require`
- **rationale**: Downstream consumers must be able to use installed packages outside the original build tree.

#### Export installable targets

`cmake.install.export_targets` · **soft**

- **when**: `domain == "cmake" and cmake_distribution_requested == true`
- **should**: Install targets, headers, and generated export metadata together so downstream projects can consume the package through namespaced CMake targets.
- **target**: `install_export`
- **action**: `recommend`
- **rationale**: Install rules and export sets are the bridge from build-tree targets to package consumers.

#### Provide a config package for reusable libraries

`cmake.install.provide_config_package` · **soft**

- **when**: `domain == "cmake" and cmake_distribution_requested == true`
- **should**: Provide package configuration and version files for reusable libraries rather than requiring downstream users to guess include paths, library files, or compile definitions.
- **target**: `package_config`
- **action**: `recommend`
- **rationale**: Config packages preserve the same target-based contract used inside the project.

#### Keep CPack secondary to install rules

`cmake.install.keep_cpack_secondary` · **soft**

- **when**: `domain == "cmake" and cmake_distribution_requested == true`
- **should**: Build CPack packaging on top of correct install rules instead of using packaging scripts to compensate for incomplete target installation.
- **target**: `binary_package`
- **action**: `recommend`
- **rationale**: Correct install rules make packaging, testing, and downstream consumption consistent.

#### Prefer relocatable target packages

`cmake.install.preference_relocatable_targets` · **preference**

- **when**: `domain == "cmake" and cmake_distribution_requested == true`
- **prefer**: `relocatable_namespaced_target_package`
- **over**:
  - hard_coded_build_tree_paths
- **target**: `relocatable_package`
- **action**: `prefer`
