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
- [ ] Review the GitHub repository landing page: description, topics, About links, pinned/featured information, and release links. **Blocked for the agent (2026-12-06):** the current description is the bare project name (`Physics Optical Assistant`) and the topics are only `cpp-programming`, `physics`, `physics-simulation`; there is no homepage URL. `gh repo edit` returns HTTP 403 (`Resource not accessible by integration`) with the token this environment provides, so the description and topics have to be changed by a person in the repository settings. A suggested description is: "Free, offline optics lab and study companion for PHY104 — 11 interactive experiments, a 47-formula solver, notes with LaTeX, PDF/Excel export, English and Arabic RTL. C++20 + Qt 6." Suggested topics: `physics`, `optics`, `education`, `qt6`, `cpp20`, `arabic`, `rtl`, `physics-simulation`, `desktop-application`.

## 5. Improve and extend the experiments

**Removed 2026-12-05:** the Photometry & Inverse-Square Law experiment page was deleted at the maintainer's request; the Study Hub chapter on photometry stays.

- [ ] Prioritize additions based on curriculum relevance and learning value; implement one experiment at a time with clear inputs, visualization, explanations, and report/export support where appropriate. **The record:** [`EXPERIMENT_PROPOSALS.md`](EXPERIMENT_PROPOSALS.md) holds the syllabus comparison and each proposal's learning objective, equations, assumptions, ranges and outputs, verified against the source before it was written down.
- [ ] Validate formulas and numerical edge cases against trusted references or worked examples, with scientific review where possible.
- [ ] Add unit, regression, and interaction tests for every new experiment, including invalid inputs and limiting cases.

- [ ] Keep experiment controls, plots, diagrams, and report terminology consistent with the existing application.

## 6. Fix UI/UX issues and improve the GUI

- [ ] Review usability across navigation, forms, keyboard focus, validation, result reading, notes, and export flows. Test with a screen reader; automated accessibility checks do not establish how the interface is announced.
- [ ] Verify form keyboard focus order beyond the sidebar, result reading, and the dark/light palettes under forced-colors mode. Fix issues found before adding decorative changes.

- [ ] Improve page hierarchy, spacing, labels, button clarity, responsive/resizable layouts, and feedback for loading, empty, success, and error states.
- [ ] Decide whether to change the Solarized palette colours to meet the WCAG AA body-text contrast target. Automated contrast coverage and its documented exceptions are described in `docs/THEMES.md` and `tests/test_ui.cpp`.
- [ ] Add or refine selectable themes; persist the user's choice and ensure readable light/dark variants, consistent colors, and accessible contrast.

## 7. Re-architect and clarify the design

- [ ] Keep design decisions and the architecture map in `docs/ARCHITECTURE.md` current when the architecture changes.

## 8. Organize and verify operating-system packaging

- [ ] Create a clear packaging guide/checklist for each supported operating system and keep related definitions in the existing `packaging/` structure.
- [ ] **Nix:** maintain the flake and package definition; verify reproducible build/run instructions and required runtime assets.
- [ ] **Arch Linux:** maintain and test the PKGBUILD and source metadata; verify dependencies, installation paths, desktop entry, and clean package builds.
- [ ] **Flatpak and Nix are not built or smoke-tested in CI.** Add build and launch coverage for `packaging/flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml` and `packaging/nix/package.nix`, or verify both manually for each release as described in `packaging/README.md`. Verify the documented Nix command with the flake in a subdirectory and its source path pointing outside that directory; it has not been validated here. A successful CI run alone does not establish that either package builds or launches.
- [ ] **Windows:** maintain installer and portable-package definitions; verify Qt plugins, assets, uninstall/upgrade behavior, and clean-machine startup.
- [ ] Keep packaging metadata and supported-version claims consistent with CMake, Qt requirements, release notes, and the README.
- [ ] Run the relevant package smoke tests in CI and report platform-specific limitations honestly.

## 9. Update screenshots for each new version

- [ ] Capture screenshots from the final release candidate, using the actual shipped build rather than mockups.
- [ ] Refresh the README cover and representative English/Arabic, experiment, notes, and calculator screenshots.
- [ ] Check image quality, theme consistency, RTL rendering, privacy (no personal data), file size, and descriptive alt text.

## 11. Grow the project sustainably

- [ ] Make the project easier to discover with an accurate README, clear releases, useful screenshots, and complete installation instructions.
- [ ] Invite feedback from PHY104 students, instructors, and physics educators; turn recurring needs into well-scoped issues.
- [ ] Welcome contributors with clear setup steps, contribution guidance, and beginner-friendly tasks.
- [ ] Share releases through relevant educational and open-source communities without spam or artificial engagement; let project quality earn genuine stars and contributors.

## 12. Fix issues found in repository reviews

The list combines earlier review findings with the latest working-tree review. The citation guard checks line references, but grouped symbols cannot always be attributed to individual lines and commit IDs are not checked.

### Data safety and correctness

- [ ] **Improve tangent-root coverage.** `src/core/EquationSolver.cpp` searches sampled local minima if the sign-change sweep found no root, and accepts only exact floating-point equality. Tangent roots may still be missed when another root was found, when a minimum is not detected, or when it does not evaluate exactly to zero. Improve coverage without treating poles or near misses as roots.

- [ ] **Clarify solver units in the interface.** `src/core/SolverEngine.cpp:130` converts degree fields to radians but does not apply general unit conversion based on the displayed unit; `src/ui/SolverPage.cpp:390` uses the formula unit for the field label and placeholder. The README explains this and core tests cover equivalent inputs, but the interface still needs a clear, translated explanation or explicit conversion. Preserve the unit expressions the evaluator already supports.

- [ ] **Resolve the ambiguous `D` unit.** `src/core/Units.cpp` deliberately does not convert `D`: it can mean dioptre or debye. This is a content decision and should not be guessed.

- [ ] **Grouped symbol citations cannot be checked individually.** The citation guard checks the first symbol against the first line of a grouped citation and checks the remaining line numbers only for range. Until it can attribute each symbol to a line, write separate symbol-and-line citations.

- [ ] **Commit citations are not checked automatically.** The line-citation guard checks paths, line ranges and, with `--name`, whether the named symbol appears on the cited line. It does not check commit IDs or whether a commit supports the accompanying claim. An earlier version of this entry incorrectly said that `e7beb05`, `93c3c08` and `fd02aa5` did not exist; all three resolve to commits in this repository and are ancestors of the current branch. A failed lookup alone is not evidence that a commit never existed: a shallow checkout may not contain it. Before citing a commit, resolve it in a sufficiently complete history and inspect its changes; before citing a count, re-run the command. Automating commit lookup would need to handle shallow clones and historical examples explicitly, and would not establish that a commit proves the surrounding claim.

## Definition of done for a release

- [ ] Data migration is tested and user data is protected.
- [ ] Physics changes have documented assumptions and passing regression tests.
- [ ] English and Arabic interfaces are reviewed in LTR and RTL layouts.
- [ ] Themes meet readability and contrast expectations.
- [ ] Supported platform packages build and launch successfully. Flatpak and Nix are not built by CI; build and launch each manually for this release, or record the limitation if verification was not possible.
- [ ] README, GitHub landing page, release notes, and screenshots describe the shipped version accurately.
- [ ] No known critical UI/UX issue or unneeded file removal remains unreviewed.
