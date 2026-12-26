# Validation, tests, and clean changes

This page is a contributor checklist for changes that cross physics, UI, persistence, or documentation boundaries. The project-wide expectations and platform-package details remain in [Contributing guide](../Contributing.md) and [`packaging/README.md`](../../packaging/README.md).

## Two input gates, then model-domain checks

A numeric field has three distinct failure stages:

1. **Text/expression parsing.** `UnitField::value` (`src/ui/Components.cpp:483`) accepts a locale-independent number or evaluates an expression. If parsing fails, `ExperimentBase::readFields` (`src/ui/ExperimentBase.cpp:389`) highlights the field and stops before the page calls its calculation. This is not a physical result.
2. **Typed input and physical-domain validation.** The page constructs an input struct; the core checks finiteness, sign/range, integer/order constraints, and model-specific propagating conditions. Failures return `FieldIssue`s that refer to stable field ids. `applyIssues` (`src/ui/ExperimentBase.cpp:704`) maps them to the actual fields, status, and restore action.
3. **Model outcome and physical domain.** Some valid-looking inputs have no finite scalar answer: total internal reflection has no transmitted angle, a selected diffraction order may not propagate, imaging at the focal plane is singular, or a requested Newton dark ring may lie inside the central gap. TIR is still a valid physical outcome in the refraction/prism reports; the non-propagating order, focal singularity, and missing ring are handled as paused calculations. These are model/domain outcomes, not malformed typing.

`FieldIssue` (`src/core/ExperimentReports.h:31`) is the core-to-UI error shape: `field` is a stable lookup key, `message` is the actionable explanation, and `label` is a short restore caption. For example, Newton's `centralGapNm` is exposed through the `newtonCentralGap` field id; changing the id is also a persisted-state change, not merely a label edit.

### Choose an invalid-result representation deliberately

- Use a readable `Report` with `valid=false`, `paused=true`, `errorCode`, and `issues` when a page should stop the new calculation and preserve the previous valid result.
- Use `NaN` from a scalar core function when the mathematical output is undefined; callers must filter it before formatting/plotting. `DataSeries` uses NaN for undefined measurement cells and CSV serializes those as empty cells.
- Use `std::optional` when absence is the API result, such as a critical angle that does not exist for the index ordering.
- Use a result struct's `valid`/TIR flags when multiple outcomes are meaningful and need separate fields.

Do not silently return zero for an unknown unit, invalid square root, non-propagating diffraction order, or singular image. Zero is a real physical value in several experiments. Make the domain explicit, return the type's invalid/absent result, and have the report explain the condition.

## Stable identifiers and user-state compatibility

The experiment field id is used by the report-to-widget mapping and by preference keys. `ExperimentBase::saveState` (`src/ui/ExperimentBase.cpp:241`) writes page values transactionally under `ui/experimentState/<experiment>/...`; `stateKeys()` lists the expected keys and `restoreState()` reads bound fields. Mode/combo/check/slider controls are persisted only when given a stable `persistentStateKey`, and the current `kStateVersion` (`src/ui/ExperimentBase.h:88`) controls which control layout version can be restored.

Before renaming/removing a field id or persistent control key:

1. Search `src/core/FieldIds.h`, page bindings, and `tests/experiment_state_keys.txt`.
2. Update tests to reflect the intentional compatibility change.
3. Bump the page state version if an existing key changes meaning; otherwise old saved control state can be interpreted as a different control.
4. Preserve database migrations and user data; never test against a contributor's real `user_data.sqlite3`.

Preferences are grouped key/value pairs with transaction scopes; a per-page multi-key save should remain one transaction, not a series of unrelated commits. The `IPreferences::Transaction` contract (`src/data/Preferences.h:24`) also supports nested savepoints for adapters that implement it.

## Test map

