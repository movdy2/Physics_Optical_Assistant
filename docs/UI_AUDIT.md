# PHY104 Post-v6.0.0 UI/UX & Optical Rendering Audit

## Scope & Methodology

Every primary workspace, optical experiment page, utility tool, and RTL Arabic screen was inspected at `1920×1080` (`tests/screenshots/baseline/*.png`) alongside a full pass through `assets/styles/phy104.qss`, `src/ui/ThemeManager.cpp`, `src/ui/Components.{h,cpp}`, `src/ui/ExperimentBase.{h,cpp}`, `src/ui/ExperimentPages.cpp`, `src/ui/ModelExperimentPages.cpp`, `src/ui/ThickLensPage.cpp`, `src/ui/OpticsCanvases.cpp`, `src/ui/Plots.cpp`, `src/ui/SvgDiagramView.cpp`, `src/ui/StudyHubPage.cpp`, `src/ui/DiagramsPage.cpp`, `src/ui/ExportPage.ui`, `src/ui/ReportPage.ui`, and `tools/make_diagrams.lua`.

Contrast ratios were verified against **WCAG 2.1 AA** (`≥ 4.5:1` for normal text, `≥ 3.0:1` for UI control boundaries and graphical indicators) on the default **Gruvbox Dark** palette (`bg #1d2021`, `pageBg #242220`, `surface #3c3836`, `card #32302f`, `border #504945`, `text #ebdbb2` [`11.2:1` on `bg`, `6.8:1` on `surface`], `mutedText #d5c4a1` [`5.4:1` on `surface`], `accentPrimary #d79921` with `#282828` ink [`6.7:1`]).

| Area | How it was checked | Where the result lives |
| --- | --- | --- |
| Contrast | every colour the interface paints, computed from the shared loader's derivation for all supported palettes | `tests/test_ui.cpp`, `docs/THEMES.md` |
| Screen-reader names | `QAccessible::queryAccessibleInterface` — the same interface assistive technology uses, not a check that `setAccessibleName` was called | `tests/test_interaction.cpp` |
| Tooltip triage | live widget inventory, checked against the widget's accessible name, associated visible label, and ancestor guidance; only controls with a genuine guidance gap get their own tooltip | `tests/test_interaction.cpp` |
| Keyboard reachability | for every control on every page: does the focus policy let Tab reach it, and is a page ever keyboard-dead | `tests/test_interaction.cpp` |
| Destructive actions | every control that deletes or overwrites, followed through the click | `tests/test_interaction.cpp` |
| Long writes | every path that blocks the GUI thread: export, diagram render, diagnostic report, user-data backup | `tests/test_interaction.cpp` |
| Result reading, notes, export preview | read end to end at 1280×720 in both directions, with and without a mouse | `tests/test_interaction.cpp` |

**Verification is revision-specific.** On base commit `824654b`, build run [50495048210](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50495048210) passed the Linux Qt 6 tests, Linux ASan + UBSan, Windows MSVC + CTest, and core g++ tests; its Linux screenshot comparison failed because 41 of 59 captures differed from the tracked baseline. A separate Qt-enabled worktree used for this audit recorded a successful full CTest run (**23/23**) plus the Arabic catalog walk, targeted tooltip/accessibility tests, SQLite `quick_check`, and UI XML audit, but the exact source SHA for that worktree was not recorded. Treat those results as historical, not verification of the current merge revision `792edba`. In the current audit environment, CMake and Qt are unavailable; standalone `g++` core/physics tests, the layering test, the site contract, and `git diff --check` pass, while the known GitHub Actions run [51636155134](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/51636155134) failed during configuration. The earlier local offscreen comparison produced 60 images against a 57-image tracked baseline, differing on every tracked image and missing `18_dark`, `18_light`, and `new_brewster`. Local pixels are not suitable for refreshing these runner-specific baselines. Regenerate and visually review them on the Ubuntu 24.04 screenshot runner before sign-off; screen-reader review also remains open.

## Re-verification against the current tree (2026-12-25)

Each item below was re-checked in code on the current tree. This is code-level
evidence only: layout, overlap, RTL and touch-target items stay open until
fresh runner captures are reviewed, and the screenshot baseline comparison in
CI remains the regression gate for rendered output.

- **A-01 fixed.** The three selectors written with the pseudo-state before the
  subcontrol (`QRadioButton:focus::indicator`, `QCheckBox:focus::indicator`,
  `QSlider:focus::handle:horizontal`) are reordered to the valid Qt order
  (`::indicator:focus`, `::handle:horizontal:focus`) in `assets/styles/phy104.qss`.
  `tests/test_ui.cpp` pins all three rules and fails if any `:focus::` ordering
  remains anywhere in the resolved sheet.
