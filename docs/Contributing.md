# Contributing

Thanks for helping improve PHY104 Optical Assistant. Small, reviewable fixes are welcome, as are
well-scoped physics, accessibility, Arabic-localization and packaging contributions. Please open an
issue first for a new experiment, a change to a scientific convention, a data migration, or a large
redesign so its scope and review requirements can be agreed before implementation.

## Set up and test

Use the build requirements and commands in the [README](README.md#build-from-source), including a
C++20 compiler, Qt 6, and either the `sqlite3` command-line client or Lua 5.1+ (CMake needs one to
read the version from the bundled content database). A normal Qt 6 build runs the core, physics, UI,
interaction, data and repository-guard tests:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

For a quick physics-only change, the Qt-free core build is also useful:

```sh
cmake -S . -B build-core -DPHY104_BUILD_GUI=OFF
cmake --build build-core --parallel
ctest --test-dir build-core --output-on-failure
```

A code change should include a focused regression test. Physics work should state its sign
convention, assumptions, units and edge cases, and compare worked values against a suitable
reference; a test passing is not independent scientific review. UI work should be checked in English
and Arabic, both layout directions, a compact window and at least one light and one dark theme where
relevant. Keep keyboard access and screen-reader names intact. The actual Windows, Flatpak and Nix
package checks are described in [`packaging/README.md`](packaging/README.md).

## Keep the architecture and data safe

- `src/core/` is plain C++ and has no Qt or I/O dependency. Keep persistence in `src/data/` and
  widgets in `src/ui/`; `layering_tests` checks these boundaries.
- Add or change bundled translations and learning content through the existing content database
  workflow. Follow [`docs/ARABIC_GLOSSARY.md`](docs/ARABIC_GLOSSARY.md), preserve standard symbols
  and units, and flag text that needs a fluent scientific-Arabic review.
- Do not include personal notes, experiment inputs, database files, filesystem paths or credentials
  in issues, screenshots or test fixtures. The **Save diagnostics…** report is designed to omit
  those details; a user-data backup is not safe to attach.
- Do not update screenshot baselines merely to make a comparison pass. Review the individual image
  differences first, in both languages and themes.

## Pull requests

1. Describe the user-visible change and the defect or learning need it addresses.
2. List the commands/tests you ran, plus any platform or visual checks you could not run.
3. Include focused screenshots for a visual change, with no personal data, and describe the theme,
   language and window size.
4. Keep unrelated cleanup out of the patch. Update the relevant architecture, packaging or user
   documentation when the implementation changes those instructions.
5. Expect scientific, Arabic-language or accessibility review where the change affects those areas;
   do not label those reviews complete based only on automated tests.

Good first contributions include a clearly reproducible issue fix, a missing regression test,
documentation that corrects an observed inconsistency, or a small UI bug with a before/after
screenshot. Check the repository's open issues for current beginner-scoped work; do not assume a
suggested task is still available without checking.
