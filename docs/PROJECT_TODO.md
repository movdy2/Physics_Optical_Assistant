# PHY104 Optical Assistant — Project To-Do

A practical roadmap for improving the application: the open work only. Completed items are removed when they land rather than kept as history — git has the history, and a list that mixes the two stops being a to-do list. What each fixed defect taught, and why it went unnoticed, is in [`LESSONS.md`](LESSONS.md). Section numbers are stable, so the gaps below are sections that have been fully closed.

Start with §12, which holds concrete defects with file and line numbers; the remaining sections are ongoing quality work that has no single completion event.

## 2. Improve Arabic localization and scientific language

- [ ] Have a fluent scientific-Arabic reviewer check screens, messages, menus, dialogs, tooltips, and validation errors for clarity and consistency.
- [ ] Review Arabic lesson and experiment explanations with a fluent scientific Arabic reviewer or subject-matter expert.
- [ ] Have a reviewer check RTL screenshots, punctuation, mixed Arabic/Latin equations, numeric entry, accessibility labels, and text clipping at common window sizes.
- [ ] Keep equations, standard symbols, units, and internationally recognized notation readable and consistent; use Arabic prose around them where appropriate.

## 3. Improve the README and GitHub project landing page

- [ ] Have a native speaker proofread the Arabic README, and keep its project naming, links, and release details current.
- [ ] Review the GitHub repository landing page: description, topics, About links, pinned/featured information, and release links. **Blocked for the agent:** the current description is the bare project name (`Physics Optical Assistant`) and the topics are only `cpp-programming`, `physics`, `physics-simulation`; there is no homepage URL. `gh repo edit` returns HTTP 403 (`Resource not accessible by integration`) with the token this environment provides, so the description and topics have to be changed by a person in the repository settings. A suggested description is: "Free, offline optics lab and study companion for PHY104 — 12 interactive experiments, a 62-formula solver, notes with LaTeX, PDF/Excel export, English and Arabic RTL. C++20 + Qt 6." Suggested topics: `physics`, `optics`, `education`, `qt6`, `cpp20`, `arabic`, `rtl`, `physics-simulation`, `desktop-application`.

## 5. Improve and extend the experiments

- [ ] Prioritize additions based on curriculum relevance and learning value; implement one experiment at a time with clear inputs, visualization, explanations, and report/export support where appropriate. **The record:** [`EXPERIMENT_PROPOSALS.md`](EXPERIMENT_PROPOSALS.md) holds the syllabus comparison and each proposal's learning objective, equations, assumptions, ranges and outputs, verified against the source before it was written down.
- [ ] Independently validate calculations across existing and new experiments, the solver, and reports: check equations, unit scales, sign/angle conventions, assumptions, and accepted input ranges against trusted sources or independently derived examples, including boundary and limiting cases. Document model limitations, correct confirmed physics errors, and add regression tests before release.
- [ ] Add unit, regression, and interaction tests for every new experiment, including invalid inputs and limiting cases.

- [ ] Review the spherical-surface experiment page: chart and schematic visual review, keyboard and screen-reader use, Arabic translation/RTL review, and independent scientific review. Its core regression suite passed in a temporary GUI-disabled CMake build; the Qt interaction/export test remains unrun because Qt 6 development components are unavailable. Tests will not replace the remaining human reviews.
- [ ] Keep experiment controls, plots, diagrams, and report terminology consistent with the existing application.

## 6. Fix UI/UX issues and improve the GUI

- [ ] Review usability across navigation, forms, keyboard focus, validation, result reading, notes, and export flows. The automated widget-name/focus and end-to-end result/notes checks documented in `docs/UI_AUDIT.md` passed on base commit `824654b` (run 50495048210); those historical results do not validate this patch. The GUI-disabled CMake build and core-only tests passed locally, but Qt data/UI/interaction checks remain unrun locally because Qt 6 development components are unavailable. Check CI for the exact PR revision and test with a screen reader; automated checks do not establish how the interface is announced.
- [ ] Verify form keyboard focus order beyond the sidebar, result reading, and the dark/light palettes under forced-colors mode. Fix issues found before adding decorative changes.

