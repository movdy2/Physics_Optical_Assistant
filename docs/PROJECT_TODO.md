# PHY104 Optical Assistant — Project To-Do

A practical roadmap for improving the application. Work through the priorities in order where possible; in particular, complete and verify the data migration before removing the legacy persistence implementation.

## 1. Migrate application persistence from JSON to SQLite — highest priority

**In progress:** session persistence, personal Study Hub notes, and preferences now use a versioned SQLite store; their `.phy`, JSON and QSettings sources are retained unchanged. Further normalization of sweep/snapshot subdocuments, full recovery tooling, migration parity validation and runtime CI remain; the full roadmap item is still open. See [`SQLITE_MIGRATION_PLAN.md`](SQLITE_MIGRATION_PLAN.md).

- [x] Audit the existing JSON-backed persistence: session data, notes, settings, and any other user-generated records. Separate these from bundled learning content and configuration that may appropriately remain JSON.
- [x] Define the initial SQLite schema, data ownership, transaction boundaries, and schema-versioning/migration strategy; continue revising it as notes and preferences move.
- [ ] Implement SQLite repositories behind clear interfaces so UI and physics code do not depend on storage details.
- [ ] Provide a safe, one-time migration from existing user JSON data to SQLite. Preserve the source files as a backup until migration is verified; do not overwrite or discard user data on failure.
- [ ] Handle missing, malformed, partially migrated, and older-version data with useful recovery messages and tests.
- [ ] Add tests for CRUD operations, migrations, rollback/error cases, and compatibility with existing user data.
- [ ] Compare behavior and data contents before and after migration; document where the new database is stored and how users can back it up.
- [ ] After the SQLite path is stable and migration coverage passes, archive the legacy JSON persistence implementation and its obsolete JSON-specific C++ repository code. Keep any JSON import/export functionality that is still useful and explicitly supported.
- [ ] Update build configuration, packaging, documentation, and privacy notes for the SQLite dependency and database file.

## 2. Improve Arabic localization and scientific language

- [ ] Review every Arabic screen, message, menu, dialog, tooltip, and validation error for clear, consistent scientific Arabic.
- [ ] Replace awkward literal translations with accurate, natural Arabic terminology; maintain a shared glossary for physics terms and units.
- [ ] Review Arabic lesson and experiment explanations with a fluent scientific Arabic reviewer or subject-matter expert.
- [ ] Check right-to-left layout, punctuation, mixed Arabic/Latin equations, numeric entry, accessibility labels, and text clipping at common window sizes.
- [ ] Keep equations, standard symbols, units, and internationally recognized notation readable and consistent; use Arabic prose around them where appropriate.
- [ ] Add or update localization tests and screenshots for important Arabic flows.

## 3. Improve the README and GitHub project landing page

- [ ] Rewrite and proofread the README in clear English and Arabic, with consistent project naming and no stale links or release details.
- [ ] Put the app's purpose, supported platforms, key features, current release, and installation links near the top.
- [ ] Refresh feature descriptions, build instructions, acknowledgements, known limitations, and screenshot alt text.
- [ ] Review the GitHub repository landing page: description, topics, About links, pinned/featured information, and release links.
- [ ] Ensure the README and repository landing page accurately reflect what is currently shipped; avoid promising unfinished features.

## 4. Clean contribution guidance and bot references

- [ ] Search contribution guides, issue forms, pull-request templates, and docs for Arena AI or GitHub-bot references that do not belong in the public project guidance.
- [ ] Remove those references while preserving useful human contributor instructions, license notices, security guidance, and links to the correct project resources.
- [ ] Check workflows and templates for bot-specific wording or obsolete automation; remove only what is unnecessary and verify remaining automation still works.
- [ ] Review the resulting contributor journey from opening an issue to submitting a pull request.

## 5. Improve and extend the experiments

**Added for v4.0.0:** Photometry & the inverse-square law now has an interactive counterpart to the existing Study Hub chapter, including incidence-angle and ambient-light controls.

