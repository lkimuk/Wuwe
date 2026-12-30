"""Offline integrity and explicit-command coverage; never evaluate fixture prompts as code."""
import argparse
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
import re

import yaml

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BUILTIN = ROOT / 'runtime/skills'
PROJECT = ROOT / '.wuwe/skills'
DOCS = ROOT / 'docs/skills'
# The old compiler sometimes combined or humanized source rules. Match the
# corresponding source IDs, not invented sentences in the migrated guidance.
SUMMARIES = {
    'Verify behavior preservation': 'generic.complexity.review_net_complexity',
    'Prefer simple common case usage': 'generic.api.preference_simple_common_case',
    'Verify the resulting API requires fewer or clearer user steps': 'generic.api.review_common_case',
    'Preserve ownership and lifetime safety': 'cpp.lifetime.no_dangling_access',
    'Verify recommendations use facilities available in the selected C++ standard':
        'cpp.standard.standard_availability.verify.standard_version_idiom_review',
    'Do not use facilities unavailable in the selected C++ standard': 'cpp.standard.no_unavailable_library_recommendation',
    'Prefer available standard facility': 'cpp.standard.preference_available_facility',
}


def check(condition, message):
    if not condition:
        raise ValueError(message)


def text(file):
    return file.read_text(encoding='utf-8')


def read_commands(index):
    builtin = {p.parent.name for p in BUILTIN.glob('*/SKILL.md')}
    project = {p.parent.name for p in PROJECT.glob('*/SKILL.md')}
    engineering = set(index['commands'])
    check(len(engineering) == 27 and engineering <= builtin, 'missing bundled engineering Skills')
    check(not engineering.intersection(project), 'old project copies shadow the new library')
    for name, count in [('wuwe-cpp-concurrency', 3), ('wuwe-cmake-package', 1)]:
        check(name in project and name not in builtin, f'{name}: project-only cases')
        folder = PROJECT / name
        entry = text(folder / 'SKILL.md')
        refs = list((folder / 'references').glob('*.md'))
        check(f'command: {name}\n' in entry and len(refs) == count and
              all(f'](references/{f.name})' in entry and re.match(r'### [CP]-0[123] ', text(f)) for f in refs), name)
    commands, modules, levels = {}, {}, {}
    for name, info in index['commands'].items():
        check(re.fullmatch('[a-z][a-z0-9_-]{0,47}', name), name)
        directory = BUILTIN / name
        check(not (directory / 'skill.json').exists(), f'{name}: manifest would shadow SKILL.md')
        main = text(directory / 'SKILL.md')
        header, body = main.removeprefix('---\n').split('\n---\n', 1)
        meta = dict(line.split(': ', 1) for line in header.splitlines())
        check(meta['command'] == name and meta['name'] and meta['description'], name)
        body = body.strip()
        check(meta.get('references') == 'on-demand' and 'read_skill_reference' in body, name)
        check(len(body.encode()) == info['entry_bytes'] <= 4096 and
              hashlib.sha256(body.encode()).hexdigest() == info['entry_sha256'], f'{name}: entry size or digest')
        refs = sorted((directory / 'references').glob('*.md'))
        links = re.findall(r'\]\(references/([^)]*)\)', main)
        check(len(refs) <= 16 and sorted(links) == [r.name for r in refs], f'{name}: references')
        check(not list((directory / 'templates').glob('*.md')), f'{name}: unexpected templates')
        loaded = set()
        for ref in refs:
            data = text(ref).strip()
            body += f'\n\n## references/{ref.name}\n{data}'
            match = re.search(r'^Module `([^`]+)`', data, re.M)
            check(match, f'{ref}: expected a source module, not project guidance')
            key = match[1]
            check(key not in loaded and modules.setdefault(key, data) == data, f'{ref}: duplicate or divergent')
            loaded.add(key)
            source = index['modules'][key]['skill']
            check(source['name'] in data and source['description'] in data, key)
            check(set(source['dependencies']) <= set(info['modules']), f'{key}: missing dependency')
        check(loaded == set(info['modules']), f'{name}: module set')
        encoded = body.encode()
        check(len(encoded) == info['bytes'] <= 65536 and hashlib.sha256(encoded).hexdigest() == info['sha256'],
              f'{name}: unexpected size or digest')
        commands[name] = dict(info, references=links, body=body)
    check(set(modules) == set(index['modules']) and len(modules) == 66, 'module inventory')
    for module, data in modules.items():
        for rid, level in re.findall(r'^`([^`]+)` · \*\*(hard|soft|preference)\*\*$', data, re.M):
            check(rid not in levels, f'duplicate rule {rid}')
            levels[rid] = level
    check(Counter(levels.values()) == {'hard': 66, 'soft': 280, 'preference': 66}, 'rule counts')
    coverage = text(DOCS / 'migration-coverage.md')
    check(sorted(re.findall(r'^- (hard|soft|preference): `([^`]+)`$', coverage, re.M)) ==
          sorted((level, rid) for rid, level in levels.items()), 'rule index')
    for doc in [*DOCS.glob('*.md'), HERE / 'README.md']:
        for link in re.findall(r'\]\(([^)]+)\)', text(doc)):
            check('\\' not in link and (doc.parent / link).is_file(), f'{doc}: {link}')
    catalog = text(DOCS / 'catalog.md')
    check(len(index['packs']) == 13, 'pack count')
    for key, pack in index['packs'].items():
        section = catalog.split(f'(`{key}`)', 1)[1].split('\n### ', 1)[0]
        passes = re.findall(r'`/([a-z0-9-]+)`', section)
        available = {m for c in passes for m in commands[c]['modules']}
        pending = [key]
        visited = set()
        while pending:
            parent = pending.pop()
            if parent in visited:
                continue
            visited.add(parent)
            spec = index['packs'][parent]
            pending.extend(spec.get('extends', []))
            check(set(spec['includes']) <= available, f'{key}: incomplete pack {parent}')
        for override in pack['overrides']:
            check(any(override['id'] in commands[c]['body'] for c in passes), override['id'])
    print(f'{len(commands)} commands; 13 packs; {len(modules)} modules; {len(levels)} unique rules')
    return commands, modules


