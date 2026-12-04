# Linux packaging

## Arch Linux PKGBUILD

`aur/` contains an Arch package recipe pinned to the upstream `v<pkgver>` source tag. It is a repository recipe, not yet a published AUR listing. To build and install it from a checkout:

```sh
cd packaging/aur
makepkg -si
```

The application data is installed beside the executable because the app resolves its built-in database relative to the executable path. The release source has no project-level `LICENSE` file yet, so the recipe marks the license as `unknown`; resolve the upstream licensing before publishing this recipe to the AUR.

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

## Maintainer smoke tests

The package workflow builds the PKGBUILD in an Arch Linux container, installs the package, launches the installed app with Qt's offscreen platform, and checks that it produces a dashboard screenshot. The existing AppImage is also smoke-tested on Arch.