- [ ] Compare the current experiment set with the PHY104 syllabus and collect student/instructor feedback to identify the most useful missing topics.
- [ ] For each proposed experiment, document its learning objective, equations, assumptions, input ranges, units, and expected outputs before implementation.
- [ ] Prioritize additions based on curriculum relevance and learning value; implement one experiment at a time with clear inputs, visualization, explanations, and report/export support where appropriate.
- [ ] Validate formulas and numerical edge cases against trusted references or worked examples, with scientific review where possible.
- [ ] Add unit, regression, and interaction tests for every new experiment, including invalid inputs and limiting cases.
- [ ] Keep experiment controls, plots, diagrams, and report terminology consistent with the existing application.

## 6. Fix UI/UX issues and improve the GUI

- [ ] Collect and triage usability issues across navigation, forms, keyboard focus, validation, result reading, notes, and export flows.
- [ ] Fix bugs and confusing interactions before adding decorative changes; verify keyboard and screen-reader accessibility as well as mouse use.
- [ ] Improve page hierarchy, spacing, labels, button clarity, responsive/resizable layouts, and feedback for loading, empty, success, and error states.
- [ ] Review color grades and contrast in every theme, including charts, diagrams, disabled controls, focus indicators, and warning/error states.
- [ ] Add or refine selectable themes; persist the user's choice and ensure readable light/dark variants, consistent colors, and accessible contrast.
- [ ] Run GUI interaction and visual regression checks at common window sizes and in both English LTR and Arabic RTL layouts.
- [ ] fix outside full screen
- [ ] fix full screen proplem on windows virson

## 7. Re-architect and clarify the design

- [ ] Write down the product's design principles, target users, core learning workflows, and visual direction before a broad redesign.
- [ ] Map the current application architecture and identify coupling, duplicated logic, and boundaries between UI, physics/domain logic, persistence, and packaging.
- [ ] Propose incremental architecture changes with a short design note and acceptance criteria; avoid a risky all-at-once rewrite.
- [ ] Keep domain logic testable without the GUI and keep UI components independent of database implementation details.
- [ ] Document key design decisions and update diagrams when architecture changes.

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
- [ ] Remove or replace stale screenshots and verify every image path renders in the README and GitHub page.

## 10. Remove unnecessary or obsolete items safely

- [ ] Audit source files, assets, dependencies, documentation, and workflows for unused or duplicated items.
- [ ] Confirm each candidate is genuinely unused with repository searches, build/test results, and packaging checks before removal.
- [ ] Preserve user data, required license/attribution notices, migration support, and useful history; do not delete legacy data until a verified migration/backup path exists.
- [ ] Remove obsolete items in small, reviewable changes and update references and documentation at the same time.

## 11. Grow the project sustainably

- [ ] Make the project easier to discover with an accurate README, clear releases, useful screenshots, and complete installation instructions.
- [ ] Invite feedback from PHY104 students, instructors, and physics educators; turn recurring needs into well-scoped issues.
- [ ] Welcome contributors with clear setup steps, contribution guidance, and beginner-friendly tasks.
- [ ] Share releases through relevant educational and open-source communities without spam or artificial engagement; let project quality earn genuine stars and contributors.

## 12. Fix issues found in the repository review

**Source:** a full repository review at commit `1b6ffab`. The Qt-free core build and `tests/test_core.cpp` pass; the Qt-dependent suites were not run in that environment, so re-confirm the UI items before fixing them. The physics findings were reproduced with small programs compiled against `src/core`. Items are ordered by value within each group, and the correctness bugs come first.

### Correctness bugs

