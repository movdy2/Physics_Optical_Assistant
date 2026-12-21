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
    // These are deliberately code-defined rather than inserted into the public, database-backed theme
    // catalog. Equation Lab reveals them; the normal 16-theme menu stays unchanged until then.
    static const QList<BundledTheme> themes{
        makePalette("nour-el-ain-light", "Light", 16, false, {
            {"bg", "#F2EEE7"}, {"bgPage", "#F7F4EE"}, {"sidebar", "#E7DED1"}, {"titleBar", "#ECE4D8"},
            {"card", "#FBF9F5"}, {"cardHover", "#F4EEE5"}, {"input", "#FFFDF9"}, {"canvas", "#F7F4EE"},
            {"grid", "#D7D0C4"}, {"border", "#C8BCAA"}, {"borderCard", "#BEB29F"},
            {"surface", "#EEE8DE"}, {"surfaceHover", "#E3DBCE"}, {"headerButtonBorder", "#B6AA96"},
            {"placeholder", "#72695E"}, {"okDot", "#2B7A58"}, {"badDot", "#A13B45"},
            {"text", "#283B4A"}, {"muted", "#455B6B"}, {"dim", "#5E6F7C"},
            {"accentPrimary", "#2F7198"}, {"accentPrimaryHover", "#286486"}, {"accentPrimaryPressed", "#20516E"},
            {"accentPrimaryTint", "#242F7198"}, {"accentAmber", "#84612A"}, {"accentAmberHover", "#76531F"},
            {"accentAmberPressed", "#624319"}, {"accentAmberTint", "#2484612A"},
            {"accentTeal", "#246D68"}, {"accentTealHover", "#1D5954"},
            {"lime", "#2A7754"}, {"error", "#A13B45"}, {"errorBg", "#14A13B45"},
            {"yellow", "#8A611E"}, {"green", "#2A7754"}, {"red", "#9F3A44"}, {"orange", "#B45A2A"},
            {"blue", "#2F7198"}, {"aqua", "#2E6F83"}, {"amber", "#9A6E31"}, {"sage", "#547453"},
        }),
        makePalette("nour-el-ain-dark-ocean", "Dark Ocean", 17, true, {
            {"bg", "#102737"}, {"bgPage", "#0D2230"}, {"sidebar", "#122D3F"}, {"titleBar", "#18384B"},
            {"card", "#18374A"}, {"cardHover", "#1D4257"}, {"input", "#102B3C"}, {"canvas", "#0F293A"},
            {"grid", "#29485A"}, {"border", "#294B5F"}, {"borderCard", "#35596D"},
            {"surface", "#21485E"}, {"surfaceHover", "#2A566D"}, {"headerButtonBorder", "#40667A"},
            {"placeholder", "#A4B8C4"}, {"okDot", "#8BC5A5"}, {"badDot", "#F08A8A"},
            {"text", "#E6EDF1"}, {"muted", "#C0D1DA"}, {"dim", "#9BB3C2"},
            {"accentPrimary", "#7CBFE2"}, {"accentPrimaryHover", "#91CBE8"}, {"accentPrimaryPressed", "#67A6C8"},
            {"accentPrimaryTint", "#247CBFE2"}, {"accentAmber", "#D6AA6F"}, {"accentAmberHover", "#E6BC80"},
            {"accentAmberPressed", "#BD9058"}, {"accentAmberTint", "#24D6AA6F"},
            {"accentTeal", "#67B7B1"}, {"accentTealHover", "#4F9F9A"},
            {"lime", "#8BC5A5"}, {"error", "#F08A8A"}, {"errorBg", "#14F08A8A"},
            {"yellow", "#E4C27A"}, {"green", "#8BC5A5"}, {"red", "#F08A8A"}, {"orange", "#EBA07C"},
            {"blue", "#7CBFE2"}, {"aqua", "#75C6D3"}, {"amber", "#D6AA6F"}, {"sage", "#8DAD83"},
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
    return alias == QStringLiteral("nour") || alias == QStringLiteral("nourelain");
}

} // namespace phy104::NourElAin
