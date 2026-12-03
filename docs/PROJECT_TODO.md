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

## Definition of done for a release

- [ ] Data migration is tested and user data is protected.
- [ ] Physics changes have documented assumptions and passing regression tests.
- [ ] English and Arabic interfaces are reviewed in LTR and RTL layouts.
- [ ] Themes meet readability and contrast expectations.
- [ ] Supported platform packages build and launch successfully.
- [ ] README, GitHub landing page, release notes, and screenshots describe the shipped version accurately.
- [ ] No known critical UI/UX issue or unneeded file removal remains unreviewed.
