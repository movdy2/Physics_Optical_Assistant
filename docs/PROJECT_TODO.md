# PHY104 Optical Assistant — Project To-Do

A practical roadmap for improving the application: the open work only. Completed items are removed when they land rather than kept as history — git has the history, and a list that mixes the two stops being a to-do list. Section numbers are stable, so the gaps below are sections that have been fully closed.

Start with §12, which holds concrete defects with file and line numbers; the remaining sections are ongoing quality work that has no single completion event.

## 2. Improve Arabic localization and scientific language

- [ ] Review every Arabic screen, message, menu, dialog, tooltip, and validation error for clear, consistent scientific Arabic. **In progress (2026-12-08):** the catalog lives in `data/content.sqlite3` (`translations` table, 2253 entries) and the suites check it in `data_tests`/`interaction_tests` (Arabic-valued keys, placeholder preservation, the glossary); `tests/arabic_gaps.txt` is empty of entries. The text a page assembles itself — register lines, chart legends, the status line, the footnote under a result, help-dialog bodies — is translated whole instead of word by word: `ExperimentBase` recalculates a page it has shown when the language changes (`apply(false)`, no new run), `applyIssues()` looks a status line up whole before it splits it, and `showHelpDialog()` translates each run of text between two tags while the markup and the entities stay as written. 247 source literals are still reached only by the word-level fallback, mostly CSS, SQL, LaTeX, resource paths and identifiers. The read-through by a fluent scientific-Arabic reviewer remains open.
- [ ] Review Arabic lesson and experiment explanations with a fluent scientific Arabic reviewer or subject-matter expert.
- [ ] Check right-to-left layout, punctuation, mixed Arabic/Latin equations, numeric entry, accessibility labels, and text clipping at common window sizes. **Checked (2026-12-06), the human review stays open:** the existing tests already cover the shell and the experiment columns mirroring under RTL, the Arabic fonts, the left-to-right entry fields, the register labels wrapping instead of clipping and the mode tabs fitting their labels. A sweep of every translation found no ASCII comma, semicolon or question mark inside Arabic prose, no space before punctuation and no doubled period; the only Arabic/Latin joins are the conjunction و, which attaches in Arabic orthography. The one notation slip is fixed: the critical angle was `θ_crit` in the TIR lesson and `θc` in the reference sheet, the keyboard and the application, and is now `θc` everywhere, in `data/notes.json` and its Arabic lesson together. What remains is a reviewer looking at the screenshots.
  Added `refractionRayDragKeepsArabicRtlControlsInSync()` to exercise ray dragging in both Refraction and TIR while Arabic is active, check that both canvases remain RTL, and verify the θ₁ field and fine-step slider stay synchronized. This interaction check complements (but does not replace) the open visual screenshot and fluent-review pass.
- [ ] Keep equations, standard symbols, units, and internationally recognized notation readable and consistent; use Arabic prose around them where appropriate. **Notation fixed (2026-12-08):** inverse trigonometric functions are shown as sin⁻¹ and cos⁻¹ instead of asin and acos, in report lines, help text, the calculator keypad and formula labels. The rewrite happens on the display copy only (`LanguageManager::inverseNotation`), because the English source strings are the catalog keys: rewriting them would silently drop their Arabic translations.

## 3. Improve the README and GitHub project landing page

- [ ] Rewrite and proofread the README in clear English and Arabic, with consistent project naming and no stale links or release details. **Read through and corrected (2026-12-06):** the first screen no longer opens with a personal line in unproofread Arabic between the title and the description; the Arabic section is rewritten with its hamzas restored (محاكاة، مستمدّة، مجرّد) and the colloquial pronoun replaced, and reads what ships rather than a single tool. The project name is `PHY104 Optical Assistant` throughout. Every relative path the README names exists: the 20 Designer forms, the Lua tools, `packaging/nix/`, `docs/USER_DATA.md`, `docs/SQLITE_MIGRATION_PLAN.md` and the five screenshots it displays. The download links point at the v4.0.0 assets, which is the version the content database `meta` table and `packaging/aur/PKGBUILD` declare (previously `version.json`, removed 2026-12-08). What is left is a native-speaker read-through of the Arabic, which is the same open item as §2.
- [ ] Review the GitHub repository landing page: description, topics, About links, pinned/featured information, and release links. **Blocked for the agent (2026-12-06):** the current description is the bare project name (`Physics Optical Assistant`) and the topics are only `cpp-programming`, `physics`, `physics-simulation`; there is no homepage URL. `gh repo edit` returns HTTP 403 (`Resource not accessible by integration`) with the token this environment provides, so the description and topics have to be changed by a person in the repository settings. A suggested description is: "Free, offline optics lab and study companion for PHY104 — 11 interactive experiments, a 45-formula solver, notes with LaTeX, PDF/Excel export, English and Arabic RTL. C++20 + Qt 6." Suggested topics: `physics`, `optics`, `education`, `qt6`, `cpp20`, `arabic`, `rtl`, `physics-simulation`, `desktop-application`.