- [x] **Thin film — first bright/dark thickness:** `src/core/WaveExperiments.cpp` (`firstBright` near line 498, `firstDark` near 550, registers near 565–566 and 600–601) always uses λ/(4n) and ignores cos θₜ. With two phase reversals (n₀ < n < n₂, for example a soap film on glass or MgF₂ on glass) the first bright thickness is λ/(2n), and the transmission register has the mirror error. Use the branch already computed (`oneReversal`) and include cos θₜ. **Fixed:** the register now reports λ/(4n·cosθₜ) with one net reversal and λ/(2n·cosθₜ) with two, shows "—" when the ray does not enter the film, the interpretation notice matches, and regression tests were added in `tests/test_core.cpp`.
- [x] **Thin film — transmission chart:** `src/core/WaveExperiments.cpp:576–586` labels the chart `I_t / I_t,max` and marks 1 − R, but fills the curve with `thinFilmReflectance(...)`. Plot 1 − R, and fix the legend, which says "R(λ)" on a thickness axis. **Fixed:** the curve now plots 1 − R against thickness, so it passes through the marker, and the legend gives the transmission formula (`I_t = cos²(2πnt·cosθₜ/λ)` or `sin²(2πnt·cosθₜ/λ)`) instead of `R(λ)`; regression tests were added in `tests/test_core.cpp`.
- [x] **Grating — oblique incidence:** `src/core/WaveExperiments.cpp:675–690` and `730–734` derive ±θ from positive orders only, so the order table, the "Order angles" notice and "Δθ(±1)" are wrong when θᵢ ≠ 0; `src/ui/OpticsCanvases.cpp:1036` drops the −sin θᵢ term. Derive each angle from its own signed order and list only orders that propagate. **Fixed:** the table, the "Order angles" notice, the headline and "Δθ(±1)" now use the orders returned by `allowedGratingOrders`, each with its own angle (`m = −1 at −53.13°` at θᵢ = 30°), and the canvas label takes each end from its own order with the −sin θᵢ term. The normal-incidence wording changed with it (for example `7 orders from −64.16° to +64.16°`), and the bound line in "PROPAGATING ORDERS" now reads `−1 ≤ mλ/d − sin θᵢ ≤ 1` at oblique incidence. Regression tests are in `tests/test_core.cpp`.
- [x] **Grating — overlap warning units:** `src/core/WaveExperiments.cpp:771–783` compares a separation in degrees with a width in radians (`1/(M·d/λ)`), so the threshold is about 57× too small and unresolved pairs are not flagged. **Fixed:** the separation in degrees is now compared with the angular half-width of the λ₁ peak, also in degrees. The first minimum of a principal maximum lies λ/(M·d) away in sin θ, so the half-width is asin(sin θₘ ± λ/(M·d)) − θₘ, which is λ/(M·d·cos θ) for small steps and 0.90° instead of 0.86° at 17.46°. The warning fires when the λ₂ peak falls inside that minimum (Rayleigh), the same λ/(mM) gap that the resolving-power model reports, and the notice prints both angles. Regression tests are in `tests/test_core.cpp`.
- [x] **Study Hub — raw citation markers:** all 98 content lines in `data/notes.json` (20 notes) and 98 strings in `assets/i18n/src/ar-lessons.json` end with `[cite: 2]`. They are shown verbatim by `src/ui/StudyHubPage.cpp:347–353` and indexed for search at line 306. Strip them in the data or at display time. **Fixed:** the markers were removed from the data — the 98 content lines in `data/notes.json` and the 98 keys and their Arabic values in `assets/i18n/src/ar-lessons.json` — so the key points and the search index are clean in both languages and the Arabic lookups still match the catalog lines. `tests/test_data.cpp` and `studyHubShowsNoCitationMarkers()` in `tests/test_interaction.cpp` fail if a marker reappears in either file or in a displayed key point.
- [x] **Export — printing the data table:** `src/ui/ExportPage.cpp:343, 345, 349, 354` emit `QString(">")` where `<h2>`, `<p>`, `<tr><th>` and `<th>` belong, so the printed page loses the series title, the note and every header cell. Restore the opening tags. **Fixed:** the four opening tags are restored, and the markup is built by the new `printableTableHtml()` in `src/ui/ExportPage.cpp` (declared in `src/ui/ExportPage.h`, with no dialog or printer) so that `tests/test_interaction.cpp` can check that every element is opened before it is closed and that the printed document keeps the title, the note and every header cell.
- [x] **Grating — extreme line density:** `src/core/WaveExperiments.cpp:627, 674, 728, 734` cast `floor(d/λ)` to `int`, which is undefined once d/λ exceeds INT_MAX (N ≲ 8e-6 lines/cm at 600 nm) and prints "−2147483648". Add an upper bound to the input guard. **Fixed:** `grating()` now refuses any input with d/λ outside (0, 1000]: `N = 1e-6` lines/cm (d/λ = 1.67e10) and `N = 1e-320` (d = inf) are paused with `d/λ = … is out of range: the model needs 0 < d/λ ≤ 1000. Raise N or lower λ.`, with an Arabic entry for that message. `allowedGratingOrders()` returns nothing for those inputs, so the canvas, which calls it with the raw field, is safe as well; the register line reads the same bounded d/λ; and the main tab elides long order lists like the order table. Regression tests are in `tests/test_core.cpp`.
- [x] **Number formatting — non-finite values:** `src/core/NumberFormat.cpp:30, 39–44, 48` cast `floor(log10|v|)` to `int` and negate `INT_MIN` in `superscriptInt`, both undefined for ±inf and NaN. Return a safe string for non-finite input. **Fixed:** `scientific()` and `scientificCompact()` return `inf`, `-inf` or `nan` (what `fixed()` and `general()` print) without reaching an int cast, `superscriptInt()` negates in unsigned arithmetic so `INT_MIN` is safe, and below 1e-300 the mantissa is scaled with `frexp` so denormals keep a real mantissa (`4.941 × 10⁻³²⁴`) instead of `inf × 10⁻³²³`; values in the normal range print exactly as before. Tests are in `tests/test_core.cpp`.
- [x] **Report — notes lose formulas and images:** `src/core/ReportDocument.cpp:74–112` supports only headings, `-`/`*` bullets, `**bold**` and `` `code` ``, while the preview in `src/ui/MarkdownWorkspace.cpp:401–430` renders `$…$`, `$$…$$`, `\(…\)` and images. Reuse the preview renderer or add math and image handling, and support ordered lists. **Fixed:** `markdownToHtml()` now also handles `1.`/`1)` ordered lists (with the `start` number), `+` bullets and fenced code blocks, and turns `$…$`, `$$…$$`, `\(…\)` and `![alt](src)` into pictures (`img://latex-<n>`, `img://note-<n>`) collected in the new `NoteResources`. `src/ui/ReportPage.cpp` renders the formulas with the same LaTeX engine as the Notes preview, loads the pictures (relative paths and `data:` URLs, as the preview does) and fits them to the report width, and prints the formula or the alt text when a picture cannot be produced. The builder stays Qt-free and leaves the Markdown as written when no resources are asked for. Regression tests are in `tests/test_core.cpp` and in `reportPrintsTheFormulasAndPicturesOfTheNotes()` in `tests/test_interaction.cpp`.
- [x] **Equation Lab — equations are not saved when typed:** `src/ui/EquationLabPage.cpp:211–215` only updates the in-memory log. Call `saveSession()` (debounced) so a crash or a killed process does not lose them. **Fixed:** the page now calls the new `AppContext::setEquations()`, which keeps the equations in memory at once and writes the session 1.5 s after the last keystroke (longer than the 700 ms of the notes, because every write is a blocking round trip); a successful write from anywhere else (a run, a notes autosave, Ctrl+S, the exit autosave) cancels the pending one, and a failed write leaves it pending to try again. `equationLabSavesTypedEquationsAfterAPause()` in `tests/test_interaction.cpp` types two equations, waits for the pending write and restarts the app to find them in the store.

