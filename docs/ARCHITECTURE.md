# Architecture

What the application is made of, where the seams are, and which of those seams the build
actually enforces. Written for item 7 of `PROJECT_TODO.md`; it maps the code as it exists,
not as it should be.

The layer counts below were re-measured from tracked C++ sources in this checkout, using
working-tree contents (including local edits); the page-family constructor counts were also
recomputed from the current page implementations. These are source-map snapshots, not full-application or release verification. The current GUI-disabled core build passed, and all four locally configured CTest checks passed. Qt 6 development components are unavailable here, so data/UI/interaction targets remain unbuilt locally. The last Qt run, workflow run 50865799112 on `d131e4a`, failed UI/interaction checks and screenshot comparison; it predates the current worktree and does not validate it. Run Qt CI on the exact updated PR revision. Re-run the commands in [Appendix: measuring the claims](#appendix-measuring-the-claims) before relying on a number — they drift.

## Project map and repository tree

The diagram gives the runtime/build picture first: the desktop entry point starts the application composition root, the Qt UI calls the plain C++ physics layer and the SQLite adapters, and the data layer implements interfaces declared by core. The bundled course database and per-user database are separate on purpose. `src/App.cpp` is compiled into `phy104_ui`; it wires the services and pages rather than being a fourth library.

![System architecture and repository map for PHY104 Optical Assistant](architecture-project-map.svg)

### Repository tree

```text
Physics_Optical_Assistant/
├── .github/                  CI workflows and repository automation
├── assets/                   icons, fonts, experiment diagrams, styles, Qt resources
├── data/
│   └── content.sqlite3       bundled, validated course content (read-only at runtime)
├── docs/
│   ├── ar/                   Arabic student experiment guides
│   ├── en/                   English student experiment guides
│   ├── developer-guide/      source, algorithms, validation and tests
│   ├── physics-guide/        theory companion, one article per experiment
│   ├── site/                 static documentation-site styles and scripts
│   ├── releases/             release notes
│   ├── Contributing.md       contributor and review expectations
│   └── ARCHITECTURE.md       project map and architecture findings
├── packaging/                Arch, Debian, Flatpak, Nix, Linux and Windows recipes
├── src/
│   ├── core/                 Qt-free physics, solvers, reports and value models
│   ├── data/                 SQLite repositories, settings and user stores
│   ├── ui/                   Qt pages, widgets, plots, canvases and presentation
│   ├── App.cpp / App.h       composition root; wires services and pages
│   ├── main.cpp              Qt application entry point
│   └── CMakeLists.txt        library and executable targets
├── tests/                    core, physics, data, UI, interaction and guard tests
├── tools/                    documentation, database and architecture utilities
├── CMakeLists.txt            top-level project configuration
├── LICENSE                   project license
└── README.md                 project overview and build instructions
```

`user_data.sqlite3` is **not** part of this tree: the application creates it in the operating-system user-data location. The diagram and tree describe different concerns: the diagram shows how the app runs and depends on libraries; the tree shows where contributors find each implementation and its tests.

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
are static assets, while equation rendering loads MathJax from a CDN. Publishing prerequisites,
unverified build steps and review limitations are recorded in `docs/PUBLISHING.md`.

**Visual direction.** Dense instrument panel, not a marketing page: monospace numerics,
LCD-style registers, amber as the primary accent, a dark canvas behind every diagram.
`docs/screenshots/` holds a small set of representative captures; it is not a complete or
release-current screen inventory. Screenshot refresh and visual review remain open in §9 of
`docs/PROJECT_TODO.md`.

## 2. Layers


```
                    ┌─────────────────────────────────────────────┐
                    │  src/ui          19,813 lines   72 sources │
                    │                                  + 36 .ui   │
                    │  widgets, canvases, charts, pages, App.cpp  │
                    │  Qt6 Widgets · Svg · PrintSupport           │
                    │  Qt6::Multimedia (SoundManager)             │
                    └───────────────┬─────────────────────────────┘
                                    │ includes interface headers only
                    ┌───────────────▼─────────────────────────────┐
                    │  src/data         2,277 lines   13 sources  │
                    │  SQLite stores behind interfaces:           │
                    │  IPreferences · IThemeCatalog · IUserDataBackup
                    │  Qt6::Core · Qt6::Sql                       │
                    └───────────────┬─────────────────────────────┘
                                    │ content rows only
                    ┌───────────────▼─────────────────────────────┐
                    │  src/core         8,587 lines   47 sources  │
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
(`src/core/WaveExperiments.h:126, 135, 156`) against their three respective declarations. Commas,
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

The TODO entry for item 7 states that `phy104_ui` "no longer links `Qt6::Sql` directly —
it inherits it from `phy104_data`, so a stray `#include <QSqlQuery>` in the UI would fail
to link rather than quietly work."

**That last clause is not correct.** Because `phy104_data` links `Qt6::Sql` as `PUBLIC`,
the include path and the linker line both reach `phy104_ui`. A UI file that included
`<QSqlQuery>` would compile *and* link. Two public `data/` headers make it worse by
exposing the database handle directly:

```
src/data/SqliteContent.h:12     #include <QSqlDatabase>
src/data/SqliteContent.h:39     QSqlDatabase handle() const { return m_database; }
src/data/SqliteUserStore.h:6    #include <QSqlDatabase>
```

`handle()` has exactly one caller (`App.cpp:46`, passing it to `registerBundledContent`), so
the exposure is small — but it is the one seam through which a raw database could reach the
UI, and nothing checks that it does not. The isolation holds because no one has violated it
yet, not because the build prevents it.

What *is* true: no file under `src/ui/` names a SQL type or executes a statement, and
`src/ui` does not link `Qt6::Sql` in its own `target_link_libraries`. The `.sqlite3`
strings in the UI are file names shown to the user (a backup name, a save-dialog filter),
not database access.

### B. Two parallel experiment-page families

There are two base classes that do the same job:

| | `ExperimentPage` (family A) | `ModelPage` (family B) |
|---|---|---|
| Pages | Refraction, Lenses, Prisms, Wave, Thick Lens (`ThickLensPage.cpp`) | Newton, Michelson, Thin-Film, Grating, Single-Slit, Malus, Brewster |
| Column layout | each page repeats the setup | `build()` does it once |
| Controls placement | each page repeats it | `addField()`/`addCombo()` do it |
| Sticky action footer | one page (Wave) hand-rolls it | `build()` always provides it |
| σ fields | per page, hand-placed | `makeField()` + shared foldout |

Both derive from `ExperimentBase`, which is where the genuinely shared logic lives
(`bind`, `readFields`, `captureValid`, `applyIssues`, `showRegisters`, `buildButtons`,
`saveState`/`restoreState`). `ModelPage` is what `ExperimentPage` should have been.

Measured by constructor length — each page's own constructor from its opening brace to the
matching close, counting non-blank, non-comment lines. `ThickLensPage` is the fifth family-A
page but lives in its own source file; all seven family-B constructors are in
`ModelExperimentPages.cpp`. `tools/architecture_metrics.lua` lists each constructor count and the family totals.

| | Pages | Total | Per page |
|---|---|---|---|
| Family A (`ExperimentPages.cpp` + `ThickLensPage.cpp`) | 5 | 905 | **181.0** |
| Family B (`ModelExperimentPages.cpp`) | 7 | 725 | **103.6** |

These are constructor-body source lines: blank and comment-only lines are excluded, and each
count runs from the opening brace through its matching close. On this measure, a family-B page
averages **0.57×** the family-A constructor length. The measurement excludes the shared base classes and
is not a measure of total page complexity. `presetButton()` and `helpButton()` have been factored
out of both families; the two families still integrate shared behaviors separately, including
the uncertainty foldout, while only family B gets `build()`'s sticky footer for free (Wave
hand-rolls its own).