def compare_source(source, index, modules):
    # Independent of the renderer: check every rule within its own Markdown
    # section, and parse nested verification, example and exception data back.
    seen, counts = set(), Counter()
    for file in (source / 'skills').rglob('*.skill.yaml'):
        doc = yaml.safe_load(text(file))
        key = doc['skill']['id']
        check(key not in seen, key)
        seen.add(key)
        check(index['modules'][key] == {k: doc[k] for k in ('skill', 'task_analysis') if k in doc}, key)
        body = modules[key]
        for level, rules in doc['rules'].items():
            for rule in rules:
                label = f'#### {rule["title"]}\n\n`{rule["id"]}` · **{level}**\n\n'
                check(body.count(label) == 1, label)
                section = body.split(label)[1].split('\n#### ', 1)[0].strip()
                fields = {}
                for item in re.split(r'(?m)^- \*\*', section)[1:]:
                    name, value = item.split('**:', 1)
                    fields[name] = value.rstrip().split('\n  - ')[1:] if value.startswith('\n') else value.strip().strip('`')
                expected = {k: v.rstrip('\n') if isinstance(v, str) else v for k, v in rule.items() if k not in ('title', 'id')}
                check(fields == expected, f'{key}: {rule["id"]}')
                counts['rules'] += 1
        for field in set(doc) - {'skill', 'task_analysis', 'rules'}:
            section = body.split('#### ' + field.replace('_', ' ').capitalize() + '\n\n')[1].split('\n#### ', 1)[0].strip()
            value = yaml.safe_load(section[8:-3]) if section.startswith('```yaml\n') else [x[2:] for x in section.splitlines()]
            check(value == doc[field], f'{key}: {field}')
            counts[field] += 1
    check(seen == set(modules) and counts['rules'] == 412, 'source coverage')
    packs = [yaml.safe_load(text(p)) for p in (source / 'packs').glob('*.pack.yaml')]
    check({p['pack']['id']: p for p in packs} == index['packs'], 'original pack metadata')
    for f in (source / 'tests/fixtures').glob('*.yaml'):
        check(text(f) == text(HERE / 'fixtures' / f.name), f)
    print('Compared source fields:', dict(sorted(counts.items())))


def evaluate(index, commands):
    with (HERE / 'cases.tsv').open(encoding='utf-8', newline='') as stream:
        rows = list(csv.DictReader(stream, delimiter='\t'))
    routes = {r['case']: r for r in rows}
    check(len(routes) == len(rows), 'duplicate annotations')
    inputs, used, counts = [], set(), Counter()
    for file in sorted((HERE / 'fixtures').glob('*.yaml')):
        doc = yaml.safe_load(text(file))
        task = file.stem.endswith('_task')
        cases = [dict(id=file.stem, prompt=doc['task'], **doc)] if task else doc['cases']
        check(len({c['id'] for c in cases}) == len(cases), file)
        for case in cases:
            key = case['id']
            route = key.removeprefix('en_') if key.startswith('en_python_') and key[3:] in routes else key
            ready = case.get('applicable', case.get('activation_ready', True))
            check(ready == (route in routes), f'{file}: {key} annotation')
            command = routes[route]['command'] if ready else ''
            inputs.append(dict(id=file.stem + '/' + key, prompt=case['prompt'], command=command))
            counts['tasks' if task else 'prompt' if 'prompt_quality' in file.name else 'recall'] += 1
            if not ready:
                counts['negative'] += 1
                continue
            used.add(route)
            body = commands[command]['body']
            for rid in routes[route]['required_ids'].split():
                check(f'`{rid}`' in body or f'id: {rid}\n' in body, f'{key}: {rid}')
            for phrase in case.get('include', []):
                if phrase in body:
                    counts['literal'] += 1
                else:
                    check(phrase in SUMMARIES and SUMMARIES[phrase] in body, f'{key}: {phrase}')
                    counts['mapped'] += 1
            modules = set(commands[command]['modules'])
            if case.get('expected_any_skill'):
                check(modules.intersection(case['expected_any_skill']), key)
            if task:
                check(set(case['packs']) <= index['packs'].keys(), key)
                expected = case['expected']
                for ident in expected['activates']:
                    check(ident in modules or any(ident in index['packs'][k].get('extends', []) for k in case['packs']), ident)
                check(not modules.intersection(expected.get('avoids', [])), key)
                for phrase in expected.get('statements', []) + expected.get('recommends', []):
                    check(phrase in body, f'{key}: {phrase}')
    check(used == routes.keys(), 'unused annotations')
    check((counts['tasks'], counts['prompt'], counts['recall'], counts['negative']) == (6, 27, 41, 13), counts)
    print('Fixture coverage (not model quality):', dict(counts))
    return inputs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, help='Compare all original YAML fields with the migration')
    parser.add_argument('--export', type=Path, help='New file for the Runtime probe')
    args = parser.parse_args()
    index = json.loads(text(DOCS / 'source-index.json'))
    commands, modules = read_commands(index)
    if args.source:
        compare_source(args.source, index, modules)
    cases = evaluate(index, commands)
    if args.export:
        for command in commands.values():
            del command['body']
        with args.export.open('x', encoding='utf-8') as output:
            json.dump(dict(commands=commands, cases=cases), output, ensure_ascii=False)


if __name__ == '__main__':
    main()
