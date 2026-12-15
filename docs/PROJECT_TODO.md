# PHY104 Optical Assistant — Project To-Do

A practical roadmap for improving the application: the open work only. Completed items are removed when they land rather than kept as history — git has the history, and a list that mixes the two stops being a to-do list. What each fixed defect taught, and why it went unnoticed, is in [`LESSONS.md`](LESSONS.md). Section numbers are stable, so the gaps below are sections that have been fully closed.

Start with §12, which holds concrete defects with file and line numbers; the remaining sections are ongoing quality work that has no single completion event.

## 2. Improve Arabic localization and scientific language

- [ ] Review every Arabic screen, message, menu, dialog, tooltip, and validation error for clear, consistent scientific Arabic. **In progress (2026-12-08):** the catalog lives in `data/content.sqlite3` (`translations` table, 2283 entries) and the suites check it in `data_tests`/`interaction_tests` (Arabic-valued keys, placeholder preservation, the glossary); `tests/arabic_gaps.txt` is empty of entries. The text a page assembles itself — register lines, chart legends, the status line, the footnote under a result, help-dialog bodies — is translated whole instead of word by word: `ExperimentBase` recalculates a page it has shown when the language changes (`apply(false)`, no new run), `applyIssues()` looks a status line up whole before it splits it, and `showHelpDialog()` translates each run of text between two tags while the markup and the entities stay as written. 247 source literals are still reached only by the word-level fallback, mostly CSS, SQL, LaTeX, resource paths and identifiers. The read-through by a fluent scientific-Arabic reviewer remains open.
- [ ] Review Arabic lesson and experiment explanations with a fluent scientific Arabic reviewer or subject-matter expert.
- [ ] Check right-to-left layout, punctuation, mixed Arabic/Latin equations, numeric entry, accessibility labels, and text clipping at common window sizes. **Checked (2026-12-06), the human review stays open:** the existing tests already cover the shell and the experiment columns mirroring under RTL, the Arabic fonts, the left-to-right entry fields, the register labels wrapping instead of clipping and the mode tabs fitting their labels. A sweep of every translation found no ASCII comma, semicolon or question mark inside Arabic prose, no space before punctuation and no doubled period; the only Arabic/Latin joins are the conjunction و, which attaches in Arabic orthography. The one notation slip is fixed: the critical angle was `θ_crit` in the TIR lesson and `θc` in the reference sheet, the keyboard and the application, and is now `θc` everywhere, in `data/notes.json` and its Arabic lesson together. What remains is a reviewer looking at the screenshots.
  Added `refractionRayDragKeepsArabicRtlControlsInSync()` to exercise ray dragging in both Refraction and TIR while Arabic is active, check that both canvases remain RTL, and verify the θ₁ field and fine-step slider stay synchronized. This interaction check complements (but does not replace) the open visual screenshot and fluent-review pass.
- [ ] Keep equations, standard symbols, units, and internationally recognized notation readable and consistent; use Arabic prose around them where appropriate. **Notation fixed (2026-12-08):** inverse trigonometric functions are shown as sin⁻¹ and cos⁻¹ instead of asin and acos, in report lines, help text, the calculator keypad and formula labels. The rewrite happens on the display copy only (`LanguageManager::inverseNotation`), because the English source strings are the catalog keys: rewriting them would silently drop their Arabic translations.

## 3. Improve the README and GitHub project landing page

- [ ] Rewrite and proofread the README in clear English and Arabic, with consistent project naming and no stale links or release details. **Read through and corrected (2026-12-06):** the first screen no longer opens with a personal line in unproofread Arabic between the title and the description; the Arabic section is rewritten with its hamzas restored (محاكاة، مستمدّة، مجرّد) and the colloquial pronoun replaced, and reads what ships rather than a single tool. The project name is `PHY104 Optical Assistant` throughout. Every relative path the README names exists: the 20 Designer forms, the Lua tools, `packaging/nix/`, `docs/USER_DATA.md`, `docs/SQLITE_MIGRATION_PLAN.md` and the five screenshots it displays. The download links point at the v4.0.0 assets, which is the version the content database `meta` table and `packaging/aur/PKGBUILD` declare (previously `version.json`, removed 2026-12-08). What is left is a native-speaker read-through of the Arabic, which is the same open item as §2.
- [ ] Review the GitHub repository landing page: description, topics, About links, pinned/featured information, and release links. **Blocked for the agent (2026-12-06):** the current description is the bare project name (`Physics Optical Assistant`) and the topics are only `cpp-programming`, `physics`, `physics-simulation`; there is no homepage URL. `gh repo edit` returns HTTP 403 (`Resource not accessible by integration`) with the token this environment provides, so the description and topics have to be changed by a person in the repository settings. A suggested description is: "Free, offline optics lab and study companion for PHY104 — 11 interactive experiments, a 47-formula solver, notes with LaTeX, PDF/Excel export, English and Arabic RTL. C++20 + Qt 6." Suggested topics: `physics`, `optics`, `education`, `qt6`, `cpp20`, `arabic`, `rtl`, `physics-simulation`, `desktop-application`.

