#pragma once
#include <QColor>
#include <QFont>
#include <QObject>
#include <QStringList>
#include <QList>

class QApplication;
class QLineEdit;
class QWidget;

namespace phy104 {

/// Shared semantic colors for the selectable application palettes.
struct Theme {
    bool dark = true;

    // surfaces
    QColor bg, bgPage, sidebar, titleBar, card, cardHover, input, canvas, grid, border, borderCard;
    QColor surface, surfaceHover, headerButtonBorder;
    QColor placeholder, okDot, badDot;

    // text
    QColor text, muted, dim;

    // accent (primary action, titles, active navigation)
    QColor accentPrimary, accentPrimaryHover, accentPrimaryPressed, accentPrimaryTint;
    QColor accentAmber, accentAmberHover, accentAmberPressed, accentAmberTint;
    QColor accentTeal, accentTealHover;

    // semantic
    QColor lime;        // valid / success
    QColor error, errorBg;

    // older names still used by the SVG diagrams, LaTeX, Plots and OpticsCanvases
    QColor yellow, green, red, orange, blue, aqua, amber, sage;

    static Theme gruvboxDark();
    static Theme gruvboxLight();
    static Theme nordDark();
    static Theme nordLight();
    static Theme catppuccinLatte();
    static Theme catppuccinFrappe();
    static Theme catppuccinMacchiato();
    static Theme catppuccinMocha();
    static Theme draculaDark();
    static Theme draculaLight();
    static Theme tokyoNightDark();
    static Theme tokyoNightLight();
    static Theme solarizedDark();
    static Theme solarizedLight();
};

/// Descriptive metadata bundled beside each palette's semantic colors.
struct ThemeDefinition {
    QString id;
    QString family;
    QString label;
    int order = 0;
    bool dark = true;
};

/// Loads bundled palettes, applies the shared widget stylesheet, and announces theme changes.
class ThemeManager : public QObject {
    Q_OBJECT
public:
    /// Palette metadata loaded from the same bundled JSON files as the colors.
    static QList<ThemeDefinition> availableThemes();
    /// Validate every bundled palette and report a useful error on malformed data.
    static bool validateThemeData(QString* error = nullptr);
    static ThemeManager& instance();

    static void loadFonts();                       // call once, before creating widgets
    static QString uiFont() { return "Inter"; }
    /// Shared sans-serif and glyph fallback order for English, Arabic and custom-painted UI text.
    static QStringList uiFontFamilies() { return {uiFont(), "Noto Sans Arabic", "DejaVu Sans", "Segoe UI", "Arial"}; }
    static QString monoFont() { return "JetBrains Mono"; }

    /// Apply a theme to the application. The bool overload changes the current palette family.
    /// @param dark true = dark appearance, false = light appearance
    void apply(QApplication& app, bool dark);
    /// Apply one of the selectable named palettes; the ID is persisted between launches.
    void apply(QApplication& app, const QString& themeId);

    const Theme& theme() const { return m_theme; }
    bool isDark() const { return m_theme.dark; }

    /// The theme chosen in the last run (saved by apply(); read by main() before the UI is built).
    static bool storedDarkTheme();
    static QString themeId();

    /// User-selected scale mode: "auto", "100", "125", or "150" percent.
    static QString uiScaleMode();
    static void setUiScaleMode(const QString& mode);
    /// Current effective UI scale; Auto delegates native display scaling to Qt.
    static qreal uiScaleFactor();
    static int scaled(int logicalPixels);

signals:
    void themeChanged();

private:
    ThemeManager() = default;
    static QString styleSheet(const Theme& t);
    static QString loadQssFromResource();

    Theme m_theme = Theme::gruvboxDark();
};

} // namespace phy104
