#include "ThemeManager.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QLineEdit>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDir>
#include <QSet>
#include <algorithm>
#include <QList>
#include <QPair>
#include <QPalette>
#include <QRegularExpression>
#include "SqliteSettings.h"
#include <QStringList>
#include <QWidget>
#include <QStyleFactory>

namespace phy104 {

namespace {
const QStringList& themeColorKeys() {
    static const QStringList keys{
        "bg", "bgPage", "sidebar", "titleBar", "card", "cardHover", "input", "canvas", "grid", "border", "borderCard",
        "surface", "surfaceHover", "headerButtonBorder", "placeholder", "okDot", "badDot", "text", "muted", "dim",
        "accentPrimary", "accentPrimaryHover", "accentPrimaryPressed", "accentPrimaryTint", "accentAmber", "accentAmberHover",
        "accentAmberPressed", "accentAmberTint", "accentTeal", "accentTealHover", "lime", "error", "errorBg",
        "yellow", "green", "red", "orange", "blue", "aqua", "amber", "sage"};
    return keys;
}

bool readThemeJson(const QString& id, QJsonObject* object, QString* error = nullptr) {
    QFile file(QStringLiteral(":/themes/%1.json").arg(id));
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Could not open theme resource %1").arg(file.fileName());
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) *error = QStringLiteral("Invalid JSON in %1: %2").arg(file.fileName(), parseError.errorString());
        return false;
    }
    *object = document.object();
    if (object->value(QStringLiteral("id")).toString() != id ||
        !object->value(QStringLiteral("family")).isString() || object->value(QStringLiteral("family")).toString().isEmpty() ||
        !object->value(QStringLiteral("label")).isString() || object->value(QStringLiteral("label")).toString().isEmpty() ||
        !object->value(QStringLiteral("order")).isDouble() || !object->value(QStringLiteral("dark")).isBool() ||
        object->value(QStringLiteral("mode")).toString() != QStringLiteral("full")) {
        if (error) *error = QStringLiteral("Theme %1 has invalid metadata").arg(id);
        return false;
    }
    const QJsonValue colorsValue = object->value(QStringLiteral("colors"));
    if (!colorsValue.isObject()) {
        if (error) *error = QStringLiteral("Theme %1 has no colors object").arg(id);
        return false;
    }
    const QJsonObject colors = colorsValue.toObject();
    for (const QString& key : themeColorKeys()) {
        const QJsonValue value = colors.value(key);
        const QColor color(value.toString());
        if (!value.isString() || !color.isValid()) {
            if (error) *error = QStringLiteral("Theme %1 has missing or invalid color '%2'").arg(id, key);
            return false;
        }
    }
    if (colors.size() != themeColorKeys().size()) {
        if (error) *error = QStringLiteral("Theme %1 contains unknown color fields").arg(id);
        return false;
    }
    return true;
}

Theme loadThemeData(const QString& id, QString* error = nullptr) {
    QJsonObject object;
    if (!readThemeJson(id, &object, error)) return Theme{};
    const QJsonObject c = object.value(QStringLiteral("colors")).toObject();
    auto color = [&c](const char* name) { return QColor(c.value(QLatin1String(name)).toString()); };
    Theme t;
    t.dark = object.value(QStringLiteral("dark")).toBool();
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
Theme Theme::solarizedDark() { return loadThemeData(QStringLiteral("solarized-dark")); }
Theme Theme::solarizedLight() { return loadThemeData(QStringLiteral("solarized-light")); }

// ============================================================================
// ThemeManager
// ============================================================================

ThemeManager& ThemeManager::instance() {
    static ThemeManager manager;
    return manager;
}

QList<ThemeDefinition> ThemeManager::availableThemes() {
    QList<ThemeDefinition> definitions;
    const QDir directory(QStringLiteral(":/themes"));
    for (const QString& fileName : directory.entryList({QStringLiteral("*.json")}, QDir::Files)) {
        const QString id = fileName.left(fileName.size() - 5);
        QJsonObject object;
        if (!readThemeJson(id, &object)) continue;
        definitions.push_back({id, object.value(QStringLiteral("family")).toString(),
                               object.value(QStringLiteral("label")).toString(),
                               object.value(QStringLiteral("order")).toInt(),
                               object.value(QStringLiteral("dark")).toBool()});
    }
    std::sort(definitions.begin(), definitions.end(), [](const ThemeDefinition& left, const ThemeDefinition& right) {
        return left.order < right.order;
    });
    return definitions;
}

bool ThemeManager::validateThemeData(QString* error) {
    const QDir directory(QStringLiteral(":/themes"));
    const QStringList files = directory.entryList({QStringLiteral("*.json")}, QDir::Files);
    if (files.isEmpty()) {
        if (error) *error = QStringLiteral("No bundled theme data found");
        return false;
    }
    QSet<QString> ids;
    QSet<int> orders;
    for (const QString& fileName : files) {
        const QString id = fileName.left(fileName.size() - 5);
        QJsonObject object;
        QString reason;
        if (!readThemeJson(id, &object, &reason)) {
            if (error) *error = reason;
            return false;
        }
        const int order = object.value(QStringLiteral("order")).toInt(-1);
        if (ids.contains(id) || orders.contains(order)) {
            if (error) *error = QStringLiteral("Duplicate theme ID or order in %1").arg(fileName);
            return false;
        }
        ids.insert(id);
        orders.insert(order);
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
SqliteSettings* settingsScope() {
    static SqliteSettings settings;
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

bool isDarkThemeId(const QString& id) {
    QJsonObject object;
    return readThemeJson(id, &object) && object.value(QStringLiteral("dark")).toBool();
}
}

QString ThemeManager::themeId() {
    const QString saved = settingsScope()->value("ui/theme").toString().toLower();
    for (const ThemeDefinition& definition : availableThemes())
        if (definition.id == saved) return saved;
    return settingsScope()->value("ui/dark", true).toBool() ? QStringLiteral("gruvbox-dark")
                                                              : QStringLiteral("gruvbox-light");
}

bool ThemeManager::storedDarkTheme() { return isDarkThemeId(themeId()); }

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
    const QString current = themeId();
    QString family = current.left(current.lastIndexOf('-'));
    QString next;
    if (family == "catppuccin") {
        next = dark ? (current == "catppuccin-latte" ? QStringLiteral("catppuccin-mocha") : current)
                    : QStringLiteral("catppuccin-latte");
    } else {
        next = family + (dark ? QStringLiteral("-dark") : QStringLiteral("-light"));
    }
    apply(app, next);
}

void ThemeManager::apply(QApplication& app, const QString& requestedThemeId) {
    const QString normalized = requestedThemeId.toLower();
    QString id = QStringLiteral("gruvbox-dark");
    for (const ThemeDefinition& definition : availableThemes()) {
        if (definition.id == normalized) { id = normalized; break; }
    }
    QString loadError;
    m_theme = loadThemeData(id, &loadError);
    if (!m_theme.bg.isValid()) {
        qWarning("ThemeManager: %s; falling back to Gruvbox dark", qPrintable(loadError));
        id = QStringLiteral("gruvbox-dark");
        m_theme = loadThemeData(id);
    }
    {
        const SqliteSettings::Transaction transaction(*settingsScope());   // the theme and its dark flag are written together
        settingsScope()->setValue("ui/theme", id);
        const bool dark = m_theme.dark;
        settingsScope()->setValue("ui/dark", dark);
    }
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
