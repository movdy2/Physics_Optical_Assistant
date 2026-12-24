#include "ThemeManager.h"
#include "NourElAin.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QLineEdit>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <QList>
#include <QPair>
#include <QPalette>
#include <QPainter>
#include <QProxyStyle>
#include <QRegularExpression>
#include <QSlider>
#include <QStyleOption>
#include "data/BundledContent.h"
#include "data/Preferences.h"
#include <QStringList>
#include <QWidget>
#include <QStyleFactory>

namespace phy104 {

namespace {
const QString kNourElAinUnlockedPreference = QStringLiteral("ui/theme/nourElAinUnlocked");

/// Fusion paints a full-widget PE_FrameFocusRect around focused sliders, which looks like a yellow
/// selection box around the entire track in the experiment panels. Keep keyboard focus and the
/// stylesheet's small handle cue, but suppress that redundant outer rectangle for every QSlider.
class SliderFocusCueStyle final : public QProxyStyle {
public:
    SliderFocusCueStyle() : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))) {}

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                       const QWidget* widget = nullptr) const override {
        if (element == PE_FrameFocusRect && qobject_cast<const QSlider*>(widget)) return;
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
};

const QStringList& themeColorKeys() {
    static const QStringList keys{
        "bg", "bgPage", "sidebar", "titleBar", "card", "cardHover", "input", "canvas", "grid", "border", "borderCard",
        "surface", "surfaceHover", "headerButtonBorder", "placeholder", "okDot", "badDot", "text", "muted", "dim",
        "accentPrimary", "accentPrimaryHover", "accentPrimaryPressed", "accentPrimaryTint", "accentAmber", "accentAmberHover",
        "accentAmberPressed", "accentAmberTint", "accentTeal", "accentTealHover", "lime", "error", "errorBg",
        "yellow", "green", "red", "orange", "blue", "aqua", "amber", "sage"};
    return keys;
}

/// The catalog copy of one theme, or nullptr when the id is not bundled.
const BundledTheme* lookupTheme(const QString& id) {
    const QList<BundledTheme>& themes = themeCatalog().themes();
    for (const BundledTheme& theme : themes)
        if (theme.id == id) return &theme;
    return NourElAin::find(id);
}

/// Shared 41-key validation for the SQLite catalog rows and code-defined hidden palettes.
bool validateTheme(const BundledTheme& theme, QString* error = nullptr) {
    if (theme.family.isEmpty() || theme.label.isEmpty()) {
        if (error) *error = QStringLiteral("Theme %1 has invalid metadata").arg(theme.id);
        return false;
    }
    for (const QString& key : themeColorKeys()) {
        const QString value = theme.colors.value(key);
        const QColor color(value);
        if (value.isEmpty() || !color.isValid()) {
            if (error) *error = QStringLiteral("Theme %1 has missing or invalid color '%2'").arg(theme.id, key);
            return false;
        }
    }
    if (theme.colors.size() != themeColorKeys().size()) {
        if (error) *error = QStringLiteral("Theme %1 contains unknown color fields").arg(theme.id);
        return false;
    }
    return true;
}

namespace {
double srgbLuminance(const QColor& c) {
    const auto channel = [](int value) {
        const double v = value / 255.0;
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.red()) + 0.7152 * channel(c.green()) + 0.0722 * channel(c.blue());
}
double contrastRatio(const QColor& a, const QColor& b) {
    const double la = srgbLuminance(a), lb = srgbLuminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}
/// `colour` moved along a ladder toward white, then toward black, until it clears `floor` against *every*
/// backdrop. The stylesheet paints small text in the error colour (a 10 px field hint, and the status bar
/// on its 8 % tint), and which surface a field hint lands on depends on the page, so the tightest constraint
/// has to hold for all of them. Dark palettes are lifted and light ones deepened; a palette that already
/// passes is returned unchanged.
QColor readableOn(const QColor& colour, const QList<QColor>& backdrops, double floor) {
    const auto clears = [&](const QColor& candidate) {
        for (const QColor& backdrop : backdrops)
            if (contrastRatio(candidate, backdrop) < floor) return false;
        return true;
    };
    if (clears(colour)) return colour;
    for (const float target : {1.0f, 0.0f}) {                     // toward white first, then toward black
        for (int step = 1; step <= 20; ++step) {
            // fromRgbF takes floats, so the mix stays in float and cannot narrow on the way in.
            const float amount = static_cast<float>(step) * 0.05f;
            const QColor candidate = QColor::fromRgbF(colour.redF() + (target - colour.redF()) * amount,
                                                      colour.greenF() + (target - colour.greenF()) * amount,
                                                      colour.blueF() + (target - colour.blueF()) * amount);
            if (clears(candidate)) return candidate;
        }
    }
    return colour;
}
} // namespace

