#include "NourElAin.h"

#include <QHash>
#include <initializer_list>
#include <utility>

namespace phy104::NourElAin {
namespace {

BundledTheme makePalette(const char* id, const char* label, int order, bool dark,
                         std::initializer_list<std::pair<const char*, const char*>> colors) {
    BundledTheme theme;
    theme.id = QString::fromLatin1(id);
    theme.family = QStringLiteral("Nour El Ain");
    theme.label = QString::fromLatin1(label);
    theme.order = order;
    theme.dark = dark;
    for (const auto& [key, value] : colors)
        theme.colors.insert(QString::fromLatin1(key), QString::fromLatin1(value));
    return theme;
}

} // namespace

const QList<BundledTheme>& palettes() {
    // Inspired by the Amr Diab "Nour El Ain" (نور العين) album cover palette:
    //   Ocean Blue (#3B74C4), Deep Navy (#16366B), Warm Olive / Khaki (#A4986B),
    //   Sand Beige (#DCD3C6), Soft Lavender / Mauve (#E2DCEB), Crisp White (#F4F5F7).
    // Deliberately code-defined rather than inserted into the public database-backed theme catalog;
    // Equation Lab reveals them while keeping the standard 16-theme menu unchanged until unlocked.
    static const QList<BundledTheme> themes{
        makePalette("nour-el-ain-light", "Light", 16, false, {
            {"bg", "#F4F5F7"}, {"bgPage", "#FAFBFD"}, {"sidebar", "#DCD3C6"}, {"titleBar", "#E2DCEB"},
            {"card", "#FFFFFF"}, {"cardHover", "#EFEBF5"}, {"input", "#FFFFFF"}, {"canvas", "#F4F5F7"},
            {"grid", "#C2B8AA"}, {"border", "#B2A796"}, {"borderCard", "#A4986B"},
            {"surface", "#E2DCEB"}, {"surfaceHover", "#D5CDE2"}, {"headerButtonBorder", "#A4986B"},
            {"placeholder", "#516485"}, {"okDot", "#247452"}, {"badDot", "#A63446"},
            {"text", "#16366B"}, {"muted", "#2D4C80"}, {"dim", "#4B638C"},
            {"accentPrimary", "#3B74C4"}, {"accentPrimaryHover", "#2E62AE"}, {"accentPrimaryPressed", "#224D8E"},
            {"accentPrimaryTint", "#243B74C4"}, {"accentAmber", "#7D7144"}, {"accentAmberHover", "#6B6037"},
            {"accentAmberPressed", "#574D2B"}, {"accentAmberTint", "#24A4986B"},
            {"accentTeal", "#286D82"}, {"accentTealHover", "#1F586A"},
            {"lime", "#287554"}, {"error", "#A63446"}, {"errorBg", "#14A63446"},
            {"yellow", "#846A23"}, {"green", "#287554"}, {"red", "#A63446"}, {"orange", "#B55828"},
            {"blue", "#3B74C4"}, {"aqua", "#276E8A"}, {"amber", "#A4986B"}, {"sage", "#786E49"},
        }),
        makePalette("nour-el-ain-dark-ocean", "Dark Ocean", 17, true, {
            {"bg", "#16366B"}, {"bgPage", "#102952"}, {"sidebar", "#132F5E"}, {"titleBar", "#1B3F7A"},
            {"card", "#1B3E78"}, {"cardHover", "#234B8E"}, {"input", "#122C57"}, {"canvas", "#122D59"},
            {"grid", "#335795"}, {"border", "#3B62A3"}, {"borderCard", "#A4986B"},
            {"surface", "#22498A"}, {"surfaceHover", "#2B569E"}, {"headerButtonBorder", "#6184C2"},
            {"placeholder", "#DCD3C6"}, {"okDot", "#7FD4A8"}, {"badDot", "#F5939C"},
            {"text", "#F4F5F7"}, {"muted", "#E2DCEB"}, {"dim", "#B8C5E0"},
            {"accentPrimary", "#7EB2F2"}, {"accentPrimaryHover", "#96C2F7"}, {"accentPrimaryPressed", "#6EA4E7"},
            {"accentPrimaryTint", "#247EB2F2"}, {"accentAmber", "#D1C494"}, {"accentAmberHover", "#DFD4AA"},
            {"accentAmberPressed", "#A4986B"}, {"accentAmberTint", "#24A4986B"},
            {"accentTeal", "#6EC5D8"}, {"accentTealHover", "#3B74C4"},
            {"lime", "#7FD4A8"}, {"error", "#F5939C"}, {"errorBg", "#14F5939C"},
            {"yellow", "#E3C978"}, {"green", "#7FD4A8"}, {"red", "#F5939C"}, {"orange", "#F0A67D"},
            {"blue", "#7EB2F2"}, {"aqua", "#79CEE4"}, {"amber", "#C8BB8B"}, {"sage", "#B5AA7E"},
        }),
    };
    return themes;
}

const BundledTheme* find(const QString& id) {
    for (const BundledTheme& theme : palettes())
        if (theme.id == id) return &theme;
    return nullptr;
}

bool isUnlockAlias(const QString& text) {
    const QString alias = text.trimmed().toCaseFolded();
    return alias == QStringLiteral("nour") || alias == QStringLiteral("nourelain") ||
           alias == QString::fromUtf8("نور العين") || alias == QString::fromUtf8("نورالعين");
}

} // namespace phy104::NourElAin
