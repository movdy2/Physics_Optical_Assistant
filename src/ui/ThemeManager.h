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
    /// `muted` adjusted until it is readable as small text on `canvas`, which is where charts and
    /// diagrams draw their labels. Equal to `muted` for fifteen of the sixteen palettes; Solarized
    /// light is 0.11 short of 4.5:1 and needs a 5 % deepening. The stored palette is not modified.
    QColor canvasText;
    /// The same adjustment for chart tick labels, which use `dim`. Five palettes put `dim` under 4.5:1
    /// against their own canvas (Solarized both ways, Tokyo Night both ways, Catppuccin Latte), which made
    /// axis numbers hard to read. Equal to `dim` where it already passes.
    QColor canvasTick;

    // accent (primary action, titles, active navigation)
    QColor accentPrimary, accentPrimaryHover, accentPrimaryPressed, accentPrimaryTint;
    QColor accentAmber, accentAmberHover, accentAmberPressed, accentAmberTint;
    QColor accentTeal, accentTealHover;

    // semantic
    QColor lime;        // valid / success
    QColor error, errorBg;
    /// `error` adjusted until it is readable as *small text* on every surface the stylesheet paints it on:
    /// `QLabel#fieldError` is 10 px and can land on a card or directly on the page, and `QLabel#statusError`
    /// sits on the 8 % `errorBg` tint over a card. Equal to `error` for the five palettes that already
    /// clear 4.5:1 on all three (Catppuccin Mocha, Dracula light, Gruvbox light, Nord light, Tokyo Night
    /// dark); the other nine are lifted toward white or deepened toward black. The stored palette is never
    /// modified, so the published colours stay what their authors published.
    QColor errorText;

    // older names still used by the SVG diagrams, LaTeX, Plots and OpticsCanvases
    QColor yellow, green, red, orange, blue, aqua, amber, sage;
    /// `amber` and `sage` adjusted until a 1 px stroke of them clears 3:1 against `canvas` (the non-text
    /// floor). Catppuccin Latte's amber reaches only 2.15:1 and Solarized light's two reach 2.6:1, so
    /// diagram lines there were faint. Equal to the stored colour wherever it already passes.
    QColor canvasAmber, canvasSage;
    /// `dim` adjusted until it clears 3:1 against the page `bg`, the floor for text that conveys state
    /// (disabled controls). Solarized light is 2.93:1 there; every other palette already passes and is
    /// left exactly as stored.
    QColor pageDim;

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

    /// The palette with this id, adjusted for contrast exactly as the UI receives it. Falls back to
    /// gruvbox-dark for an unknown id, like loadThemeData() does. Tests use this to check every bundled
    /// palette without listing the sixteen factories again.
    static Theme forId(const QString& id);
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
    /// Palette metadata, from the same bundled catalog as the colours (data/content.sqlite3).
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
    /// \p persisted is false when the new palette is on screen but its theme id and dark flag were
    /// not written: the user's choice will be gone on the next start, and only the window can say so.
    void themeChanged(bool persisted);

private:
    ThemeManager() = default;
    static QString loadQssFromResource();

    Theme m_theme = Theme::gruvboxDark();
};

} // namespace phy104