Theme loadThemeData(const QString& id, QString* error = nullptr) {
    const BundledTheme* theme = lookupTheme(id);
    if (!theme || !validateTheme(*theme, error)) return Theme{};
    const QHash<QString, QString>& c = theme->colors;
    auto color = [&c](const char* name) { return QColor(c.value(QString::fromLatin1(name))); };
    Theme t;
    t.dark = theme->dark;
    t.bg = color("bg"); t.bgPage = color("bgPage"); t.sidebar = color("sidebar"); t.titleBar = color("titleBar");
    t.card = color("card"); t.cardHover = color("cardHover"); t.input = color("input"); t.canvas = color("canvas");
    t.grid = color("grid"); t.border = color("border"); t.borderCard = color("borderCard"); t.surface = color("surface");
    t.surfaceHover = color("surfaceHover"); t.headerButtonBorder = color("headerButtonBorder");
    t.placeholder = color("placeholder"); t.okDot = color("okDot"); t.badDot = color("badDot");
    t.text = color("text"); t.muted = color("muted"); t.dim = color("dim");
    t.accentPrimary = color("accentPrimary"); t.accentPrimaryHover = color("accentPrimaryHover");
    t.accentPrimaryPressed = color("accentPrimaryPressed"); t.accentPrimaryTint = color("accentPrimaryTint");
    t.accentAmber = color("accentAmber"); t.accentAmberHover = color("accentAmberHover");
    t.accentAmberPressed = color("accentAmberPressed"); t.accentAmberTint = color("accentAmberTint");
    t.accentTeal = color("accentTeal"); t.accentTealHover = color("accentTealHover");
    t.lime = color("lime"); t.error = color("error"); t.errorBg = color("errorBg");
    t.yellow = color("yellow"); t.green = color("green"); t.red = color("red"); t.orange = color("orange");
    t.blue = color("blue"); t.aqua = color("aqua"); t.amber = color("amber"); t.sage = color("sage");

    // Solarized's published body ink is below WCAG AA on a card. Adjust the displayed ink,
    // not the stored palette; the same text colour is used on raised and hovered surfaces too.
    if (id == QLatin1String("solarized-dark") || id == QLatin1String("solarized-light")) {
        t.text = readableOn(t.text, {t.bg, t.bgPage, t.sidebar, t.titleBar, t.card, t.cardHover,
                                     t.input, t.canvas, t.surface, t.surfaceHover}, 4.5);
    }

    // Error text appears on fields/pages and on the status strip, where the 8%-alpha error tint is
    // composited over the title bar (or a raised surface, depending on the style engine's paint path).
    // Test both status backdrops so the same small-text ink remains readable in either case.
    const auto errorTintOn = [&](const QColor& surface) {
        const double alpha = t.errorBg.alphaF();
        const auto blend = [alpha](int top, int bottom) {
            return int(std::lround(top * alpha + bottom * (1.0 - alpha)));
        };
        return QColor(blend(t.errorBg.red(), surface.red()), blend(t.errorBg.green(), surface.green()),
                      blend(t.errorBg.blue(), surface.blue()));
    };
    t.errorText = readableOn(t.error, {errorTintOn(t.card), errorTintOn(t.titleBar), errorTintOn(t.surface),
                                       t.card, t.bg, t.input}, 4.5);
    t.canvasText = readableOn(t.muted, {t.canvas}, 4.5);
    t.canvasTick = readableOn(t.dim, {t.canvas}, 4.5);
    t.canvasAmber = readableOn(t.amber, {t.canvas}, 3.0);
    t.canvasSage = readableOn(t.sage, {t.canvas}, 3.0);
    t.pageDim = readableOn(t.dim, {t.bg, t.sidebar}, 3.0);   // the sidebar paints disabled and caption text
    // Accent colours carry text in card values, hover labels, Equation Lab status and Markdown syntax;
    // amber hover ink also appears on the title-bar panel header, so include that surface as well.
    t.amberText = readableOn(t.accentAmber, {t.card, t.bg, t.input}, 4.5);
    t.amberTextHover = readableOn(t.accentAmberHover,
                                  {t.card, t.bg, t.input, t.titleBar}, 4.5);
    t.limeText = readableOn(t.lime, {t.card, t.bg, t.input}, 4.5);
    t.yellowText = readableOn(t.yellow, {t.card, t.bg}, 4.5);
    t.aquaText = readableOn(t.aqua, {t.card, t.bg, t.input}, 4.5);
    t.mutedText = readableOn(t.muted, {t.bg, t.bgPage, t.titleBar, t.card, t.cardHover, t.sidebar,
                                       t.surface, t.surfaceHover, t.input}, 4.5);
    // Primary ink is used on plain surfaces and on translucent navigation/menu/control tints.
    // Calculate the composed surfaces rather than contrast-testing the raw tint color.
    const auto compositeOver = [](const QColor& top, const QColor& bottom) {
        const double alpha = top.alphaF();
        const auto blend = [alpha](int foreground, int background) {
            return int(std::lround(foreground * alpha + background * (1.0 - alpha)));
        };
        return QColor(blend(top.red(), bottom.red()), blend(top.green(), bottom.green()),
                      blend(top.blue(), bottom.blue()));
    };
    const QList<QColor> primarySurfaces{t.bg, t.bgPage, t.titleBar, t.card, t.cardHover, t.sidebar,
                                        t.surface, t.surfaceHover, t.input};
    QList<QColor> accentStateSurfaces = primarySurfaces;
    for (const QColor& surface : primarySurfaces)
        accentStateSurfaces.push_back(compositeOver(t.accentPrimaryTint, surface));
    t.primaryText = readableOn(t.accentPrimary, accentStateSurfaces, 4.5);
    // Every primary accent painted as a fill or stroke is a meaningful non-text cue. Preserve the
    // palette's resting/hover/pressed colours unless one misses the 3:1 floor against a surface or
    // a translucent accent state; these roles are separate from the text inks above.
    t.accentPrimaryMark = readableOn(t.accentPrimary, accentStateSurfaces, 3.0);
    t.accentPrimaryHoverMark = readableOn(t.accentPrimaryHover, accentStateSurfaces, 3.0);
    t.accentPrimaryPressedMark = readableOn(t.accentPrimaryPressed, accentStateSurfaces, 3.0);
    t.primaryOnAccent = readableOn(t.bg, {t.accentPrimaryMark}, 4.5);
    t.primaryOnAccentHover = readableOn(t.bg, {t.accentPrimaryHoverMark}, 4.5);
    t.primaryOnAccentPressed = readableOn(t.bg, {t.accentPrimaryPressedMark}, 4.5);
    t.okDotText = readableOn(t.okDot, {t.card, t.bg}, 4.5);
    t.badDotText = readableOn(t.badDot, {t.card, t.bg}, 4.5);
    t.placeholderText = readableOn(t.placeholder, {t.input, t.card, t.bg}, 4.5);
    // Chart series and grid lines are non-text components on the canvas.
    t.canvasLime = readableOn(t.lime, {t.canvas}, 3.0);
    t.canvasBlue = readableOn(t.blue, {t.canvas}, 3.0);
    t.canvasGrid = readableOn(t.grid, {t.canvas}, 1.25);
    // The SVG optical setups are drawn on a card; their strokes are the illustration itself, so they
    // take the 3:1 non-text floor the same way the painted diagrams do.
    t.diagramRed = readableOn(t.red, {t.card}, 3.0);
    t.diagramGreen = readableOn(t.green, {t.card}, 3.0);
    t.diagramYellow = readableOn(t.yellow, {t.card}, 3.0);
    t.diagramOrange = readableOn(t.orange, {t.card}, 3.0);
    t.diagramBlue = readableOn(t.blue, {t.card}, 3.0);
    t.diagramAqua = readableOn(t.aqua, {t.card}, 3.0);
    return t;
}
}

