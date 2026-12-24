#include "SvgDiagramView.h"
#include "LanguageManager.h"
#include "ThemeManager.h"
#include "data/BundledContent.h"

#include <QApplication>
#include <QFile>
#include <QImage>
#include <QRegularExpression>
#include <QSizePolicy>
#include <QPainter>
#include <QSizeF>

#include <utility>

namespace phy104 {
namespace {

QString decodeXmlText(QString text) {
    text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    text.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    return text;
}

QString encodeXmlText(QString text) {
    text.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    text.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    text.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    return text;
}

QSizeF svgSize(const QSvgRenderer& renderer) {
    // The viewBox describes the vector geometry; intrinsic pixel dimensions may have
    // a different ratio and would otherwise stretch the drawing.
    QSizeF size = renderer.viewBoxF().size();
    if (size.width() <= 0 || size.height() <= 0) size = renderer.defaultSize();
    return size;
}

QString localizeSvgElements(QString source, const QString& tag, bool preserveInlineMarkup, bool catalogOnly = false) {
    const QRegularExpression element(QStringLiteral("(<%1\\b[^>]*>)(.*?)(</%1>)").arg(tag),
                                     QRegularExpression::DotMatchesEverythingOption);
    QString output;
    qsizetype copied = 0;
    auto matches = element.globalMatch(source);
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        output += source.mid(copied, match.capturedStart() - copied);
        const QString inner = match.captured(2);
        // Keep mathematical subscripts and inline SVG markup byte-for-byte. Their equations and notation are language-neutral.
        if (preserveInlineMarkup && inner.contains(QStringLiteral("<tspan"))) {
            output += match.captured();
        } else {
            const QString decoded = decodeXmlText(inner);
            if (catalogOnly) {
                const auto& catalog = translationCatalog().arabic();
                const auto translated = catalog.constFind(decoded);
                output += translated == catalog.constEnd()
                    ? match.captured()
                    : match.captured(1) + encodeXmlText(translated.value()) + match.captured(3);
            } else {
                const QString translated = LanguageManager::instance().text(decoded);
                output += translated == decoded ? match.captured()
                                                : match.captured(1) + encodeXmlText(translated) + match.captured(3);
            }
        }
        copied = match.capturedEnd();
    }
    output += source.mid(copied);
    return output;
}

QByteArray localizeSvgText(const QByteArray& svg) {
    if (!LanguageManager::instance().isArabic()) return svg;
    QString localized = QString::fromUtf8(svg);
    // Keep the image's accessible title and description in the selected language as well as its visible labels.
    localized = localizeSvgElements(std::move(localized), QStringLiteral("title"), false, true);
    localized = localizeSvgElements(std::move(localized), QStringLiteral("desc"), false, true);
    localized = localizeSvgElements(std::move(localized), QStringLiteral("text"), true);
    return localized.toUtf8();
}

} // namespace

SvgDiagramView::SvgDiagramView(QWidget* parent) : QWidget(parent) {
    setMinimumSize(0, 220);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { reload(); });
}

QByteArray SvgDiagramView::applyTheme(QByteArray svg) {
    ThemeManager::loadFonts();
    const Theme& t = ThemeManager::instance().theme();
    const std::pair<const char*, QColor> tokens[] = {
        // The diagram inks are derived colours: each clears 3:1 against the card the drawing sits on,
        // because a faint ray is a missing ray.
        {"@fg@", t.text},   {"@muted@", t.muted}, {"@red@", t.diagramRed}, {"@green@", t.diagramGreen},
        {"@yellow@", t.diagramYellow}, {"@orange@", t.diagramOrange}, {"@blue@", t.diagramBlue},
        {"@aqua@", t.diagramAqua},
        {"@card@", t.card}};
    for (const auto& [token, color] : tokens) svg.replace(token, color.name().toUtf8());

    // Keep bundled SVG typography consistent: preserve JetBrains Mono on formula elements and
    // normalize labels / legacy font stacks to Inter (with Noto Sans Arabic fallback in Arabic mode).
    QString normalized = QString::fromUtf8(svg);
    const QString labelFamily = LanguageManager::instance().isArabic()
        ? QStringLiteral("Inter, Noto Sans Arabic, sans-serif")
        : QStringLiteral("Inter, sans-serif");
    const QRegularExpression fontFamily(QStringLiteral("font-family\\s*=\\s*(['\\\"])([^'\\\"]*)\\1"));
    QString output;
    qsizetype copied = 0;
    auto matches = fontFamily.globalMatch(normalized);
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        output += normalized.mid(copied, match.capturedStart() - copied);
        const QString declared = match.captured(2);
        const QString target = declared.contains(QStringLiteral("JetBrains Mono"), Qt::CaseInsensitive)
            ? QStringLiteral("JetBrains Mono, monospace")
            : labelFamily;
        output += QStringLiteral("font-family=\"") + target + QStringLiteral("\"");
        copied = match.capturedEnd();
    }
    output += normalized.mid(copied);
    return output.toUtf8();
}

bool SvgDiagramView::load(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    m_path = path;
    m_template = file.readAll();
    reload();
    return m_renderer.isValid();
}

void SvgDiagramView::reload() {
    if (m_template.isEmpty()) return;
    m_loadedArabic = LanguageManager::instance().isArabic();
    m_renderer.load(applyTheme(localizeSvgText(m_template)));
    update();
}

void SvgDiagramView::paintEvent(QPaintEvent*) {
    if (!m_template.isEmpty() && m_loadedArabic != LanguageManager::instance().isArabic()) reload();
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    const Theme& t = ThemeManager::instance().theme();
    p.setPen(QPen(t.border, 1));
    p.setBrush(t.canvas);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
    if (!m_renderer.isValid()) return;

    const QSizeF native = svgSize(m_renderer);
    if (native.width() <= 0 || native.height() <= 0) return;
    const QRectF area = QRectF(rect()).adjusted(10, 10, -10, -10);
    const qreal scale = qMin(area.width() / native.width(), area.height() / native.height());
    const QSizeF size = native * scale;
    m_renderer.render(&p, QRectF(area.center().x() - size.width() / 2, area.center().y() - size.height() / 2,
                                 size.width(), size.height()));
}

bool SvgDiagramView::exportPng(const QString& fileName, int widthPixels) const {
    if (!m_renderer.isValid() || widthPixels <= 0) return false;
    const QSizeF native = svgSize(m_renderer);
    if (native.width() <= 0 || native.height() <= 0) return false;
    const int height = qMax(1, qRound(widthPixels * native.height() / native.width()));
    QImage image(widthPixels, height, QImage::Format_ARGB32);
    image.fill(ThemeManager::instance().theme().canvas);          // opaque, readable background
    QPainter p(&image);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    QSvgRenderer renderer(applyTheme(localizeSvgText(m_template))); // fresh renderer: render() is const-unfriendly
    renderer.render(&p, QRectF(0, 0, widthPixels, height));
    p.end();
    return image.save(fileName, "PNG");
}

} // namespace phy104
