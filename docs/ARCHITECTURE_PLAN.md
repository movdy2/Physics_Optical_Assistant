# Architecture plan

Incremental changes that follow from `docs/ARCHITECTURE.md`. One section per finding, in
the same order. Each proposal is sized to land as **one pull request** that can be
reviewed, reverted and tested on its own — no proposal requires the others to have landed
first.

This file preserves proposal-time rationale, measurements and verification notes; they are
historical snapshots, not a live code inventory. See `docs/ARCHITECTURE.md` for current
structure and counts. An unchecked acceptance criterion remains open even if later work makes
its original proposal less relevant.

The rule applied throughout: *a change is worth making when a later change gets cheaper
because of it.* Nothing here is a rewrite, and nothing here changes what the user sees
except where stated.

## A. Enforce the database boundary the build only implies

**Problem.** `docs/PROJECT_TODO.md` claims a stray `#include <QSqlQuery>` in the UI "would
fail to link". It would not: `phy104_data` links `Qt6::Sql` as `PUBLIC`, so both the
include path and the linker line reach `phy104_ui`. The isolation holds because nobody has
broken it, not because the build prevents it. Two public headers also hand out the raw
`QSqlDatabase` (`SqliteContent.h:40`, `SqliteUserStore.h`).

**Proposal, in three steps that each ship alone.**

1. **Add a source-level guard test** (`tests/test_layering.cpp`, registered as
   `layering_tests`; it needs no Qt, so it runs in the GUI-off job). **Implemented.** It reads the tracked sources and fails when:
   - any file under `src/ui/` matches `QSql(Database|Query|Error)` or `sqlite3_(open|exec)`;
   - any file under `src/core/` includes a Qt header;
   - any file under `src/core/` includes from `data/` or `ui/`.

   This is the part that actually enforces item 7's claim, and it costs about 60 lines.
   A test is better than a link trick here because it names the offending file instead of
   producing an undefined-symbol error three minutes into a build.

2. **Correct the TODO entry.** The sentence about linking is wrong; replace it with what
   the guard test does. Leaving a false claim in the tracker is how the boundary quietly
   rots. `docs/ARCHITECTURE.md` already states the accurate version.

3. **Hide `QSqlDatabase` from the public headers.** `handle()` has a single caller
   (`App.cpp:47`, feeding `registerBundledContent`), so this is smaller than it looks:
   replace it with a method that takes the callback, or have `SqliteContentDatabase`
   perform the registration itself. `SqliteUserStore.h`'s member is already private; only
   the header's `<QSqlDatabase>` include needs to go. Land it separately because it
   touches the startup path.

**Acceptance criteria.**

- [x] The guard test fails when I add `#include <QSqlQuery>` to a scratch UI file, and
      passes when I remove it. *Verified by injecting the include into
      `src/ui/AppContext.cpp` and into `src/core/NumberFormat.cpp` (`<QString>`) and
      `src/core/Spectrum.cpp` (`"data/Preferences.h"`); each was caught and each was
      cleared on restore.*
- [x] The guard test names the offending file and line in its failure message.
      *`FAIL: ./src/ui/AppContext.cpp:1  the UI names a SQL type or call; …`*
- [x] `PHY104_BUILD_GUI=OFF` still builds and runs the test (no Qt needed).
- [x] Step 2: the TODO entry no longer claims a link failure that does not happen.
- [ ] Step 3: no public header under `src/data/` names a `QSql*` type. *Still open —
      `SqliteContent.h` returns `QSqlDatabase` from `handle()`.*

## B. Consolidate experiment-page construction

`ModelPage` already derives from `ExperimentPage`; there are not two parallel page
families. The remaining opportunity is to move the hand-built Wave, Refraction,
Prisms and Lenses pages onto `ModelPage::build()`. This is not a mechanical
refactor: the builder changes panel titles and contents, button placement, notices,
and chart/report handling. The four pages also implement `apply()` differently
from `ModelPage`.

Treat this as a UI consolidation, not a behavior-preserving code move. If pursued,
port one page at a time in the order **Wave → Refraction → Prisms → Lenses**, with
the visible changes and test updates agreed for each page.

**Acceptance criteria.**

- Preserve persisted experiment-state keys, or explicitly version changed keys and
  provide a migration; keep `tests/experiment_state_keys.txt` aligned.
