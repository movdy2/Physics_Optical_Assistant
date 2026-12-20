#!/usr/bin/env python3
"""Recompute the source and experiment-page constructor counts in docs/ARCHITECTURE.md."""

from __future__ import annotations

import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def tracked_sources(directory: str) -> list[Path]:
    result = subprocess.run(
        ["git", "ls-files", "--", directory],
        cwd=ROOT,
        check=True,
        capture_output=True,
        text=True,
    )
    return [ROOT / name for name in result.stdout.splitlines()]


def line_count(path: Path) -> int:
    return path.read_text(encoding="utf-8").count("\n")


def mask_cpp(text: str) -> str:
    """Blank comments and literal contents while preserving newlines and code braces."""
    out = list(text)
    i = 0
    state = "code"
    quote = ""
    raw_terminator = ""

    while i < len(text):
        if state == "code":
            raw = re.match(r'(?:u8|u|U|L)?R"([^ ()\\\t\r\n]{0,16})\(', text[i:])
            if raw:
                raw_terminator = ")" + raw.group(1) + '"'
                for j in range(i, i + raw.end()):
                    if text[j] != "\n":
                        out[j] = " "
                i += raw.end()
                state = "raw"
            elif text.startswith("//", i):
                out[i] = out[i + 1] = " "
                i += 2
                state = "line-comment"
            elif text.startswith("/*", i):
                out[i] = out[i + 1] = " "
                i += 2
                state = "block-comment"
            elif text[i] in ('"', "'"):
                quote = text[i]
                out[i] = " "
                i += 1
                state = "quoted"
            else:
                i += 1
        elif state == "line-comment":
            if text[i] == "\n":
                state = "code"
                i += 1
            else:
                out[i] = " "
                i += 1
        elif state == "block-comment":
            if text.startswith("*/", i):
                out[i] = out[i + 1] = " "
                i += 2
                state = "code"
            else:
                if text[i] != "\n":
                    out[i] = " "
                i += 1
        elif state == "quoted":
            if text[i] == "\\":
                out[i] = " "
                i += 1
                if i < len(text):
                    if text[i] != "\n":
                        out[i] = " "
                    i += 1
            elif text[i] == quote:
                out[i] = " "
                i += 1
                state = "code"
            else:
                if text[i] != "\n":
                    out[i] = " "
                i += 1
        else:  # raw string
            if text.startswith(raw_terminator, i):
                for j in range(i, i + len(raw_terminator)):
                    if text[j] != "\n":
                        out[j] = " "
                i += len(raw_terminator)
                state = "code"
            else:
                if text[i] != "\n":
                    out[i] = " "
                i += 1

    return "".join(out)


def constructor_lines(path: str, class_name: str) -> int:
    text = (ROOT / path).read_text(encoding="utf-8")
    masked = mask_cpp(text)
    match = re.search(r"\b" + re.escape(class_name) + r"::" + re.escape(class_name) + r"\s*\(", masked)
    if not match:
        raise RuntimeError(f"constructor not found: {class_name} in {path}")

    opening = masked.find("{", match.end())
    if opening < 0:
        raise RuntimeError(f"constructor body not found: {class_name} in {path}")
    depth = 0
    closing = -1
    for position in range(opening, len(masked)):
        if masked[position] == "{":
            depth += 1
        elif masked[position] == "}":
            depth -= 1
            if depth == 0:
                closing = position
                break
    if closing < 0:
        raise RuntimeError(f"unbalanced constructor body: {class_name} in {path}")

    first_line = masked.count("\n", 0, opening)
    last_line = masked.count("\n", 0, closing)
    return sum(bool(line.strip()) for line in masked.splitlines()[first_line : last_line + 1])


def main() -> None:
    print("Tracked source counts (working-tree contents):")
    for directory in ("src/core", "src/data", "src/ui"):
        paths = tracked_sources(directory)
        sources = [path for path in paths if path.suffix in {".cpp", ".h", ".hpp"}]
        forms = [path for path in paths if path.suffix == ".ui"]
        total_lines = sum(line_count(path) for path in sources)
        print(f"  {directory}: {total_lines} lines, {len(sources)} sources, {len(forms)} .ui")

    family_a = [
        ("src/ui/ExperimentPages.cpp", name)
        for name in ("RefractionPage", "LensesPage", "PrismsPage", "WavePage")
    ] + [("src/ui/ThickLensPage.cpp", "ThickLensPage")]
    family_b = [
        ("src/ui/ModelExperimentPages.cpp", name)
        for name in (
            "NewtonRingsPage",
            "MichelsonPage",
            "ThinFilmPage",
            "GratingPage",
            "SingleSlitPage",
            "PolarizationPage",
        )
    ] + [("src/ui/SphericalRefractionPage.cpp", "SphericalRefractionPage")]

    def report(label: str, pages: list[tuple[str, str]]) -> None:
        counts = [(name, constructor_lines(path, name)) for path, name in pages]
        total = sum(lines for _, lines in counts)
        print(f"{label}: {len(counts)} pages, {total} constructor lines, {total / len(counts):.1f} per page")
        for name, lines in counts:
            print(f"  {name}: {lines}")

    print("\nConstructor-body source lines (blank/comment-only lines excluded):")
    report("  ExperimentPage family", family_a)
    report("  ModelPage family", family_b)


if __name__ == "__main__":
    main()
