### Python Readability And Naming

Python style policy for PEP 8 naming, imports, comments, docstrings, and source layout.

Module `python.style.readability_and_naming` · 1.0.0 · adapted from `skills/domain/python/style/readability_and_naming.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Do not use wildcard imports

`python.style.no_wildcard_imports` · **hard**

- **when**: `language == "python"`
- **must_not**: Do not use wildcard imports in production Python code.
- **target**: `imports`
- **action**: `forbid`
- **rationale**: Wildcard imports hide dependencies, obscure names, and make review harder.

#### Follow PEP 8 when sensible

`python.style.follow_pep8_when_sensible` · **soft**

- **when**: `language == "python"`
- **should**: Follow PEP 8 naming, indentation, whitespace, and layout conventions when they fit the project and do not conflict with local style.
- **target**: `style`
- **action**: `recommend`
- **rationale**: Consistent style keeps Python modules easy to scan.

#### Use conventional Python names

`python.style.name_by_role` · **soft**

- **when**: `language == "python"`
- **should**: Use lower_case_with_underscores for functions, variables, modules, and packages; CapWords for classes and exceptions; and ALL_CAPS for constants.
- **target**: `naming`
- **action**: `recommend`
- **rationale**: Conventional names communicate object roles before reading bodies.

#### Avoid ambiguous short names

`python.style.avoid_ambiguous_short_names` · **soft**

- **when**: `language == "python"`
- **should_not**: Avoid ambiguous one-letter names, especially l, O, and I, except in tiny local scopes where the meaning is immediately obvious.
- **target**: `naming`
- **action**: `discourage`
- **rationale**: Ambiguous names increase reading and review cost.

#### Organize imports by origin

`python.style.organize_imports` · **soft**

- **when**: `language == "python"`
- **should**: Keep imports at module top level and group them as standard library, third-party packages, and local modules, separated by blank lines.
- **target**: `imports`
- **action**: `recommend`
- **rationale**: Import grouping makes dependency origin and module coupling visible.

#### Prefer clear import boundaries

`python.style.prefer_module_import_boundaries` · **soft**

- **when**: `language == "python"`
- **should**: Prefer importing modules or explicit public names over importing deep implementation symbols, unless the dependency's documented API recommends it.
- **target**: `imports`
- **action**: `recommend`
- **rationale**: Clear import boundaries reduce circular-import and name-shadowing risk.

#### Document public Python APIs

`python.style.use_docstrings_for_public_api` · **soft**

- **when**: `language == "python"`
- **should**: Use concise docstrings for public modules, classes, functions, and methods, including arguments, return semantics, important exceptions, and examples when they clarify usage.
- **target**: `documentation`
- **action**: `recommend`
- **rationale**: Public Python APIs need contracts that readers and tools can consume.

#### Comments explain why

`python.style.comments_explain_why` · **soft**

- **when**: `language == "python"`
- **should**: Use comments sparingly to explain non-obvious reasons, constraints, or tradeoffs; prefer clearer names or smaller functions for restating what code already says.
- **target**: `comments`
- **action**: `recommend`
- **rationale**: Comments age better when they capture intent instead of mechanics.

#### Prefer project style over external defaults

`python.style.preference_project_style_over_external_defaults` · **preference**

- **when**: `language == "python"`
- **prefer**: `project_local_style`
- **over**:
  - generic_style_preference
- **target**: `style`
- **action**: `prefer`

#### Sources

- https://gist.github.com/sloria/7001839
- https://gist.github.com/ruimaranhao/4e18cbe3dad6f68040c32ed6709090a3
- pep:8
- pep:257

#### Verification

```yaml
llm_self_check:
- id: python.style.verify_imports_and_names
  type: llm_self_check
  applies_to:
  - imports
  - naming
  - documentation
  severity: advisory
  prompt: Check that Python imports, names, docstrings, and comments follow local style and remain readable without hidden dependencies.
```
