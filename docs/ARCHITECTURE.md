# Architecture

This document maps the application as it exists, describes its architectural seams, and distinguishes build-enforced boundaries from conventions.

The source and page-constructor counts below were re-measured from tracked files using their current working-tree contents after merging `master` at `9ca8d15`. They are structural snapshots, not full-application or release verification. `tests/test_architecture_metrics.lua` and the documentation citation audit pass for this snapshot; the site contract and whitespace checks are also run locally. CMake and Qt development components are unavailable here, so configure, CTest, and GUI/data/interaction targets were not built locally. The earlier GitHub Actions run [51636155134](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/51636155134) failed during configuration on older merge revision `792edba`, before later master fixes; it does not verify the current PR snapshot. Re-run the commands in [Appendix: measuring the claims](#appendix-measuring-the-claims) before relying on a count — they drift.

## Project map and repository tree

The diagram gives the runtime/build picture first: the desktop entry point starts the application composition root, the Qt UI calls the plain C++ physics layer and the SQLite adapters, and the data layer implements interfaces declared by core. The bundled course database and per-user database are separate on purpose. `src/App.cpp` is compiled into `phy104_ui`; it wires the services and pages rather than being a fourth library.

![System architecture and repository map for PHY104 Optical Assistant](architecture-project-map.svg)

### Repository layout (selected)

```text
Physics_Optical_Assistant/
├── .github/                  CI workflows and repository automation
├── assets/                   icons, fonts, experiment diagrams, styles, Qt resources
├── data/
│   └── content.sqlite3       bundled, validated course content (read-only at runtime)
├── docs/
│   ├── _layouts/             Jekyll template for guide pages
│   ├── ar/                   Arabic student experiment guides
│   ├── en/                   English student experiment guides
│   ├── developer-guide/      source, algorithms, validation and tests
│   ├── physics-guide/        theory companion, one article per experiment
│   ├── releases/             version-specific release notes
│   ├── screenshots/          representative project images
│   ├── site/                 published-site styles and scripts
│   ├── _config.yml, index.html  GitHub Pages configuration and home page
│   ├── ARABIC_GLOSSARY.md    shared Arabic terminology
│   ├── architecture-project-map.svg
│   ├── Contributing.md       contributor and review expectations
│   ├── PUBLISHING.md         Pages deployment and preview instructions
│   ├── PROJECT_TODO.md       open project work
│   ├── UI_AUDIT.md           visual/accessibility audit notes
│   └── ARCHITECTURE.md       code map and architecture findings
├── packaging/                Arch, Debian, Flatpak, Nix, Linux and Windows recipes
├── src/
│   ├── core/                 Qt-free physics, solvers, reports and value models
│   ├── data/                 SQLite repositories, settings and user stores
│   ├── ui/                   Qt pages, widgets, plots, canvases and presentation
│   ├── App.cpp / App.h       composition root; wires services and pages
│   ├── main.cpp              Qt application entry point
│   └── CMakeLists.txt        library and executable targets
├── tests/
│   ├── screenshots/baseline/ runner-generated visual regression images
│   └── core, data, UI, interaction and repository-guard checks
├── tools/                    documentation, database and architecture utilities
├── .gitignore                generated files and local data exclusions
├── CMakeLists.txt            top-level project configuration
├── LICENSE                   project license
└── README.md                 overview, downloads and build instructions
```

This is a selected overview, not a complete `find` dump; detailed student and theory articles are grouped under their language/topic directories. `user_data.sqlite3` is **not** part of this tree: the application creates it in the operating-system user-data location. The diagram shows runtime/build dependencies; the layout shows where contributors find code, tests and documentation.

## 1. Product shape

**Target users.** Second-year physics undergraduates in a lab course (the `PHY104` prefix
is the course code) and the demonstrators who set the lab up. The student is expected to
have the apparatus in front of them: the app predicts what they should see, and its
"measurement uncertainties" inputs feed the error analysis the student writes up.

**Design principles** (derived from what the code actually does, not aspirational):

1. **One screen answers one experiment.** Every experiment page is controls → diagram →
   chart → results, in that order, all three columns visible at once. No wizards, no
   navigation between steps.
2. **The guard is part of the answer.** Out-of-range input does not blank the screen. The
   page keeps the last valid diagram, chart and results, and shows a card saying what is
   wrong and what to do (`Report::paused`, `NoticeCard`). A student mid-lab must never
   lose the previous correct picture because they typed a stray digit.
3. **Numbers are the product.** Every result is accompanied by the formula it came from
   (`LcdRegister.lines` carry the derivation, not just the value) and by a 1σ statement
   when the user supplied uncertainties. A bare number would be untrustworthy in a lab
   report.
4. **The visual language is a fixed palette, shipped.** Sixteen standard themes live in
   the bundled catalog. The app adapts each palette for contrast rather than inventing colours —
   see `Theme::errorText` / `canvasText` / `canvasTick` / `pageDim` in `ThemeManager.h`.
5. **Arabic and English are both first-class.** Not a translation layer bolted on: the
   layout mirrors, formulas stay LTR, and the translation table is content, not code.

**Core learning workflow** (the one the code is shaped around):

```
choose experiment → enter measured values → read predicted result + formula
      ↑                                              ↓
  adjust and compare  ←── diagram and chart update ──┘
      ↓
enter 1σ uncertainties → read propagated uncertainty → Send to Notes / Export
```

The `Send to Notes` and `Export` endpoints are why reports are data structures
(`Report`) rather than painted text: the same object is shown in the results column,
written to a workbook, and pasted into the notes workspace.

The optional documentation site is separate from the desktop application. Jekyll builds the
landing page and bilingual Markdown guides from `docs/`; its language switcher and stylesheet
are static assets, while equation rendering loads MathJax from a CDN.

**Visual direction.** Dense instrument panel, not a marketing page: monospace numerics,
LCD-style registers, amber as the primary accent, a dark canvas behind every diagram.
`docs/screenshots/` holds a small set of representative captures; it is not a complete or
release-current screen inventory. Screenshot refresh and visual review remain open in §9 of
`docs/PROJECT_TODO.md`.

## 2. Layers


```
                    ┌─────────────────────────────────────────────┐
                    │  src/ui          25,946 lines   73 sources │
                    │                                  + 35 .ui   │
                    │  widgets, canvases, charts, pages, App.cpp  │
                    │  Qt6 Widgets · Svg · PrintSupport           │
                    │  Qt6::Multimedia (SoundManager)             │
                    └───────────────┬─────────────────────────────┘
                                    │ includes interface headers only
                    ┌───────────────▼─────────────────────────────┐
                    │  src/data          2,279 lines   13 sources │
                    │  SQLite stores behind interfaces:           │
                    │  IPreferences · IThemeCatalog · IUserDataBackup
                    │  Qt6::Core · Qt6::Sql                       │
                    └───────────────┬─────────────────────────────┘
                                    │ content rows only
                    ┌───────────────▼─────────────────────────────┐
                    │  src/core        10,643 lines   51 sources │
                    │  physics models, reports, formatting        │
                    │  zero Qt · zero I/O · zero threads          │
                    └─────────────────────────────────────────────┘
```

The build targets mirror this exactly: `phy104_core` ← `phy104_data` ← `phy104_ui` ←
`PHY104OpticalAssistant`. Only `phy104_ui` needs `PHY104_BUILD_GUI`.

### What is genuinely enforced

Verified by measurement, not by reading intent:

| Boundary | Enforced by | Status |
|---|---|---|
| `src/core` uses no Qt | `PHY104_BUILD_GUI=OFF` builds and runs `core_tests` + `physics_tests`; `layering_tests` also greps for it | **Enforced** (twice) |
| `src/core` does not depend on UI or data | `layering_tests` fails on `#include "data/…"` or `"ui/…"` under `src/core/` | **Enforced by `layering_tests`** |
| `src/ui` does not name a SQL type | `layering_tests` fails on any `QSql*` type or `sqlite3_*(` call under `src/ui/` | **Enforced by `layering_tests`** |
| `src/data` does not reach into `src/ui` | `layering_tests` fails on any `#include` under `src/data/` whose path names a `ui/` directory (`ui/X.h`, `../ui/X.h`, `data/../ui/X.h`) and on any widget type (`QWidget`, `QDialog`, `QMainWindow`, `QPushButton`, `QComboBox`, `QLabel`) in its code | **Enforced by `layering_tests`** |
| `src/ui` cannot *link* SQL | **No** — `phy104_ui` inherits `Qt6::Sql` because `phy104_data` links it `PUBLIC` | **Not enforced by the linker**; the source guard above is what holds the line |
| `src/data` public headers hold no SQL types | **No** — `SqliteContent.h` and `SqliteUserStore.h` include `<QSqlDatabase>` and return it | **Not enforced** (see finding A, proposal A3) |
| Domain logic testable without a GUI | `core_tests`/`physics_tests`/`layering_tests` need no `QApplication`; `ui_tests`/`interaction_tests` do (offscreen) | **Enforced** by the test targets |
| Doc citations resolve | `citation_tests` checks paths, line ranges and named symbols; `commit_citation_tests` resolves backticked commit IDs against reachable full history, with the Linux Qt 6 job using `fetch-depth: 0` | **Enforced by the citation tests** |

The guard test is `tests/test_layering.cpp` (`layering_tests`). It reads the tracked sources
rather than relying on link errors: a link failure reports a mangled symbol, while the test
reports `src/ui/AppContext.cpp:1`. It deliberately does **not** flag the string
`"user_data.sqlite3"`, which the UI uses as a file name in a save dialog.

The metadata reader is `tools/read_sqlite_meta.lua` (`sqlite_meta_reader_tests`). CMake needs three values out of `data/content.sqlite3` before it can build anything, and uses the `sqlite3` CLI when it exists. Where it does not - the Windows CI runner is one - the reader computes them from the file format instead, so the toolchain has no Python in it. It is a deliberately small reader: the b-tree walk and the record format, and nothing else. It refuses a database with an unexpected header, a schema format outside 1-4, a non-UTF-8 encoding, a page outside the file, or an overflow chain that points nowhere, because a wrong answer here is a release stamped with the wrong version. `data_tests` checks the same rows through Qt's SQL driver in the builds that have Qt; the Lua test checks the reader in every build, including the Qt-free one.

The citation guard is `tools/verify_doc_citations.lua` (`citation_tests`). It exists because a
stale `path:line` is worse than no citation: it reads as verified. The repository has shipped
that failure twice — the project to-do cited `ThickLensInput` three lines off and `MichelsonInput`
one line off, both after unrelated edits above the struct moved them. The check is mechanical and
deliberately narrow: it proves the line is there and names the symbol, not that the sentence about
it is true. A file the prose says was deleted is exempt, because that is a statement about history
rather than a broken reference, and that exemption is judged on the prose alone - the citation
itself is removed before the history words are looked for, so a file named `Gone.cpp` cannot
excuse its own absence. An ordered enumeration is checked one symbol per line in reading order:
for example, the guard checks `GratingInput`, `SingleSlitInput` and `PolarizationInput`
(`src/core/WaveExperiments.h:134, 142, 166`) against their three respective declarations. Commas,
`and`, `or` and `&` join a group; several symbols may share one cited line, while one symbol may
cite extra context lines whose ranges are checked without inventing extra symbol claims. Any
other symbol/line count mismatch or malformed list is an error, not a partial check. Qualified
C++ names such as `Namespace::symbol` are recognized too. The guard is skipped when configure
finds no Lua, so a machine without one still builds and tests rather than failing for a
documentation check.

`commit_citation_tests` adds the history half with `--commits`. A single-backticked bare 7-40
character lowercase hex string is a commit citation; other hex literals carry a qualifier such as
`actions/cache@<sha>` or `sha256 <hex>`, and a fictional example uses a form such as
`invalid:deadbee`. The guard checks `git rev-parse --is-shallow-repository` before reading
`git rev-list --all`: a shallow checkout reports CTest's explicit skip code 77 rather than calling
an unfetched commit nonexistent. The Linux Qt 6 job fetches full history and runs the same check
before compiling, so its green run rejects an unknown or ambiguous ID. Reachability is all
this proves; a reviewer still has to inspect whether the commit supports the sentence that cites it.
`citation_guard_tests` covers ordered groups, shared and context lines, mismatched and malformed
lists, inherited targets, qualified C++ names, the commit grammar, ambiguous and unknown prefixes,
and malformed git or shallow responses on Lua 5.1 through 5.4.

## 3. Findings

Ordered by cost of leaving them alone. Each has a matching section in
`docs/ARCHITECTURE_PLAN.md`.

### A. Database isolation is convention, not enforcement

A tempting but incorrect boundary assumption is that `phy104_ui` cannot use SQL because it
does not link `Qt6::Sql` directly; it inherits that dependency through `phy104_data`, so a
stray `#include <QSqlQuery>` in the UI would compile and link.

**This boundary is not enforced.** Because `phy104_data` links `Qt6::Sql` as `PUBLIC`,
the include path and the linker line both reach `phy104_ui`. A UI file that included
`<QSqlQuery>` would compile *and* link. Two public `data/` headers make it worse by
exposing the database handle directly:

```
src/data/SqliteContent.h:12     #include <QSqlDatabase>
src/data/SqliteContent.h:40     QSqlDatabase handle() const { return m_database; }
src/data/SqliteUserStore.h:6    #include <QSqlDatabase>
```

`handle()` has exactly one caller (`App.cpp:48`, passing it to `registerBundledContent`), so
the exposure is small — but it is the one seam through which a raw database could reach the
UI, and nothing checks that it does not. The isolation holds because no one has violated it
yet, not because the build prevents it.

What *is* true: no file under `src/ui/` names a SQL type or executes a statement, and
`src/ui` does not link `Qt6::Sql` in its own `target_link_libraries`. The `.sqlite3`
strings in the UI are file names shown to the user (a backup name, a save-dialog filter),
not database access.

### B. Two experiment-page construction styles

The pages share an inheritance chain, not two unrelated roots: `ExperimentPage` forwards to
`ExperimentBase`, and `ModelPage` derives from `ExperimentPage`. Family A instantiates
`ExperimentPage` directly and assembles its page-specific columns; family B derives from
`ModelPage`, which supplies a model-oriented column builder and field helpers.

| | Direct `ExperimentPage` pages (family A) | `ModelPage` pages (family B) |
|---|---|---|
| Pages | Refraction, Lenses, Prisms, Wave, Thick Lens (`ThickLensPage.cpp`) | Newton, Michelson, Thin-Film, Grating, Single-Slit, Polarization (Malus), Brewster |
| Column layout | page constructors assemble the page-specific columns | `build()` supplies the common three-column arrangement |
| Field placement | page-specific fields use the shared controls shell | `addField()`/`addCombo()` place controls in the same shared shell |
| Action footer | constructors pass the shared footer to `buildButtons()` | `build()` wires the shared footer to `buildButtons()` |
| σ fields | page-specific fields; shared foldout helper | `makeField()` plus the shared foldout helper |

`ExperimentBase` owns the genuinely common behavior (`bind`, `readFields`, `captureValid`,
`applyIssues`, `showRegisters`, `buildButtons`, and `saveState`/`restoreState`). The layout
approach differs, but all 12 pages use `createExperimentControls()` and the shared scroll-area /
action-footer form. `ModelPage` additionally centralizes the model-page column, diagram, chart,
and results setup; it does not replace the compatibility layer `ExperimentPage`.

Measured by constructor length — each page's own constructor from its opening brace to the
matching close, counting non-blank, non-comment lines. `ThickLensPage` is the fifth family-A
page but lives in its own source file; all seven family-B constructors are in
`ModelExperimentPages.cpp`. `tools/architecture_metrics.lua` lists each constructor count and the family totals.

| | Pages | Total | Per page |
|---|---|---|---|
| Family A (`ExperimentPages.cpp` + `ThickLensPage.cpp`) | 5 | 995 | **199.0** |
| Family B (`ModelExperimentPages.cpp`) | 7 | 738 | **105.4** |

These are constructor-body source lines: blank and comment-only lines are excluded, and each
count runs from the opening brace through its matching close. On this measure, a family-B page
averages **0.53×** the family-A constructor length. The measurement excludes the shared base classes and
is not a measure of total page complexity. `presetButton()`, `helpButton()`, and the uncertainty
foldout are shared helpers; the page constructors still own their distinct physics controls,
callbacks, and interactions.

### C. Duplicated page boilerplate — what happened to it

This section used to be a work list. It is now history, and it is kept because the shape of
the problem is still instructive.

| Pattern | Was | Now |
|---|---|---|
| Help `?` button chrome | repeated styling in page constructors | **one** `helpButton()` in `Components.cpp`, used at 13 call sites across the 12 pages; the only remaining literal `setMinimumSize(24, 24)` is inside it |
| Preset button chrome (`setObjectName`/tooltip/cursor/minimum size/size policy) | folded into each of 11 `makePreset` lambdas | **one** `presetButton()`, called 12 times (4 in `ExperimentPages.cpp`, 7 in `ModelExperimentPages.cpp`, 1 in `ThickLensPage.cpp`) |
| Experiment controls scroll and action footer | repeated setup in experiment page constructors | `createExperimentControls()` builds the shared fields scroll area and pinned action footer in code (no `.ui` file); the footer (`ExperimentBase::buildButtons`) keeps a primary row, a wrapping secondary row (`WrappingRowLayout`) so labels never clip in narrow columns or Arabic, the restore row and the hint — used by all 12 experiment pages |
| Diagram-options group | shared (`diagramOptions`) | unchanged |
| Foldout | shared (`foldout`) | unchanged |

The 10 current `makePreset` lambdas capture distinct experiment-specific argument lists —

```
(label, n1Val, n2Val, thetaVal, tir)             refraction
(label, apex, incidence, material, surround)     prisms
(label, lambda, d, L, slitWidth)                 wave
(label, typeIdx, n, n0, r1, r2, t, D, do_)       thick lens
```

— and wire those values into different page widgets. The common button styling and experiment
control shell are shared already; the remaining callbacks encode page-specific behavior rather
than repeated boilerplate. The two base-page families remain a separate design question in finding B.

The one sizing literal in `helpButton()` is intentionally retained from the original call sites:
changing it to `ThemeManager::scaled(24)` would alter its size at 125% and 150% scale. Review that
visual adjustment separately rather than bundling it into the behavior-preserving extraction; the
helper comment records the same reason.

### D. Large UI translation units

| File | Lines |
|---|---|
| `OpticsCanvases.cpp` | 4,433 |
| `ExperimentPages.cpp` | 1,825 |
| `ModelExperimentPages.cpp` | 1,667 |
| `Components.cpp` | 1,211 |

(`ExperimentPages.cpp` and `ModelExperimentPages.cpp` shrank when `presetButton()` and
`helpButton()` were factored out; `Components.cpp` grew by the same helpers.)

`OpticsCanvases.cpp` holds ten unrelated canvases (refraction, TIR, lens, mirror, prism,
Newton, Michelson, polarization, single-slit, thin-film). It is one file because it was
one file, not because the contents belong together.

### E. `solveFor`-style behaviour is spread across UI and core

Michelson's `solveFor` (λ / N / d) and the thin-film/Lenses tab switches change which
register is *the* answer. In some pages that choice is made in `compute()` in the UI layer,
in others in the core report. There is no single place that decides "which number is the
headline", so a new page has to rediscover the convention.

## 4. Boundaries that are working

Worth recording so a later refactor does not break them:

- **`src/core` is pure.** No Qt, no I/O, no `std::thread`, no globals with mutable state
  that matter across calls. This is why `core_tests` and `physics_tests` run in ~1 s and
  are the fastest feedback loop in the project.
- **Reports are data.** `Report` and `DataSeries` are plain structs, so the same object
  feeds the results column, the workbook exporter and the notes workspace. No painting
  logic is entangled with the physics.
- **Field identity is centralised.** `FieldIds.h` gives every bound input one stable string
  shared by validation (core) and binding (UI). The interaction tests rely on this to find
  widgets by id, and `tests/experiment_state_keys.txt` audits it.
- **Theme adaptation is derived, not authored.** Palettes ship as published; the contrast
  fixes are computed in `loadThemeData()` so a palette author's colours are never edited.
- **Packaging recipes live in `packaging/`, not in the build logic.** The Arch PKGBUILD, Flatpak
  manifest, Nix flake and Windows installer are read by their own tools; the one recipe the CMake
  project includes is `packaging/debian/CPack.cmake`, on Linux GUI builds only, so `cpack -G DEB`
  produces the Debian package from the same install rules.

## Appendix: measuring the claims

The layer and page-constructor counts are reproduced by `lua tools/architecture_metrics.lua`.
Run the commands below from the repository root after changing a measured source; if a number
no longer matches the prose, update the prose from the measured result.

```bash
# ---- tracked C++ source counts and page-constructor lengths ----
# Counts use Git-tracked file names with current working-tree contents; this helper needs Lua 5.1+ and Git.
lua tools/architecture_metrics.lua
# expect core 10643 / 51, data 2279 / 13, ui 25946 / 73 + 35 .ui
# expect family A 5 / 995 / 199.0 average; family B 7 / 738 / 105.4 average

# ---- large UI translation units ----
wc -l src/ui/OpticsCanvases.cpp src/ui/ExperimentPages.cpp \
  src/ui/ModelExperimentPages.cpp src/ui/Components.cpp
# expect 4433, 1825, 1667, 1211 respectively

# ---- boundaries ----
grep -rn "#include <Q" src/core/ | wc -l                        # expect 0
grep -rn '#include "data/\|#include "ui/' src/core/ | wc -l     # expect 0
# SQL types or calls, not filenames: the UI legitimately says "user_data.sqlite3" in a string
grep -rnE "QSql(Database|Query|Error)|sqlite3_(open|exec|prepare)" src/ui/ | wc -l   # expect 0

# ---- the de-duplication in section C, as it stands now ----
grep -c 'QToolButton\* helpButton' src/ui/Components.cpp          # expect 1: the shared helper
# Call sites, not the definition: subtract the one line that declares the helper.
grep -rc 'presetButton(' src/ui/*.cpp | awk -F: '{s+=$2} END {print s-1}'   # expect 12
grep -rn 'makePanelBodyScrollable' src/ | wc -l                   # expect 0: replaced by makePanelScrollable
grep -rh 'auto makePreset = \[&\](' src/ui/*.cpp | sed 's/.*\[&\](//' | sort -u | wc -l   # expect 10 distinct signatures
```
