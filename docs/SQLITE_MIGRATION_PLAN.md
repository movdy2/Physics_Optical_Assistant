# SQLite persistence migration plan

## Scope and inventory

Two separate SQLite databases are involved. Only user-authored state belongs in the user-data database (`user_data.sqlite3`, in the per-user application data directory). Bundled learning content lives in the bundled content database (`data/content.sqlite3`, shipped with the executable) and is read-only at runtime; it is described in [`CONTENT.md`](CONTENT.md).

| Existing store | User data | Current behavior | Migration target |
| --- | --- | --- | --- |
| `optics_lab.phy` | Saved calculation runs and optional sweep data; current snapshots, LCD registers and any snapshot series; session Notes Markdown; Equation Lab equations; session number; most recent export record | Versioned JSON schema 1–7. The versions before the database saved with `QSaveFile`, parsed into a temporary `SessionLog` before replacing live state and rewrote older schemas in place; the application no longer contains that store. `readLegacySessionFile()` (`src/data/LegacyJson.h`) opens the file read-only and migrates the schema in memory. | SQLite `session_metadata`, `session_runs`, `session_snapshots`, and `session_equations`, with `session_state.payload_json` retained as an atomic compatibility shadow. Preserve IDs, order, nullable/non-finite numeric values, text, and latest-export metadata. |
| `study_hub_notes.json` | Chapter-keyed full note text and optional summary | Versioned JSON schema 1–2. The versions before the database saved atomically; `readLegacyStudyHubNotes()` (`src/data/LegacyJson.h`) reads the file and rejects malformed or unsupported files without replacing the in-memory notes. The application no longer writes it. | `study_hub_notes(chapter_key PRIMARY KEY, text, summary)` table. |
| `QSettings` (`PHY104/PHY104OpticalAssistant`) | Theme ID/dark setting, UI scale, interface language, last page, and per-experiment field values | Platform-native settings backend; experiment fields are written at window close and restored the first time a page opens. | A key/value `preferences` table preserves logical keys and primitive QVariant-compatible values. The QSettings source is imported once and left unchanged. |
| `data/*.json` | None; shipped catalog/configuration | Was: read-only JSON files. **Done (2026-12-08):** migrated to `data/content.sqlite3` (application id "PHYC", schema version 1, 20 tables); the JSON files are removed. `SqliteContent.{h,cpp}` implements the read-only repository interfaces on top of it; the file ships with the application and is never written at runtime. | ~~Remain JSON~~ → `data/content.sqlite3`, see [`CONTENT.md`](CONTENT.md). |

The session and user-database paths are assembled in `src/main.cpp` and `src/App.cpp` under `QStandardPaths::AppDataLocation`; the legacy Study Hub note file is beside them. The preferences importer reads the old Qt organization/application settings scope once, while current preference reads and writes use the same SQLite database as sessions and personal notes.

## First database version (implemented foundation)

- SQLite is accessed through Qt's `QSQLITE` driver. Foreign keys are enabled, writes use prepared statements, WAL journaling and `synchronous=FULL` are requested, and schema versions 1–3 are recorded in `schema_migrations`. Version 2 adds the per-source import ledger; version 3 adds normalized session entities and migrates any existing SQLite session payload transactionally.
- `session_state` keeps a transactional canonical JSON shadow for migration/recovery compatibility; `session_metadata`, `session_runs`, `session_snapshots`, and `session_equations` are the live session source of truth. Run IDs/order, sweep payloads, snapshots/registers, Markdown, equations, session number and latest export are reconstructed with parity against the version-1–7 JSON codec. Session rows and their JSON shadow update in the same transaction.
- `study_hub_notes(chapter_key, text, summary)` is active from schema version 1 and receives a versioned, transactional one-time import tracked by `source_imports` in version 2. `preferences(key, value_json)` is wired through a QSettings-compatible adapter. The one-time QSettings import retains primitive QVariant type names and values (theme/language strings, booleans, page indices and numeric experiment fields); the source QSettings backend remains untouched.
- A legacy `.phy` file is opened read-only and decoded in memory, so the schema upgrade can never rewrite the source. Only after it parses successfully is the canonical document inserted into SQLite in a transaction. Presence of the singleton session row makes retries idempotent. The original file is not removed or modified.
- A malformed legacy session or notes file, unsupported future schema, corrupt SQLite file, or malformed stored preference fails closed (startup reports an error); it must not be interpreted as empty state and overwritten.
- `SqliteUserStore::backupTo` uses SQLite's consistent `VACUUM INTO` snapshot, validates the copied database with `quick_check` and its schema version, and refuses to overwrite a destination. It is exposed in the interface as Settings ▸ Back up user data…, which flushes pending writes first; restoring is a documented manual procedure (`docs/USER_DATA.md`).

