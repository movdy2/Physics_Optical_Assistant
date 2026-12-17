# Proposal B: why the port is not mechanical

> **Status, verified 2026-12-16.** The investigation file was recorded at `e9bc51d`, immediately
> after `93c3c08` had already extracted the shared scroll helper (its recommendation text still
> described that landed helper as future work). Its central finding still blocks a mechanical
> port, but two details have moved since then: all four family-A pages now publish sweeps and
> record runs, and P1 added a seventh `ModelPage` screen. The citations and measurements below
> describe the current tree; the 430-line saving is retained only as the historical estimate,
> not as a promised saving today.

Proposal B in `docs/ARCHITECTURE_PLAN.md` rests on a premise that does not hold. This record
preserves what was measured so the design decision is made with the real code rather than a
rename that looks like de-duplication.

## The premise

The original plan said:

> `ExperimentPage` (4 pages) and `ModelPage` (6 pages) do the same job. […] Make
> `ModelPage` the only base, renamed to `ExperimentPage`, and port the four
> family-A pages one at a time.

The second sentence assumes two parallel families. They are not parallel. The current tree is:

```
ExperimentBase
  └── ExperimentPage     (adds only a forwarding constructor)
        └── ModelPage    (seven model screens)
              ├── NewtonRingsPage, MichelsonPage, ThinFilmPage,
              ├── GratingPage, SingleSlitPage, PolarizationPage,
              └── SphericalRefractionPage
        ├── RefractionPage, LensesPage, PrismsPage, WavePage
        └── ThickLensPage
```

`ModelPage` already derives from `ExperimentPage` (`src/ui/ModelExperimentPages.h:14`), and
`SphericalRefractionPage` derives from `ModelPage` (`src/ui/SphericalRefractionPage.h:10`).
So the concrete proposal — rename `ModelPage` to `ExperimentPage` — is a name collision, not a
merge. The twelve experiment pages are one tree with two ways of building it rather than two
trees.

The real content of B is therefore: **move the four family-A pages onto `ModelPage`'s
`build()` path.**

## What that would change

A port is not a refactor. `ModelPage::build()` (`src/ui/ModelExperimentPages.cpp:120`) does not
lay out the same widgets the four pages lay out by hand, and the differences are user-visible:

| | family-A (`RefractionPage` …) | `ModelPage` |
|---|---|---|
| results panel title | page-specific, e.g. `"Refraction & TIR calculation"` | `"Results · <experiment>"` |
| results body | hand-placed `RegisterView`s and notice(s) | builds `ResultCard`s and `RegisterView`s; native cards are opt-in |
| action footer | built per page; Wave already has one, the other three differ | `build()` always creates `experimentActionFooter` |
| diagram header | page-specific meta (`"SCHEMATIC · NOT TO SCALE"`, `"LIVE · 1:1"`, …) | empty in `build()`, set afterwards through `setPanels()` |
| navigation guard | page-specific notice layout | separate interpretation + guard cards |
| chart range and series | computed per page, with page-specific uncertainty and mode logic | `ChartData` returned by `compute()` and drawn by `showChart()` |

For concrete examples, `m_results` is constructed with a page-specific title in
`src/ui/ExperimentPages.cpp:156`, whereas `ModelPage` constructs its title at
`src/ui/ModelExperimentPages.cpp:149`; `useNativeResultCards`
(`src/ui/ModelExperimentPages.cpp:177`) is optional rather than a universal replacement.
`experimentActionFooter` is created centrally at `src/ui/ModelExperimentPages.cpp:124` and
already exists by hand on Wave at `src/ui/ExperimentPages.cpp:1055`.

`ModelPage::apply()` (`src/ui/ModelExperimentPages.cpp:229`) also centralizes the route through
`compute()`, `updateCanvas()`, `showChart()` and `exportSeries()`. Since the original
investigation, the family-A pages have gained the same session-data capabilities: `publish` and
`recordRun` now appear in Refraction (`src/ui/ExperimentPages.cpp:316, 322`), Lenses
(`src/ui/ExperimentPages.cpp:684, 686`), Prisms (`src/ui/ExperimentPages.cpp:969, 971`) and Wave
(`src/ui/ExperimentPages.cpp:1231, 1240`). That removes one old difference, but not the main
one: each family-A `apply()` still hand-builds its canvas, chart and run description. Porting
means rewriting that code into `compute()`, `updateCanvas()` and `runDescription()`, which is
exactly the part the plan originally said would not change.

