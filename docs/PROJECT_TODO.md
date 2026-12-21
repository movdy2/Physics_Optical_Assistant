# PHY104 Optical Assistant — Project To-Do

A practical roadmap of **open work only**. Remove items when completed; Git history and `LESSONS.md` preserve the record of resolved work. Section numbers are stable; gaps indicate closed sections. Start with §12 for concrete repository-review findings, then work through the broader quality and release sections.

## 2. Arabic localization and scientific language

- [ ] Have a fluent scientific-Arabic reviewer check screens, dialogs, menus, tooltips, validation messages, and experiment explanations.
- [ ] Review Arabic terminology for consistency and scientific correctness.
- [ ] Review RTL screenshots, punctuation, mixed Arabic/Latin equations, numeric entry, accessibility labels, and clipping at common window sizes.
- [ ] Keep equations, symbols, units, and standard notation readable and consistent; use Arabic prose where appropriate.

## 3. README and GitHub project landing page

- [ ] Have a native speaker proofread the Arabic README; keep project naming, links, and release details current.
- [ ] Update the GitHub repository description, topics, About links, and release links.
- [ ] Suggested description: “Free, offline optics lab and study companion for PHY104 — 12 interactive experiments, a 62-formula solver, notes with LaTeX, PDF/Excel export, English and Arabic RTL. C++20 + Qt 6.”
- [ ] Suggested topics: `physics`, `optics`, `education`, `qt6`, `cpp20`, `arabic`, `rtl`, `physics-simulation`, `desktop-application`.
- [ ] Repository metadata must be edited by a person in repository settings if the integration continues returning HTTP 403.

## 5. Experiments and scientific validation

- [ ] Prioritize experiment additions by curriculum relevance and learning value; implement one experiment at a time with clear inputs, visualization, explanations, and report/export support. See `EXPERIMENT_PROPOSALS.md` for proposals and source-checked assumptions.
- [ ] Independently validate existing and new experiment calculations, the formula solver, and reports. Check equations, units, signs, angle conventions, assumptions, input limits, and boundary/limiting cases against trusted sources or independent derivations.
- [ ] Document model limitations, correct confirmed physics errors, and add regression tests before release.
- [ ] Add unit, regression, and interaction tests for each new experiment, including invalid inputs and limiting cases.
- [ ] Review the spherical-surface experiment for chart/schematic clarity, keyboard and screen-reader usability, Arabic/RTL, and independent scientific accuracy. Qt interaction/export review remains open if no Qt-equipped environment is available.
- [ ] Keep experiment controls, plots, diagrams, reports, and terminology consistent across the app.

### Experiment-specific follow-up from screenshot reviews

#### Thin-Film Interference
- [ ] Ensure the selected Colours mode, dominant wavelength, reflected spectrum, and swatch agree; resolve the observed 570 nm versus pale-swatch mismatch.
- [ ] Verify phase reversals at both film boundaries and consistent reflection/transmission phase and energy conventions.
- [ ] State assumptions, including incidence, coherence, and treatment of multiple internal reflections.
- [ ] Improve ray, layer, thickness, refractive-index, boundary, and phase-reversal labels.
- [ ] Improve spectrum axes, wavelength marker, reflectance readout, and swatch size; explain how a dominant wavelength is selected when the spectrum has broad or multiple peaks.
- [ ] Ensure Reflection, Transmission, and Colours modes have clear selected states; improve controls/presets/uncertainty layout and action feedback.
- [ ] Test phase-reversal cases and visible wavelengths/thicknesses; confirm diagram, plot, results, and color agree.

