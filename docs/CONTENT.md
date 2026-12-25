# Bundled course content: `data/content.sqlite3`

All learning content the application ships — formulas, variables, physical constants, chapters,
keyboard definitions, optics presets, reference topics, Study Hub chapters, the study-note
catalog — together with the bundled UI themes, the Arabic translation catalog and the release
metadata — lives in one SQLite database, `data/content.sqlite3`, next to the executable (the
installer ships the `data/` folder). It is the **only** source of truth for that content: the
JSON files that used to hold it are gone.

This is a different database from `user_data.sqlite3`:

| | `content.sqlite3` | `user_data.sqlite3` |
| --- | --- | --- |
| Holds | The course: 62 solver formulas, 95 variables, constants, chapters, … | The user: session, notes, preferences |
| Written by the app | Never — opened read-only | Yes (saves) |
| Touched by app updates | Yes, replaced wholesale | Never |
| Edited by | Course maintainers, with `sqlite3` | The application UI |

## How the application opens it

`SqliteContentDatabase` (`src/data/SqliteContent.cpp`) opens the file read-only and validates it
before any repository reads a row; a missing, unreadable or foreign file fails closed at startup
with a readable error instead of starting with empty content:

- `PRAGMA quick_check` must report `ok`;
- `PRAGMA application_id` must be 1346918723 (`0x50485943`, "PHYC") — this is what prevents
  accidentally pointing the app at `user_data.sqlite3` or at a database from another application;
- `PRAGMA user_version` must be `3` (schema version 2 added `themes`, `theme_colors`,
  `translations` and `meta`; schema version 3 adds the translated `formulas.description` field;
  a higher value means the database was created by a newer application version);
- every table the repositories need must exist (`sqlite_master`), and `PRAGMA foreign_key_check`
  must return no rows. `tests/test_data.cpp` additionally parses `packaging/nix/version.nix` and
  refuses to pass when it and `meta` disagree;
- the connection itself is forced read-only (`PRAGMA query_only = ON`, plus a best-effort
  `QSQLITE_OPEN_READONLY` open option), so the app cannot write through it.

The repositories in `src/data/SqliteContent.{h,cpp}` implement the same read-only repository
interfaces (`src/core/Repositories.h`) the JSON implementations used, so the rest of the
application does not know the content is SQLite.

## Editing the content

Edit the database directly with the `sqlite3` tool and commit the binary with your change:

```sh
sqlite3 data/content.sqlite3
.tables
.schema formulas
SELECT id, name FROM formulas ORDER BY sort_order;
```

Rules that keep the application healthy:

- `meta` holds the release metadata (`version`, `name`, `description`, `build.*`, `features`,
  `attribution.*`, `michelson_convention.*`). CMake reads it at configure time and refuses to
  configure when `packaging/aur/PKGBUILD`, `packaging/aur/.SRCINFO`, `packaging/nix/version.nix`
  or `docs/releases/<version>.md` declare a different version, so bump them together.
  `packaging/nix/version.nix` is the Nix entry for the same strings; keep it in sync.
- `themes` and `theme_colors` hold 16 bundled palettes (`sort_order` dense, `dark` 1 for the 10
  dark themes) × 41 colour keys; `theme_colors.hex` must be `#rrggbb`. Appearance offers 14 regular
  choices: the Nord rows stay in this catalog to load older saved preferences, while their colors
  are mirrored by the Equation Lab-unlocked Nou Elan variants.
- `formulas.description` is the concise explanation shown beside the selected equation. Keep it
  scientifically qualified (state approximations or setup assumptions when they matter), and add
  its Arabic rendering to `translations` with the exact English description as the key and owner
  `content`. The formula's `chapter` is its existing course category; variable ids in `equation`
  resolve through `variables.symbol`, `name`, `description`, and `unit` to the matching input row.
- `translations` holds the Arabic catalog (`key`, `translation`, `owner` ∈ `ui`/`content`/`lessons`/`core`).
  Edit rows with `sqlite3`; `data_tests` checks that keys are unique, values are Arabic,
  `%1`…`%9` placeholders match their key, no `[cite:`/`TODO`/`FIXME` markers survive, and every
  term of `docs/ARABIC_GLOSSARY.md` appears (with its "Avoid" forms banned).
- Keep the `sort_order` column of each parent table dense and unique (0, 1, 2, …): it defines the
  course order and the order formulas are shown in. `ORDER BY sort_order` is what every
  repository reads.
