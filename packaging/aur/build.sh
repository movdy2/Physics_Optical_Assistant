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
# The release metadata lives in data/content.sqlite3 (its `meta` table).
if command -v sqlite3 >/dev/null 2>&1; then
    version="$(sqlite3 -readonly -noheader -list data/content.sqlite3 "SELECT value FROM meta WHERE key = 'version';")"
elif command -v python3 >/dev/null 2>&1; then
    version="$(python3 -c "import sqlite3,sys; row = sqlite3.connect('file:data/content.sqlite3?mode=ro', uri=True).execute(\"SELECT value FROM meta WHERE key = 'version'\").fetchone(); print(row[0] if row else '')")"
else
    version="unknown (install sqlite or python to read it)"
fi
echo "Version: ${version:-unknown}"
echo

# 1. Install build dependencies via pacman
echo "[1/4] Installing build dependencies (pacman)..."
sudo pacman -Syu --needed --noconfirm \
    base-devel cmake ninja qt6-base qt6-svg mesa libegl sqlite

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
