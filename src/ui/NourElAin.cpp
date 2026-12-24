#include "NourElAin.h"

namespace phy104::NourElAin {

bool isUnlockAlias(const QString& text) {
    const QString alias = text.trimmed().toCaseFolded();
    return alias == QStringLiteral("nour") || alias == QStringLiteral("nourelain") ||
           alias == QString::fromUtf8("نور العين") || alias == QString::fromUtf8("نورالعين");
}

} // namespace phy104::NourElAin