- **A-02 verified in captures.** `::menu-indicator` is hidden on
  `settingsButton` and `exportMenu`, and the reviewed captures show one
  consistent role system on every screen (ghost Save, amber primary
  Export/Calculate, 40px segmented tabs); no per-page drift was found.
- **A-03 already matches.** Slider groove is a 6px pill and the handle is a
  16px circle in `phy104.qss`.
- **A-04 fixed.** The 3px `border-left` stripe is removed from the
  `studyTopics`/`hubCatalogList` and `diagramList` selected rules; the tint
  fill and bold label remain. Guarded in `tests/test_ui.cpp`.
- **B-01 fixed.** `ModeTabs` locks its height to `ThemeManager::scaled(40)`
  (`src/ui/Components.cpp`).
- **B-02 superseded by design.** `AspectRatioBox` is built nowhere;
  canvases and charts scale their internals to the panel rect (rings stay
  circular) and the interaction layout test pins that every diagram/chart
  fills its panel body at several window sizes without clipping.
- **B-03 fixed.** The Export settings body is hosted in a frameless
  `QScrollArea` (`src/ui/ExportPage.cpp`).
- **B-04 superseded.** The single-slit pattern no longer uses the angular
  clamp cited here; it draws on a fixed ±25 mm screen span
  (`src/ui/OpticsCanvases.cpp`), so the 0.29° case no longer collapses.
- **B-05 fixed.** Fresh captures confirmed blank secondary cards (Refraction
  `TIR COMPARISON`, Wave `SECOND BRIGHT FRINGE`). `RegisterView::setRegister`
  now auto-expands and hides the toggle when a card has details but no
  headline value (`src/ui/Components.cpp`); cards with a value keep the
  collapsed-by-default toggle the hierarchy test pins.
- **B-06 partially fixed.** The Brewster chart's second curve now uses
  `diagramAqua` (`src/ui/ModelExperimentPages.cpp`) and the prism footnote
  reads `n = sin[(A + δm)/2] / sin(A/2) = …` (`src/core/ExperimentReports.cpp`).
  Fresh captures (Polarization, Thin-Film, Grating, Newton, Michelson,
  Thick Lens) show the callouts attached and separated; only cosmetic
  overshoot remains (Grating ±3 rays reach the panel edge).
- **C-01/C-02 fixed.** Reviewed captures showed the `LIVE` badges (canvas
  headers, Wave panel meta, Report options label) and the
  schematic/not-to-scale painted notes (Michelson header, Single-Slit footer
  prefix, Thick Lens header clause and panel meta). Removed; physical units
  stay on the axes/readouts and in the Thick Lens `AXIAL DISTANCES IN cm`
  line. Screen-reader descriptions that mention the schematic bench are
  kept — they are information, not paint.
- **Post-audit capture sweep fixes.** The `19_*` Graphing captures showed the
  shared chart clipped by its panel (420px minimum wider than the centre
  column above the compact breakpoint); the minimum is now 260px and a layout
  regression pins containment at standard sizes (`src/ui/GraphingPage.cpp`).
  The `state_mirror*` captures showed a principal ray striking through the
  mirror canvas's plated header labels; the header now paints after the rays
  (`src/ui/OpticsCanvases.cpp`). The `15_*` Study Hub captures showed long
  chapter titles elided inside fixed-height rows; rows now grow by a wrapped
  line (`src/ui/StudyHubPage.cpp`).
- **Solarized body ink.** The stored Solarized palettes are below AA on a
  card, but the loader derives higher-contrast body ink at load
  (`readableOn` over every body surface in `src/ui/ThemeManager.cpp`), and
  `tests/test_ui.cpp` contrast-checks the loaded colours for all 16 database
  palettes plus the two Nour Elan variants. Printed contrast figures in this
  document describe the Gruvbox Dark derivation only.
- **Equation Lab keyboard.** Escape reaches `ScientificKeyboard`, which emits
  `closeRequested`; the page hides the keyboard and returns focus to the
  source editor (`src/ui/EquationLabPage.cpp`). Keyboard height clamps to
  205–260 dp. The docked fit is pinned at 1280×800 and at the
  collapsed-sidebar window minimum by `equationLabKeyboardStaysDockedBesideVariablesAtNarrowWidths`
  in `tests/test_interaction.cpp` (source editor and variable table stay usable and unobscured,
  Escape restores editor focus), and the `new_equation_lab` capture shows the open keyboard
  fitted at 1280×800.