## 5. Improve and extend the experiments

**Removed 2026-12-05:** the Photometry & Inverse-Square Law experiment page was deleted at the maintainer's request; the Study Hub chapter on photometry stays.

- [ ] Prioritize additions based on curriculum relevance and learning value; implement one experiment at a time with clear inputs, visualization, explanations, and report/export support where appropriate. **The record:** [`EXPERIMENT_PROPOSALS.md`](EXPERIMENT_PROPOSALS.md) holds the syllabus comparison and each proposal's learning objective, equations, assumptions, ranges and outputs, verified against the source before it was written down.
- [ ] Validate formulas and numerical edge cases against trusted references or worked examples, with scientific review where possible.
- [ ] Add unit, regression, and interaction tests for every new experiment, including invalid inputs and limiting cases.

- [ ] Keep experiment controls, plots, diagrams, and report terminology consistent with the existing application.

## 6. Fix UI/UX issues and improve the GUI

- [ ] Collect and triage usability issues across navigation, forms, keyboard focus, validation, result reading, notes, and export flows. **Triaged 2026-12-03, and the four defects found are fixed:** (1) **validation was silent to a screen reader** - `UnitField::setError` changed the border and the caption under the field and nothing else, and the accessible name is the only thing announced about a box, so an invalid field sounded exactly like a valid one (the red border is no help to a colour-blind reader either). The reason now goes into the field's accessible name, the caption raises a `QAccessible::Announcement`, and clearing the error restores the caption through the language walk's memory rather than putting the English key back under Arabic. All seven `setError` call sites get this without changing them. (2) **the notes controls were anonymous** - `Chapter`, `Notes` and `Summary` were painted above their controls with no buddy and no accessible name, so a screen reader reached a combo box and two text areas with no idea which was which; each caption is now a buddy and the control's name. (3) **the export preview could not be read without a mouse** - the whole dataset was shown with `NoSelection` and `NoFocus`, so no keyboard traversal, no copying a value, and no current cell for a screen reader; it is selectable and focusable now with editing still off, and Tab leaves it rather than stepping through every cell. (4) **navigation and shortcuts were already sound** - the sidebar has arrow-key movement and a maintained tab order, so nothing changed there. What remains open is the reviewer pass itself: no screen reader has been run against the application, and that is the only way to know whether the names read well rather than merely exist.
- [ ] Fix bugs and confusing interactions before adding decorative changes; verify keyboard and screen-reader accessibility as well as mouse use. **Four defects fixed, none decorative (2026-12-03):** see the item above for the validation, notes and export-preview changes. They are pinned by `tests/test_interaction.cpp`: `aRefusedInputSaysWhyToAScreenReader` (the name carries the reason, a second error replaces rather than appends, clearing restores the caption), `theNotesEditorsAreNamedByTheirCaptions`, and `theExportPreviewCanBeReadWithAKeyboard`. The tests go through `QAccessible::queryAccessibleInterface`, the same interface assistive technology uses, rather than asserting that `setAccessibleName` was called. **Deliberately not changed:** `main.cpp` does not force `QT_LINUX_ACCESSIBILITY_ALWAYS_ON`. It was tried and reverted - Qt 6.8 queries `org.a11y.bus` itself before falling back to that variable, so setting it would open a D-Bus connection for every user to fix a problem that does not exist. **Still open:** no screen reader has been run against the application (Orca on Linux, Narrator on Windows), which is the only check that catches names that exist but read badly; and the remaining unchecked areas are form keyboard focus order beyond the sidebar, result reading, and the dark/light palettes under forced-colors mode.