- [ ] Do an app-wide consistency and usability pass: refine page hierarchy, typography, spacing, labels, control sizing, button clarity, responsive/resizable layouts, and loading, empty, success, and error feedback. Preserve keyboard/screen-reader access and verify English and Arabic RTL.
- [ ] Review and refine the colors of all sixteen database themes and the two hidden Nour El Ain variants, not just static text contrast: check semantic colors and visible distinctions for hover, pressed, selected, focus, disabled, success/warning/error, links, and chart/diagram series while preserving each palette's identity. Add or update contrast/state tests, `docs/THEMES.md`, and visually reviewed screenshots for intentional changes.
- [ ] Re-audit the current GUI at the supported minimum and standard window sizes, 125–150% display scale, and Arabic RTL. Check clipping, truncation, overlays, focus visibility, touch targets, and whether each chart/diagram keeps its labels inside the viewport; add a focused regression test for every confirmed defect before updating screenshots.
- [ ] Walk through common tasks from entering and validating inputs through reading results, saving notes, and exporting. In fresh captures, inspect Dashboard cards and dense Notes/calculator controls; check that labels and units are clear, chart axes match selected units, actions are understandable, focus stays visible, and empty/success/error feedback is useful. Record confirmed issues and add focused interaction/accessibility regressions before accepting screenshot changes.
- [ ] Verify the older screenshot observations in `docs/UI_AUDIT.md` against a fresh build rather than treating them as current defects. Static review of the five existing PNGs confirms truncated Dashboard category headings, Refraction/TIR legend clipping, and ellipsized Study Hub constants; the visible Dashboard counts remain readable. All five files are valid PNGs with README alt text (four at 1280×800, the Arabic Study Hub at 1920×1080), but these old captures do not verify the current patch. Still check the empty state, draggable-ray hit areas, Calculator keypad/scrolling, and Notes toolbar/split view in fresh compact and wide captures, 125–150% scale, and English/Arabic; review baseline changes before accepting them.
- [ ] Visually review the docked Equation Lab keyboard at 1280×800 and at the collapsed-sidebar minimum window size. It now lives in the source panel instead of floating over the workspace; `equationLabKeyboardStaysDockedBesideVariablesAtNarrowWidths` checks that the editor and variable table remain visible and unoverlapped at both sizes, and that Escape returns focus to the editor. Confirm their usable heights in fresh captures, and consider a user-resizable dock if visual review shows it is needed.
- [ ] Visually review the sidebar's hierarchy and polish: brand/header, navigation grouping and icons, spacing/typography, selected/hover/focus states, and footer/status. The implementation now has a persisted, keyboard-operable 72 px icon rail, translated accessible names/tooltips, and a minimum window width that reclaims the rail's scaled width while preserving the page area. Review both LTR/RTL, light/dark themes, high-DPI scaling, and decide whether the 224 px expanded width and 1080×700 expanded minimum remain appropriate.
- [ ] Visually review Solarized’s adjusted body-text ink in both dark and light palettes. The Qt UI contrast check passed on base commit `824654b` at the ≥4.5:1 floor; the stored palette is unchanged. Run the UI suite against this patch before release; see `docs/THEMES.md`.

## 7. Re-architect and clarify the design

- [ ] Keep design decisions and the architecture map in `docs/ARCHITECTURE.md` current when the architecture changes.

## 8. Organize and verify operating-system packaging

- [ ] **Nix:** maintain the flake and package definition; verify reproducible build/run instructions and required runtime assets. The offscreen x86_64/aarch64 matrix passed on base commit `824654b`; check the exact PR revision's CI and verify real desktop integration.
- [ ] **Arch Linux:** maintain and test the PKGBUILD and source metadata; verify dependencies, installation paths, desktop entry, and clean package builds. Local `bash -n` and static checks pass: PKGBUILD, `.SRCINFO`, and Nix metadata agree on version 5.0.0; Arch dependencies/descriptions match `.SRCINFO`; Debian CPack reports the current 62 formulas. A package build/install check remains open because `makepkg`, `pacman`, and Qt 6 development components are unavailable; the temporary CMake installation enabled only a GUI-disabled core test build. Run the Arch workflow against this patch.
- [ ] **Flatpak and Nix release verification:** the Flatpak offscreen build/launch and the Nix x86_64/aarch64 matrix passed on base commit `824654b`. This is not desktop integration: check CI for the exact PR revision, then verify Flatpak portals, file dialogs, launcher and display, and verify Nix desktop integration on real systems.
- [ ] **Windows:** maintain installer and portable-package definitions; the package workflow launches the staged installer and extracted ZIP, reruns the installer, and verifies uninstall. No package-workflow run matches this active branch; inspect its matching run when available and verify startup on a clean Windows machine.
- [ ] Keep packaging metadata and supported-version claims consistent with CMake, Qt requirements, release notes, and the README.
- [ ] Run the relevant package smoke tests in CI and report platform-specific limitations honestly.

## 9. Update screenshots for each new version

- [ ] Capture screenshots from the final release candidate, using the actual shipped build rather than mockups.
- [ ] Review the Linux Qt screenshot-comparison failure on base commit `824654b`; the test step passed, but the screenshot baseline comparison did not. Downloading run 50495048210's `ui-screenshots` artifact via `gh run download` returned EOF, so the captures remain unreviewed. Obtain them through CI and compare before changing any baseline.
- [ ] Refresh the README cover and representative English/Arabic, experiment, notes, and calculator screenshots.
- [ ] Check image quality, theme consistency, RTL rendering, privacy (no personal data), file size, and descriptive alt text.

