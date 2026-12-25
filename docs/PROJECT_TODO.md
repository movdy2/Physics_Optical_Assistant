# PHY104 Optical Assistant — Project To-Do

A roadmap of **open work only**. Remove a checkbox when its work is complete; Git history and `LESSONS.md` preserve the record. Numbered sections are stable, so gaps indicate closed sections. This list is not priority-ranked.

Important instructions for handling contributions and history:

Do not mention any AI agent, AI tool, or AI assistance anywhere — not in chat, not in commit messages, not in code comments, not in PR descriptions, not in documentation, and not on GitHub.

Treat all AI-generated work as if it were written by a human contributor / computer. Do not label it as AI.

Do not accept any commits that are attributed to or authored by an AI. If a commit is marked as AI-authored, reject it.

Remove all AI-related comments from the code and history.

Accept the merge, but present it as a normal summary — do not mention AI in the work. Accept the work itself.

Remove all AI traces from the git history and rebuild/rewrite the history so that no AI attribution remains.

The final result should read as ordinary human/computer work with no reference to AI anywhere.

## How to use this list

- Work within the section that matches the feature or dependency; use subsection headings to keep related tasks together.
- Each checkbox is an open deliverable. Split large tasks further when implementation begins, and keep tests/review requirements with the related feature.
- Tags identify the primary kind of work or dependency, not its priority.
- When new notes are supplied, group them under the relevant workstream, preserve the requested intent, and turn them into small, verifiable checkboxes.

### Tags

- `[CODE]` — implementation or documentation changes in this repository.
- `[TEST]` — automated tests or regression coverage.
- `[REVIEW]` — scientific, visual, accessibility, or manual verification.
- `[HUMAN]` — requires a language reviewer or other external subject-matter expert.
- `[PLANNING]` — prioritization or scoping before implementation.
- `[ADMIN]` — requires GitHub/repository permissions.
- `[PLATFORM]` — requires a clean machine, platform-specific environment, or installed build dependencies.
- `[RELEASE]` — release acceptance gate.

## 2. Arabic localization and scientific language

### Language and terminology review

- [ ] [HUMAN] Have a fluent scientific-Arabic reviewer check screens, dialogs, menus, tooltips, validation messages, and experiment explanations.
- [ ] [HUMAN] Review Arabic terminology for consistency and scientific correctness.
- [ ] [REVIEW] Review RTL screenshots, punctuation, mixed Arabic/Latin equations, numeric entry, accessibility labels, and clipping at common window sizes.
- [ ] [REVIEW] Keep equations, symbols, units, and standard notation readable and consistent; use Arabic prose where appropriate.

## 3. README and GitHub project landing page

### README and repository metadata

- [ ] [HUMAN] Have a native speaker proofread the Arabic README; keep project naming, links, and release details current.
- [ ] [ADMIN] Update the GitHub repository description, topics, About links, and release links. This needs a repository admin: an automated `gh repo edit` attempt returned HTTP 403 (“Resource not accessible by integration”). Ready-to-run form:
  `gh repo edit movdy2/Physics_Optical_Assistant --description "PHY104 Optical Assistant — a free, offline optics lab & study companion (C++20 / Qt 6, Windows & Linux) with interactive wave/geometric-optics experiments, a formula solver and a full Arabic RTL interface." --add-topic qt6 --add-topic cpp20 --add-topic optics --add-topic wave-optics --add-topic interference --add-topic diffraction --add-topic polarization --add-topic simulation`
- [ ] [ADMIN] Apply suggested topics to complement the existing `cpp-programming`, `physics`, and `physics-simulation`: `optics`, `education`, `qt6`, `cpp20`, `arabic`, `rtl`, and `desktop-application`.

## 5. Experiments and scientific validation

### Planning, physics, and consistency

- [ ] [PLANNING] Prioritize experiment additions by curriculum relevance and learning value; implement one experiment at a time with clear inputs, visualization, explanations, and report/export support. See `EXPERIMENT_PROPOSALS.md` for proposals and source-checked assumptions.
- [ ] [REVIEW] Independently validate existing and new experiment calculations, the formula solver, and reports. Check equations, units, signs, angle conventions, assumptions, input limits, and boundary/limiting cases against trusted sources or independent derivations.
- [ ] [CODE] Document model limitations, correct confirmed physics errors, and add regression tests before release.
- [ ] [CODE] Where an experiment result is currently only a number, add a concise plain-language explanation of what it means, the equation and units behind it, and key assumptions/limits; keep that explanation consistent in Notes and reports/exports.
- [ ] [TEST] Add unit, regression, and interaction tests for each new experiment, including invalid inputs and limiting cases.
- [ ] [REVIEW] Trace representative inputs end to end through field/slider, diagram, plot, result, Notes, and export; verify values, units, and uncertainties stay synchronized. Keep experiment controls, plots, diagrams, reports, and terminology consistent across the app.

