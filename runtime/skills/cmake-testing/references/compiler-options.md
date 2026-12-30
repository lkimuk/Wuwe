### CMake Compiler Options

Configure language standards, warnings, ABI-affecting options, and generator-specific behavior safely.

Module `cmake.project.compiler_options` · 1.0.0 · adapted from `skills/domain/cmake/project/compiler_options.skill.yaml` (Apache-2.0).

Prerequisites included here: `cmake.project.target_model`.

#### Do not set compilers in project logic

`cmake.compiler.do_not_set_compiler_in_project_logic` · **hard**

- **when**: `domain == "cmake" and cmake_compiler_options_requested == true`
- **must_not**: Do not set C or C++ compilers directly inside normal project CMakeLists logic; use presets, command-line configuration, environment setup, or toolchain files for compiler selection.
- **target**: `compiler_selection`
- **action**: `forbid`
- **rationale**: Compiler selection must happen before project language enablement and belongs to configuration.

#### Prefer compile features

`cmake.compiler.prefer_compile_features` · **soft**

- **when**: `domain == "cmake" and cmake_compiler_options_requested == true`
- **should**: Prefer target_compile_features for language standard requirements rather than manually mutating CMAKE_CXX_FLAGS with standard flags.
- **target**: `language_standard`
- **action**: `recommend`
- **rationale**: CMake can translate compile features into the right compiler flags per toolchain.

#### Keep warnings-as-errors opt-in

`cmake.compiler.keep_warnings_opt_in_for_consumers` · **soft**

- **when**: `domain == "cmake" and cmake_compiler_options_requested == true`
- **should**: Keep warnings-as-errors and unusually strict warning policies opt-in for consumers, typically through options, presets, or project-only interface targets.
- **target**: `warnings_policy`
- **action**: `recommend`
- **rationale**: Consumers should not unexpectedly inherit strict policies that break their builds.

#### Handle multi-config generators

`cmake.compiler.handle_multi_config_generators` · **soft**

- **when**: `domain == "cmake" and cmake_compiler_options_requested == true`
- **should**: Use generator expressions for configuration-specific behavior instead of assuming CMAKE_BUILD_TYPE exists for all generators.
- **target**: `generator_compatibility`
- **action**: `recommend`
- **rationale**: Visual Studio, Xcode, and Ninja Multi-Config choose configurations at build time.

#### Treat ABI-affecting options consistently

`cmake.compiler.treat_abi_options_consistently` · **soft**

- **when**: `domain == "cmake" and cmake_compiler_options_requested == true`
- **should**: Apply ABI-affecting options consistently across related targets and avoid casually changing runtime library, exception, RTTI, packing, visibility, or standard-library settings on isolated targets.
- **target**: `abi_options`
- **action**: `recommend`
- **rationale**: ABI mismatches can create link or runtime failures that CMake cannot fully diagnose.

#### Prefer target compile features

`cmake.compiler.preference_target_features` · **preference**

- **when**: `domain == "cmake" and cmake_compiler_options_requested == true`
- **prefer**: `target_compile_features_and_generator_expressions`
- **over**:
  - global_string_flag_mutation
- **target**: `compiler_options`
- **action**: `prefer`
