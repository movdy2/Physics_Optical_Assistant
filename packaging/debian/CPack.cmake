# CPack settings for the Debian/Ubuntu package. The top-level CMakeLists.txt includes this file on
# Linux, after the install rules are declared, and then include(CPack): `cpack -G DEB` from the
# build directory then builds phy104-optical-assistant_<version>-1_<arch>.deb.
#
# The package uses the distribution's Qt 6, the way the Arch PKGBUILD does, rather than bundling Qt
# the way the AppImage does. The executable links libQt6Core, libQt6Gui, libQt6Widgets,
# libQt6PrintSupport, libQt6Svg, libQt6Sql and libQt6Multimedia; dpkg-shlibdeps turns those into
# dependencies on the packages that ship them (libqt6core6t64 and so on, on Ubuntu 24.04). That
# ties the package to the release it was built on; packaging/README.md says which one.

# /usr/bin/PHY104OpticalAssistant with data/ beside it at /usr/bin/data - main.cpp resolves
# applicationDirPath() + "/data/content.sqlite3", which is why the data directory lives under
# /usr/bin and not under /usr/share - plus the desktop entry and the icon under /usr/share. The
# project's install prefix is /usr/local by default; a Debian package installs into /usr.
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")

# Only the DEB generator: CPack's Unix defaults also enable STGZ and TGZ archives, and a bare
# `cpack` in the build directory must not build those beside the package.
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "phy104-optical-assistant")
set(CPACK_PACKAGE_CONTACT "Movdy2 <movdy2@proton.me>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PHY104_META_DESCRIPTION}")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/movdy2/Physics_Optical_Assistant")
set(CPACK_DEBIAN_PACKAGE_SECTION "science")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")

# Version: [epoch:]upstream[-revision], as Debian policy spells it. The upstream part is the project
# version - the `version` row of data/content.sqlite3, which CMakeLists.txt already checks against
# the other packaging metadata - and the revision counts packaging-only changes. A build that is not
# a release (CI passes -DPHY104_DEB_VERSION_STAMP="~dev.<sha7>") appends the stamp to the upstream
# part, for example 6.0.0~dev.<sha7>-1. Debian's `~` sorts before the matching release (for
# example, 6.0.0~dev.<sha7>-1 before 6.0.0-1); the dev-<sha7> string the AppImage and Windows file
# names carry cannot be the upstream part itself, because a Debian upstream version must start
# with a digit.
set(PHY104_DEB_VERSION_STAMP "" CACHE STRING
    "Prerelease stamp appended to the Debian upstream version, e.g. ~dev.abc1234 (empty for a release)")
string(REGEX REPLACE "[^A-Za-z0-9.+~-]" "" PHY104_DEB_VERSION_STAMP "${PHY104_DEB_VERSION_STAMP}")
set(CPACK_DEBIAN_PACKAGE_VERSION "${PROJECT_VERSION}${PHY104_DEB_VERSION_STAMP}")
set(CPACK_DEBIAN_PACKAGE_RELEASE "1")

# The executable's direct dependencies are discovered by dpkg-shlibdeps from the installed binary
# (readelf, plus the symbols files of the packages installed on the build machine). The QSQLITE
# driver is loaded at run time by QSqlDatabase::addDatabase("QSQLITE"), so no ELF reference to it
# exists for dpkg-shlibdeps to see. Without libqt6sql6-sqlite - the Ubuntu package that ships
# sqldrivers/libqsqlite.so - the application cannot open its user-data database. The multimedia
# backend plugin is also discovered at run time, so declare its package explicitly. CPack appends
# the linked Qt libraries discovered by dpkg-shlibdeps to these dependencies.
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libqt6sql6-sqlite, libqt6multimedia6-plugins")

# The paragraph after the summary line. The generator formats it: the first line is the synopsis
# and every following line becomes an indented continuation line.
set(CPACK_DEBIAN_PACKAGE_DESCRIPTION
    "An offline desktop companion for the PHY104 optics course: 12 interactive experiments with ray diagrams, a 62-formula solver, Equation Lab, a chapter-based Study Hub, notes with a live LaTeX preview and a scientific calculator, in English and Arabic.")

# -DCMAKE_BUILD_TYPE=Release leaves the symbol table in the binary unless the install strips it. A
# Debian package ships a stripped executable; the Arch recipe's makepkg strips the same way.
set(CPACK_STRIP_FILES ON)

# cpack writes the package and its _CPack_Packages working directory below the build directory
# whichever directory it is started from; `-B <dir>` on the cpack command line overrides this.
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}")
