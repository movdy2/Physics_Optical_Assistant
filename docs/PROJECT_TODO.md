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
- [ ] Review the GitHub repository landing page: description, topics, About links, pinned/featured information, and release links. **Blocked for the agent:** the current description is the bare project name (`Physics Optical Assistant`) and the topics are only `cpp-programming`, `physics`, `physics-simulation`; there is no homepage URL. `gh repo edit` returns HTTP 403 (`Resource not accessible by integration`) with the token this environment provides, so the description and topics have to be changed by a person in the repository settings. A suggested description is: "Free, offline optics lab and study companion for PHY104 — 12 interactive experiments, a 47-formula solver, notes with LaTeX, PDF/Excel export, English and Arabic RTL. C++20 + Qt 6." Suggested topics: `physics`, `optics`, `education`, `qt6`, `cpp20`, `arabic`, `rtl`, `physics-simulation`, `desktop-application`.

## 5. Improve and extend the experiments

**Removed 2026-12-05:** the Photometry & Inverse-Square Law experiment page was deleted at the maintainer's request; the Study Hub chapter on photometry stays.

- [ ] Prioritize additions based on curriculum relevance and learning value; implement one experiment at a time with clear inputs, visualization, explanations, and report/export support where appropriate. **The record:** [`EXPERIMENT_PROPOSALS.md`](EXPERIMENT_PROPOSALS.md) holds the syllabus comparison and each proposal's learning objective, equations, assumptions, ranges and outputs, verified against the source before it was written down.
- [ ] Validate formulas and numerical edge cases against trusted references or worked examples, with scientific review where possible.
- [ ] Add unit, regression, and interaction tests for every new experiment, including invalid inputs and limiting cases.

- [ ] Review the spherical-surface experiment page: chart and schematic visual review, keyboard and screen-reader use, Arabic translation/RTL review, and independent scientific review. Qt interaction and export tests passed in CI; those tests do not replace the remaining reviews.
- [ ] Keep experiment controls, plots, diagrams, and report terminology consistent with the existing application.

## 6. Fix UI/UX issues and improve the GUI

- [ ] Review usability across navigation, forms, keyboard focus, validation, result reading, notes, and export flows. Test with a screen reader; automated accessibility checks do not establish how the interface is announced.
- [ ] Verify form keyboard focus order beyond the sidebar, result reading, and the dark/light palettes under forced-colors mode. Fix issues found before adding decorative changes.

- [ ] Improve page hierarchy, spacing, labels, button clarity, responsive/resizable layouts, and feedback for loading, empty, success, and error states.
- [ ] Verify Solarized’s adjusted body-text colours with the Qt UI tests and a visual review. The stored palette is unchanged; the displayed ink targets WCAG AA contrast as described in `docs/THEMES.md`.

## 7. Re-architect and clarify the design

- [ ] Keep design decisions and the architecture map in `docs/ARCHITECTURE.md` current when the architecture changes.

## 8. Organize and verify operating-system packaging

- [ ] **Nix:** maintain the flake and package definition; verify reproducible build/run instructions and required runtime assets. `.github/workflows/nix-check.yml` now configures x86_64 and aarch64 build/offscreen-launch jobs; inspect the first run and manually verify desktop integration.
- [ ] **Arch Linux:** maintain and test the PKGBUILD and source metadata; verify dependencies, installation paths, desktop entry, and clean package builds.
- [ ] **Flatpak and Nix release verification:** Flatpak build and offscreen launch coverage is configured in CI; check its result and verify desktop integration manually. Nix's new CI matrix exercises the flake in its subdirectory and the external source path, but its first result and real-desktop behavior remain unverified.
- [ ] **Windows:** maintain installer and portable-package definitions; the package workflow now launches the staged installer and extracted ZIP, reruns the installer, and verifies uninstall. Check the workflow result and verify clean-machine startup.
- [ ] Keep packaging metadata and supported-version claims consistent with CMake, Qt requirements, release notes, and the README.
- [ ] Run the relevant package smoke tests in CI and report platform-specific limitations honestly.

## 9. Update screenshots for each new version

- [ ] Capture screenshots from the final release candidate, using the actual shipped build rather than mockups.
- [ ] Refresh the README cover and representative English/Arabic, experiment, notes, and calculator screenshots.
- [ ] Check image quality, theme consistency, RTL rendering, privacy (no personal data), file size, and descriptive alt text.

## 11. Grow the project sustainably

- [ ] Make the project easier to discover with an accurate README, clear releases, useful screenshots, and complete installation instructions.
- [ ] Invite feedback from PHY104 students, instructors, and physics educators; turn recurring needs into well-scoped issues.
- [ ] Share releases through relevant educational and open-source communities without spam or artificial engagement; let project quality earn genuine stars and contributors.

## 12. Fix issues found in repository reviews

The list combines earlier review findings with the latest working-tree review. The citation guard checks line references and, in the full-history Linux CI job, commit IDs; neither mechanical check proves the prose claim around a citation.

### Prioritized repository review improvements

1. [ ] **Verify Windows release-artifact checks.** `.github/workflows/package.yml` now installs and launches the installer, extracts and launches the portable ZIP, reruns the installer, and checks uninstall cleanup. Review the first green run; also verify startup on a clean Windows machine.
2. [ ] **Verify Nix CI.** `.github/workflows/nix-check.yml` now builds and launches the flake offscreen on x86_64 and aarch64, including the flake-subdirectory/source-path case. Review its first run, then verify desktop integration on a real system.
3. [ ] **Obtain independent scientific and Arabic reviews.** Check the assumptions, sign conventions, numerical examples and terminology in `src/core/SphericalRefraction.cpp`, `docs/en/spherical-surface.md` and `docs/ar/spherical-surface.md`; add regression cases for corrections.
4. [ ] **Perform accessibility and RTL reviews.** Test `src/ui/SphericalRefractionPage.cpp` and representative workflows with screen readers, keyboard navigation, forced colors, Arabic layout and narrow windows. Add reproducible tests for issues found; see also §2 and §6.
5. [ ] **Review screenshot differences before updating baselines.** Compare `tests/screenshots/baseline/` against current captures across languages and themes, including changes beyond the version label. Review individual differences before accepting replacements; see `tools/compare_screenshots.lua`.
6. [ ] **Verify Flatpak desktop integration.** Use `packaging/flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml` to check the launcher, display, file dialogs and portals on a real desktop. The offscreen launch in `.github/workflows/flatpak-check.yml` does not cover these interactions; record the results in the packaging guide.
7. [ ] **Verify website publishing.** `docs/PUBLISHING.md` now uses the checked-in `docs/Gemfile`, pinned to GitHub Pages gem v233, for a local project-subpath preview, and the Pages workflow uses the same Gemfile. Verify repository Pages settings and the published site in a real browser.

## Definition of done for a release

- [ ] Data migration is tested and user data is protected.
- [ ] Physics changes have documented assumptions and passing regression tests.
- [ ] English and Arabic interfaces are reviewed in LTR and RTL layouts.
- [ ] Themes meet readability and contrast expectations.
- [ ] Supported platform packages build and launch successfully. Check the Windows, Flatpak and new Nix CI results; verify Flatpak and Nix desktop integration manually or record the limitation.
- [ ] README, GitHub landing page, release notes, and screenshots describe the shipped version accurately.
- [ ] No known critical UI/UX issue or unneeded file removal remains unreviewed.