- **Forced-colors mode.** No application-level handling: the token palette
  from the stylesheet is always applied, so OS forced-color themes do not
  restyle the interface. Needs a manual Windows check; nothing in CI can
  exercise it.
- **Sidebar and minimum window.** Expanded sidebar width is
  `ThemeManager::scaled(224)` (72 collapsed) and the main window minimum size
  is 1080×700 (`src/ui/MainWindow.ui`).

### 1. Bars, Buttons, FocusSelectors & Border Radii

| ID | Severity | Screen / File | Issue | Concrete Fix |
|---|---|---|---|---|
| **A-01** | **High** | All experiment & export pages (`assets/styles/phy104.qss:1467, 1957, 1963`) | Invalid Qt6 QSS selector ordering (`QRadioButton:focus::indicator`, `QCheckBox:focus::indicator`, `QSlider:focus::handle:horizontal`) causes Qt's CSS parser to drop the pseudo-element and apply `border: 2px solid @accentPrimaryHover@` to the entire rectangular widget box at rest/focus, producing spurious amber rectangles around sliders and checkbox rows (`01_dark.png`, `17_dark.png`). | Reorder to `QRadioButton::indicator:focus`, `QCheckBox::indicator:focus`, and `QSlider::handle:horizontal:focus`; keep `QSlider`, `QCheckBox`, and `QRadioButton` `border: none; background: transparent;`. |
| **A-02** | **High** | App-wide (`assets/styles/phy104.qss`, `src/ui/BasePage.cpp`) | Mixed corner radii (`4px`, `5px`, `6px`, `8px`, `9px`, `10px`, `12px`, `14px`) and inconsistent header action buttons (`Save` vs `Export` both styled as low-contrast outline buttons; `Export` and `Settings` render a tiny overlapping `QToolButton::menu-indicator` caret; `Export` icon stayed light on hover/accent). | Enforce unified shape tokens: **pills (`999px`)** for segmented tabs, chips, and slider tracks; **`6px`** for buttons; **`8px`** for panels and cards. Standardize 3 button roles: **Primary** (`#d79921` fill, `#282828` text/icon, `36px` height on `Export`), **Secondary** (`#3c3836` fill, `1px #504945` border, `#ebdbb2` text, `36px` height on `Save`), and **Ghost** (`transparent` fill, `#ebdbb2` text). Hide `::menu-indicator` on `exportMenu` and `settingsButton`. |
| **A-03** | **Medium** | All sliders (`assets/styles/phy104.qss:1485-1536`) | Slider groove is `4px` tall with a `14px` handle carrying a `1px` border that looks cramped and uneven against `40px` inputs. | Upgrade `QSlider::groove:horizontal` to a **`6px` pill** (`border-radius: 999px`) and `QSlider::handle:horizontal` to a **`16px` circle** (`border-radius: 8px; margin: -5px 0; border: none;`), showing the amber focus ring only on keyboard `:focus`. |
| **A-04** | **Medium** | Study Hub & Optical Setups lists (`assets/styles/phy104.qss:295-315, 409-424`) | Selected items in `studyTopics`, `studyMaterialList`, and `diagramList` paint a `border-left: 3px solid @accentPrimary@` stripe and `border-bottom: 1px solid @border@` rule instead of matching the clean borderless sidebar navigation pills (`#navItem`). | Remove `border-left` and `border-bottom` stripes; match `#navItem` geometry (`8px` radius, `8px 12px` padding, `@accentPrimaryTint@` active fill, `@primaryText@` bold label). |

The interface is still largely assembled in C++, with shared page and control structure now in 36
Qt Designer forms; dynamic content and behavior remain in C++. Many controls still had no explicit
`QAccessible::Name`. Qt synthesises a name from a *button's* text, and from nothing else: a combo
box, a field and a slider reached a screen reader with no idea what they were, and an icon-only
button reached it as "button".

### 2. Layout, Proportions, Aspect Ratios & Overlaps

