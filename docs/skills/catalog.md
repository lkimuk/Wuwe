# Wuwe project Skills

Review and enable the desired revision in Skills for this workspace. To let the model choose, check **Allow the model to choose this version** and ask normally. Only allowed commands and descriptions are offered initially. The model can call `activate_skill` to load a workflow. To select one directly, use e.g. `/cpp-lifetime Review views returned by this parser`. Neither path grants permission to change files or publish anything. Each workflow includes a reference catalog. The model can request individual files with `read_skill_reference` from the reviewed snapshot. Initial and full review sizes are per Skill in UTF-8 bytes, excluding tool schemas.

| Command | Use it for | Modules | Initial | Full review |
|---|---|---:|---:|---:|
| [/cpp-review](../../.wuwe/skills/cpp-review/SKILL.md) | Review C++ changes for undefined behavior, ownership, conversions, bounds, API contracts and verification gaps. | 10 | 1,753 | 53,167 |
| [/cpp-lifetime](../../.wuwe/skills/cpp-lifetime/SKILL.md) | Trace borrowing, resource ownership, cleanup and exception safety from acquisition through the last use. | 4 | 1,356 | 23,918 |
| [/cpp-api](../../.wuwe/skills/cpp-api/SKILL.md) | Design C++ library contracts for ownership, parameters, errors and version-appropriate vocabulary types. | 12 | 1,910 | 62,961 |
| [/cpp-modernize](../../.wuwe/skills/cpp-modernize/SKILL.md) | Choose supported C++17, C++20 and C++23 idioms and organize headers, sources and module boundaries. | 9 | 1,701 | 47,968 |
| [/cpp-templates](../../.wuwe/skills/cpp-templates/SKILL.md) | Review template constraints, detection, overload participation, variation points and diagnostics. | 4 | 1,387 | 25,262 |
| [/cpp-concurrency](../../.wuwe/skills/cpp-concurrency/SKILL.md) | Trace threads, locks, condition variables, futures, executor shutdown and cancellation. | 10 | 2,692 | 53,957 |
| [/cpp-containers](../../.wuwe/skills/cpp-containers/SKILL.md) | Review compound operations, lock scope, safe access and ownership in concurrent containers. | 7 | 1,611 | 37,805 |
| [/cpp-atomics](../../.wuwe/skills/cpp-atomics/SKILL.md) | Check publication, memory ordering, progress, ABA and safe reclamation in atomic and lock-free code. | 5 | 1,473 | 25,869 |
| [/cpp-execution](../../.wuwe/skills/cpp-execution/SKILL.md) | Review coroutine suspension, task results, cancellation, executors and parallel execution policies. | 9 | 1,703 | 44,188 |
| [/cpp-low-latency](../../.wuwe/skills/cpp-low-latency/SKILL.md) | Review hot paths, allocation, data layout, concurrency and latency trade-offs against a measurable budget. | 9 | 2,239 | 48,751 |
| [/cpp-verify](../../.wuwe/skills/cpp-verify/SKILL.md) | Select and run focused C++ builds, tests, diagnostics and instrumentation appropriate to the change. | 3 | 1,312 | 20,144 |
| [/cmake-targets](../../.wuwe/skills/cmake-targets/SKILL.md) | Review target boundaries, transitive usage requirements, compiler options and generated sources. | 4 | 1,373 | 14,129 |
| [/cmake-package](../../.wuwe/skills/cmake-package/SKILL.md) | Verify installation, exported targets, dependency discovery and consumption of a relocated SDK. | 4 | 2,413 | 15,784 |
| [/cmake-dependencies](../../.wuwe/skills/cmake-dependencies/SKILL.md) | Choose imported targets, find_package, FetchContent or external builds with reproducible dependency versions. | 4 | 1,403 | 13,233 |
| [/cmake-testing](../../.wuwe/skills/cmake-testing/SKILL.md) | Configure reproducible presets, toolchains, CTest, optional analysis and sanitizers. | 4 | 1,386 | 13,777 |
| [/python-review](../../.wuwe/skills/python-review/SKILL.md) | Review Python control flow, naming, imports, resource handling, annotations and tests. | 6 | 1,532 | 24,988 |
| [/python-api](../../.wuwe/skills/python-api/SKILL.md) | Design function, class, protocol and typing contracts for Python callers. | 5 | 1,427 | 22,909 |
| [/python-testing](../../.wuwe/skills/python-testing/SKILL.md) | Plan isolated Python tests and type checks for public behavior, boundaries and failures. | 4 | 1,363 | 17,900 |
| [/python-cli](../../.wuwe/skills/python-cli/SKILL.md) | Check CLI entry points, validation, subprocess arguments, data handling and resource cleanup. | 4 | 1,363 | 17,866 |
| [/python-packaging](../../.wuwe/skills/python-packaging/SKILL.md) | Inspect Python project metadata, dependency groups, build isolation and installed command entry points. | 4 | 1,343 | 17,468 |
| [/python-concurrency](../../.wuwe/skills/python-concurrency/SKILL.md) | Trace asyncio tasks, threads, processes, cancellation, timeouts and resource ownership. | 4 | 1,392 | 17,719 |
| [/python-performance](../../.wuwe/skills/python-performance/SKILL.md) | Measure Python bottlenecks, bound concurrent work and validate improvements in the packaged application. | 5 | 1,461 | 22,024 |
| [/production-review](../../.wuwe/skills/production-review/SKILL.md) | Review working code for behavior preservation, accidental complexity, duplication, API friction and incomplete boundaries. | 5 | 1,527 | 17,024 |
| [/refactor](../../.wuwe/skills/refactor/SKILL.md) | Group related state and behavior, clarify dependency direction and extract shared structure only where justified. | 6 | 1,568 | 20,459 |
| [/git-workflow](../../.wuwe/skills/git-workflow/SKILL.md) | Inspect branch state, synchronization, conflicts, review readiness and safe history changes. | 4 | 1,461 | 18,046 |
| [/git-commit](../../.wuwe/skills/git-commit/SKILL.md) | Review staged changes, split unrelated work and draft commit messages that match each diff. | 3 | 1,339 | 14,450 |
| [/git-cleanup](../../.wuwe/skills/git-cleanup/SKILL.md) | Plan safe stash, restore and generated-file cleanup without losing local changes. | 2 | 1,238 | 8,355 |