- Add a row with the next free `sort_order`, or renumber deliberately in one transaction.
- `formula_unit_overrides`, `study_rules`, `study_topic_constants`, `study_note_content`,
  `study_note_equations`, `reference_equations` and `keyboard_group_keys` are keyed by their
  parent and a `sort_order`/`column_index`; keep those unique too.
- Recreate the file from scratch only deliberately, and finish a rebuild with the identity pragma:

  ```sh
  sqlite3 data/content.sqlite3 "PRAGMA application_id = 1346918723; PRAGMA user_version = 3;"
  ```
- After editing, run the test suite. `tests/test_data.cpp` re-reads the shipped database and
  checks the counts (7 chapters / 62 formulas / 95 variables / 24 study notes / 10 Study Hub
  topics / 6 reference topics / 4 scientific keyboard pages), every foreign key, `quick_check`,
  the application id and the schema version, that every formula parses, and that it can be
  solved back from its variables. `tests/test_interaction.cpp` drives the running application
  against the same file.

The database is a release artifact: ship the updated `data/content.sqlite3` with the next
release. Do not edit it on a user's machine; the next update would replace it anyway.

## What ships in the file today

`chapters` (7) · `variables` (95) · `formulas` (62) · `formula_unit_overrides` (6, e.g. Malus' law
`phi` in degrees) · `constants` (6) · `optics_media` (6) · `light_sources` (6) ·
`reference_topics` (6) + `reference_equations` (11) · `unit_discipline` (1) · `study_topics` (10) +
`study_rules` (30) + `study_topic_constants` (27) · `study_notes` (24) + `study_note_content` (138) +
`study_note_equations` (93) · `keyboard_groups` (5) + `keyboard_group_keys` (47) ·
`scientific_pages` (4) + `scientific_keys` (94) · `meta` (14) · `themes` (16) + `theme_colors`
(656) · `translations` (3115, including the 62 Arabic formula explanations)

The sourced solver-formula additions were cross-checked against OpenStax *University Physics, Volume 3*
(CC BY-NC-SA 4.0): [Images Formed by Plane Mirrors](https://github.com/openstax/osbooks-university-physics-bundle/blob/2300d5b8ca2571dacc6ec25ebef56ba8d49000a2/modules/m58527/index.cnxml),
[Images Formed by Refraction](https://github.com/openstax/osbooks-university-physics-bundle/blob/2300d5b8ca2571dacc6ec25ebef56ba8d49000a2/modules/m58529/index.cnxml),
[Thin Lenses](https://github.com/openstax/osbooks-university-physics-bundle/blob/2300d5b8ca2571dacc6ec25ebef56ba8d49000a2/modules/m58530/index.cnxml),
[Simple Magnifier](https://github.com/openstax/osbooks-university-physics-bundle/blob/2300d5b8ca2571dacc6ec25ebef56ba8d49000a2/modules/m58533/index.cnxml),
[Microscopes and Telescopes](https://github.com/openstax/osbooks-university-physics-bundle/blob/2300d5b8ca2571dacc6ec25ebef56ba8d49000a2/modules/m58534/index.cnxml),
[Young’s Double-Slit Interference](https://github.com/openstax/osbooks-university-physics-bundle/blob/2300d5b8ca2571dacc6ec25ebef56ba8d49000a2/modules/m58537/index.cnxml),
[Thin-Film Interference](https://github.com/openstax/osbooks-university-physics-bundle/blob/2300d5b8ca2571dacc6ec25ebef56ba8d49000a2/modules/m58540/index.cnxml),
and [Dispersion](https://github.com/openstax/osbooks-university-physics-bundle/blob/2300d5b8ca2571dacc6ec25ebef56ba8d49000a2/modules/m58512/index.cnxml).
Relations not stated there as stand-alone formulae (including mirror rotation and small-angle
specializations) are derived from reflection/refraction geometry. The Study Hub retains the source’s
specific 60° angle-bisector ray construction and the ideal parallel-mirror example. It also includes
the finite-angle two-mirror image-count rule only in qualified form: with q = 360°/θ, use
N = floor(q) for noninteger q; for integer q use N = q − 1 when q is even or the object is on the
angle bisector, and N = q for odd q with an off-bisector object. The shortcut N = 360°/θ − 1 is
therefore not stated unconditionally. The notes retain the relevant sign conventions, regimes,
approximations, and final-image conditions.

`variables.default_value` is usually `''`; the near-point distance `Dnear` defaults to the
conventional 0.25 m, which users may change for their own vision. Constants pre-fill the calculator
through a different path, and the loader also reads any pre-filled variable value.
