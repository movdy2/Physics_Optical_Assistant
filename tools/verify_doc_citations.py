#!/usr/bin/env python3
"""Check that every `path:line` citation in the docs still resolves.

The to-do list and the architecture notes cite the source by file and line, and those
numbers drift every time the file above them changes. A stale citation is worse than no
citation: it reads as verified and sends the next reader to a line that no longer says what
the doc claims. This checks the two things that can be checked mechanically:

  * the file exists;
  * the line number is inside it;
  * (with --name) the line actually mentions the symbol the sentence names.

It cannot check that the sentence is true — only that the line is there to be read.

Usage:
  verify_doc_citations.py [--root DIR] [--name] [FILE...]

With no FILE, every tracked *.md is checked. Exit status is 1 when a citation fails.

The --name mode catches `Symbol` (`path:42`) pairs and asserts the symbol appears on that
line, which is the failure this repository has actually shipped twice: a citation that was
correct when written and pointed three lines off by the time it was read.
"""
import argparse
import os
import re
import subprocess
import sys

CITATION = re.compile(r'((?:src|tests|tools|packaging|docs|assets)/[\w./-]+\.(?:cpp|h|txt|py|lua|md|cmake|json|sql|ui|yml|yaml))(?::(\d+))?')


def tracked(root):
    out = subprocess.run(['git', 'ls-files', '*.md'], cwd=root, capture_output=True, text=True)
    return [line for line in out.stdout.split('\n') if line]


# `Symbol` (`:42`) or `Symbol` (`path:42`): the symbol in backticks, then the citation.
PAIR = re.compile(r'`([A-Za-z_]\w*)`\s*\(`(?::(\d+)|([^`:]+):(\d+))`\)')


def cite_pairs(text):
    """`Sym` (`path:n`) and `Sym` (`:n`) pairs. Group 2 is a bare line, 3/4 a path and line."""
    return PAIR.finditer(text)


def check(root, files, check_names):
    failures = []
    checked = 0
    for path in files:
        full = os.path.join(root, path)
        try:
            lines = open(full, encoding='utf-8', errors='replace').read().split('\n')
        except OSError as error:
            failures.append(f'{path}: cannot read ({error})')
            continue
        # a citation with no line is only a path claim
        for number, text in enumerate(lines, 1):
            for match in CITATION.finditer(text):
                target, line = match.group(1), match.group(2)
                checked += 1
                if not os.path.exists(os.path.join(root, target)):
                    # A history document may name a file it says was deleted; that is a fact about
                    # the past, not a broken reference. Only the words on the same line decide it.
                    if re.search(r'\b(deleted|removed|gone|no longer|used to)\b', text, re.I):
                        continue
                    failures.append(f'{path}:{number}: no such file: {target}')
                    continue
                if line:
                    total = len(open(os.path.join(root, target), encoding='utf-8', errors='replace').read().split('\n'))
                    if int(line) > total:
                        failures.append(f'{path}:{number}: {target}:{line} is past the end ({total} lines)')
        if not check_names:
            continue
        # A `Sym` (`:42`) pair means "line 42 of the file the prose named last" - either a
        # `path:99` citation or the target of an earlier pair. Walk the text in document order so
        # that "named last" means what a reader would take it to mean.
        text_body = '\n'.join(lines)
        named = []                                   # (offset, file) in reading order
        for match in CITATION.finditer(text_body):
            if match.group(2):
                named.append((match.start(), match.group(1)))
        pairs = []
        for match in cite_pairs(text_body):
            named.append((match.start(), match.group(3)))
            pairs.append((match.start(), match.group(1), match.group(3), int(match.group(4))
                          if match.group(4) else int(match.group(2))))
        named.sort(key=lambda item: item[0])
        for offset, symbol, target, line in pairs:
            if target is None:
                inherited = [file for position, file in named if position < offset]
                if not inherited:
                    continue                         # nothing above it to inherit
                target = inherited[-1]
            resolved = os.path.join(root, target)
            if not os.path.exists(resolved):
                continue                             # reported by the path check above
            body = open(resolved, encoding='utf-8', errors='replace').read().split('\n')
            if line > len(body):
                continue                             # reported by the range check above
            checked += 1
            if symbol not in body[line - 1]:
                failures.append(f"{path}: `{symbol}` cited at {target}:{line}, but that line reads "
                                f"\"{body[line - 1].strip()[:60]}\"")
    return checked, failures


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('files', nargs='*')
    parser.add_argument('--root', default='.')
    parser.add_argument('--name', action='store_true', help='also require the cited symbol to appear on the cited line')
    args = parser.parse_args()
    files = args.files or tracked(args.root)
    if not files:
        # Checked nothing is not the same as found nothing: outside a git checkout there are no
        # tracked docs to read, and passing there would hide the guard exactly where it is missing.
        print('No documents to check: is this a git checkout? (git ls-files returned nothing)', file=sys.stderr)
        return 1
    checked, failures = check(args.root, files, args.name)
    for failure in failures:
        print('  ' + failure, file=sys.stderr)
    if failures:
        print(f'{len(failures)} of {checked} citation(s) do not resolve', file=sys.stderr)
        return 1
    print(f'Citations resolve ({checked} checked)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
