#!/usr/bin/env python3
"""Dump every text value of data/content.sqlite3 as NUL-separated UTF-8.

tools/i18n/build_catalog.lua calls this to reconstruct the text corpus the Arabic
catalog was built from: the bundled content moved from data/*.json to the SQLite
content database, and plain Lua cannot read SQLite. Requires python3 with the
sqlite3 module (the standard library).
"""
import sqlite3
import sys


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: dump_content_strings.py <path-to-content.sqlite3>")
    database = sqlite3.connect(sys.argv[1])
    try:
        tables = [row[0] for row in database.execute("SELECT name FROM sqlite_master WHERE type = 'table'")]
        for table in sorted(tables):
            columns = [row[1] for row in database.execute(f"PRAGMA table_info({table})")
                       if "TEXT" in str(row[2]).upper()]
            for column in sorted(columns):
                for (value,) in database.execute(f'SELECT "{column}" FROM "{table}"'):
                    if value:
                        sys.stdout.buffer.write(str(value).encode("utf-8") + b"\0")
    finally:
        database.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