| ID | Severity | Screen / File | Issue | Concrete Fix |
|---|---|---|---|---|
| **B-01** | **High** | Polarization (`05_dark.png`), Export (`17_dark.png`), `src/ui/Components.cpp:703` | `ModeTabs` lacks `Qt::WA_StyledBackground` and has no fixed height, allowing 2-tab controls (`Malus's law` / `Brewster's angle`) to stretch vertically into tall blocks and `ModeTabs` buttons to vary in height from page to page. | Set `Qt::WA_StyledBackground` and lock `ModeTabs` container height to **`40px`** (`ThemeManager::scaled(40)`) across every page. |
| **B-02** | **High** | All 11 experiment pages (`ExperimentPages.cpp`, `ModelExperimentPages.cpp`, `ThickLensPage.cpp`) | Diagram and chart panels stretch to arbitrary aspect ratios (`stretch 3` vs `stretch 2`) as window dimensions change, distorting circular rings, rays, and angular plots. Input shells and label gaps also drift slightly. | Lock every experiment diagram canvas to **`16:9`** and every experiment chart to **`3:1`** via a letterboxing `AspectRatioBox` centered on `@canvas@`. Standardize `UnitField` height to **`40px`**, label-to-field gap to **`8px`**, and 3-column widths (`330px` controls, `290px` results) with aligned panel tops and baselines. |
| **B-03** | **High** | Export (`17_dark.png`, `src/ui/ExportPage.{ui,cpp}`) | Right-hand `Export settings` column (`268px`, non-scrollable) crushes `File name`, `Destination folder`, checkboxes, and action buttons vertically at `1080p`. | Widen `settingsColumn` to `300px` and host `settingsBody` inside a frameless vertical `QScrollArea` so controls keep full `40px`/`36px` heights without clipping. |
| **B-04** | **High** | Single-Slit (`06_dark.png`, `src/ui/OpticsCanvases.cpp:1806`) | `SingleSlitCanvas` clamps angular display span with `std::max(0.2, 4.2 * theta)` (`0.2 rad ≈ 11.5°`), squashing a `0.29°` diffraction pattern 40× into a 2-pixel vertical spike and colliding `−1st min` / `+1st min` labels. | Change floor to `std::max(0.004, 3.2 * theta)` so the central maximum and secondary `sinc²` lobes fill the observation plane cleanly. |
| **B-05** | **Medium** | Refraction (`01`), Lenses (`02`), Double-Slit (`04`) (`src/ui/Components.cpp:981`) | Secondary `RegisterView` cards (`TIR COMPARISON`, `IMAGE PROPERTIES`, `SECOND BRIGHT FRINGE`) have empty `resultValue` and keep `m_details` collapsed behind `Details`, leaving blank card gaps. | Auto-expand `m_details` and hide `m_detailsToggle` whenever `resultValue` is empty so comparison lines are immediately readable. |
| **B-06** | **Medium** | Polarization (`05_dark.png`), Thin-Film, Michelson, Grating, Thick Lens (`ModelExperimentPages.cpp:153`, `Plots.cpp:200`, `OpticsCanvases.cpp`) | Brewster chart draws both `Rₚ` and `Rₛ` in amber (`curve2.color` unset); `LineChart` `yLabel` collides with top `ChartVLine` callout; `PolarizationCanvas` overlaps `I₁` and `I₂`; `GratingCanvas` rays cross into the screen strip; `ThinFilmCanvas` detaches `R₁`/`R₂` labels from rays; `Prisms` footnote displays garbled `n = sin[(A) = 1.5000°)`. | Assign `t.diagramAqua` to `curve2` and draw per-series legend swatches; add `lineHeight` headroom above `LineChart` when `m_vlines` carries top labels; separate `PolarizationCanvas`, `GratingCanvas`, `ThinFilmCanvas`, `MichelsonCanvas`, and `ThickLensCanvas` callouts; restore `n = sin[(A + δm)/2] / sin(A/2) = …` in `ExperimentReports.cpp:715`. |

---

### 3. Redundant `"LIVE"` & `"Scale / Schematic"` Clutter

| ID | Severity | Screen / File | Issue | Concrete Fix |
|---|---|---|---|---|
| **C-01** | **Low** | PDF Report (`src/ui/ReportPage.ui:21`) | Panel header displays redundant `"LIVE"` badge (`LIVE · 1:1` / `LIVE`). | Clear `"LIVE"` meta text so headers carry only meaningful run or page context. |
| **C-02** | **Medium** | Experiment panels, canvases & legends (`ExperimentPages.cpp`, `ModelExperimentPages.cpp`, `ThickLensPage.cpp`, `OpticsCanvases.cpp`) | Cluttered meta strings (`"SCALE: cm"`, `"SCHEMATIC"`, `"AXIAL DISTANCES: CM · BODY SCHEMATIC"`, `"SCHEMATIC · NOT TO SCALE"`, `"Schematic · not to scale"`, `"Ray fan schematic"`, `"vertical scale ×N"`, `"lens body not to scale"`) compete with physical quantities and clip in narrow headers. | Remove all scale/schematic disclaimers while preserving physical units (`cm`, `mm`, `nm`, `µm`, `m`, `°`) on axes and readouts. |

