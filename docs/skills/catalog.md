# Wuwe Desktop engineering Skills

These 27 built-in Skills ship with Wuwe Desktop and work with or without a project. Find them under **Settings → Skills → Manage skills → Built-in**. To let the model choose, check **Allow the model to choose this version** and ask normally. Only allowed commands and descriptions are offered initially. The model can call `activate_skill` to load a workflow. To select one directly, use e.g. `/cpp-lifetime Review views returned by this parser`. Neither path grants permission to change files or publish anything. Each workflow includes a reference catalog. The model can request individual files with `read_skill_reference` from the reviewed snapshot. Initial and full review sizes are per Skill in UTF-8 bytes, excluding tool schemas.

| Command | Use it for | Modules | Initial | Full review |
|---|---|---:|---:|---:|
| [/cpp-review](../../runtime/skills/cpp-review/SKILL.md) | Review C++ changes for undefined behavior, ownership, conversions, bounds, API contracts and verification gaps. | 10 | 1,713 | 53,127 |
| [/cpp-lifetime](../../runtime/skills/cpp-lifetime/SKILL.md) | Trace borrowing, resource ownership, cleanup and exception safety from acquisition through the last use. | 4 | 1,316 | 23,878 |
| [/cpp-api](../../runtime/skills/cpp-api/SKILL.md) | Design C++ library contracts for ownership, parameters, errors and version-appropriate vocabulary types. | 12 | 1,870 | 62,921 |
| [/cpp-modernize](../../runtime/skills/cpp-modernize/SKILL.md) | Choose supported C++17, C++20 and C++23 idioms and organize headers, sources and module boundaries. | 9 | 1,661 | 47,928 |
| [/cpp-templates](../../runtime/skills/cpp-templates/SKILL.md) | Review template constraints, detection, overload participation, variation points and diagnostics. | 4 | 1,347 | 25,222 |
| [/cpp-concurrency](../../runtime/skills/cpp-concurrency/SKILL.md) | Trace threads, locks, condition variables, futures, executor shutdown and cancellation. | 10 | 2,003 | 49,510 |
| [/cpp-containers](../../runtime/skills/cpp-containers/SKILL.md) | Review compound operations, lock scope, safe access and ownership in concurrent containers. | 7 | 1,571 | 37,765 |
| [/cpp-atomics](../../runtime/skills/cpp-atomics/SKILL.md) | Check publication, memory ordering, progress, ABA and safe reclamation in atomic and lock-free code. | 5 | 1,433 | 25,829 |
| [/cpp-execution](../../runtime/skills/cpp-execution/SKILL.md) | Review coroutine suspension, task results, cancellation, executors and parallel execution policies. | 9 | 1,663 | 44,148 |
| [/cpp-low-latency](../../runtime/skills/cpp-low-latency/SKILL.md) | Review hot paths, allocation, data layout, concurrency and latency trade-offs against a measurable budget. | 9 | 2,199 | 48,711 |
| [/cpp-verify](../../runtime/skills/cpp-verify/SKILL.md) | Select and run focused C++ builds, tests, diagnostics and instrumentation appropriate to the change. | 3 | 1,272 | 20,104 |
| [/cmake-targets](../../runtime/skills/cmake-targets/SKILL.md) | Review target boundaries, transitive usage requirements, compiler options and generated sources. | 4 | 1,333 | 14,089 |
| [/cmake-package](../../runtime/skills/cmake-package/SKILL.md) | Verify installation, exported targets, dependency discovery and consumption of a relocated SDK. | 4 | 1,764 | 13,662 |
| [/cmake-dependencies](../../runtime/skills/cmake-dependencies/SKILL.md) | Choose imported targets, find_package, FetchContent or external builds with reproducible dependency versions. | 4 | 1,363 | 13,193 |
| [/cmake-testing](../../runtime/skills/cmake-testing/SKILL.md) | Configure reproducible presets, toolchains, CTest, optional analysis and sanitizers. | 4 | 1,346 | 13,737 |
| [/python-review](../../runtime/skills/python-review/SKILL.md) | Review Python control flow, naming, imports, resource handling, annotations and tests. | 6 | 1,492 | 24,948 |
| [/python-api](../../runtime/skills/python-api/SKILL.md) | Design function, class, protocol and typing contracts for Python callers. | 5 | 1,387 | 22,869 |
| [/python-testing](../../runtime/skills/python-testing/SKILL.md) | Plan isolated Python tests and type checks for public behavior, boundaries and failures. | 4 | 1,323 | 17,860 |
| [/python-cli](../../runtime/skills/python-cli/SKILL.md) | Check CLI entry points, validation, subprocess arguments, data handling and resource cleanup. | 4 | 1,323 | 17,826 |
| [/python-packaging](../../runtime/skills/python-packaging/SKILL.md) | Inspect Python project metadata, dependency groups, build isolation and installed command entry points. | 4 | 1,303 | 17,428 |
| [/python-concurrency](../../runtime/skills/python-concurrency/SKILL.md) | Trace asyncio tasks, threads, processes, cancellation, timeouts and resource ownership. | 4 | 1,352 | 17,679 |
| [/python-performance](../../runtime/skills/python-performance/SKILL.md) | Measure Python bottlenecks, bound concurrent work and validate improvements in the packaged application. | 5 | 1,421 | 21,984 |
| [/production-review](../../runtime/skills/production-review/SKILL.md) | Review working code for behavior preservation, accidental complexity, duplication, API friction and incomplete boundaries. | 5 | 1,487 | 16,984 |
| [/refactor](../../runtime/skills/refactor/SKILL.md) | Group related state and behavior, clarify dependency direction and extract shared structure only where justified. | 6 | 1,528 | 20,419 |
| [/git-workflow](../../runtime/skills/git-workflow/SKILL.md) | Inspect branch state, synchronization, conflicts, review readiness and safe history changes. | 4 | 1,421 | 18,006 |
| [/git-commit](../../runtime/skills/git-commit/SKILL.md) | Review staged changes, split unrelated work and draft commit messages that match each diff. | 3 | 1,299 | 14,410 |
| [/git-cleanup](../../runtime/skills/git-cleanup/SKILL.md) | Plan safe stash, restore and generated-file cleanup without losing local changes. | 2 | 1,198 | 8,315 |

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