### Risky code, performance and data safety

- [ ] **Preferences — one connection and commit per key:** `src/data/SqliteSettings.cpp:40–56, 203–224` opens a new connection for every `value()`/`setValue()`, and `setValue` commits its own transaction. `src/ui/ExperimentBase.cpp:71–96` writes one key per field and per control, on every page switch (`src/ui/MainWindow.cpp:526–531`) and for all pages on close (`565–575`). Keep one connection and add a batched write.
- [ ] **Session autosave — temp-file round trip:** `src/data/SqliteUserStore.cpp:34–81, 468–486` serialise the session to a temporary `.phy` file and read it back on every save and load, then rewrite the normalized tables and the JSON shadow; the 700 ms notes autosave triggers this after each typing pause. Encode and decode in memory, and review the legacy `.phy` fallback in `load()` (`505–508`).
- [ ] **Expression and LaTeX parsers — no depth limit:** the recursive-descent parser in `src/core/ExpressionEvaluator.cpp:26–199` and `src/core/EquationText.cpp` crashes the process on deeply nested input (100,000 nested parentheses reproduced a segmentation fault). Add a depth cap with a clear error. **Fixed:** `kMaxParseDepth` (64) and `ParseDepthGuard` in the new `src/core/ParseDepth.h` bound every recursive cycle in both parsers: `ExpressionEvaluator::Parser::parseUnary` (parentheses, function arguments, sign chains and `a^b^c` all pass through it), `FromLatex::sequence` (groups, `\frac`, exponents, and the bracketed-argument sub-parser, which now continues at the current depth instead of starting again at zero) and `ToLatex::factor`. Input that is too deep throws `std::runtime_error` with `Expression is nested too deeply (limit 64)` or `LaTeX is nested too deeply (limit 64)`; 63 nested parentheses or braces still evaluate, and one level costs 0.5–2.2 KB of stack in an unoptimised build, so the worst accepted input fits a 1 MB stack. `tests/test_core.cpp` feeds 100,000 levels of every nesting form to all three parsers; with the guards removed the same suite dies with a segmentation fault.
- [x] **Experiment state — positional keys:** `src/ui/ExperimentBase.cpp:26–59` keys persisted controls by object or accessible name plus an occurrence index (fallback `unnamed`), so adding or reordering a control re-points saved state. Require the existing `persistentStateKey` property and version the per-page state. **Fixed:** `statefulControls()` now persists a mode strip, combo, check box or slider only when the page gave it a `persistentStateKey`, under `control/<type>/<key>` with no occurrence index (a duplicate key is reported and the second control is left alone); object names, accessible names, check box text and the "unnamed" fallback are no longer keys. Every experiment page sets the key: the mode strips, the lens and mirror ray toggles, the prism overlay toggles, the wave view toggles and the single-slit envelope toggle (the labelled controls already had it from `labeled()` / `compactLabeled()`), 43 controls in all. `saveState()` writes `stateVersion` (`ExperimentBase::kStateVersion`, 2) and `restoreState()` reads controls back only from state with that version, so state written with the old positional keys is ignored and the controls keep their defaults; bound fields keep their stable ids and are restored from every version. `tests/test_interaction.cpp` checks that every control on the twelve pages has a unique key and that positional state is not restored.
- [x] **Localization — duplicated catalog and word-level fallback:** `src/ui/LanguageManager.cpp:47–410` hard-codes about 317 entries next to 1,827 JSON entries in `assets/i18n/ar-*.json`; 217 keys exist in both (37 with different Arabic), 248 keys appear in more than one JSON file (59 conflicting), and about 17% of JSON keys are no longer used. The fallback in `translateEmbedded` (`511–564`) runs about 669 regex replacements on any unmatched string and can rewrite English words in user-authored text, such as variable names in the Equation Lab table. Generate one catalog, drop the fallback for user content, and add a drift test. **Fixed:** `tools/i18n/build_catalog.lua` merges the four sources `assets/i18n/src/ar-{ui,content,lessons,core}.json` into the one generated catalog `assets/i18n/ar.json` (1614 keys: ar-ui 476, ar-content 247, ar-lessons 126, ar-core 765), the only file `assets/assets.qrc` embeds and the only one `LanguageManager` reads; the embedded hash and the four `:/i18n/ar-*.json` resources are gone, every key has exactly one owner, 138 unreferenced keys were removed, and the missing Arabic for 75 evaluator, LaTeX, solver and interface strings was added. Keys the sources assemble at run time are listed in `tools/i18n/dynamic_keys.json`. The generator is plain Lua (standard library only, like `tools/make_diagrams.lua`); the CTest `i18n_catalog_drift` runs it when a Lua interpreter is found and fails when `assets/i18n/ar.json` is not what the generator produces or when a key is never referenced. The word-level fallback now runs on application strings only: student-authored text is marked with `setUserContent()` (`kI18nSkipRole`, `i18nSkip`), a catalog pattern keeps its arguments verbatim, solver and calculator errors are split on " · " so that each half is translated on its own, and file names, paths and run labels reach the status bar through `AppContext::userMessage`. New tests: `catalogPatternsKeepTheirArgumentsVerbatim`, `userAuthoredTextIsNeverTranslated`, `chapterFilterIsLocalized`.
- [ ] **Model-layer validation:** `src/core/WaveExperiments.cpp` (`thinFilm` 478–485, `grating` 644–660, `newtonRings`, `michelson`, `polarization`) and `src/core/ThickLens.cpp` compare with `<= 0` without `std::isfinite`; `michelson` divides by `(1+v)` at v = −1 (line 473); `ExpressionEvaluator::tanDeg(90)` returns NaN instead of throwing (`150–155`); `src/core/PhysicsCalculator.cpp` returns 1.0 for a non-positive slit width (`171–172`), 0.0 for non-propagating orders (`164–169`), and has no domain guards in `indexFromMinimumDeviation`/`cauchyIndex` (`111–120`).
- [ ] **Identifier scan disagrees with evaluation:** `src/core/ExpressionEvaluator.cpp:211–233` excludes only functions and `pi`, while `lookup()` (`120–131`) also resolves `e`, `nm`, `um`, `mm`, `cm` and `km`; the number scanner also swallows trailing letters (`2n` hides `n`). Align the two so unit suffixes are not reported as unknown variables.
- [x] **Uncertainty propagation:** `src/core/Uncertainty.cpp:35` used a finite-difference step `max(|v|·1e-6, σ·1e-3, 1e-8)` whose absolute floor is far above SI optical scales; exceptions from `evaluate` were not caught, and the weighted fit reported χ² without a reduced χ². Fixed: the step is `max(|v|·1e-6, σ·1e-3)` with no absolute floor (a value of zero takes its scale from σ), a throwing `evaluate` is treated like a non-finite result (one-sided derivative when only one side is defined, invalid estimate otherwise), and `WeightedLinearFit`/`LinearFit` carry `reducedChiSquared` (χ²/ν, NaN for ν ≤ 0 and for OLS) which the refraction report and sweep print.