---

Every interactive Qt widget already defaults to a Tab-reachable policy — `StrongFocus` for a button,
a field or a slider, `WheelFocus` for a combo box. The remaining `NoFocus` controls are intentional
input helpers: virtual/scientific/calculator keypad buttons and unit-field steppers must leave the
caret in the field they type into. The Notes toolbar is deliberately different: its formatting and
snippet controls are Tab-reachable, with named actions, so keyboard users can reach them without
using a pointer. The first version of `Accessibility::nameControls` tried to "repair" every opt-out
by forcing `StrongFocus`, which would have broken typing into a field and then clicking an input key —
the bug it was supposed to fix, in reverse.

**What is guarded instead:** every page that has controls at all has at least one the keyboard can
reach, and the number of controls that opt out is printed by the test so that a growing number of
them is visible rather than silently accepted.

**Pinned by** `everyInteractiveControlIsNamedAndReachable`, which walks every page of the real
window and reports the class, object name and page of anything a screen reader would announce with
no name.

### 3. Deleting a saved run was one click and irreversible

`Delete selected` and `Clear all` destroyed runs on the dashboard immediately, with no undo and no
question — the worst combination in the application. A misclick cost the student their measurements.

**Fixed.** Both ask first, in a bar inside the activity panel rather than a modal dialog: a modal
covers the row being deleted and has to be dismissed before the student can look at what they are
about to lose, and it steals focus from the panel. The bar names the action, says it cannot be
undone, focuses the answer rather than nothing, and cancels itself if the selection or the log
changes under it. `Delete selected` keeps its caption in the bar, so the second click is the same
decision the first one was.

**Pinned by** `dashboardComparesAndDeletesSavedRuns`: the first click deletes nothing, cancelling
keeps the run, confirming deletes it, and `Clear all` asks too and says how much is at stake.

### 4. Long writes showed no sign of work

Exporting a workbook, rendering a 2400 px diagram, collecting the diagnostic report and backing up
the user database all run on the GUI thread. Until this pass, the window looked idle while they
ran: no cursor, no message, no disabled control — so the natural reaction was a second click, which
started the work again.

**Fixed.** `src/ui/Busy.cpp` is a scope that raises the wait cursor, disables the control that
started the work and asks Qt to repaint once, then restores all three as it unwinds — including on
the early returns that make up most of an export's error paths. An idle interface reports
`Busy::depth() == 0`.

**Pinned by** `longWritesAnnounceThemselvesWithAWaitState`, which drives the scope directly and
asserts the cursor, the disabled control and the restoration.

### 5. Contrast: fourteen pairs below their floor, five palettes affected

Measured before the change, on the shipped palettes: `yellow`/`accentAmber` on a card at 2.49:1
(Catppuccin Latte) and 2.98:1 (Solarized Light); `aqua` on a card at 2.93:1; `lime` on the canvas
at 2.62:1; the chart grid at 1.00:1 (Solarized Light — an invisible grid); `red` on a card at
2.46:1 (Nord Dark); `error` on its own tint at 2.27:1 (Nord Dark); `accentPrimary` as text at
3.41:1 (Solarized Light); Solarized Light's sidebar secondary text at 3.64:1; every placeholder in
every palette.

**Fixed without editing a single shipped colour.** The loader derives the colour a role needs when
the published one is too dim for it, and hands the stored colour back untouched when it already
passes — so the palettes remain exactly what their authors published. See `docs/THEMES.md` for the
full table, the floors and the derivation rule.

**Pinned by** the role matrix in `tests/test_ui.cpp`: 40 role/surface pairs measured across the
supported palettes, plus a coverage guard that fails when a palette grows a colour key no role measures.

### 6. The contrast test could not see most of the interface

The old check measured body text and a fixed `canvasPairs` list. Charts, diagrams, status glyphs,
links, placeholders, hover labels and disabled text were unmeasured, which is how finding 5 shipped.

**Fixed** by replacing the list with the role matrix above and by accounting for all 41 palette
keys: each one is measured as an ink, used as a surface, or declared a state-only colour with a
written reason.

### 7. Progress tracks and inline confirmation alignment