#### Thick Lens & Aberration
- [ ] Fix the observed mismatch between the “Biconvex · converging” control and “BICONCAVE (DIVERGING)” diagram/result.
- [ ] Verify lens shape, radius signs, ray diagram, focal length, and convergence status stay synchronized; check thick-lens formulas against known examples.
- [ ] Define principal-plane references and units; improve lens/ray visibility, labels, zoom/pan, and scale/not-to-scale indication.
- [ ] Improve graph axes, curve explanation, current-point marker, limits, and live updates.
- [ ] Make controls accessible while scrolling; synchronize sliders/numeric inputs and clarify radius signs/ranges.
- [ ] Test supported lens types and parameter changes; compare against hand-calculated examples.

#### Michelson Interferometry
- [ ] Check that mirror shift, round-trip path difference, phase, fringe count, intensity, and graph marker use the same reference and sign convention. Investigate the screenshot discrepancy between nonzero mirror shift and a marker near zero.
- [ ] Clearly distinguish mirror displacement from round-trip optical path change; explain the refractive-index effect.
- [ ] Improve graph position marker, displacement/intensity readout, axis units/range, and zoom for individual fringes.
- [ ] Improve beam-splitter, mirrors, compensator, detector, beam-path labels, and detector fringe response; identify schematic/not-to-scale elements.
- [ ] Improve controls, presets, uncertainty explanations, and action feedback.
- [ ] Test positive/negative/zero movement and several wavelengths/refractive indices; compare phase, intensity, and fringe count with independent calculations.

#### Diffraction Grating
- [ ] Clarify whether the second-wavelength field is off; the screenshot displayed 263 nm beside “0 = off.”
- [ ] Verify line-density-to-spacing conversion, angular separation, allowed-order count, incidence convention, and consistency between table, diagram, graph, and results.
- [ ] Explain order capacity `d/λ` and make selected order clear everywhere.
- [ ] Investigate the duplicate Measurement Uncertainties control; group and clarify right-panel controls and units/ranges.
- [ ] Improve ray fan/angle/order labels and angular-screen distinction; keep graph readable as order count changes.
- [ ] Test propagation limits, normal/oblique incidence, one/two wavelengths, and invalid inverse-trigonometric domains.

#### Single-Slit Diffraction
- [ ] Clarify or hide the “Second slit · d” control when it is not relevant to the single-slit model; explain the Envelope tab.
- [ ] Improve slit/screen/axis/minimum labels and make the central maximum width clear. Ensure scale matches parameters or mark the drawing schematic.
- [ ] Improve graph angle range/units and mark central maximum and first minima; provide a useful adjustable range for side lobes.
- [ ] Explain Incident Wave, Intensity Scale, and Geometry Model options; synchronize numeric inputs, sliders, and units.
- [ ] Validate `a sin θ = λ`, screen-width geometry, normalized intensity, and side-lobe locations.
- [ ] Test parameter variations and edge cases where the first minimum cannot occur on screen.

## 6. UI/UX and GUI quality

- [ ] Review navigation, forms, focus, validation, results, notes, and export flows. Treat prior audit/CI results as historical evidence, not verification of a new patch.
- [ ] Test keyboard focus order beyond the sidebar, result reading, dark/light palettes, forced-colors mode, and screen-reader announcements.
- [ ] Refine page hierarchy, typography, spacing, labels, control sizing, action clarity, resizable layouts, and loading/empty/success/error feedback.
- [ ] Preserve keyboard and screen-reader access; verify English and Arabic RTL.
- [ ] Review all 16 database themes and two hidden Nour El Ain variants, including semantic colors and hover/pressed/selected/focus/disabled/success/warning/error/link/chart states. Preserve palette identity; update contrast/state tests, `docs/THEMES.md`, and reviewed screenshots.
- [ ] Audit supported minimum and standard window sizes, 125–150% scale, and Arabic RTL. Check clipping, truncation, overlays, focus, touch targets, and chart/diagram labels; add focused regression tests for confirmed defects.
- [ ] Walk through input → validation → result → notes → export. Inspect Dashboard, Notes, calculator, and dense controls in fresh captures; ensure labels/units, axes, actions, focus, and feedback are clear.
- [ ] Verify older observations in `docs/UI_AUDIT.md` against a fresh build. Recheck Dashboard headings, Refraction/TIR legend, Study Hub constants, empty states, draggable-ray targets, Calculator keypad/scrolling, and Notes toolbar/split view in compact/wide captures and English/Arabic.
- [ ] Visually review the docked Equation Lab keyboard at 1280×800 and collapsed-sidebar minimum size. Confirm usable editor/variable-table heights and Escape focus restoration; consider a resizable dock only if review shows need.
- [ ] Visually review sidebar hierarchy, expanded/collapsed states, selected/hover/focus, footer/status, LTR/RTL, light/dark, and high-DPI behavior; confirm 224 px expanded width and 1080×700 expanded minimum.
- [ ] Visually review Solarized body-text ink in both palettes; verify readability before release.