Theme Theme::gruvboxDark() { return loadThemeData(QStringLiteral("gruvbox-dark")); }
Theme Theme::gruvboxLight() { return loadThemeData(QStringLiteral("gruvbox-light")); }
Theme Theme::nordDark() { return loadThemeData(QStringLiteral("nord-dark")); }
Theme Theme::nordLight() { return loadThemeData(QStringLiteral("nord-light")); }
Theme Theme::catppuccinLatte() { return loadThemeData(QStringLiteral("catppuccin-latte")); }
Theme Theme::catppuccinFrappe() { return loadThemeData(QStringLiteral("catppuccin-frappe")); }
Theme Theme::catppuccinMacchiato() { return loadThemeData(QStringLiteral("catppuccin-macchiato")); }
Theme Theme::catppuccinMocha() { return loadThemeData(QStringLiteral("catppuccin-mocha")); }
Theme Theme::draculaDark() { return loadThemeData(QStringLiteral("dracula-dark")); }
Theme Theme::draculaLight() { return loadThemeData(QStringLiteral("dracula-light")); }
Theme Theme::tokyoNightDark() { return loadThemeData(QStringLiteral("tokyo-night-dark")); }
Theme Theme::tokyoNightLight() { return loadThemeData(QStringLiteral("tokyo-night-light")); }
Theme Theme::nourElAinLight() { return loadThemeData(QStringLiteral("nour-el-ain-light")); }
Theme Theme::nourElAinDarkOcean() { return loadThemeData(QStringLiteral("nour-el-ain-dark-ocean")); }