## 5. Improve and extend the experiments

**Removed 2026-12-05:** the Photometry & Inverse-Square Law experiment page was deleted at the maintainer's request; the Study Hub chapter on photometry stays.

- [ ] Prioritize additions based on curriculum relevance and learning value; implement one experiment at a time with clear inputs, visualization, explanations, and report/export support where appropriate.
- [ ] Validate formulas and numerical edge cases against trusted references or worked examples, with scientific review where possible.
- [ ] Add unit, regression, and interaction tests for every new experiment, including invalid inputs and limiting cases.
- [ ] Keep experiment controls, plots, diagrams, and report terminology consistent with the existing application.

## 6. Fix UI/UX issues and improve the GUI

- [ ] Collect and triage usability issues across navigation, forms, keyboard focus, validation, result reading, notes, and export flows.
- [ ] Fix bugs and confusing interactions before adding decorative changes; verify keyboard and screen-reader accessibility as well as mouse use.
- [ ] Improve page hierarchy, spacing, labels, button clarity, responsive/resizable layouts, and feedback for loading, empty, success, and error states.
- [ ] Review color grades and contrast in every theme, including charts, diagrams, disabled controls, focus indicators, and warning/error states. **Measured (2026-12-08):** `ui_tests` now checks all fourteen palettes instead of two, for the pairs the stylesheet actually uses (body and muted text on the page and card surfaces, and dim secondary text on the page). Twelve shipped unverified. The measurement found the two Solarized palettes below WCAG AA for body text — `solarized-dark` 4.11:1 and `solarized-light` 4.13:1 against the 4.5:1 floor — because those are the palette's own published pairs (`base0` on `base03`, `base00` on `base3`); the application did not introduce them. They are held to a documented 4.0:1 floor so the published colours stay exact, and the shipped colours are not retinted. Charts, diagrams, disabled controls, focus indicators and warning states remain unmeasured, and changing the Solarized colours would mean editing `data/content.sqlite3`.
- [ ] Add or refine selectable themes; persist the user's choice and ensure readable light/dark variants, consistent colors, and accessible contrast.

## 7. Re-architect and clarify the design

- [ ] Document key design decisions and update diagrams when architecture changes. **Partly done (2026-12-10):** the design decisions are documented — `docs/ARCHITECTURE.md` §1 (principles), §3 (findings, each with the measurement that justifies it) and §4 (boundaries worth preserving), plus the five design notes in `docs/ARCHITECTURE_PLAN.md`. The diagram half has **no trigger yet**: every diagram in `assets/diagrams/` is a physics diagram produced by `tools/make_diagrams.lua` and checked by `tools/check_diagrams.lua`; none depicts the code's structure. There is nothing to update until an architecture change lands — at which point the map in `docs/ARCHITECTURE.md` §2 is the thing to revise, and its layer diagram is ASCII precisely so it can be edited in the same PR as the change.

## 8. Organize and verify operating-system packaging

- [ ] Create a clear packaging guide/checklist for each supported operating system and keep related definitions in the existing `packaging/` structure.
- [ ] **Nix:** maintain the flake and package definition; verify reproducible build/run instructions and required runtime assets.
- [ ] **Arch Linux:** maintain and test the PKGBUILD and source metadata; verify dependencies, installation paths, desktop entry, and clean package builds.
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

## 12. Fix issues found in the repository review (2026-12-10)

**Source:** a review of `master` at `4ef611e`, separate from the review that produced the previous item 12 (that one is now entirely closed, and its history is in git). Each item below was verified against the tree before it was written down: file paths and line numbers are current, and the four claims that could be checked by compiling were compiled against `src/core`.

### Data safety and correctness

- [ ] **A failed preference write is invisible to the user.** All five transaction scopes rely on the destructor to commit and none looks at the result: `src/ui/MainWindow.cpp:747` (close), `:546` (backup flush), `:732` (last-page migration), `src/ui/ExperimentBase.cpp:94` (page save), `src/ui/ThemeManager.cpp:318` (theme). `IPreferences::Transaction::commit()` returns `bool` and is documented as *"reports whether its writes were committed"* (`src/data/Preferences.h:34-35`), but it is never called from `src/ui`; the destructor runs `finish(false)`, which on failure does `s.db.rollback()` and returns `false` to nobody. On a failed commit at close the user loses every experiment's field values, the current page, window geometry, theme and language, with no message. The data layer is already correct and tested for this (a trigger-based rollback test in `tests/test_data.cpp`), so only the UI is ignoring it. Fix: call `commit()`, check it, and report through the existing `showMessage(...)` path used by the backup code at `src/ui/MainWindow.cpp:552`.