- [ ] Improve page hierarchy, spacing, labels, button clarity, responsive/resizable layouts, and feedback for loading, empty, success, and error states.
- [ ] Review color grades and contrast in every theme, including charts, diagrams, disabled controls, focus indicators, and warning/error states. **Measured (2026-12-08):** `ui_tests` now checks all fourteen palettes instead of two, for the pairs the stylesheet actually uses (body and muted text on the page and card surfaces, and dim secondary text on the page). Twelve shipped unverified. The measurement found the two Solarized palettes below WCAG AA for body text — `solarized-dark` 4.11:1 and `solarized-light` 4.13:1 against the 4.5:1 floor — because those are the palette's own published pairs (`base0` on `base03`, `base00` on `base3`); the application did not introduce them. They are held to a documented 4.0:1 floor so the published colours stay exact, and the shipped colours are not retinted. Charts, diagrams, disabled controls, focus indicators and warning states are measured too — `tests/test_ui.cpp` carries a role matrix over all sixteen palettes — it replaced the earlier `canvasPairs` list on 2026-12-10 — measuring 41 role/surface pairs: body, secondary and accent text 4.5:1 on every surface it lands on, chart and diagram labels and tick labels 4.5:1, chart series, diagram strokes, status glyphs and the focus ring 3:1 (non-text components), disabled control text 3:1, the chart grid 1.25:1, panel edges 1.2:1, and the derived error text 4.5:1 on the card, on the 8%-alpha error tint and on the page. The matrix is backed by a coverage guard over all 41 palette keys, so a colour that no role measures fails the build. Re-measured independently (2026-12-03) directly from `theme_colors`: the 4.11 and 4.13 figures reproduce exactly, and the other 14 palettes clear 4.5 on both surfaces with room to spare (lowest is `solarized-dark` text on `bg` at 4.75). What genuinely remains is the decision, not a measurement: changing the Solarized colours would mean editing `data/content.sqlite3`.
- [ ] Add or refine selectable themes; persist the user's choice and ensure readable light/dark variants, consistent colors, and accessible contrast.

