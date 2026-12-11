# Architecture

What the application is made of, where the seams are, and which of those seams the build
actually enforces. Written for item 7 of `PROJECT_TODO.md`; it maps the code as it exists,
not as it should be.

Measured on `b16d3f8` (2026-12-10). Re-measure the numbers below with the commands in
[Appendix: measuring the claims](#appendix-measuring-the-claims) before trusting them —
they drift.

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
4. **The visual language is a fixed palette, shipped.** Sixteen themes: the published
   palettes (Gruvbox, Nord, Catppuccin, Dracula, Tokyo Night, Solarized) and the two
   Neon Cyber dark palettes derived from user-supplied designs (cyan, magenta). The app
   adapts each palette for contrast rather than inventing colours — see
   `Theme::errorText` / `canvasText` / `canvasTick` / `pageDim` in `ThemeManager.h`.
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

**Visual direction.** Dense instrument panel, not a marketing page: monospace numerics,
LCD-style registers, amber as the primary accent, a dark canvas behind every diagram.
`docs/screenshots/` holds the current state of each screen.

## 2. Layers

```
                    ┌─────────────────────────────────────────────┐
                    │  src/ui          16,305 lines   85 files    │
                    │  widgets, canvases, charts, pages, App.cpp  │
                    │  Qt6 Widgets · Svg · PrintSupport           │
                    └───────────────┬─────────────────────────────┘
                                    │ includes interface headers only
                    ┌───────────────▼─────────────────────────────┐
                    │  src/data         2,277 lines   14 files    │
                    │  SQLite stores behind interfaces:           │
                    │  IPreferences · IThemeCatalog · IUserDataBackup
                    │  Qt6::Core · Qt6::Sql                       │
                    └───────────────┬─────────────────────────────┘
                                    │ content rows only
                    ┌───────────────▼─────────────────────────────┐
                    │  src/core         6,800 lines   49 files    │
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
| `src/core` does not depend on UI or data | `layering_tests` fails on `#include "data/…"` or `"ui/…"` under `src/core/` | **Enforced** since 2026-12-10 |
| `src/ui` does not name a SQL type | `layering_tests` fails on any `QSql*` type or `sqlite3_*(` call under `src/ui/` | **Enforced** since 2026-12-10 |
| `src/data` does not reach into `src/ui` | `layering_tests` fails on any `#include` under `src/data/` whose path names a `ui/` directory (`ui/X.h`, `../ui/X.h`, `data/../ui/X.h`) and on any widget type (`QWidget`, `QDialog`, `QMainWindow`, `QPushButton`, `QComboBox`, `QLabel`) in its code | **Enforced** since 2026-12-11 |
| `src/ui` cannot *link* SQL | **No** — `phy104_ui` inherits `Qt6::Sql` because `phy104_data` links it `PUBLIC` | **Not enforced by the linker**; the source guard above is what holds the line |
| `src/data` public headers hold no SQL types | **No** — `SqliteContent.h` and `SqliteUserStore.h` include `<QSqlDatabase>` and return it | **Not enforced** (see finding A, proposal A3) |
| Domain logic testable without a GUI | `core_tests`/`physics_tests`/`layering_tests` need no `QApplication`; `ui_tests`/`interaction_tests` do (offscreen) | **Enforced** by the test targets |

The guard test is `tests/test_layering.cpp` (`layering_tests`). It reads the tracked sources
rather than relying on link errors: a link failure reports a mangled symbol, while the test
reports `src/ui/AppContext.cpp:1`. It deliberately does **not** flag the string
`"user_data.sqlite3"`, which the UI uses as a file name in a save dialog.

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
| Pages | Refraction, Lenses, Prisms, Wave | Newton, Michelson, Thin-Film, Grating, Single-Slit, Polarization |
| Column layout | each page repeats the setup | `build()` does it once |
| Controls placement | each page repeats it | `addField()`/`addCombo()` do it |
| Sticky action footer | one page (Wave) hand-rolls it | `build()` always provides it |
| σ fields | per page, hand-placed | `makeField()` + shared foldout |

Both derive from `ExperimentBase`, which is where the genuinely shared logic lives
(`bind`, `readFields`, `captureValid`, `applyIssues`, `showRegisters`, `buildButtons`,
`saveState`/`restoreState`). `ModelPage` is what `ExperimentPage` should have been.

Measured by constructor length (the page's own body, excluding the shared base):

| | Pages | Total | Per page |
|---|---|---|---|
| Family A (`ExperimentPages.cpp`) | 4 | 1,233 | **308** |
| Family B (`ModelExperimentPages.cpp`, base excluded) | 6 | 920 | **153** |

A family-B page is **half the size** of a family-A page that does the same job. Every
cross-cutting feature has to be implemented twice — which is what happened with the
uncertainty foldout: the two families needed two different integrations for one control,
and only family B gets `build()`'s sticky footer for free (Wave hand-rolls its own).

### C. Duplicated page boilerplate, quantified

| Pattern | Copies | Lines each |
|---|---|---|
| `makePreset` lambda (preset button grid) | 11 | 18–24 (228 total) |
| Help `?` button (`setText`/`setMinimumSize`/`setToolTip`/`setCursor`/`connect`) | 11 | 5 |
| `makePanelBodyScrollable` | 2 files, byte-identical body | 12 |
| Diagram-options group | shared (`diagramOptions`) | — |
| Foldout | shared (`foldout`) | — |

Measured: 228 lines of preset-lambda duplication, 55 lines of help-button boilerplate,
24 lines of `makePanelBodyScrollable`, so roughly **300 lines** that could be one helper
each. The help button is the cheapest to remove — its five lines are byte-identical in all
eleven places except for the title string.

### D. Large UI translation units

| File | Lines |
|---|---|
| `OpticsCanvases.cpp` | 1,569 |
| `ExperimentPages.cpp` | 1,313 |
| `ModelExperimentPages.cpp` | 1,181 |
| `Components.cpp` | 776 |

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
- **Packaging is out of tree.** `packaging/` holds the Arch PKGBUILD, AppImage and Windows
  installer recipes; the CMake project knows nothing about them.

## Appendix: measuring the claims

```bash
# LOC per layer
for d in src/core src/data src/ui; do
  echo "$d: $(find $d -name '*.cpp' -o -name '*.h' | xargs cat | wc -l)"
done

# boundary checks
grep -rn "#include <Q" src/core/ | wc -l                        # expect 0
grep -rn '#include "data/\|#include "ui/' src/core/ | wc -l     # expect 0
# SQL types or calls, not filenames: the UI legitimately says "user_data.sqlite3" in a string
grep -rnE "QSql(Database|Query|Error)|sqlite3_(open|exec|prepare)" src/ui/ | wc -l   # expect 0

# duplication counts
grep -h "auto makePreset = \[&\]" src/ui/*.cpp | wc -l   # expect 11
grep -h "setMinimumSize(24, 24)" src/ui/*.cpp | wc -l    # expect 11
grep -rn "void makePanelBodyScrollable" src/ui/*.cpp     # expect 2
```
