# User data: location, backup and restore

Everything the application keeps for one user is in one SQLite database, `user_data.sqlite3`: the
lab session (saved calculations and their sweeps, the current snapshots, the Notes Markdown, the
Equation Lab equations, the last export), the personal Study Hub notes, and the preferences (theme,
display scale, interface language, last page, experiment field values and control states). The
The bundled course content in the read-only `data/content.sqlite3` (see [`CONTENT.md`](CONTENT.md)) is not part of it.

## Where it lives

The database is in the per-user application data directory (`QStandardPaths::AppDataLocation`):

| Platform | Directory |
| --- | --- |
| Linux | `~/.local/share/PHY104OpticalAssistant/` |
| Windows | `%APPDATA%\PHY104OpticalAssistant\` (`C:\Users\<user>\AppData\Roaming\PHY104OpticalAssistant\`) |
| Flatpak | `~/.var/app/io.github.movdy2.PhysicsOpticalAssistant/data/PHY104OpticalAssistant/` |

The directory holds:

| File | What it is |
| --- | --- |
| `user_data.sqlite3` | The database. |
| `user_data.sqlite3-wal`, `user_data.sqlite3-shm` | The write-ahead log and its index. They exist while the application is running and can remain when it is killed; after a clean close they are merged into the database and removed. |
| `optics_lab.phy`, `study_hub_notes.json` | The files of the versions before the database (see [Retained legacy files](#retained-legacy-files)). |

## Backup

**In the application:** Settings (at the bottom of the sidebar) ▸ **Back up user data…**. Choose
where to save the file. The application first writes what is still only on screen — Equation Lab
text that was waiting for its pause, Study Hub note edits, the field values of the experiment pages
— and then writes a consistent snapshot of the whole database. The snapshot is made with SQLite's
`VACUUM INTO` into a temporary file, checked (`PRAGMA quick_check` and the schema version) and only
then given the name you chose. An existing file is never overwritten: choose another name if the
backup is refused.

The result is one self-contained file. It has no `-wal`/`-shm` sidecars and can be copied or
archived like any other file.

**By hand:** close the application first, then copy `user_data.sqlite3` together with the two
sidecar files if they are still there. Copying only `user_data.sqlite3` while the application is
running gives an incomplete database, because the newest writes are in the write-ahead log.

## Restore

A backup replaces the whole database; it is not merged with what is there. To restore:

1. Close the application.
2. In the data directory, rename the current `user_data.sqlite3` (for example to
   `user_data.sqlite3.before-restore`) and keep it until the restored data is what you want.
3. Delete `user_data.sqlite3-wal` and `user_data.sqlite3-shm` if they exist. A write-ahead log that
   belongs to the old database must not be replayed on top of the restored file.
4. Copy the backup file into the directory as `user_data.sqlite3`.
5. Start the application.

If the backup is damaged, or was written by a newer version of the application, startup reports an
error instead of starting with an empty database. Put the file from step 2 back in that case.

The personal Study Hub notes and the preferences are restored with the session: they are all in the
same file. An experiment page shows its saved field values the first time it is opened.
`backupUserDataWritesARestorableSnapshot` in `tests/test_interaction.cpp` takes a backup, follows
the steps above in an empty directory and starts the application from the restored file.

## If the application does not start

The application refuses to start when the user database or one of the old files cannot be read,
instead of starting with an empty store and overwriting what is there. It shows the reason, says
that nothing was changed, and names the user-data folder. The messages and what to do about them:

| Message | What it means | What to do |
| --- | --- | --- |
| `The user-data database was created by a newer application version.` | The database was written by a newer version than the one installed. | Start the newer version, or restore a backup this version made. |
| `SQLite quick_check reported database corruption.` or another SQLite message (`database is locked`, `disk I/O error`, …) | The database file is damaged or cannot be opened. | Check permissions and free space. If it stays, rename `user_data.sqlite3`, delete `user_data.sqlite3-wal` and `user_data.sqlite3-shm`, and start again: the old files are imported into a new database. Otherwise copy a backup into its place. |
| `A stored preference is malformed: <key>` | One stored preference cannot be decoded. | As above. |
| `The normalized session and compatibility shadow do not match.`, `Normalized session metadata is missing.`, `A stored run data series is invalid.` | The session tables of the database are damaged. | As above. |
| `The legacy session could not be validated; its source was retained.` | `optics_lab.phy` is not a valid session file. | Rename `optics_lab.phy` to start with an empty session, or put a good copy in its place. The file is not modified. |
| `Could not import personal Study Hub notes: …` | `study_hub_notes.json` is malformed or of an unsupported version. | Rename the file to start without the old notes, or put a good copy in its place. |
| `Could not create the user-data directory…` | The per-user data folder cannot be created or written. | Check permissions and free space on the folder. |

A renamed file stays in the folder until you delete it, so nothing is lost by starting again.

## Retained legacy files

The versions before the database kept the session in `optics_lab.phy`, the personal Study Hub notes
in `study_hub_notes.json` (both in the data directory) and the preferences in the platform settings
store (`HKEY_CURRENT_USER\Software\PHY104\PHY104OpticalAssistant` on Windows,
`~/.config/PHY104/PHY104OpticalAssistant.conf` on Linux).

The first start after the upgrade imported each of them once, after checking that they parse, and
left the originals untouched. Since then the application reads and writes only the database. The
old files are a record of the moment of the import: they are not updated when the database changes,
so they are not backups. The application contains no code that writes them: it opens them read-only
for the import and never deletes or rewrites them; keep them until you have a
backup you trust, then remove them if you wish.

Windows only: the old preference store was the registry, whose key names are case-insensitive.
Two experiment fields whose ids differ only by case therefore shared one stored value there: on
the Diffraction Grating page the order `m` and the illuminated slit count `M`. The import copies
that single value under the key name the registry held, and the other field starts from its
default. The database compares key names case-sensitively, so the two are kept apart from then
on.

### What the import copies

Everything the old stores held is in the database after the first start:

| Old store | In the database |
| --- | --- |
| `optics_lab.phy` | Every saved calculation with its sweep, every experiment snapshot with its registers, the session Notes Markdown, the Equation Lab equations, the last export record and the session number. |
| `study_hub_notes.json` | Every personal Study Hub note, text and summary. |
| Platform settings store | Every preference: theme, dark flag, interface scale, language, last page, and the field values and control states of the experiment pages, each with the type it had. |

The import does not change the old files and does not delete them. `tests/test_data.cpp` compares
the contents before and after the import: the session field for field, the notes, every preference
with its type, and the number of rows in each table. If a first start was interrupted, the next
start imports what is missing and keeps what is already there.

## CSV export and spreadsheet safety

CSV exports are UTF-8, comma-separated tables. Optional metadata appears before the column header
as one comment record per value, with a leading `#` marker. Each complete comment record is quoted
as a CSV field when it contains a comma or quote, so spreadsheet readers do not split it into extra
columns. In metadata only, backslashes, carriage returns, line feeds and tabs are written as the
visible sequences `\\`, `\r`, `\n` and `\t`; this keeps a pasted note or analysis value from
creating new CSV records. A reader that wants the original metadata must decode those sequences in
that order (backslash pairs first).

