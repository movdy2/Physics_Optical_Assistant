# PHY104 Optical Assistant

**A free, open-source, offline optics lab and study companion for PHY104.** Built with C++20 and Qt 6 for Windows and Linux, with a complete Arabic interface.

[![Build](https://github.com/movdy2/Physics_Optical_Assistant/actions/workflows/build.yml/badge.svg)](https://github.com/movdy2/Physics_Optical_Assistant/actions/workflows/build.yml)
[![Latest release](https://img.shields.io/github/v/release/movdy2/Physics_Optical_Assistant?display_name=tag)](https://github.com/movdy2/Physics_Optical_Assistant/releases/latest)

**Quick links:** [Downloads](#download-v600) · [Features](#what-you-can-do) · [Guides](#documentation) · [Build from source](#build-from-source) · [Contributing](#contributing-and-feedback)

<p align="center">
  <a href="docs/screenshots/dashboard.png">
    <img src="docs/screenshots/dashboard.png" alt="PHY104 Optical Assistant dashboard with experiment cards, saved-session summaries, and study tools" width="100%">
  </a>
  <br>
  <em>The dashboard brings experiments, saved work, and study tools together. Select the image to view it full size.</em>
</p>

## Overview

PHY104 Optical Assistant helps students explore optics models, compare predictions with measurements, and organize lab work. It includes **12 interactive experiment pages**, a **62-formula solver**, a chapter-based Study Hub, Equation Lab, Markdown notes with live LaTeX preview, and a scientific calculator.

<a id="بالعربية"></a>
## عن المشروع

<div dir="rtl" align="right">
<p><strong>مساعد تعليمي في البصريات</strong> لمقرر فيزياء 104 بجامعة زويل للعلوم والتكنولوجيا. أعدّه <strong>Movdy2</strong> بمساهمة <strong>أحمد سمير</strong>، وبإشراف علمي ومراجعة من الدكتور أشرف، مدرّس المقرر.</p>

<p>يساعد البرنامج الطلاب والمدرّسين على تطبيق قوانين المقرر واستكشاف تجاربه، ويضم:</p>
<ul>
<li><strong>محلّل القوانين:</strong> 62 قانونًا مع إدخال القيم واختيار الوحدات وتحويلها تلقائيًا.</li>
<li><strong>12 صفحة لتجارب تفاعلية</strong> برسوم توضيحية ونتائج قابلة للحفظ والتصدير.</li>
<li>مكتبة دراسية بحسب الفصول، ومختبر معادلات، وملاحظات بمعاينة LaTeX، ولوحة مفاتيح علمية وآلة حاسبة.</li>
<li>واجهة عربية كاملة من اليمين إلى اليسار، مع إبقاء المعادلات والرموز والمدخلات الرقمية من اليسار إلى اليمين.</li>
</ul>
</div>

## Download v6.0.0

| Platform | Published download or build recipe |
|---|---|
| Windows x64 installer | [Setup `.exe`](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/PHY104OpticalAssistant-6.0.0-Windows-x64-Setup.exe) |
| Windows x64 portable | [Portable ZIP](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/PHY104OpticalAssistant-6.0.0-Windows-x64-portable.zip) |
| Linux x86_64 | [AppImage](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/PHY104OpticalAssistant-6.0.0-Linux-x86_64.AppImage) |
| Ubuntu 24.04 x86_64 | [Debian package](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/phy104-optical-assistant_6.0.0-1_amd64.deb) |
| Arch Linux x86_64 | [Package](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/phy104-optical-assistant-6.0.0-1-x86_64.pkg.tar.zst) |
| Linux x86_64 | [Flatpak bundle](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/PHY104OpticalAssistant-6.0.0-Linux-x86_64.flatpak) |
| Current source via Nix | [Package definition](packaging/nix/package.nix) · [build instructions](packaging/README.md#nix) |

Verify v6.0.0 downloads against its [SHA256SUMS.txt](https://github.com/movdy2/Physics_Optical_Assistant/releases/download/v6.0.0/SHA256SUMS.txt). On Linux, place the package and matching manifest together and run `sha256sum --check --ignore-missing SHA256SUMS.txt` to check the downloaded files listed in the manifest. On Windows, compare `Get-FileHash <filename> -Algorithm SHA256` in PowerShell with the matching manifest entry. See the [v6.0.0 release notes](docs/releases/6.0.0.md) for its exact asset set and verification limits, and [packaging/README.md](packaging/README.md) for platform details.

The earlier v5.0.0 release remains available with its own Windows installer and portable ZIP, Linux AppImage, Ubuntu `.deb`, and checksum manifest; it did not publish an Arch package or Flatpak bundle. Its binaries contain 12 experiment pages and 47 solver formulas. The v6.0.0 release has 12 pages and 62 formulas. This source checkout still reports version 6.0.0 but includes follow-up changes after the v6 tag, including experiment-page, Equation Lab, and Formula Solver/Calculator UI rebuilds and later build/citation fixes; those changes are not in the published v6 binaries. Use tag `v6.0.0` to reproduce that release, and use each release's own checksum manifest—never mix downloads or manifests between versions. See the [v5.0.0 notes](docs/releases/5.0.0.md) for the historical asset set and [v6.0.0 notes](docs/releases/6.0.0.md) for the tagged build and post-tag source follow-up.

### Installation

- **Windows:** run the Setup `.exe`, or extract the portable ZIP and run `PHY104OpticalAssistant.exe` from the extracted folder. Keep the portable executable with the Qt runtime and data files in that folder. The installer is unsigned; verify its checksum before choosing to proceed past a SmartScreen warning.
- **Linux AppImage:** make the downloaded file executable and launch it:

  ```sh
  chmod +x PHY104OpticalAssistant-6.0.0-Linux-x86_64.AppImage
  ./PHY104OpticalAssistant-6.0.0-Linux-x86_64.AppImage
  ```

  On Arch Linux, AppImage mounting may require FUSE 2 and runtime libraries: `sudo pacman -S --needed fuse2 gcc-libs harfbuzz libglvnd fontconfig freetype2 libxkbcommon`.
- **Ubuntu 24.04 `.deb`:** install the v6.0.0 package and launch the application:

  ```sh
  sudo apt-get install ./phy104-optical-assistant_6.0.0-1_amd64.deb
  PHY104OpticalAssistant
  ```

- **Arch:** install the published package with `sudo pacman -U ./phy104-optical-assistant-6.0.0-1-x86_64.pkg.tar.zst`. The repository also maintains a source PKGBUILD, which is not an AUR listing.
- **Flatpak:** install the published bundle with `flatpak install --user ./PHY104OpticalAssistant-6.0.0-Linux-x86_64.flatpak`; see the [Flatpak notes](packaging/README.md#flatpak) for runtime and desktop-integration details.
- **Nix:** use the [package and development instructions](packaging/README.md#nix) to build the current source; Nix is a source recipe, not a v6.0.0 release asset.

Older versions and later releases are listed on the [GitHub releases page](https://github.com/movdy2/Physics_Optical_Assistant/releases). Updates are manual: the app does not check for or download updates in the background.

## What you can do

- **Explore 12 experiment pages:** refraction and total internal reflection; lenses and mirrors; prisms; double-slit interference; Malus' law; Brewster angle; single-slit diffraction; diffraction gratings; thin films; Michelson interferometry; Newton's rings; and thick lenses with aberration.
- **Solve and study:** browse the 62-formula solver with selectable units, review chapter-based Study Hub material, test expressions in Equation Lab, and use the scientific calculator.
- **Record and export:** save calculations and notes locally; export measurements to CSV or Excel-compatible `.xls`; and create or print PDF lab reports.
- **Use English or Arabic:** switch languages in Settings. Arabic uses a right-to-left layout; equations, symbols, and numeric entry remain left-to-right.
- **Choose a theme:** use dark or light appearance, and resize experiment pages to suit the workspace.

## A simple workflow

1. Choose an experiment and read the relevant guide or Study Hub topic.
2. Enter measurements or start from a preset; keep track of the units shown beside each field.
3. Change one input at a time and compare the updated diagram, plot, and calculated result.
4. Add uncertainty values when available, save a run, then send results to Notes or export them for a lab report.

The app supports laboratory learning; it does not replace the lab manual, the physical apparatus, or instructor guidance.

## Documentation

- **Student experiment guides:** [English](docs/en/index.md) · [العربية](docs/ar/index.md). The 11 guide articles cover the 12 pages; the polarization article covers both Malus and Brewster. These web guides are drafts awaiting independent scientific and Arabic-language review.
- **Physics theory companion:** [11 technical articles](docs/physics-guide/README.md) for the 12 pages, with models, symbols, equations, assumptions, and worked checks.
- **Developer guide:** [architecture and data flow](docs/developer-guide/architecture.md), [graphics and interaction](docs/developer-guide/graphics-and-interaction.md), [algorithms](docs/developer-guide/algorithms.md), [physics models](docs/developer-guide/physics-models.md), and [testing](docs/developer-guide/validation-testing.md).
- **Project references:** [bundled content](docs/CONTENT.md), [user data and backups](docs/USER_DATA.md), [architecture notes](docs/ARCHITECTURE.md), [themes](docs/THEMES.md), and [publishing the guides](docs/PUBLISHING.md).

## Data and privacy

The bundled course database is read-only. Saved runs, notes, and preferences live locally in `user_data.sqlite3` in the operating system's application-data folder. Use **Settings → Back up user data…** to create a backup; see [docs/USER_DATA.md](docs/USER_DATA.md) for database locations, migration, and restore instructions. Do not attach your user database or personal notes to an issue. The optional diagnostic report is designed to omit notes, input values, and file paths; review any report before sharing it.

## Known limitations

- Prebuilt downloads currently target x86_64 Windows and Linux. The Debian package is built for Ubuntu 24.04 and depends on that release's Qt 6 packages.
- On some Linux distributions, the AppImage needs FUSE 2 or host runtime libraries.
- The Windows installer is unsigned; verify its published SHA-256 before running it.
- Equation Lab converts recognized unit scales and uses the selected `deg` or `rad` angle unit in plots, but it does not perform dimensional analysis. Check that custom equations are dimensionally consistent.
- The experiment guides are drafts. Passing automated checks does not replace desktop testing or independent scientific and Arabic-language review.

## Screenshots

| Notes workspace | Scientific calculator |
|---|---|
| ![Markdown notes workspace with live preview](docs/screenshots/notes_workspace.png) | ![Scientific calculator keypad](docs/screenshots/calculator_keypad.png) |

More captures are in [`docs/screenshots/`](docs/screenshots/).

## Build from source

### Requirements

- CMake 3.21 or newer and a C++20 compiler
- Qt 6 modules: Widgets, Svg, PrintSupport, Sql, and Multimedia
- `sqlite3` command-line client or Lua 5.1+ (CMake reads release metadata from `data/content.sqlite3`)
- Ninja is recommended; Lua 5.4 is needed only to regenerate the checked-in SVG diagrams

On Arch Linux, install the common dependencies with:

```sh
sudo pacman -S --needed base-devel cmake ninja sqlite qt6-base qt6-svg qt6-multimedia mesa libegl
```

### Configure, build, and test

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/src/PHY104OpticalAssistant
```

For Windows, point CMake at your Qt 6 MSVC installation, for example `-DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64`. To build only the Qt-free core and its tests, add `-DPHY104_BUILD_GUI=OFF`. See the [developer guide](docs/developer-guide/README.md) for architecture, focused test commands, and contributor workflows; see [packaging/README.md](packaging/README.md) for package builds.

## Contributing and feedback

Contributions from PHY104 students, instructors, and physics educators are welcome. Before opening an issue, search existing reports and include the app version, platform, and a small non-personal example. Use the templates to [report a reproducible bug](https://github.com/movdy2/Physics_Optical_Assistant/issues/new?template=bug_report.yml), [suggest a feature or learning need](https://github.com/movdy2/Physics_Optical_Assistant/issues/new?template=feature_request.yml), or [ask a usage question](https://github.com/movdy2/Physics_Optical_Assistant/issues/new?template=question.yml). Never attach `user_data.sqlite3`, personal notes, or an unreviewed diagnostic report.

See [docs/Contributing.md](docs/Contributing.md) for setup, tests, scientific and Arabic-language review, and pull-request expectations. To capture screenshots from a built app, run `./build/src/PHY104OpticalAssistant --screenshots build/screenshots`.

## Project layout

- `src/core/` — physics, calculations, reports, and export data
- `src/data/` — SQLite repositories and one-time legacy-data imports
- `src/ui/` — Qt pages, controls, diagrams, plots, and localization
- `data/content.sqlite3` — bundled course content, themes, Arabic translations, and release metadata
- `packaging/` — platform build and installer recipes
- `docs/` — student guides, theory articles, developer references, and release notes
- `tests/` and `tools/` — automated tests and repository utilities

## Credits

Created for the PHY104 course at Zewail University of Science and Technology by [**Movdy2**](https://github.com/movdy2), with a contribution from **Ahmed Samir**. Scientific supervision and review were provided by **Dr. Ashraf**, the course instructor. Nix packaging is contributed by **Ag1O1**. See the [GitHub contributor history](https://github.com/movdy2/Physics_Optical_Assistant/graphs/contributors) for contributors recorded in the project history.

## License

Copyright (c) 2026 Movdy2. This program is distributed under the GNU General Public License, version 3. See [LICENSE](LICENSE) for the full terms. SPDX identifier: `GPL-3.0-only`.
