# Packaging and release preparation

## Published assets and package workflow

The [package workflow](../.github/workflows/package.yml) is the maintained release build for the Windows x64 installer and portable ZIP, Linux x86_64 AppImage, Ubuntu `.deb`, Arch package, and Flatpak bundle. Its platform-specific jobs build and smoke-test their package artifacts, upload workflow artifacts, and publish the versioned release assets and checksum manifest from a tag. For Windows, it stages the Qt runtime with `windeployqt` and builds the unsigned installer with NSIS; the Linux AppImage job assembles an AppDir and bundles Qt and its SQLite driver. Follow the relevant job steps on matching hosts if building locally.

The current published release is `v6.0.0`. Its seven uploaded assets are the Windows installer and portable ZIP, Linux AppImage, Ubuntu `.deb`, Arch `.pkg.tar.zst`, Flatpak bundle, and `SHA256SUMS.txt`; the exact names and version-matched links are listed in [`docs/releases/6.0.0.md`](../docs/releases/6.0.0.md). The historical `v5.0.0` release remains available with its own Windows installer and portable ZIP, Linux AppImage, Ubuntu `.deb`, and checksum manifest; it did not publish an Arch package or Flatpak bundle. Never mix the versions' assets or checksum files. The Nix flake is a current-source build recipe, not a v6.0.0 release asset. The build, Pages, Flatpak, and Nix workflows passed on source commit `c803417a7ecd98aacb02a1df5d61db076b454ebf` ([50968580330](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50968580330), [50968580394](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50968580394), [50968580202](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50968580202), [50968580205](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50968580205)); the [package run 50971060661](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50971060661) passed on the `v6.0.0` tag and verified uploaded assets/checksums. These results and their limits are detailed in the release note; CI/offscreen checks do not replace real desktop or human review. The workflow retains an explicit manual asset-replacement path for v5.0.0 only. Do not move historical tags or replace historical assets as part of source-only changes. The Arch recipe is not an AUR listing; the Flatpak manifest can also build the checked-out source locally.

Before a release, run the full build and package workflows on the intended commit, review their results and artifacts, verify Flatpak on a real desktop, and obtain the scientific, language and accessibility reviews noted in the release checklist. The Nix workflow is configured to build and launch the flake offscreen for both declared Linux architectures; inspect the run for the exact source revision, then verify desktop integration on a real system. Tagging can create a GitHub release through the package workflow. The publish job refuses to replace an existing release, protecting prior assets; do not reuse an existing tag.

## Arch Linux PKGBUILD

`aur/PKGBUILD` is pinned to the upstream `v<pkgver>` source tag; it packages that tagged source, not the files in your current checkout. It is a repository recipe, not a published AUR listing. Build and install it after the matching upstream tag exists:

```sh
cd packaging/aur
makepkg -si
```

The application data is installed beside the executable because the app resolves its built-in database relative to the executable path. The recipe declares `GPL-3.0-only`, the license of the `LICENSE` file in the repository root.

`aur/build.sh` builds and tests the checkout you are in rather than producing a package. Use it for a working binary from a pre-tag/current checkout, or whenever you do not need an installed package. It installs the build dependencies with `pacman`, then configures, builds and runs `ctest`, and it works from any directory.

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

`libqt6sql6-sqlite` is declared by hand. The SQLite driver is loaded at run time
(`QSqlDatabase::addDatabase("QSQLITE")`), so there is no ELF reference for `dpkg-shlibdeps` to find;
without it the application cannot open its user-data database. The Qt Multimedia executable links
`libQt6Multimedia`, so `dpkg-shlibdeps` adds `libqt6multimedia6`; on Ubuntu 24.04 that runtime package
also ships the FFmpeg and GStreamer backend plugins. CPack appends the discovered Qt library
packages to the explicit SQLite-driver dependency.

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

## Nix

