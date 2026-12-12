# Linux packaging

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

## Flatpak

The manifest at `flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml` builds the checked-out source with the KDE Qt 6.8 runtime. Install the Flathub runtime/SDK first, then build and install locally:

```sh
flatpak install flathub org.kde.Platform//6.8 org.kde.Sdk//6.8
flatpak-builder --user --install --force-clean build-flatpak \
  flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml
```

Run it with:

```sh
flatpak run io.github.movdy2.PhysicsOpticalAssistant
```

The manifest requests display, GPU, IPC, and desktop-portal access only; it does not request network access or broad host-filesystem access.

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
| Windows installer and portable ZIP | Yes | Yes: the application and its tests run |

Flatpak and Nix are maintained here and are **not** built by CI. A manifest that stops configuring -
which is what the missing reader above would have done - would therefore not be caught by a red
build. Treat a change to either as needing a local `flatpak-builder` or `nix build` before release.

## Qt Sql and the SQLite driver

The application keeps its user data in a SQLite database (see [`docs/USER_DATA.md`](../../docs/USER_DATA.md))
and links Qt's `Sql` module, so every package needs Qt Sql and the `qsqlite` driver plugin beside
the executable:

| Package | Where Qt Sql and the driver come from |
| --- | --- |
| Windows installer and portable ZIP | `windeployqt --sql` copies `Qt6Sql.dll` and `sqldrivers/qsqlite.dll` into the staged folder, which the installer packs as it is. |
| Linux AppImage | The workflow installs `libqt6sql6-sqlite` and bundles the `sql` module together with `sqldrivers/libqsqlite.so`. |
| Arch PKGBUILD | `qt6-base` contains Qt Sql and `sqldrivers/libqsqlite.so`. |
| Flatpak | The KDE `org.kde.Platform` 6.8 runtime contains both. |

A package without the driver does not start: the application reports `Could not open the user-data
database: …` instead of falling back to the old files. The Arch smoke test launches the installed
package, so a missing driver fails the workflow.

## Maintainer smoke tests

The package workflow builds the PKGBUILD in an Arch Linux container, installs the package, launches the installed app with Qt's offscreen platform, and checks that it produces a dashboard screenshot. The existing AppImage is also smoke-tested on Arch.