Theme Theme::forId(const QString& id) { return loadThemeData(id); }

// ============================================================================
// ThemeManager
// ============================================================================

ThemeManager& ThemeManager::instance() {
    static ThemeManager manager;
    return manager;
}

bool ThemeManager::isNourElAinUnlocked() {
    return preferences().value(kNourElAinUnlockedPreference, false).toBool();
}

bool ThemeManager::revealNourElAin() {
    if (isNourElAinUnlocked()) return false;
    IPreferences& settings = preferences();
    const auto transaction = settings.transaction();
    settings.setValue(kNourElAinUnlockedPreference, true);
    if (!transaction->commit() || !isNourElAinUnlocked()) return false;
    emit availableThemesChanged();
    return true;
}

QList<ThemeDefinition> ThemeManager::availableThemes() {
    QList<ThemeDefinition> definitions;
    const bool nourUnlocked = isNourElAinUnlocked();
    for (const BundledTheme& theme : themeCatalog().themes()) {
        // Keep the Nord rows available to load old saved selections, but remove their regular
        // Appearance choices; those colors are now represented by the hidden Nou Elan variants.
        if (theme.id == QLatin1String("nord-dark") || theme.id == QLatin1String("nord-light")) continue;
        if (!validateTheme(theme)) continue;
        definitions.push_back({theme.id, theme.family, theme.label, theme.order, theme.dark});
    }
    if (isNourElAinUnlocked()) {
        for (const BundledTheme& theme : NourElAin::palettes()) {
            if (!validateTheme(theme)) continue;
            definitions.push_back({theme.id, theme.family, theme.label, theme.order, theme.dark});
        }
    }
    std::sort(definitions.begin(), definitions.end(), [](const ThemeDefinition& left, const ThemeDefinition& right) {
        return left.order < right.order;
    });
    return definitions;
}

