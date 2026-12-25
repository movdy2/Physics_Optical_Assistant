// =============================================================================
// شرح عام للملف
// =============================================================================
// ده برنامج اختبار (test) مستقل، ليه main() خاصة بيه. مش جزء من التطبيق نفسه.
// بيشغّل أجزاء الواجهة من غير ما يظهر أي نافذة (offscreen platform)، ويتأكد إن:
//   1) كل معادلات LaTeX اللي في قاعدة البيانات يقدر الـ renderer يقراها ويرسمها.
//   2) الثيمات (الألوان) كاملة، ومقروءة (تباين كافي)، وبتتطبق على الـ stylesheet.
//   3) رسومات SVG والخطوط والأيقونات موجودة جوه البرنامج وبتشتغل.
//   4) عناصر الواجهة (sliders, toggle, charts, markdown highlighter) سلوكها صح.
// طريقة العمل: كل اختبار بينادي check(شرط, رسالة). لو الشرط false بنطبع الرسالة
// ونزود عداد الأخطاء، ونكمل باقي الاختبارات. وفي الآخر البرنامج بيرجع
// 0 لو كله نجح، و 1 لو في أي فشل.
// =============================================================================
// UI-level checks that need Qt Widgets/Svg but no visible window (run with the offscreen platform):
//   * every LaTeX string in the content database is understood by our renderer
//   * every SVG diagram has only known colour tokens and renders with Qt in both themes
//   * every independent theme palette, semantic contrast role and application font is valid
// ---- ملفات المشروع نفسه (الأجزاء اللي هنختبرها) ----
// Components: عناصر الواجهة، LatexRenderer: رسم المعادلات، ThemeManager: الثيمات،
// SqliteContent: قراءة المحتوى من قاعدة البيانات، SqliteSettings: حفظ إعدادات المستخدم،
// Plots: الرسوم البيانية، NourElAin: الثيم المخفي اللي بيتفتح بكلمة معينة.
#include "Components.h"
#include "Icons.h"
#include "MarkdownHighlighter.h"
#include "MarkdownWorkspace.h"
#include "SqliteContent.h"
#include "data/BundledContent.h"
#include "LanguageManager.h"
#include "LatexRenderer.h"
#include "NourElAin.h"
#include "Plots.h"
#include "SliderRanges.h"
#include "SqliteSettings.h"
#include "SvgDiagramView.h"
#include "ThemeManager.h"

// ---- مكتبات Qt: التطبيق والألوان والملفات والخطوط والرسم والأحداث والمؤقتات ----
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
#include <QEnterEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QSlider>
#include <QSizePolicy>
#include <QSvgRenderer>
#include <QStyleOptionFocusRect>
#include <QTimer>
#include <QSet>
#include <QStringList>
// ---- مكتبات C++ القياسية: sort/max/min ، pow/lround ، الطباعة ، pair ----
#include <algorithm>
#include <cmath>
#include <iostream>
#include <utility>

// كل كلاسات المشروع موجودة جوه namespace اسمه phy104، فبنستخدمه عشان مانكتبش phy104:: كل مرة.
using namespace phy104;

// عداد عام لعدد الاختبارات اللي فشلت. static يعني ظاهر جوه الملف ده بس.
// وبعدها دالة check: قلب منظومة الاختبار. مش بتوقف البرنامج عند الفشل،
// فبنشوف كل الأخطاء مرة واحدة. std::cerr هو مخرج الأخطاء.
static int g_failures = 0;
static void check(bool ok, const QString& what) {
    if (!ok) { ++g_failures; std::cerr << "FAIL: " << what.toStdString() << "\n"; }
}

