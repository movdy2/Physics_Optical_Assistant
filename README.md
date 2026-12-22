# PHY104 Optical Assistant

**A free, open-source, offline optics lab and study companion for PHY104.** Built with C++20 and Qt 6 for Windows and Linux, with a full Arabic interface.


<a id="بالعربية"></a>
## عن المشروع

<div dir="rtl" align="right">
  المشروع كان اهداء الى 🦤🧢 ولكنه انقرض في ظروف غامضه ونمتنه له كل خير


  
<p><strong>محاكاة لمادة فيزياء 104</strong> أعدّها <strong>Movdy2</strong> بمساهمة <strong>أحمد سمير</strong> لمقرر فيزياء 104 في جامعة زويل للعلوم والتكنولوجيا، بإشراف علمي ومراجعة من الدكتور أشرف، مدرّس المقرر.</p>

<p>يساعد البرنامج الطلاب والمدرّسين وأعضاء هيئة التدريس على تطبيق قوانين المقرر واستكشاف تجاربه. وهو بيئة تعليمية متكاملة لا مجرّد أداة واحدة، ويضم:</p>

<ul>
<li><strong>محلّل القوانين:</strong> يجمع قوانين المقرر (62 قانونًا) ويحلّ المسائل بعد إدخال المعطيات والتعويض بها، مع اختيار الوحدات وتحويلها تلقائيًا.</li>
<li><strong>11 تجربة فيزيائية تفاعلية</strong> تتضمن رسوماً توضيحية ونتائج مسجّلة وتقارير قابلة للتصدير.</li>
<li>أدوات لتدوين الملاحظات بمعاينة LaTeX حيّة، ولوحة مفاتيح علمية، ومختبر المعادلات، ومكتبة دراسية مُرتَّبة بحسب الفصول، وآلة حاسبة علمية.</li>
<li>واجهة عربية كاملة بتخطيط من اليمين إلى اليسار، مع بقاء المعادلات والرموز والمدخلات الرقمية من اليسار إلى اليمين.</li>
</ul>

</div>

