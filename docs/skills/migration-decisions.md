# Migrating ai-policy-runtime to Wuwe Desktop's built-in Skills

## Provenance and scope

The English guidance, source metadata, packs and test fixtures come from `ai-policy-runtime`, revision `2002961ac4005328ff656deed489c77a4caab89c`. Its [Apache License 2.0](../../LICENSE) is identical to Wuwe's. No upstream NOTICE file was present. The references are modified documents: Wuwe adds Markdown structure, task workflows, links and local verification instructions. The four historical Wuwe cases are separate English adaptations of the project examples introduced in `f9754a0`, not upstream policy rules.

- [Catalog and pack passes](catalog.md) · [Rule-by-rule coverage](migration-coverage.md) · [Original module metadata, task analysis, packs and activation hashes](source-index.json).
- All 66 module titles and descriptions, 412 rule IDs and their fields, exceptions, checks, examples, notes and source anchors retain the original English. The conversion reads YAML values, so quoting, wrapping, comments and trailing scalar line breaks can differ. No prose is translated or condensed by a model.
- Hard, soft and preference sections stay distinct. The single low-latency pack override is additional to the 412 rules. Its conditional preference is local to `/cpp-low-latency`. Pack inheritance and Python groups are preserved in the index. A pack's passes cover its transitive modules; they are not a promise to evaluate the old policy DSL.
- The old keyword aliases, confidence scores, feature detection and pack metadata remain offline for traceability. Built-in Skills use explicit slash commands or, with separate per-version approval, model-selected tool calls. No embedding router or policy compiler is required. The model evaluates applicability and exceptions from the actual task. The original [evaluation fixtures](../../tests/skills/README.md) remain multilingual on purpose.

## Why focused commands?

Desktop reads all files for review and snapshot integrity, not for immediate model injection. The full reviewed package must fit 65,536 UTF-8 bytes including headings, with at most 16 references. `references: on-demand` keeps only the workflow and catalog in the initial prompt. The model can use the run-local `read_skill_reference` tool to request a reviewed file. References are expanded for the model only, newest first and without duplicates, as space permits. These commands require a Runtime build with on-demand support. Every command carries its module dependencies locally. Generated copies are intentional: there is no cross-folder include, symlink, network fetch or runtime Python dependency. One canonical source module supplies every copy. Commands can be used independently; choose relevant passes rather than concatenating a pack into one request. The 27 general workflows and their references live under `runtime/skills/` and ship as compiled Qt resources. They are enabled by default for explicit use in any chat, including without a project. Model choice requires a separate grant for the embedded revision, independent of project permissions.

Wuwe-specific checks and four historical cases stay in the repository as [Wuwe concurrency](../../.wuwe/skills/wuwe-cpp-concurrency/SKILL.md) and [Wuwe packaging](../../.wuwe/skills/wuwe-cmake-package/SKILL.md). They never enter the application resources. Review and enable these project commands separately. A changed project revision requires fresh review. Existing runs continue with their pinned bytes.

## Repeat the migration

Use Python 3.10+, PyYAML 6 and Git with a clean local source checkout at the recorded revision. From the Wuwe root, compare before writing:

```text
python -I tools/skills/migrate.py ../ai-policy-runtime
python -I tests/skills/check.py
```

To deliberately regenerate, review local changes first, then add `--write` to the first command. It writes only the generated entries, module references, catalog, coverage, metadata and fixtures. It does not delete obsolete files. Edit command workflows in the generator, not generated Markdown. Maintain both Wuwe project entries and their four cases by hand; they are not converter outputs. Rebuild Desktop after regenerating embedded resources. For a new upstream revision, review the changed source and licensing, update this revision, grouping, rule counts and evaluation expectations, and rerun both checks and the Runtime probe. Review any stale files reported before removing them.