The desktop application currently has no EXP/experience mechanic and does not instantiate a
`QProgressBar`. The existing dashboard bar is a destructive-action confirmation, not an experience or
progress meter; that confirmation keeps its rounded, borderless surface and message/actions in separate
layout-managed rows. The shared stylesheet also provides a dormant, theme-token-based `QProgressBar`
rule for future use: a 10 px bordered capsule track, an inset accent fill, and a sibling-label convention
so text does not float over the fill. Slider grooves now use a 6 px inset rail with a 16 px ring thumb;
scrollbars use 12 px tracks with inset, high-contrast capsule handles and accent hover/pressed feedback.

The old single-row layout forced a wrapped warning to compete with two buttons in the narrow
activity column; the regression test `dashboardComparesAndDeletesSavedRuns` now checks that the
message, action row and buttons remain inside the bar, do not overlap, and stay contained
at the window's 1080 × 700 minimum size. `ui_tests` checks the theme tokens and border/radius rules.
Offscreen application-smoke steps now set `QT_FATAL_WARNINGS=1`, so Qt warnings abort the run rather
than disappearing in captured stderr; review the CI logs when those jobs run. These are layout and
style regressions; rendered screenshot review is still separate, and no fresh post-change captures
have been reviewed in this environment.

### 8. Results panels ended at inconsistent heights

The experiment pages used different right-column weights: some Results panels stopped after their
content, detached notices and captions appeared below them, and other pages split the remaining
height between a Results panel and an empty stretch. The attached examples show the resulting abrupt
panel edge or unused dark column space.

**Fixed in source.** Every experiment now uses the same Controls / Diagram / Results order: controls
on the left and Results on the right in LTR, mirrored in RTL. Control fields scroll in the shared
panel while Calculate, Send to Notes and Reset remain in a fixed footer. All Results panels use the
same title, `RegisterView` answer hierarchy, body spacing and full-height surface; notices and
captions stay inside. Calculations and register contents are unchanged.
**Pinned by** `experimentPagesShareTheSameControlComponents`,
`experimentResultsPanelsUseTheFullHeightSharedTemplate`, and the common action-row checks in
`allTwelveExperimentsShareLayoutAndSendToNotes`. In the prior Qt-enabled audit worktree, the
interaction suite ran and all 23 CTest checks passed. That result is not current-revision verification;
the fresh screenshot comparison still fails against the tracked set. Regenerate and review the
missing/changed baselines on the Ubuntu 24.04 runner before sign-off.

### 9. Cohesive visual system and experiment controls

The app-wide visual refresh uses one typography and spacing language while retaining all 16 database
palette records and their primary/amber identities. Appearance offers fourteen regular choices;
Nord colors are mirrored in the Equation Lab-unlocked Nour Elan variants, and legacy Nord IDs remain
loadable for saved settings. The sidebar, application mark, selected navigation state, panels, inputs,
segmented modes, menus, lists, tables and result surfaces now share
consistent rounded geometry and palette-aware hierarchy. The window and sidebar branding use the
bundled aperture icon, tinted from the active theme. Experiment labels are quieter than primary
actions, metadata and kicker labels have a 10 px minimum, button and selection text use
contrast-adjusted foregrounds for each accent state, and selected rows use the text-contrast role on
translucent tints. The Equation Lab current-line wash is capped at 40/255 alpha and tested with body
text at 4.5:1. Resting, hover and pressed accent marks are checked at 3:1 on plain and tinted surfaces;
numeric fields retain their monospace treatment. Bars now share the same token-driven
language: sliders and progress use inset rounded tracks with a contrast-checked accent fill and handle;
navigation, segmented modes, tabs and toolbar actions use
consistent capsule geometry and explicit active/pressed states; scrollbars have roomier tracks and
higher-contrast rounded handles; and the 40 px status strip uses a raised surface with compact message
pills. The expanded sidebar has a themed active rail, brand divider, session-count badge and mirrored
edge separator; the collapsed icon rail keeps its own selected marker. Stored palette colors are
unchanged; the new surfaces and states resolve through each theme's existing tokens. No experiment
ranges, defaults, calculations or domain-control logic changed; control fields now scroll independently
of the shared sticky action footer.

`tests/test_ui.cpp` pins the resolved theme tokens and geometry for sliders, progress, both scrollbar
directions, navigation, segmented modes, toolbars, tabs, panel headers, sticky footers and status
messages. `tests/test_interaction.cpp` checks that the themed application mark is present. The prior
Qt-enabled audit worktree reported passing build/runtime tests; the exact merged revision still needs
Qt-enabled CI validation and visual review in English/Arabic and light/dark palettes.