Current tables and ownership are:

```sql
schema_migrations(version INTEGER PRIMARY KEY, applied_at_utc TEXT NOT NULL)
session_state(id INTEGER PRIMARY KEY CHECK(id = 1), payload_json TEXT NOT NULL, updated_at_utc TEXT NOT NULL) -- compatibility shadow
session_metadata(id INTEGER PRIMARY KEY CHECK(id = 1), session_number INTEGER NOT NULL, notes TEXT NOT NULL, last_export_json TEXT NOT NULL)
session_runs(run_id INTEGER PRIMARY KEY, ordinal INTEGER NOT NULL UNIQUE, experiment TEXT NOT NULL, description TEXT NOT NULL, result TEXT NOT NULL, valid INTEGER NOT NULL, series_json TEXT NOT NULL)
session_snapshots(experiment TEXT PRIMARY KEY, ordinal INTEGER NOT NULL UNIQUE, payload_json TEXT NOT NULL)
session_equations(ordinal INTEGER PRIMARY KEY, equation TEXT NOT NULL)
study_hub_notes(chapter_key TEXT PRIMARY KEY, text TEXT NOT NULL, summary TEXT NOT NULL)
preferences(key TEXT PRIMARY KEY, value_json TEXT NOT NULL)
source_imports(source_key TEXT PRIMARY KEY, imported_at_utc TEXT NOT NULL)
```

Session row writes, note replacement/import, and QSettings import each use transactions. `source_imports` records completed QSettings/Study Hub imports; a session row is the idempotency marker for `.phy`. The settings adapter records a QVariant type name alongside its JSON-compatible primitive value.
The UI and the business layer reach the preferences through the `IPreferences` interface (`src/data/Preferences.h`: grouped key/value access and nested transaction scopes). `SqliteSettings` implements it; no file under `src/ui` or `src/core` names a SQLite type.

## Normalized session schema (version 3)

The live session uses stable run IDs plus ordinals, separate metadata/equation/snapshot tables, and JSON subdocuments only for complex snapshot and sweep structures. The previous singleton JSON document remains a shadow until normalized-read parity and restore behavior have been verified in CI. Version 3 migrates old singleton payloads into these tables in one transaction; future changes must use a new schema version.

## One-time import and failure safety

1. Open/create the SQLite database and apply schema migrations in one transaction at a time.
2. Detect an import marker per source (`phy-session`, `study-hub-notes`, `qsettings`) so interrupted imports can be retried idempotently.
3. Parse legacy files without modifying the source. The `.phy` codec runs on the bytes read from the file, so its schema upgrade cannot mutate the original file; the application contains no code that writes a legacy file.
4. Import a complete source in a transaction. On any parse, constraint, or write failure, roll back and fail startup with the retained legacy source untouched; never replace it with an empty session.
5. Verify source and target counts plus a canonical field-by-field comparison for representative fixtures before writing the import marker.
6. Keep `.phy`, `study_hub_notes.json`, and QSettings untouched as point-in-time migration inputs until at least one released version has verified database reads/writes and an explicit restore path. They are not synchronized with later SQLite edits. Do not silently delete or rename them.
7. Only after migration and compatibility tests are stable should application startup prefer SQLite. Keep an export/backup path and document the database location.