### Study Hub
- [ ] Fix conflicting text in the constants section.
- [ ] Make Chapters, Notes, and Optical Setups tabs consistent in width, alignment, and selected state; improve page spacing and responsive behavior.
- [ ] Improve chapter list readability/selection and constants table name/value association.
- [ ] Improve study-material list readability; eliminate unintended horizontal scrolling and make search/filter easy to find.
- [ ] Improve selected-note heading/metadata, distinguish Key Points and Equations, and verify equation rendering.
- [ ] Improve setup list, diagram scale/labels, explanatory grouping, and Export PNG placement.
- [ ] Test all tabs, long titles/equations/constants, window sizes, and unintended scrolling.

### Formula Solver
- [ ] Remove Recent Formulas UI and functionality; use the space for easier formula browsing.
- [ ] Make the unknown explicit with a Solve-for selector or clear empty-field guidance; disable Solve until valid.
- [ ] Show the result prominently with unit, rearranged formula, substituted values, and steps.
- [ ] Standardize value/unit fields, placeholders, and inline validation; verify unit conversions.
- [ ] Add formula descriptions/categories, define symbols such as `ΔOPD`, and align equation symbols with field labels.
- [ ] Improve helper-text contrast, selected-formula state, and primary/secondary action hierarchy.

### Notes / Markdown editor
- [ ] Fix layout where content is compressed into a short block despite a large unused editor area; use space effectively and keep long notes readable.
- [ ] Improve separation of editor, toolbar, preview, and status; verify headings, lists, equations, and special symbols.
- [ ] Make Edit/Split/Preview states clear; ensure Split does not clip, Preview renders formatted Markdown, and scroll position is preserved.
- [ ] Make on-screen keyboard opening/closing stable: no covering/shrinking unexpectedly or leaving the page shifted.
- [ ] Improve toolbar spacing; insert formulas/symbols at the cursor; make title editable and save/unsaved status clear.
- [ ] Keep word/character/line counts accurate and readable; provide an empty-note prompt.
- [ ] Add all formulas from formula templates to Notes.
- [ ] Test long notes, all modes, keyboard transitions, scrolling, and window sizes.

### Keyboard
- [ ] Rebuild the on-screen keyboard from scratch and improve its appearance/usability.
- [ ] Improve key spacing, labels, press feedback, and category navigation (Greek symbols, operators, functions, variables).
- [ ] Preserve cursor/selection on insertion; test open/close, focus, and responsive behavior.

### Equation Lab
- [ ] Improve empty-editor example/placeholder, source-editor/keyboard balance, keyboard state, and line/column readability.
- [ ] Preserve cursor and selection across key insertion and category changes.
- [ ] Distinguish rendered equation from computed result; label units and update promptly.
- [ ] Give invalid LaTeX clear diagnostics and error position.
- [ ] Improve extracted-variable table; distinguish known/output values, permit direct editing, validate units, and match parsed symbols to equation symbols.
- [ ] Test symbol insertion, edits, values, calculations, keyboard transitions, layouts, and hand-calculated cases.

