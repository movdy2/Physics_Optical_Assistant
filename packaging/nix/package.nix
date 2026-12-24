{
  lib,
  stdenv,
  cmake,
  ninja,
  sqlite,
  qt6,
  copyDesktopItems,
  makeDesktopItem,
}: let
  # version/name/description live in data/content.sqlite3 (meta table); this file is the copy Nix can import.
  metaData = import ./version.nix;
in
  stdenv.mkDerivation (finalAttrs: {
    pname = "physics-optical-assistant";
    inherit (metaData) version;

    src = ../../.;

    nativeBuildInputs = [
      cmake
      ninja
      sqlite # CMake reads the release metadata from data/content.sqlite3 at configure time
      qt6.wrapQtAppsHook
      copyDesktopItems
    ];
    buildInputs = [
      qt6.qtbase
      qt6.qtsvg
      qt6.qtmultimedia
    ];

    installPhase = ''
      runHook preInstall

      install -Dm755 src/PHY104OpticalAssistant \
        $out/bin/PHY104OpticalAssistant

      cp -r $src/data $out/bin/
      install -d $out/bin/assets/sounds
      cp -r $src/assets/sounds/. $out/bin/assets/sounds/

      runHook postInstall


    '';
    desktopItems = [
      (makeDesktopItem {
        name = finalAttrs.pname;
        desktopName = metaData.name;
        exec = "PHY104OpticalAssistant";
        categories = [
          "Education"
          "Science"
        ];
      })
    ];

    meta = {
      inherit (metaData) description;
      homepage = "https://github.com/movdy2/Physics_Optical_Assistant";
      changelog = "https://github.com/movdy2/Physics_Optical_Assistant/releases/";
      mainProgram = "PHY104OpticalAssistant";
      license = lib.licenses.gpl3Only;
      platforms = lib.platforms.linux;
    };
  })