## Progress and remaining work

1. **Done:** Add a SQLite session store behind `ISessionStore` and a notes repository behind `IStudyHubNotesStore`; keep bundled JSON repositories read-only. **Done:** the preferences are reached through `IPreferences` (`src/data/Preferences.h`), so no UI or core file names the SQLite settings class. Session state and personal Study Hub notes now use `user_data.sqlite3` in the per-user app-data directory. `.phy` and `study_hub_notes.json` are retained unchanged as point-in-time migration inputs (not ongoing backups).
2. **Done:** Add an initial database schema/version ledger, transactional session and notes writes, startup imports, strict failure behavior, and regression tests for parity and byte-for-byte backup retention. **Done:** a test compares the legacy stores with the database after the one-time import (session document field for field and re-exported `.phy` bytes, Study Hub notes, every preference with its type, one row per item, import markers) and completes an interrupted first start without importing the session again.
3. **Done in this increment:** Move Study Hub personal notes to the SQLite `study_hub_notes` repository; transactionally import legacy notes schema versions 1–2 using a per-source marker; leave the JSON source untouched.
4. **Done in this increment:** Migrate theme, UI scale, language, last-page and experiment-field preferences from QSettings to SQLite, preserving primitive QVariant types and leaving the QSettings source untouched.
5. **Done:** Add a consistent, validated SQLite backup snapshot API that refuses overwrites; tests reopen the snapshot and check session and personal notes. **Done:** Settings ▸ Back up user data… writes that snapshot after flushing the session, the Study Hub notes and the experiment state; `docs/USER_DATA.md` documents the database location, the write-ahead log sidecars and the restore procedure, and a test follows that procedure end to end. **Remaining:** an in-app restore; today it is a manual copy while the application is closed.
6. **Done in this increment:** Compare every normalized session load against the compatibility shadow and reject mismatches; exercise the JSON session codec's migrations from `.phy` schemas 1–7; cover Study Hub notes schemas 1–2; and inject failed session/note writes to verify rollback. Tests also reject damaged normalized rows, a mismatched session shadow, truncated and future-version databases, and malformed stored preferences. SQLite-import tests now cover `.phy` source versions 1–7 and verify the original files remain byte-for-byte unchanged. **Done:** the dynamic experiment-state preference keys are inventoried in `tests/experiment_state_keys.txt` (each page's `stateVersion`, the ids of its bound fields and its keyed controls, with the type written for each). The interaction test fails when the pages, the file and the keys written to SQLite disagree, or when a key depends on the interface language; the data test imports every key from legacy QSettings and round-trips it through SQLite with its type. **Remaining:** extend normalization of complex sweep/snapshot subdocuments if SQL-level inspection requires it before considering legacy removal.
7. **Done:** the legacy write implementations are removed. `JsonSessionStore` and `saveStudyHubNotes()` are deleted; `src/data/LegacyJson.{h,cpp}` keeps the `.phy` document codec (still used for the compatibility shadow) and the two read-only importers, and `JsonRepositories` held only the bundled content, which remained JSON. `docs/USER_DATA.md` and the tests were updated with it: the fixtures are written the way the old versions wrote them, and every import test checks that the source files are byte-for-byte unchanged. **Done (2026-12-08):** the bundled content is SQLite too. `data/*.json` were converted to `data/content.sqlite3` (verified field for field against the JSON before the files were deleted); `SqliteContent.{h,cpp}` validates it at startup (`quick_check`, application id "PHYC", schema version, required tables, `foreign_key_check`, query-only connection) and implements the read-only repository interfaces on it. See [`CONTENT.md`](CONTENT.md).

The SQLite cutover adds Qt Sql and deploys SQL plugins for Windows and AppImage packaging. QSettings, `optics_lab.phy` and `study_hub_notes.json` are now import-only and remain untouched as point-in-time migration sources.