- [ ] **`prism.cpp` — an abandoned debug `main()` in the repository root.** `prism.cpp` is 8 lines: a `main()` that prints `Spectrum::wavelengthToRgb()` for seven wavelengths. It is not referenced by any `CMakeLists.txt` and is unrelated to `src/main.cpp`. A second `main()` at the root is a real hazard: adding it to the build by reflex produces a duplicate-symbol link error that reads as a build-system fault. Delete it, or turn the dump into a debug flag or a test.

- [ ] **Number formatting is locale-sensitive by construction.** `src/core/NumberFormat.cpp:31` and `:44` use `std::snprintf(..., "%.*f", ...)` and `"%.*g"`, which honour `LC_NUMERIC`: under a comma-decimal locale they emit `1,50`, which would corrupt CSV export and any round trip through parsing. Nothing in the tree calls `std::setlocale`, so the process stays in `"C"` and this is currently latent rather than live — which is exactly why it will be missed. Use `std::format`/`std::to_chars` with `std::locale::classic()`, or pin the locale in one place. Matters most for the non-English users the Arabic interface targets.

- [ ] **One silent `catch (...)` with no explanation.** `src/ui/EquationLabPage.cpp:327` swallows every exception from `ExpressionEvaluator::evaluate()` inside a sampling loop, so a throwing sample simply vanishes from the plot. For a domain-limited function a gap is correct, but it is indistinguishable from a genuine evaluator fault. Comment it as intentional, or catch the specific exception type. Contrast `src/core/Uncertainty.cpp:19`, which does the same thing and says why.

### Missing coverage

- [ ] **Five of eleven experiments have no uncertainty propagation, and cannot.** `GratingInput`, `SingleSlitInput` and `PolarizationInput` (`src/core/WaveExperiments.h:99, 103, 107`), `MichelsonInput` (`:41`) and `ThickLensInput` (`src/core/ExperimentReports.h:88`) carry no σ fields at all, while the other six experiments accept and propagate them. The UI looks uniform, so a student reasonably expects σ on Grating and does not find it, and exported reports show `± σ` for six experiments and nothing for the other five. This is a product decision plus five struct extensions and five propagation implementations — not a quick fix, and the largest unaddressed functional gap.

- [ ] **The layering guard never checks `src/data`.** Every loop in `tests/test_layering.cpp` (`:83`, `:91`, `:117`) walks `src/ui` or `src/core`; none walks `src/data`. Nothing forbids `src/data` from including a `src/ui` header, which is the one direction that would invert the stack. It is clean today (verified: no `src/data` file includes `ui/`, `QWidget`, `QMainWindow` or `QDialog`), so the boundary holds by convention only — the exact situation the guard's own header comment says it exists to fix. Six lines close it.

### Documentation and developer experience

- [ ] **The visual-regression workflow is undocumented in the README.** `tools/compare_screenshots.lua` compares every capture against the committed baselines and is enforced in CI, and it is described in `docs/PROJECT_TODO.md` and in `tests/screenshots/baseline/README.md`, but `README.md` never mentions it. A contributor who changes a widget gets a red job with no stated remedy. Add the three commands (`--screenshots`, then `--check`, then `--update` only for a deliberate change) to the Build section, and add Lua 5.4 to the Requirements list.

- [ ] **`docs/ARCHITECTURE.md` describes work that has since shipped.** The duplication table at `docs/ARCHITECTURE.md:165-173` lists `makePreset` ×11, the help button ×11 and `makePanelBodyScrollable` ×2 as outstanding, followed by *"roughly 300 lines that could be one helper each"*. All three landed (`e7beb05`, `93c3c08`, `fd02aa5`) and `makePanelBodyScrollable` no longer exists. The layer counts in §2 have also drifted — claimed *core 6,800 / 49 files*, *data 2,277 / 14*, *ui 16,305 / 85*; actual **6,807 / 47**, **2,277 / 13**, **16,211 / 66**. Rewrite the table as landed history, and either re-measure the counts or state what they count (the 85 suggests `.ui` files were included without saying so).

## Definition of done for a release

- [ ] Data migration is tested and user data is protected.
- [ ] Physics changes have documented assumptions and passing regression tests.
- [ ] English and Arabic interfaces are reviewed in LTR and RTL layouts.
- [ ] Themes meet readability and contrast expectations.
- [ ] Supported platform packages build and launch successfully.
- [ ] README, GitHub landing page, release notes, and screenshots describe the shipped version accurately.
- [ ] No known critical UI/UX issue or unneeded file removal remains unreviewed.
