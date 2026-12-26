# Experiment-page rebuild

## Approved scope

Rebuild all twelve experiment pages, including their page presentation, page-specific calculation/workflow orchestration, and experiment interactions. This is a staged rewrite, not a cosmetic pass and not a one-commit replacement. This selected scope is broader than the behavior-preserving UI-consolidation proposal in `ARCHITECTURE_PLAN.md` §B. Preserve the supported experiment capabilities unless a deliberate removal is separately agreed; do not silently drop a preset, measurement workflow, uncertainty input, report/export datum, or saved setting.

The shared application shell (navigation, themes, localization, preferences, session log, Notes, Reports, and export) remains an integration boundary. Page-specific models should be pure C++ and independently testable. Shared optical equations may be reused where they are the canonical, tested implementation; page-level validation, result interpretation, chart data, and interaction workflows must be rebuilt and tested for the new page.

## Inventory

The experiment pages registered in `src/App.cpp` are:

1. Refraction & TIR
2. Lenses & Mirrors
3. Prisms
4. Wave Interference (Double-Slit)
5. Malus' law
6. Brewster angle
7. Single-Slit Diffraction
8. Diffraction Grating
9. Thin-Film Interference
10. Michelson Interferometry
11. Newton's Rings
12. Thick Lens & Aberration

## Existing implementation and regression anchors

These are inventory pointers, not endorsements of the current design. During migration, read the exact current constructor, model, state keys, and tests for each page; do not assume that a matching test name covers the full contract.

| Page | Current page implementation | Current calculation/report entry points | Existing interaction anchors |
|---|---|---|---|
| Refraction & TIR | `RefractionPage` in `src/ui/ExperimentPages.cpp` | `RefractionExperiment::evaluate` (page report, validation and sweeps); shared `PhysicsCalculator::refraction` / `criticalAngleDeg` | `refractionUpdatesWhileTyping`, `refractionPresetsSynchronizeMediaNamesIndicesAndModeDefaults`, `refractionOutOfRangeAngleRetainsLastValidDiagramAndAnalysis`, `refractionAndTirAnnotationsStayInsideNarrowCanvases`, `refractionRayDragKeepsArabicRtlControlsInSync`, `refractionRayPulsesStartOnCalculateStopAndTrackLiveInputs`, `refractionDiagramAndGraphUseSeparateReachableTabs` |
| Lenses & Mirrors | `LensesPage` in `src/ui/ExperimentPages.cpp` | `ExperimentReports::imaging`; `PhysicsCalculator::imageFormation` | `lensAndMirrorResultsExposeDistanceMagnificationAndImageType`, `lensAndMirrorObjectDragsMoveTheirPrincipalRays`, `lensAndMirrorPulsesContinueAcrossCompactResponsiveTabs` |
| Prisms | `PrismsPage` in `src/ui/ExperimentPages.cpp` | `ExperimentReports::prism`; `PhysicsCalculator::prism` and minimum-deviation helpers | `prismCalculationOpensTheResultsTabOnCompactWindows`, `prismDispersionShowsSevenWavelengthDependentColours`, `prismIncidentRayDragRemainsAvailableWhenMotionIsStopped` |
| Wave Interference (Double-Slit) | `WavePage` in `src/ui/ExperimentPages.cpp` | `ExperimentReports::doubleSlit`; `WaveExperiments::doubleSlitEnvelope`; `PhysicsCalculator` path/fringe helpers | `doubleSlitMeasurementModeInfersParametersAndExportsObservation`, `doubleSlitBenchMovesWithDAndLAndBuildsSingleParticleDetections`, `youngDoubleSlitChartReadoutStaysInsideTheCompactPanel` |
| Malus' law | `PolarizationPage` in `src/ui/ModelExperimentPages.cpp` | `WaveExperiments::polarization` (Malus mode) | `malusDiagramUsesItsCompactViewportWithoutClipping`, `malusPagePolarizerAxesCanBeDragged` |
| Brewster angle | `BrewsterPage` in `src/ui/ModelExperimentPages.cpp` | `WaveExperiments::polarization` (Brewster mode) | `brewsterPageRayCanBeDraggedWithTheMouse`, `brewsterPageMatchedIndicesHaveNoUniqueAngle` |
| Single-Slit Diffraction | `SingleSlitPage` in `src/ui/ModelExperimentPages.cpp` | `WaveExperiments::singleSlit` | `singleSlitBenchTracksControlsAndAllDrags`, `slitVisualizationsTrackTheirEnvelopeModesAndExactOrders`, `singleSlitWhiteLightDispersesAndSelectorDrivesWavelength` |
| Diffraction Grating | `GratingPage` in `src/ui/ModelExperimentPages.cpp` | `WaveExperiments::grating` and `gratingResolution` | `gratingSpacingDragAndSlitCountUpdateTheDiagram`, `gratingAnimationStartsOnCalculateStopsAndTracksLiveInputs`, `gratingSpinnerSteps` |
| Thin-Film Interference | `ThinFilmPage` in `src/ui/ModelExperimentPages.cpp` | `WaveExperiments::thinFilm` | `thinFilmLowerInterfaceDragUpdatesThicknessField`, `filmColoursTabPaintsTheSwatchOfThePhysics` |
| Michelson Interferometry | `MichelsonPage` in `src/ui/ModelExperimentPages.cpp` | `WaveExperiments::michelson` | `michelsonFringePatternReplacesTheVisibleSweepPlot`, `michelsonCircularFringePatternScalesAndFollowsWavelength` |
| Newton's Rings | `NewtonRingsPage` in `src/ui/ModelExperimentPages.cpp` | `WaveExperiments::newtonRings` | `newtonCentralGapLiftsLensAndRecomputesSelectedRing`, `newtonCurvatureRadiusChangesGlassShapeAndRingRadius`, `newtonLensApexDragUpdatesCentralGapField`, `newtonRingPatternReplacesTheVisibleRadiusSquaredPlot` |
| Thick Lens & Aberration | `ThickLensPage` in `src/ui/ThickLensPage.cpp` | `ThickLens` and `ExperimentReports::thickLens` | `thickLensTypeSelectorTracksSignedRadiiAndActualConvergence`, `thickLensGraphControlsAndCurrentPointStayLive`, `thickLensCanvasZoomsPansAndResets` |