The flake in `packaging/nix/` defines a default package and a development shell for `x86_64-linux`
and `aarch64-linux`. It builds the checked-out repository, not a prebuilt Nix release asset.
Enable the `nix-command` and `flakes` experimental features. From the repository root:

```sh
nix build --print-build-logs ./packaging/nix
nix run --print-build-logs ./packaging/nix
nix develop ./packaging/nix
```

The first command builds the package, the second launches it, and the third opens a shell with
the package's build inputs. The package installs the executable, bundled content database,
sound effects, and desktop entry. `nix/version.nix` mirrors release metadata in
`data/content.sqlite3`; keep those values synchronized or the CMake configure-time check fails.
The [Nix CI workflow](../.github/workflows/nix-check.yml) builds and launches the package
offscreen on both declared Linux architectures. That smoke test does not replace checking the
desktop entry and file/portal integration on a real desktop; keep that platform review open until
it is performed.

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
| Arch PKGBUILD | Yes, in [v6.0.0 package run 50971060661](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50971060661) | Yes: built from the v6 tag and launched from the package in the Arch container |
| Linux AppImage | Yes, in [v6.0.0 package run 50971060661](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50971060661) | Yes: native AppImage smoke check and Arch-container smoke check |
| Debian/Ubuntu `.deb` | Yes, in [v6.0.0 package run 50971060661](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50971060661), on `ubuntu-24.04` | Yes: installed with `apt`, then launched offscreen |
| Windows installer and portable ZIP | Yes, in [v6.0.0 package run 50971060661](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50971060661) | Yes: package launch checks, installer reinstall/uninstall, and portable ZIP launch |
| Flatpak | Yes, in [Flatpak run 50968580202](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50968580202) and the v6.0.0 package run | Yes: installed and launched offscreen on the same source commit |
| Nix flake | Yes, in [Nix run 50968580205](https://github.com/movdy2/Physics_Optical_Assistant/actions/runs/50968580205), on `x86_64-linux` and `aarch64-linux` | Yes: offscreen launch in both matrix jobs |

The v6.0.0 checks in this table use source commit `c803417a7ecd98aacb02a1df5d61db076b454ebf`; the package workflow ran from the tag and the other listed workflows ran from `master` at the same SHA. For later source revisions, inspect CI for that exact commit rather than treating these historical results as current. The offscreen smoke steps set `QT_FATAL_WARNINGS=1`, so a Qt warning aborts launch; inspect each run's console and test output as well. They do not establish a warning-free interactive desktop session. CI does not cover real desktop integration: before release, verify Flatpak's launcher, display, file dialogs and portals on a real desktop, and verify the Nix package's desktop entry and runtime on a supported system. A passing offscreen run is not desktop sign-off.

## Qt Sql, Multimedia and sound assets

The application keeps user data in a SQLite database (see [`docs/USER_DATA.md`](../docs/USER_DATA.md))
and links Qt's `Sql` and `Multimedia` modules. Each package must ship the QSQLITE driver and the Qt
Multimedia audio backend, while `assets/sounds/` holds the nine bundled CC0 WAV effects. Their source
files, conversion details, and license are recorded in [`assets/sounds/SOURCES.md`](../assets/sounds/SOURCES.md):

| Package | Qt plugins and sound assets |
| --- | --- |
| Windows installer and portable ZIP | `windeployqt --sql --multimedia` stages `Qt6Sql.dll`, `Qt6Multimedia.dll` and the required plugins; the workflow copies `assets/sounds/` beside the executable before the installer packs the stage. |
| Linux AppImage | The workflow bundles the `sql` and `multimedia` modules, `sqldrivers/libqsqlite.so`, and `assets/sounds/`. |
| Debian/Ubuntu `.deb` | The package declares `libqt6sql6-sqlite`; `dpkg-shlibdeps` adds linked Qt runtimes, including `libqt6multimedia6`; CMake installs `assets/sounds/` beside the executable. |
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
