### CMake Testing and Analysis

Integrate tests, CTest, sanitizers, coverage, and static analysis without polluting normal builds.

Module `cmake.quality.testing_and_analysis` · 1.0.0 · adapted from `skills/domain/cmake/quality/testing_and_analysis.skill.yaml` (Apache-2.0).

Prerequisites included here: `cmake.project.target_model`.

#### Keep quality tooling opt-in

`cmake.quality.keep_quality_tools_opt_in` · **hard**

- **when**: `domain == "cmake" and cmake_quality_requested == true`
- **must**: Keep sanitizers, coverage, static analysis, and unusually strict warning policies opt-in through presets, options, targets, or dedicated build types unless the project explicitly requires them for all builds.
- **target**: `quality_tooling`
- **action**: `require`
- **rationale**: Quality tools are valuable but can break portability or normal consumer builds when forced globally.

#### Use CTest entrypoints

`cmake.testing.use_ctest_entrypoints` · **soft**

- **when**: `domain == "cmake" and cmake_testing_requested == true`
- **should**: Add tests through CTest-compatible entrypoints so they can be selected, filtered, timed out, repeated, parallelized, and run consistently by CI.
- **target**: `testing`
- **action**: `recommend`
- **rationale**: CTest provides a standard test runner surface for CMake projects.

#### Keep tests targeted and discoverable

`cmake.testing.keep_tests_targeted` · **soft**

- **when**: `domain == "cmake" and cmake_testing_requested == true`
- **should**: Keep test targets and discovery explicit enough that developers can run relevant subsets locally and CI can report clear failures.
- **target**: `test_discovery`
- **action**: `recommend`
- **rationale**: Test integration should improve feedback rather than hide it behind opaque build steps.

#### Attach analysis to relevant targets

`cmake.quality.attach_analysis_to_targets` · **soft**

- **when**: `domain == "cmake" and cmake_quality_requested == true`
- **should**: Attach analysis, sanitizer, coverage, and warning behavior to the relevant targets or presets instead of changing every target through global flags.
- **target**: `quality_tooling`
- **action**: `recommend`
- **rationale**: Target-local quality tooling avoids surprising dependencies and consumers.

#### Prefer preset quality gates

`cmake.quality.preference_preset_quality_gates` · **preference**

- **when**: `domain == "cmake" and cmake_quality_requested == true`
- **prefer**: `opt_in_quality_presets_or_targets`
- **over**:
  - unconditional_global_quality_flags
- **target**: `quality_tooling`
- **action**: `prefer`
