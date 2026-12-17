# Architecture plan

Incremental changes that follow from `docs/ARCHITECTURE.md`. One section per finding, in
the same order. Each proposal is sized to land as **one pull request** that can be
reviewed, reverted and tested on its own — no proposal requires the others to have landed
first.

The rule applied throughout: *a change is worth making when a later change gets cheaper
because of it.* Nothing here is a rewrite, and nothing here changes what the user sees
except where stated.

## A. Enforce the database boundary the build only implies

**Problem.** `docs/PROJECT_TODO.md` claims a stray `#include <QSqlQuery>` in the UI "would
fail to link". It would not: `phy104_data` links `Qt6::Sql` as `PUBLIC`, so both the
include path and the linker line reach `phy104_ui`. The isolation holds because nobody has
broken it, not because the build prevents it. Two public headers also hand out the raw
`QSqlDatabase` (`SqliteContent.h:39`, `SqliteUserStore.h`).

**Proposal, in three steps that each ship alone.**

1. **Add a source-level guard test** (`tests/test_layering.cpp`, registered as
   `layering_tests`; it needs no Qt, so it runs in the GUI-off job). **Implemented
   2026-12-10.** It reads the tracked sources and fails when:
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
   (`App.cpp:46`, feeding `registerBundledContent`), so this is smaller than it looks:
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

## B. Collapse the two experiment-page families

**Problem.** `ExperimentPage` (4 pages) and `ModelPage` (6 pages) do the same job. A
family-B page is half the size of a family-A page for equivalent work, and every
cross-cutting feature lands twice.

**Proposal.** Make `ModelPage` the only base, renamed to `ExperimentPage`, and port the
four family-A pages one at a time. Do **not** do all four in one PR — each page is an
independent, verifiable change, and the interaction tests plus the screenshot baseline
catch a bad port.

Per page the port is mechanical:

- replace the hand-built `Panel`/`addThreeColumns`/`makePanelBodyScrollable` block with
  `build(...)`;
- replace hand-placed `UnitField`s with `addField()`/`makeField()`;
- replace the local `makePreset` lambda with a shared helper (see C);
- keep the page's `compute()` and `updateCanvas()` — these are the parts that genuinely
  differ, and they do not change.

Order the ports **Wave → Refraction → Prisms → Lenses**. Wave is smallest and already
hand-rolls the footer that `build()` provides, so it validates the seam with the least
noise. Lenses is largest and has the most mode-specific behaviour.

**Acceptance criteria** (checked per page, not per batch):

- [ ] `tests/experiment_state_keys.txt` is unchanged by the port. A port that renames a
      persisted key has changed behaviour for existing users and must bump `stateVersion`
      instead — see `ExperimentBase::saveState`.
- [ ] The page's screenshot in `tests/screenshots/baseline/` is unchanged. This is the
      strongest available evidence that the visible result did not move.
- [ ] The existing interaction tests for that page pass unmodified. If a test has to be
      edited to accommodate the port, the port changed behaviour.
- [ ] The page's constructor shrinks; record the before/after in the PR.
- [ ] `ExperimentPage` (the old base) is deleted in the final PR, not left as a stub.

**Risk.** A port that changes a widget's `objectName` or `persistentStateKey` silently
breaks saved user state and the tests that find widgets by id. Both are audited by
existing tests, which is why the criteria above are stated in terms of them.

**Status: blocked on a decision — see `docs/B_PORT_INVESTIGATION.md`.** Two claims above
did not survive contact with the code.

*There are not two families.* `ModelPage` already derives from `ExperimentPage`
(`src/ui/ModelExperimentPages.h:14`), so "make `ModelPage` the only base, renamed to
`ExperimentPage`" is a name collision, not a merge. The real content of B is moving the
four family-A pages onto `build()`.

*The port is not behaviour-preserving.* `build()` titles the results panel
`"Results · <experiment>"` and builds both `ResultCard`s and `RegisterView`s with separate
interpretation and guard notices, where the four pages choose their own titles and result
layout. `apply()` changes shape too: `ModelPage::apply()` (`src/ui/ModelExperimentPages.cpp:229`)
routes through `compute()`, `updateCanvas()` and `showChart()`, whereas each family-A override,
for example `RefractionPage::apply()` (`src/ui/ExperimentPages.cpp:234`), still builds those
outputs by hand. All four now publish sweeps and record runs, so that older distinction no
longer applies. Two of the criteria above still cannot hold: every page has a committed
screenshot and the tests find panels and controls by their chrome. B is a **design change to
four screens**. The original estimate at `e9bc51d` was about 430 lines; remeasure it against
the current tree and accept it only with deliberate baseline and test updates.

The safe half shipped independently in `93c3c08`: `makePanelBodyScrollable` was duplicated
in `ExperimentPages.cpp` and `ThickLensPage.cpp`, and is now `makePanelScrollable`
(`src/ui/Components.cpp:118`).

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

**Proposal.** Three helpers in `Components.cpp`, next to the existing `foldout()` and
`diagramOptions()`:

```cpp
/// Grid of preset buttons. Each preset is a label plus a callback that sets the page's fields.
QWidget* presetGrid(const QList<Preset>& presets, QGridLayout*& into);

/// The "?" button that opens the page's help dialog.
QToolButton* helpButton(QWidget* owner, const QString& title, const QString& html);
```

The button is returned rather than attached to a panel inside the helper: ten pages pass it
to `Panel::addHeaderWidget`, but `ThickLensPage` builds its own help bar, so attaching inside
would have needed a special case. Callers keep their existing attachment line, which also
keeps the diff to the five lines that were actually duplicated.

`makePanelBodyScrollable` moved to `Components.cpp` as `makePanelScrollable`, and both
existing copies are deleted — done in `93c3c08`, ahead of the rest of C because it is the
only part of C that changes no widget.

Start with the **help button** — it is byte-identical in all eleven places except the
title and body string, so the change is provably behaviour-preserving and can be reviewed
quickly. The preset grid is the harder one (the lambdas capture different field sets), and
should land after B has reduced the number of call sites.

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

**Problem.** 1,569 lines holding ten unrelated canvases.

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
      `test_physics`' "headline owned by the core" walked all eleven experiments at `330e406`;
      `testEveryExperimentHasAHeadline` (`tests/test_physics.cpp:840`) now walks all twelve,
      including spherical refraction. Verified by sabotage — clearing `grating`'s headline
      fails both the valid and the paused case.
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
- **Splitting `src/core` further.** It is 6,800 lines with no Qt and no I/O; its size is
  not currently causing defects.
- **Moving the theme system out of the UI.** It is a UI concern and its palette data is
  already content, not code.
- **A general-purpose undo stack / state manager.** `ExperimentBase::saveState` covers the
  requirement with far less machinery.