## Original packs

Choose the passes relevant to the task. These lists include inherited packs, not an automatic chain or a request to run every pass. Each pass can also include supporting material outside the pack.

### CMake Best Practices (`cmake.best_practices`)

Task-aware CMake policies for target-based project structure, usage requirements, dependency management, install/export packaging, presets/toolchains, and testing or quality-tool integration.

`/cmake-targets` · `/cmake-package` · `/cmake-dependencies` · `/cmake-testing` (8 source modules including dependencies)

### CMake Production Refinement (`cmake.production_refinement`)

CMake refinement pack combining generic production-quality rules with target-based design, reproducibility, dependency hygiene, testing, and packaging guidance.

`/production-review` · `/refactor` · `/cmake-targets` · `/cmake-package` · `/cmake-dependencies` · `/cmake-testing` (16 source modules including dependencies)

### C++ Code Review (`cpp.code_review`)

Review-focused C++ policy pack emphasizing safety, API contracts, and structure.

`/cpp-review` · `/cpp-api` · `/cpp-modernize` · `/cpp-concurrency` · `/cpp-containers` · `/cpp-atomics` · `/cpp-execution` · `/cpp-verify` (27 source modules including dependencies)

### C++ Concurrency Expert (`cpp.concurrency_expert`)

Production C++ concurrency pack for synchronization, executors, atomics, lock-free code, coroutines, and verification.

`/cpp-review` · `/cpp-verify` · `/cpp-concurrency` · `/cpp-containers` · `/cpp-atomics` · `/cpp-execution` (21 source modules including dependencies)

### C++ Library API Design (`cpp.library_api_design`)

API design pack for library interfaces and standard-version vocabulary types.

`/cpp-api` · `/cpp-modernize` (11 source modules including dependencies)

### C++ Low Latency (`cpp.low_latency`)

Low-latency C++ pack extending safe generation with performance and concurrency rules.

`/cpp-review` · `/cpp-verify` · `/cpp-low-latency` · `/cpp-concurrency` · `/cpp-containers` · `/cpp-atomics` · `/cpp-execution` (23 source modules including dependencies)

### C++ Modernization (`cpp.modernization`)

Modernization pack for C++17/C++20 vocabulary types, RAII, and clearer APIs.

`/cpp-modernize` · `/cpp-api` · `/cpp-templates` · `/cpp-verify` (14 source modules including dependencies)

### C++ Production Refinement (`cpp.production_refinement`)

C++ refinement pack combining generic production-quality rules with C++ safety, API design, standard-version, and resource-management guidance.

`/production-review` · `/refactor` · `/cpp-review` · `/cpp-verify` · `/cpp-api` · `/cpp-modernize` · `/cpp-templates` (25 source modules including dependencies)

### C++ Safe Generation (`cpp.safe_generation`)

Safe default policy for generating modern C++.

`/cpp-review` · `/cpp-verify` (10 source modules including dependencies)

### Generic Production Refinement (`generic.production_refinement`)

Language-independent refinement pack for turning working code into clearer, more maintainable, production-quality code.

`/production-review` · `/refactor` (8 source modules including dependencies)

### Git Best Practices (`git.best_practices`)

Task-aware Git workflow policies for commits, staging, branching, synchronization, stashing, cleaning, conflict resolution, and history rewrite safety.

`/git-workflow` · `/git-commit` · `/git-cleanup` (6 source modules including dependencies)

### Python Best Practices (`python.best_practices`)

Tiered Python policies: compact core rules by default, focused API/testing guidance when requested, and heavier product-engineering rules only for packaging, security, CLI, concurrency, or performance tasks.

`/python-review` · `/python-api` · `/python-testing` · `/python-cli` · `/python-packaging` · `/python-concurrency` · `/python-performance` (14 source modules including dependencies)

### Python Production Refinement (`python.production_refinement`)

Python refinement pack combining generic production-quality rules with Python packaging, typing, testing, security, concurrency, and performance guidance.

`/production-review` · `/refactor` · `/python-review` · `/python-api` · `/python-testing` · `/python-cli` · `/python-packaging` · `/python-concurrency` · `/python-performance` (22 source modules including dependencies)

[Rule coverage](migration-coverage.md) · [Conversion and verification](migration-decisions.md) · [Evaluation fixtures](../../tests/skills/README.md)