### Full experiment-page rebuild

- [ ] [CODE] Rebuild all twelve experiment pages, including page-specific workflows and calculations, using the approved staged scope in `docs/EXPERIMENT_PAGE_REBUILD.md`.
- [ ] [TEST] Establish old-to-new behavior parity for each page: physics, validation, uncertainty, state, interaction, Notes, Report, and export.
- [ ] [REVIEW] Review every rebuilt page in compact/wide layouts, supported themes, and English/Arabic RTL on a Qt-enabled build.
- [CODE] Provide the same four primary actions on every experiment page: Calculate, Stop, Send to Notes, and Reset Parameters. Keep each action's state and behavior appropriate to the experiment (for example, Stop is disabled while motion is idle).
- [TEST] Verify those actions across all experiment pages, including calculation, active/stopped motion, Notes transfer, resets, and compact/wide layouts.

### Standalone graphing and experiment-data tools

- [ ] [PLANNING] Inventory experiment-page graphs and define how measured/simulated data, units, uncertainties, and labels will be passed to a shared graphing workspace.
- [ ] [CODE] Add a standalone Graphing Tools page that can graph data from experiments and create custom graphs while preserving data units and labels.
- [ ] [CODE] Move graph-generation workflows out of individual experiment pages; remove inline graph panels only after the new tool supports the needed graph/data workflows.
- [ ] [TEST] Verify standalone plots against the source experiment data and cover custom series, axes, and units.

### Experiment-specific follow-up from screenshot reviews

#### Thick Lens & Aberration

- [ ] [REVIEW] Verify lens shape, radius signs, ray diagram, focal length, and convergence status stay synchronized; check thick-lens formulas against known examples.
- [ ] [REVIEW] Visually review lens/ray visibility, labels, zoom/pan, and scale/not-to-scale indication across supported window sizes.

#### Diffraction Grating

- [ ] [REVIEW] Verify line-density-to-spacing conversion, angular separation, allowed-order count, incidence convention, and consistency between table, diagram, graph, and results.
- [ ] [REVIEW] Visually confirm the implemented λ₂ fan and angular-screen bars remain distinct from λ₁ on the Transmission and Orders tabs, including when one wavelength has no propagating order; automated color/allowed-order checks already exist.

#### Polarization lab and wave plates

- [ ] [PLANNING] Scope a small polarization lab that extends the existing Malus' law and Brewster-angle workflows, including plate orientation and learning outcomes.
- [CODE] Add quarter-wave and half-wave plates and visualize their effects on linear, circular, and elliptical polarization; connect the plate workflow to Malus and Brewster experiments where appropriate.
- [CODE] Animate Malus' law so analyzer-angle changes visibly demonstrate polarization and intensity changes; synchronize the animation with the controls and results, and provide clear Stop behavior.
- [TEST] Cover representative plate/orientation cases, polarization-state transformations, and Malus-animation transitions.
- [ ] [REVIEW] Independently check the plate and Malus-law behavior against standard polarization equations.

#### Newton's Rings

- [CODE] Rebuild the Newton's Rings experiment visualization from scratch as a clear concentric-ring fringe pattern.
- [CODE] Show the plano-convex lens over a thin, flat glass plate and depict the thin film/gap where the rings form.
- add  on the rings a split screen on the grpah screen  and make it  use  it show   diamter
- ![Uploading Screenshot_20261225_044405.png…]()

- add ring type
- add glass plate under the concave glass
- make change the index n
- [TEST] Verify that the Newton's Rings view and the shared fringe-pattern view render matching rings from consistent data/radii.
- [ ] [REVIEW] Check the apparatus and fringe pattern against a validated Newton's-rings setup and limiting cases.

#### Michelson Interferometry placement

- [ ] [PLANNING] Confirm the intended split-screen destination and navigation behavior before moving Michelson Interferometry.
- [ ] [CODE] Remove Michelson Interferometry from the main Experiments screen and keep it available in the approved split-screen location.
- [ ] [TEST] Verify navigation, saved state, calculations, Notes, and reports remain available after the move.

## 6. UI/UX and GUI quality

### App-wide layout, accessibility, and visual review