### 10. Tooltip inventory: a missing direct tooltip is only a candidate

An initial live pass over pages 0–18 found 230 visible controls with no tooltip attached directly
to that widget. That count was a candidate inventory, not a defect count. The numeric `QLineEdit`s are children of `UnitField`s:
the field is already associated with its visible caption and its parent carries the field-specific
physics hint. Adding the same paragraph to every child would duplicate help. Text-labelled buttons,
checkboxes and mode toggles already say what they do; native scrollbars have standard Qt semantics
and do not need bespoke instructions.

**Fixed the actual gaps.** The icon-only formula pager arrows now have localized names and tooltips;
unit-field increment/decrement arrows say and announce which way the value changes. The solver's
chapter selector now identifies the formula filter instead of inheriting the generic section name.
The export filename field now has its visible label wired as a buddy, a unit-aware accessible name
that follows `.xls`/`.csv`, and a localized format-extension hint. The calculator expression editor now has an
explicit accessible name and explains Enter/equals evaluation and keypad insertion. The shared Save
button also identifies the session-saving action. These are tested in
`calculatorExpressionInputHasLocalizedGuidance`, `iconOnlyControlsHaveLocalizedTooltipsAndNames`,
and `chapterFilterIsLocalized`, including a live switch to Arabic; the general all-controls test
continues to check the actual `QAccessible` names. The catalog audit confirms the
new guidance strings are present in the Arabic catalog.

## Deliberately left open

- **A screen reader has never been run against the application.** Orca on Linux and Narrator on
  Windows are the only way to know whether a name reads well rather than merely existing. The
  automatic check proves that a name exists and mentions the right words; it cannot prove the
  sentence is pleasant. This needs a human with a screen reader.
- **The Arabic catalogue needs a fluent reader.** The new content and tooltip/accessibility strings
  in the audit worktree follow the existing glossary (`docs/ARABIC_GLOSSARY.md`) and use formal MSA,
  but have not been reviewed by a native speaker.
- **Spacing tokens cover layout rhythm; stylesheet geometry remains explicit.** Shared C++ shell,
  component and experiment layout gaps/insets now use `UiSpace` through `ThemeManager::space()`;
  `tests/test_ui.cpp` checks that the vocabulary scales at 125%. Component-specific padding and
  control geometry remain pixel declarations in the centralized QSS, which `ThemeManager` scales
  before applying. Replacing those declarations with stylesheet placeholders is a separate cleanup;
  visual review at 100%, 125% and 150% is still open.
- **Dense chart and canvas annotations remain intentionally smaller than UI labels.** The shared QSS
  has no text below 10 px, but plot axes use a 9 px scaled font and some optical-diagram annotations
  use 8–9 px to fit beside rays and measurements. Review them at 100%, 125% and 150% before changing
  their drawing bounds; there is no fresh rendered capture to confirm the trade-off.
- **Forced-colors / high-contrast mode** is untested. Qt maps its palette into the system colours,
  so the risk is that a derived colour loses the contrast the matrix proves; verifying it needs a
  Windows or GNOME high-contrast session.
- **Solarized body text:** the published pairs measured 4.11:1 and 4.13:1 on a card. The loader now
  adjusts the displayed body ink toward the 4.5:1 target without changing the stored palette, and
  `tests/test_ui.cpp` enforces that floor on the loaded theme roles. The Qt contrast test passed in
  CI on base commit `824654b`; it has not been run locally against this working-tree patch. A rendered
  review of both Solarized variants is still needed.
- **Hover and pressed fills are not derived.** Several palettes give a control the same colour at
  rest and under the pointer. That is a palette choice, not a contrast failure, and forcing a
  difference would be a redesign of somebody else's palette.

## Review of the repository screenshots

This review covers the images in `docs/screenshots`, not screenshots attached by a user. They may
represent different application revisions, so the observations below need verification in a fresh
build at narrow and wide sizes, with keyboard navigation, Arabic and high-DPI scaling.

- **Shell:** the sidebar now collapses to a 72 px icon rail, saving page width without removing
  navigation or settings. The window minimum width reclaims the same scaled width while collapsed,
  preserving the page's minimum usable area; expanding restores the Designer minimum. Icon-only
  controls keep full accessible names and translated tooltips, and the preference is stored under
  `ui/sidebarCollapsed`. `sidebarCollapsesIntoAnAccessiblePersistentIconRail` checks keyboard
  activation, LTR/RTL arrow direction, minimum-width changes and persistence; this has not been built
  or visually reviewed in this environment.