### Missing tests

- [x] **Physics registers and curves:** `tests/test_core.cpp:539–760` checks `registers[0]` and chart markers only, and `tests/test_physics.cpp:387–532` covers helper functions at normal incidence. Add two-reversal first bright/dark thickness, the oblique-incidence order table against `allowedGratingOrders`, the overlap warning in degrees, transmission curve = 1 − R, and extreme N. **Fixed:** all five are now covered in `tests/test_core.cpp` — two-reversal thickness and the transmission curve with the thin-film fixes, the oblique-incidence order table against `allowedGratingOrders` with the grating fix, and the overlap warning in degrees and extreme N with the last two fixes. `tests/test_physics.cpp` now also exercises the helpers off normal incidence: two-reversal and oblique-incidence `thinFilmReflectance`, `allowedGratingOrders` and `gratingIntensity` at θᵢ = ±30°, and the d/λ bound (1000 → 2001 orders, 999 → 1999, 1001 and beyond → none).
- [ ] **Print table:** `tests/test_interaction.cpp:2493–2497` only checks that the button exists. Assert balanced tags and that the title and every header appear in the rendered document.
- [x] **Experiment-state round trip:** `src/ui/ExperimentBase.cpp:71–130` is covered only by two hand-written keys in `tests/test_data.cpp:762–792`. Add a change-page-restart test. **Fixed:** `experimentModeAndToggleStateSurviveLeavingAndReopeningPage()` in `tests/test_interaction.cpp` already changed the Wave page's mode, envelope toggle and source preset, left the page, restarted the app and compared them — it was in the tree at the review commit, so the note was stale — and `positionalExperimentStateIsNotRestored()` now covers the versioned keys as well.
- [ ] **Equation Lab persistence, localization drift, stray markers:** nothing covers `src/ui/EquationLabPage.cpp:197, 211–215` or catalog consistency (`tests/test_interaction.cpp:2634–2806` derives its expectations from the same catalog). Markers such as `[cite:` are now covered by `tests/test_data.cpp` and `studyHubShowsNoCitationMarkers()` in `tests/test_interaction.cpp`.
- [ ] **Test isolation:** `tests/test_data.cpp:758–819` writes to the real `QSettings("PHY104", "PHY104OpticalAssistant")` without `QStandardPaths::setTestModeEnabled(true)` (unlike `tests/test_interaction.cpp:241`) and leaves the global `SqliteSettings` path pointing at a deleted database.

