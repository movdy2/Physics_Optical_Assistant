# Developer guide

Use this guide to find the implementation, understand where a change belongs, and choose the right checks. It follows the current source tree; it is not a proposal to redesign it.

## Start here

1. [Architecture and data flow](architecture.md) — source layout, startup, page lifecycle, and report flow.
2. [Graphics, motion, and direct manipulation](graphics-and-interaction.md) — canvas rendering, drag flow, animation lifecycle, and visual-design rules.
3. [Formula and numerical algorithms](algorithms.md) — parsing, units, roots, uncertainty, fitting, and exports.
4. [Physics models and input names](physics-models.md) — experiment inputs, equations, assumptions, and edge cases.
5. [Validation and testing](validation-testing.md) — input contracts, focused test commands, and a contributor checklist.

## Common tasks

- **Build and test:** follow the [validation and testing guide](validation-testing.md). It distinguishes the Qt-free checks from the GUI, data, and interaction tests; report a missing tool as “not run,” not as a pass.
- **Edit a screen:** open the repository's top-level `CMakeLists.txt` as a CMake project in Qt Creator. Edit the form files in `src/ui/*.ui`; CMake's AUTOUIC generates the `ui_*.h` wrappers, so do not edit generated files. C++ handles widget behavior and layout-specific logic.
- **Change bundled formulas, presets, themes, or translations:** follow [CONTENT.md](../CONTENT.md) and edit `data/content.sqlite3` with the repository's supported SQLite workflow. Keep Arabic terms consistent with [ARABIC_GLOSSARY.md](../ARABIC_GLOSSARY.md).
- **Regenerate the checked-in SVG diagrams:** build the `generate_diagrams` target after configuring the project. The direct Lua scripts in `tools/` require Lua 5.4; see the [build requirements](../../README.md#build-from-source).
- **Change per-user data, migrations, or backups:** read [USER_DATA.md](../USER_DATA.md) before editing the user-store adapter or schema.

## Companion documentation

- [Architecture notes](../ARCHITECTURE.md) — layer boundaries, current findings, and what the source guard checks.
- [Physics theory guide](../physics-guide/README.md) — 11 theory-focused articles covering the app's 12 experiment pages, including both polarization pages.
- [English experiment guides](../en/index.md) and [Arabic experiment guides](../ar/index.md) — student-facing explanations, separate from this source guide.
- [Publishing the guides](../PUBLISHING.md) — GitHub Pages configuration and local preview.
- [Contribution guide](../../CONTRIBUTING.md) — project-wide review and pull-request expectations.

## Reading source references

A reference such as `Report` (`src/core/ExperimentReports.h:37`) points to a symbol and its current source line. Line references are navigation aids, not proof that the surrounding explanation is scientifically correct. The citation test checks the path, line range, and symbol spelling; it cannot replace reading the implementation, its assumptions, and the tests.

The guide deliberately follows the checked-out code rather than treating a UI label or a proposed design as the implementation. When a statement concerns an approximation, sign convention, normalized intensity, or invalid domain, the relevant caveat is called out next to the model that uses it. Scientific changes still need independent review and a worked-value regression test.
