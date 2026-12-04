#!/usr/bin/env python3
"""Generate the single Arabic catalog (assets/i18n/ar.json) from the per-domain sources.

Every English string the application shows is translated by one lookup in one catalog. The
catalog is generated, never edited by hand; the hand-maintained sources are

    assets/i18n/src/ar-ui.json       interface labels, tooltips, buttons, menus, page titles
    assets/i18n/src/ar-content.json  strings that come from data/*.json (presets, formulas, constants)
    assets/i18n/src/ar-lessons.json  study notes and Study Hub material
    assets/i18n/src/ar-core.json     messages, notices, diagram labels and report lines from src/core, src/data

A key belongs to exactly one source file. The generator refuses to merge two sources that
define the same key, so a translation can never silently depend on load order again.

Usage:
    python3 tools/i18n/build_catalog.py           (re)write assets/i18n/ar.json
    python3 tools/i18n/build_catalog.py --check   fail when the catalog is stale, a key is defined twice,
                                                  or a key is no longer referenced by any source
    python3 tools/i18n/build_catalog.py --report  list the source literals that only the word-level
                                                  fallback in LanguageManager would translate

Only the Python standard library is used. The application build does not run this script: the
generated catalog is checked in, and --check is what keeps it honest.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE_DIR = ROOT / "assets" / "i18n" / "src"
CATALOG = ROOT / "assets" / "i18n" / "ar.json"
DYNAMIC_KEYS = ROOT / "tools" / "i18n" / "dynamic_keys.json"
SOURCES = ("ar-ui.json", "ar-content.json", "ar-lessons.json", "ar-core.json")

# Files whose text can reach the user interface. assets/i18n is excluded on purpose: it is the catalog.
SOURCE_GLOBS = ("src/**/*", "data/*.json", "assets/diagrams/*.svg", "assets/themes/*.json", "assets/styles/*")

PLACEHOLDER = re.compile(r"%[1-9]")


class CatalogError(Exception):
    pass


# --------------------------------------------------------------------------- build
def load_source(path: Path) -> dict[str, str]:
    def no_duplicates(pairs):
        seen = set()
        for key, _ in pairs:
            if key in seen:
                raise CatalogError(f"{path.name}: key {key!r} is listed twice")
            seen.add(key)
        return dict(pairs)

    try:
        data = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=no_duplicates)
    except json.JSONDecodeError as error:
        raise CatalogError(f"{path.name}: {error}") from error
    if not isinstance(data, dict):
        raise CatalogError(f"{path.name}: expected an object of English -> Arabic strings")
    for key, value in data.items():
        if not key or not isinstance(value, str):
            raise CatalogError(f"{path.name}: {key!r} must map a non-empty key to a string")
    return data


def build() -> tuple[dict[str, str], dict[str, str]]:
    catalog: dict[str, str] = {}
    origin: dict[str, str] = {}
    for name in SOURCES:
        for key, value in load_source(SOURCE_DIR / name).items():
            if key in catalog:
                raise CatalogError(f"key {key!r} is defined in both {origin[key]} and {name}; keep it in one file")
            catalog[key] = value
            origin[key] = name
    return catalog, origin


def render(catalog: dict[str, str]) -> str:
    return json.dumps(dict(sorted(catalog.items())), ensure_ascii=False, indent=2) + "\n"


# --------------------------------------------------------------------------- references
def normalize(text: str) -> str:
    """What a C++ string literal or a Qt label looks like at run time."""
    text = re.sub(r"\\u([0-9a-fA-F]{4})", lambda m: chr(int(m.group(1), 16)), text)
    return text.replace('\\"', '"').replace("\\n", "\n").replace("\\t", "\t").replace("&&", "&")


# A C++ string literal, and two or more of them in a row: the compiler concatenates those into one.
C_STRING = r'"(?:[^"\\\n]|\\.)*"'
ADJACENT_STRINGS = re.compile(rf"({C_STRING})(?:\s*({C_STRING}))+")


def join_adjacent_strings(text: str) -> str:
    """Rewrites "first " "second" as "first second", the way the compiler reads it."""
    def join(match: re.Match) -> str:
        literals = re.findall(C_STRING, match.group(0))
        return '"' + "".join(literal[1:-1] for literal in literals) + '"'

    return ADJACENT_STRINGS.sub(join, text)


def source_text() -> str:
    import html

    parts = []
    for pattern in SOURCE_GLOBS:
        for path in sorted(ROOT.glob(pattern)):
            if not path.is_file():
                continue
            text = path.read_text(encoding="utf-8", errors="ignore")
            parts.append(text)
            if path.suffix in (".cpp", ".h"):
                parts.append(join_adjacent_strings(text))   # a sentence may be split over two literals
            elif path.suffix in (".ui", ".svg"):
                parts.append(html.unescape(text))           # Qt and the SVG view show the decoded text
    return normalize("\n".join(parts))


def referenced(key: str, text: str) -> bool:
    """True when the sources can produce the key: every literal piece around its placeholders exists."""
    pieces = [piece for piece in PLACEHOLDER.split(key) if len(piece) >= 2]
    if not pieces:
        token = re.escape(normalize(key))
        return re.search(rf"(?<![A-Za-z0-9_]){token}(?![A-Za-z0-9_])", text) is not None
    return all(normalize(piece) in text for piece in pieces)


def dynamic_keys() -> set[str]:
    """Keys the sources assemble at run time, so that no single literal contains them.

    tools/i18n/dynamic_keys.json maps each such key to the place that builds it.
    """
    if not DYNAMIC_KEYS.exists():
        return set()
    listed = json.loads(DYNAMIC_KEYS.read_text(encoding="utf-8"))
    if isinstance(listed, dict):
        return set(listed)
    return set(listed)


# --------------------------------------------------------------------------- fallback report
def catalog_chain(catalog: dict[str, str]):
    """The lookup chain of LanguageManager::text() without the word-level fallback."""
    folded: dict[str, str] = {}
    ambiguous = set()
    for key, value in catalog.items():
        fold = key.casefold()
        if fold not in folded:
            folded[fold] = value
        elif folded[fold] != value:
            ambiguous.add(fold)
    for fold in ambiguous:
        folded.pop(fold, None)

    patterns = []
    for key in sorted(catalog, key=lambda k: (-len(k), k)):
        if not PLACEHOLDER.search(key):
            continue
        expression, indexes, position = "^", [], 0
        for match in PLACEHOLDER.finditer(key):
            expression += re.escape(key[position:match.start()]) + "(.+?)"
            indexes.append(int(match.group(0)[1]))
            position = match.end()
        expression += re.escape(key[position:]) + "$"
        patterns.append((re.compile(expression, re.IGNORECASE), catalog[key], indexes))

    def by_pattern(source: str) -> str:
        for expression, translation, indexes in patterns:
            match = expression.match(source)
            if not match:
                continue
            arguments: dict[int, str] = {}
            for index, number in enumerate(indexes):
                arguments.setdefault(number, match.group(index + 1))
            for number, value in arguments.items():
                translation = translation.replace(f"%{number}", value)
            return translation
        return source

    words: dict[str, str] = {}
    values: dict[str, str] = {}
    ambiguous_words = set()
    for key, value in catalog.items():
        if len(key) < 3 or key == value or "%" in key:
            continue
        letters, plain = 0, True
        for ch in key:
            if ch.isalpha():
                if ord(ch) > 0x7F:
                    plain = False
                    break
                letters += 1
            elif not (ch.isspace() or ch in "'-"):
                plain = False
                break
        if not plain or letters < 3:
            continue
        fold = key.casefold()
        if fold not in words:
            words[fold] = key
            values[fold] = value
        elif values[fold] != value:
            ambiguous_words.add(fold)
    fallback = [
        (re.compile(r"(?<![A-Za-z0-9_])" + re.escape(key) + r"(?![A-Za-z0-9_])", re.IGNORECASE), values[fold])
        for fold, key in words.items()
        if fold not in ambiguous_words
    ]
    fallback.sort(key=lambda pair: (-len(pair[0].pattern), pair[0].pattern))

    def by_fallback(source: str) -> str:
        for expression, value in fallback:
            source = expression.sub(lambda _match, value=value: value, source)
        return source

    def lookup(source: str, with_fallback: bool) -> str:
        if source.startswith("•  "):
            body = lookup(source[3:], with_fallback)
            if body != source[3:]:
                return "•  " + body
        if source in catalog:
            return catalog[source]
        if source.casefold() in folded:
            return folded[source.casefold()]
        patterned = by_pattern(source)
        if patterned != source:
            return patterned
        for separator in ("  ·  ", " · "):
            if separator not in source:
                continue
            parts = source.split(separator)
            if not 2 <= len(parts) <= 3:
                continue
            translated = [lookup(part, with_fallback) for part in parts]
            if any(a != b for a, b in zip(translated, parts)):
                return separator.join(translated)
        return by_fallback(source) if with_fallback else source

    return lookup


def literals() -> dict[str, set[str]]:
    """String literals of the sources, by text, with the files they occur in."""
    import html

    found: dict[str, set[str]] = {}

    def add(text: str, path: Path) -> None:
        found.setdefault(text, set()).add(str(path.relative_to(ROOT)))

    c_string = re.compile(r'"((?:[^"\\\n]|\\.)*)"(?:\s*"((?:[^"\\\n]|\\.)*)")*')
    unescape = re.compile(r"\\(.)")
    for pattern in ("src/**/*.cpp", "src/**/*.h", "src/**/*.ui", "data/*.json", "assets/diagrams/*.svg"):
        for path in sorted(ROOT.glob(pattern)):
            if not path.is_file():
                continue
            text = path.read_text(encoding="utf-8", errors="ignore")
            if path.suffix in (".cpp", ".h"):
                for match in c_string.finditer(text):
                    literal = "".join(unescape.sub(lambda m: {"n": "\n", "t": "\t"}.get(m.group(1), m.group(1)), piece)
                                     for piece in match.groups() if piece is not None)
                    add(literal, path)
            elif path.suffix == ".ui":
                for match in re.finditer(r"<string\b[^>]*>(.*?)</string>", text, re.S):
                    add(html.unescape(match.group(1)), path)
            elif path.suffix == ".json":
                def walk(node):
                    if isinstance(node, str):
                        add(node, path)
                    elif isinstance(node, dict):
                        for key, value in node.items():
                            walk(key)
                            walk(value)
                    elif isinstance(node, list):
                        for value in node:
                            walk(value)
                walk(json.loads(text))
            else:
                for match in re.finditer(r"<text\b[^>]*>(.*?)</text>", text, re.S):
                    if "<tspan" not in match.group(1):
                        add(html.unescape(match.group(1)), path)
    return found


def fallback_only(catalog: dict[str, str]) -> list[tuple[str, str]]:
    lookup = catalog_chain(catalog)
    needs = re.compile(r"[A-Za-z]{3}")
    result = []
    for literal, paths in literals().items():
        if len(literal) > 400 or not needs.search(literal):
            continue
        if lookup(literal, False) == literal and lookup(literal, True) != literal:
            result.append((literal, ", ".join(sorted(paths))))
    return sorted(result)


# --------------------------------------------------------------------------- entry point
def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="verify the checked-in catalog instead of writing it")
    parser.add_argument("--report", action="store_true", help="list literals that only the word-level fallback translates")
    args = parser.parse_args()

    try:
        catalog, origin = build()
    except CatalogError as error:
        print(f"error: {error}", file=sys.stderr)
        return 1

    if args.report:
        rows = fallback_only(catalog)
        print(f"{len(rows)} source literals are not in the catalog and are translated only by the word-level fallback:")
        for literal, paths in rows:
            print(f"  {literal!r}  [{paths}]")
        return 0

    if args.check:
        problems = []
        current = CATALOG.read_text(encoding="utf-8") if CATALOG.exists() else ""
        if current != render(catalog):
            problems.append("assets/i18n/ar.json is out of date: run python3 tools/i18n/build_catalog.py")
        text = source_text()
        dynamic = dynamic_keys()
        unknown = sorted(dynamic - set(catalog))
        if unknown:
            problems.append("tools/i18n/dynamic_keys.json lists keys that are not in the catalog: "
                            + ", ".join(repr(key) for key in unknown))
        stale = sorted(key for key in catalog if key not in dynamic and not referenced(key, text))
        if stale:
            problems.append(f"{len(stale)} catalog keys are no longer referenced by any source; delete them or, when "
                            "they are assembled at run time, list them in tools/i18n/dynamic_keys.json:\n  "
                            + "\n  ".join(f"{origin[key]}: {key!r}" for key in stale))
        if problems:
            for problem in problems:
                print(f"error: {problem}", file=sys.stderr)
            return 1
        by_source = ", ".join(f"{name} {sum(1 for key in origin if origin[key] == name)}" for name in SOURCES)
        print(f"catalog ok: {len(catalog)} keys ({by_source})")
        return 0

    CATALOG.write_text(render(catalog), encoding="utf-8")
    print(f"wrote {CATALOG.relative_to(ROOT)}: {len(catalog)} keys")
    return 0


if __name__ == "__main__":
    sys.exit(main())