| Change | First test(s) to run | What they cover |
| --- | --- | --- |
| Formula parsing, unit conversion, uncertainty, formatting, session value types | `core_tests` (`tests/CMakeLists.txt:7`) | Qt-free core behavior. |
| An optical relation, edge case, sign convention, report, or sweep | `physics_tests` (`tests/CMakeLists.txt:14`) | Worked-value and boundary regressions for the pure physics/report layer. |
| A layer include/dependency boundary | `layering_tests` (`tests/CMakeLists.txt:22`) | Source scan for prohibited cross-layer usage. |
| Database content, formula round trips, schema/translation invariants | `data_tests` (`tests/CMakeLists.txt:92`) | Requires the Qt data target and shipped content DB. |
| Rendering helpers, themes, LaTeX, diagrams, fonts, Markdown, shared ToggleBar state colors | `ui_tests` (`tests/CMakeLists.txt:104`) | Qt offscreen UI-level checks, including distinct resting/hover/pressed/on/off toggle rendering. |
| User actions, saved page state, navigation, screen-reader/localization behavior | `interaction_tests` (`tests/CMakeLists.txt:186`) | QtTest clicks/keys against the running widget tree, offscreen; includes ToggleBar keyboard toggling and persistence. |
| Citation links in Markdown | `citation_tests` (`tests/CMakeLists.txt:35`) | Lua citation/path/line/symbol check; `citation_guard_tests` tests the parser itself. |
| Site index links/switcher | `site_tests` (`tests/CMakeLists.txt:27`) | Added only when Node is available. |

The data, UI, and interaction targets are conditional on the GUI/data targets. Citation and other Lua checks are conditional on Lua; the site test is conditional on Node. A missing optional tool means that check was not configured, not that it passed. `ctest --test-dir build -N` lists what the current build actually discovered.

## Build and test commands

CMake configuration itself needs the `sqlite3` CLI or Lua 5.1+ to read `meta` from the bundled content database. A Qt-free core run is useful for solver/physics work:

```sh
cmake -S . -B build-core -DPHY104_BUILD_GUI=OFF
cmake --build build-core --parallel
ctest --test-dir build-core --output-on-failure
```

A complete Qt desktop build and test run is:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

For a quick targeted run, CTest's regex filter can select the related suite, e.g.:

```sh
ctest --test-dir build-core -R '^(core_tests|physics_tests|layering_tests)$' --output-on-failure
```

When a new Markdown file is not yet tracked, the default citation CTest may not include it because the verifier's no-argument mode walks tracked Markdown files. Pass the new file names explicitly while reviewing the work, for example:

```sh
lua tools/verify_doc_citations.lua --root . --name \
  docs/developer-guide/README.md \
  docs/developer-guide/architecture.md \
  docs/developer-guide/graphics-and-interaction.md \
  docs/developer-guide/algorithms.md \
  docs/developer-guide/physics-models.md \
  docs/developer-guide/validation-testing.md
```

Also run `git diff --check`. If Qt, Node, Lua, or package tooling is missing, report that test as not run; do not turn an unavailable target into a pass claim.

## Clean-code checklist

- **Respect the layer boundary.** Keep equation/physics decisions in plain-core APIs, database access in data adapters, and widget/presentation work in UI. The repository interfaces let core tests use fakes. The source guard is the executable check for boundaries, not a promise that the linker alone enforces them.
- **Keep one source of scientific truth.** Pass a named input struct into a core calculation and return a `Report`/`ModelReport`; use returned headline/parameters/chart values for the UI and export. Do not independently recalculate a displayed answer in a canvas or translate a physical failure into a plausible-looking number.
- **Keep units visible.** Prefer a unit-bearing field name (`lambdaNm`, `radiusM`, `displacementUm`) and document conversions at the boundary. Reject unknown unit strings; `toSI` (`src/core/Units.h:15`) in `phy104::Units` deliberately returns `nullopt` for spellings it does not recognize.
- **Validate the whole domain.** Reject NaN/infinity before comparisons; check physical inequalities before `asin`, square root, integer casts, and division. For uncertainties, validate a plausible input interval as well as the nominal output when the model has a boundary.
- **Name persistent state intentionally.** Use `FieldIds` and stable `persistentStateKey`s rather than translated captions, widget order, or generated object names. Keep `tests/experiment_state_keys.txt` aligned with what each page actually writes.
- **Document assumptions at the calculation.** State the sign convention, approximations, normalization, boundary behavior, and what the model omits beside the algorithm/report that uses them. A passing regression catches code drift; it does not establish scientific correctness.
- **Add a focused regression.** Pin a representative numerical value and at least one invalid/boundary case. Test a smaller reusable helper in core when possible, then add an interaction regression for wiring that a unit test cannot see.
- **Keep the patch scoped and reviewable.** Use the repository's strict warning build, preserve unrelated local edits, review screenshot differences rather than blindly updating baselines, and include the exact commands run and unavailable checks in the PR summary. See [Contributing guide](../Contributing.md) for the complete checklist.
