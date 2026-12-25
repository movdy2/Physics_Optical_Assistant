# Proposal B: why the original port was not mechanical

**Historical investigation.** This memo was written before implementation to
challenge the premise in `ARCHITECTURE_PLAN.md`. Its page counts, constructor
sizes, and source references describe that proposal-time snapshot, not the
current tree; use [`ARCHITECTURE.md`](ARCHITECTURE.md) for current structure
and measurements. The findings below explain the original scope decision.

## The premise

> `ExperimentPage` (4 pages) and `ModelPage` (6 pages) do the same job. […] Make
> `ModelPage` the only base, renamed to `ExperimentPage`, and port the four
> family-A pages one at a time.

The second sentence assumes two parallel families. They are not parallel.

```
ExperimentBase
  └── ExperimentPage     (adds only a forwarding constructor)
        └── ModelPage    (the seven model screens)
              ├── NewtonRingsPage, MichelsonPage, ThinFilmPage,
              └── GratingPage, SingleSlitPage, PolarizationPage, BrewsterPage
        ├── RefractionPage, LensesPage, PrismsPage, WavePage
        └── ThickLensPage
```

`ModelPage` already derives from `ExperimentPage` (`ModelExperimentPages.h:36`).
So the concrete proposal — rename `ModelPage` to `ExperimentPage` — is a name
collision, not a merge, and the twelve pages are one tree with two ways of
building it rather than two trees.

The real content of B is therefore: **move the four family-A pages onto
`ModelPage`'s `build()` path.**

## What that would change

A port is not a refactor. `build()` does not lay out the same widgets the four
pages lay out by hand, and the differences are user-visible:

| | family-A (`RefractionPage` …) | `ModelPage::build()` |
|---|---|---|
| results panel title | `"Fringe calculation"`, `"Refraction calculation"`, … | `"Results · <experiment>"` |
| results body | `RegisterView` ×2 + `NoticeCard` | `ResultCard` ×2 + `RegisterView` ×2 + `NoticeCard` ×2 |
| "Calculate" button | in the scrolling field column | pinned in an `experimentActionFooter` |
| diagram header | page-specific meta (`"SCHEMATIC · NOT TO SCALE"`) | `""`, set afterwards via `setPanels()` |
| navigation guard | one `NoticeCard` | separate interpretation + guard cards |
| chart range | computed per page, clamped by hand | `ChartData` struct from `compute()` |

`ModelPage::apply()` also publishes a `DataSeries` sweep and calls
`runDescription()` on every recorded run. The family-A `apply()` overrides do
neither — they call `showRegisters()`, `applyIssues()` and set the canvas
directly. Porting means rewriting `apply()` into `compute()`, which is exactly
the part the plan says does not change.

## What it cost in that snapshot

Constructor sizes at proposal time:

| page | lines | | page | lines |
|---|---|---|---|---|
| `RefractionPage` | 123 | | `PrismsPage` | 164 |
| `LensesPage` | 201 | | `WavePage` | 162 |

Against a family-B page: `NewtonRingsPage` 67, `GratingPage` 59. So the port
removes roughly **65–140 lines per page**, about **430 lines** in total. That is
a real saving, and the reason B is worth doing at all.

## What it breaks if done as written

The plan states three acceptance criteria per page. Two of them cannot survive
the port in its proposed form:

1. **"The page's screenshot in `tests/screenshots/baseline/` is unchanged."**
   The `--screenshots` helper captures every page as `%1_%2` (index + theme)
   for all `window.pageCount()` pages (`src/main.cpp`), so every one of the four
   pages has a committed baseline. Renaming `"Fringe calculation"` to
   `"Results · Wave Interference"` and swapping `RegisterView` for `ResultCard`
   changes all four. This criterion is **unachievable** for a faithful port; it
   would have to be restated as "the baseline diff is only the intended change".

2. **"The existing interaction tests for that page pass unmodified."** Panels and
   widgets are found by title text and by `objectName` throughout
   `test_interaction.cpp`. Any of the table above that a test touches fails.

So B as specified is mis-scoped: it is a **UI consolidation with a screenshot
churn**, and it needs an explicit decision to change how those four screens
look, not a de-duplication that promises not to.

## The cheap part of B, which is genuinely safe

Independent of the port, `ExperimentPages.cpp:63` and `ThickLensPage.cpp:33`
define `makePanelBodyScrollable` twice. The two bodies are byte-identical apart
from one blank line. Moving one copy into `Components.cpp` changes no widget,
no `objectName` and no title, so every criterion holds:

- state keys unchanged,
- screenshots unchanged,
- tests unmodified.

That is proposal C's `makePanelScrollable`, and it is 18 duplicated lines.

## Recommendation and outcome

The original recommendation was to extract the byte-identical `makePanelBodyScrollable`
helper independently, then restate the larger page port as a UI design change. The
safe extraction was completed in commit `93c3c08` as `makePanelScrollable`; it removes
the duplicate setup without changing the widgets. The broader move of Wave, Refraction,
Prisms, and Lenses onto `ModelPage::build()` was not part of that extraction. It still
requires an explicit design decision, interaction-test updates, and reviewed screenshot
diffs before implementation; see the current [architecture plan](ARCHITECTURE_PLAN.md)
and [architecture inventory](ARCHITECTURE.md).

## Measurement notes

- Constructor extents measured with `awk` over the definitions in
  `ExperimentPages.cpp` / `ModelExperimentPages.cpp`.
- `build()` read at `ModelExperimentPages.cpp:120–192`; family-A panel
  construction at `ExperimentPages.cpp:1149–1163`.
- Screenshot naming from `takeScreenshots()` in `src/main.cpp`.
