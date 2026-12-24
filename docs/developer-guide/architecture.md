# Architecture and data flow

This page is a map of the current implementation, not a proposal to merge layers or reorganize pages. For detailed existing findings and enforcement caveats, see [the architecture notes](../ARCHITECTURE.md).

## Source map

| Path | Responsibility |
| --- | --- |
| `src/main.cpp` | Creates the Qt application, configures per-user storage and language, constructs `App`, runs the event loop, and saves on exit. |
| `src/App.cpp`, `src/App.h` | Composition root: constructs concrete SQLite adapters, the formula services, shared context, pages, and the main window. |
| `src/core/` | Plain C++ domain models, experiment calculations/reports, formula solving, uncertainty, session value types, and export serialization. |
| `src/data/` | SQLite implementations for bundled content, preferences, session/user data, and one-time legacy imports. |
| `src/ui/` | Qt widgets, page composition, field bindings, charts/canvases, presentation, and user interaction. |
| `data/content.sqlite3` | Bundled, read-only course and application content. It is not user state. |
| `tests/` | Core/physics, data, UI, interaction, layering, and documentation-related checks. |
| `tools/` | Lua utilities for source metrics, diagram generation, and documentation checks. |

The top-level [`CMakeLists.txt`](../../CMakeLists.txt) selects C++20 and the GUI/test options, reads release metadata from the bundled database, and checks duplicated package metadata. Configuration needs the `sqlite3` CLI or Lua 5.1+ to read that database. The user-facing build requirements and commands are also in the [README](../../README.md#build-from-source).

## Build targets and layer direction

The production target graph is:

```text
PHY104OpticalAssistant
          │
      phy104_ui  ───── Qt Widgets / Svg / PrintSupport
          │
      phy104_data ──── Qt Core / Sql
          │
      phy104_core ──── standard C++
```

`phy104_core` (`src/core/CMakeLists.txt:1`) is the static core library. Its source list includes physics, expression/formula solving, reports, uncertainty, session models, and export-data builders. `phy104_data` (`src/data/CMakeLists.txt:3`) links that core to Qt Core/Sql and holds the SQLite adapters. `phy104_ui` (`src/CMakeLists.txt:19`) composes the widget/page sources and links the data and core libraries. The `PHY104OpticalAssistant` executable (`src/CMakeLists.txt:26`) is the Qt application entry point. `PHY104_BUILD_GUI=OFF` omits the Qt application target while keeping the plain-core test route available; see the [CMake options](../../CMakeLists.txt).

The code follows dependency inversion at the repository boundary: core-facing interfaces describe formula, variable, constants, preset, reference, session, and Study Hub access; the data layer implements them, while tests can provide fakes. For example, `IFormulaRepository` (`src/core/Repositories.h:13`) declares the core-facing formula load, and `SqliteFormulaRepository` (`src/data/SqliteContent.h:50`) implements it from the validated bundled-content connection. Keep SQL calls in `src/data/` and keep Qt widgets in `src/ui/`; `layering_tests` (`tests/CMakeLists.txt:22`) checks important source boundaries explicitly rather than relying on accidental linker behavior.

`IPreferences` (`src/data/Preferences.h:14`) is another boundary: the UI names grouped, typed key/value operations and transactions, not a concrete SQLite settings object. The test suite can substitute a fake implementation.

## Startup and dependency wiring

1. `main` (`src/main.cpp:201`) creates `QApplication`, points the settings adapter at `user_data.sqlite3` in the per-user app-data directory, initializes it, and installs the language manager. It then passes the executable-adjacent `data/content.sqlite3` path and the legacy session-file path into `App`.
2. `App::App` (`src/App.cpp:34`) opens and validates the bundled content database, registers the theme and translation catalogs, constructs the SQLite repositories, then creates `FormulaEngine`, `FormulaManager`, and `SolverEngine`.
3. The same constructor opens `SqliteUserStore`, creates `AppContext`, and builds the window and pages. The theme/catalog registration happens before page construction because widgets read resolved theme values while being created.
4. After all pages are installed, the main window restores its last page. When the event loop ends, `main` asks the context to save the session once more.

`SqliteContentDatabase` (`src/data/SqliteContent.h:29`) is the read-only owner of the bundled database connection. Its startup checks include SQLite integrity, the PHY104 application id, content schema version, required tables, and foreign keys; it forces query-only access. `SqliteUserStore` (`src/data/SqliteUserStore.h:16`) owns user session/Study Hub-note persistence and the backup interface. Preferences use a separate adapter over the preferences table in that same user database. For the full schema, recovery, and migration behavior, use [CONTENT.md](../CONTENT.md) and [USER_DATA.md](../USER_DATA.md); this guide does not duplicate their versioned table inventories.

## Core result contracts

The core returns plain value types; the UI formats and paints them.

- `Report` (`src/core/ExperimentReports.h:37`) carries validity/pause state, field issues, LCD-register content, notices, a core-owned headline, retained result, status, and named parameters. The headline belongs to the model/report layer: a page may arrange the chart or canvas, but should not invent a different numerical answer.
- `ModelReport` (`src/core/WaveExperiments.h:26`) pairs a `Report` with `ChartData`. `ChartData` (`src/core/WaveExperiments.h:14`) contains axis labels/ranges, one or two curves, markers, and legend text. The page paints the returned chart data.
- `DataSeries` (`src/core/ExperimentReports.h:59`) is the tabular measurement/export form: identifier, description, headers, rows, and optional fit/uncertainty metadata. `Snapshot` (`src/core/SessionLog.h:22`) combines a page's current parameters, registers, headline, series, and notes for the dashboard, reports, and export.
- `ReportContext` (`src/core/ExperimentReports.h:141`) passes the last valid report and the latest run label into report builders. This is what lets a model return a paused/error view without discarding the last good answer.

The distinction between `valid` and `paused` is intentional: a paused result means “do not treat current inputs as a new calculation,” not “erase all displayed state.” `pausedReport` (`src/core/ReportSupport.cpp:38`) builds the current-input error register, copies a retained register/headline when one exists, and labels that result stale.

## Experiment-page lifecycle

`ExperimentBase` (`src/ui/ExperimentBase.h:36`) owns the common field bindings, validation UI, per-page preference state, shared results actions, last-valid values, and “Send to Notes” behavior. `ExperimentPage` (`src/ui/ExperimentPages.h:33`) is a thin forwarding layer over that base; the traditional pages implement their experiment-specific `apply()` and `reset()` directly. `ModelPage` (`src/ui/ModelExperimentPages.h:19`) derives from `ExperimentPage` and standardizes model-backed pages around `compute()`, `updateCanvas()`, `resetFields()`, and a common controls/diagram/chart/results builder. The difference is a page-construction style within one inheritance chain, not two unrelated base hierarchies.

For a model page, the normal path is:

```text
UnitField edit or mode change
    → ExperimentBase::readFields()
    → page compute(ReportContext)
    → Report + ChartData
    → registers / issues / canvas / chart
    → AppContext::publish(Snapshot)
    → (only for a recorded run) SessionLog + persistence
```

`ModelPage::apply` (`src/ui/ModelExperimentPages.cpp:222`) makes the ordering explicit. It first reads fields, computes the model, updates registers and issues, and updates the diagram. If the model pauses, it returns before replacing the previous chart, publishing a new snapshot, or recording a run. On a valid result it stores the report as the new last-valid report, updates the chart, and publishes the snapshot. The `record` argument distinguishes a live edit/repaint from the explicit “Calculate & Simulate” action: `record=false` recalculates for display without appending a dashboard run.

`ExperimentBase::readFields` (`src/ui/ExperimentBase.cpp:307`) is the first input gate. It parses every bound field and refuses to invoke the page calculation when any text is unreadable. `applyIssues` (`src/ui/ExperimentBase.cpp:574`) maps core `FieldIssue.field` identifiers back to bindings and displays domain errors/restore controls. For a model-domain pause, the page can still redraw an input-dependent diagram while leaving the last-valid chart/results in place; the Newton-gap case is an intentional example documented in [physics models](physics-models.md#10-newtons-rings). The canvas paint lifecycle, draggable-handle signal flow, theme-safe geometry, and animation rules are described in [Graphics, motion, and direct manipulation](graphics-and-interaction.md).

## Session and export flow

`AppContext` (`src/ui/AppContext.h:18`) is the Qt-facing shared state object. Pages publish a `Snapshot`; `AppContext::publish` (`src/ui/AppContext.cpp:28`) stores it in `SessionLog` and remembers its current `DataSeries` for that experiment. `AppContext::recordRun` (`src/ui/AppContext.cpp:34`) appends a `RunRecord`, attaches the latest non-empty sweep, emits the dashboard update, and saves. The in-memory `SessionLog` (`src/core/SessionLog.h:44`) owns runs, per-experiment snapshots, notes, Equation Lab equations, and the last-export record; persistence is delegated through interfaces.

Notes are saved immediately. Equation Lab text is kept in memory as it changes and written after a typing pause; the timer is owned by `AppContext`. Per-page numeric fields and keyed control state go through `IPreferences`. A run's sweep stays with the run record, while a page's latest snapshot is the current display state. `ExportService::writeSeriesFile` (`src/ui/ExportService.cpp:50`) turns a series into CSV or a workbook byte buffer and commits the file with `QSaveFile`; the pure-core `toCsv` (`src/core/DataExport.h:21`) and workbook builders do not open UI dialogs or choose output paths.

## Where a change belongs

- A new formula, variable, constant, preset, bundled translation, or study topic is a content-database change; follow [CONTENT.md](../CONTENT.md), not a new hard-coded UI constant.
- A physics relation, edge case, uncertainty calculation, report/headline, chart data, or solver algorithm belongs in `src/core/` and should be tested without a GUI when possible.
- SQLite schema/persistence/migration/backup belongs in `src/data/`; preferences and session state use separate interfaces even though they share the user database file.
- A widget, binding, canvas, chart rendering, responsive layout, keyboard behavior, or localized presentation belongs in `src/ui/`.
- Tests should exercise the narrowest useful layer first, then cover the integration path when UI behavior or persistence wiring changes.