## 11. Grow the project sustainably

- [ ] Make the project easier to discover with an accurate README, clear releases, useful screenshots, and complete installation instructions.
- [ ] Invite feedback from PHY104 students, instructors, and physics educators; turn recurring needs into well-scoped issues.
- [ ] Share releases through relevant educational and open-source communities without spam or artificial engagement; let project quality earn genuine stars and contributors.

## 12. Fix issues found in repository reviews

The list combines earlier review findings with the latest working-tree review. The citation guard checks line references and, in the full-history Linux CI job, commit IDs; neither mechanical check proves the prose claim around a citation.

### Prioritized repository review improvements

1. [ ] **Run the remaining unit and Equation Lab regressions in an equipped Qt build environment.** New source tests cover the `lines/cm` and `mol/L` scales, Equation Lab's documented no-dimensional-analysis contract, and degree/radian plot axes and samples. The base commit `824654b` has green core, physics, Linux Qt and Windows CTest steps, but those runs do not include this patch. CMake 4.5.1 was installed temporarily from PyPI; a GUI-disabled build compiled the current `phy104_core`, and `core_tests`, `physics_tests`, `layering_tests`, `site_tests`, citation, SQLite metadata, shipped-units, project-TODO and architecture checks passed all 12 of 12 CTest checks after full Git history was fetched, including commit-citation validation. Lua 5.4.8 and 5.1.1 static suites also pass. A separate temporary Qt-free harness populated `FormulaEngine` from the current database rows and passed all 16 worked examples plus 3,825 round-trip checks across 62 formulas (25 invalid random starting solves were skipped); it does not replace the Qt-backed database/catalog tests. `interaction_tests`, `data_tests` and `ui_tests` remain unrun because Qt 6 development components are unavailable; run those against this patch before treating the GUI and formula-catalog changes as fully verified. Existing `test_physics.cpp::testGrating` separately covers the grating model's `d = 0.01/N` conversion.
2. [ ] **Verify Windows release-artifact checks.** `.github/workflows/package.yml` installs and launches the installer, extracts and launches the portable ZIP, reruns the installer, and checks uninstall cleanup. Review the exact branch run (success on another commit is not evidence for this patch) and verify startup on a clean Windows machine.
3. [ ] **Verify Nix CI and desktop integration.** The offscreen x86_64/aarch64 matrix passed on base commit `824654b`, including the flake-subdirectory/source-path case. Review CI for the exact PR revision, then verify desktop integration on a real system.
4. [ ] **Obtain independent scientific and Arabic reviews.** Check the assumptions, sign conventions, numerical examples and terminology in `src/core/SphericalRefraction.cpp`, `docs/en/spherical-surface.md` and `docs/ar/spherical-surface.md`; add regression cases for corrections.
5. [ ] **Perform accessibility and RTL reviews.** Test `src/ui/SphericalRefractionPage.cpp` and representative workflows with screen readers, keyboard navigation, forced colors, Arabic layout and narrow windows. Add reproducible tests for issues found; see also §2 and §6.
6. [ ] **Review screenshot differences before updating baselines.** The Linux Qt screenshot comparison failed on base commit `824654b` even though its test step passed. Compare the generated captures with `tests/screenshots/baseline/` across languages and themes, including changes beyond the version label; review each difference before accepting replacements. Downloading run 50495048210's `ui-screenshots` artifact via `gh run download` returned EOF, so it remains unreviewed; see `tools/compare_screenshots.lua`.
7. [ ] **Verify Flatpak desktop integration.** Use `packaging/flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml` to check the launcher, display, file dialogs and portals on a real desktop. The offscreen launch in `.github/workflows/flatpak-check.yml` does not cover these interactions; record the results in the packaging guide.
8. [ ] **Verify website publishing.** `docs/PUBLISHING.md` uses the checked-in `docs/Gemfile`, pinned to GitHub Pages gem v233; the Pages build check passed on base commit `824654b`. The Pages API returned 404, so the site/settings could not be confirmed through the available GitHub integration. Verify repository Pages settings and the published site in a real browser, and check Pages CI for the exact PR revision.

## Definition of done for a release

- [ ] Data migration is tested and user data is protected.
- [ ] Physics changes have documented assumptions and passing regression tests.
- [ ] English and Arabic interfaces are reviewed in LTR and RTL layouts.
- [ ] Themes meet readability and contrast expectations.
- [ ] Supported platform packages build and launch successfully. Check the Windows, Flatpak and new Nix CI results; verify Flatpak and Nix desktop integration manually or record the limitation.
- [ ] README, GitHub landing page, release notes, and screenshots describe the shipped version accurately.
- [ ] No known critical UI/UX issue or unneeded file removal remains unreviewed.