A text header whose first ASCII-whitespace-trimmed character is `=`, `+`, `-` or `@` gets a leading apostrophe
to reduce spreadsheet-formula injection risk. Numeric measurement cells are still exported as
numbers and are not prefixed. CSV readers may retain that apostrophe as part of a header; this is a
security/round-trip tradeoff, and CSV quoting by itself would not reliably prevent a spreadsheet
from evaluating formula-like text. Always inspect files from untrusted sources before opening them
in a spreadsheet program.

## Privacy

Everything the application keeps for a user stays on that user's computer. The application makes
no network connections: the database is a file in the user's own data directory, written by SQLite
through Qt's SQLite driver, and nothing is uploaded or shared.

What the file contains is what the user typed and what the application computed for them:

| In the database | What it is |
| --- | --- |
| Lab session | The saved calculations with their sweeps, the experiment snapshots with their registers, the Notes Markdown, the Equation Lab equations, and the path, format and time of the last export. |
| Personal Study Hub notes | The note text and the summary of every chapter the user wrote in. |
| Preferences | The theme, the display scale, the interface language, the last page opened, and the field values and control states of the experiment pages. |

- **The file is not encrypted.** Anyone who can read it can read the notes in it: another account
  on the same computer, a backup service that copies the folder, a shared machine.
- **A backup is a complete copy.** Settings ▸ **Back up user data…** writes the whole database.
  Treat the backup like the database, and do not attach either to a bug report.
- **The old stores still hold the same data.** `optics_lab.phy`, `study_hub_notes.json` and the
  platform settings store (the registry key on Windows, the configuration file on Linux) keep what
  they held at the moment of the import. The application no longer writes them, and it does not
  delete them either; remove them yourself once you have a backup you trust.
- **The diagnostic report is the exception.** **Save diagnostics…** on the Export page writes the
  application and Qt versions, the build, the operating system and CPU, the locale, the interface
  language and theme, the current page, the two schema versions and the number of saved
  calculations. It excludes notes, experiment inputs and filesystem paths, so it is safe to attach
  to a bug report.
- **The write-ahead log holds the newest writes.** While the application runs,
  `user_data.sqlite3-wal` and `user_data.sqlite3-shm` sit beside the database; they are removed
  after a clean close.