- Preserve the underlying scientific calculations, validation, and paused/error
  behavior; add regression coverage for any intentionally changed behavior.
- Update screenshot baselines only for reviewed, intentional visual changes.
- Update interaction tests for intentional UI changes without dropping coverage of
  the affected workflows.
- Record each page constructor's before/after size and confirm the shared builder
  removes meaningful duplication.

The safe helper extraction was completed separately: `makePanelScrollable` replaced
the duplicated `makePanelBodyScrollable` implementation in `93c3c08`.

## C. Extract the duplicated page boilerplate

**Problem (as measured).** 11 copies of a preset-button grid lambda (228 lines), 11 copies
of a help button (55 lines), 2 copies of `makePanelBodyScrollable` (18 lines of code).

All three parts are done: help button `e7beb05`, `makePanelScrollable` `93c3c08`, preset
grid `fd02aa5`.

**What the preset grid actually saved, and why it is less than 228.** The plan counted the
whole `makePreset` lambda. Only the chrome was common — `new QPushButton`, object name,
cursor, tooltip, height, size policy, grid placement. The `connect()` body differs on every
page and had to stay, and so did the grid setup. Measured saving: **31 lines**, plus one
declaration instead of eleven. The 228 figure was the size of the duplicated code, not the
size of what could be removed.

**The near-miss worth remembering.** A first pass concluded that two ExperimentPage sites
set no vertical size policy and passed `Qt::Fixed` for them. They actually set
`Qt::Preferred`, and the check that caught it was re-reading the policy out of `HEAD` per
site rather than trusting a scan window that stopped at the inner `};` of the `connect()`
lambda. Any property that a refactor claims to preserve should be re-read from the old file
per site, not inferred from a sample.

**Landed helpers.** The original proposal sketched a `presetGrid()` API, but the implementation
kept each page's callback/grid logic and extracted only the repeated button chrome into
`presetButton()`. `helpButton()` returns the help control so pages retain their existing placement;
`makePanelScrollable()` replaces the byte-identical panel-body setup. These helpers live beside
`foldout()` and `diagramOptions()` in `Components.cpp`.

The help button is returned rather than attached inside the helper: the pages have different
panel layouts, including the Thick Lens help bar, so owning placement there would add a special
case. Callers keep their own attachment line while the shared helper owns only repeated styling.

`makePanelBodyScrollable` moved to `Components.cpp` as `makePanelScrollable`, and both
existing copies are deleted — done in `93c3c08`, ahead of the rest of C because it is the
only part of C that changes no widget.

**Original sequencing note (superseded):** the help-button extraction was chosen first because
its repeated chrome was identical; the preset-button extraction followed after the distinct
page callbacks had been kept in place. Both changes are now recorded as complete below.

**Acceptance criteria.**

Preset grid (`fd02aa5`):

- [x] Presets still set every field they set today — the per-preset `connect()` bodies were
      not touched at all; only the button chrome moved. All 38 captions and all 15/19/4
      invocations are unchanged, and each call site's height, vertical policy, tooltip and
      minimum width are byte-identical to `5993b23`.
- [x] No widget property changed: the `presetBtn` object name the interaction tests look up
      is set in one place now.
- [x] The twelfth preset button — Michelson's "Laser · 632.8 nm · 5 fringes", which spans both
      grid columns and so was not in the eleven — converted too (`a35d8fb`). It never had a
      pointing-hand cursor, so `presetButton()` takes `handCursor` and that call passes false.

Help button (`e7beb05`):

- [x] The `?` button still appears in each page's diagram header, with the same tooltip.
      All eleven tooltips and all eleven title/body pairs verified byte-identical to `dcf74fc`.
- [x] No `setMinimumSize(24, 24)` remains in the page files — one use left, inside
      `helpButton()` itself.
- [x] Screenshot baseline unchanged after the help-button change. Confirmed by
      `Linux · Qt 6 · ctest` on PR #204, which compares against the committed baselines.

Still open, for the preset grid:

- [ ] Presets still set every field they set today — verified by clicking each preset in
      `interaction_tests` and comparing the result register, not just the field values.

## D. Split `OpticsCanvases.cpp`

**Problem at proposal time.** The file then held 1,569 lines across ten unrelated canvases; see `docs/ARCHITECTURE.md` for its current measured size.

