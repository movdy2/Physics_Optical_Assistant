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
    theme.family = QStringLiteral("Nour Elan");
    theme.label = QString::fromLatin1(label);
    theme.order = order;
    theme.dark = dark;
    for (const auto& [key, value] : colors)
        theme.colors.insert(QString::fromLatin1(key), QString::fromLatin1(value));
    return theme;
}

} // namespace

const QList<BundledTheme>& palettes() {
    // These code-defined variants stay out of the public theme catalog. Equation Lab reveals them;
    // the established IDs and unlock preference remain stable for existing Nour El Ain users.
    // Their semantic colors intentionally mirror the former Nord Light and Nord Dark palettes.
    static const QList<BundledTheme> themes{
        makePalette("nour-el-ain-light", "Light", 16, false, {
            {"bg", "#eceff4"}, {"bgPage", "#e5e9f0"}, {"sidebar", "#e5e9f0"}, {"titleBar", "#e5e9f0"},
            {"card", "#f8f9fb"}, {"cardHover", "#e5e9f0"}, {"input", "#ffffff"}, {"canvas", "#e5e9f0"},
            {"grid", "#d8dee9"}, {"border", "#8793a5"}, {"borderCard", "#aab3c1"},
            {"surface", "#f8f9fb"}, {"surfaceHover", "#e5e9f0"}, {"headerButtonBorder", "#8793a5"},
            {"placeholder", "#667085"}, {"okDot", "#4f7c54"}, {"badDot", "#a63b45"},
            {"text", "#2e3440"}, {"muted", "#3b4252"}, {"dim", "#596579"},
            {"accentPrimary", "#4c6f9c"}, {"accentPrimaryHover", "#3b5f8c"}, {"accentPrimaryPressed", "#34557d"},
            {"accentPrimaryTint", "#1e4c6f9c"}, {"accentAmber", "#8a5c13"}, {"accentAmberHover", "#70490f"},
            {"accentAmberPressed", "#5f3e0d"}, {"accentAmberTint", "#1e8a5c13"},
            {"accentTeal", "#376d72"}, {"accentTealHover", "#2e5c60"},
            {"lime", "#4f7c54"}, {"error", "#a63b45"}, {"errorBg", "#12a63b45"},
            {"yellow", "#8a5c13"}, {"green", "#4f7c54"}, {"red", "#a63b45"}, {"orange", "#a85d24"},
            {"blue", "#4c6f9c"}, {"aqua", "#376d72"}, {"amber", "#8a5c13"}, {"sage", "#376d72"},
        }),
        makePalette("nour-el-ain-dark-ocean", "Dark Ocean", 17, true, {
            {"bg", "#2e3440"}, {"bgPage", "#242933"}, {"sidebar", "#2b303b"}, {"titleBar", "#242933"},
            {"card", "#3b4252"}, {"cardHover", "#434c5e"}, {"input", "#2e3440"}, {"canvas", "#242933"},
            {"grid", "#3b4252"}, {"border", "#596579"}, {"borderCard", "#4c566a"},
            {"surface", "#3b4252"}, {"surfaceHover", "#434c5e"}, {"headerButtonBorder", "#596579"},
            {"placeholder", "#9aa5b8"}, {"okDot", "#a3be8c"}, {"badDot", "#bf616a"},
            {"text", "#eceff4"}, {"muted", "#d8dee9"}, {"dim", "#aeb8c8"},
            {"accentPrimary", "#88c0d0"}, {"accentPrimaryHover", "#8fbcbb"}, {"accentPrimaryPressed", "#5e81ac"},
            {"accentPrimaryTint", "#2688c0d0"}, {"accentAmber", "#ebcb8b"}, {"accentAmberHover", "#f0d399"},
            {"accentAmberPressed", "#d08770"}, {"accentAmberTint", "#26ebcb8b"},
            {"accentTeal", "#8fbcbb"}, {"accentTealHover", "#88c0d0"},
            {"lime", "#a3be8c"}, {"error", "#bf616a"}, {"errorBg", "#1cbf616a"},
            {"yellow", "#ebcb8b"}, {"green", "#a3be8c"}, {"red", "#bf616a"}, {"orange", "#d08770"},
            {"blue", "#81a1c1"}, {"aqua", "#8fbcbb"}, {"amber", "#ebcb8b"}, {"sage", "#8fbcbb"},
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
           alias == QStringLiteral("nour el ain") || alias == QStringLiteral("nou elan") ||
           alias == QStringLiteral("nour elan") || alias == QStringLiteral("nourelan") ||
           alias == QStringLiteral("nouelan") || alias == QStringLiteral("nouelain");
}

} // namespace phy104::NourElAin
