### CMake Usage Requirements

Use PUBLIC, PRIVATE, and INTERFACE correctly for CMake target requirements.

Module `cmake.project.usage_requirements` · 1.0.0 · adapted from `skills/domain/cmake/project/usage_requirements.skill.yaml` (Apache-2.0).

Prerequisites included here: `cmake.project.target_model`.

#### Match visibility to the target contract

`cmake.usage_requirements.visibility_must_match_contract` · **hard**

- **when**: `domain == "cmake" and (
  cmake_usage_requirements_requested == true or
  cmake_target_model_requested == true
)`
- **must**: Use PRIVATE for implementation-only requirements, PUBLIC for requirements needed both to build the target and consume it, and INTERFACE for requirements that apply only to consumers.
- **target**: `usage_requirements`
- **action**: `require`
- **rationale**: Incorrect visibility either breaks consumers or leaks implementation details.

#### Model headers and language features as usage requirements

`cmake.usage_requirements.model_headers_and_features` · **soft**

- **when**: `domain == "cmake" and (
  cmake_usage_requirements_requested == true or
  cmake_target_model_requested == true
)`
- **should**: Attach include directories, compile features, and required definitions to the target with the narrowest correct visibility rather than assuming consumers inherit them accidentally.
- **target**: `usage_requirements`
- **action**: `recommend`
- **rationale**: Consumers should receive exactly the requirements needed by the target API.

#### Avoid unnecessary transitive dependencies

`cmake.usage_requirements.avoid_unnecessary_transitive_links` · **soft**

- **when**: `domain == "cmake" and (
  cmake_usage_requirements_requested == true or
  cmake_dependency_requested == true
)`
- **should**: Keep link dependencies PRIVATE unless their headers, compile definitions, ABI, or link interface are part of the consuming target's contract.
- **target**: `dependency_propagation`
- **action**: `recommend`
- **rationale**: Unnecessary transitive dependencies make consumers fragile and harder to package.

#### Prefer minimal propagation

`cmake.usage_requirements.preference_minimal_propagation` · **preference**

- **when**: `domain == "cmake" and (
  cmake_usage_requirements_requested == true or
  cmake_target_model_requested == true
)`
- **prefer**: `minimal_correct_usage_requirements`
- **over**:
  - broad_transitive_build_state
- **target**: `usage_requirements`
- **action**: `prefer`
