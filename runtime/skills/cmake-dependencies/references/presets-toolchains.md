### CMake Presets and Toolchains

Make CMake configuration reproducible with presets, out-of-source builds, and explicit toolchains.

Module `cmake.reproducibility.presets_toolchains` · 1.0.0 · adapted from `skills/domain/cmake/reproducibility/presets_toolchains.skill.yaml` (Apache-2.0).

Prerequisites included here: `cmake.project.target_model`.

#### Keep builds out of source

`cmake.reproducibility.keep_builds_out_of_source` · **hard**

- **when**: `domain == "cmake" and (
  cmake_presets_requested == true or
  cmake_toolchain_requested == true
)`
- **must**: Keep generated build files outside the source tree and avoid writing generated artifacts into source directories unless the project explicitly treats them as source-controlled generated files.
- **target**: `build_tree`
- **action**: `require`
- **rationale**: Out-of-source builds keep repositories clean and make multiple configurations possible.

#### Share project presets

`cmake.presets.share_project_presets` · **soft**

- **when**: `domain == "cmake" and cmake_presets_requested == true`
- **should**: Put stable project configure, build, test, package, or workflow presets in CMakePresets.json, and keep developer-specific overrides in CMakeUserPresets.json.
- **target**: `presets`
- **action**: `recommend`
- **rationale**: Presets align local and CI configuration while preserving per-user customization.

#### Encode common workflows in presets

`cmake.presets.encode_ci_workflows` · **soft**

- **when**: `domain == "cmake" and cmake_presets_requested == true`
- **should**: Encode common configure, build, test, and package flows in presets so CI and developers run the same named configurations.
- **target**: `workflow_reproducibility`
- **action**: `recommend`
- **rationale**: Named presets reduce command-line drift across environments.

#### Keep cross settings in the toolchain

`cmake.toolchain.keep_cross_settings_in_toolchain` · **soft**

- **when**: `domain == "cmake" and cmake_toolchain_requested == true`
- **should**: Put target system, compiler, sysroot, and platform discovery settings in a toolchain file or preset instead of scattering them through project logic.
- **target**: `toolchain`
- **action**: `recommend`
- **rationale**: Toolchain files separate host project logic from target platform configuration.

#### Prefer named presets

`cmake.presets.preference_named_presets` · **preference**

- **when**: `domain == "cmake" and cmake_presets_requested == true`
- **prefer**: `named_project_presets`
- **over**:
  - undocumented_manual_command_lines
- **target**: `presets`
- **action**: `prefer`
