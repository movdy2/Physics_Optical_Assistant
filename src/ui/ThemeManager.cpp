#include "ThemeManager.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QLineEdit>
#include <QList>
#include <QPair>
#include <QPalette>
#include <QRegularExpression>
#include <QSettings>
#include <QStringList>
#include <QWidget>
#include <QStyleFactory>

namespace phy104 {

// ============================================================================
// Theme Definitions (Gruvbox and Nord, each in dark and light variants)
// ============================================================================

Theme Theme::gruvboxDark() {
    Theme t;
    t.dark = true;
    // Classic Gruvbox dark: warm charcoal surfaces, parchment text, amber + olive-green accents.
    t.bg = "#282828";
    t.bgPage = "#1d2021";
    t.placeholder = "#a89984";
    t.okDot = "#b8bb26";
    t.badDot = "#ff7a66";
    t.sidebar = "#32302f";
    t.titleBar = "#1d2021";
    t.card = "#3c3836";
    t.cardHover = "#504945";
    t.input = "#282828";
    t.canvas = "#1d2021";
    t.grid = "#3c3836";
    t.border = "#928374";
    t.borderCard = "#928374";
    t.surface = "#3c3836";
    t.surfaceHover = "#504945";
    t.headerButtonBorder = "#7c6f64";
    t.text = "#ebdbb2";
    t.muted = "#d5c4a1";
    t.dim = "#bdae93";
    t.accentPrimary = "#d79921";
    t.accentPrimaryHover = "#fabd2f";
    t.accentPrimaryPressed = "#b57614";
    t.accentPrimaryTint = QColor(215, 153, 33, 36);
    t.accentAmber = "#fabd2f";
    t.accentAmberHover = "#fabd2f";
    t.accentAmberPressed = "#d79921";
    t.accentAmberTint = QColor(215, 153, 33, 36);
    t.accentTeal = "#8ec07c";
    t.accentTealHover = "#689d6a";
    t.lime = "#b8bb26";
    t.error = "#ff7a66";
    t.errorBg = QColor(251, 73, 52, 20);
    t.yellow = t.accentAmber;
    t.green = "#b8bb26";
    t.red = "#fb4934";
    t.orange = "#fe8019";
    t.blue = "#8ec07c";
    t.aqua = "#8ec07c";
    t.amber = t.accentAmber;
    t.sage = t.accentTeal;
    return t;
}

Theme Theme::gruvboxLight() {
    Theme t;
    t.dark = false;
    // Gruvbox light keeps the same warm amber/green semantics and clear contrast.
    t.bg = "#fbf1c7";
    t.bgPage = "#f2e5bc";
    t.placeholder = "#928374";
    t.okDot = "#66620b";
    t.badDot = "#9d0006";
    t.sidebar = "#ebdbb2";
    t.titleBar = "#f2e5bc";
    t.card = "#f9f5d7";
    t.cardHover = "#ebdbb2";
    t.input = "#f9f5d7";
    t.canvas = "#f2e5bc";
    t.grid = "#ebdbb2";
    // Keep 1px control and card outlines distinguishable against the cream page,
    // card, and sidebar surfaces (at least 3:1 contrast for non-text boundaries).
    t.border = "#87796d";
    t.borderCard = "#928374";
    t.surface = "#f9f5d7";
    t.surfaceHover = "#ebdbb2";
    t.headerButtonBorder = "#87796d";
    t.text = "#282828";
    t.muted = "#504945";
    t.dim = "#665c54";
    // Use a deeper amber for cream-text buttons and small accent text; keep classic
    // #b57614 Gruvbox amber in the translucent accent tint, with distinct hover/pressed states.
    t.accentPrimary = "#8f5b0a";
    t.accentPrimaryHover = "#754a0a";
    t.accentPrimaryPressed = "#684109";
    t.accentPrimaryTint = QColor(143, 91, 10, 34);
    t.accentAmber = "#8f5b0a";
    t.accentAmberHover = "#754a0a";
    t.accentAmberPressed = "#684109";
    t.accentAmberTint = QColor(181, 118, 20, 34);
    t.accentTeal = "#076678";
    t.accentTealHover = "#055160";
    t.lime = "#66620b";
    t.error = "#9d0006";
    t.errorBg = QColor(157, 0, 6, 16);
    t.yellow = t.accentAmber;
    t.green = "#66620b";
    t.red = "#9d0006";
    t.orange = "#af3a03";
    t.blue = "#076678";
    t.aqua = "#076678";
    t.amber = t.accentAmber;
    t.sage = t.accentTeal;
    return t;
}

Theme Theme::nordDark() {
    Theme t = Theme::gruvboxDark();
    t.bg = "#2e3440";
    t.bgPage = "#242933";
    t.sidebar = "#2b303b";
    t.titleBar = "#242933";
    t.card = "#3b4252";
    t.cardHover = "#434c5e";
    t.input = "#2e3440";
    t.canvas = "#242933";
    t.grid = "#3b4252";
    t.border = "#596579";
    t.borderCard = "#4c566a";
    t.surface = "#3b4252";
    t.surfaceHover = "#434c5e";
    t.headerButtonBorder = "#596579";
    t.placeholder = "#9aa5b8";
    t.okDot = "#a3be8c";
    t.badDot = "#bf616a";
    t.text = "#eceff4";
    t.muted = "#d8dee9";
    t.dim = "#aeb8c8";
    t.accentPrimary = "#88c0d0";
    t.accentPrimaryHover = "#8fbcbb";
    t.accentPrimaryPressed = "#5e81ac";
    t.accentPrimaryTint = QColor(136, 192, 208, 38);
    t.accentAmber = "#ebcb8b";
    t.accentAmberHover = "#f0d399";
    t.accentAmberPressed = "#d08770";
    t.accentAmberTint = QColor(235, 203, 139, 38);
    t.accentTeal = "#8fbcbb";
    t.accentTealHover = "#88c0d0";
    t.lime = "#a3be8c";
    t.error = "#bf616a";
    t.errorBg = QColor(191, 97, 106, 28);
    t.yellow = t.accentAmber;
    t.green = t.okDot;
    t.red = "#bf616a";
    t.orange = "#d08770";
    t.blue = "#81a1c1";
    t.aqua = "#8fbcbb";
    t.amber = t.accentAmber;
    t.sage = t.accentTeal;
    return t;
}

Theme Theme::nordLight() {
    Theme t = Theme::gruvboxLight();
    t.dark = false;
    t.bg = "#eceff4";
    t.bgPage = "#e5e9f0";
    t.sidebar = "#e5e9f0";
    t.titleBar = "#e5e9f0";
    t.card = "#f8f9fb";
    t.cardHover = "#e5e9f0";
    t.input = "#ffffff";
    t.canvas = "#e5e9f0";
    t.grid = "#d8dee9";
    t.border = "#8793a5";
    t.borderCard = "#aab3c1";
    t.surface = "#f8f9fb";
    t.surfaceHover = "#e5e9f0";
    t.headerButtonBorder = "#8793a5";
    t.placeholder = "#667085";
    t.okDot = "#4f7c54";
    t.badDot = "#a63b45";
    t.text = "#2e3440";
    t.muted = "#3b4252";
    t.dim = "#596579";
    t.accentPrimary = "#4c6f9c";
    t.accentPrimaryHover = "#3b5f8c";
    t.accentPrimaryPressed = "#34557d";
    t.accentPrimaryTint = QColor(76, 111, 156, 30);
    t.accentAmber = "#8a5c13";
    t.accentAmberHover = "#70490f";
    t.accentAmberPressed = "#5f3e0d";
    t.accentAmberTint = QColor(138, 92, 19, 30);
    t.accentTeal = "#376d72";
    t.accentTealHover = "#2e5c60";
    t.lime = "#4f7c54";
    t.error = "#a63b45";
    t.errorBg = QColor(166, 59, 69, 18);
    t.yellow = t.accentAmber;
    t.green = t.okDot;
    t.red = "#a63b45";
    t.orange = "#a85d24";
    t.blue = "#4c6f9c";
    t.aqua = "#376d72";
    t.amber = t.accentAmber;
    t.sage = t.accentTeal;
    return t;
}

// ============================================================================
// ThemeManager
// ============================================================================

ThemeManager& ThemeManager::instance() {
    static ThemeManager manager;
    return manager;
}

void ThemeManager::loadFonts() {
   for (const char* f : {":/fonts/Inter-Regular.otf", ":/fonts/Inter-Medium.otf", ":/fonts/Inter-SemiBold.otf",
                          ":/fonts/NotoSansArabic.ttf",
                          ":/fonts/JetBrainsMono-Regular.ttf", ":/fonts/JetBrainsMono-Bold.ttf"})
        QFontDatabase::addApplicationFont(f);
}

namespace {
QSettings* settingsScope() {
    static QSettings settings("PHY104", "PHY104OpticalAssistant");
    return &settings;
}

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
}

QString ThemeManager::themeId() {
    const QString saved = settingsScope()->value("ui/theme").toString().toLower();
    if (saved == "gruvbox-dark" || saved == "gruvbox-light" || saved == "nord-dark" || saved == "nord-light")
        return saved;
    return settingsScope()->value("ui/dark", true).toBool() ? QStringLiteral("gruvbox-dark")
                                                              : QStringLiteral("gruvbox-light");
}

bool ThemeManager::storedDarkTheme() { return themeId().endsWith("-dark"); }

QString ThemeManager::uiScaleMode() {
    const QString mode = settingsScope()->value("ui/scale", QStringLiteral("auto")).toString().toLower();
    return QStringList{"auto", "100", "125", "150"}.contains(mode) ? mode : QStringLiteral("auto");
}

void ThemeManager::setUiScaleMode(const QString& mode) {
    const QString normalized = mode.toLower();
    settingsScope()->setValue("ui/scale", QStringList{"auto", "100", "125", "150"}.contains(normalized)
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

QString ThemeManager::loadQssFromResource() {
    QFile file(":/styles/phy104.qss");
    if (!file.open(QFile::ReadOnly | QFile::Text)) {
        qWarning("ThemeManager: could not open :/styles/phy104.qss");
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

void ThemeManager::apply(QApplication& app, bool dark) {
    const QString family = themeId().startsWith("nord-") ? QStringLiteral("nord") : QStringLiteral("gruvbox");
    apply(app, family + (dark ? QStringLiteral("-dark") : QStringLiteral("-light")));
}

void ThemeManager::apply(QApplication& app, const QString& requestedThemeId) {
    const QString normalized = requestedThemeId.toLower();
    const QString id = QStringList{"gruvbox-dark", "gruvbox-light", "nord-dark", "nord-light"}.contains(normalized)
        ? normalized : QStringLiteral("gruvbox-dark");
    settingsScope()->setValue("ui/theme", id);
    const bool dark = id.endsWith("-dark");
    settingsScope()->setValue("ui/dark", dark);
    if (id == "nord-dark") m_theme = Theme::nordDark();
    else if (id == "nord-light") m_theme = Theme::nordLight();
    else if (id == "gruvbox-light") m_theme = Theme::gruvboxLight();
    else m_theme = Theme::gruvboxDark();
    const Theme& t = m_theme;

    app.setStyle(QStyleFactory::create("Fusion"));
    const qreal scale = uiScaleFactor();
    QFont font(uiFont());
    font.setFamilies(uiFontFamilies());
    font.setPixelSize(qRound(12 * scale));
    app.setFont(font);

    QPalette p;
    p.setColor(QPalette::Window, t.bg);
    p.setColor(QPalette::WindowText, t.text);
    p.setColor(QPalette::Base, t.input);
    p.setColor(QPalette::AlternateBase, t.card);
    p.setColor(QPalette::Text, t.text);
    p.setColor(QPalette::Button, t.card);
    p.setColor(QPalette::ButtonText, t.text);
    p.setColor(QPalette::Highlight, t.accentPrimary);
    p.setColor(QPalette::HighlightedText, t.bg);
    p.setColor(QPalette::ToolTipBase, t.card);
    p.setColor(QPalette::ToolTipText, t.text);
    p.setColor(QPalette::PlaceholderText, t.placeholder);
    p.setColor(QPalette::Link, t.accentPrimary);
    p.setColor(QPalette::Disabled, QPalette::Text, t.dim);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, t.dim);
    app.setPalette(p);

    QString qss = scaleStyleSheet(loadQssFromResource(), scale);

    const std::pair<const char*, QColor> tokens[] = {
        {"@bg@", t.bg}, {"@pageBg@", t.bgPage}, {"@placeholder@", t.placeholder},
        {"@okDot@", t.okDot}, {"@badDot@", t.badDot},
        {"@sidebar@", t.sidebar}, {"@card@", t.card}, {"@surface@", t.surface}, {"@surfaceHover@", t.surfaceHover},
        {"@border@", t.border}, {"@borderCard@", t.borderCard}, {"@headerButtonBorder@", t.headerButtonBorder},
        {"@text@", t.text}, {"@muted@", t.muted},
        {"@dim@", t.dim},
        {"@accentPrimary@", t.accentPrimary}, {"@accentPrimaryHover@", t.accentPrimaryHover},
        {"@accentPrimaryPressed@", t.accentPrimaryPressed},
        {"@accentAmber@", t.accentAmber}, {"@accentAmberHover@", t.accentAmberHover},
        {"@accentAmberPressed@", t.accentAmberPressed},
        {"@accentTeal@", t.accentTeal}, {"@accentTealHover@", t.accentTealHover},
        {"@lime@", t.lime}, {"@error@", t.error},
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
    qss.replace("@accentAmberTint@",
                QString("rgba(%1,%2,%3,%4)")
                    .arg(t.accentAmberTint.red())
                    .arg(t.accentAmberTint.green())
                    .arg(t.accentAmberTint.blue())
                    .arg(t.accentAmberTint.alpha()));

    qss.replace("@chevron@", t.dark ? ":/icons/chevron-down-dark.svg"
                                    : ":/icons/chevron-down-light.svg");

    app.setStyleSheet(qss);
    emit themeChanged();
}

} // namespace phy104