// =============================================================================
// بداية البرنامج: التجهيز (Setup)
// =============================================================================
int main(int argc, char** argv) {
    // أي كود Qt Widgets لازم يكون قبله QApplication، حتى لو مفيش نافذة هتظهر.
    QApplication app(argc, argv);
    // A theme reads and writes the preference store, so point it at this run's own directory
    // instead of the user's real one (the interaction suite does the same).
    // عزل الاختبار عن جهاز المستخدم:
    // - TestMode يخلي Qt يستخدم مسارات خاصة بالاختبارات.
    // - QTemporaryDir فولدر مؤقت بيتمسح لوحده لما المتغير يخلص (RAII).
    // - بنوجّه قاعدة الإعدادات وملف الإعدادات القديم (legacy.ini) للفولدر ده،
    //   عشان الاختبار مايبوظش إعدادات المستخدم الحقيقية.
    QStandardPaths::setTestModeEnabled(true);
    QTemporaryDir preferences;
    if (!preferences.isValid()) { std::cerr << "could not create a preferences directory\n"; return 1; }
    SqliteSettings::setDatabasePath(preferences.filePath(QStringLiteral("preferences.sqlite3")));
    SqliteSettings::setLegacySettingsPath(preferences.filePath(QStringLiteral("legacy.ini")));
    // initialize بتفتح قاعدة الإعدادات. لو فشلت بنخرج فورًا لأن باقي الاختبارات معتمدة عليها.
    QString preferencesError;
    if (!SqliteSettings::initialize(&preferencesError)) {
        std::cerr << "could not open preferences: " << preferencesError.toStdString() << "\n";
        return 1;
    }
    // DATA_DIR ماكرو جاي من إعدادات البناء (غالبًا CMake) وفيه مسار فولدر البيانات.
    // بنفتح content.sqlite3 (فيه المعادلات والملاحظات والثيمات) ونسجل المحتوى المدمج.
    // try/catch عشان أي exception يتطبع كرسالة مفهومة بدل ما البرنامج يقع.
    const QString data = DATA_DIR;
    SqliteContentDatabase content(data + "/content.sqlite3");
    if (!content.isReady()) { std::cerr << "content database did not open: " << content.errorString().toStdString() << "\n"; return 1; }
    try { registerBundledContent(content.handle()); }
    catch (const std::exception& e) { std::cerr << "registerBundledContent failed: " << e.what() << "\n"; return 1; }

    // =============================================================================
    // القسم 1: اختبار LaTeX
    // =============================================================================
    // ---- LaTeX ----
    // عداد لعدد النصوص اللي اتفحصت. فايدته نتأكد إن الاختبار فحص حاجة فعلًا،
    // لأن لو قاعدة البيانات فاضية الـ loops مش هتشتغل وكله "هينجح" بالغلط.
    int latexCount = 0;
    try {
        // (أ) المعادلات: لكل معادلة validate بترجع false لو فيها خطأ وبتحط السبب في err.
        for (const auto& f : SqliteFormulaRepository(content).loadAll()) {
            QString err;
            check(LatexRenderer::validate(QString::fromStdString(f.latex), &err), "LaTeX of formula " + QString::fromStdString(f.id) + ": " + err);
            ++latexCount;
        }
        // (ب) المتغيرات: لازم يكون ليها رمز LaTeX مش فاضي، ولازم يكون صحيح.
        for (const auto& v : SqliteVariableRepository(content).loadAll()) {
            QString err;
            check(!v.latex.empty(), "variable has LaTeX: " + QString::fromStdString(v.id));
            check(LatexRenderer::validate(QString::fromStdString(v.latex), &err), "LaTeX of variable " + QString::fromStdString(v.id) + ": " + err);
            ++latexCount;
        }
        // (ج) ملاحظات المذاكرة: الأول البيانات الأساسية (id, chapter, type, title) مش فاضية،
        // وبعدين كل معادلة جوه الملاحظة بتتفحص لوحدها.
        for (const auto& note : SqliteStudyNotesRepository(content).loadAll()) {
            check(!note.id.empty() && !note.chapter.empty() && !note.type.empty() && !note.title.empty(),
                  "study note has all metadata: " + QString::fromStdString(note.id));
            for (const std::string& equation : note.equations) {
                const QString latex = QString::fromStdString(equation);
                QString err;
                const bool valid = LatexRenderer::validate(latex, &err);
                check(valid, "LaTeX of study note " + QString::fromStdString(note.id) + ": " + err +
                                 " [equation: " + latex + "]");
                ++latexCount;
            }
        }
    } catch (const std::exception& e) { check(false, e.what()); }
    check(latexCount > 0, "at least one LaTeX source was checked");
    // معادلات مكسورة أو مكتوبة نصها (زي ما المستخدم بيكتب live).
    // المطلوب هنا مش إنها تكون صحيحة، المطلوب إن render ترجع صورة ومتعملش crash.
    for (const char* broken : {"\\frac{1}", "\\frac{", "\\sqrt", "x^", "x_", "\\left(", "{{", "}}", "\\frac{}{}", "^{}", "\\operatorname{min}()"}) {   // half-typed formulas must never crash
        const QPixmap p = LatexRenderer::render(broken, QFont(), Qt::white, 1.0);
        check(!p.isNull(), QString("renders without crashing: ") + broken);
    }
    // اختبار validate في الاتجاهين: الغلط يترفض، والصح يتقبل.
    // لاحظ \\ في C++ معناها شرطة \ واحدة في النص الفعلي.
    check(!LatexRenderer::validate("\\notacommand{x}"), "unknown command is rejected");
    check(!LatexRenderer::validate("\\frac{1}{2"), "missing brace is rejected");
    check(LatexRenderer::validate("\\frac{1}{s}+\\frac{1}{s'}=\\frac{1}{f}"), "thin lens equation is accepted");
    check(LatexRenderer::validate("1.5492\\,\\mathrm{mm}"), "upright units with thin spacing are accepted");
    // اختبار الرسم نفسه: الصورة الناتجة مش فاضية وحجمها معقول (الرقم 2.0 هو معامل الدقة/scale)،
    // ومقاس الكسر أطول من مقاس حرف واحد (دليل إن البسط فوق المقام فعلًا).
    QFont font; font.setPointSize(14);
    const QPixmap pix = LatexRenderer::render("\\sqrt{\\frac{a}{b}}", font, Qt::white, 2.0);
    check(!pix.isNull() && pix.width() > 10 && pix.height() > 10, "LaTeX renders to a pixmap");
    check(LatexRenderer::measure("\\frac{a}{b}", font).height() > LatexRenderer::measure("a", font).height(), "fraction is taller than a letter");
    // A composite box shares its children with its paint closure instead of copying them, so the
    // boxes a deep layout is made of are still alive when it is painted.
    // اختبار ضغط: بنبني 200 كسر جوه بعض، كل لفة بتلف النص السابق جوه \frac{...}{1}.
    // ده بيتأكد إن مفيش stack overflow ولا مؤشرات لعناصر اتمسحت من الذاكرة وقت الرسم.
    QString deep = "x";
    for (int i = 0; i < 200; ++i) deep = "\\frac{" + deep + "}{1}";
    QString deepError;
    check(LatexRenderer::validate(deep, &deepError), "200 nested fractions are accepted: " + deepError);
    const QPixmap deepPix = LatexRenderer::render(deep, font, Qt::white, 1.0);
    check(!deepPix.isNull() && deepPix.width() > 10 && deepPix.height() > 10, "200 nested fractions render to a pixmap");

    // =============================================================================
    // القسم 2: ألوان الثيمات
    // =============================================================================
    // ---- theme colours: classic Gruvbox dark & light ----
    // بنقارن كل لون بقيمته المتوقعة بالـ RGB (مكتوبة hex زي 0x28).
    // الهدف: لو حد غيّر لون بالغلط الاختبار يمسكه.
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
    // ---- 3 دوال مساعدة (lambdas) لحساب التباين حسب معيار WCAG ----
    // 1) channelLuminance: بتحول قناة لون (0-255) لقيمة خطية (gamma correction).
    //       v = channel/255
    //       لو v <= 0.04045  النتيجة v/12.92
    //       غير كده          ((v+0.055)/1.055)^2.4
    const auto channelLuminance = [](int channel) {
        const double value = channel / 255.0;
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    // 2) contrastRatio: بتحسب نسبة التباين بين لونين.
    //       L = 0.2126*R + 0.7152*G + 0.0722*B   (الأخضر أكتر حاجة العين حساسة ليها)
    //       ratio = (L_الأفتح + 0.05) / (L_الأغمق + 0.05)
    //    النتيجة من 1 (نفس اللون) لحد 21 (أبيض على أسود).
    //    مثال: أبيض L=1 وأسود L=0 يبقى (1.05)/(0.05) = 21.
    const auto contrastRatio = [&](const QColor& a, const QColor& b) {
        const double la = 0.2126 * channelLuminance(a.red()) + 0.7152 * channelLuminance(a.green()) + 0.0722 * channelLuminance(a.blue());
        const double lb = 0.2126 * channelLuminance(b.red()) + 0.7152 * channelLuminance(b.green()) + 0.0722 * channelLuminance(b.blue());
        return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
    };
    // 3) composite: بتحسب اللون الفعلي لما لون شفاف يترسم فوق خلفية.
    //       result = top*alpha + bottom*(1-alpha)   لكل قناة R,G,B
    //    مثال: top=200, bottom=40, alpha=0.25  يبقى 200*0.25 + 40*0.75 = 80.
    const auto composite = [](const QColor& top, const QColor& bottom) {
        const double alpha = top.alphaF();
        const auto blend = [alpha](int foreground, int background) {
            return int(std::lround(foreground * alpha + background * (1.0 - alpha)));
        };
        return QColor(blend(top.red(), bottom.red()), blend(top.green(), bottom.green()),
                      blend(top.blue(), bottom.blue()));
    };
    // الحدود المستخدمة: 4.5 للنص العادي (WCAG AA)، و 3.0 للحدود والعناصر غير النصية.
    check(contrastRatio(light.text, light.bg) >= 4.5 && contrastRatio(light.text, light.card) >= 4.5 &&
          contrastRatio(light.accentPrimary, light.card) >= 4.5,
          "white theme body and amber text colors meet WCAG AA contrast");
    check(contrastRatio(light.border, light.card) >= 3.0 && contrastRatio(light.borderCard, light.card) >= 3.0,
          "light theme card boundaries remain clearly visible against white surfaces");
    check(dark.amber.isValid() && dark.sage.isValid() && dark.accentAmberHover.isValid() && dark.accentAmberPressed.isValid(), "Gruvbox amber/sage theme colors are valid");
    check(dark.border.isValid() && dark.error.isValid(), "border and error colours valid");
    // باقي عائلات الثيمات (Nord و Neon Cyber و Nour El Ain): بنتأكد إنها بتتحمل
    // بالـ id وإن ألوانها المميزة هي المتوقعة.
    const Theme nordDark = Theme::nordDark();
    const Theme nordLight = Theme::nordLight();
    check(nordDark.dark && nordLight.dark == false && nordDark.bg != dark.bg && nordLight.bg != light.bg,
          "legacy Nord dark and light palettes still load alongside Gruvbox");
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
    const Theme nouElanLight = Theme::forId(QStringLiteral("nour-el-ain-light"));
    const Theme nouElanDark = Theme::forId(QStringLiteral("nour-el-ain-dark-ocean"));
    check(!nouElanLight.dark && nouElanLight.bg == QColor(QStringLiteral("#eceff4")) &&
              nouElanLight.accentPrimary == QColor(QStringLiteral("#4c6f9c")) &&
              nouElanDark.dark && nouElanDark.bg == QColor(QStringLiteral("#2e3440")) &&
              nouElanDark.accentPrimary == QColor(QStringLiteral("#88c0d0")),
          "Nou Elan light and Dark Ocean variants load the Nord color palettes");
    // الأسماء البديلة اللي بتفتح الثيم المخفي لما تتكتب في Equation Lab.
    // لازم السطر كله يطابق الاسم، يعني "Nou Elan + x" مايفتحش حاجة.
    for (const QString& alias : {QStringLiteral("nour"), QStringLiteral("NourElAin"),
                                 QStringLiteral("nourelAin"), QStringLiteral("Nour"),
                                 QStringLiteral("Nour El Ain"), QStringLiteral("Nou Elan"), QStringLiteral("nouelan"),
                                 QStringLiteral("nouelain")})
        check(NourElAin::isUnlockAlias(alias), QStringLiteral("Equation Lab recognizes a Nou Elan or legacy alias: ") + alias);
    check(!NourElAin::isUnlockAlias(QStringLiteral("Nou Elan + x")),
          "Nou Elan and legacy unlock aliases match only a complete line");
    // =============================================================================
    // القسم 3: تطبيق الثيم على التطبيق وفحص الـ stylesheet (QSS)
    // =============================================================================
    // ---- the theme is applied in an order the application can rely on ----
    // A theme resolves only against the bundled catalog, which App fills from the content database.
    // main() used to apply the theme before that, so nothing matched: ThemeManager fell back to a
    // theme it could not load either, persisted that guess, and built a style sheet whose @tokens@
    // never resolved. Qt drops such a sheet, so the window came up colourless. App now applies the
    // theme itself, immediately after registerBundledContent(); this checks that order directly.
    {
        // instance() معناها إن ThemeManager هو Singleton (نسخة واحدة في البرنامج).
        // بعد التطبيق بنتأكد إن الثيم اتحمل، وإن الـ stylesheet مش فاضي ومفيهوش '@'،
        // لأن '@' معناها token متبدلش بلون حقيقي.
        ThemeManager::instance().apply(app, QStringLiteral("gruvbox-dark"));
        const Theme resolved = ThemeManager::instance().theme();
        check(resolved.bg.isValid() && resolved.text.isValid() && resolved.accentPrimary.isValid(),
              "a theme resolves once the bundled catalog has been registered");
        const QString sheet = app.styleSheet();
        check(!sheet.isEmpty() && !sheet.contains(QLatin1Char('@')),
              "the style sheet the window receives has every theme token filled in");
        // ruleBlock: بتدور في الـ stylesheet على selector معين وترجع اللي بين { } بتاعه.
        // الـ regex: بداية سطر، ثم الـ selector (معمول له escape)، ثم {، ونلتقط كل حاجة لحد }.
        // لو مالقتش حاجة بترجع نص فاضي، فأي contains بعدها هتفشل.
        const auto ruleBlock = [&sheet](const QString& selector) {
            // Match the selector list from the beginning of a rule. Without the line boundary,
            // asking for QPushButton#modeTab can accidentally read a preceding scoped selector
            // such as QWidget#studyHubTabs QPushButton#modeTab.
            const QString pattern = QStringLiteral("(?:^|\\n)\\s*%1\\s*\\{([^}]*)\\}")
                                        .arg(QRegularExpression::escape(selector));
            const QRegularExpression expression(pattern);
            const auto match = expression.match(sheet);
            return match.hasMatch() ? match.captured(1) : QString();
        };
        // شكل شريط التقدم: الإطار (track) والجزء المليان (chunk).
        const QString progressTrack = ruleBlock(QStringLiteral("QProgressBar"));
        const QString progressFill = ruleBlock(QStringLiteral("QProgressBar::chunk"));
        check(progressTrack.contains(QStringLiteral("border: 1px solid")) &&
                  progressTrack.contains(resolved.borderCard.name()) &&
                  progressTrack.contains(QStringLiteral("border-radius: 999px;")) &&
                  progressTrack.contains(resolved.surfaceHover.name()) &&
                  progressTrack.contains(QStringLiteral("min-height: 8px;")) &&
                  progressFill.contains(QStringLiteral("border: none;")) &&
                  progressFill.contains(QStringLiteral("border-radius: 999px;")) &&
                  progressFill.contains(QStringLiteral("margin: 1px;")) &&
                  progressFill.contains(resolved.accentPrimaryMark.name()),
              "progress tracks use a restrained theme border and a rounded accent fill");
        // هنا بنستخرج مرة واحدة كل الـ blocks اللي هنفحصها (slider, scrollbar, tabs,
        // sidebar, status bar, الأزرار...). كل متغير = نص القاعدة الخاصة بعنصر واحد.
        // الأسماء بعد # هي objectName للعنصر، واللي بين [ ] خاصية (property) عليه.
        const QString sliderGroove = ruleBlock(QStringLiteral("QSlider::groove:horizontal"));
        const QString sliderFill = ruleBlock(QStringLiteral("QSlider::sub-page:horizontal"));
        const QString scrollHandle = ruleBlock(QStringLiteral("QScrollBar::handle:vertical"));
        const QString scrollHandleHover = ruleBlock(QStringLiteral("QScrollBar::handle:vertical:hover"));
        const QString scrollTrack = ruleBlock(QStringLiteral("QScrollBar:vertical"));
        const QString horizontalScrollHandle = ruleBlock(QStringLiteral("QScrollBar::handle:horizontal"));
        const QString horizontalScrollHandleHover = ruleBlock(QStringLiteral("QScrollBar::handle:horizontal:hover"));
        const QString horizontalScrollTrack = ruleBlock(QStringLiteral("QScrollBar:horizontal"));
        const QString sliderThumb = ruleBlock(QStringLiteral("QSlider::handle:horizontal"));
        const QString sliderFocus = ruleBlock(QStringLiteral("QSlider:focus"));
        const QString checkboxFocus = ruleBlock(QStringLiteral("QCheckBox:focus"));
        const QString checkboxIndicatorFocus = ruleBlock(QStringLiteral("QCheckBox::indicator:focus"));
        const QString radioIndicatorFocus = ruleBlock(QStringLiteral("QRadioButton::indicator:focus"));
        const QString sliderHandleFocus = ruleBlock(QStringLiteral("QSlider::handle:horizontal:focus"));
        const QString checkboxIndicator = ruleBlock(QStringLiteral("QCheckBox::indicator:checked"));
        const QString dropdownCaret = ruleBlock(QStringLiteral("QComboBox::down-arrow"));
        const QString segmentedShell = ruleBlock(QStringLiteral("QWidget[segmentedControl=\"true\"]"));
        const QString segmentedTab = ruleBlock(QStringLiteral("QPushButton#modeTab"));
        const QString segmentedActive = ruleBlock(QStringLiteral("QPushButton#modeTab:checked"));
        const QString baseWidget = ruleBlock(QStringLiteral("QWidget"));
        const QString dialogSurface = ruleBlock(QStringLiteral("QDialog, QMessageBox"));
        const QString toolButton = ruleBlock(QStringLiteral("QToolButton"));
        const QString spinnerToolButtons = ruleBlock(QStringLiteral("QWidget#spinnerControls QToolButton"));
        const QString tab = ruleBlock(QStringLiteral("QTabBar::tab"));
        const QString tabSelected = ruleBlock(QStringLiteral("QTabBar::tab:selected"));
        const QString foldout = ruleBlock(QStringLiteral("QToolButton[foldoutControl=\"true\"]"));
        const QString formulaList = ruleBlock(QStringLiteral("QListWidget#solverList"));
        const QString diagnosticError = ruleBlock(QStringLiteral("QLabel#eqParseDiagnostic[hasDiagnosticError=\"true\"]"));
        const QString controlsPanel = ruleBlock(QStringLiteral("QFrame#panel"));
        const QString panelHeader = ruleBlock(QStringLiteral("QFrame#panelHeader"));
        const QString statusBar = ruleBlock(QStringLiteral("QStatusBar"));
        const QString statusLabel = ruleBlock(QStringLiteral("QStatusBar QLabel#statusText"));
        const QString statusLeft = ruleBlock(QStringLiteral("QStatusBar QLabel#statusText[statusRole=\"left\"]"));
        const QString statusRight = ruleBlock(QStringLiteral("QStatusBar QLabel#statusText[statusRole=\"right\"]"));
        const QString statusError = ruleBlock(QStringLiteral("QStatusBar QLabel#statusText[error=\"true\"]"));
        const QString studySelection = ruleBlock(QStringLiteral("QListWidget#hubCatalogList::item:selected"));
        const QString diagramSelection = ruleBlock(QStringLiteral("QListWidget#diagramList::item:selected"));
        const QString constantsSelection = ruleBlock(QStringLiteral("QTableWidget#chapterConstants"));
        const QString historySelection = ruleBlock(QStringLiteral("QListWidget#calcHistoryList::item:selected"));
        const QString menuItemSelection = ruleBlock(QStringLiteral("QMenu::item:selected"));
        const QString genericItemSelection = ruleBlock(QStringLiteral("QTableWidget::item:selected"));
        const QString actionFooter = ruleBlock(QStringLiteral("QFrame#experimentActionFooter"));
        const QString sidebar = ruleBlock(QStringLiteral("QFrame#appSidebar"));
        const QString sidebarBrand = ruleBlock(QStringLiteral("QWidget#sidebarBrand"));
        const QString sidebarFooter = ruleBlock(QStringLiteral("QWidget#sidebarFooter"));
        const QString markdownToolbar = ruleBlock(QStringLiteral("QScrollArea#markdownToolbarScroll"));
        const QString markdownToolbarButton = ruleBlock(
            QStringLiteral("QToolButton#fmt, QToolButton#fmtAccent, QToolButton#markdownFormulaMenu"));
        const QString menuBar = ruleBlock(QStringLiteral("QMenuBar"));
        const QString toolBar = ruleBlock(QStringLiteral("QToolBar"));
        const QString tableHeader = ruleBlock(QStringLiteral("QHeaderView::section"));
        const QString sidebarSeparator = ruleBlock(QStringLiteral("QFrame#sidebar[separatorEdge=\"right\"]"));
        const QString sidebarRtlSeparator = ruleBlock(QStringLiteral("QFrame#sidebar[separatorEdge=\"left\"]"));
        const QString sidebarCount = ruleBlock(QStringLiteral("QLabel#sidebarCount"));
        const QString themeSurface = ruleBlock(QStringLiteral("QWidget[themeSurfaceRole=\"surface\"]"));
        const QString controlsSurface = ruleBlock(QStringLiteral("QFrame#panel[experimentControlsPanel=\"true\"]"));
        const QString resultsSurface = ruleBlock(QStringLiteral("QFrame#panel[experimentResultsPanel=\"true\"]"));
        const QString navigationItem = ruleBlock(QStringLiteral("QPushButton#appNavItem"));
        const QString activeNavigation = ruleBlock(QStringLiteral("QPushButton#appNavItem:checked"));
        const QString exportDiagramButton = ruleBlock(QStringLiteral("QPushButton#exportDiagramButton"));
        const QString exportDiagramButtonHover = ruleBlock(QStringLiteral("QPushButton#exportDiagramButton:hover"));
        const QString exportDiagramButtonPressed = ruleBlock(QStringLiteral("QPushButton#exportDiagramButton:pressed"));
        const QString primaryButton = ruleBlock(QStringLiteral("QPushButton#primary"));
        const QString primaryButtonHover = ruleBlock(QStringLiteral("QPushButton#primary:hover"));
        const QString primaryButtonPressed = ruleBlock(QStringLiteral("QPushButton#primary:pressed"));
        const QString primaryButtonFocus = ruleBlock(QStringLiteral("QPushButton#primary:focus"));
        // فحص شكل الـ sliders والـ scrollbars: المقاسات، الحواف الدائرية (999px = كبسولة)،
        // وإن الألوان المستخدمة هي ألوان الثيم الحالي (resolved) مش ألوان ثابتة.
        // name() بترجع اللون كنص hex زي #rrggbb.
        check(sliderGroove.contains(QStringLiteral("height: 6px;")) &&
                  sliderGroove.contains(QStringLiteral("border: 1px solid")) &&
                  sliderGroove.contains(resolved.borderCard.name()) &&
                  sliderGroove.contains(QStringLiteral("border-radius: 999px;")) &&
                  sliderFill.contains(resolved.accentPrimaryMark.name()) &&
                  sliderFill.contains(QStringLiteral("border: none;")) &&
                  sliderFill.contains(QStringLiteral("border-radius: 999px;")) &&
                  sliderThumb.contains(QStringLiteral("width: 16px;")) &&
                  sliderThumb.contains(QStringLiteral("border-radius: 9px;")) &&
                  sliderThumb.contains(QStringLiteral("border: 3px solid %1;").arg(resolved.accentPrimaryMark.name())) &&
                  scrollTrack.contains(QStringLiteral("width: 12px;")) &&
                  scrollHandle.contains(QStringLiteral("background: %1;").arg(resolved.mutedText.name())) &&
                  scrollHandle.contains(QStringLiteral("margin: 1px 2px;")) &&
                  scrollHandle.contains(QStringLiteral("border-radius: 999px;")) &&
                  scrollHandleHover.contains(resolved.accentPrimaryMark.name()) &&
                  horizontalScrollTrack.contains(QStringLiteral("height: 12px;")) &&
                  horizontalScrollHandle.contains(QStringLiteral("background: %1;").arg(resolved.mutedText.name())) &&
                  horizontalScrollHandle.contains(QStringLiteral("margin: 2px 1px;")) &&
                  horizontalScrollHandle.contains(QStringLiteral("border-radius: 999px;")) &&
                  horizontalScrollHandleHover.contains(resolved.accentPrimaryMark.name()),
              "sliders and scrollbars use inset, theme-aware tracks and high-contrast capsule handles");
        // الـ focus بالكيبورد يفضل ظاهر على العنصر نفسه من غير إطار حوالين الصف كله.
        const QString sliderThumbHover = ruleBlock(QStringLiteral("QSlider::handle:horizontal:hover"));
        check(sliderFocus.contains(QStringLiteral("border: none;")) &&
                  checkboxFocus.contains(QStringLiteral("border: none;")) &&
                  checkboxIndicatorFocus.contains(QStringLiteral("border: 2px solid")) &&
                  radioIndicatorFocus.contains(QStringLiteral("border: 2px solid")) &&
                  sliderHandleFocus.contains(QStringLiteral("border: 3px solid")) &&
                  !sheet.contains(QStringLiteral(":focus::")) &&
                  sliderThumbHover.contains(resolved.accentPrimaryHoverMark.name()),
              "keyboard focus and slider hover stay visible on their controls without outlining the entire row");
        {
            // اختبار بالرسم: بنرسم إطار الـ focus بتاع slider على صورة شفافة،
            // ونقارنها بنسخة قبل الرسم. لو متطابقين يبقى الستايل مارسمش أي مستطيل.
            QSlider slider(Qt::Horizontal);
            QStyleOptionFocusRect focusRect;
            focusRect.initFrom(&slider);
            focusRect.rect = QRect(0, 0, 80, 32);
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
        check(checkboxIndicator.contains(resolved.accentPrimaryMark.name()) &&
                  checkboxIndicator.contains(QStringLiteral("url(:/icons/check.svg)")),
              "true on/off choices retain a visible, theme-colored checkbox indicator");
        // فحص القوائم والـ toolbar والتابات والـ dropdown (السهم متعمول بـ border-top بدل صورة).
        const QString menuBarItem = ruleBlock(QStringLiteral("QMenuBar::item:selected"));
        const QString menuBarItemPressed = ruleBlock(QStringLiteral("QMenuBar::item:pressed"));
        const QString toolBarButton = ruleBlock(QStringLiteral("QToolBar QToolButton"));
        const QString toolBarButtonHover = ruleBlock(
            QStringLiteral("QToolBar QToolButton:hover, QToolBar QToolButton:focus"));
        const QString toolBarButtonChecked = ruleBlock(QStringLiteral("QToolBar QToolButton:checked"));
        const QString tabWidgetPane = ruleBlock(QStringLiteral("QTabWidget::pane"));
        check(dropdownCaret.contains(QStringLiteral("image: none;")) &&
                  dropdownCaret.contains(QStringLiteral("border-top: 5px solid")) &&
                  segmentedShell.contains(QStringLiteral("border-radius: 12px;")) &&
                  segmentedShell.contains(resolved.borderCard.name()) &&
                  segmentedTab.contains(QStringLiteral("min-height: 36px;")) &&
                  segmentedTab.contains(QStringLiteral("border-radius: 9px;")) &&
                  segmentedActive.contains(resolved.primaryText.name()) &&
                  menuBarItem.contains(resolved.surfaceHover.name()) &&
                  menuBarItem.contains(resolved.borderCard.name()) &&
                  menuBarItemPressed.contains(QStringLiteral("background: rgba(")) &&
                  menuBarItemPressed.contains(resolved.primaryText.name()) &&
                  toolBarButton.contains(QStringLiteral("border-radius: 9px;")) &&
                  toolBarButton.contains(resolved.borderCard.name()) &&
                  toolBarButtonHover.contains(resolved.accentPrimaryMark.name()) &&
                  toolBarButtonChecked.contains(resolved.primaryText.name()) &&
                  tabWidgetPane.contains(resolved.borderCard.name()),
              "dropdowns, segmented controls, navigation, toolbars and tabs share clear themed states");
        // نجهز نص اللون الشفاف بصيغة rgba(r,g,b,a) عشان ده الشكل اللي بيتكتب بيه في الـ QSS.
        // The tint tokens are substituted as rgba(r,g,b,alpha) strings, not hex colour names.
        const QString accentTintRgba = QStringLiteral("rgba(%1,%2,%3,%4)")
                                           .arg(resolved.accentPrimaryTint.red())
                                           .arg(resolved.accentPrimaryTint.green())
                                           .arg(resolved.accentPrimaryTint.blue())
                                           .arg(resolved.accentPrimaryTint.alpha());
        // check كبير واحد بيغطي الـ sidebar والـ panels وشريط الحالة والأزرار.
        // ملحوظة: لو فشل، الرسالة واحدة ومش هتقولك أنهي شرط بالظبط.
        check(baseWidget.contains(QStringLiteral("font-size: 13px;")) &&
                  baseWidget.contains(QStringLiteral("selection-background-color: %1;").arg(resolved.accentPrimaryMark.name())) &&
                  baseWidget.contains(QStringLiteral("selection-color: %1;").arg(resolved.primaryOnAccent.name())) &&
                  !sheet.contains(QStringLiteral("font-size: 9px;")) &&
                  controlsPanel.contains(QStringLiteral("border-radius: 14px;")) &&
                  controlsPanel.contains(resolved.borderCard.name()) &&
                  controlsSurface.contains(QStringLiteral("border: 1px solid %1;").arg(resolved.borderCard.name())) &&
                  controlsSurface.contains(resolved.card.name()) &&
                  resultsSurface.contains(QStringLiteral("border: 1px solid %1;").arg(resolved.borderCard.name())) &&
                  resultsSurface.contains(resolved.card.name()) &&
                  sidebar.contains(QStringLiteral("border: none;")) &&
                  sidebarSeparator.contains(QStringLiteral("border-right: 1px solid")) &&
                  sidebarSeparator.contains(resolved.border.name()) &&
                  sidebarRtlSeparator.contains(QStringLiteral("border-left: 1px solid")) &&
                  sidebarRtlSeparator.contains(resolved.border.name()) &&
                  sidebarCount.contains(accentTintRgba) &&
                  themeSurface.contains(resolved.surface.name()) &&
                  panelHeader.contains(resolved.titleBar.name()) &&
                  panelHeader.contains(QStringLiteral("border-bottom: 1px solid")) &&
                  sidebarBrand.contains(resolved.titleBar.name()) &&
                  sidebarFooter.contains(resolved.titleBar.name()) &&
                  markdownToolbar.contains(resolved.titleBar.name()) &&
                  markdownToolbar.contains(QStringLiteral("border-radius: 12px;")) &&
                  markdownToolbarButton.contains(resolved.borderCard.name()) &&
                  markdownToolbarButton.contains(QStringLiteral("border-radius: 9px;")) &&
                  markdownToolbarButton.contains(QStringLiteral("min-height: 28px;")) &&
                  menuBar.contains(resolved.titleBar.name()) &&
                  toolBar.contains(resolved.titleBar.name()) &&
                  tableHeader.contains(resolved.titleBar.name()) &&
                  statusBar.contains(resolved.titleBar.name()) &&
                  statusBar.contains(QStringLiteral("min-height: 40px;")) &&
                  statusBar.contains(QStringLiteral("border-top: 1px solid")) &&
                  statusLabel.contains(resolved.borderCard.name()) &&
                  statusLabel.contains(QStringLiteral("border-radius: 999px;")) &&
                  statusLeft.contains(resolved.surface.name()) &&
                  statusLeft.contains(QStringLiteral("border-color: %1;").arg(resolved.primaryText.name())) &&
                  statusRight.contains(resolved.mutedText.name()) &&
                  statusError.contains(QStringLiteral("color: %1;").arg(resolved.errorText.name())) &&
                  statusError.contains(QStringLiteral("border-color: %1;").arg(resolved.errorText.name())) &&
                  studySelection.contains(resolved.primaryText.name()) &&
                  !studySelection.contains(QStringLiteral("border-left")) &&
                  diagramSelection.contains(resolved.primaryText.name()) &&
                  !diagramSelection.contains(QStringLiteral("border-left")) &&
                  constantsSelection.contains(resolved.primaryText.name()) &&
                  historySelection.contains(resolved.primaryText.name()) &&
                  menuItemSelection.contains(resolved.primaryText.name()) &&
                  genericItemSelection.contains(resolved.primaryText.name()) &&
                  navigationItem.contains(QStringLiteral("min-height: 40px;")) &&
                  navigationItem.contains(QStringLiteral("border-radius: 12px;")) &&
                  actionFooter.contains(resolved.titleBar.name()) &&
                  actionFooter.contains(QStringLiteral("border-top: 1px solid")) &&
                  activeNavigation.contains(resolved.primaryText.name()) &&
                  activeNavigation.contains(QStringLiteral("border: 1px solid %1;").arg(resolved.primaryText.name())) &&
                  primaryButton.contains(QStringLiteral("background: %1;").arg(resolved.accentPrimaryMark.name())) &&
                  primaryButton.contains(resolved.primaryOnAccent.name()) &&
                  primaryButtonHover.contains(QStringLiteral("background: %1;").arg(resolved.accentPrimaryHoverMark.name())) &&
                  primaryButtonHover.contains(resolved.primaryOnAccentHover.name()) &&
                  primaryButtonPressed.contains(QStringLiteral("background: %1;").arg(resolved.accentPrimaryPressedMark.name())) &&
                  primaryButtonPressed.contains(resolved.primaryOnAccentPressed.name()) &&
                  primaryButtonFocus.contains(resolved.primaryOnAccent.name()) &&
                  exportDiagramButton.contains(resolved.primaryOnAccent.name()) &&
                  exportDiagramButtonHover.contains(resolved.primaryOnAccentHover.name()) &&
                  exportDiagramButtonPressed.contains(resolved.primaryOnAccentPressed.name()),
              "the sidebar, paired experiment surfaces, status strip and controls share themed visual states");
        // نفس الفكرة للـ dialogs وأزرار الأدوات والتابات والـ foldouts ورسائل الخطأ.
        check(dialogSurface.contains(resolved.bgPage.name()) && dialogSurface.contains(resolved.text.name()) &&
                  toolButton.contains(resolved.surface.name()) && toolButton.contains(resolved.border.name()) &&
                  spinnerToolButtons.contains(QStringLiteral("min-height: 0px;")) &&
                  spinnerToolButtons.contains(QStringLiteral("max-height: 13px;")) &&
                  spinnerToolButtons.contains(QStringLiteral("padding: 0;")) &&
                  tab.contains(resolved.surfaceHover.name()) && tab.contains(resolved.mutedText.name()) &&
                  tab.contains(QStringLiteral("min-height: 32px;")) &&
                  tab.contains(QStringLiteral("border-radius: 9px;")) &&
                  tabSelected.contains(resolved.primaryText.name()) &&
                  foldout.contains(QStringLiteral("border: none;")) &&
                  formulaList.contains(QStringLiteral("background: transparent;")) &&
                  diagnosticError.contains(resolved.errorText.name()),
              "dialogs, tool buttons, tabs, foldouts, solver rows and diagnostics share the themed control system");
        // تكبير الواجهة 125%: المسافة Standard تبقى 10 و Section تبقى 15.
        // بنحفظ الوضع القديم ونرجعه بعد الاختبار.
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
        // QPalette هي ألوان Qt الأساسية (غير الـ stylesheet). أي لون invalid بيترسم أسود،
        // فبنتأكد إن كل الأدوار المهمة ليها ألوان حقيقية.
        const QPalette palette = app.palette();
        check(palette.color(QPalette::Window).isValid() && palette.color(QPalette::WindowText).isValid() &&
                  palette.color(QPalette::Base).isValid() && palette.color(QPalette::Text).isValid() &&
                  palette.color(QPalette::Highlight) == resolved.accentPrimaryMark &&
                  palette.color(QPalette::HighlightedText) == resolved.primaryOnAccent,
              "the palette the window receives carries real colours and legible selected text");
        // ثيمات Solarized بيتعدل لون النص فيها لتباين أعلى، فبنتأكد إن اللون المعدل
        // هو اللي وصل فعلًا للـ palette وللـ stylesheet.
        for (const QString& id : {QStringLiteral("solarized-dark"), QStringLiteral("solarized-light")}) {
            ThemeManager::instance().apply(app, id);
            const Theme nour = ThemeManager::instance().theme();
            check(app.palette().color(QPalette::Text) == nour.text &&
                  app.palette().color(QPalette::WindowText) == nour.text &&
                  app.styleSheet().contains(nour.text.name()),
                  id + ": the adjusted body ink reaches the Qt palette and stylesheet");
        }
        ThemeManager::instance().apply(app, QStringLiteral("gruvbox-light"));
        check(app.styleSheet().contains(QStringLiteral("url(:/icons/check-light.svg)")),
              "light palettes use a light checkbox tick on their darker accent fill");
        ThemeManager::instance().apply(app, QStringLiteral("gruvbox-dark"));
    }

    // =============================================================================
    // القسم 4: كل palette متخزنة لازم تكون مقروءة
    // =============================================================================
    // ---- every bundled palette is readable where the interface puts text ----
    // Check the loaded colours the UI paints, not just the stored palette. Nou Elan intentionally
    // mirrors Nord; Solarized retains its database colors but derives higher-contrast body ink.
    {
        // 16 palette في قاعدة البيانات، والظاهر للمستخدم 14 (الـ Nord الاتنين مستخبيين).
        // ونضيف عليهم palette-ين Nou Elan المعرفين في الكود عشان يتفحصوا كمان.
        const QList<BundledTheme>& bundled = themeCatalog().themes();
        check(bundled.size() == 16, "the database retains 16 palettes for compatibility");
        check(!ThemeManager::isNourElAinUnlocked() && ThemeManager::availableThemes().size() == 14,
              "Appearance shows 14 standard palettes; Nord is replaced by locked Nou Elan variants");
        QList<BundledTheme> palettesForContrast = bundled;
        palettesForContrast.append(NourElAin::palettes());
        check(NourElAin::palettes().size() == 2, "both hidden Nou Elan variants are defined in NourElAin.cpp");
        // دالة بحث بالـ id، بترجع مؤشر للـ palette أو nullptr لو مش موجودة.
        // وبعدها بنتأكد إن Nou Elan نسخة طبق الأصل من ألوان Nord.
        const auto catalogPalette = [&bundled](const QString& id) -> const BundledTheme* {
            for (const BundledTheme& palette : bundled)
                if (palette.id == id) return &palette;
            return nullptr;
        };
        const BundledTheme* hiddenLight = NourElAin::find(QStringLiteral("nour-el-ain-light"));
        const BundledTheme* hiddenDark = NourElAin::find(QStringLiteral("nour-el-ain-dark-ocean"));
        const BundledTheme* nordLight = catalogPalette(QStringLiteral("nord-light"));
        const BundledTheme* nordDark = catalogPalette(QStringLiteral("nord-dark"));
        check(hiddenLight && hiddenDark && hiddenLight->family == QStringLiteral("Nour Elan") &&
                  hiddenDark->family == QStringLiteral("Nour Elan") && nordLight && nordDark &&
                  hiddenLight->colors == nordLight->colors && hiddenDark->colors == nordDark->colors,
              "Nour Elan keeps its stable hidden IDs and exactly mirrors the former Nord light/dark palettes");
        // كشف التكرار: لكل palette بنعمل "بصمة" = كل (مفتاح=قيمة) مترتبين وملزوقين بـ '|'.
        // لو بصمتين متطابقتين يبقى في palette مكررة (مسموح بس لـ Nou Elan مع Nord).
        // وكل palette لازم يكون فيها 41 لون بالظبط.
        QHash<QString, QString> paletteOwnersBySignature;
        for (const BundledTheme& palette : palettesForContrast) {
            QStringList entries;
            for (auto it = palette.colors.constBegin(); it != palette.colors.constEnd(); ++it)
                entries << it.key() + QLatin1Char('=') + it.value();
            std::sort(entries.begin(), entries.end());
            check(palette.colors.size() == 41,
                  QString("%1 owns all 41 required palette roles").arg(palette.id));
            const QString signature = entries.join(QLatin1Char('|'));
            const auto previousOwner = paletteOwnersBySignature.constFind(signature);
            const QString expectedNordId = palette.id == QLatin1String("nour-el-ain-light")
                ? QStringLiteral("nord-light")
                : (palette.id == QLatin1String("nour-el-ain-dark-ocean") ? QStringLiteral("nord-dark") : QString());
            const bool intentionalNordMirror = !expectedNordId.isEmpty() && previousOwner != paletteOwnersBySignature.cend() &&
                                               previousOwner.value() == expectedNordId;
            check(previousOwner == paletteOwnersBySignature.cend() || intentionalNordMirror,
                  QString("%1 has a unique palette unless it intentionally mirrors its Nord source").arg(palette.id));
            if (previousOwner == paletteOwnersBySignature.cend()) paletteOwnersBySignature.insert(signature, palette.id);
        }
        // قاعدة التسمية: <العائلة>-<النوع> والنوع لازم من القائمة المعروفة.
        // Variant naming, as documented in docs/THEMES.md: <family>-<variant>, where the variant is the
        // one a family publishes. Catppuccin names its flavours rather than its lightness, the
        // magenta Neon Cyber palette is a second dark variant rather than a light counterpart, and
        // Nour El Ain's dark variant is its Dark Ocean palette.
        for (const BundledTheme& palette : bundled) {
            const QStringList parts = palette.id.split(QLatin1Char('-'));
            const QString variant = parts.size() > 1 ? parts.last() : QString();
            check(parts.size() >= 2 &&
                      QStringList({QStringLiteral("dark"), QStringLiteral("light"), QStringLiteral("latte"),
                                   QStringLiteral("frappe"), QStringLiteral("macchiato"), QStringLiteral("mocha"),
                                   QStringLiteral("magenta"), QStringLiteral("ocean")})
                          .contains(variant),
                  QString("palette id '%1' names its family and a published variant").arg(palette.id));
        }
        for (const BundledTheme& palette : palettesForContrast) {
            // colour: اختصار يرجع لون من الـ palette الخام بالمفتاح.
            // loaded: الثيم بعد ما البرنامج حمّله (ممكن يكون عدّل ألوان لتحسين التباين).
            // checkboxMark: علامة الصح غامقة في الثيم الـ dark وبيضا في الـ light.
            const auto colour = [&palette](const char* key) { return QColor(palette.colors.value(QString::fromLatin1(key))); };
            const Theme loaded = Theme::forId(palette.id);
            const QColor checkboxMark = palette.dark ? QColor(QStringLiteral("#282828")) : QColor(Qt::white);
            check(contrastRatio(checkboxMark, loaded.accentPrimaryMark) >= 3.0,
                  QString("%1: the checked-checkbox glyph reaches the 3:1 non-text contrast floor (got %2)")
                      .arg(palette.id).arg(contrastRatio(checkboxMark, loaded.accentPrimaryMark), 0, 'f', 2));
            const QColor accentTint = colour("accentPrimaryTint");
            // بنكوّن قائمة كل الخلفيات مرتين: الخلفية لوحدها، والخلفية وعليها الـ tint الشفاف.
            // وعلى كل واحدة: نص الـ accent >= 4.5 ، وألوان العلامات (عادي/hover/pressed) >= 3.0.
            const char* const primarySurfaceKeys[] = {
                "bg", "bgPage", "titleBar", "card", "cardHover", "sidebar", "surface", "surfaceHover", "input"};
            QList<QColor> primaryAccentSurfaces;
            for (const char* surfaceKey : primarySurfaceKeys) {
                const QColor surface = colour(surfaceKey);
                primaryAccentSurfaces.push_back(surface);
                primaryAccentSurfaces.push_back(composite(accentTint, surface));
            }
            for (const QColor& surface : primaryAccentSurfaces) {
                check(contrastRatio(loaded.primaryText, surface) >= 4.5,
                      QString("%1: primary accent ink on plain and tinted surfaces reaches 4.5:1 (got %2)")
                          .arg(palette.id).arg(contrastRatio(loaded.primaryText, surface), 0, 'f', 2));
                const std::pair<const char*, QColor> accentMarks[] = {
                    {"resting accent", loaded.accentPrimaryMark},
                    {"hover accent", loaded.accentPrimaryHoverMark},
                    {"pressed accent", loaded.accentPrimaryPressedMark}};
                for (const auto& [role, ink] : accentMarks)
                    check(contrastRatio(ink, surface) >= 3.0,
                          QString("%1: %2 clears 3:1 on plain and tinted surfaces (got %3)")
                              .arg(palette.id, QString::fromLatin1(role))
                              .arg(contrastRatio(ink, surface), 0, 'f', 2));
            }
            // تمييز السطر الحالي في Equation Lab: tint بشفافية 40 من 255 (حوالي 16%).
            // النص فوقه لازم يفضل مقروء.
            QColor currentLineTint = accentTint;
            currentLineTint.setAlpha(40);
            const QColor highlightedSourceLine = composite(currentLineTint, colour("surface"));
            check(contrastRatio(loaded.text, highlightedSourceLine) >= 4.5,
                  QString("%1: body text on the Equation Lab current-line wash reaches 4.5:1 (got %2)")
                      .arg(palette.id).arg(contrastRatio(loaded.text, highlightedSourceLine), 0, 'f', 2));
            // Solarized بس هو اللي نصه المحمّل لازم يختلف عن الأصلي، والباقي لازم يطابق.
            const bool isSolarized = palette.id == QLatin1String("solarized-dark") ||
                                     palette.id == QLatin1String("solarized-light");
            check(isSolarized ? loaded.text != colour("text") : loaded.text == colour("text"),
                  QString("%1: only Solarized body text is adjusted").arg(palette.id));
            // النص الأساسي والثانوي (mutedText) على كل خلفية لازم >= 4.5.
            for (const char* surfaceKey : {"bg", "bgPage", "titleBar", "card", "cardHover", "surface",
                                           "surfaceHover", "input"}) {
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
            // النص الباهت (dim) مسموح له بحد أقل (2.8) لأنه متعمد يكون هادي.
            // Secondary text keeps its quieter hierarchy while clearing the AA text floor on each bar surface.
            check(contrastRatio(colour("dim"), colour("bg")) >= 2.8,
                  QString("%1: dim text on the page stays legible (got %2)")
                      .arg(palette.id).arg(contrastRatio(colour("dim"), colour("bg")), 0, 'f', 2));
            if (palette.id.startsWith(QLatin1String("nour-el-ain-"))) {
                for (const auto& [foreground, buttonFill] : {
                         std::pair<QColor, QColor>{loaded.primaryOnAccent, loaded.accentPrimaryMark},
                         {loaded.primaryOnAccentHover, loaded.accentPrimaryHoverMark},
                         {loaded.primaryOnAccentPressed, loaded.accentPrimaryPressedMark}})
                    check(contrastRatio(foreground, buttonFill) >= 4.5,
                          QString("%1: primary-button text clears 4.5:1 on resting, hover and pressed fills")
                              .arg(palette.id));
            }
        }
    }

    // =============================================================================
    // القسم 5: مصفوفة "أدوار الألوان" (كل لون على الخلفية اللي بيترسم عليها)
    // =============================================================================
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
    //     or status-strip backdrop it sits on before any ratio is taken. Comparing against the raw
    //     value measures a colour that is never drawn.
    //   * WCAG's 3:1 floor is for large text and non-text components. The status bar and field errors
    //     are 10 px bold, i.e. small text, so they keep the 4.5:1 floor.
    //   * Every stored palette colour is accounted for at the end of the block: measured as an ink,
    //     used as a surface, or declared a state-only colour. A palette that grows a key without a role
    //     fails here instead of shipping unmeasured.
    {
        // Role = صف في جدول: (وصف، لون الحبر، لون الخلفية، أقل تباين مسموح).
        // بدل ما نكتب check لكل حالة، بنعرّف البيانات في جدول ونلف عليه بـ loop.
        struct Role { const char* what; const char* ink; const char* surface; double floor; };
        static const Role roles[] = {
            // Body text is measured by the block above; the secondary role is repeated here
            // because it is also painted on the sidebar and raised surfaces.
            {"secondary text", "mutedText", "bg", 4.5},
            {"secondary text", "mutedText", "titleBar", 4.5},
            {"secondary text", "mutedText", "card", 4.5},
            {"secondary text", "mutedText", "cardHover", 4.5},
            {"secondary text", "mutedText", "sidebar", 4.5},
            {"secondary text", "mutedText", "surface", 4.5},
            {"secondary text", "mutedText", "surfaceHover", 4.5},
            {"secondary text", "mutedText", "input", 4.5},
            {"scrollbar handles", "mutedText", "surface", 3.0},
            {"status context", "mutedText", "surface", 4.5},
            {"toolbar labels", "mutedText", "titleBar", 4.5},
            // Accent text: values on cards, hover labels, success, the formula list, links and Markdown syntax.
            {"card values", "amberText", "card", 4.5},
            {"card values", "amberText", "bg", 4.5},
            {"Markdown chapter text", "amberText", "input", 4.5},
            {"hover labels", "amberTextHover", "card", 4.5},
            {"Markdown chapter hover text", "amberTextHover", "input", 4.5},
            {"panel metadata", "amberTextHover", "titleBar", 4.5},
            {"success text", "limeText", "card", 4.5},
            {"Markdown section text", "limeText", "input", 4.5},
            {"formula list names", "yellowText", "card", 4.5},
            {"formula list metadata", "aquaText", "card", 4.5},
            {"Markdown formulas", "aquaText", "input", 4.5},
            {"links and active navigation", "primaryText", "card", 4.5},
            {"links and active navigation", "primaryText", "bg", 4.5},
            {"results-panel title", "primaryText", "titleBar", 4.5},
            {"Markdown title text", "primaryText", "input", 4.5},
            {"primary button text", "primaryOnAccent", "accentPrimaryMark", 4.5},
            {"primary button hover text", "primaryOnAccentHover", "accentPrimaryHoverMark", 4.5},
            {"primary button pressed text", "primaryOnAccentPressed", "accentPrimaryPressedMark", 4.5},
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
            // Focus, bar fills and structure.
            {"focus ring", "accentPrimaryHoverMark", "card", 3.0},
            {"bar accent", "accentPrimaryMark", "bg", 3.0},
            {"hover accent", "accentPrimaryHoverMark", "surface", 3.0},
            {"pressed accent", "accentPrimaryPressedMark", "surface", 3.0},
            {"bar accent", "accentPrimaryMark", "bgPage", 3.0},
            {"bar accent", "accentPrimaryMark", "titleBar", 3.0},
            {"bar accent", "accentPrimaryMark", "card", 3.0},
            {"bar accent", "accentPrimaryMark", "cardHover", 3.0},
            {"bar accent", "accentPrimaryMark", "sidebar", 3.0},
            {"bar accent", "accentPrimaryMark", "surface", 3.0},
            {"bar accent", "accentPrimaryMark", "surfaceHover", 3.0},
            {"bar accent", "accentPrimaryMark", "input", 3.0},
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
        // بعض الألوان "مشتقة": البرنامج بيحسبها من لون متخزن (مثلًا amberText من accentAmber).
        // الجدول ده بيربط الاسم المشتق بالمفتاح الأصلي عشان فحص التغطية.
        struct Replacement { const char* derived; const char* stored; };
        static const Replacement replacedKeys[] = {
            {"canvasText", "muted"}, {"canvasTick", "dim"}, {"pageDim", "dim"}, {"errorText", "error"},
            {"amberText", "accentAmber"}, {"amberTextHover", "accentAmberHover"},
            {"limeText", "lime"}, {"yellowText", "yellow"}, {"aquaText", "aqua"},
            {"mutedText", "muted"}, {"primaryText", "accentPrimary"},
            {"accentPrimaryMark", "accentPrimary"},
            {"accentPrimaryHoverMark", "accentPrimaryHover"},
            {"accentPrimaryPressedMark", "accentPrimaryPressed"},
            {"primaryOnAccent", "bg"}, {"primaryOnAccentHover", "bg"},
            {"primaryOnAccentPressed", "bg"}, {"placeholderText", "placeholder"},
            {"okDotText", "okDot"}, {"badDotText", "badDot"},
            {"canvasAmber", "amber"}, {"canvasSage", "sage"}, {"canvasLime", "lime"}, {"canvasBlue", "blue"},
            {"canvasGrid", "grid"},
            {"diagramRed", "red"}, {"diagramGreen", "green"}, {"diagramYellow", "yellow"},
            {"diagramOrange", "orange"}, {"diagramBlue", "blue"}, {"diagramAqua", "aqua"},
        };
        // Backdrops never carry text of their own, so they are surfaces rather than inks.
        // backdrops: ألوان بتستخدم كخلفيات بس.
        static const char* const backdrops[] = {
            "bg", "bgPage", "sidebar", "titleBar", "card", "input", "canvas", "surface"};
        // These stored fills remain state-only; the primary accent's resting/hover/pressed roles above
        // are measured after derivation. The two teal keys are legacy palette entries that neither the
        // stylesheet nor the C++ paints, kept so imports of older theme files still validate.
        // ألوان حالات أو قديمة، مش محتاجة قياس تباين بس لازم تتسجل هنا.
        static const char* const stateOnlyKeys[] = {
            "cardHover", "surfaceHover", "accentAmberPressed", "accentPrimaryTint",
            "accentAmberTint", "accentTeal", "accentTealHover"};

        // QSet = مجموعة من غير تكرار. بنجمع المفاتيح اللي اتقاست واللي اتستخدمت كخلفية.
        // storedPaletteKey: بترجع المفتاح الأصلي لو الاسم مشتق، وإلا ترجعه زي ما هو.
        QSet<QString> measuredStored;
        QSet<QString> surfaces;
        const auto storedPaletteKey = [](const char* derivedOrStored) {
            const QString role = QString::fromLatin1(derivedOrStored);
            for (const Replacement& entry : replacedKeys)
                if (role == QLatin1String(entry.derived)) return QString::fromLatin1(entry.stored);
            return role;
        };
        for (const char* key : backdrops) surfaces.insert(QString::fromLatin1(key));
        for (const Role& role : roles) surfaces.insert(storedPaletteKey(role.surface));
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
        // لكل palette: نحط الألوان الخام في QHash، ونضيف عليها الألوان المشتقة (put)
        // من الثيم المحمّل، وبعدين نطبق كل صفوف الجدول.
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
            put("accentPrimaryMark", loaded.accentPrimaryMark);
            put("accentPrimaryHoverMark", loaded.accentPrimaryHoverMark);
            put("accentPrimaryPressedMark", loaded.accentPrimaryPressedMark);
            put("primaryOnAccent", loaded.primaryOnAccent);
            put("primaryOnAccentHover", loaded.primaryOnAccentHover);
            put("primaryOnAccentPressed", loaded.primaryOnAccentPressed);
            put("placeholderText", loaded.placeholderText);
            put("okDotText", loaded.okDotText);     put("badDotText", loaded.badDotText);
            put("diagramRed", loaded.diagramRed);   put("diagramGreen", loaded.diagramGreen);
            put("diagramYellow", loaded.diagramYellow); put("diagramOrange", loaded.diagramOrange);
            put("diagramBlue", loaded.diagramBlue); put("diagramAqua", loaded.diagramAqua);

            for (const Role& role : roles) {
                // لو لون مش معرف بنسجل فشل ونعمل continue للصف اللي بعده، وإلا نحسب النسبة ونقارنها بالحد.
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

            // errorBg لون شفاف (حوالي 8%)، فلازم ندمجه الأول مع الخلفية (composite)
            // وبعدين نقيس تباين نص الخطأ على اللون الناتج.
            // The status strip's error tint may composite over the title bar or a raised control surface.
            const QColor errorOnTint = composite(inks.value(QStringLiteral("errorBg")), inks.value(QStringLiteral("card")));
            const QColor errorOnTitleBar = composite(inks.value(QStringLiteral("errorBg")), inks.value(QStringLiteral("titleBar")));
            const QColor errorOnSurface = composite(inks.value(QStringLiteral("errorBg")), inks.value(QStringLiteral("surface")));
            for (const auto& [backdropName, backdrop] : {std::pair<const char*, QColor>{"card tint", errorOnTint},
                                                         {"status title-bar tint", errorOnTitleBar},
                                                         {"status surface tint", errorOnSurface}}) {
                check(contrastRatio(loaded.errorText, backdrop) >= 4.5,
                      QString("%1: error text on %2 reaches 4.5:1 (got %3)")
                          .arg(palette.id, QString::fromLatin1(backdropName))
                          .arg(contrastRatio(loaded.errorText, backdrop), 0, 'f', 2));
            }
            check(inks.value(QStringLiteral("error")).isValid(),
                  QString("%1: the palette's own error colour is still stored unchanged").arg(palette.id));
        }

        // فحص التغطية في الاتجاهين:
        //   - كل مفتاح في أي palette لازم يكون متحسوب (مقاس أو خلفية أو state-only).
        //   - كل اسم في الجدول لازم يكون موجود فعلًا في palette.
        // [] { ... }() معناها lambda بتتعرف وتتنفذ في نفس اللحظة عشان تملى متغير const.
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

    // =============================================================================
    // القسم 6: بيانات الثيمات، وتكبير الواجهة
    // =============================================================================
    QString themeDataError;
    check(ThemeManager::validateThemeData(&themeDataError),
          QString("all bundled theme data validates: ") + themeDataError);
    const QList<ThemeDefinition> themeDefinitions = ThemeManager::availableThemes();
    check(themeDefinitions.size() == 14, "the 14 regular Appearance choices omit the Nord replacements");
    const Theme alternatePalettes[]{Theme::catppuccinLatte(), Theme::catppuccinFrappe(), Theme::catppuccinMacchiato(),
                                    Theme::catppuccinMocha(), Theme::draculaDark(), Theme::draculaLight(),
                                    Theme::tokyoNightDark(), Theme::tokyoNightLight(), Theme::nourElAinLight(),
                                    Theme::nourElAinDarkOcean()};
    for (const Theme& palette : alternatePalettes)
        check(palette.bg.isValid() && palette.card.isValid() && palette.text.isValid() &&
                  palette.accentPrimary.isValid() && palette.accentAmber.isValid() && palette.okDot.isValid() &&
                  palette.badDot.isValid(), "alternate theme palette has every UI semantic color");
    // scaled(24): عند 125% النتيجة 24*1.25 = 30 ، وعند 150% النتيجة 24*1.5 = 36.
    // وفي auto بنسيب Qt يتعامل مع الشاشات عالية الدقة فتفضل 24.
    const QString previousScale = ThemeManager::uiScaleMode();
    ThemeManager::setUiScaleMode("125");
    check(ThemeManager::scaled(24) == 30, "125% interface scale applies to logical dimensions");
    ThemeManager::setUiScaleMode("150");
    check(ThemeManager::scaled(24) == 36, "150% interface scale applies to logical dimensions");
    ThemeManager::setUiScaleMode("auto");
    check(ThemeManager::scaled(24) == 24, "Auto leaves native high-DPI scaling to Qt");
    ThemeManager::setUiScaleMode("100");
    // وكمان مقاس المعادلة المرسومة لازم يكبر في 150% عن 100%.
    LatexWidget scaledFormula;
    scaledFormula.setLatex("x^2 + y^2");
    scaledFormula.setPointSize(18);
    const QSize formulaAt100 = scaledFormula.sizeHint();
    ThemeManager::setUiScaleMode("150");
    const QSize formulaAt150 = scaledFormula.sizeHint();
    check(formulaAt150.width() > formulaAt100.width() && formulaAt150.height() > formulaAt100.height(),
          "rendered equation size follows the selected interface scale");
    ThemeManager::setUiScaleMode(previousScale);
    // =============================================================================
    // القسم 7: رسومات SVG
    // =============================================================================
    // المسارات اللي بتبدأ بـ ":/" معناها Qt Resources، يعني ملفات مدمجة جوه الـ exe.
    // لكل رسمة: بتفتح، مفيهاش خط DejaVu، فيها viewBox و geometricPrecision،
    // بتستخدم خطوط Inter و JetBrains Mono، وبترتسم بعد تطبيق الثيم.
    const QStringList diagramFiles = QDir(":/diagrams").entryList({"*.svg"}, QDir::Files);
    check(diagramFiles.size() == 14, "all setup-diagram SVG resources are embedded");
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
        // SVG صغير معمول مخصوص: width/height = 200x200 لكن viewBox = 200x100.
        // بنتأكد إن الخط بيتبدل، وإن التصدير PNG بعرض 400 بيطلع 400x200 (يتبع الـ viewBox).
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
    // =============================================================================
    // القسم 8: الخطوط والأيقونات واللوجو
    // =============================================================================
    ThemeManager::loadFonts();
    check(QFontDatabase::families().contains("Inter") && QFontDatabase::families().contains("JetBrains Mono"), "bundled fonts Inter + JetBrains Mono load");
    QFontDatabase fontDatabase;
    check(QFile::exists(":/fonts/Inter-SemiBold.otf") && fontDatabase.styles("Inter").contains("SemiBold") &&
              fontDatabase.weight("Inter", "SemiBold") == QFont::DemiBold,
          "bundled Inter SemiBold face is registered at weight 600");
    check(QFontDatabase::families().contains("Noto Sans Arabic"), "bundled Noto Sans Arabic fallback loads");
    check(QFile::exists(":/licenses/NotoSansArabic-OFL.txt"), "Noto Sans Arabic OFL license is embedded");
    for (const char* icon : {"layout-dashboard", "split", "focus", "triangle", "waves", "notebook-pen", "file-spreadsheet", "scan-line", "arrow-up-right", "sigma", "calculator", "ruler", "image", "download", "printer", "slit", "aperture", "phy104-optical-assistant", "settings"})
        check(!Icons::pixmap(icon, Qt::white, 18).isNull(), QString("icon exists: ") + icon);
    const QImage appLogo(QStringLiteral(":/icons/phy104-optical-assistant.png"));
    check(!appLogo.isNull() && appLogo.size() == QSize(512, 512) && appLogo.hasAlphaChannel(),
          "the selected app logo is embedded as a transparent 512 px icon");
    // أيقونات الجسيمات فيها placeholder اسمه __PARTICLE_COLOR__،
    // بنستبدله بلون حقيقي ونتأكد إن الـ SVG الناتج صالح.
    const auto particleSvgLoads = [](const QString& resourcePath) {
        QFile file(resourcePath);
        if (!file.open(QIODevice::ReadOnly)) return false;
        QByteArray svg = file.readAll();
        svg.replace("__PARTICLE_COLOR__", "#59c6ff");
        const QSvgRenderer renderer(svg);
        return renderer.isValid();
    };
    check(particleSvgLoads(QStringLiteral(":/icons/photon-particle.svg")) &&
              particleSvgLoads(QStringLiteral(":/icons/electron-particle.svg")),
          "photon and electron SVG sprites are valid for the moving-particle animation");

    // =============================================================================
    // القسم 9: تحويل الرياضيات المكتوبة بـ Unicode إلى LaTeX
    // =============================================================================
    // ---- readable unicode maths -> LaTeX (notes preview, formula reference) ----
    {
        // conv: اختصار لـ fromPlainMath. أمثلة على المتوقع:
        // n₁ تبقى n_{1} ، و θ تبقى \theta ، و 1/f تبقى \frac{1}{f} ، و cos² فيها ^{2}.
        // وأي نص هو أصلًا LaTeX لازم يفضل زي ما هو.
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
        // في الآخر: كل معادلة مرجعية بعد التحويل لازم تعدي validate.
        for (const char* f : {"n₁ sin θ₁ = n₂ sin θ₂", "θc = asin(n₂ / n₁)", "1/f = 1/dₒ + 1/dᵢ", "m = -dᵢ/dₒ = hᵢ/hₒ", "δ = i₁ + i₂ - A", "n = sin[(A+δmin)/2] / sin(A/2)", "β = λL/d  ·  yₘ = mλL/d", "I/I₀ = cos²(πdy/λL)", "s' > 0: real image", "|m| > 1"}) {
            QString err;
            check(LatexRenderer::validate(conv(f), &err), QString("reference formula renders: ") + f + " -> " + conv(f) + " " + err);
        }
    }

    // =============================================================================
    // القسم 10: تلوين كود Markdown (Syntax Highlighter)
    // =============================================================================
    // ---- Markdown highlighter follows the complete active theme palette ----
    {
        const Theme current = ThemeManager::instance().theme();
        const MarkdownPalette pal = MarkdownPalette::forCurrentTheme();
        check(pal.h1 == current.primaryText && pal.h2 == current.amberText && pal.h3 == current.limeText &&
                  pal.h4 == current.errorText && pal.math == current.aquaText && pal.bullet == current.text &&
                  pal.quote == current.mutedText && pal.dim == current.mutedText,
              "Markdown syntax roles come from the active theme, not a Gruvbox light/dark preset");
        // first: بتحلل سطر واحد وترجع قائمة "ranges"، كل range = (بداية، طول، تنسيق).
        // state حالة السطر اللي قبله (مثلًا لو إحنا جوه block).
        auto first = [&](const QString& line, int state = 0, int* out = nullptr) {
            int s = 0;
            const auto r = MarkdownHighlighter::analyze(line, state, out ? out : &s, pal);
            return r;
        };
        // H = (السطر، اللون المتوقع، حجم الخط). بنفحص العناوين من # لحد ####:
        // range واحد بيغطي السطر كله، باللون الصح، Bold، وبالحجم الصح.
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

        // mathColor: بترجع أجزاء السطر اللي اتلونت كمعادلة (لون math + خط JetBrains Mono)،
        // عشان نتأكد إن $...$ و $$...$$ بيتلونوا.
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

        // نحول لثيم فاتح ونتأكد إن كل ألوان Markdown مقروءة على 3 خلفيات،
        // وبعدين نرجع للثيم الغامق.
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

    // =============================================================================
    // القسم 11: عرض الدوال العكسية
    // =============================================================================
    // asin( تتعرض sin⁻¹( و acos( تتعرض cos⁻¹(. التغيير في العرض بس،
    // النص الأصلي بيفضل زي ما هو لأنه مفتاح الترجمة.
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

    // =============================================================================
    // القسم 12: زر التبديل ToggleBar
    // =============================================================================
    // ---- shared diagram toggle: native checkbox contract, focusability, and distinct paint states ----
    {
        ThemeManager::instance().apply(app, QStringLiteral("gruvbox-dark"));
        // بنعمل الزر، نعرضه (offscreen)، و processEvents تخلي Qt ينفذ الأحداث المعلقة.
        // grab() بتاخد "screenshot" للعنصر كصورة، وبنقارن الصور ببعض.
        ToggleBar toggle(QStringLiteral("Toggle preview"));
        toggle.setLayoutDirection(Qt::LeftToRight);
        toggle.resize(260, 44);
        toggle.setChecked(true);
        toggle.show();
        app.processEvents();
        const auto render = [&toggle] { return toggle.grab().toImage(); };
        const QImage restingOn = render();
        // بنحاكي دخول الماوس على الزر بإننا نبعت الحدث بإيدينا (sendEvent)،
        // وبعدين setDown(true) بتحاكي الضغط.
        QEnterEvent enter(QPointF(toggle.width() / 2.0, toggle.height() / 2.0),
                          QPointF(toggle.width() / 2.0, toggle.height() / 2.0),
                          QPointF(toggle.mapToGlobal(toggle.rect().center())));
        QApplication::sendEvent(&toggle, &enter);
        toggle.repaint(); // render immediately, before a later leave event can restore the resting state
        const Theme toggleTheme = ThemeManager::instance().theme();
        toggle.setDown(true);
        const QImage pressedOn = render();
        check(toggle.isCheckable() && toggle.focusPolicy() == Qt::StrongFocus,
              "ToggleBar retains native checkability and a keyboard focus policy");
        check(toggle.underMouse() && toggleTheme.accentPrimaryMark != toggleTheme.accentPrimaryHoverMark,
              "ToggleBar checked hover selects a distinct themed accent state");
        check(pressedOn != restingOn, "ToggleBar checked press uses a distinct themed paint state");
        toggle.setDown(false);
        toggle.setChecked(false);
        const QImage restingOff = render();
        check(restingOn != restingOff, "ToggleBar on and off states render differently");
        // خروج الماوس، وبعدين نتأكد إن الرسم في RTL (يمين لشمال) مختلف عن LTR.
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(&toggle, &leave);
        toggle.setChecked(true);
        toggle.setLayoutDirection(Qt::RightToLeft);
        const QImage rtlOn = render();
        check(restingOn != rtlOn, "ToggleBar mirrors its track and label placement in RTL");
        toggle.hide();
    }

    // =============================================================================
    // القسم 13: الترجمة العربية موجودة ومحملة
    // =============================================================================
    // ---- translation catalog ----
    // The catalog ships inside data/content.sqlite3 and is copied out at start-up; data_tests holds
    // it to the glossary, the placeholder and the marker rules. Here the UI needs only the proof
    // that the application sees it.
    {
        const QHash<QString, QString>& arabic = translationCatalog().arabic();
        check(!arabic.isEmpty(), "the Arabic catalog is copied out of the content database at start-up");
    }

    // =============================================================================
    // القسم 14: حقل الرقم + الـ slider (UnitField)
    // =============================================================================
    // QSlider بيشتغل بأعداد صحيحة (ticks) بس. من الأمثلة: tick = القيمة / الخطوة
    //    532 nm بخطوة 1   يبقى tick 532
    //    600.5 بخطوة 0.5  يبقى tick 1201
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
        // بنعد عدد مرات إطلاق signal اسمها edited (نظام signals/slots في Qt).
        int emissions = 0;
        QObject::connect(&after, &UnitField::edited, [&emissions] { ++emissions; });
        // The field keeps the precision it was given (one decimal here), and the slider's step
        // only ever raises it: a step must not be able to produce a digit the box cannot show.
        after.slider()->setValue(500);
        check(after.text() == QStringLiteral("500.0"), "dragging fills the box: " + after.text());
        check(emissions == 1, "a single move reports once, at once: " + QString::number(emissions));

        // A burst of moves is coalesced, but the last value is never dropped: wait for the window.
        // 60 حركة ورا بعض: المفروض تتجمع (throttling) في عدد قليل من الإشعارات،
        // والقيمة الأخيرة ماتضيعش. QEventLoop + QTimer = استنى 50ms والأحداث شغالة.
        for (int tick = 501; tick <= 560; ++tick) after.slider()->setValue(tick);
        QEventLoop loop;
        QTimer::singleShot(50, &loop, &QEventLoop::quit);
        loop.exec();
        check(after.text() == QStringLiteral("560.0"), "the last value of a burst survives: " + after.text());
        check(emissions >= 2 && emissions <= 4, "a burst is coalesced: " + QString::number(emissions));

        // A step finer than the field's own precision raises it, so no step value is rounded away.
        // خطوة أدق من دقة الحقل (0.5 مع 0 خانات عشرية) لازم تزود الخانات لخانة.
        UnitField fine(QStringLiteral("nm"));
        fine.setValue(600.0, 0);
        fine.setSlider(380.0, 780.0, 0.5, 1);
        fine.slider()->setValue(1201);                               // 600.5 -> a digit at 0 decimals
        check(fine.text() == QStringLiteral("600.5"), "a fine step raises the precision shown: " + fine.text());

        // A step that does not divide the range must not make an end unreachable.
        // خطوة 0.3 على مدى 0..1: القيم 0, 0.3, 0.6, 0.9 (الـ 1.0 مش من مضاعفات الخطوة).
        // الكود هنا بيفحص إن 0.9 (tick 3) يتوصلها، ومابيفحصش 1.0 نفسها.
        UnitField odd;
        odd.setSlider(0.0, 1.0, 0.3, 1);
        odd.setValue(0.9, 1);
        check(odd.slider() && odd.slider()->value() == 3, "the top of a stepped range is reachable");

        // A field with no range keeps its box and shows no slider.
        // حقل من غير مدى: الـ slider موجود داخليًا بس مخفي.
        UnitField plain;
        plain.setValue(4.0, 0);
        check(!plain.hasSlider(), "a field without a range shows no slider");
        QSlider* hidden = plain.findChild<QSlider*>(QStringLiteral("unitSlider"));
        check(hidden && hidden->isHidden(), "the unused slider stays hidden");
    }

    // =============================================================================
    // القسم 15: الرسوم البيانية (LineChart)
    // =============================================================================
    // Expanding يعني الرسم يتمدد ياخد المساحة المتاحة. والـ legend الافتراضي
    // مابيستخدمش خطوط ملونة إلا لو طلبنا ده صراحة.
    // ---- adaptive experiment plots ----
    {
        const LineChart chart;
        check(chart.sizePolicy().horizontalPolicy() == QSizePolicy::Expanding &&
              chart.sizePolicy().verticalPolicy() == QSizePolicy::Expanding,
              "line charts expand into the available experiment panel space");

        LineChart defaultLegend;
        defaultLegend.setLegend({QStringLiteral("Samples")}, QString());
        check(defaultLegend.legendItemColors().isEmpty() && !defaultLegend.legendUsesLineSwatches(),
              "chart legends keep their existing marker style unless colored line swatches are explicitly requested");

        const QList<QColor> curveColors{QColor(QStringLiteral("#d17a22")), QColor(QStringLiteral("#238a91"))};
        LineChart curveLegend;
        curveLegend.setLegend({QStringLiteral("Left side"), QStringLiteral("Right side")},
                              QString(), curveColors, true);
        check(curveLegend.legendItemColors() == curveColors && curveLegend.legendUsesLineSwatches(),
              "an opted-in curve legend retains each series color for its line swatch");
        curveLegend.resize(460, 220);
        QImage legendRaster(curveLegend.size(), QImage::Format_ARGB32_Premultiplied);
        legendRaster.fill(Qt::transparent);
        curveLegend.render(&legendRaster);
        // بنرسم الـ chart على صورة، وندور pixel pixel على لون كل منحنى،
        // بسماحية فرق 32 في كل قناة (عشان تنعيم الحواف anti-aliasing).
        const auto paintsLegendColor = [&](const QColor& color) {
            // Search the whole raster instead of pinning the assertion to the current legend offset;
            // font metrics and an x-axis title may move the row without changing the swatch.
            const auto closeChannel = [](int actual, int expected) { return std::abs(actual - expected) <= 32; };
            for (int y = 0; y < legendRaster.height(); ++y)
                for (int x = 0; x < legendRaster.width(); ++x) {
                    const QColor pixel = legendRaster.pixelColor(x, y);
                    if (closeChannel(pixel.red(), color.red()) && closeChannel(pixel.green(), color.green()) &&
                        closeChannel(pixel.blue(), color.blue())) return true;
                }
            return false;
        };
        check(paintsLegendColor(curveColors.at(0)) && paintsLegendColor(curveColors.at(1)),
              "each opt-in line swatch is painted in its corresponding curve color");
    }

    // =============================================================================
    // القسم 16: جدول مدى القيم لكل حقل
    // =============================================================================
    // lambda (الطول الموجي) من 380 لـ 780، وأي حقل مش في الجدول مالوش مدى،
    // و f (البعد البؤري) ممكن يكون سالب (عدسة مفرقة).
    // ---- the range table ----
    {
        const auto nm = sliderSpecFor(QStringLiteral("lambda"));
        check(nm && nm->minimum == 380.0 && nm->maximum == 780.0, "a wavelength is bounded to the visible band");
        check(!sliderSpecFor(QStringLiteral("notAField")), "an unlisted field has no range");
        const auto focal = sliderSpecFor(QStringLiteral("f"));
        check(focal && focal->minimum < 0.0 && focal->maximum > 0.0, "focal length can go negative");
    }

    // =============================================================================
    // النتيجة النهائية: exit code 0 = نجاح ، 1 = فشل (أدوات الـ CI بتعتمد على الرقم ده)
    // =============================================================================
    std::cout << "UI checks: " << (g_failures == 0 ? "passed" : "failed") << "\n";
    return g_failures == 0 ? 0 : 1;
}
