// UI-level checks that need Qt Widgets/Svg but no visible window (run with the offscreen platform):
//   * every LaTeX string in the JSON files is understood by our renderer
//   * every SVG diagram has only known colour tokens and renders with Qt in both themes
//   * Gruvbox dark/light palettes and application fonts are valid
#include "Components.h"
#include "Icons.h"
#include "MarkdownHighlighter.h"
#include "SqliteContent.h"
#include "LatexRenderer.h"
#include "SliderRanges.h"
#include "SvgDiagramView.h"
#include "ThemeManager.h"

#include <QApplication>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QEventLoop>
#include <QRegularExpression>
#include <QSlider>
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
    const QString data = DATA_DIR;
    SqliteContentDatabase content(data + "/content.sqlite3");
    if (!content.isReady()) { std::cerr << "content database did not open: " << content.errorString().toStdString() << "\n"; return 1; }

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
    QString themeDataError;
    check(ThemeManager::validateThemeData(&themeDataError),
          QString("all bundled theme data validates: ") + themeDataError);
    const QList<ThemeDefinition> themeDefinitions = ThemeManager::availableThemes();
    check(themeDefinitions.size() == 14, "all 14 palettes are discovered from bundled theme definitions");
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
        SvgDiagramView view;
        check(view.load(":/diagrams/" + file), "setup SVG renders: " + file);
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
        for (const char* f : {"n₁ sin θ₁ = n₂ sin θ₂", "θc = asin(n₂ / n₁)", "1/f = 1/dₒ + 1/dᵢ", "m = -dᵢ/dₒ = hᵢ/hₒ", "δ = i₁ + i₂ - A", "n = sin[(A+δmin)/2] / sin(A/2)", "β = λL/d  ·  yₘ = mλL/d", "I/I₀ = cos²(πdy/λL)", "s' > 0: real image", "|m| > 1"}) {
            QString err;
            check(LatexRenderer::validate(conv(f), &err), QString("reference formula renders: ") + f + " -> " + conv(f) + " " + err);
        }
    }

    // ---- Markdown highlighter: the specified colours, weights and sizes ----
    {
        const MarkdownPalette pal = MarkdownPalette::darkSet();
        auto first = [&](const QString& line, int state = 0, int* out = nullptr) {
            int s = 0;
            const auto r = GruvboxMarkdownHighlighter::analyze(line, state, out ? out : &s, pal);
            return r;
        };
        struct H { const char* text; const char* color; double pt; };
        for (const H& h : {H{"# Primary title", "#d79921", 18}, H{"## Chapter", "#e78a4e", 14}, H{"### Snell's law", "#a9b665", 12}, H{"#### Exam warning", "#ea696c", 11}}) {
            const auto r = first(h.text);
            check(r.size() == 1 && r[0].start == 0 && r[0].length == QString(h.text).size(), QString("heading covers the line: ") + h.text);
            if (r.size() == 1) {
                check(r[0].format.foreground().color() == QColor(h.color), QString("heading colour ") + h.color);
                check(r[0].format.fontWeight() == QFont::Bold, QString("heading bold: ") + h.text);
                check(std::fabs(r[0].format.fontPointSize() - h.pt) < 1e-9, QString("heading size %1 pt").arg(h.pt));
            }
        }
        check(GruvboxMarkdownHighlighter::headingLevel("##### deep") == 4 && GruvboxMarkdownHighlighter::headingLevel("#nospace") == 0 &&
              GruvboxMarkdownHighlighter::headingLevel("plain # text") == 0, "heading levels");

        auto mathColor = [&](const QString& line) {                       // text covered by an aqua monospace range
            auto ranges = first(line);
            std::sort(ranges.begin(), ranges.end(), [](const auto& a, const auto& b) { return a.start < b.start; });
            QStringList found;
            for (const auto& r : std::as_const(ranges))
                if (r.format.foreground().color() == QColor(0xb8, 0xbb, 0x26) && r.format.fontFamilies().toStringList().contains("JetBrains Mono"))
                    found << line.mid(r.start, r.length);
            return found;
        };
        const QStringList inlineMath = mathColor("The law $n₁ sin θ₁ = n₂ sin θ₂$ holds");
        check(inlineMath.contains("$n₁ sin θ₁ = n₂ sin θ₂$"), "inline math span is highlighted");
        const QStringList displayMath = mathColor("Result: $$\\frac{1}{f}$$");
        check(displayMath.contains("$$\\frac{1}{f}$$"), "display math span is highlighted");

        const MarkdownPalette light = MarkdownPalette::lightSet();
        const auto luminance = [](const QColor& color) {
            const auto channel = [](double value) {
                value /= 255.0;
                return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
            };
            return 0.2126 * channel(color.red()) + 0.7152 * channel(color.green()) + 0.0722 * channel(color.blue());
        };
        const auto contrast = [&](const QColor& a, const QColor& b) {
            const double hi = std::max(luminance(a), luminance(b));
            const double lo = std::min(luminance(a), luminance(b));
            return (hi + 0.05) / (lo + 0.05);
        };
        const QColor surfaces[] = {QColor("#f9f5d7"), QColor("#fbf1c7"), QColor("#f2e5bc")};
        const QColor lightText[] = {light.h1, light.h2, light.h3, light.h4, light.math,
                                    light.bullet, light.quote, light.dim, light.text};
        for (const QColor& foreground : lightText)
            for (const QColor& background : surfaces)
                check(contrast(foreground, background) >= 4.5,
                      QString("light Markdown foreground %1 meets 4.5:1 on %2")
                          .arg(foreground.name(), background.name()));
    }

    // ---- translation catalog: its sources, its placeholders and its scripts ----
    // assets/i18n/ar.json is generated from assets/i18n/src/*.json by tools/i18n/build_catalog.lua;
    // the CTest i18n_catalog_drift runs that generator when a Lua interpreter is found, which is
    // not the case on every machine. The interaction tests compare what the interface shows with
    // the catalog, so they cannot notice a catalog that is wrong in itself; these checks hold it
    // to expectations that do not come from it.
    {
        const QString assets = ASSETS_DIR;
        const QString root = SOURCE_DIR;
        const auto readObject = [](const QString& path, QJsonObject& out, QString& error) {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) { error = QStringLiteral("cannot open the file"); return false; }
            QJsonParseError parse{};
            const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parse);
            if (parse.error != QJsonParseError::NoError || !document.isObject()) {
                error = parse.error == QJsonParseError::NoError ? QStringLiteral("not a JSON object") : parse.errorString();
                return false;
            }
            out = document.object();
            return true;
        };
        // The number of keys a JSON object is written with. Qt's parser keeps the last of two equal
        // keys, so a source that listed one twice would otherwise go unnoticed here.
        const auto writtenKeyCount = [](const QString& text) {
            int count = 0, depth = 0;
            for (int i = 0; i < text.size(); ++i) {
                const QChar ch = text.at(i);
                if (ch == '"') {
                    int end = i + 1;
                    for (; end < text.size() && text.at(end) != '"'; ++end)
                        if (text.at(end) == '\\') ++end;
                    if (end >= text.size()) break;
                    int next = end + 1;
                    while (next < text.size() && text.at(next).isSpace()) ++next;
                    if (depth == 1 && next < text.size() && text.at(next) == ':') ++count;
                    i = end;
                } else if (ch == '{' || ch == '[') {
                    ++depth;
                } else if (ch == '}' || ch == ']') {
                    --depth;
                }
            }
            return count;
        };

        QJsonObject embedded, generated, dynamic;
        QString error;
        // The message is built after the read: the order in which the two arguments of check() are
        // evaluated is not specified.
        bool readable = readObject(QStringLiteral(":/i18n/ar.json"), embedded, error);
        check(readable, "the embedded catalog :/i18n/ar.json is a JSON object: " + error);
        readable = readObject(assets + "/i18n/ar.json", generated, error);
        check(readable, "assets/i18n/ar.json is a JSON object: " + error);
        readable = readObject(root + "/tools/i18n/dynamic_keys.json", dynamic, error);
        check(readable, "tools/i18n/dynamic_keys.json is a JSON object: " + error);
        check(!generated.isEmpty() && embedded == generated,
              "the embedded catalog is the checked-in assets/i18n/ar.json (rebuild after regenerating it)");

        // One owner per key: the generator refuses to merge two sources that define the same key.
        const QStringList sourceNames{"ar-ui.json", "ar-content.json", "ar-lessons.json", "ar-core.json"};
        QJsonObject merged;
        QHash<QString, QString> owner;
        for (const QString& name : sourceNames) {
            const QString path = assets + "/i18n/src/" + name;
            QFile file(path);
            check(file.open(QIODevice::ReadOnly), "source " + name + " is readable");
            const QByteArray bytes = file.readAll();
            QJsonParseError parse{};
            const QJsonDocument document = QJsonDocument::fromJson(bytes, &parse);
            check(parse.error == QJsonParseError::NoError && document.isObject(),
                  "source " + name + " is a JSON object: " + parse.errorString());
            const QJsonObject source = document.object();
            check(writtenKeyCount(QString::fromUtf8(bytes)) == source.size(),
                  "source " + name + " lists every key once");
            for (auto it = source.constBegin(); it != source.constEnd(); ++it) {
                if (owner.contains(it.key()) && owner.value(it.key()) != name)
                    check(false, "key \"" + it.key() + "\" is defined in both " + owner.value(it.key()) + " and " + name);
                owner.insert(it.key(), name);
                check(it.value().isString(), "source " + name + ": \"" + it.key() + "\" maps to a string");
                merged.insert(it.key(), it.value());
            }
        }
        check(merged == generated,
              "assets/i18n/ar.json is the merge of the four sources (run lua tools/i18n/build_catalog.lua)");
        // An untranslated key still answers: the lookup finds it, marks the string as resolved and
        // returns the English, so the word-level fallback never runs on it. A sentence that is the
        // same in both languages is therefore only allowed for symbols, formulas and names.
        const QRegularExpression longWord(QStringLiteral("[A-Za-z]{3,}"));
        const QSet<QString> names{QStringLiteral("CSV (.csv)"), QStringLiteral("Excel (.xls)"),
                                  QStringLiteral("Excel + CSV"), QStringLiteral("Tokyo Night")};
        for (auto it = generated.constBegin(); it != generated.constEnd(); ++it) {
            if (it.key() != it.value().toString() || names.contains(it.key())) continue;
            // A formula or a symbol keeps its letters (sin, cos, mλ); a sentence does not.
            int words = 0;
            for (const QString& word : it.key().split(QLatin1Char(' ')))
                if (word.contains(longWord)) ++words;
            if (it.key().contains(QLatin1Char('[')) || it.key().contains(QStringLiteral(" = "))) continue;
            check(words < 2, "the key \"" + it.key() + "\" is written in English in both languages");
        }
        for (auto it = dynamic.constBegin(); it != dynamic.constEnd(); ++it)
            check(generated.contains(it.key()), "dynamic key \"" + it.key() + "\" is in the catalog");

        // Every entry: an English key, an Arabic translation that keeps the placeholders, no markers.
        const auto hasArabic = [](const QString& text) {
            for (const QChar ch : text)
                if (ch.unicode() >= 0x0600 && ch.unicode() <= 0x06ff) return true;
            return false;
        };
        const auto placeholders = [](const QString& text) {
            QSet<int> indexes;
            for (int i = 0; i + 1 < text.size(); ++i)
                if (text.at(i) == '%' && text.at(i + 1).isDigit() && text.at(i + 1) != '0') indexes.insert(text.at(i + 1).digitValue());
            return indexes;
        };
        // Strings that are the same in both languages: theme names, file types and formulas.
        const QSet<QString> languageNeutral{
            "%1 (%2)",
            "= %1 × %2 / %3 + %4",
            "A4 · PDF",
            "CSV (.csv)",
            "Catppuccin",
            "Dracula",
            "Excel (.xls)",
            "Excel + CSV",
            "FSR = λ / m",
            "Gruvbox",
            "I / Imax",
            "I = I₀ cos²θ",
            "I/Imax = %1",
            "I_r / I_r,max",
            "I_t / I_t,max",
            "Nord",
            "R = |m| × N_used",
            "Solarized",
            "Tokyo Night",
            "a sin θ₁ = λ",
            "d",
            "Δ = 2d cos θ + λ/2",
            "Δ = 2d cos θ + λ/2 = mλ",
            "Δdestr = 2d cos θ + λ/2 = (m + 1/2)λ",
            "n = sin[(A) = %1°)",
            "n = sin[(A+δmin)/2] / sin(A/2)",
            "sin θ₁ = %1",
            "tan θB = n₂ / n₁ = %1",
            "w = 2L tan θ₁ = %1",
            "|m| ≤ floor(d/λ) = %1",
            "θB = atan(%1)",
            "θ_env = %1",
            "θc = asin(n₂ / n₁)",
            "θ₁ = asin(%1)",
            "−1 ≤ mλ/d − sin θᵢ ≤ 1"};
        // Translations that leave a placeholder out on purpose: Arabic forms the plural by itself.
        const QSet<QString> placeholderExceptions{"● Parsed · %1 variable%2 detected"};
        const QStringList markers{"[cite:", "TODO", "FIXME", "XXX", "Lorem"};
        int neutral = 0, patterns = 0;
        for (auto it = generated.constBegin(); it != generated.constEnd(); ++it) {
            const QString key = it.key();
            const QString value = it.value().toString();
            check(!key.isEmpty() && !value.isEmpty(), "catalog entry is not empty: \"" + key + "\"");
            check(!hasArabic(key), "catalog key is English: \"" + key + "\"");
            if (key == value) {
                ++neutral;
                check(languageNeutral.contains(key), "\"" + key + "\" is one of the strings that are the same in both languages");
            } else {
                check(hasArabic(value), "the translation of \"" + key + "\" is Arabic: \"" + value + "\"");
            }
            const QSet<int> inKey = placeholders(key), inValue = placeholders(value);
            if (!inKey.isEmpty()) ++patterns;
            if (inKey != inValue)
                check(placeholderExceptions.contains(key) && (inValue - inKey).isEmpty(),
                      "the translation of \"" + key + "\" keeps its placeholders: \"" + value + "\"");
            for (const QString& marker : markers)
                check(!key.contains(marker) && !value.contains(marker),
                      "catalog entry \"" + key + "\" has no " + marker + " marker");
        }
        check(neutral == languageNeutral.size(), "every string listed as the same in both languages is in the catalog");
        check(patterns > 100, "the catalog has pattern keys");
        for (const QString& key : placeholderExceptions)
            check(generated.contains(key) && placeholders(key) != placeholders(generated.value(key).toString()),
                  "the placeholder exception for \"" + key + "\" still applies");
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
        // The field keeps the precision its page gave it (one decimal here), and a slider step
        // never costs it a digit: the box reads like any other value on that page.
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
        bool known = false;
        const SliderSpec nm = sliderSpecFor(QStringLiteral("lambda"), &known);
        check(known && nm.minimum == 380.0 && nm.maximum == 780.0, "a wavelength is bounded to the visible band");
        sliderSpecFor(QStringLiteral("notAField"), &known);
        check(!known, "an unlisted field is reported as having no range");
        const SliderSpec neg = sliderSpecFor(QStringLiteral("f"), &known);
        check(known && neg.minimum < 0.0 && neg.maximum > 0.0, "focal length can go negative");
    }

    std::cout << "UI checks: " << (g_failures == 0 ? "passed" : "failed") << "\n";
    return g_failures == 0 ? 0 : 1;
}
