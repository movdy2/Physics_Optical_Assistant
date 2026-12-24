#!/usr/bin/env bash
# Arch Linux build-from-source script for PHY104 Optical Assistant.
# Installs build dependencies, configures, builds, and tests the project.
#
# This is the developer path (build the checkout you are in). For an installable
# package use the PKGBUILD beside it.
#
# Run it from anywhere: it cd's to the repository root itself.
set -euo pipefail

cd "$(git -C "$(dirname "${BASH_SOURCE[0]}")" rev-parse --show-toplevel)"

echo "=== PHY104 Optical Assistant — Arch Linux build script ==="
# The release metadata lives in data/content.sqlite3 (its `meta` table). The sqlite3 CLI is the
# direct way; where it is missing, the repository's own Lua reader answers instead - the same script
# CMake falls back to. Python used to be the second option here; the build toolchain no longer uses
# it anywhere.
if command -v sqlite3 >/dev/null 2>&1; then
    version="$(sqlite3 -readonly -noheader -list data/content.sqlite3 "SELECT value FROM meta WHERE key = 'version';")"
elif command -v lua >/dev/null 2>&1; then
    version="$(lua tools/read_sqlite_meta.lua data/content.sqlite3 version)"
elif command -v lua5.4 >/dev/null 2>&1; then
    version="$(lua5.4 tools/read_sqlite_meta.lua data/content.sqlite3 version)"
else
    version="unknown (install sqlite or lua to read it)"
fi
echo "Version: ${version:-unknown}"
echo

# 1. Install build dependencies via pacman
echo "[1/4] Installing build dependencies (pacman)..."
sudo pacman -Syu --needed --noconfirm \
    base-devel cmake ninja qt6-base qt6-svg qt6-multimedia mesa libegl sqlite lua

# 2. Configure the project
echo "[2/4] Configuring with CMake + Ninja..."
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# 3. Build
echo "[3/4] Building..."
cmake --build build --parallel

# 4. Run tests
echo "[4/4] Running tests..."
ctest --test-dir build --output-on-failure

echo
echo "=== Build complete ==="
echo "Run the app: ./build/src/PHY104OpticalAssistant"