**Proposal.** One file per canvas under `src/ui/canvases/`, keeping the shared helpers
(`monoFont`, `text`, `mathText`, `ray`, `head`, `unit`, `onCanvas`) in a
`CanvasPrimitives.{h,cpp}`. This is a pure move: no logic changes, no rename of classes.

Land it as **one PR with no behavioural change**, verified by an unchanged screenshot
baseline and an unchanged test suite. Do it only when a change is actually needed in one
of those canvases — a split with no driver is churn.

**Acceptance criteria.**

- [ ] Every canvas's screenshot is unchanged.
- [ ] `git diff` shows moves only: no renamed public classes, no changed signatures.
- [ ] `OpticsCanvases.cpp` no longer exists; no file under `src/ui/canvases/` exceeds
      ~400 lines.

## E. Name the headline decision in the core, not the page

**Problem.** Which register is *the* answer (λ vs N vs d in Michelson; which condition in
Thin-Film) is decided in the page's `compute()` on some pages and in the core report on
others. A new page has to rediscover the convention.

**Proposal.** Write the convention down and pin it with a test, because the code already
follows it: no `compute()` override in `src/ui/` assigns `report.headline` (verified —
the only `headline` references in the UI are reads, in `DashboardPage` and `ReportPage`).
The core report function owns the answer; a page may relabel charts and canvases only.

So this reduces to (a) a comment on `Report::headline` saying it is the core's to set,
and (b) a test that every experiment's report has a non-empty headline for a known-good
input **and** for a paused input, so a future page cannot ship without one.

**Acceptance criteria** — all done in `330e406`:

- [x] `Report::headline` carries a comment naming the owner.
- [x] A test covers every entry in the experiment list, valid and paused:
      `test_physics`' "headline owned by the core" checks all 12 experiment-page modes,
      including Malus and Brewster through their shared polarization model.
      Verified by sabotage — clearing `grating`'s headline fails both the valid and the
      paused case.
- [x] No `compute()` override in `src/ui/` assigns to `report.headline`. This became a
      real guard in `test_layering` rather than a one-off audit, so a future page cannot
      start writing it. Verified by injection; it reports file and line, ignores comments,
      and exempts the `ReportSection` DTO that legitimately copies a snapshot's headline.

**Note on the claim above.** "No `compute()` override assigns `report.headline`" was
verified as stated, but the stronger statement is what the guard now enforces: *no page at
all* writes it. The two apparent writes in `src/ui` are a local `QString` in DashboardPage
and `section.headline =` on a `ReportSection` in ReportPage, neither of which touches
`Report`.

## Suggested order

Do them in this order; each line is one PR unless noted.

| # | Change | Why first | Status |
|---|---|---|---|
| 1 | A1 guard test + A2 TODO correction | Cheapest, and it makes the tracker honest | done, `6194d50` |
| 2 | C (help button only) | Provably safe; shrinks the files B will touch | done, `e7beb05` (PR #204) |
| 2b | C (`makePanelScrollable`) | Byte-identical duplication; no widget moves | done, `93c3c08` |
| 3 | B per page, Wave first | The largest structural win; the criteria catch regressions | **blocked — needs a decision, see B above** |
| 4 | C (preset grid) | Independent of B; every page keeps its own preset behaviour | done, `fd02aa5` |
| 5 | E | Small, and it locks in the convention before new pages are written | done, `330e406` |
| 6 | A3 opaque handle | Widest blast radius; do when touching `App.cpp` anyway | |
| 7 | D | Only when a canvas needs a real change | |

The old row 3 said B's criteria would catch regressions. They will — they just cannot
also pass, because B changes four screens. Decide whether that is acceptable before
starting.

C is now complete, so the preset grid no longer blocks B: what B rewrites in those four
constructors is the layout and the results panel, not the preset buttons, which are already
one call each.

## Explicitly not proposed

- **A plugin system for experiments.** Six pages share one base after B; a registry would
  add indirection with no second consumer.
- **Splitting `src/core` further.** At the proposal snapshot, the Qt-free core's size was not
  causing a reported defect. Re-measure current totals in `docs/ARCHITECTURE.md` before using
  historical line counts to justify a split.
- **Moving the theme system out of the UI.** It is a UI concern and its palette data is
  already content, not code.
- **A general-purpose undo stack / state manager.** `ExperimentBase::saveState` covers the
  requirement with far less machinery.
