#pragma once

#include "data/BundledContent.h"

namespace phy104::NourElAin {

/// Code-defined palettes for the hidden Nour El Ain theme family. They use the same 41 semantic
/// keys as the SQLite catalog so ThemeManager can run the shared contrast derivations unchanged.
const QList<BundledTheme>& palettes();
const BundledTheme* find(const QString& id);

/// The Equation Lab easter-egg commands are matched as a complete, trimmed line, case-insensitively.
bool isUnlockAlias(const QString& text);

} // namespace phy104::NourElAin