bool ThemeManager::validateThemeData(QString* error) {
    const QList<BundledTheme>& bundled = themeCatalog().themes();
    if (bundled.isEmpty()) {
        if (error) *error = QStringLiteral("No bundled theme data found");
        return false;
    }
    QSet<QString> ids;
    QSet<int> orders;
    for (const BundledTheme& theme : bundled) {
        QString reason;
        if (!validateTheme(theme, &reason)) {
            if (error) *error = reason;
            return false;
        }
        if (ids.contains(theme.id) || orders.contains(theme.order)) {
            if (error) *error = QStringLiteral("Duplicate theme ID or order at theme %1").arg(theme.id);
            return false;
        }
        ids.insert(theme.id);
        orders.insert(theme.order);
    }
    for (const BundledTheme& theme : NourElAin::palettes()) {
        QString reason;
        if (!validateTheme(theme, &reason)) {
            if (error) *error = reason;
            return false;
        }
        if (ids.contains(theme.id) || orders.contains(theme.order)) {
            if (error) *error = QStringLiteral("Duplicate theme ID or order at theme %1").arg(theme.id);
            return false;
        }
        ids.insert(theme.id);
        orders.insert(theme.order);
    }
    return true;
}

void ThemeManager::loadFonts() {
   for (const char* f : {":/fonts/Inter-Regular.otf", ":/fonts/Inter-Medium.otf", ":/fonts/Inter-SemiBold.otf",
                          ":/fonts/NotoSansArabic.ttf",
                          ":/fonts/JetBrainsMono-Regular.ttf", ":/fonts/JetBrainsMono-Bold.ttf"})
        QFontDatabase::addApplicationFont(f);
}

namespace {
QString scaleStyleSheet(QString qss, qreal scale) {
    if (qFuzzyCompare(scale, 1.0)) return qss;
    static const QRegularExpression pixels(R"((\d+(?:\.\d+)?)px\b)");
    auto matches = pixels.globalMatch(qss);
    QList<QPair<qsizetype, QString>> replacements;
    while (matches.hasNext()) {
        const auto match = matches.next();
        const qreal value = match.captured(1).toDouble() * scale;
        replacements.push_back({match.capturedStart(), QString::number(qRound(value)) + "px"});
    }
    for (auto it = replacements.crbegin(); it != replacements.crend(); ++it) {
        const qsizetype end = qss.indexOf("px", it->first) + 2;
        qss.replace(it->first, end - it->first, it->second);
    }
    return qss;
}

bool isDarkThemeId(const QString& id) {
    const BundledTheme* theme = lookupTheme(id);
    return theme && theme->dark;
}
}

QString ThemeManager::themeId() {
    const QString saved = preferences().value("ui/theme").toString().toLower();
    // A saved id stays the current id even while its palette is gated out of the menus
    // (hidden Nou Elan themes are gated until unlocked; legacy Nord ids are also kept
    // loadable but omitted from the menu). apply() loaded the palette, so a fallback here
    // would contradict the saved appearance.
    if (!saved.isEmpty() && lookupTheme(saved)) return saved;
    return preferences().value("ui/dark", true).toBool() ? QStringLiteral("gruvbox-dark")
                                                              : QStringLiteral("gruvbox-light");
}

bool ThemeManager::storedDarkTheme() { return isDarkThemeId(themeId()); }

QString ThemeManager::uiScaleMode() {
    const QString mode = preferences().value("ui/scale", QStringLiteral("auto")).toString().toLower();
    return QStringList{"auto", "100", "125", "150"}.contains(mode) ? mode : QStringLiteral("auto");
}

void ThemeManager::setUiScaleMode(const QString& mode) {
    const QString normalized = mode.toLower();
    preferences().setValue("ui/scale", QStringList{"auto", "100", "125", "150"}.contains(normalized)
        ? normalized : QStringLiteral("auto"));
}

qreal ThemeManager::uiScaleFactor() {
    const QString mode = uiScaleMode();
    if (mode == "100") return 1.0;
    if (mode == "125") return 1.25;
    if (mode == "150") return 1.5;
    // Qt already applies the operating-system display scale in device-independent
    // coordinates; multiplying by the screen DPR here would double-scale the UI.
    return 1.0;
}

int ThemeManager::scaled(int logicalPixels) {
    return qRound(logicalPixels * uiScaleFactor());
}

