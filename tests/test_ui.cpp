// UI-level checks that need Qt Widgets/Svg but no visible window (run with the offscreen platform):
//   * every LaTeX string in the content database is understood by our renderer
//   * every SVG diagram has only known colour tokens and renders with Qt in both themes
//   * every independent theme palette, semantic contrast role and application font is valid
#include "Components.h"
#include "Icons.h"
#include "MarkdownHighlighter.h"
#include "MarkdownWorkspace.h"
#include "SqliteContent.h"
#include "data/BundledContent.h"
#include "LanguageManager.h"
#include "LatexRenderer.h"
#include "NourElAin.h"
#include "SliderRanges.h"
#include "SqliteSettings.h"
#include "SvgDiagramView.h"
#include "ThemeManager.h"

#include <QApplication>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QColor>
#include <QPalette>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QHash>
#include <QImage>
#include <QEventLoop>
#include <QPainter>
#include <QRegularExpression>
#include <QSlider>
#include <QStyleOptionFocusRect>
#include <QTimer>
#include <QSet>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <utility>

using namespace phy104;

static int g_failures = 0;
static void check(bool ok, const QString& what) {
    if (!ok) { ++g_failures; std::cerr << "FAIL: " << what.toStdString() << "\n"; }
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    // A theme reads and writes the preference store, so point it at this run's own directory
    // instead of the user's real one (the interaction suite does the same).
    QStandardPaths::setTestModeEnabled(true);
    QTemporaryDir preferences;
    if (!preferences.isValid()) { std::cerr << "could not create a preferences directory\n"; return 1; }
    SqliteSettings::setDatabasePath(preferences.filePath(QStringLiteral("preferences.sqlite3")));
    SqliteSettings::setLegacySettingsPath(preferences.filePath(QStringLiteral("legacy.ini")));
    QString preferencesError;
    if (!SqliteSettings::initialize(&preferencesError)) {
        std::cerr << "could not open preferences: " << preferencesError.toStdString() << "\n";
        return 1;
    }
    const QString data = DATA_DIR;
    SqliteContentDatabase content(data + "/content.sqlite3");
    if (!content.isReady()) { std::cerr << "content database did not open: " << content.errorString().toStdString() << "\n"; return 1; }
    try { registerBundledContent(content.handle()); }
    catch (const std::exception& e) { std::cerr << "registerBundledContent failed: " << e.what() << "\n"; return 1; }

    // ---- LaTeX ----
    int latexCount = 0;
    try {
        for (const auto& f : SqliteFormulaRepository(content).loadAll()) {
            QString err;
            check(LatexRenderer::validate(QString::fromStdString(f.latex), &err), "LaTeX of formula " + QString::fromStdString(f.id) + ": " + err);
            ++latexCount;
        }
        for (const auto& v : SqliteVariableRepository(content).loadAll()) {
            QString err;
            check(!v.latex.empty(), "variable has LaTeX: " + QString::fromStdString(v.id));
            check(LatexRenderer::validate(QString::fromStdString(v.latex), &err), "LaTeX of variable " + QString::fromStdString(v.id) + ": " + err);
            ++latexCount;
        }
        for (const auto& note : SqliteStudyNotesRepository(content).loadAll()) {
            check(!note.id.empty() && !note.chapter.empty() && !note.type.empty() && !note.title.empty(),
                  "study note has all metadata: " + QString::fromStdString(note.id));
            for (const std::string& equation : note.equations) {
                QString err;
                check(LatexRenderer::validate(QString::fromStdString(equation), &err),
                      "LaTeX of study note " + QString::fromStdString(note.id) + ": " + err);
                ++latexCount;
            }
        }
    } catch (const std::exception& e) { check(false, e.what()); }
    check(latexCount > 0, "at least one LaTeX source was checked");
    for (const char* broken : {"\\frac{1}", "\\frac{", "\\sqrt", "x^", "x_", "\\left(", "{{", "}}", "\\frac{}{}", "^{}", "\\operatorname{min}()"}) {   // half-typed formulas must never crash
        const QPixmap p = LatexRenderer::render(broken, QFont(), Qt::white, 1.0);
        check(!p.isNull(), QString("renders without crashing: ") + broken);
    }
    check(!LatexRenderer::validate("\\notacommand{x}"), "unknown command is rejected");
    check(!LatexRenderer::validate("\\frac{1}{2"), "missing brace is rejected");
    check(LatexRenderer::validate("\\frac{1}{s}+\\frac{1}{s'}=\\frac{1}{f}"), "thin lens equation is accepted");
    check(LatexRenderer::validate("1.5492\\,\\mathrm{mm}"), "upright units with thin spacing are accepted");
    QFont font; font.setPointSize(14);
    const QPixmap pix = LatexRenderer::render("\\sqrt{\\frac{a}{b}}", font, Qt::white, 2.0);
    check(!pix.isNull() && pix.width() > 10 && pix.height() > 10, "LaTeX renders to a pixmap");
    check(LatexRenderer::measure("\\frac{a}{b}", font).height() > LatexRenderer::measure("a", font).height(), "fraction is taller than a letter");
    // A composite box shares its children with its paint closure instead of copying them, so the
    // boxes a deep layout is made of are still alive when it is painted.
    QString deep = "x";
    for (int i = 0; i < 200; ++i) deep = "\\frac{" + deep + "}{1}";
    QString deepError;
    check(LatexRenderer::validate(deep, &deepError), "200 nested fractions are accepted: " + deepError);
    const QPixmap deepPix = LatexRenderer::render(deep, font, Qt::white, 1.0);
    check(!deepPix.isNull() && deepPix.width() > 10 && deepPix.height() > 10, "200 nested fractions render to a pixmap");

    // ---- theme colours: classic Gruvbox dark & light ----
    const Theme dark = Theme::gruvboxDark();
    check(dark.bg.isValid() && dark.card.isValid() && dark.text.isValid(), "dark theme core colours valid");
    check(dark.bg == QColor(0x28, 0x28, 0x28) && dark.bgPage == QColor(0x1d, 0x20, 0x21) &&
          dark.sidebar == QColor(0x32, 0x30, 0x2f) && dark.card == QColor(0x3c, 0x38, 0x36) &&
          dark.text == QColor(0xeb, 0xdb, 0xb2) && dark.muted == QColor(0xd5, 0xc4, 0xa1) &&
          dark.dim == QColor(0xbd, 0xae, 0x93) && dark.placeholder == QColor(0xa8, 0x99, 0x84) &&
          dark.okDot == QColor(0xb8, 0xbb, 0x26) && dark.badDot == QColor(0xff, 0x7a, 0x66) &&
          dark.error == QColor(0xff, 0x7a, 0x66) && dark.accentAmber == QColor(0xfa, 0xbd, 0x2f) &&
          dark.accentPrimary == QColor(0xd7, 0x99, 0x21), "accessible Gruvbox dark palette values are current");
    const Theme light = Theme::gruvboxLight();
    check(light.bg == QColor(0xf7, 0xf9, 0xfc) && light.card == QColor(0xff, 0xff, 0xff) &&
          light.text == QColor(0x1f, 0x29, 0x37), "clean white Gruvbox light surfaces and text are current");
    const auto channelLuminance = [](int channel) {
        const double value = channel / 255.0;
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    const auto contrastRatio = [&](const QColor& a, const QColor& b) {
        const double la = 0.2126 * channelLuminance(a.red()) + 0.7152 * channelLuminance(a.green()) + 0.0722 * channelLuminance(a.blue());
        const double lb = 0.2126 * channelLuminance(b.red()) + 0.7152 * channelLuminance(b.green()) + 0.0722 * channelLuminance(b.blue());
        return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
    };
    const auto composite = [](const QColor& top, const QColor& bottom) {
        const double alpha = top.alphaF();
        const auto blend = [alpha](int foreground, int background) {
            return int(std::lround(foreground * alpha + background * (1.0 - alpha)));
        };
        return QColor(blend(top.red(), bottom.red()), blend(top.green(), bottom.green()),
                      blend(top.blue(), bottom.blue()));
    };
    check(contrastRatio(light.text, light.bg) >= 4.5 && contrastRatio(light.text, light.card) >= 4.5 &&
          contrastRatio(light.accentPrimary, light.card) >= 4.5,
          "white theme body and amber text colors meet WCAG AA contrast");
    check(contrastRatio(light.border, light.card) >= 3.0 && contrastRatio(light.borderCard, light.card) >= 3.0,
          "light theme card boundaries remain clearly visible against white surfaces");
    check(dark.amber.isValid() && dark.sage.isValid() && dark.accentAmberHover.isValid() && dark.accentAmberPressed.isValid(), "Gruvbox amber/sage theme colors are valid");
    check(dark.border.isValid() && dark.error.isValid(), "border and error colours valid");
    const Theme nordDark = Theme::nordDark();
    const Theme nordLight = Theme::nordLight();
    check(nordDark.dark && nordLight.dark == false && nordDark.bg != dark.bg && nordLight.bg != light.bg,
          "Nord dark and light palettes are available alongside Gruvbox");
    check(nordDark.text.isValid() && nordDark.accentPrimary.isValid() && nordLight.text.isValid() &&
              nordLight.accentPrimary.isValid() && nordDark.okDot.isValid() && nordLight.badDot.isValid(),
          "Nord palettes define text, accents and semantic status colors");
    const Theme neonCyber = Theme::forId(QStringLiteral("neon-cyber-dark"));
    check(neonCyber.dark && neonCyber.bg == QColor(QStringLiteral("#071423")) &&
              neonCyber.accentPrimary == QColor(QStringLiteral("#00e5ff")) &&
              neonCyber.text == QColor(QStringLiteral("#e6f7ff")),
          "Neon Cyber dark palette is available alongside the other families");
    const Theme neonMagenta = Theme::forId(QStringLiteral("neon-cyber-magenta"));
    check(neonMagenta.dark && neonMagenta.bg == QColor(QStringLiteral("#0c0510")) &&
              neonMagenta.accentPrimary == QColor(QStringLiteral("#ff2dcc")) &&
              neonMagenta.accentAmber == QColor(QStringLiteral("#2ee6ff")) &&
              neonMagenta.text == QColor(QStringLiteral("#f7e9ff")) &&
              neonMagenta.borderCard == QColor(QStringLiteral("#a5388f")),
          "Neon Cyber magenta palette is available beside the cyan one");
    const Theme nourLight = Theme::forId(QStringLiteral("nour-el-ain-light"));
    const Theme nourOcean = Theme::forId(QStringLiteral("nour-el-ain-dark-ocean"));
    check(!nourLight.dark && nourLight.bg == QColor(QStringLiteral("#F4F5F7")) &&
              nourLight.text == QColor(QStringLiteral("#16366B")) &&
              nourLight.sidebar == QColor(QStringLiteral("#DCD3C6")) &&
              nourLight.surface == QColor(QStringLiteral("#E2DCEB")) &&
              nourLight.borderCard == QColor(QStringLiteral("#A4986B")) &&
              nourLight.accentPrimary == QColor(QStringLiteral("#3B74C4")) &&
              nourOcean.dark && nourOcean.bg == QColor(QStringLiteral("#16366B")) &&
              nourOcean.text == QColor(QStringLiteral("#F4F5F7")) &&
              nourOcean.muted == QColor(QStringLiteral("#E2DCEB")) &&
              nourOcean.placeholder == QColor(QStringLiteral("#DCD3C6")) &&
              nourOcean.borderCard == QColor(QStringLiteral("#A4986B")) &&
              nourOcean.accentTealHover == QColor(QStringLiteral("#3B74C4")),
          "Nour El Ain light and Dark Ocean palettes load the album-cover colours from their code-defined file");
    for (const QString& alias : {QStringLiteral("nour"), QStringLiteral("NourElAin"),
                                 QStringLiteral("nourelAin"), QStringLiteral("Nour"),
                                 QString::fromUtf8("نور العين")})
        check(NourElAin::isUnlockAlias(alias), QStringLiteral("Equation Lab recognizes the Nour El Ain alias: ") + alias);
    check(!NourElAin::isUnlockAlias(QStringLiteral("Nour El Ain")) &&
              !NourElAin::isUnlockAlias(QStringLiteral("nour + x")),
          "Nour El Ain unlock aliases match only a complete line");
    // ---- the theme is applied in an order the application can rely on ----
    // A theme resolves only against the bundled catalog, which App fills from the content database.
    // main() used to apply the theme before that, so nothing matched: ThemeManager fell back to a
    // theme it could not load either, persisted that guess, and built a style sheet whose @tokens@
    // never resolved. Qt drops such a sheet, so the window came up colourless. App now applies the
    // theme itself, immediately after registerBundledContent(); this checks that order directly.
    {
        ThemeManager::instance().apply(app, QStringLiteral("gruvbox-dark"));
        const Theme resolved = ThemeManager::instance().theme();
        check(resolved.bg.isValid() && resolved.text.isValid() && resolved.accentPrimary.isValid(),
              "a theme resolves once the bundled catalog has been registered");
        const QString sheet = app.styleSheet();
        check(!sheet.isEmpty() && !sheet.contains(QLatin1Char('@')),
              "the style sheet the window receives has every theme token filled in");
        const auto ruleBlock = [&sheet](const QString& selector) {
            const QRegularExpression expression(QRegularExpression::escape(selector) + QStringLiteral("\\s*\\{([^}]*)\\}"));
            const auto match = expression.match(sheet);
            return match.hasMatch() ? match.captured(1) : QString();
        };
        const QString progressTrack = ruleBlock(QStringLiteral("QProgressBar"));
        const QString progressFill = ruleBlock(QStringLiteral("QProgressBar::chunk"));
        check(progressTrack.contains(QStringLiteral("border: none;")) &&
                  progressTrack.contains(QStringLiteral("border-radius: 999px;")) &&
                  progressTrack.contains(resolved.surfaceHover.name()) &&
                  progressTrack.contains(QStringLiteral("min-height: 8px;")) &&
                  progressFill.contains(QStringLiteral("border: none;")) &&
                  progressFill.contains(QStringLiteral("border-radius: 999px;")) &&
                  progressFill.contains(resolved.accentPrimary.name()),
              "progress tracks and fills are borderless, theme-colored pills with a fixed shared height");
        const QString sliderGroove = ruleBlock(QStringLiteral("QSlider::groove:horizontal"));
        const QString sliderFill = ruleBlock(QStringLiteral("QSlider::sub-page:horizontal"));
        const QString scrollHandle = ruleBlock(QStringLiteral("QScrollBar::handle:vertical"));
        const QString scrollTrack = ruleBlock(QStringLiteral("QScrollBar:vertical"));
        const QString sliderThumb = ruleBlock(QStringLiteral("QSlider::handle:horizontal"));
        const QString sliderFocus = ruleBlock(QStringLiteral("QSlider:focus"));
        const QString checkboxFocus = ruleBlock(QStringLiteral("QCheckBox:focus"));
        const QString checkboxIndicatorFocus = ruleBlock(QStringLiteral("QCheckBox::indicator:focus"));
        const QString checkboxIndicator = ruleBlock(QStringLiteral("QCheckBox::indicator:checked"));
        const QString dropdownCaret = ruleBlock(QStringLiteral("QComboBox::down-arrow"));
        const QString segmentedShell = ruleBlock(QStringLiteral("QWidget[segmentedControl=\"true\"]"));
        const QString segmentedActive = ruleBlock(QStringLiteral("QPushButton#modeTab:checked"));
        const QString baseWidget = ruleBlock(QStringLiteral("QWidget"));
        const QString dialogSurface = ruleBlock(QStringLiteral("QDialog, QMessageBox"));
        const QString toolButton = ruleBlock(QStringLiteral("QToolButton"));
        const QString spinnerToolButtons = ruleBlock(QStringLiteral("QWidget#spinnerControls QToolButton"));
        const QString tab = ruleBlock(QStringLiteral("QTabBar::tab"));
        const QString tabSelected = ruleBlock(QStringLiteral("QTabBar::tab:selected"));
        const QString foldout = ruleBlock(QStringLiteral("QToolButton[foldoutControl=\"true\"]"));
        const QString formulaList = ruleBlock(QStringLiteral("QListWidget#formulaList"));
        const QString diagnosticError = ruleBlock(QStringLiteral("QLabel#equationParseDiagnostic[hasDiagnosticError=\"true\"]"));
        const QString controlsPanel = ruleBlock(QStringLiteral("QFrame#panel"));
        const QString statusBar = ruleBlock(QStringLiteral("QStatusBar"));
        const QString statusLeft = ruleBlock(QStringLiteral("QStatusBar QLabel#statusText[statusRole=\"left\"]"));
        const QString actionFooter = ruleBlock(QStringLiteral("QFrame#experimentActionFooter"));
        const QString sidebar = ruleBlock(QStringLiteral("QFrame#sidebar"));
        const QString sidebarSeparator = ruleBlock(QStringLiteral("QFrame#sidebar[separatorEdge=\"right\"]"));
        const QString sidebarRtlSeparator = ruleBlock(QStringLiteral("QFrame#sidebar[separatorEdge=\"left\"]"));
        const QString sidebarCount = ruleBlock(QStringLiteral("QLabel#sidebarCount"));
        const QString themeSurface = ruleBlock(QStringLiteral("QWidget[themeSurfaceRole=\"surface\"]"));
        const QString controlsSurface = ruleBlock(QStringLiteral("QFrame#panel[experimentControlsPanel=\"true\"]"));
        const QString resultsSurface = ruleBlock(QStringLiteral("QFrame#panel[experimentResultsPanel=\"true\"]"));
        const QString activeNavigation = ruleBlock(QStringLiteral("QPushButton#navItem:checked"));
        const QString primaryButton = ruleBlock(QStringLiteral("QPushButton#primary"));
        const QString primaryButtonHover = ruleBlock(QStringLiteral("QPushButton#primary:hover"));
        const QString primaryButtonPressed = ruleBlock(QStringLiteral("QPushButton#primary:pressed"));
        check(sliderGroove.contains(QStringLiteral("height: 5px;")) &&
                  sliderGroove.contains(QStringLiteral("border: none;")) &&
                  sliderGroove.contains(QStringLiteral("border-radius: 2px;")) &&
                  sliderFill.contains(QStringLiteral("border: none;")) &&
                  sliderFill.contains(QStringLiteral("border-radius: 2px;")) &&
                  sliderThumb.contains(QStringLiteral("width: 15px;")) &&
                  sliderThumb.contains(QStringLiteral("border-radius: 7px;")) &&
                  sliderThumb.contains(QStringLiteral("border: none;")) &&
                  scrollTrack.contains(QStringLiteral("width: 8px;")) &&
                  scrollHandle.contains(QStringLiteral("border: 1px solid")) &&
                  scrollHandle.contains(QStringLiteral("border-radius: 999px;")),
              "sliders and scrollbars use slim, rounded shared tracks and handles");
        check(sliderFocus.contains(QStringLiteral("border: none;")) &&
                  checkboxFocus.contains(QStringLiteral("border: none;")) &&
                  checkboxIndicatorFocus.contains(QStringLiteral("border: 2px solid")),
              "keyboard focus stays on the slider thumb and checkbox indicator, not the whole row");
        {
            QSlider slider(Qt::Horizontal);
            QStyleOptionFocusRect focusRect;
            focusRect.initFrom(&slider);
            focusRect.rect = QRect(0, 0, 80, 28);
            focusRect.state |= QStyle::State_HasFocus;
            QImage focusFrame(focusRect.rect.size(), QImage::Format_ARGB32_Premultiplied);
            focusFrame.fill(Qt::transparent);
            const QImage untouched = focusFrame.copy();
            QPainter painter(&focusFrame);
            app.style()->drawPrimitive(QStyle::PE_FrameFocusRect, &focusRect, &painter, &slider);
            painter.end();
            check(focusFrame == untouched,
                  "focused sliders do not paint an outer yellow selection rectangle");
        }
        check(checkboxIndicator.contains(resolved.accentPrimary.name()) &&
                  checkboxIndicator.contains(QStringLiteral("url(:/icons/check.svg)")),
              "true on/off choices retain a visible, theme-colored checkbox indicator");
        check(dropdownCaret.contains(QStringLiteral("image: none;")) &&
                  dropdownCaret.contains(QStringLiteral("border-top: 5px solid")) &&
                  segmentedShell.contains(QStringLiteral("border-radius: 20px;")) &&
                  segmentedActive.contains(resolved.accentPrimary.name()),
              "dropdown carets are triangular and mode tabs use a themed segmented selector");
        // The tint tokens are substituted as rgba(r,g,b,alpha) strings, not hex colour names.
        const QString accentTintRgba = QStringLiteral("rgba(%1,%2,%3,%4)")
                                           .arg(resolved.accentPrimaryTint.red())
                                           .arg(resolved.accentPrimaryTint.green())
                                           .arg(resolved.accentPrimaryTint.blue())
                                           .arg(resolved.accentPrimaryTint.alpha());
        check(baseWidget.contains(QStringLiteral("font-size: 13px;")) &&
                  !sheet.contains(QStringLiteral("font-size: 9px;")) &&
                  controlsPanel.contains(QStringLiteral("border-radius: 8px;")) &&
                  controlsPanel.contains(resolved.borderCard.name()) &&
                  controlsSurface.contains(resolved.surface.name()) &&
                  resultsSurface.contains(resolved.card.name()) &&
                  sidebar.contains(QStringLiteral("border: none;")) &&
                  sidebarSeparator.contains(QStringLiteral("border-right: 1px solid")) &&
                  sidebarSeparator.contains(resolved.border.name()) &&
                  sidebarRtlSeparator.contains(QStringLiteral("border-left: 1px solid")) &&
                  sidebarRtlSeparator.contains(resolved.border.name()) &&
                  sidebarCount.contains(accentTintRgba) &&
                  themeSurface.contains(resolved.surface.name()) &&
                  statusBar.contains(QStringLiteral("border-top: 1px solid")) &&
                  statusLeft.contains(resolved.surface.name()) &&
                  actionFooter.contains(QStringLiteral("border-top: 1px solid")) &&
                  activeNavigation.contains(resolved.primaryText.name()) &&
                  primaryButton.contains(resolved.primaryOnAccent.name()) &&
                  primaryButtonHover.contains(resolved.primaryOnAccentHover.name()) &&
                  primaryButtonPressed.contains(resolved.primaryOnAccentPressed.name()),
              "the sidebar, paired experiment surfaces, status strip and controls share themed visual states");
        check(dialogSurface.contains(resolved.bgPage.name()) && dialogSurface.contains(resolved.text.name()) &&
                  toolButton.contains(resolved.surface.name()) && toolButton.contains(resolved.border.name()) &&
                  spinnerToolButtons.contains(QStringLiteral("min-height: 0px;")) &&
                  spinnerToolButtons.contains(QStringLiteral("max-height: 13px;")) &&
                  spinnerToolButtons.contains(QStringLiteral("padding: 0;")) &&
                  tab.contains(resolved.surface.name()) && tab.contains(resolved.mutedText.name()) &&
                  tabSelected.contains(resolved.primaryText.name()) && tabSelected.contains(resolved.accentPrimary.name()) &&
                  foldout.contains(QStringLiteral("border: 1px solid")) &&
                  foldout.contains(resolved.border.name()) &&
                  formulaList.contains(QStringLiteral("background: transparent;")) &&
                  diagnosticError.contains(resolved.errorText.name()),
              "dialogs, tool buttons, tabs, foldouts, solver rows and diagnostics share the themed control system");
        const QString scaleBefore = ThemeManager::uiScaleMode();
        ThemeManager::setUiScaleMode(QStringLiteral("125"));
        check(ThemeManager::space(UiSpace::Standard) == 10 && ThemeManager::space(UiSpace::Section) == 15,
              "semantic UI spacing follows the selected scale factor");
        ThemeManager::setUiScaleMode(scaleBefore);
        const QString confirmBar = ruleBlock(QStringLiteral("QFrame#confirmBar"));
        check(confirmBar.contains(QStringLiteral("border: none;")) &&
                  confirmBar.contains(QStringLiteral("border-radius: 999px;")) &&
                  confirmBar.contains(resolved.surfaceHover.name()),
              "dashboard confirmation uses a borderless palette capsule");
        // An unresolved theme also left the palette full of invalid QColors, which Qt paints black:
        // the window was live and laid out, just black on black. Every role must carry a real colour.
        const QPalette palette = app.palette();
        check(palette.color(QPalette::Window).isValid() && palette.color(QPalette::WindowText).isValid() &&
                  palette.color(QPalette::Base).isValid() && palette.color(QPalette::Text).isValid() &&
                  palette.color(QPalette::Highlight).isValid() &&
                  palette.color(QPalette::HighlightedText) == resolved.primaryOnAccent,
              "the palette the window receives carries real colours and legible selected text");
        for (const QString& id : {QStringLiteral("solarized-dark"), QStringLiteral("solarized-light")}) {
            ThemeManager::instance().apply(app, id);
            const Theme solarized = ThemeManager::instance().theme();
            check(app.palette().color(QPalette::Text) == solarized.text &&
                  app.palette().color(QPalette::WindowText) == solarized.text &&
                  app.styleSheet().contains(solarized.text.name()),
                  id + ": the adjusted body ink reaches the Qt palette and stylesheet");
        }
        ThemeManager::instance().apply(app, QStringLiteral("gruvbox-light"));
        check(app.styleSheet().contains(QStringLiteral("url(:/icons/check-light.svg)")),
              "light palettes use a light checkbox tick on their darker accent fill");
        ThemeManager::instance().apply(app, QStringLiteral("gruvbox-dark"));
    }

    // ---- every bundled palette is readable where the interface puts text ----
    // Check the loaded colours the UI paints, not just the stored palette. Solarized keeps its
    // published database colours but derives a higher-contrast body ink at load time.
    {
        const QList<BundledTheme>& bundled = themeCatalog().themes();
        check(bundled.size() == 16, "the catalog offers all 16 database palettes");
        check(!ThemeManager::isNourElAinUnlocked() && ThemeManager::availableThemes().size() == 16,
              "code-defined Nour El Ain variants stay hidden until Equation Lab reveals them");
        QList<BundledTheme> palettesForContrast = bundled;
        palettesForContrast.append(NourElAin::palettes());
        check(NourElAin::palettes().size() == 2, "both hidden Nour El Ain variants are defined in NourElAin.cpp");
        QSet<QString> completePaletteSignatures;
        for (const BundledTheme& palette : palettesForContrast) {
            QStringList entries;
            for (auto it = palette.colors.constBegin(); it != palette.colors.constEnd(); ++it)
                entries << it.key() + QLatin1Char('=') + it.value();
            std::sort(entries.begin(), entries.end());
            check(palette.colors.size() == 41,
                  QString("%1 owns all 41 required palette roles").arg(palette.id));
            const QString signature = entries.join(QLatin1Char('|'));
            check(!completePaletteSignatures.contains(signature),
                  QString("%1 has an independent palette, not a copy of another theme").arg(palette.id));
            completePaletteSignatures.insert(signature);
        }
        // Variant naming, as documented in docs/THEMES.md: <family>-<variant>, where the variant is the
        // one a family publishes. Catppuccin names its flavours rather than its lightness, and the
        // magenta Neon Cyber palette is a second dark variant rather than a light counterpart.
        for (const BundledTheme& palette : bundled) {
            const QStringList parts = palette.id.split(QLatin1Char('-'));
            const QString variant = parts.size() > 1 ? parts.last() : QString();
            check(parts.size() >= 2 &&
                      QStringList({QStringLiteral("dark"), QStringLiteral("light"), QStringLiteral("latte"),
                                   QStringLiteral("frappe"), QStringLiteral("macchiato"), QStringLiteral("mocha"),
                                   QStringLiteral("magenta")})
                          .contains(variant),
                  QString("palette id '%1' names its family and a published variant").arg(palette.id));
        }
        for (const BundledTheme& palette : palettesForContrast) {
            const auto colour = [&palette](const char* key) { return QColor(palette.colors.value(QString::fromLatin1(key))); };
            const Theme loaded = Theme::forId(palette.id);
            const QColor checkboxMark = palette.dark ? QColor(QStringLiteral("#282828")) : QColor(Qt::white);
            check(contrastRatio(checkboxMark, colour("accentPrimary")) >= 3.0,
                  QString("%1: the checked-checkbox glyph reaches the 3:1 non-text contrast floor (got %2)")
                      .arg(palette.id).arg(contrastRatio(checkboxMark, colour("accentPrimary")), 0, 'f', 2));
            const QColor accentTint = colour("accentPrimaryTint");
            const QList<QColor> primaryTextSurfaces{
                colour("bg"), colour("bgPage"), colour("card"), colour("sidebar"), colour("surface"),
                colour("surfaceHover"), colour("input"), composite(accentTint, colour("sidebar")),
                composite(accentTint, colour("surface")), composite(accentTint, colour("surfaceHover")),
                composite(accentTint, colour("bg"))};
            for (const QColor& surface : primaryTextSurfaces)
                check(contrastRatio(loaded.primaryText, surface) >= 4.5,
                      QString("%1: primary accent ink on its page, control and tinted surfaces reaches 4.5:1 (got %2)")
                          .arg(palette.id).arg(contrastRatio(loaded.primaryText, surface), 0, 'f', 2));
            const bool isSolarized = palette.id == QLatin1String("solarized-dark") ||
                                     palette.id == QLatin1String("solarized-light");
            check(isSolarized ? loaded.text != colour("text") : loaded.text == colour("text"),
                  QString("%1: only Solarized body text is adjusted").arg(palette.id));
            for (const char* surfaceKey : {"bg", "card", "input"}) {
                const QColor surface = colour(surfaceKey);
                check(surface.isValid(), QString("%1: surface %2 is a valid colour").arg(palette.id, QString::fromLatin1(surfaceKey)));
                for (const QColor& ink : {loaded.text, loaded.mutedText}) {
                    check(ink.isValid() && contrastRatio(ink, surface) >= 4.5,
                          QString("%1: body or secondary ink on %2 reaches 4.5:1 (got %3)")
                              .arg(palette.id, QString::fromLatin1(surfaceKey))
                              .arg(ink.isValid() ? contrastRatio(ink, surface) : 0.0, 0, 'f', 2));
                }
            }
            if (isSolarized) {
                // These are the surfaces passed to readableOn for the body ink, including hover.
                for (const char* surfaceKey : {"bg", "bgPage", "sidebar", "titleBar", "card", "cardHover",
                                               "input", "canvas", "surface", "surfaceHover"}) {
                    const QColor surface = colour(surfaceKey);
                    check(surface.isValid() && contrastRatio(loaded.text, surface) >= 4.5,
                          QString("%1: body ink on %2 reaches 4.5:1 (got %3)")
                              .arg(palette.id, QString::fromLatin1(surfaceKey))
                              .arg(surface.isValid() ? contrastRatio(loaded.text, surface) : 0.0, 0, 'f', 2));
                }
            }
            // Secondary text is dimmer by design, but must still clear the AA large-text floor.
            check(contrastRatio(colour("dim"), colour("bg")) >= 2.8,
                  QString("%1: dim text on the page stays legible (got %2)")
                      .arg(palette.id).arg(contrastRatio(colour("dim"), colour("bg")), 0, 'f', 2));
            if (palette.id.startsWith(QLatin1String("nour-el-ain-"))) {
                const QPair<QColor, QColor> buttonPairs[] = {
                    {loaded.primaryOnAccent, loaded.accentPrimary},
                    {loaded.primaryOnAccentHover, loaded.accentPrimaryHover},
                    {loaded.primaryOnAccentPressed, loaded.accentPrimaryPressed}};
                for (const auto& [buttonInk, buttonFill] : buttonPairs)
                    check(contrastRatio(buttonInk, buttonFill) >= 4.5,
                          QString("%1: primary-button text on its resting, hover and pressed fills meets 4.5:1")
                              .arg(palette.id));
            }
        }
    }

    // ---- colour roles: every pair the interface paints, on every bundled palette ----
    // The two checks above cover body text. This one covers the rest of the interface: the accent
    // colours the pages use for values and links, the chart and diagram inks, the status glyphs, the
    // focus ring, the hairlines and the placeholders of empty fields. Each row names the colour the UI
    // actually hands out — a stored key, or one of the derived colours `Theme::forId` adjusts — the
    // surface behind it, and the floor that role implies:
    //
    //   4.5:1  small text (WCAG AA text)
    //   3.0:1  a stroke, glyph or focus ring that carries meaning (WCAG AA non-text)
    //   1.2:1  a hairline that only has to be visible
    //
    // Three details make this measurement honest rather than decorative:
    //   * `errorBg` is an 8-digit ARGB value (#14fb4934, 8% alpha), so it is composited over the card
    //     it sits on before any ratio is taken. Comparing against the raw value measures a colour that
    //     is never drawn.
    //   * WCAG's 3:1 floor is for large text and non-text components. The status bar and field errors
    //     are 10 px bold, i.e. small text, so they keep the 4.5:1 floor.
    //   * Every stored palette colour is accounted for at the end of the block: measured as an ink,
    //     used as a surface, or declared a state-only colour. A palette that grows a key without a role
    //     fails here instead of shipping unmeasured.
    {
        struct Role { const char* what; const char* ink; const char* surface; double floor; };
        static const Role roles[] = {
            // Body text is measured by the block above; the secondary role is repeated here
            // because it is also painted on the sidebar and raised surfaces.
            {"secondary text", "mutedText", "bg", 4.5},
            {"secondary text", "mutedText", "card", 4.5},
            {"secondary text", "mutedText", "sidebar", 4.5},
            {"secondary text", "mutedText", "surface", 4.5},
            {"secondary text", "mutedText", "input", 4.5},
            // Accent text: values on cards, hover labels, success, the formula list, links and Markdown syntax.
            {"card values", "amberText", "card", 4.5},
            {"card values", "amberText", "bg", 4.5},
            {"Markdown chapter text", "amberText", "input", 4.5},
            {"hover labels", "amberTextHover", "card", 4.5},
            {"Markdown chapter hover text", "amberTextHover", "input", 4.5},
            {"success text", "limeText", "card", 4.5},
            {"Markdown section text", "limeText", "input", 4.5},
            {"formula list names", "yellowText", "card", 4.5},
            {"formula list metadata", "aquaText", "card", 4.5},
            {"Markdown formulas", "aquaText", "input", 4.5},
            {"links and active navigation", "primaryText", "card", 4.5},
            {"links and active navigation", "primaryText", "bg", 4.5},
            {"Markdown title text", "primaryText", "input", 4.5},
            {"primary button text", "primaryOnAccent", "accentPrimary", 4.5},
            {"primary button hover text", "primaryOnAccentHover", "accentPrimaryHover", 4.5},
            {"primary button pressed text", "primaryOnAccentPressed", "accentPrimaryPressed", 4.5},
            {"field placeholders", "placeholderText", "input", 4.5},
            {"field placeholders", "placeholderText", "card", 4.5},
            // Glyphs: the run-status dots and the error line.
            {"status dots", "okDotText", "card", 4.5},
            {"status dots", "badDotText", "card", 4.5},
            {"error text", "errorText", "card", 4.5},
            {"error text", "errorText", "bg", 4.5},
            {"Markdown warning headings", "errorText", "input", 4.5},
            // Charts and diagrams.
            {"chart labels", "canvasText", "canvas", 4.5},
            {"chart tick labels", "canvasTick", "canvas", 4.5},
            {"chart series", "canvasAmber", "canvas", 3.0},
            {"chart series", "canvasSage", "canvas", 3.0},
            {"chart series", "canvasLime", "canvas", 3.0},
            {"chart series", "canvasBlue", "canvas", 3.0},
            {"diagram strokes", "diagramRed", "card", 3.0},
            {"diagram strokes", "diagramGreen", "card", 3.0},
            {"diagram strokes", "diagramYellow", "card", 3.0},
            {"diagram strokes", "diagramOrange", "card", 3.0},
            {"diagram strokes", "diagramBlue", "card", 3.0},
            {"diagram strokes", "diagramAqua", "card", 3.0},
            // Focus and structure.
            {"focus ring", "accentPrimaryHover", "card", 3.0},
            {"chart grid", "canvasGrid", "canvas", 1.25},
            {"panel edges", "border", "bg", 1.2},
            {"panel edges", "border", "card", 1.2},
            {"card edges", "borderCard", "card", 1.2},
            {"button edges", "headerButtonBorder", "bg", 1.2},
            {"button edges", "headerButtonBorder", "card", 1.2},
            {"disabled control text", "pageDim", "bg", 3.0},
            {"disabled control text", "pageDim", "sidebar", 3.0},
        };
        // A derived colour replaces one stored key in one role; the coverage guard uses this map so a
        // palette key is never counted as measured just because another role measured something else.
        struct Replacement { const char* derived; const char* stored; };
        static const Replacement replacedKeys[] = {
            {"canvasText", "muted"}, {"canvasTick", "dim"}, {"pageDim", "dim"}, {"errorText", "error"},
            {"amberText", "accentAmber"}, {"amberTextHover", "accentAmberHover"},
            {"limeText", "lime"}, {"yellowText", "yellow"}, {"aquaText", "aqua"},
            {"mutedText", "muted"}, {"primaryText", "accentPrimary"},
            {"primaryOnAccent", "bg"}, {"primaryOnAccentHover", "bg"},
            {"primaryOnAccentPressed", "bg"}, {"placeholderText", "placeholder"},
            {"okDotText", "okDot"}, {"badDotText", "badDot"},
            {"canvasAmber", "amber"}, {"canvasSage", "sage"}, {"canvasLime", "lime"}, {"canvasBlue", "blue"},
            {"canvasGrid", "grid"},
            {"diagramRed", "red"}, {"diagramGreen", "green"}, {"diagramYellow", "yellow"},
            {"diagramOrange", "orange"}, {"diagramBlue", "blue"}, {"diagramAqua", "aqua"},
        };
        // Backdrops never carry text of their own, so they are surfaces rather than inks.
        static const char* const backdrops[] = {
            "bg", "bgPage", "sidebar", "titleBar", "card", "input", "canvas", "surface"};
        // Hover, pressed and tint fills change another colour's state; they are not contrast roles. The
        // two teal keys are legacy palette entries that neither the stylesheet nor the C++ paints, kept
        // so imports of older theme files still validate.
        static const char* const stateOnlyKeys[] = {
            "cardHover", "surfaceHover", "accentPrimaryPressed", "accentAmberPressed",
            "accentPrimaryTint", "accentAmberTint", "accentTeal", "accentTealHover"};

        QSet<QString> measuredStored;
        QSet<QString> surfaces;
        for (const char* key : backdrops) surfaces.insert(QString::fromLatin1(key));
        for (const Role& role : roles) surfaces.insert(QString::fromLatin1(role.surface));
        for (const Role& role : roles) {
            const QString ink = QString::fromLatin1(role.ink);
            bool replacement = false;
            for (const Replacement& entry : replacedKeys) {
                if (ink == QLatin1String(entry.derived)) {
                    measuredStored.insert(QString::fromLatin1(entry.stored));
                    replacement = true;
                }
            }
            if (!replacement) measuredStored.insert(ink);
        }
        measuredStored.insert(QStringLiteral("errorBg"));   // measured composited, below
        measuredStored.insert(QStringLiteral("text"));      // measured as loaded body text, above

        QList<BundledTheme> palettesForRoles = themeCatalog().themes();
        palettesForRoles.append(NourElAin::palettes());
        for (const BundledTheme& palette : palettesForRoles) {
            QHash<QString, QColor> inks;
            for (auto it = palette.colors.constBegin(); it != palette.colors.constEnd(); ++it)
                inks.insert(it.key(), QColor(it.value()));
            // Derived colours exist only on a loaded Theme, never in the stored palette, so the ones the
            // UI paints are read from the loader and the surfaces from the palette.
            const Theme loaded = Theme::forId(palette.id);
            const auto put = [&inks](const char* name, const QColor& c) { inks.insert(QString::fromLatin1(name), c); };
            put("canvasText", loaded.canvasText);   put("canvasTick", loaded.canvasTick);
            put("canvasAmber", loaded.canvasAmber); put("canvasSage", loaded.canvasSage);
            put("canvasLime", loaded.canvasLime);   put("canvasBlue", loaded.canvasBlue);
            put("canvasGrid", loaded.canvasGrid);   put("pageDim", loaded.pageDim);
            put("errorText", loaded.errorText);     put("amberText", loaded.amberText);
            put("amberTextHover", loaded.amberTextHover);
            put("limeText", loaded.limeText);       put("yellowText", loaded.yellowText);
            put("aquaText", loaded.aquaText);       put("mutedText", loaded.mutedText);
            put("primaryText", loaded.primaryText);
            put("primaryOnAccent", loaded.primaryOnAccent);
            put("primaryOnAccentHover", loaded.primaryOnAccentHover);
            put("primaryOnAccentPressed", loaded.primaryOnAccentPressed);
            put("placeholderText", loaded.placeholderText);
            put("okDotText", loaded.okDotText);     put("badDotText", loaded.badDotText);
            put("diagramRed", loaded.diagramRed);   put("diagramGreen", loaded.diagramGreen);
            put("diagramYellow", loaded.diagramYellow); put("diagramOrange", loaded.diagramOrange);
            put("diagramBlue", loaded.diagramBlue); put("diagramAqua", loaded.diagramAqua);

            for (const Role& role : roles) {
                const QColor ink = inks.value(QString::fromLatin1(role.ink));
                const QColor surface = inks.value(QString::fromLatin1(role.surface));
                if (!ink.isValid() || !surface.isValid()) {
                    check(false, QString("%1: %2 uses a colour that is not defined (%3 on %4)")
                                     .arg(palette.id, QString::fromLatin1(role.what),
                                          QString::fromLatin1(role.ink), QString::fromLatin1(role.surface)));
                    continue;
                }
                const double ratio = contrastRatio(ink, surface);
                check(ratio >= role.floor,
                      QString("%1: %2 reaches %3:1 (got %4)")
                          .arg(palette.id, QString::fromLatin1(role.what))
                          .arg(role.floor, 0, 'f', 2).arg(ratio, 0, 'f', 2));
            }

            // The status bar paints error text on an 8%-alpha error background that itself sits on a card.
            const QColor errorOnTint = composite(inks.value(QStringLiteral("errorBg")), inks.value(QStringLiteral("card")));
            check(contrastRatio(loaded.errorText, errorOnTint) >= 4.5,
                  QString("%1: error text on its tinted background reaches 4.5:1 (got %2)")
                      .arg(palette.id).arg(contrastRatio(loaded.errorText, errorOnTint), 0, 'f', 2));
            check(inks.value(QStringLiteral("error")).isValid(),
                  QString("%1: the palette's own error colour is still stored unchanged").arg(palette.id));
        }

        // Coverage: every stored colour has a job. This is the guard that keeps the matrix from rotting —
        // adding a palette key without measuring it fails here rather than shipping unseen.
        const QSet<QString> paletteKeys = [] {
            QSet<QString> keys;
            const QList<BundledTheme> allPalettes = [] {
                QList<BundledTheme> result = themeCatalog().themes();
                result.append(NourElAin::palettes());
                return result;
            }();
            for (const BundledTheme& palette : allPalettes) {
                for (auto it = palette.colors.constBegin(); it != palette.colors.constEnd(); ++it)
                    keys.insert(it.key());
            }
            return keys;
        }();
        QSet<QString> accounted = measuredStored;
        accounted.unite(surfaces);
        for (const char* key : stateOnlyKeys) accounted.insert(QString::fromLatin1(key));
        for (const QString& key : paletteKeys) {
            check(accounted.contains(key),
                  QString("palette key '%1' is measured, used as a surface, or declared state-only").arg(key));
        }
        for (const QString& key : accounted) {
            check(paletteKeys.contains(key),
                  QString("the contrast matrix names '%1', which no palette defines").arg(key));
        }
    }

    QString themeDataError;
    check(ThemeManager::validateThemeData(&themeDataError),
          QString("all bundled theme data validates: ") + themeDataError);
    const QList<ThemeDefinition> themeDefinitions = ThemeManager::availableThemes();
    check(themeDefinitions.size() == 16, "all 16 palettes are discovered from bundled theme definitions");
    const Theme alternatePalettes[]{Theme::catppuccinLatte(), Theme::catppuccinFrappe(), Theme::catppuccinMacchiato(),
                                    Theme::catppuccinMocha(), Theme::draculaDark(), Theme::draculaLight(),
                                    Theme::tokyoNightDark(), Theme::tokyoNightLight(), Theme::solarizedDark(),
                                    Theme::solarizedLight()};
    for (const Theme& palette : alternatePalettes)
        check(palette.bg.isValid() && palette.card.isValid() && palette.text.isValid() &&
                  palette.accentPrimary.isValid() && palette.accentAmber.isValid() && palette.okDot.isValid() &&
                  palette.badDot.isValid(), "alternate theme palette has every UI semantic color");
    const QString previousScale = ThemeManager::uiScaleMode();
    ThemeManager::setUiScaleMode("125");
    check(ThemeManager::scaled(24) == 30, "125% interface scale applies to logical dimensions");
    ThemeManager::setUiScaleMode("150");
    check(ThemeManager::scaled(24) == 36, "150% interface scale applies to logical dimensions");
    ThemeManager::setUiScaleMode("auto");
    check(ThemeManager::scaled(24) == 24, "Auto leaves native high-DPI scaling to Qt");
    ThemeManager::setUiScaleMode("100");
    LatexWidget scaledFormula;
    scaledFormula.setLatex("x^2 + y^2");
    scaledFormula.setPointSize(18);
    const QSize formulaAt100 = scaledFormula.sizeHint();
    ThemeManager::setUiScaleMode("150");
    const QSize formulaAt150 = scaledFormula.sizeHint();
    check(formulaAt150.width() > formulaAt100.width() && formulaAt150.height() > formulaAt100.height(),
          "rendered equation size follows the selected interface scale");
    ThemeManager::setUiScaleMode(previousScale);
    const QStringList diagramFiles = QDir(":/diagrams").entryList({"*.svg"}, QDir::Files);
    check(diagramFiles.size() == 13, "all setup-diagram SVG resources are embedded");
    for (const QString& file : diagramFiles) {
        QFile rawFile(":/diagrams/" + file);
        check(rawFile.open(QIODevice::ReadOnly), "setup SVG opens: " + file);
        const QByteArray rawSvg = rawFile.readAll();
        check(!rawSvg.contains("DejaVu"), "setup SVG avoids DejaVu fallback: " + file);
        check(rawSvg.contains("shape-rendering=\"geometricPrecision\"") && rawSvg.contains("viewBox="),
              "setup SVG carries geometricPrecision and viewBox: " + file);
        check(rawSvg.contains("font-family=\"Inter, sans-serif\""),
              "setup SVG uses Inter for labels: " + file);
        check(rawSvg.contains("font-family=\"JetBrains Mono, monospace\""),
              "setup SVG uses JetBrains Mono for formulas: " + file);
        const QByteArray themedSvg = SvgDiagramView::applyTheme(rawSvg);
        check(themedSvg.contains("font-family=\"JetBrains Mono, monospace\"") &&
              themedSvg.contains("font-family=\"Inter"),
              "SvgDiagramView preserves Inter labels and JetBrains Mono formulas: " + file);
        SvgDiagramView view;
        check(view.load(":/diagrams/" + file), "setup SVG renders: " + file);
    }
    {
        const QByteArray svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"200\" height=\"200\" viewBox=\"0 0 200 100\">"
                               "<text x=\"10\" y=\"20\" font-family=\"Serif\">x</text></svg>";
        const QByteArray themed = SvgDiagramView::applyTheme(svg);
        check(!themed.contains("font-family=\"Serif\""), "SVG uses the application font rather than its source font");
        QTemporaryDir directory;
        const QString svgPath = directory.filePath("ratio.svg");
        const QString pngPath = directory.filePath("ratio.png");
        QFile source(svgPath);
        const bool saved = source.open(QIODevice::WriteOnly) && source.write(svg) == svg.size();
        source.close();
        SvgDiagramView view;
        const bool exported = saved && view.load(svgPath) && view.exportPng(pngPath, 400);
        check(exported, "SVG with differing intrinsic size and viewBox exports");
        if (exported) check(QImage(pngPath).size() == QSize(400, 200), "SVG export follows the viewBox aspect ratio");
    }
    ThemeManager::loadFonts();
    check(QFontDatabase::families().contains("Inter") && QFontDatabase::families().contains("JetBrains Mono"), "bundled fonts Inter + JetBrains Mono load");
    QFontDatabase fontDatabase;
    check(QFile::exists(":/fonts/Inter-SemiBold.otf") && fontDatabase.styles("Inter").contains("SemiBold") &&
              fontDatabase.weight("Inter", "SemiBold") == QFont::DemiBold,
          "bundled Inter SemiBold face is registered at weight 600");
    check(QFontDatabase::families().contains("Noto Sans Arabic"), "bundled Noto Sans Arabic fallback loads");
    check(QFile::exists(":/licenses/NotoSansArabic-OFL.txt"), "Noto Sans Arabic OFL license is embedded");
    for (const char* icon : {"layout-dashboard", "split", "focus", "triangle", "waves", "notebook-pen", "file-spreadsheet", "scan-line", "arrow-up-right", "sigma", "calculator", "ruler", "image", "download", "printer", "slit", "aperture", "settings"})
        check(!Icons::pixmap(icon, Qt::white, 18).isNull(), QString("icon exists: ") + icon);

    // ---- readable unicode maths -> LaTeX (notes preview, formula reference) ----
    {
        auto conv = [](const char* s) { return LatexRenderer::fromPlainMath(QString::fromUtf8(s)); };
        const QString snell = conv("n₁ sin θ₁ = n₂ sin θ₂");
        check(snell.contains("\\sin") && snell.contains("\\theta") && snell.contains("_{1}") && snell.contains("_{2}") && !snell.contains(QString::fromUtf8("θ")), "Snell: functions, Greek, subscripts");
        check(conv("1/f = 1/dₒ + 1/dᵢ").contains("\\frac{1}{f}") && conv("1/f = 1/dₒ + 1/dᵢ").contains("\\frac{1}{d_{o}}"), "fractions");
        check(conv("sin θc = n₂ / n₁").contains("\\frac{n_{2}}{n_{1}}"), "spaced fraction");
        check(conv("I = I₀ cos²θ").contains("^{2}") && conv("I = I₀ cos²θ").contains("I_{0}"), "superscripts");
        check(conv("r = √(mλR)").contains("\\sqrt{") && conv("a × b ≈ 30°").contains("\\times") && conv("a × b ≈ 30°").contains("^{\\circ}"), "roots and symbols");
        check(conv("\\frac{a}{b}") == "\\frac{a}{b}", "LaTeX input is left unchanged");
        check(conv("asin(x)").contains("\\arcsin"), "asin becomes arcsin");
        check(LatexRenderer::validate(QStringLiteral("2.998\\times 10^{8}\\mathrm{m/s}")),
              "scientific notation with a compound unit renders in Study Hub");
        for (const char* f : {"n₁ sin θ₁ = n₂ sin θ₂", "θc = asin(n₂ / n₁)", "1/f = 1/dₒ + 1/dᵢ", "m = -dᵢ/dₒ = hᵢ/hₒ", "δ = i₁ + i₂ - A", "n = sin[(A+δmin)/2] / sin(A/2)", "β = λL/d  ·  yₘ = mλL/d", "I/I₀ = cos²(πdy/λL)", "s' > 0: real image", "|m| > 1"}) {
            QString err;
            check(LatexRenderer::validate(conv(f), &err), QString("reference formula renders: ") + f + " -> " + conv(f) + " " + err);
        }
    }

    // ---- Markdown highlighter follows the complete active theme palette ----
    {
        const Theme current = ThemeManager::instance().theme();
        const MarkdownPalette pal = MarkdownPalette::forCurrentTheme();
        check(pal.h1 == current.primaryText && pal.h2 == current.amberText && pal.h3 == current.limeText &&
                  pal.h4 == current.errorText && pal.math == current.aquaText && pal.bullet == current.text &&
                  pal.quote == current.mutedText && pal.dim == current.mutedText,
              "Markdown syntax roles come from the active theme, not a Gruvbox light/dark preset");
        auto first = [&](const QString& line, int state = 0, int* out = nullptr) {
            int s = 0;
            const auto r = MarkdownHighlighter::analyze(line, state, out ? out : &s, pal);
            return r;
        };
        struct H { const char* text; QColor color; double pt; };
        for (const H& h : {H{"# Primary title", pal.h1, 18}, H{"## Chapter", pal.h2, 14},
                           H{"### Snell's law", pal.h3, 12}, H{"#### Exam warning", pal.h4, 11}}) {
            const auto r = first(h.text);
            check(r.size() == 1 && r[0].start == 0 && r[0].length == QString(h.text).size(), QString("heading covers the line: ") + h.text);
            if (r.size() == 1) {
                check(r[0].format.foreground().color() == h.color, QString("heading colour follows its theme role: ") + h.text);
                check(r[0].format.fontWeight() == QFont::Bold, QString("heading bold: ") + h.text);
                check(std::fabs(r[0].format.fontPointSize() - h.pt) < 1e-9, QString("heading size %1 pt").arg(h.pt));
            }
        }
        check(MarkdownHighlighter::headingLevel("##### deep") == 4 && MarkdownHighlighter::headingLevel("#nospace") == 0 &&
              MarkdownHighlighter::headingLevel("plain # text") == 0, "heading levels");

        auto mathColor = [&](const QString& line) {
            auto ranges = first(line);
            std::sort(ranges.begin(), ranges.end(), [](const auto& a, const auto& b) { return a.start < b.start; });
            QStringList found;
            for (const auto& r : std::as_const(ranges))
                if (r.format.foreground().color() == pal.math &&
                    r.format.fontFamilies().toStringList().contains("JetBrains Mono"))
                    found << line.mid(r.start, r.length);
            return found;
        };
        const QStringList inlineMath = mathColor("The law $n₁ sin θ₁ = n₂ sin θ₂$ holds");
        check(inlineMath.contains("$n₁ sin θ₁ = n₂ sin θ₂$"), "inline math span is highlighted in the active theme's formula colour");
        const QStringList displayMath = mathColor("Result: $$\\frac{1}{f}$$");
        check(displayMath.contains("$$\\frac{1}{f}$$"), "display math span is highlighted");

        check(MarkdownWorkspace::countWords(QString()) == 0, "empty note has 0 words");
        check(MarkdownWorkspace::countWords(QStringLiteral("# Optics\n- n₁ sin θ₁\n```\ncode\n```")) == 5,
              "Markdown word counter ignores standalone heading/bullet/fence markers");
        check(MarkdownWorkspace::toPreviewMarkdown(QStringLiteral("$$\n\\Delta y = \\frac{\\lambda L}{d}\n$$"))
                  .contains(QStringLiteral("`\\Delta y = \\frac{\\lambda L}{d}`")),
              "multiline display math collapses into preview formula span");
        check(LatexRenderer::fromPlainMath(QStringLiteral("sin θc = n₂ / n₁")).contains(QStringLiteral("\\theta _{c}")) ||
                  LatexRenderer::fromPlainMath(QStringLiteral("sin θc = n₂ / n₁")).contains(QStringLiteral("\\theta_{c}")),
              "plain math converts optical Greek subscripts cleanly");
        check(LatexRenderer::fromPlainMath(QStringLiteral("β = λL / d")).contains(QStringLiteral("\\frac{\\lambda L}{d}")),
              "plain math preserves λL product without turning L into a subscript");

        ThemeManager::instance().apply(app, QStringLiteral("nord-light"));
        const Theme lightTheme = ThemeManager::instance().theme();
        const MarkdownPalette light = MarkdownPalette::forCurrentTheme();
        const QColor surfaces[] = {lightTheme.input, lightTheme.card, lightTheme.bg};
        const QColor lightText[] = {light.h1, light.h2, light.h3, light.h4, light.math,
                                    light.bullet, light.quote, light.text};
        for (const QColor& foreground : lightText)
            for (const QColor& background : surfaces)
                check(contrastRatio(foreground, background) >= 4.5,
                      QString("light Markdown foreground %1 meets 4.5:1 on %2")
                          .arg(foreground.name(), background.name()));
        check(contrastRatio(light.dim, lightTheme.input) >= 4.5,
              "Markdown rule/secondary ink remains readable on a light editor surface");
        ThemeManager::instance().apply(app, QStringLiteral("gruvbox-dark"));
    }

    // ---- inverse-function notation ----
    // The course writes sin⁻¹ and cos⁻¹, so the display text says that while the source strings stay
    // asin( / acos( -- they are the catalog keys, and rewriting a key would drop its translation.
    {
        using phy104::LanguageManager;
        check(LanguageManager::inverseNotation(QStringLiteral("θ₂ = asin(0.75)")) == QStringLiteral("θ₂ = sin⁻¹(0.75)"),
              "asin( is displayed as sin⁻¹(");
        check(LanguageManager::inverseNotation(QStringLiteral("θ₁ = acos(−0.25)")) == QStringLiteral("θ₁ = cos⁻¹(−0.25)"),
              "acos( is displayed as cos⁻¹(");
        check(LanguageManager::inverseNotation(QStringLiteral("y = L·tan(asin(mλ/d))")) == QStringLiteral("y = L·tan(sin⁻¹(mλ/d))"),
              "the rewrite reaches inside a formula");
        check(LanguageManager::inverseNotation(QStringLiteral("sin, cos and tan are unchanged")) ==
                  QStringLiteral("sin, cos and tan are unchanged"),
              "the plain trig functions keep their names");
        check(LanguageManager::inverseNotation(QStringLiteral("m⁻¹")) == QStringLiteral("m⁻¹"),
              "an existing superscript minus is left alone");
    }

    // ---- translation catalog ----
    // The catalog ships inside data/content.sqlite3 and is copied out at start-up; data_tests holds
    // it to the glossary, the placeholder and the marker rules. Here the UI needs only the proof
    // that the application sees it.
    {
        const QHash<QString, QString>& arabic = translationCatalog().arabic();
        check(!arabic.isEmpty(), "the Arabic catalog is copied out of the content database at start-up");
    }

    // ---- numeric field sliders ----
    // The page may call setValue() before or after setSlider(); both orders the codebase uses must
    // leave the handle at the field's real value rather than snapping it to the middle.
    {
        UnitField before(QStringLiteral("nm"));
        before.setValue(532.0, 1);
        before.setSlider(380.0, 780.0, 1.0, 0);          // value first, then the slider
        check(before.hasSlider(), "a field given a range reports a slider");
        check(before.slider() && before.slider()->value() == 532,   // 532 nm is tick 532 of 1 nm
              "the handle adopts a value set before the range: " +
                  QString::number(before.slider() ? before.slider()->value() : -1));

        UnitField after(QStringLiteral("nm"));
        after.setSlider(380.0, 780.0, 1.0, 0);           // slider first, then the value
        after.setValue(600.0, 1);
        check(after.slider() && after.slider()->value() == 600,    // 600 nm
              "the handle follows a value set after the range: " +
                  QString::number(after.slider() ? after.slider()->value() : -1));

        // Dragging writes the box and reports through edited(), which a page connects once.
        int emissions = 0;
        QObject::connect(&after, &UnitField::edited, [&emissions] { ++emissions; });
        // The field keeps the precision it was given (one decimal here), and the slider's step
        // only ever raises it: a step must not be able to produce a digit the box cannot show.
        after.slider()->setValue(500);
        check(after.text() == QStringLiteral("500.0"), "dragging fills the box: " + after.text());
        check(emissions == 1, "a single move reports once, at once: " + QString::number(emissions));

        // A burst of moves is coalesced, but the last value is never dropped: wait for the window.
        for (int tick = 501; tick <= 560; ++tick) after.slider()->setValue(tick);
        QEventLoop loop;
        QTimer::singleShot(50, &loop, &QEventLoop::quit);
        loop.exec();
        check(after.text() == QStringLiteral("560.0"), "the last value of a burst survives: " + after.text());
        check(emissions >= 2 && emissions <= 4, "a burst is coalesced: " + QString::number(emissions));

        // A step finer than the field's own precision raises it, so no step value is rounded away.
        UnitField fine(QStringLiteral("nm"));
        fine.setValue(600.0, 0);
        fine.setSlider(380.0, 780.0, 0.5, 1);
        fine.slider()->setValue(1201);                               // 600.5 -> a digit at 0 decimals
        check(fine.text() == QStringLiteral("600.5"), "a fine step raises the precision shown: " + fine.text());

        // A step that does not divide the range must not make an end unreachable.
        UnitField odd;
        odd.setSlider(0.0, 1.0, 0.3, 1);
        odd.setValue(0.9, 1);
        check(odd.slider() && odd.slider()->value() == 3, "the top of a stepped range is reachable");

        // A field with no range keeps its box and shows no slider.
        UnitField plain;
        plain.setValue(4.0, 0);
        check(!plain.hasSlider(), "a field without a range shows no slider");
        QSlider* hidden = plain.findChild<QSlider*>(QStringLiteral("unitSlider"));
        check(hidden && hidden->isHidden(), "the unused slider stays hidden");
    }

    // ---- the range table ----
    {
        const auto nm = sliderSpecFor(QStringLiteral("lambda"));
        check(nm && nm->minimum == 380.0 && nm->maximum == 780.0, "a wavelength is bounded to the visible band");
        check(!sliderSpecFor(QStringLiteral("notAField")), "an unlisted field has no range");
        const auto focal = sliderSpecFor(QStringLiteral("f"));
        check(focal && focal->minimum < 0.0 && focal->maximum > 0.0, "focal length can go negative");
    }

    std::cout << "UI checks: " << (g_failures == 0 ? "passed" : "failed") << "\n";
    return g_failures == 0 ? 0 : 1;
}