- [ ] [REVIEW] Review navigation, forms, focus, validation, results, notes, and export flows. Treat prior audit/CI results as historical evidence, not verification of a new patch.
- [ ] [TEST] Test keyboard focus order beyond the sidebar, result reading, dark/light palettes, forced-colors mode, and screen-reader announcements.
- [ ] [CODE] Refine page hierarchy, typography, spacing, labels, control sizing, action clarity, resizable layouts, and loading/empty/success/error feedback.
- [ ] [REVIEW] Review fresh captures of the reported dead-space, Young’s double-slit, Michelson, and Malus screens at common window sizes; verify each experiment canvas/chart uses its allotted viewport without dead gutters, clipping, or apparatus/fringe-field overlap. Adjust only pages that still fail the fresh visual check; an expanding size policy alone is not proof.
- [ ] [REVIEW] Preserve keyboard and screen-reader access; verify English and Arabic RTL.
- [ ] [REVIEW] Review every supported theme, including semantic colors and hover/pressed/selected/focus/disabled/success/warning/error/link/chart states. Preserve palette identity; update contrast/state tests, `docs/THEMES.md`, and reviewed screenshots.
- [ ] [REVIEW] Audit supported minimum and standard window sizes, 125–150% scale, and Arabic RTL. Check clipping, truncation, overlays, focus, touch targets, and chart/diagram labels; add focused regression tests for confirmed defects.
- [ ] [REVIEW] Walk through input → validation → result → notes → export. Inspect Dashboard, Notes, calculator, and dense controls in fresh captures; ensure labels/units, axes, actions, focus, and feedback are clear.
- [ ] [REVIEW] Verify older observations in `docs/UI_AUDIT.md` against a fresh build. Recheck Dashboard headings, Refraction/TIR legend, Study Hub constants, empty states, draggable-ray targets, Calculator keypad/scrolling, and Notes toolbar/split view in compact/wide captures and English/Arabic.
- [ ] [REVIEW] Visually review the docked Equation Lab keyboard at 1280×800 and collapsed-sidebar minimum size. Confirm usable editor/variable-table heights and Escape focus restoration; consider a resizable dock only if review shows need.
- [ ] [REVIEW] Visually review sidebar hierarchy, expanded/collapsed states, selected/hover/focus, footer/status, LTR/RTL, light/dark, and high-DPI behavior; confirm 224 px expanded width and 1080×700 expanded minimum.
- [ ] [REVIEW] Visually review Solarized body-text ink in both palettes; verify readability before release.

### Main screen, navigation, and Dashboard

- [ ] [CODE] Remove the visible “Page ” prefix from left-sidebar labels while preserving clear accessible names and translations.
- [CODE] Change main-screen branding from “PHY 104” to “PhysicsOpticalAssistant” consistently in visible brand text, the window title, and accessible metadata.
- [ ] [PLANNING] Define what starting a new session means and what happens to active or unsaved work.
- [ ] [CODE] Add a Dashboard “New Session” action that follows the agreed behavior and warns before discarding unsaved work.
- [ ] [TEST] Cover new-session navigation, reset/save behavior, and protection of unsaved work.

### Shared bars and iconography

- [ ] [PLANNING] Identify which app-wide “bars” need rebuilding (for example, navigation, action/tool, status, or progress bars) and specify the intended scope.
- [ ] [CODE] Rebuild the identified bars with consistent theme-aware styling, responsive behavior, and keyboard/screen-reader access.
- [ ] [PLANNING] Confirm which icon is meant by the request to restore the older, simpler SVG style.
- [ ] [CODE] Use the approved simple SVG icon, keep it vector-scalable, and tint it from the active theme.
- [ ] [REVIEW] Check the updated bars and icon at compact/wide sizes, in light/dark themes, and in English/Arabic RTL.

### Study Hub

- [ ] [TEST] Test all tabs, long titles/equations/constants, window sizes, and unintended scrolling.

### Formula Solver

- [ ] [TEST] Build and run focused Formula Solver/data tests for field sizing, action hierarchy, localized inline validation and formula descriptions, consistent placeholders, selected-unit conversion, TIR/one-sided graph warnings, and equation-to-field symbol alignment.
- [ ] [REVIEW] After a Qt build is available, visually verify the equation graph’s axis units, color-matched left/right line swatches, and highlighted solution intersection at compact and wide sizes; confirm singular or unsupported cases show a useful explanation instead of a misleading graph, and adjust any unclear presentation found.

### Equation Lab

- [ ] [TEST] Test symbol insertion, edits, values, calculations, keyboard transitions, layouts, and hand-calculated cases.

### Notes formula insertion

- [ ] [REVIEW] Compare the Notes formula-insertion button with Equation Lab's Formulas button for appearance, available formulas, labels, and insertion behavior; align any remaining differences.
- [TEST] Verify formula insertion works consistently in both workspaces and preserves the expected Markdown/LaTeX representation.

### Calculator

