# Packaging and release preparation

## Windows and AppImage

The [package workflow](../.github/workflows/package.yml) is the maintained build recipe for the Windows x64 installer and portable ZIP and the Linux x86_64 AppImage. It installs Qt and build tools, builds and smoke-tests the application, and uploads the resulting packages as workflow artifacts. For Windows, it stages the Qt runtime using `windeployqt` and builds the installer with NSIS; the installer is unsigned. The Linux job assembles an AppDir, bundles Qt and its SQLite driver, and builds the AppImage. Follow those job steps on matching hosts if building locally.

For a tagged release the workflow expects `PHY104OpticalAssistant-5.0.0-Windows-x64-Setup.exe`, `PHY104OpticalAssistant-5.0.0-Windows-x64-portable.zip`, `PHY104OpticalAssistant-5.0.0-Linux-x86_64.AppImage`, and `phy104-optical-assistant_5.0.0-1_amd64.deb`, and produces `SHA256SUMS.txt`. These are the v5.0.0 asset names; `docs/releases/5.0.0.md` records the assets published from the existing `v5.0.0` tag. Source changes on this branch are not part of those binaries. Keep the release version and tag unchanged for this update; do not move the tag or replace public assets as part of a source-only change. The Arch job builds and smoke-tests a package from the checkout but does not upload it as a release asset. The Flatpak manifest builds locally; no Flatpak package or registry publication is provided by this workflow.

Before a release, run the full build and package workflows on the intended commit, review their results and artifacts, verify Flatpak on a real desktop, and obtain the scientific, language and accessibility reviews noted in the release checklist. The Nix workflow now builds and launches the flake offscreen for both declared Linux architectures; review its result, then verify desktop integration on a real system. Tagging can create a GitHub release through the package workflow. The publish job refuses to replace an existing release, protecting prior assets; do not reuse an existing tag.

## Arch Linux PKGBUILD

`aur/` contains an Arch package recipe pinned to the upstream `v<pkgver>` source tag. It is a repository recipe, not yet a published AUR listing. To build and install it from a checkout:

```sh
cd packaging/aur
makepkg -si
```

The application data is installed beside the executable because the app resolves its built-in database relative to the executable path. The recipe declares `GPL-3.0-only`, the license of the `LICENSE` file in the repository root.

`aur/build.sh` is the other half: it builds and tests the checkout you are in rather than producing a package. Use it when you want a working binary on Arch and not an installed package. It installs the build dependencies with `pacman`, then configures, builds and runs `ctest`, and it works from any directory.

```sh
packaging/aur/build.sh
```

Run the app with `./build/src/PHY104OpticalAssistant` afterwards.

## Debian and Ubuntu package (`.deb`)

`debian/CPack.cmake` holds the CPack settings and the top-level `CMakeLists.txt` includes them on
Linux, so a release build produces the package with CPack itself:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPHY104_BUILD_TESTS=OFF
cmake --build build --parallel
cpack --config build/CPackConfig.cmake -G DEB -B build/cpack
sudo apt-get install ./build/cpack/phy104-optical-assistant_6.0.0-1_amd64.deb
```

The package uses the distribution's Qt 6, the way the Arch recipe uses `qt6-base`, rather than
bundling Qt the way the AppImage does. The executable links `libQt6Core`, `libQt6Gui`,
`libQt6Widgets`, `libQt6PrintSupport`, `libQt6Svg`, `libQt6Sql` and `libQt6Multimedia`, and
`dpkg-shlibdeps` turns those into `Depends` on the packages that ship them. On the Ubuntu 24.04
release the workflow builds on those are `libqt6core6t64`, `libqt6gui6t64`, `libqt6widgets6t64`,
`libqt6printsupport6t64`, `libqt6sql6t64`, `libqt6svg6` and the Qt Multimedia runtime, with the
C/C++ runtime (`libc6`, `libstdc++6`, `libgcc-s1`). That ties the package to the release it is built
on: the t64 names exist only where that transition has happened, so it is for Ubuntu 24.04 and the
releases that share its package names. `dpkg-shlibdeps` needs the build machine's packages installed
and the `file` utility, which is why the CI job installs `dpkg-dev file` and reads the built binary
with `readelf`.

`libqt6sql6-sqlite` and `libqt6multimedia6-plugins` are declared by hand. The SQLite driver is loaded
at run time (`QSqlDatabase::addDatabase("QSQLITE")`), so there is no ELF reference for
`dpkg-shlibdeps` to find; without it the application cannot open its user-data database. The Qt
Multimedia audio backend is also loaded at run time. CPack appends the linked Qt library dependencies
it discovers to those explicit plugin dependencies.

The package installs what the CMake install rules declare: `/usr/bin/PHY104OpticalAssistant` with
`/usr/bin/data/content.sqlite3` and `/usr/bin/assets/sounds/` beside it (the application resolves
both runtime asset directories from the executable directory), the desktop entry at
`/usr/share/applications/io.github.movdy2.PhysicsOpticalAssistant.desktop` and the icon at
`/usr/share/icons/hicolor/scalable/apps/phy104-optical-assistant.svg` and the selected 512 px logo at `/usr/share/icons/hicolor/512x512/apps/phy104-optical-assistant.png`. The in-app brand and window icon use the same PNG, and the Windows executable embeds a multi-resolution ICO. The executable is stripped.
Those four paths are the whole package - CPack's DEB generator adds no `/usr/share/doc` entry or man
page - and the project's GPL-3.0-only licence is the repository's `LICENSE`.

The version is the project version - the `version` row of `data/content.sqlite3` - with Debian
revision `-1`, so a release ships as `6.0.0-1`. A build that is not a tag appends a pre-release
stamp to the upstream part (`-DPHY104_DEB_VERSION_STAMP="~dev.<sha7>"`), giving `6.0.0~dev.<sha7>-1`,
which sorts before `6.0.0-1`. The `dev-<sha7>` string the AppImage and Windows file names carry
cannot be a Debian upstream version, which must start with a digit.

## Flatpak

The manifest at `flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml` builds the checked-out source with the KDE Qt 6.8 runtime. Install the Flathub runtime/SDK first, then build and install locally:

```sh
flatpak install flathub org.kde.Platform//6.8 org.kde.Sdk//6.8
flatpak-builder --user --install --force-clean build-flatpak \
  packaging/flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml
```

Run it with:

```sh
flatpak run io.github.movdy2.PhysicsOpticalAssistant
```

The manifest requests display, GPU, IPC, PulseAudio-compatible audio, and desktop-portal access only; it does not request network access or broad host-filesystem access.

The manifest also builds Lua 5.4.8 from source. CMake reads the release version out of
`data/content.sqlite3` at configure time and needs either the `sqlite3` CLI or Lua to do it; the KDE
SDK is not documented to ship either, so the manifest carries its own reader rather than depending
on what the SDK happens to contain. Lua is used only while configuring - the application does not
link it - so the module cleans itself out of the final image.

## What CI actually builds

| Package | Built in CI | Smoke-tested in CI |
| --- | --- | --- |
| Arch PKGBUILD | Yes, in an Arch container | Yes: installed and launched with the offscreen platform |
| Linux AppImage | Yes | Yes, on Arch |
| Debian/Ubuntu `.deb` | Yes, on `ubuntu-24.04` against the distribution's Qt 6 | Yes: installed with `apt`, then launched with the offscreen platform |
| Windows installer and portable ZIP | Yes | Package-level installer/portable launch, reinstall and uninstall checks are configured in `.github/workflows/package.yml`; check the run for the commit before treating them as verified |
| Flatpak | Yes, in [run 50495048239 on base commit `824654b`](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50495048239) | Yes: offscreen launch in that run |
| Nix flake | Yes, in [run 50495048244 on base commit `824654b`](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50495048244), x86_64 and aarch64 Linux | Yes: offscreen launch and Arabic dashboard screenshot in both matrix jobs |

The Flatpak and Nix runs listed above validate base commit `824654b` only. For a later source revision, inspect the CI run for that exact commit rather than treating these historical results as current. The offscreen application smoke steps set `QT_FATAL_WARNINGS=1`, so a Qt warning aborts the launch instead of being lost in captured stderr; inspect each run's console and test output as well. They do not establish a warning-free interactive desktop session. Flatpak and Nix CI also do not cover real desktop integration: before each release, verify Flatpak's launcher, display, file dialogs and portals on a real desktop, and verify the Nix package's desktop entry and runtime on a supported system. Record any package that could not be verified; a passing offscreen run is not desktop sign-off.

## Qt Sql, Multimedia and sound assets

The application keeps user data in a SQLite database (see [`docs/USER_DATA.md`](../docs/USER_DATA.md))
and links Qt's `Sql` and `Multimedia` modules. Each package must ship the QSQLITE driver and the Qt
Multimedia audio backend, while `assets/sounds/` holds the nine bundled CC0 WAV effects. Their source
files, conversion details, and license are recorded in [`assets/sounds/SOURCES.md`](../assets/sounds/SOURCES.md):

| Package | Qt plugins and sound assets |
| --- | --- |
| Windows installer and portable ZIP | `windeployqt --sql --multimedia` stages `Qt6Sql.dll`, `Qt6Multimedia.dll` and the required plugins; the workflow copies `assets/sounds/` beside the executable before the installer packs the stage. |
| Linux AppImage | The workflow bundles the `sql` and `multimedia` modules, `sqldrivers/libqsqlite.so`, and `assets/sounds/`. |
| Debian/Ubuntu `.deb` | The package depends on `libqt6sql6-sqlite` and `libqt6multimedia6-plugins`; CMake installs `assets/sounds/` beside the executable. |
| Arch PKGBUILD | `qt6-base` supplies Qt Sql and `qt6-multimedia` supplies Qt Multimedia; the package copies `assets/sounds/` beside the executable. |
| Flatpak | The KDE `org.kde.Platform` 6.8 runtime supplies Qt Multimedia; CMake installs the clips beside the executable, and the manifest grants PulseAudio-compatible socket access for playback. |
| Nix | `qt6.qtmultimedia` is included in the build inputs and CMake installs the clips. |

A package without the QSQLITE driver cannot open the user-data database. If a WAV is absent or
invalid, only that effect is skipped and `SoundManager` logs a warning; calculations and the rest of
the app continue. The Settings menu includes a persistent sound-volume slider and mute toggle; `M`
is also a mute shortcut, and the current mute state is shown in the status bar.
Use short mono PCM WAV files (16-bit, 44.1 kHz is recommended); exact file names and placement are
listed in [`assets/sounds/README.md`](../assets/sounds/README.md).

## Maintainer smoke tests

The package workflow builds the PKGBUILD in an Arch Linux container, installs the package, launches the installed app with Qt's offscreen platform, and checks that it produces a dashboard screenshot. The existing AppImage is also smoke-tested on Arch.

The `.deb` job does the same on Ubuntu 24.04: it builds the package with CPack, checks its control
fields (`Package`, `Version` against the PKGBUILD's `pkgver` and the pre-release stamp, `Depends`
holding `libqt6sql6-sqlite` and the `dpkg-shlibdeps` names) and its file list, installs it with
`apt-get` so the declared dependencies are resolved from the release's own archive, then launches
`/usr/bin/PHY104OpticalAssistant` offscreen and requires the Arabic dashboard screenshot. The
package is then removed so the job leaves the runner as it found it.