[![Build](https://github.com/movdy2/Physics_Optical_Assistant/actions/workflows/build.yml/badge.svg)](https://github.com/movdy2/Physics_Optical_Assistant/actions/workflows/build.yml)
[![Latest release](https://img.shields.io/github/v/release/movdy2/Physics_Optical_Assistant?display_name=tag)](https://github.com/movdy2/Physics_Optical_Assistant/releases/latest)

![PHY104 Optical Assistant dashboard — a project by Movdy](docs/screenshots/dashboard.png)

## Version 6.0.0

Version 6 expands the interactive optics experiments, upgrades the Markdown Notes workspace and Equation Lab, adds 16 accessible dark and light themes (including *Nour El Ain* / `نور العين`), completes Arabic RTL localization across 2,882 strings, and ships prebuilt packages for Windows, AppImage, Ubuntu/Debian, Arch Linux, and Flatpak. Prior v5 and v4 releases remain available on the [Releases page](https://github.com/movdy2/Physics_Optical_Assistant/releases).

| Version 6 target | Download or recipe |
|---|---|
| Windows x64 installer | [Setup `.exe`](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/PHY104OpticalAssistant-6.0.0-Windows-x64-Setup.exe) |
| Windows x64 portable | [Portable ZIP](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/PHY104OpticalAssistant-6.0.0-Windows-x64-portable.zip) |
| Linux x86_64 AppImage | [AppImage](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/PHY104OpticalAssistant-6.0.0-Linux-x86_64.AppImage) |
| Ubuntu 24.04 x86_64 | [Debian `.deb`](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/phy104-optical-assistant_6.0.0-1_amd64.deb) |
| Arch Linux x86_64 | [Arch `.pkg.tar.zst`](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/phy104-optical-assistant-6.0.0-1-x86_64.pkg.tar.zst) · [PKGBUILD recipe](packaging/aur/PKGBUILD) |
| Linux x86_64 Flatpak | [Flatpak `.flatpak` bundle](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/PHY104OpticalAssistant-6.0.0-Linux-x86_64.flatpak) · [Manifest](packaging/flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml) |
| Nix (`x86_64` & `aarch64` Linux) | [Nix flake (`./packaging/nix`)](packaging/nix/flake.nix) |

Verify downloads against the matching filename in the release's [SHA256SUMS.txt](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/SHA256SUMS.txt). For example, on Linux run `sha256sum PHY104OpticalAssistant-6.0.0-Linux-x86_64.AppImage`; in PowerShell run `Get-FileHash .\PHY104OpticalAssistant-6.0.0-Windows-x64-Setup.exe -Algorithm SHA256`. Compare the output with the matching manifest entry before installing. See the [v6 release](https://github.com/movdy2/Physics_Optical_Assistant/releases/tag/v6.0.0) for notes and [packaging/README.md](packaging/README.md) for package build details and platform limitations. The experiment guides are educational drafts awaiting independent scientific and Arabic-language review; passing CI does not replace real desktop-integration checks.

## Version 5.0.0

Version 5 adds draft bilingual experiment guides, solver improvements, and an Ubuntu 24.04 Debian package alongside the existing desktop packages. The v4 links below remain available unchanged.

| Version 5 target | Download or recipe |
|---|---|
| Windows x64 installer | [Setup `.exe`](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v5.0.0/PHY104OpticalAssistant-5.0.0-Windows-x64-Setup.exe) |
| Windows x64 portable | [Portable ZIP](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v5.0.0/PHY104OpticalAssistant-5.0.0-Windows-x64-portable.zip) |
| Linux x86_64 | [AppImage](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v5.0.0/PHY104OpticalAssistant-5.0.0-Linux-x86_64.AppImage) |
| Ubuntu 24.04 x86_64 | [Debian package](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v5.0.0/phy104-optical-assistant_5.0.0-1_amd64.deb) |
| Arch Linux | [PKGBUILD source recipe](packaging/aur/PKGBUILD) |
| Flatpak | [Manifest and build instructions](packaging/README.md#flatpak) |

Verify downloads against the matching filename in the release's [SHA256SUMS.txt](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v5.0.0/SHA256SUMS.txt). For example, on Linux run `sha256sum PHY104OpticalAssistant-5.0.0-Linux-x86_64.AppImage`; in PowerShell run `Get-FileHash .\PHY104OpticalAssistant-5.0.0-Windows-x64-Setup.exe -Algorithm SHA256`. Compare the output with the matching manifest entry before installing. See the [v5 release](https://github.com/movdy2/Physics_Optical_Assistant/releases/tag/v5.0.0) for notes and [packaging/README.md](packaging/README.md) for package build details and platform limitations. The experiment guides are educational drafts awaiting independent scientific and Arabic-language review; passing CI does not replace real desktop-integration checks.

## Download v4.0.0

| Platform | Download | SHA-256 |
|---|---|---|
| **Windows x64 installer** | [Setup (.exe)](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v4.0.0/PHY104OpticalAssistant-4.0.0-Windows-x64-Setup.exe) | [SHA256SUMS.txt](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v4.0.0/SHA256SUMS.txt) |
| **Windows x64 portable** | [Portable ZIP](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v4.0.0/PHY104OpticalAssistant-4.0.0-Windows-x64-portable.zip) | [SHA256SUMS.txt](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v4.0.0/SHA256SUMS.txt) |
| **Linux x86_64** | [AppImage](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v4.0.0/PHY104OpticalAssistant-4.0.0-Linux-x86_64.AppImage) | [SHA256SUMS.txt](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v4.0.0/SHA256SUMS.txt) |

See the [v4.0.0 release page](https://github.com/movdy2/Physics_Optical_Assistant/releases/tag/v4.0.0) for release notes, downloads, and the generated SHA-256 manifest. Verify a file with `sha256sum -c SHA256SUMS.txt` on Linux or `Get-FileHash <filename> -Algorithm SHA256` in PowerShell on Windows.

The Ubuntu 24.04 x86_64 Debian package is available with v5, not among the v4.0.0 files above. It uses Ubuntu's Qt 6 rather than bundling Qt, so it is tied to the release it was built on (see [`packaging/README.md`](packaging/README.md)).

**Updates are manual:** the app does not check for updates or download them in the background. When you decide to update, download and install the full package for your platform from the release page. No update data is used unless you choose to download a release.

### Installation

- **Windows installer:** download and run the Setup `.exe`. The installer is not code-signed, so Microsoft Defender SmartScreen may show an “unknown publisher” or “Windows protected your PC” warning. This is expected; verify the download using the SHA-256 checksum and only proceed if it came from this official release.
- **Windows portable:** extract the ZIP, then run `PHY104OpticalAssistant.exe` from the extracted folder. The ZIP includes the Qt runtime and application data; the executable should not be separated from those files.
- **Linux:** download the AppImage, make it executable, and run it:

  ```sh
  chmod +x PHY104OpticalAssistant-6.0.0-Linux-x86_64.AppImage
  ./PHY104OpticalAssistant-6.0.0-Linux-x86_64.AppImage
  ```

  The AppImage is smoke-tested on Arch Linux. For normal AppImage mounting on Arch, install FUSE 2 and the runtime libraries if needed:

  ```sh
  sudo pacman -S --needed fuse2 gcc-libs harfbuzz libglvnd fontconfig freetype2 libxkbcommon
  ```

- **Linux (Ubuntu 24.04, `.deb`):** the Debian package (x86_64) installs the application into `/usr/bin` and fetches its Qt 6 dependencies from Ubuntu's archive:

  ```sh
  sudo apt-get install ./phy104-optical-assistant_6.0.0-1_amd64.deb
  PHY104OpticalAssistant
  ```

- **Arch Linux:** install the prebuilt release archive with `sudo pacman -U ./phy104-optical-assistant-6.0.0-1-x86_64.pkg.tar.zst`, or from a checkout of the desired tagged version run `cd packaging/aur && makepkg -si`.
- **Flatpak:** install the KDE 6.8 runtime from Flathub (`flatpak install flathub org.kde.Platform//6.8`) and install the release bundle with `flatpak install --user ./PHY104OpticalAssistant-6.0.0-Linux-x86_64.flatpak`, or follow the [local build instructions](packaging/README.md#flatpak). A successful offscreen launch does not verify portals, file dialogs, or the graphical launcher on a real desktop; see the packaging guide for the remaining platform checks.
- **Nix:** build or run from the repository root using the flake in `packaging/nix/`:

  ```sh
  nix build ./packaging/nix
  ./result/bin/PHY104OpticalAssistant
  # Or build and run in one step:
  nix run ./packaging/nix
  ```

## Features

- **11 interactive optics experiments:** refraction and total internal reflection, lenses and mirrors, prisms, double-slit interference, polarization, single-slit diffraction, diffraction gratings, thin films, Michelson interferometry, Newton's rings, and thick lenses with aberration.
- **Study tools:** Markdown notes with live LaTeX preview and a scientific keyboard; Equation Lab; a chapter-based Study Hub; a 62-formula solver with selectable units; and a scientific calculator.
- **Save and export:** calculations and notes save locally. Export measurements to CSV or Excel-compatible `.xls`, or create and print a PDF lab report. A privacy-conscious diagnostic report can be saved for bug reports without including notes, inputs, or file paths.
- **English and العربية:** switch languages from Settings, with a right-to-left Arabic layout and a bundled Arabic font. Equations, symbols and numeric entry stay left-to-right.
- **Dark and light themes:** explore interactive ray diagrams, plots, and resizable experiment pages in either theme.

## Feedback

Feedback from PHY104 students, instructors, and physics educators is welcome. Please [report a reproducible bug](https://github.com/movdy2/Physics_Optical_Assistant/issues/new?template=bug_report.yml), [suggest a learning need or feature](https://github.com/movdy2/Physics_Optical_Assistant/issues/new?template=feature_request.yml), or [ask a usage question](https://github.com/movdy2/Physics_Optical_Assistant/issues/new?template=question.yml). Search existing issues first; include the app version and platform, and use non-personal example values. Do not attach `user_data.sqlite3`, personal notes, or unreviewed diagnostics. Recurring needs are easier to address when described as a specific, testable issue.

Draft experiment guides are available in [English](docs/en/index.md) and [العربية](docs/ar/index.md); they await independent scientific and Arabic-language review. Website publishing instructions are in [docs/PUBLISHING.md](docs/PUBLISHING.md).

## Known limitations

- The Windows installer is unsigned; Microsoft Defender SmartScreen may show a warning. Check its published SHA-256 before running it.
- Prebuilt downloads currently target x86_64 Windows and Linux only.
- On some Linux distributions, the AppImage may need FUSE 2 or host runtime libraries; see the installation notes above.
- The Debian package is built against Ubuntu 24.04's Qt 6 and names that release's library packages; other Debian or Ubuntu releases should use the AppImage or build from source.
- Equation Lab converts recognized unit scales to SI and follows the selected `deg` or `rad` unit in angle plots, but it does not perform dimensional analysis. Users must ensure custom equations are dimensionally consistent.

## Screenshots

| Study Hub · Arabic RTL | Refraction and total internal reflection |
|---|---|
| ![Arabic Study Hub in a right-to-left layout](docs/screenshots/study_hub_arabic.png) | ![Refraction and total internal reflection experiment](docs/screenshots/refraction_tir.png) |

| Notes workspace | Scientific calculator |
|---|---|
| ![Markdown notes workspace with live preview](docs/screenshots/notes_workspace.png) | ![Scientific calculator keypad](docs/screenshots/calculator_keypad.png) |

More captures are in [`docs/screenshots/`](docs/screenshots/)

## Build from source

The release metadata lives in `data/content.sqlite3` (its `meta` table); CMake reads the version from it and refuses to configure when `packaging/aur/PKGBUILD`, `packaging/aur/.SRCINFO`, `packaging/nix/version.nix` or `docs/releases/<version>.md` declare a different one, so bump them together.

### Requirements

- CMake 3.21 or newer
- A C++20 compiler
- Qt 6 with **Widgets**, **Svg**, **PrintSupport**, and **Sql** (the SQLite driver is needed for the bundled content database and the local session database)
- The `sqlite3` command-line client **or** Lua 5.1 or newer; CMake reads release metadata from the bundled SQLite database at configure time
- Ninja (recommended)
- Lua 5.4 for regenerating the checked-in SVG diagrams (otherwise unnecessary when `sqlite3` is available)

On Arch Linux, install the build dependencies with:

```sh
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-svg mesa libegl
```

### Build and test

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/src/PHY104OpticalAssistant
```

For a Windows build, configure CMake with a Qt 6 MSVC installation, for example `-DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64`. To build and test only the Qt-free core, configure with `-DPHY104_BUILD_GUI=OFF`.

On Linux the same build directory can produce the Debian/Ubuntu package with CPack, which needs `dpkg-dev` and `file` beside the Qt packages (on Ubuntu: `sudo apt-get install dpkg-dev file`):

```sh
cpack --config build/CPackConfig.cmake -G DEB -B build/cpack
```

See [`packaging/README.md`](packaging/README.md) for what the package installs and how it is versioned.

## Contributing

See [`CONTRIBUTING.md`](CONTRIBUTING.md) for setup, focused tests, scientific/Arabic review expectations, privacy guidance and pull-request notes. The learning guides and translations are drafts awaiting independent specialist review.

To capture screenshots after building, run:

```sh
./build/src/PHY104OpticalAssistant --screenshots build/screenshots
```

## Editing the interface in Qt Creator

Open the repository's top-level `CMakeLists.txt` as a CMake project. The app's 36 Qt Designer forms live in `src/ui/*.ui`, covering the main window, page shells, shared controls, study/notes workspaces, dialogs, and experiment interfaces. CMake AUTOUIC generates their C++ wrappers during the build; edit the `.ui` files rather than generated `ui_*.h` files. C++ owns behavior and data-driven content such as experiment parameters, formula rows, dashboard activity, charts, physics, session logic, and custom-painted diagrams.

Linux and Windows Qt builds and the core-only tests run in GitHub Actions. The standalone Lua generator does not add a Lua runtime dependency to the application; when Lua 5.4 is installed, regenerate the diagrams with:

```sh
cmake --build build --target generate_diagrams
# or write to another directory directly:
mkdir -p /tmp/diagrams
lua5.4 tools/make_diagrams.lua /tmp/diagrams
lua5.4 tools/check_diagrams.lua /tmp/diagrams   # the files must be the ones in assets/diagrams
```

The Arabic catalog ships in the same database: the `translations` table of `data/content.sqlite3`. Edit the rows with `sqlite3` (the `owner` column says which domain each entry came from: `ui`, `content`, `lessons` or `core`); `data_tests` checks that every entry is English-keyed, Arabic-valued, placeholder-preserving, marker-free and in the glossary of `docs/ARABIC_GLOSSARY.md`.

```sh
sqlite3 -readonly data/content.sqlite3 ".tables"
sqlite3 -readonly data/content.sqlite3 "SELECT count(*) FROM translations;"
sqlite3 -readonly data/content.sqlite3 "SELECT key, translation FROM translations WHERE owner = 'ui' LIMIT 5;"
```

The repository helper programs in `tools/` are implemented in Lua. `tools/read_sqlite_meta.lua <database> <key>` reads the release metadata straight out of `data/content.sqlite3` when the `sqlite3` CLI is not installed, which is how CMake configures on a machine with no SQLite client; `sqlite_meta_reader_tests` checks it against the real table. `tools/annotate_warnings.lua <build.log>` turns compiler warnings into a CI annotation, `tools/compare_screenshots.lua --check <dir>` compares captures with the committed baselines, `tools/verify_doc_citations.lua --name` fails when a `path:line` in the docs points past the end of a file or at a line that does not name the cited symbol, while `--commits` resolves backticked commit IDs against full reachable history (enforced by the full-history Linux CI job), `tools/architecture_metrics.lua` recomputes the tracked-source and experiment-constructor counts in [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md), and the two diagram tools regenerate and verify `assets/diagrams/`. The metrics and history checks use Git to enumerate tracked files or commits; other tools use the Lua standard library alone. Python remains only as the host of `aqtinstall`, which installs Qt on the Windows CI runners; the one shell script, `packaging/aur/build.sh`, is part of the Arch packaging rather than of `tools/`.

### Python-to-Lua tooling map

| Python module | Lua module | Ported responsibility |
|---|---|---|
| `tools.architecture_metrics` | [`tools/architecture_metrics.lua`](tools/architecture_metrics.lua) | Tracked C++ source totals and experiment-page constructor-body line counts |

## Project layout

- `src/ui/` — Qt application, pages, diagrams, plots, themes, and language handling
- `src/core/` — physics, calculations, reports, and export logic
- `src/data/` — the SQLite stores for the bundled course content and the user data, and the read-only importers of the legacy JSON files
- `data/` — `content.sqlite3`: the built-in study and experiment course content, the bundled themes, the Arabic catalog and the release metadata (read-only)
- `assets/` — diagrams, bundled fonts, and icons
- `packaging/` — Windows installer, Nix, Arch PKGBUILD and build script, Flatpak definitions, and the CPack settings for the Debian/Ubuntu package
- `tools/` — Lua repository tools: architecture metrics, diagram generation and verification, screenshot comparison, documentation checks, and CI warning annotation
- `tests/` — core, data, UI, and interaction tests, plus `test_layering` which enforces the boundaries above
- `docs/` — architecture, content, user-data and packaging-reference notes, the palette rules
  ([`docs/THEMES.md`](docs/THEMES.md)), the interface audit ([`docs/UI_AUDIT.md`](docs/UI_AUDIT.md)),
  the project to-do list ([`docs/PROJECT_TODO.md`](docs/PROJECT_TODO.md)), and the record of fixed
  defects and what each taught ([`docs/LESSONS.md`](docs/LESSONS.md))

How the layers depend on each other, which of those boundaries the build actually checks, and the findings behind the incremental plan are in [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) and [`docs/ARCHITECTURE_PLAN.md`](docs/ARCHITECTURE_PLAN.md).

The built-in formulas, constants, chapters, keyboard definitions, optics presets, reference topics, Study Hub content and study notes are in `data/content.sqlite3` (see [`docs/CONTENT.md`](docs/CONTENT.md)) and are read-only; the application never writes it and course maintainers edit it with the `sqlite3` tool. Session state is stored in `user_data.sqlite3` in the app's per-user data directory. On first launch after upgrading, existing `optics_lab.phy` and `study_hub_notes.json` data are imported only after validation; the legacy sources are retained unchanged and are not silently rewritten. Preferences are imported from QSettings, whose original backend is also left untouched. If legacy data cannot be validated, startup fails rather than replacing it with an empty database. These retained sources are point-in-time migration inputs, not ongoing backups. Settings ▸ **Back up user data…** writes a consistent, validated snapshot of the whole database and never overwrites an existing file; restoring is a manual copy, described in [`docs/USER_DATA.md`](docs/USER_DATA.md) together with the location of the database and the meaning of its `-wal`/`-shm` sidecars. The database uses normalized session tables with a compatibility JSON shadow. See [`docs/SQLITE_MIGRATION_PLAN.md`](docs/SQLITE_MIGRATION_PLAN.md) for schema and migration details. Font and icon notices are in [`assets/fonts/LICENSES.txt`](assets/fonts/LICENSES.txt) and alongside the bundled Noto Sans Arabic font.

## Project credits

Created for the PHY104 course at Zewail University of Science and Technology by [**Movdy2**](https://github.com/movdy2), with a contribution from **Ahmed Samir**. Scientific supervision and review were provided by **Dr. Ashraf**, the course instructor. Nix packaging is contributed by **Ag1O1**. See [AUTHORS.md](AUTHORS.md) for the human contributors recorded in the project history and the current project checklist in [`docs/PROJECT_TODO.md`](docs/PROJECT_TODO.md).

## License

Copyright (c) 2026 Movdy2.

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License version 3 as published by the Free Software Foundation.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the [GNU General Public License](LICENSE) for the full text. SPDX-License-Identifier: `GPL-3.0-only`.
