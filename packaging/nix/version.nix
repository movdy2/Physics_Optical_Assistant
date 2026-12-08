# The release metadata of data/content.sqlite3 (its `meta` table), for the Nix package, which
# cannot read SQLite at evaluation time. CMake refuses to configure while this file drifts from
# the database (see the check next to PHY104_CONTENT_DB in CMakeLists.txt). Keep it in sync with:
#   sqlite3 -readonly data/content.sqlite3 "SELECT key, value FROM meta"
{
  version = "4.0.0";
  name = "PHY104 Optical Assistant";
  description = "Offline optics lab and study companion for PHY104";
}