- **Dashboard:** the checked-in 1280×800 capture shows truncated category headings and cramped,
  fixed-width sidebars. The page now uses a full-width, vertically scrollable workspace: four featured
  experiments share one row on wide screens and reflow to two columns on compact screens; metrics stay
  compact, while history and session tools sit in a flexible lower workspace that stacks at narrow widths
  and mirrors in Arabic. The activity panel still disappears until a run exists, and the comparison
  controls now sit beside a wider chart. Kicker,
  title and description wrapping remains covered in Arabic, and the new dashboard-layout regressions
  pin the reflow and navigation; a fresh capture is still needed.
- **Michelson:** the circular fringe field lives in the lower Fringe Pattern panel (the bench diagram
  no longer carries a fringe inset). It scales with the panel area available, uses a denser sample and a
  wavelength-derived spectral fill, including a lifted violet/blue treatment for dark canvases.
  `michelsonCircularFringePatternScalesAndFollowsWavelength` checks the visible diameter and green-to-red
  hue change; render quality and overlap still need review in a fresh build.
- **Refraction and TIR:** the old capture shows the TIR explanation and trailing legend text running
  past the drawing edge. The canvases now reserve footer space, wrap the explanation, adaptively wrap
  the legend entries and keep ray labels inside the drawing bounds. `refractionAndTirAnnotationsStayInsideNarrowCanvases`
  checks English and Arabic renders at the minimum width. The canvas remains interactive; the existing
  drag tests must continue to pass so its ray hit area stays intact.
- **Study Hub:** the old capture shows truncated constants. The table now wraps cells, disables text
  elision and sizes rows to their contents; unambiguous numeric values are math-rendered. Their raw
  item text remains available for selection/accessibility but is visually transparent beneath the
  formula widget, preventing duplicate overlapping values. `studyHubBrewsterConstantsDoNotDoublePaintTheirValues`
  covers that regression; Arabic shaping and screen-reader selection still need review.
- **Calculator:** the old capture shows dense, small keypad labels. The keypad now uses 36 px targets
  at 100% scale (capped at 45 px for larger text scales) with larger key labels. The existing
  `calculatorHasACompactScientificKeypadAndHistory` regression check covers the sizing and behavior;
  the layout still needs visual review at 100%, 125% and 150% scale.
- **Notes:** the toolbar is now a single-row, horizontally scrollable strip: common symbols stay
  visible, while the full symbol set, functions and heading levels are grouped in keyboard-focusable
  menus. At workspace widths below 900 scaled pixels, Split reflows from side-by-side to stacked
  editor/preview panes. `workspaceHasCompactAccessibleSnippetGroups`,
  `notesToolbarActionsCanBeUsedFromTheKeyboard`, and `notesSplitReflowsVerticallyWhenNarrow` cover the
  accessible controls and breakpoint; high-zoom and RTL visual review still needs a fresh build.
- **Equation Lab:** its scientific keyboard is now docked inside the source column rather than floating
  over the editor and extracted-variable table. `equationLabKeyboardStaysDockedBesideVariablesAtNarrowWidths`
  checks visible, usable, non-overlapping panes at 1280×800 and the collapsed-sidebar minimum, plus
  Escape closing the keyboard and returning focus to the editor; visual balance still needs review.

**Static screenshot inventory (not a fresh build):** all five checked-in PNGs have valid PNG headers;
four are 1280×800 and the Arabic Study Hub capture is 1920×1080. Their sizes range from 100,821 to
170,295 bytes, and README embeds all five with descriptive alt text. The existing captures visibly
confirm the Dashboard heading truncation and Refraction/TIR legend clipping, and show ellipsized
Study Hub constants. They are old pixels: they do not establish behavior on the current patch,
responsive widths, high-DPI, screen readers, or privacy in a release candidate. This static inventory
made no image changes; the working-tree baselines still need the separate runner-generated review
listed above.

The static Newton-rings guide is already vector geometry. The interactive interference field is a
sampled intensity image, not an SVG: it is now rendered at device pixel ratio, but sharpness and
performance must be verified on an actual high-DPI display. The SVG renderer uses the viewBox ratio
and the application font; verify Arabic glyph fallback and export on each supported platform.
A shared experiment aspect ratio is still open: interactive canvases currently derive mouse hit tests
from their widget dimensions, so changing only their painting rectangle would break dragging. Design
and test layout and coordinate mapping together rather than forcing a fixed size that clips controls.