## Rebuild contract

For every page, inventory the current inputs, units, defaults, bounds, presets, sliders/drag interactions, uncertainty handling, modes, diagrams, plots, validation, retained-last-valid behavior, results, state keys, session records, Notes/Report/export contributions, and English/Arabic strings before replacing it. Keep a traceable old-to-new behavior matrix until parity is demonstrated.

The new implementation should separate:

- **Model:** value-based inputs and outputs, calculations, validation and edge-case decisions; no Qt dependencies.
- **Presentation:** accessible controls, diagrams, charts and results; no physics calculations hidden in paint or widget callbacks.
- **Workflow:** maps edited inputs to model evaluation, manages pause/last-valid state, records runs, and publishes Notes/Report/export data.

Prefer a common responsive experiment shell for repeated page structure, but keep experiment-specific concepts explicit. Controls must remain keyboard- and screen-reader-accessible, layouts must work in compact and wide windows, and Arabic RTL must be checked rather than inferred from LTR captures. Saved-state key changes require an explicit state-version migration.

## Phases and acceptance

### Phase 0 — inventory and test contract

- [x] Enumerate the twelve registered experiment pages.
- [ ] Complete a behavior matrix for all twelve pages, including their persistence, reporting, and export contracts.
- [ ] Capture a clean-build test baseline and reviewed English/Arabic compact/wide screenshots before replacing existing pages.

### Phase 1 — shared replacement foundation

- [ ] Define pure model input/output types and page workflow boundaries.
- [ ] Build a shared responsive shell for controls, primary visualization, secondary visualization/results, and persistent actions.
- [ ] Add direct core tests, Qt interaction tests, accessibility checks, and screenshot coverage for the first vertical slice.
- [ ] Validate state migration and Notes/Report/export compatibility before adopting the shell elsewhere.

### Phase 2 — rebuild one complete vertical slice

Start with **Refraction & TIR**. Rebuild its page workflow and presentation against independently hand-checked Snell, critical-angle, and TIR cases. Compare the new behavior matrix with the old one before moving on.

- [x] Define a Qt-free refraction page-evaluation model and rebuild its page-specific validation, report, sweep, critical-angle estimate, and TIR curve logic; retain only the shared linear-fit utility. Core tests compare full report and sweep data with legacy reference cases and independently pin Snell's angle, the exact critical-angle boundary, and the analytical critical-angle uncertainty; negative/non-finite uncertainty inputs are checked as paused evaluations. `test_physics` and `test_core` compiled with `g++` and passed in this checkout.
- [ ] Compile and verify the Qt page adapter that now consumes the evaluation model.
- [ ] Rebuild the Refraction & TIR presentation; remove the legacy report function only after all dependent regression coverage has moved to the new model.
  - Progress: the existing ray diagram and graph/analysis panels are now separated into named `Diagram` and `Analysis` tabs, and the selected visualization tab is saved under a stable page-state key. Qt interaction tests are authored for preset/media synchronization, mode-specific chart headings, the localized strict angle bound, desktop/compact reachability, English/Arabic labels, preference round-tripping, last-valid diagram/chart retention, and report capture of either hidden visualization. A dependency-free core integration test also carries the rebuilt evaluator's snapshot through Notes, printable report HTML, CSV, and workbook data. Static source/state-key checks, SQLite integrity, `git diff --check`, `test_physics`, `test_core`, `test_layering`, and the site contract pass. Qt compilation and GUI/interaction execution remain blocked by the missing toolchain.
- [ ] Verify valid, invalid, boundary, TIR, paused/retained-result, state restore, Notes, Report and export behavior.
- [ ] Review compact/wide and Arabic RTL captures; resolve any clipping, overlap, misleading graph or inaccessible control.

### Phase 3 — rebuild remaining pages in dependency groups

For each page, complete model tests before UI migration, then finish interaction, persistence, report/export, and visual checks before marking that page done.

**Polarization**

- [ ] Malus' law
- [ ] Brewster angle

**Geometric optics**

- [ ] Lenses & Mirrors
- [ ] Prisms
- [ ] Thick Lens & Aberration

**Wave optics**

- [ ] Wave Interference (Double-Slit)
- [ ] Single-Slit Diffraction
- [ ] Diffraction Grating
- [ ] Thin-Film Interference
- [ ] Michelson Interferometry
- [ ] Newton's Rings

### Phase 4 — remove replaced implementation and verify the whole app

- [ ] Remove obsolete page implementations only after their replacement parity tests pass.
- [ ] Run all core, data, UI, interaction, accessibility, state-key, report/export and screenshot tests.
- [ ] Validate known numerical cases independently; record assumptions and units for each new model.
- [ ] Review every page in compact/wide sizes, supported themes, and English/Arabic RTL on a real Qt build.
- [ ] Update architecture documentation and project To-Do; close only checks with recorded evidence.

## Environment note

At plan creation, this checkout has no `cmake`, `ninja`, `qmake6`, `uic6`, Qt development headers, or Qt Widgets `pkg-config` metadata. Qt builds, GUI tests, and visual review are therefore blocked here; source-only checks are not a substitute. Do not claim a page or phase is verified until a Qt-enabled build runs it.