- [ ] [PLANNING] Define the advanced calculator capabilities and workflows before rebuilding the form.
- [ ] [CODE] Rebuild the calculator form from scratch around the approved scope while preserving correct calculations, accessible/localized controls, and keyboard support.
- [ ] [TEST] Cover the expanded calculator workflows, validation/errors, keyboard interaction, and representative hand-calculated cases.

### Help and Student Guide

- [ ] [CODE] Render equations in Help pop-ups with LaTeX and retain an accessible text equivalent.
- [CODE] Provide an English Student Guide alongside the other language version and make the correct version available through language selection.
- [ ] [HUMAN] Proofread the English Student Guide for clarity and scientific accuracy.

### Audio feedback

- [ ] [CODE] Replace/refine the item-move sound effect with the approved movement cue while respecting the existing mute and volume settings.
- [ ] [TEST] Verify the movement cue is triggered by actual item movement and not by unrelated actions.

### Themes

- [ ] [REVIEW] Visually review Nord, Nour Elan, and Solarized body text, charts, and experiment-object colors in both variants. Confirm the foregrounds suit each palette rather than defaulting to yellow, diagram strokes stay theme-aware, and no whole-screen color filter is used; automated contrast checks already cover the semantic roles.
- [CODE] Display the requested theme family as “Nour Elan” in Settings and related user-facing text, not “Nou Elan”; preserve stable internal IDs and aliases unless a migration is deliberately planned.
- [ ] [PLANNING] Decide whether Solarized needs a separate hidden replacement and how its saved IDs should migrate before retiring its menu choice or database row.
- [ ] [TEST] Ensure switching themes updates the entire app; test the replacement palettes and all semantic states.

## 8. Packaging and operating systems

### Package maintenance and clean-machine checks

- [ ] [PLATFORM] **Nix:** maintain flake/package definitions; verify reproducible build/run instructions, runtime assets, and real desktop integration on x86_64/aarch64.
- [ ] [PLATFORM] **Arch:** maintain PKGBUILD/source metadata; verify dependencies, install paths, desktop entry, and clean package build/install.
- [ ] [PLATFORM] **Flatpak:** verify launcher, display, file dialogs, portals, and desktop integration on a real system; offscreen launch is not sufficient.
- [ ] [PLATFORM] **Windows:** verify installer and portable package startup on a clean Windows machine, plus install/reinstall/uninstall behavior.
- [ ] [CODE] Keep package metadata and supported-version claims consistent with CMake, Qt requirements, release notes, and README.
- [ ] [TEST] Run relevant package smoke tests in CI and report platform limitations accurately.

## 9. Release screenshots

### Capture and review

- [ ] [PLATFORM] Capture screenshots from the final release-candidate build, not mockups.
- [ ] [CODE] Refresh README cover and representative English/Arabic, experiment, notes, and calculator images.
- [ ] [REVIEW] Review image quality, theme consistency, RTL, privacy, file size, and descriptive alt text.

## 11. Sustainable project growth

### Discoverability and feedback

- [ ] [CODE] Improve discoverability with an accurate README, useful releases/screenshots, and complete installation instructions.
- [ ] [HUMAN] Invite feedback from PHY104 students, instructors, and physics educators; convert recurring needs into scoped issues.
- [ ] [REVIEW] Share releases in relevant communities without spam or artificial engagement.

## 12. Repository review findings

### Release-candidate Qt tests and screenshot review

- [ ] [PLATFORM] Run Qt-backed data/UI/interaction tests and review screenshots on the exact release candidate. Passing tests on this working branch do not certify later changes or release-candidate visuals.

### Release platform verification

- [ ] [PLATFORM] Verify Windows release artifacts and startup on a clean Windows machine.
- [ ] [PLATFORM] Verify Nix CI and desktop integration on a real system.
- [ ] [PLATFORM] Verify Flatpak desktop integration using `packaging/flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml`; record results in packaging docs.

### Publishing verification

- [ ] [ADMIN] Verify GitHub Pages settings and published site in a real browser. CI passed, but available GitHub integration returned 404 for the Pages API.

## Definition of done for a release

- [ ] [RELEASE] Data migration is tested and user data is protected.
- [ ] [RELEASE] Physics changes have documented assumptions and passing regression tests.
- [ ] [RELEASE] English and Arabic interfaces are reviewed in LTR and RTL.
- [ ] [RELEASE] Themes meet readability and contrast expectations.
- [ ] [RELEASE] Supported platform packages build and launch; desktop integration limitations are recorded.
- [ ] [RELEASE] README, repository landing page, release notes, and screenshots describe the shipped version accurately.
- [ ] [RELEASE] No known critical UI/UX issue or unreviewed file removal remains.
- [ ] [RELEASE] App builds and runs without known errors or regressions.