### Documentation gaps

- [x] **Add a project license:** `README.md:5` calls the project "free, open-source", but there was no `LICENSE`; `packaging/aur/PKGBUILD` said `license=('unknown')` and `packaging/README.md` deferred it. Fixed: `LICENSE` holds the GNU General Public License v3.0 (SPDX `GPL-3.0-only`), Copyright (c) 2026 Movdy2, as chosen by the project owner; the PKGBUILD, `.SRCINFO`, Nix metadata and packaging notes declare it, and the README has a License section.
- [x] **README accuracy:** `README.md:68` and `version.json` said "42-formula solver" (`data/formulas.json` has 45); `README.md:97` omitted Qt Sql, which `src/CMakeLists.txt` requires. Fixed: both now say 45-formula solver (and the stale "42 formulas" comment in `tests/test_data.cpp`), and the requirements list Qt 6 **Sql**, with a note that the SQLite driver is needed for the local session database.
- [ ] **Backup and restore:** document where `user_data.sqlite3` lives, the `-wal`/`-shm` sidecars and a restore procedure; expose `SqliteUserStore::backupTo` (`src/data/SqliteUserStore.cpp:590–645`) in the UI and explain the retained legacy files. See `docs/SQLITE_MIGRATION_PLAN.md` item 5.
- [ ] **Stale roadmap entries:** section 4 above (bot references) finds nothing in a repository-wide search, so close or reword it. `docs/releases/4.0.0.md` should record which CI run gated the release, since the interaction suite was not run locally.