### C. Duplicated page boilerplate — what happened to it

This section used to be a work list. It is now history, and it is kept because the shape of
the problem is still instructive.

| Pattern | Was | Now |
|---|---|---|
| Help `?` button (`setText`/`setMinimumSize`/`setToolTip`/`setCursor`/`connect`) | 12 copies × 5 lines, byte-identical except the title | **one** `helpButton()` in `Components.cpp`; the only remaining literal `setMinimumSize(24, 24)` is inside it |
| Preset button chrome (`setObjectName`/tooltip/cursor/minimum size/size policy) | folded into each of 11 `makePreset` lambdas | **one** `presetButton()`, called 12 times (4 in `ExperimentPages.cpp`, 7 in `ModelExperimentPages.cpp`, 1 in `ThickLensPage.cpp`) |
| `makePanelBodyScrollable` | 2 files, byte-identical 12-line body | **one** `makePanelScrollable(panel, objectName)`; the old name no longer exists anywhere |
| Diagram-options group | shared (`diagramOptions`) | unchanged |
| Foldout | shared (`foldout`) | unchanged |

What remains is **not** duplication that a helper can absorb: the 11 `makePreset` lambdas
still exist, but each captures a different experiment's arguments —

```
(label, n1Val, n2Val, thetaVal, tir)             refraction
(label, apex, incidence, material, surround)     prisms
(label, lambda, d, L, slitWidth)                 wave
(label, typeIdx, n, n0, r1, r2, t, D, do_)       thick lens
```

— and each wires those into that page's own widgets. The chrome is shared; the eleven
different parameter lists are the pages' actual content. So the "roughly 300 lines that
could be one helper each" is down to the help button and the panel body (24 lines), both
done, and the preset remainder has no further helper to extract.

A note on the one literal that survived: `helpButton()` sets `setMinimumSize(24, 24)` rather
than `ThemeManager::scaled(24)`, which is the convention 44 other places follow. Changing it
is a visible difference at 125 % and 150 % scale, so it was left alone deliberately when the
helper landed — see the comment there.

### D. Large UI translation units

| File | Lines |
|---|---|
| `OpticsCanvases.cpp` | 1,666 |
| `ExperimentPages.cpp` | 1,127 |
| `ModelExperimentPages.cpp` | 1,188 |
| `Components.cpp` | 954 |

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
# expect core 8607 / 47, data 2277 / 13, ui 19813 / 72 + 36 .ui
# expect family A 5 / 662 / 132.4 average; family B 6 / 665 / 110.8 average

# ---- large UI translation units ----
wc -l src/ui/OpticsCanvases.cpp src/ui/ExperimentPages.cpp \
  src/ui/ModelExperimentPages.cpp src/ui/Components.cpp
# expect 2408, 1141, 1480, 1086 respectively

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
grep -rh 'auto makePreset = \[&\](' src/ui/*.cpp | sed 's/.*\[&\](//' | sort -u | wc -l   # expect 11 distinct signatures
```