### Experiments controls and polarization
- [ ] Replace experiment checkbox controls with bars where requested; apply to Total Internal Reflection and other applicable experiments.
- [ ] Make applicable experiment lines draggable with the mouse.
- [ ] Include Brewster’s law and Malus’s law in polarization; update Malus’s law to use three polarizers.
- [ ] Remove the Surface Reflection experiment if still present.

### Themes
- [ ] Give each theme its own complete, independent palette; do not derive theme colors from Gruvbox.
- [ ] Ensure switching themes updates the entire app; test all themes and semantic states.

## 7. Architecture and design

- [ ] Keep architecture decisions and the architecture map in `docs/ARCHITECTURE.md` current when design changes.

## 8. Packaging and operating systems

- [ ] **Nix:** maintain flake/package definitions; verify reproducible build/run instructions, runtime assets, and real desktop integration on x86_64/aarch64.
- [ ] **Arch:** maintain PKGBUILD/source metadata; verify dependencies, install paths, desktop entry, and clean package build/install.
- [ ] **Flatpak:** verify launcher, display, file dialogs, portals, and desktop integration on a real system; offscreen launch is not sufficient.
- [ ] **Windows:** verify installer and portable package startup on a clean Windows machine, plus install/reinstall/uninstall behavior.
- [ ] Keep package metadata and supported-version claims consistent with CMake, Qt requirements, release notes, and README.
- [ ] Run relevant package smoke tests in CI and report platform limitations accurately.

## 9. Release screenshots

- [ ] Capture screenshots from the final release-candidate build, not mockups.
- [ ] Refresh README cover and representative English/Arabic, experiment, notes, and calculator images.
- [ ] Review image quality, theme consistency, RTL, privacy, file size, and descriptive alt text.

## 11. Sustainable project growth

- [ ] Improve discoverability with an accurate README, useful releases/screenshots, and complete installation instructions.
- [ ] Invite feedback from PHY104 students, instructors, and physics educators; convert recurring needs into scoped issues.
- [ ] Share releases in relevant communities without spam or artificial engagement.

## 12. Repository review findings

- [ ] Run remaining unit and Equation Lab regressions in an equipped Qt build environment. Locally, GUI-disabled core build/tests and Qt-free formula harness have passed, but local `interaction_tests`, `data_tests`, and `ui_tests` remain unrun without Qt 6 development components. CI passed on the cited patch; do not present that as a local equipped run.
- [ ] Verify Windows release artifacts and startup on a clean Windows machine.
- [ ] Verify Nix CI and desktop integration on a real system.
- [ ] Obtain independent scientific and Arabic review of `src/core/SphericalRefraction.cpp`, `docs/en/spherical-surface.md`, and `docs/ar/spherical-surface.md`; add regressions for any corrections.
- [ ] Perform screen-reader, keyboard, forced-color, Arabic/RTL, and narrow-window review of `src/ui/SphericalRefractionPage.cpp`; add reproducible tests for findings.
- [ ] Verify Flatpak desktop integration using `packaging/flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml`; record results in packaging docs.
- [ ] Verify GitHub Pages settings and published site in a real browser. CI passed, but available GitHub integration returned 404 for the Pages API.
- [ ] Re-run Qt-backed data/UI/interaction tests and screenshot baseline review on the exact release candidate; historical test results do not certify later changes.

## Definition of done for a release

- [ ] Data migration is tested and user data is protected.
- [ ] Physics changes have documented assumptions and passing regression tests.
- [ ] English and Arabic interfaces are reviewed in LTR and RTL.
- [ ] Themes meet readability and contrast expectations.
- [ ] Supported platform packages build and launch; desktop integration limitations are recorded.
- [ ] README, repository landing page, release notes, and screenshots describe the shipped version accurately.
- [ ] No known critical UI/UX issue or unreviewed file removal remains.
- [ ] App builds and runs without known errors or regressions.