bool ThemeManager::animationsEnabled() {
    const QString setting = qEnvironmentVariable("PHY104_NO_ANIMATIONS");
    return setting.isEmpty() || setting == QStringLiteral("0") || setting.compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0;
}

QString ThemeManager::loadQssFromResource() {
    QFile file(":/styles/phy104.qss");
    if (!file.open(QFile::ReadOnly | QFile::Text)) {
        qWarning("ThemeManager: could not open :/styles/phy104.qss");
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

void ThemeManager::apply(QApplication& app, bool dark) {
    const QString current = themeId();
    QString family = current.left(current.lastIndexOf('-'));
    QString next;
    if (current == QLatin1String("nour-el-ain-light") || current == QLatin1String("nour-el-ain-dark-ocean")) {
        next = dark ? QStringLiteral("nour-el-ain-dark-ocean") : QStringLiteral("nour-el-ain-light");
    } else if (family == "catppuccin") {
        next = dark ? (current == "catppuccin-latte" ? QStringLiteral("catppuccin-mocha") : current)
                    : QStringLiteral("catppuccin-latte");
    } else {
        next = family + (dark ? QStringLiteral("-dark") : QStringLiteral("-light"));
    }
    apply(app, next);
}

void ThemeManager::apply(QApplication& app, const QString& requestedThemeId) {
    const QString normalized = requestedThemeId.toLower();
    // Resolve against the whole bundled catalog, including hidden Nou Elan palettes and the
    // legacy Nord IDs omitted from Appearance. availableThemes() gates menu choices, but a
    // programmatic apply of a valid bundled id (including a saved legacy choice) must still load it.
    QString id = QStringLiteral("gruvbox-dark");
    if (const BundledTheme* bundled = lookupTheme(normalized); bundled && validateTheme(*bundled))
        id = normalized;
    QString loadError;
    m_theme = loadThemeData(id, &loadError);
    if (!m_theme.bg.isValid()) {
        qWarning("ThemeManager: %s; falling back to Gruvbox dark", qPrintable(loadError));
        id = QStringLiteral("gruvbox-dark");
        m_theme = loadThemeData(id);
    }
    // The catalog is empty until App has copied the bundled themes out of the content database, and
    // then nothing resolves -- not even the Gruvbox fallback above. Two things go wrong if that is
    // ignored: the style sheet keeps its @tokens@ and Qt drops the whole sheet, leaving a colourless
    // window, and writing the fallback id would overwrite the user's choice with a guess. So keep
    // the current appearance and remember nothing.
    if (!m_theme.bg.isValid()) {
        qWarning("ThemeManager: no theme is available yet; keeping the current appearance");
        return;
    }
    // Persist only a theme that actually resolved: this is where the user's choice is remembered.
    bool persisted = false;
    {
        IPreferences& settings = preferences();
        const auto transaction = settings.transaction();   // the theme and its dark flag are written together
        settings.setValue("ui/theme", id);
        const bool dark = m_theme.dark;
        settings.setValue("ui/dark", dark);
        persisted = transaction->commit();
    }
    const Theme& t = m_theme;

    app.setStyle(new SliderFocusCueStyle);
    const qreal scale = uiScaleFactor();
    QFont font(uiFont());
    font.setFamilies(uiFontFamilies());
    font.setPixelSize(qRound(13 * scale));
    app.setFont(font);

    QPalette p;
    p.setColor(QPalette::Window, t.bg);
    p.setColor(QPalette::WindowText, t.text);
    p.setColor(QPalette::Base, t.input);
    p.setColor(QPalette::AlternateBase, t.card);
    p.setColor(QPalette::Text, t.text);
    p.setColor(QPalette::Button, t.card);
    p.setColor(QPalette::ButtonText, t.text);
    p.setColor(QPalette::Highlight, t.accentPrimaryMark);
    p.setColor(QPalette::HighlightedText, t.primaryOnAccent);
    p.setColor(QPalette::ToolTipBase, t.card);
    p.setColor(QPalette::ToolTipText, t.text);
    p.setColor(QPalette::PlaceholderText, t.placeholderText);          // see Theme::placeholderText
    p.setColor(QPalette::Link, t.primaryText);                       // links are text; see Theme::primaryText
    p.setColor(QPalette::Disabled, QPalette::Text, t.pageDim);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, t.pageDim);
    app.setPalette(p);

    QString qss = scaleStyleSheet(loadQssFromResource(), scale);

    const std::pair<const char*, QColor> tokens[] = {
        {"@bg@", t.bg}, {"@pageBg@", t.bgPage}, {"@placeholder@", t.placeholderText},
        {"@okDot@", t.okDot}, {"@badDot@", t.badDot},
        {"@sidebar@", t.sidebar}, {"@titleBar@", t.titleBar}, {"@card@", t.card}, {"@cardHover@", t.cardHover},
        {"@surface@", t.surface}, {"@surfaceHover@", t.surfaceHover},
        {"@border@", t.border}, {"@borderCard@", t.borderCard}, {"@headerButtonBorder@", t.headerButtonBorder},
        {"@text@", t.text}, {"@muted@", t.muted},
        {"@dimText@", t.pageDim},                        // must precede @dim@: it is a superstring of it
        {"@dim@", t.dim},
        {"@accentPrimary@", t.accentPrimaryMark}, {"@accentPrimaryHover@", t.accentPrimaryHoverMark},
        {"@accentPrimaryPressed@", t.accentPrimaryPressedMark},
        {"@accentPrimaryMark@", t.accentPrimaryMark},
        {"@accentPrimaryHoverMark@", t.accentPrimaryHoverMark},
        {"@accentPrimaryPressedMark@", t.accentPrimaryPressedMark},
        {"@accentAmber@", t.accentAmber}, {"@accentAmberHover@", t.accentAmberHover},
        {"@accentAmberPressed@", t.accentAmberPressed},
        {"@accentTeal@", t.accentTeal}, {"@accentTealHover@", t.accentTealHover},
        {"@mutedText@", t.mutedText}, {"@okDotText@", t.okDotText}, {"@badDotText@", t.badDotText},
        {"@primaryText@", t.primaryText},
        {"@primaryOnAccent@", t.primaryOnAccent},
        {"@primaryOnAccentHover@", t.primaryOnAccentHover},
        {"@primaryOnAccentPressed@", t.primaryOnAccentPressed},
        {"@amberText@", t.amberText}, {"@amberTextHover@", t.amberTextHover},
        {"@limeText@", t.limeText},
        {"@lime@", t.lime}, {"@error@", t.errorText},   // text and borders only; see Theme::errorText
        {"@canvas@", t.canvas},
        {"@calcDim@", t.dark ? QColor(Qt::white) : t.text}};
    for (const auto& [token, color] : tokens) qss.replace(token, color.name());

    qss.replace("@errorBg@",
                QString("rgba(%1,%2,%3,%4)")
                    .arg(t.errorBg.red())
                    .arg(t.errorBg.green())
                    .arg(t.errorBg.blue())
                    .arg(t.errorBg.alpha()));
    qss.replace("@accentPrimaryTint@",
                QString("rgba(%1,%2,%3,%4)")
                    .arg(t.accentPrimaryTint.red())
                    .arg(t.accentPrimaryTint.green())
                    .arg(t.accentPrimaryTint.blue())
                    .arg(t.accentPrimaryTint.alpha()));
    qss.replace("@checkIcon@", t.dark ? QStringLiteral(":/icons/check.svg")
                                         : QStringLiteral(":/icons/check-light.svg"));
    qss.replace("@accentAmberTint@",
                QString("rgba(%1,%2,%3,%4)")
                    .arg(t.accentAmberTint.red())
                    .arg(t.accentAmberTint.green())
                    .arg(t.accentAmberTint.blue())
                    .arg(t.accentAmberTint.alpha()));

    qss.replace("@chevron@", t.dark ? ":/icons/chevron-down-dark.svg"
                                    : ":/icons/chevron-down-light.svg");

    app.setStyleSheet(qss);
    emit themeChanged(persisted);   // the window says so when the choice did not reach the disk
}

} // namespace phy104
