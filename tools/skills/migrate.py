"""Build Wuwe project Skills from a local ai-policy-runtime checkout. No runtime imports."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess

import yaml

ROOT = Path(__file__).resolve().parents[2]
SKILLS = Path('.wuwe/skills')
DOCS = Path('docs/skills')
TESTS = Path('tests/skills')
# Roots are source file stems. Dependencies are resolved by full module ID below.
# A module may be reused; its prose must always come from the same source.
GROUPS = {
    'cpp-review': (
        'C++ Code Review', 'Review C++ changes for undefined behavior, ownership, conversions, bounds, API contracts and verification gaps.',
        'Trace changed contracts through callers and failure paths. Rank confirmed regressions by impact, with file, line, triggering input and a focused test. Separate pre-existing issues. For concurrency, also consider /cpp-concurrency or /cpp-atomics.',
        'language_baseline undefined_behavior bounds_safety type_safety raii interface_intent error_model tooling'),
    'cpp-lifetime': (
        'C++ Lifetime and RAII', 'Trace borrowing, resource ownership, cleanup and exception safety from acquisition through the last use.',
        'Draw each ownership transfer and invalidation point. Test early returns, failed acquisition, moves, exceptions and escaping views. Distinguish a documented borrow from an owner.',
        'ownership_and_lifetime raii undefined_behavior error_model'),
    'cpp-api': (
        'C++ Library API Design', 'Design C++ library contracts for ownership, parameters, errors and version-appropriate vocabulary types.',
        'Start with caller examples, the supported standard and compatibility constraints. Show lifetime, nullability, transfer and error semantics in signatures. Do not recommend newer facilities just because they appear below.',
        'language_baseline interface_intent ownership_in_interfaces parameter_passing error_model cpp23_best_practices'),
    'cpp-modernize': (
        'C++ Modernization', 'Choose supported C++17, C++20 and C++23 idioms and organize headers, sources and module boundaries.',
        'Establish the minimum compiler, library and language modes first. Compare caller behavior and portability before replacing an idiom. Keep a tested fallback for supported older configurations.',
        'language_baseline standard_availability cpp17_best_practices cpp23_best_practices source_file_organization raii'),
    'cpp-templates': (
        'C++ Generic Constraints', 'Review template constraints, detection, overload participation, variation points and diagnostics.',
        'Identify intended valid and invalid instantiations. Check overload ambiguity and substitution failures in the actual standard mode. Prefer a smaller non-template boundary when variation is incidental.',
        'generic_constraints cpp20_best_practices'),
    'cpp-concurrency': (
        'C++ Concurrency Review', 'Trace threads, locks, condition variables, futures, executor shutdown and cancellation.',
        'Review only unless asked to edit. Follow submission, start, cancellation, completion and destruction. Identify the owners, lock order, wait predicates and happens-before edges. Prove a reachable interleaving, check for serialization and distinguish a data race from a logical race. Use gates and bounded waits, not timing luck. Report the location, impact, smallest fix, regression and unverified paths. For atomics or coroutine frames use /cpp-atomics or /cpp-execution separately.',
        'data_race_safety thread_lifetime synchronization_and_locks condition_variables tasks_and_futures thread_pools_executors'),
    'cpp-containers': (
        'C++ Concurrent Containers', 'Review compound operations, lock scope, safe access and ownership in concurrent containers.',
        'Trace an operation from lookup through the last use of its result. Try two clients interleaving a check and an update. Identify what remains protected after a lock is released and how invalidation is communicated.',
        'concurrent_data_structures'),
    'cpp-atomics': (
        'C++ Atomics and Lock-Free Review', 'Check publication, memory ordering, progress, ABA and safe reclamation in atomic and lock-free code.',
        'Name the exact reads, writes, synchronization edges and linearization points. Trace a stalled participant through reuse and reclamation. Do not infer a bug from relaxed order alone or correctness from a clean stress run.',
        'atomics_memory_model lock_free_expert'),
    'cpp-execution': (
        'C++ Coroutines and Execution', 'Review coroutine suspension, task results, cancellation, executors and parallel execution policies.',
        'Track the coroutine frame, captures, resumption context and final destruction. Account for rejected work, exception delivery, cancellation and side effects under each execution policy.',
        'coroutines_and_execution tasks_and_futures thread_pools_executors'),
    'cpp-low-latency': (
        'C++ Low Latency', 'Review hot paths, allocation, data layout, concurrency and latency trade-offs against a measurable budget.',
        'Name the workload, latency percentile and budget. Trace allocation, copies and blocking on the critical path. Compare a baseline and a change under equivalent conditions. The pack preference below applies only to proven hot paths and never overrides safety.',
        'hot_path allocation_control data_race_safety cpp20_best_practices'),
    'cpp-verify': (
        'C++ Verification', 'Select and run focused C++ builds, tests, diagnostics and instrumentation appropriate to the change.',
        'Inspect project presets, test targets and CI before choosing checks. Report actual commands, outcomes, unsupported tools and what remains untested. Distinguish a proposed command from an executed check.',
        'tooling execution'),
    'cmake-targets': (
        'CMake Targets', 'Review target boundaries, transitive usage requirements, compiler options and generated sources.',
        'Follow a consumer from target_link_libraries to its effective compile and link commands. Check private versus public requirements and rebuild generated outputs after changing their inputs.',
        'target_model usage_requirements compiler_options sources_options_modules'),
    'cmake-package': (
        'CMake Package Review', 'Verify installation, exported targets, dependency discovery and consumption of a relocated SDK.',
        'Review only unless asked to edit. Start from the documented consumer contract. Trace install(EXPORT), config and version files, public headers, compiler features and transitive link inputs. Separate build and install interfaces. Use fresh build trees and an isolated prefix; move the installation so its original path is unavailable. Verify selected configs, imported locations, compile and link paths, then run the consumer tests. Distinguish legitimate external dependencies from leaked paths. Report the first failing step and evidence, not a static guess. Never publish a package as part of review.',
        'install_export_package package_management'),
    'cmake-dependencies': (
        'CMake Dependencies', 'Choose imported targets, find_package, FetchContent or external builds with reproducible dependency versions.',
        'Inspect existing package providers and toolchains. Compare installed and fetched paths; verify target identity, version, configuration and transitive requirements without relying on the local package registry.',
        'package_management presets_toolchains'),
    'cmake-testing': (
        'CMake Presets and Testing', 'Configure reproducible presets, toolchains, CTest, optional analysis and sanitizers.',
        'Match generator, toolchain and configuration to CI. Confirm tests are discovered and executed, not just built. Compare the default build with opt-in diagnostics and check that flags do not leak to consumers.',
        'testing_and_analysis presets_toolchains compiler_options'),
    'python-review': (
        'Python Code Review', 'Review Python control flow, naming, imports, resource handling, annotations and tests.',
        'Check project conventions and supported Python versions. Trace behavior through imports, errors and cleanup. Use type and test guidance only where relevant; avoid unrelated packaging or framework changes.',
        'pythonic_baseline readability_and_naming data_model_and_control_flow resources_and_errors static_typing testing_practices'),
    'python-api': (
        'Python API Design', 'Design function, class, protocol and typing contracts for Python callers.',
        'Start with a minimal caller and failure case. Check defaults, mutability, decorators, type narrowing, protocol boundaries and compatibility. Compare the old and new public signatures.',
        'interfaces_and_typing classes_protocols function_contracts static_typing'),
    'python-testing': (
        'Python Testing and Types', 'Plan isolated Python tests and type checks for public behavior, boundaries and failures.',
        'Identify observable outcomes and meaningful negative cases. Isolate time, network and filesystem effects. Exercise real boundaries and report test counts, skips and remaining type gaps.',
        'testing_practices static_typing readability_and_naming'),
    'python-cli': (
        'Python CLI and Input Safety', 'Check CLI entry points, validation, subprocess arguments, data handling and resource cleanup.',
        'Trace untrusted input to its use. Check import-time behavior, main(argv), exit status, redaction, cleanup and diagnostic streams. Test with temporary data and no real credentials.',
        'cli_applications security_boundaries resources_and_errors'),
    'python-packaging': (
        'Python Packaging', 'Inspect Python project metadata, dependency groups, build isolation and installed command entry points.',
        'Identify the existing package manager and supported versions. Validate a built artifact from outside the source directory in a disposable environment; do not publish it.',
        'project_packaging cli_applications testing_practices'),
    'python-concurrency': (
        'Python Async and Concurrency', 'Trace asyncio tasks, threads, processes, cancellation, timeouts and resource ownership.',
        'Map task ownership and limits. Test cancellation, timeouts, partial failure and cleanup. Distinguish event-loop blocking from slow external work; measure before changing the execution model.',
        'async_and_concurrency resources_and_errors performance_engineering'),
    'python-performance': (
        'Python Performance and Delivery', 'Measure Python bottlenecks, bound concurrent work and validate improvements in the packaged application.',
        'Fix the workload and metric before tuning. Separate algorithmic cost, allocation and waiting. Compare equivalent packaged runs and preserve correctness, bounded work and cancellation.',
        'performance_engineering async_and_concurrency project_packaging data_model_and_control_flow'),
    'production-review': (
        'Production Readiness Review', 'Review working code for behavior preservation, accidental complexity, duplication, API friction and incomplete boundaries.',
        'Start with observable behavior and a representative caller. Identify unnecessary steps, repetition and unfinished paths. Preserve meaningful complexity. Rank concrete improvements and specify the smallest test that would detect behavioral drift.',
        'complexity_reduction expressive_implementation implementation_polish api_usability duplication_extraction'),
    'refactor': (
        'Behavior-Preserving Refactoring', 'Group related state and behavior, clarify dependency direction and extract shared structure only where justified.',
        'Map dependencies and observable behavior first. Compare the reasons each duplicate changes. Keep incidental similarity local. Plan small independently verifiable steps and check for cycles after each move.',
        'complexity_reduction component_grouping hierarchy_cleanup duplication_extraction parameterized_abstraction expressive_implementation'),
    'git-workflow': (
        'Git Workflow', 'Inspect branch state, synchronization, conflicts, review readiness and safe history changes.',
        'Read branch, upstream, status, staged and unstaged diffs first. Distinguish shared history from local work. A request for advice or a PR draft is not permission to rewrite, push, merge or publish. Confirm destructive or outward-facing steps separately.',
        'working_tree_safety branching_and_sync conflict_and_review history_rewrite_safety'),
    'git-commit': (
        'Git Commit Review', 'Review staged changes, split unrelated work and draft commit messages that match each diff.',
        'Separate the index from unstaged and untracked work. Check recent subjects and inspect each proposed patch. A message request does not authorize a commit or amend. Preserve unrelated work and verify the resulting scope.',
        'working_tree_safety commit_hygiene history_rewrite_safety'),
    'git-cleanup': (
        'Git Working Tree Safety', 'Plan safe stash, restore and generated-file cleanup without losing local changes.',
        'Inventory tracked, staged, untracked and ignored paths. Show a dry run and explain recovery before any deletion. Never treat this command as authorization to discard work.',
        'working_tree_safety stash_and_clean_safety'),
}

CASES = {
    'cpp-concurrency': ['cancellation-conflicts', 'worker-ownership', 'async-lease-lifetime'],
    'cmake-package': ['package-discovery'],
}
WUWE = {
    'cpp-concurrency': 'For Wuwe, start at `runtime/src/runtime_agent_host_service.cpp` and its header. Distinguish Stop, executor acknowledgement, the terminal write and actual exit. Check stale owners on resume, Qt thread affinity, queued callbacks and event-loop progress. From a configured test build run `ctest -R \'^wuwe_runtime_(backend|controller|agent_host)_tests$\' --no-tests=error --output-on-failure` with the correct configuration.',
    'cmake-package': 'For Wuwe, follow `runtime/README.md`, `runtime/CMakeLists.txt` and `cmake/wuwe-runtime-config.cmake.in`. Build the full installable configuration with `WUWE_ENABLE_INSTALL=ON` and `WUWE_BUILD_RUNTIME=ON`, not just RuntimeDesktop. Use matching Qt and SQLite dependencies. Check `find_package(wuwe-runtime 1.0 CONFIG REQUIRED)` and `find_package(wuwe 1.0 CONFIG REQUIRED)` separately. Run `ctest --test-dir <consumer-build> --no-tests=error --output-on-failure` for each, with the correct configuration.',
}

# A pack becomes a sequence of focused passes, not one oversized activation.
PASSES = {
    'cpp.safe_generation': 'cpp-review cpp-verify',
    'cpp.concurrency_expert': 'cpp-concurrency cpp-containers cpp-atomics cpp-execution',
    'cpp.library_api_design': 'cpp-api cpp-modernize',
    'cpp.low_latency': 'cpp-low-latency cpp-concurrency cpp-containers cpp-atomics cpp-execution',
    'cpp.code_review': 'cpp-review cpp-api cpp-modernize cpp-concurrency cpp-containers cpp-atomics cpp-execution cpp-verify',
    'cpp.modernization': 'cpp-modernize cpp-api cpp-templates cpp-verify',
    'cpp.production_refinement': 'cpp-api cpp-modernize cpp-templates',
    'python.best_practices': 'python-review python-api python-testing python-cli python-packaging python-concurrency python-performance',
    'python.production_refinement': '',
    'generic.production_refinement': 'production-review refactor',
    'cmake.best_practices': 'cmake-targets cmake-package cmake-dependencies cmake-testing',
    'cmake.production_refinement': '',
    'git.best_practices': 'git-workflow git-commit git-cleanup',
}


def load(path):
    return yaml.safe_load(path.read_text(encoding='utf-8'))


def require(ok, message):
    if not ok:
        raise ValueError(message)


def unique(items):
    return list(dict.fromkeys(items))


def closure(roots, dependencies, path=()):
    result = []
    for item in roots:
        require(item not in path, f'Cycle: {path} -> {item}')
        result.extend(closure(dependencies(item), dependencies, (*path, item)))
        result.append(item)
    return unique(result)


def block(data):
    # Only structural data uses YAML. Do not reflow the original English strings.
    text = yaml.safe_dump(data, allow_unicode=True, sort_keys=False, width=100000).rstrip()
    require(yaml.safe_load(text) == data, 'YAML round-trip failed')
    return f'```yaml\n{text}\n```'


def rule_text(level, rule):
    fields = [f'#### {rule["title"]}', '', f'`{rule["id"]}` · **{level}**', '']
    for key, value in rule.items():
        if key in ('id', 'title'):
            continue
        if isinstance(value, list):
            fields.append(f'- **{key}**:')
            fields.extend('  - ' + item for item in value)
        else:
            if key in ('when', 'unless', 'target', 'action', 'prefer'):
                value = '`' + value.rstrip('\n') + '`'
            fields.append(f'- **{key}**: {value}')
    return '\n'.join(fields)


def module_text(doc, source):
    skill = doc['skill']
    parts = [f'### {skill["name"]}', skill['description'],
             f'Module `{skill["id"]}` · {skill["version"]} · adapted from `{source}` (Apache-2.0).']
    if skill['dependencies']:
        parts.append('Prerequisites included here: ' + ', '.join(f'`{x}`' for x in skill['dependencies']) + '.')
    for level, rules in doc['rules'].items():
        parts.extend(rule_text(level, rule) for rule in rules)
    for key, data in doc.items():
        if key in ('skill', 'rules', 'task_analysis'):
            continue
        title = key.replace('_', ' ').capitalize()
        value = '\n'.join('- ' + x for x in data) if key in ('sources', 'source_notes', 'authoring_notes') else block(data)
        parts.extend(['#### ' + title, value])
    return '\n\n'.join(parts) + '\n'


def entry(command, refs, override):
    name, description, workflow, _ = GROUPS[command]
    parts = [f'---\nname: {name}\ncommand: {command}\ndescription: {description}\nreferences: on-demand\n---', workflow,
             'Use `read_skill_reference` with the exact `references/…md` path below to inspect relevant guidance before applying it. Start with the most specific module, not the entire catalog. If a result is omitted, do not claim to have read it.',
             'Use the request, code and build settings to interpret `when` and `unless`; these are conditions, not executable expressions. Do not assume a flag is true because a module is present. Respect exceptions and their required evidence. Apply hard constraints first, recommendations second, preferences only to break ties. Examples are illustrative, not findings.',
             'Stay within the requested scope and permissions. For reviews, report concrete evidence and distinguish confirmed issues from hypotheses. State what was verified and what was not. Answer in the user\'s language.']
    if command in WUWE:
        parts.extend(['## Wuwe checks', WUWE[command], 'Fixed cases, not current findings: ' + ', '.join(
            f'[{n.replace("-", " ")}](references/{n}.md)' for n in CASES[command]) + '.'])
    if command == 'cpp-low-latency':
        parts.extend(['## Pack preference: cpp.low_latency', block(override)])
    parts.extend(['## Available on demand', '\n'.join(f'- [{title}](references/{file})' for title, file in refs),
                  'Adapted from ai-policy-runtime (Apache-2.0). See `docs/skills/migration-decisions.md` for provenance.'])
    return '\n\n'.join(parts) + '\n'


def collect(source):
    docs, stems, paths, packs = {}, {}, {}, {}
    for file in sorted((source / 'skills').rglob('*.skill.yaml')):
        doc = load(file)
        key = doc['skill']['id']
        stem = file.name.removesuffix('.skill.yaml')
        require(key not in docs and stem not in stems, f'Duplicate module: {key}')
        require(not doc['skill']['incompatibilities'], f'Check incompatible module: {key}')
        docs[key], stems[stem], paths[key] = doc, key, file.relative_to(source).as_posix()
    for file in sorted((source / 'packs').glob('*.pack.yaml')):
        pack = load(file)
        key = pack['pack']['id']
        require(key not in packs and not pack['excludes'], f'Check pack: {key}')
        require(not pack['overrides'] or key == 'cpp.low_latency', f'Unmapped override: {key}')
        packs[key] = pack
    require(set(PASSES) == set(packs), 'Update pack mapping')
    return docs, stems, paths, packs


def generate(source):
    docs, stems, paths, packs = collect(source)
    require((source / 'LICENSE').read_bytes().replace(b'\r\n', b'\n') == (ROOT / 'LICENSE').read_bytes().replace(b'\r\n', b'\n'), 'Source license differs from LICENSE')
    rev = subprocess.check_output(['git', '-C', source, 'rev-parse', 'HEAD'], text=True).strip()
    dirty = subprocess.check_output(['git', '-C', source, 'status', '--porcelain', '--', 'skills', 'packs', 'tests/fixtures', 'LICENSE'])
    require(not dirty, 'Use a clean source checkout for the migrated files')
    output = {}
    def emit(path, text):
        require(path not in output, f'Duplicate output: {path}')
        output[path] = text.replace('\r\n', '\n').rstrip() + '\n'

    def deps(key):
        return docs[key]['skill']['dependencies']

    files = {key: name.replace('_', '-') + '.md' for name, key in stems.items()}
    commands, owners = {}, {}
    for command, (title, desc, _, roots) in GROUPS.items():
        folder = SKILLS / command
        primary = [stems[x] for x in roots.split()]
        for key in primary:
            owners.setdefault(key, command)
        modules = closure(primary, deps)
        refs = [(docs[key]['skill']['name'], files[key]) for key in modules]
        main = entry(command, refs, packs['cpp.low_latency']['overrides'])
        emit(folder / 'SKILL.md', main)
        bodies = {}
        for key in modules:
            name = files[key]
            bodies[name] = module_text(docs[key], paths[key])
            emit(folder / 'references' / name, bodies[name])
        for case in CASES.get(command, []):
            name = case + '.md'
            bodies[name] = (ROOT / folder / 'references' / name).read_text(encoding='utf-8')
        text = main.split('\n---\n', 1)[1].strip()
        for name in sorted(bodies):
            text += f'\n\n## references/{name}\n' + bodies[name].strip()
        size = len(text.encode())
        require(len(bodies) <= 16 and size <= 65536, f'{command}: {len(bodies)} files, {size} bytes')
        entry_bytes = main.split('\n---\n', 1)[1].strip().encode()
        commands[command] = dict(modules=modules, bytes=size, sha256=sha256(text.encode()).hexdigest(),
                                 entry_bytes=len(entry_bytes), entry_sha256=sha256(entry_bytes).hexdigest())
    require(set(owners) == set(docs), f'Unassigned: {set(docs) - set(owners)}')
    pack_rows = []
    for key, pack in packs.items():
        parents = closure([key], lambda x: packs[x].get('extends', []))
        passes = unique(name for p in parents for name in PASSES[p].split())
        need = closure([m for p in parents for m in packs[p]['includes']], deps)
        present = {m for name in passes for m in commands[name]['modules']}
        require(set(need) <= present, f'{key}: incomplete pack {set(need) - present}')
        pack_rows.append(f'### {pack["pack"]["name"]} (`{key}`)\n\n{pack["pack"]["description"]}\n\n' +
                         ' · '.join(f'`/{name}`' for name in passes) + f' ({len(need)} source modules including dependencies)')
    counts, seen = Counter(), set()
    rows = ['# Rule coverage', '', f'Upstream: `ai-policy-runtime` at `{rev}`. Each ID appears once below. The primary file is linked; other activations use identical generated copies. No source rule was discarded.', '']
    for key, doc in docs.items():
        primary = owners[key]
        ref = f'../../{SKILLS.as_posix()}/{primary}/references/{files[key]}'
        more = [c for c, info in commands.items() if key in info['modules'] and c != primary]
        rows.extend([f'## [{key}]({ref})', '', f'`{paths[key]}` → `/{primary}`' + ''.join(f', `/{c}`' for c in more), ''])
        for level, rules in doc['rules'].items():
            for rule in rules:
                rid = rule['id']
                require(rid not in seen, f'Duplicate rule {rid}')
                seen.add(rid)
                counts[level] += 1
                rows.append(f'- {level}: `{rid}`')
        rows.append('')
    require(counts == {'hard': 66, 'soft': 280, 'preference': 66}, counts)
    rows.extend(['## Pack-only override', '', '- `cpp.low_latency.preference.performance_when_safe` → `/cpp-low-latency` (additional to the module rules).'])
    emit(DOCS / 'migration-coverage.md', '\n'.join(rows))
    index = ['# Wuwe project Skills', '', 'Review and enable the desired revision in Skills for this workspace. To let the model choose, check **Allow the model to choose this version** and ask normally. Only allowed commands and descriptions are offered initially. The model can call `activate_skill` to load a workflow. To select one directly, use e.g. `/cpp-lifetime Review views returned by this parser`. Neither path grants permission to change files or publish anything. Each workflow includes a reference catalog. The model can request individual files with `read_skill_reference` from the reviewed snapshot. Initial and full review sizes are per Skill in UTF-8 bytes, excluding tool schemas.', '',
             '| Command | Use it for | Modules | Initial | Full review |', '|---|---|---:|---:|---:|']
    for name, info in commands.items():
        index.append(f'| [/{name}](../../{SKILLS.as_posix()}/{name}/SKILL.md) | {GROUPS[name][1]} | {len(info["modules"])} | {info["entry_bytes"]:,} | {info["bytes"]:,} |')
    index.extend(['', '## Original packs', '', 'Choose the passes relevant to the task. These lists include inherited packs, not an automatic chain or a request to run every pass. Each pass can also include supporting material outside the pack.', '', '\n\n'.join(pack_rows), '', '[Rule coverage](migration-coverage.md) · [Conversion and verification](migration-decisions.md) · [Evaluation fixtures](../../tests/skills/README.md)'])
    emit(DOCS / 'catalog.md', '\n'.join(index))
    # Keep the original routing metadata outside model context, including all aliases.
    metadata = {'revision': rev, 'commands': commands, 'packs': packs,
                'modules': {k: {a: v for a, v in doc.items() if a in ('skill', 'task_analysis')} for k, doc in docs.items()}}
    emit(DOCS / 'source-index.json', json.dumps(metadata, ensure_ascii=False, indent=2))
    for file in sorted((source / 'tests/fixtures').glob('*.yaml')):
        emit(TESTS / 'fixtures' / file.name, file.read_text(encoding='utf-8'))
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--write', action='store_true', help='Replace generated files; by default compare only')
    args = parser.parse_args()
    output = generate(args.source.resolve())
    changed = []
    for path, text in output.items():
        dest = ROOT / path
        require(dest.resolve() == dest, f'Refusing redirected path {path}')
        if dest.exists() and dest.read_text(encoding='utf-8') == text:
            continue
        changed.append(path)
        if args.write:
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(text.encode())
    if changed and not args.write:
        raise SystemExit('Missing or stale files:\n' + '\n'.join(map(str, changed)))
    print(f'{len(GROUPS)} commands; {len(output)} generated files; {len(changed)} updated')


if __name__ == '__main__':
    main()
