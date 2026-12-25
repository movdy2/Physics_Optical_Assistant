#pragma once

#include "data/BundledContent.h"

namespace phy104::NourElAin {

/// Code-defined palettes for the hidden "Nour Elan" family (stable Nour El Ain IDs/namespaces).
/// They use the same 41 semantic keys as SQLite so ThemeManager can share its contrast derivations.
const QList<BundledTheme>& palettes();
const BundledTheme* find(const QString& id);

/// The Equation Lab easter-egg commands are matched as a complete, trimmed line, case-insensitively.
bool isUnlockAlias(const QString& text);

} // namespace phy104::NourElAin
