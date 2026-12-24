#pragma once

#include <QString>

namespace phy104::NourElAin {

/// The Equation Lab easter-egg commands are matched as a complete, trimmed line, case-insensitively.
/// Typing one as a whole line in the Equation Lab reveals the hidden Nour El Ain theme family:
/// its two palettes are ordinary catalog rows (orders 12 and 13 in data/content.sqlite3) that
/// ThemeManager::availableThemes() keeps out of the Appearance menu until the reveal persists.
bool isUnlockAlias(const QString& text);

} // namespace phy104::NourElAin
