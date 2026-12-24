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
    /// diagrams draw their labels. Equal to `muted` for fifteen of the sixteen database palettes;
    /// Solarized light is 0.11 short of 4.5:1 and needs a 5 % deepening. The source palette is not modified.
    QColor canvasText;
    /// The same adjustment for chart tick labels, which use `dim`. Five database palettes put `dim`
    /// under 4.5:1 against their canvas (Solarized both ways, Tokyo Night both ways, Catppuccin Latte),
    /// which made axis numbers hard to read. Equal to `dim` where it already passes.
    QColor canvasTick;

    // accent (primary action, titles, active navigation)
    QColor accentPrimary, accentPrimaryHover, accentPrimaryPressed, accentPrimaryTint;
    QColor accentAmber, accentAmberHover, accentAmberPressed, accentAmberTint;
    QColor accentTeal, accentTealHover;

    // semantic
    QColor lime;        // valid / success
    QColor error, errorBg;
    /// `error` adjusted until it is readable as *small text* on every surface the stylesheet paints it on:
    /// field errors and Markdown warning headings can land on inputs, cards or the page; the status
    /// strip composites `errorBg` over its title-bar/surface backdrop. Five database palettes already
    /// clear 4.5:1 on every error surface (Catppuccin Mocha, Gruvbox light, Neon Cyber magenta, Nord
    /// light, Tokyo Night dark); the others are adjusted only where needed. No source palette is modified.
    QColor errorText;

    // older names still used by the SVG diagrams, LaTeX, Plots and OpticsCanvases
    QColor yellow, green, red, orange, blue, aqua, amber, sage;
    /// `amber` and `sage` adjusted until a 1 px stroke of them clears 3:1 against `canvas` (the non-text
    /// floor). Catppuccin Latte's amber reaches only 2.15:1 and Nour El Ain Light's amber 2.64:1, so
    /// diagram lines there were faint. Equal to the stored colour wherever it already passes.
    QColor canvasAmber, canvasSage;
    /// `dim` adjusted until it clears 3:1 against the page `bg`, the floor for text that conveys state
    /// (disabled controls). Equal to `dim` wherever it already passes.
    QColor pageDim;

    /// Accent colours that the interface paints as *small text*: values on cards, hover labels,
    /// Equation Lab status, Markdown syntax, and highlighted panel metadata on the title bar. Each is
    /// lifted (or deepened) until it clears 4.5:1 on the page, a card, input and title-bar surfaces.
    /// Without this, Catppuccin Latte's amber reached 2.49:1 on a card and Solarized light's 2.98:1.
    /// Equal to the stored colour wherever it already passes; the stored palette is never modified.
    QColor amberText, amberTextHover, limeText;
    /// The same treatment for the two inks the formula list paints as text (`yellow`, `aqua`).
    QColor yellowText, aquaText;
    /// `muted` lifted until it clears 4.5:1 on every surface the stylesheet paints it on: the page,
    /// title bar, card, sidebar, raised controls and Markdown inputs. Solarized light's sidebar was 3.64:1.
    QColor mutedText;
    /// `accentPrimary` as *text* — palette links, selected rows, panel titles and active states.
    /// It is adjusted against the page, title bar, cards, controls, and accent tints composited over
    /// those surfaces; stored palette colours remain unchanged.
    QColor primaryText;
    /// Accent fills and strokes, each derived only when needed to clear 3:1 on plain and tinted
    /// surfaces. The QSS and custom-painted controls use these instead of the raw palette state inks.
    QColor accentPrimaryMark, accentPrimaryHoverMark, accentPrimaryPressedMark;
    /// Foreground inks on the corresponding safe primary, hover and pressed fills. Some palettes need
    /// dark ink on a bright accent, so each foreground is derived against its actual fill.
    QColor primaryOnAccent, primaryOnAccentHover, primaryOnAccentPressed;
    /// The status dots and bullets, painted as glyphs, so they take the 4.5:1 text floor. Nord dark's
    /// red reached 2.46:1 against a card.
    QColor okDotText, badDotText;
    /// The placeholder of an empty field is text too (Qt paints it through QPalette::PlaceholderText
    /// and the stylesheet names it), so it is lifted to 4.5:1 on an input, a card and the page.
    QColor placeholderText;

    /// Chart series strokes (`lime`, `blue`) lifted to the 3:1 non-text floor against `canvas`, which
    /// is where the plots draw them; `canvasAmber`/`canvasSage` below do the same for diagrams.
    QColor canvasLime, canvasBlue;
    /// `grid` lifted until a chart grid line reaches 1.25:1 against `canvas`.
    QColor canvasGrid;
    /// Diagram inks for the SVG templates. Each clears 3:1 against `card`, where the diagrams sit:
    /// six palettes drew at least one stroke under it (Catppuccin Latte's red/yellow/orange at 2.5:1,
    /// Nord dark's red at 2.46:1).
    QColor diagramRed, diagramGreen, diagramYellow, diagramOrange, diagramBlue, diagramAqua;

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
    static Theme nourElAinLight();
    static Theme nourElAinDarkOcean();

    /// The palette with this id, adjusted for contrast exactly as the UI receives it. Includes the
    /// code-defined Nou Elan variants and legacy Nord palettes; an unknown id falls back to Gruvbox dark.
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

/// Logical spacing rhythm shared by every screen. Values are scaled once by ThemeManager::space().
enum class UiSpace : int {
    Micro = 2,
    Tight = 4,
    LabelGap = 5,
    Compact = 6,
    Standard = 8,
    SidebarInset = 9,
    Comfortable = 10,
    Section = 12,
    CardGap = 14,
    PanelInset = 16,
    SidebarBrandInset = 18,
};

/// Loads bundled palettes, applies the shared widget stylesheet, and announces theme changes.
class ThemeManager : public QObject {
    Q_OBJECT
public:
    /// Palette metadata for Appearance: hides legacy Nord choices, then adds code-defined Nou Elan
    /// variants after the Equation Lab unlock. Nord palette data remains loadable for saved settings.
    static QList<ThemeDefinition> availableThemes();
    /// Validate the full database catalog (including legacy Nord colors) and hidden Nou Elan palettes.
    static bool validateThemeData(QString* error = nullptr);
    /// True after an Equation Lab easter-egg alias has been entered; the unlock persists in preferences.
    static bool isNourElAinUnlocked();
    /// Reveal the two Nour El Ain variants without changing the active palette. Returns true only on
    /// the transition from locked to unlocked, when the Appearance menu needs to add the new actions.
    bool revealNourElAin();
    static ThemeManager& instance();

    /// True after a Nou Elan Equation Lab alias has been entered; the unlock persists in preferences.
    static bool isNourElAinUnlocked();
    /// Reveal the two Nou Elan variants without changing the active palette. Returns true only on
    /// the transition from locked to unlocked, when the Appearance menu needs to add the new actions.
    bool revealNourElAin();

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
    /// Scaled value from the shared PHY104 spacing rhythm.
    static int space(UiSpace value) { return scaled(static_cast<int>(value)); }

signals:
    /// A revealed theme family became selectable in the Appearance menu without changing the active palette.
    void availableThemesChanged();
    /// \p persisted is false when the new palette is on screen but its theme id and dark flag were
    /// not written: the user's choice will be gone on the next start, and only the window can say so.
    void themeChanged(bool persisted);

private:
    ThemeManager() = default;
    static QString loadQssFromResource();

    Theme m_theme = Theme::gruvboxDark();
};

} // namespace phy104