**The GUI pass of 2026-12-10 (this section's first four items).** The audit is written up in
`docs/UI_AUDIT.md` and the palette rules in `docs/THEMES.md`; between them they carry the findings,
the fixes and the evidence, so this list only records what changed in the tree:

- every control on every page now loses its anonymity when the page is shown: `src/ui/Accessibility.cpp`
  names it from the strings the page already gives it (never from its object name, and never from a
  tidied copy of a catalog key), and `everyInteractiveControlIsNamedAndReachable` in
  `tests/test_interaction.cpp` walks every page and fails if a control that has words has no name, if a
  page has no Tab-reachable control, and it counts the controls that opt out of the tab chain by design;
- deleting a run and clearing the activity log now ask first, in a bar inside the dashboard panel
  rather than a modal dialog, because deleting measurements with no undo on one click was the worst
  interaction in the application;
- the writes that block the GUI thread (export, diagram render, diagnostic report, user-data backup)
  raise a wait state and disable the control that started them, so a second click cannot start the
  work twice and the window no longer looks frozen;
- the contrast matrix covers 40 role/surface pairs across all sixteen palettes, including charts,
  diagrams, status glyphs, links, placeholders, disabled text and the chart grid, plus a coverage
  guard over all 41 palette keys. Fourteen pairs were below their floor before the derived colours
  landed, in five palettes; no shipped palette colour was edited;
- palette variants are named and documented (`docs/THEMES.md`), and the ids are checked against that
  naming by `ui_tests`.

**Still open here, and needing a human:** a screen reader has never been run against the
application (Orca or Narrator); the three new Arabic strings and the rest of the catalogue want a
fluent reader; forced-colors mode is untested; and a four- or eight-point spacing scale would be a
redesign with a visual diff on every page, not a defect fix.

## 7. Re-architect and clarify the design

- [ ] Document key design decisions and update diagrams when architecture changes. **Partly done (2026-12-10):** the design decisions are documented — `docs/ARCHITECTURE.md` §1 (principles), §3 (findings, each with the measurement that justifies it) and §4 (boundaries worth preserving), plus the five design notes in `docs/ARCHITECTURE_PLAN.md`. The diagram half has **no trigger yet**: every diagram in `assets/diagrams/` is a physics diagram produced by `tools/make_diagrams.lua` and checked by `tools/check_diagrams.lua`; none depicts the code's structure. There is nothing to update until an architecture change lands — at which point the map in `docs/ARCHITECTURE.md` §2 is the thing to revise, and its layer diagram is ASCII precisely so it can be edited in the same PR as the change.

## 8. Organize and verify operating-system packaging

- [ ] Create a clear packaging guide/checklist for each supported operating system and keep related definitions in the existing `packaging/` structure.
- [ ] **Nix:** maintain the flake and package definition; verify reproducible build/run instructions and required runtime assets.
- [ ] **Arch Linux:** maintain and test the PKGBUILD and source metadata; verify dependencies, installation paths, desktop entry, and clean package builds.
- [ ] **Flatpak:** the manifest now carries the reader it was missing. CMake reads `data/content.sqlite3` at configure time for the release version, and stops with "install the sqlite3 CLI or Lua" when neither is on the PATH. The KDE SDK may have both, but nothing here could confirm it - the freedesktop-sdk is hosted on GitLab, which this sandbox cannot reach - and the manifest requested neither, so a build that worked depended on an unverified property of the SDK. It now builds Lua 5.4.8 from a pinned archive (`sha256 d85b70a6...`), installs it to `/app/bin`, and cleans it out of the final image; verified here by running the module's exact `build-commands` from a fresh download and reading the version with the result. **Unverified:** `flatpak-builder` is not installed in this environment, so the manifest has been exercised command by command rather than as one build, and CI does not build it either - the package workflow only checks that `cmake --install` produces the expected tree. A real `flatpak-builder` run belongs in CI, which is the item below.
- [ ] **CI does not build or smoke-test the Flatpak or the Nix package.** `packaging/README.md` says so - its "What CI actually builds" table lists the Arch PKGBUILD, the AppImage, the Debian package and the Windows installer, and the paragraph below it names Flatpak and Nix as not built by CI - so a reader is not misled about coverage. What is missing is the coverage itself: a manifest that stops configuring would not fail any build, and the release checklist below asks that every supported package "build and launch successfully". Either both packages get a CI job (both are slow and heavy, so that may not be the trade the project wants) or the release checklist carries the caveat that they are verified by hand.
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

**Source:** a review of `master` at `4ef611e`, separate from the review that produced the previous item 12 (that one is now entirely closed, and its history is in git). Each item below was verified against the tree before it was written down: file paths and line numbers are current as of 2026-12-03, and the four claims that could be checked by compiling were compiled against `src/core`. The line numbers are checked by `citation_tests` on every build, which is why one of them is now written as two citations: a group citation cannot say which symbol belongs to which line, and the guard cannot check what it cannot attribute.

### Data safety and correctness

- [ ] **Decide whether free-text `D` should ever mean the dioptre.** `Units::toSI("D")` deliberately returns nothing because `D` is also the symbol for the debye. The Formula Solver now accepts it only for the optical-power variable whose declared unit is `D` (where the database also says "Power in dioptres (1/m)"), and offers `1/m` and `1/cm` beside it; a grating density declared as `1/m` cannot select `D`. Equation Lab still refuses free-text `D`. Accepting that ambiguous spelling in the general converter remains a content decision for the maintainer, not a silent conversion fallback.

- [ ] **The citation guard read the wrong half of its own grammar, and two citations in this file were stale because of it.** `tools/verify_doc_citations.lua` is documented as checking `Symbol` (`path:42`) pairs, and it does - but only when the path begins with one of `src/`, `tests/`, `tools/`, `packaging/`, `docs/` or `assets/`. `WaveExperiments.h:103, 107` begins with none of them, and the comma made the number run fail to parse too, so the pair matched **nothing**: `--name` reported "0 checked" for that sentence while reporting 88 elsewhere, and the two numbers had drifted to 103/107 when the structs are at 107 and 111. Both halves are fixed (a bare file name is now a path, and a `path:103, 107` list is split with its first number symbol-checked and the rest ranged), which took the checked count from 88 to 91 and immediately failed on the stale pair; the citations are corrected to `:107` and `:111`. **What remains open:** a sentence that names several symbols and cites them as one group - the original `SingleSlitInput`, `PolarizationInput` (`...h:107, 111`) - cannot be attributed line by line, so it is now written as two separate citations. A citation of a **commit hash** is still unchecked entirely; that is the item below. Measured on 2026-12-03 against the real tree, which is how the drift was found: the guard passed a sentence whose numbers were three and four lines off.

- [ ] **The review list's own citations cannot be checked.** The `ARCHITECTURE.md` finding cited `e7beb05`, `93c3c08` and `fd02aa5` as the commits that landed the help-button, preset and scrollable-panel helpers. None of the three exists in this repository (`git cat-file -t` refuses all of them), and the three claims were wrong in three different ways: the help button and the panel body *had* landed, the preset *chrome* had landed but the lambdas remain, and the "roughly 300 lines" figure was stale. The work was done correctly; only the record was unreliable. Before citing a commit or a line number from this file, resolve it first; before citing a count, re-run the command. **Partly automated (2026-12-03):** the line half no longer relies on anyone remembering — `citation_tests` (`tools/verify_doc_citations.lua`) fails when a `path:line` citation in any tracked `*.md` names a file that does not exist, a line past the end, or (for the `Symbol` (`path:42`) form) a line that does not contain the symbol. It found two live drifts on its first run, both in §12 below, and a third on 2026-12-03 once it stopped ignoring a citation form it had been skipping - see the item above. A cited **commit hash** is still unchecked: the three phantom hashes above were never in the repository at all, and no test can distinguish a hash that was never real from one that was rebased away.

### Missing coverage

### Documentation and developer experience

## Definition of done for a release

- [ ] Data migration is tested and user data is protected.
- [ ] Physics changes have documented assumptions and passing regression tests.
- [ ] English and Arabic interfaces are reviewed in LTR and RTL layouts.
- [ ] Themes meet readability and contrast expectations.
- [ ] Supported platform packages build and launch successfully.
- [ ] README, GitHub landing page, release notes, and screenshots describe the shipped version accurately.
- [ ] No known critical UI/UX issue or unneeded file removal remains unreviewed.