## What it costs

Constructor extents in the current tree, measured from each definition's opening line through
its matching closing brace:

| page | lines | | page | lines |
|---|---|---|---|---|
| `RefractionPage::RefractionPage` (`src/ui/ExperimentPages.cpp:65`) | 118 | | `PrismsPage::PrismsPage` (`src/ui/ExperimentPages.cpp:693`) | 158 |
| `LensesPage::LensesPage` (`src/ui/ExperimentPages.cpp:328`) | 195 | | `WavePage::WavePage` (`src/ui/ExperimentPages.cpp:977`) | 156 |

Against two family-B examples: `NewtonRingsPage::NewtonRingsPage`
(`src/ui/ModelExperimentPages.cpp:268`) is 62 lines and `GratingPage::GratingPage`
(`src/ui/ModelExperimentPages.cpp:849`) is 82. At `e9bc51d` the corresponding measurements led
to an estimate of roughly **430 lines** removed in total. Shared helpers have already shrunk
the family-A constructors, while individual model pages have also changed; a new design must
measure the actual port rather than treat 430 as a guaranteed saving.

## What it breaks if done as written

The plan states three acceptance criteria per page. Two of them cannot survive the port in its
proposed form:

1. **"The page's screenshot in `tests/screenshots/baseline/` is unchanged."**
   `takeScreenshots` (`src/main.cpp:32`) captures every page as `%1_%2` (index + theme) through
   `pageCount` (`src/main.cpp:86`), so every one of the four pages has a committed baseline.
   Changing a page-specific results title to `"Results · <experiment>"` or changing register/card
   layout changes that page. A byte- or pixel-identical screenshot criterion is unachievable for
   a faithful port; it must be restated as "the reviewed baseline diff contains only the accepted
   design change".
2. **"The existing interaction tests for that page pass unmodified."** Tests find panels through
   `panelTitle` (`tests/test_interaction.cpp:2335`) and controls through object names such as
   `experimentActionFooter` (`tests/test_interaction.cpp:1321`). A test that touches changed
   chrome or moved controls legitimately needs a reviewed update alongside the design change.

So B as originally specified is mis-scoped: it is a **UI consolidation with deliberate
screenshot and interaction-test changes**, not a de-duplication that promises no visible change.
The state-key criterion remains strict: persisted keys must not change silently.

## The cheap part of B, which shipped safely

The original note measured `makePanelBodyScrollable` duplicated in `ExperimentPages.cpp` and
`ThickLensPage.cpp` before proposal C. By the time that note was committed at `e9bc51d`, its
parent `93c3c08` had already extracted `makePanelScrollable` (`src/ui/Components.cpp:118`);
the family-A call sites now use that helper, for
example at `src/ui/ExperimentPages.cpp:71`, as does Thick Lens at `src/ui/ThickLensPage.cpp:40`.
That part changed no widget, object name or title, so unchanged screenshots and unmodified
interaction tests were valid acceptance criteria for it.

## Recommendation

1. **Treat the `makePanelScrollable` half as done.** It shipped independently in `93c3c08`.
2. **Keep B blocked on an explicit design decision.** If consolidation is wanted, accept it as
   a per-page UI design change: specify the desired cards, notices, footers and metadata, keep
   persisted state keys stable, and review intentional baseline and interaction-test updates.
3. If B is accepted, **Wave remains a reasonable first candidate**, as the plan says, because it
   already has an action footer. Re-check its constructor and tests against current `ModelPage`
   rather than assuming the original investigation's sizes or differences still apply.

## Measurement notes

- Historical constructor extents and the original 430-line estimate belong to `e9bc51d`.
- Current constructor extents were remeasured over the definitions in
  `src/ui/ExperimentPages.cpp` and `src/ui/ModelExperimentPages.cpp` on 2026-12-16.
- The guard checks every repository-qualified `path:line` and bare commit citation above through
  `tools/verify_doc_citations.lua`; bare historical filenames were intentionally replaced so
  this document is not silently skipped by the citation grammar.