### Developer experience and repository hygiene

- [x] **Remove `assets/src/`:** a stale, unreferenced copy of `src/` (39 files, about 3,900 lines) that polluted search and confused contributors. Fixed: deleted; nothing outside the directory referenced it.
- [x] **Remove `src/trigger.txt`:** a stray "final build trigger" file. Together with the `[cite: 2]` markers and the stripped tags in `ExportPage.cpp` (both since fixed), it suggested automated edits that never had a human review pass. Fixed: deleted; nothing referenced it.
- [x] **Build identity and version duplication:** `CMakeLists.txt:29` hard-coded `PHY104_GIT_COMMIT "unknown"`, and `src/core/version.h.in` was never included (the app used `PHY104_APP_VERSION` from `src/CMakeLists.txt:24`). Version 4.0.0 was repeated in `CMakeLists.txt`, `version.json`, `packaging/aur/PKGBUILD`, `.SRCINFO` and `docs/releases/4.0.0.md`. Fixed: `version.json` is the single source (CMake reads it before `project()`), the commit comes from `git rev-parse` at configure time ("unknown" without a checkout), the generated `version.h` is what `main.cpp` and the diagnostic report use, and configure fails when the PKGBUILD, `.SRCINFO` or the release notes declare another version. `tools/build-arch.sh` reads the version from `version.json` too.
- [x] **Repository tools in Lua, not Python:** `tools/i18n/build_catalog.py` was the last Python tool, and `.github/workflows/build.yml` ran two inline Python snippets (diagram verification, compiler-warning annotation). Fixed: `tools/i18n/build_catalog.lua` builds, checks and reports on the catalog with the standard library alone, and the CTest `i18n_catalog_drift` runs it whenever a Lua interpreter is found; `tools/check_diagrams.lua` verifies that the generated diagrams are well-formed, carry their accessible metadata and are byte-for-byte the files in `assets/diagrams`; `tools/annotate_warnings.lua` turns build-log warnings into one CI annotation. No `.py` file is tracked, and the README documents the commands. The only Python left is `aqtinstall`, which installs Qt on the Windows runners and is not a project tool.
- [ ] **CI hardening:** pin the actions in `.github/workflows/build.yml` and `package.yml` to commit SHAs instead of `@v7`/`@v8`; remove the hard-coded release-note text in `package.yml:489–495`; make the `core-only` job use the project warning flags, run `ctest`, and include `test_physics`.
- [ ] **Smaller cleanups:** `src/core/DataExport.cpp` (12 hard-coded experiment names, the workbook is built twice in `describeWorkbook`, `csvField` ignores `\r`); `src/core/XlsWriter.cpp` (`safeSheetName` does not trim or de-duplicate); `src/core/FormulaEngine.cpp` (leftover `(void)eq;`); `src/core/SessionLog.cpp:8–20` (`addRun` returns a reference invalidated by the next `addRun`); `src/ui/LatexRenderer.cpp:51–163` (paint lambdas copy child boxes, so cost grows quadratically with nesting).

## Definition of done for a release

- [ ] Data migration is tested and user data is protected.
- [ ] Physics changes have documented assumptions and passing regression tests.
- [ ] English and Arabic interfaces are reviewed in LTR and RTL layouts.
- [ ] Themes meet readability and contrast expectations.
- [ ] Supported platform packages build and launch successfully.
- [ ] README, GitHub landing page, release notes, and screenshots describe the shipped version accurately.
- [ ] No known critical UI/UX issue or unneeded file removal remains unreviewed.
