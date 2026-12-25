// ============================================================================
// ملف التنفيذ الخاص باللوحات والمخططات البيانية (Plots.cpp)
// يوفّر هذا الملف الكلاسين الأساسيين للرسم في المشروع:
//   1. GridCanvas : اللوحة الأساسية للرسوم التخطيطية الفيزيائية (مع دعم الشبكة،
//                   والسحب التفاعلي، وحركة النبضات عبر canvasAnimationPhase).
//   2. LineChart  : المخطط البياني الخطي العام (يدعم المحاور، الأشرطة الخطأ،
//                   وسيلة الإيضاح الملتفة، القراءة التفاعلية عند التمرير،
//                   وعزل النصوص اللاتينية/الرياضية داخل النصوص العربية).
// ============================================================================

#include "Plots.h"
#include "LanguageManager.h"
#include "ThemeManager.h"

#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSizePolicy>

#include <algorithm>
#include <cmath>

namespace phy104 {
namespace {
// جلب النص المترجم حسب اللغة الحالية
QString displayText(const QString& source) {
    return LanguageManager::instance().text(source);
}

// التفاف النص (Word Wrap) ليلائم العرض الأقصى المتاح (maxWidth)
QStringList wrapText(const QFontMetricsF& metrics, const QString& source, int maxWidth) {
    const QString normalized = source.simplified();
    if (normalized.isEmpty()) return {};
    const int width = std::max(1, maxWidth);
    QStringList lines;
    QString current;
    const QStringList words = normalized.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString& word : words) {
        const QString candidate = current.isEmpty() ? word : current + QLatin1Char(' ') + word;
        if (metrics.horizontalAdvance(candidate) <= width) {
            current = candidate;
            continue;
        }
        if (!current.isEmpty()) {
            lines << current;
            current.clear();
        }
        if (metrics.horizontalAdvance(word) <= width) {
            current = word;
            continue;
        }
        // إذا كانت الكلمة الواحدة أطول من السطر، يتم تقسيمها على مستوى الحروف
        QString chunk;
        for (const QChar ch : word) {
            if (!chunk.isEmpty() && metrics.horizontalAdvance(chunk + ch) > width) {
                lines << chunk;
                chunk.clear();
            }
            chunk += ch;
        }
        current = chunk;
    }
    if (!current.isEmpty()) lines << current;
    return lines;
}

// رسم النص مع عزل المقاطع اللاتينية والرياضية (LRI ... PDI) عند وجود حروف عربية
// لضمان عدم اختلال ترتيب الرموز والأرقام في واجهة RTL
void drawIsolatedText(QPainter& painter, const QPointF& baseline, const QString& value) {
    bool containsArabic = false;
    for (const QChar ch : value) {
        const ushort code = ch.unicode();
        if ((code >= 0x0600 && code <= 0x08FF) || (code >= 0xFB50 && code <= 0xFEFF)) {
            containsArabic = true;
            break;
        }
    }
    if (containsArabic) {
        QString isolated;
        bool inLtrRun = false;
        for (const QChar ch : value) {
            const ushort code = ch.unicode();
            const bool isArabic = (code >= 0x0600 && code <= 0x08FF) || (code >= 0xFB50 && code <= 0xFEFF);
            if (!isArabic && !inLtrRun) {
                isolated.append(QChar(ushort(0x2066))); // LRI: بدء عزل مقطع من اليسار لليمين
                inLtrRun = true;
            } else if (isArabic && inLtrRun) {
                isolated.append(QChar(ushort(0x2069))); // PDI: إنهاء العزل
                inLtrRun = false;
            }
            isolated.append(ch);
        }
        if (inLtrRun) isolated.append(QChar(ushort(0x2069)));
        painter.drawText(baseline, isolated);
        return;
    }
    // إذا كان النص لا يحتوي على عربية، يُرسم قسراً باتجاه LTR
    const QFontMetricsF fm(painter.font());
    const QRectF bounds(baseline.x(), baseline.y() - fm.ascent(), fm.horizontalAdvance(value) + 2.0, fm.height() + 1.0);
    painter.drawText(bounds, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine | Qt::TextForceLeftToRight, value);
}
} // namespace

// ============================================================================
// GridCanvas : اللوحة الأساسية للرسوم التخطيطية
// ============================================================================
GridCanvas::GridCanvas(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAttribute(Qt::WA_OpaquePaintEvent);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { update(); });
}

// تتبع أحداث الماوس لإطلاق الإشارة interactiveItemMoved() فقط عند انتهاء سحب فعلي لعنصر تفاعلي
bool GridCanvas::event(QEvent* event) {
    if (!m_itemMoveFeedbackEnabled) return QWidget::event(event);

    const QEvent::Type type = event->type();
    const bool mouseEvent = type == QEvent::MouseButtonPress || type == QEvent::MouseMove ||
                            type == QEvent::MouseButtonRelease;
    if (!mouseEvent && type != QEvent::UngrabMouse) return QWidget::event(event);

    const auto* mouse = mouseEvent ? static_cast<QMouseEvent*>(event) : nullptr;
    const bool completedItemDrag = mouse && type == QEvent::MouseButtonRelease &&
        mouse->button() == Qt::LeftButton && m_trackingItemDrag &&
        (m_itemDragMoved || (mouse->position() - m_itemDragStart).manhattanLength() >= 4.0);

    // يُسمح للكلاس الفرعي بمعالجة الحدث أولاً؛ فقط مقابض السحب الحقيقية تقبل حدث الضغط
    const bool handled = QWidget::event(event);

    if (type == QEvent::MouseButtonPress && mouse && mouse->button() == Qt::LeftButton && event->isAccepted()) {
        m_trackingItemDrag = true;
        m_itemDragMoved = false;
        m_itemDragStart = mouse->position();
    } else if (type == QEvent::MouseMove && mouse && m_trackingItemDrag &&
               (mouse->position() - m_itemDragStart).manhattanLength() >= 4.0) {
        m_itemDragMoved = true;
    } else if (type == QEvent::MouseButtonRelease && mouse && mouse->button() == Qt::LeftButton) {
        m_trackingItemDrag = false;
        m_itemDragMoved = false;
        if (completedItemDrag && event->isAccepted()) emit interactiveItemMoved();
    } else if (type == QEvent::UngrabMouse) {
        m_trackingItemDrag = false;
        m_itemDragMoved = false;
    }
    return handled;
}

void GridCanvas::paintEvent(QPaintEvent*) {
    const Theme& t = ThemeManager::instance().theme();
    QPainter p(this);
    if (m_antialiased)
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    p.fillRect(rect(), t.canvas);

    // رسم شبكة الخلفية (خطوط فرعية كل 24px، وخطوط رئيسية كل 120px) عند تفعيلها
    if (m_backgroundGrid) {
        constexpr int minorSpacing = 24;
        constexpr int majorSpacing = minorSpacing * 5;
        QPainterPath minorLines, majorLines;
        for (int x = minorSpacing; x < width(); x += minorSpacing) {
            QPainterPath& path = (x % majorSpacing == 0) ? majorLines : minorLines;
            path.moveTo(x + 0.5, 0);
            path.lineTo(x + 0.5, height());
        }
        for (int y = minorSpacing; y < height(); y += minorSpacing) {
            QPainterPath& path = (y % majorSpacing == 0) ? majorLines : minorLines;
            path.moveTo(0, y + 0.5);
            path.lineTo(width(), y + 0.5);
        }
        QColor minor = t.canvasGrid;
        minor.setAlpha(t.dark ? 92 : 112);
        QColor major = t.canvasGrid;
        major.setAlpha(t.dark ? 145 : 160);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(minor, 0.8));
        p.drawPath(minorLines);
        p.setPen(QPen(major, 1.0));
        p.drawPath(majorLines);
    }

    const QRectF area(rect());
    p.save();
    p.setClipRect(area, Qt::IntersectClip);
    canvasAnimationPhase() = m_animationPhase;   // نشر طور الحركة لتقرأه دوال الرسم المشتركة
    paintDiagram(p, area);
    canvasAnimationPhase() = 0.0;
    p.restore();
}

// ============================================================================
// LineChart : المخطط البياني الخطي
// ============================================================================
LineChart::LineChart(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumHeight(132);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { update(); });
}

void LineChart::setAxes(double xMin, double xMax, int xTicks, int xDecimals, const QString& xLabel,
                        double yMin, double yMax, int yTicks, int yDecimals, const QString& yLabel) {
    m_xMin = xMin; m_xMax = xMax; m_xTicks = xTicks; m_xDec = xDecimals; m_xLabel = xLabel;
    m_yMin = yMin; m_yMax = yMax; m_yTicks = yTicks; m_yDec = yDecimals; m_yLabel = yLabel;
    update();
}

void LineChart::setLegend(const QStringList& items, const QString& caption,
                          const QList<QColor>& itemColors, bool lineSwatches) {
    m_legend = items;
    m_caption = caption;
    m_legendColors = itemColors;
    m_legendLineSwatches = lineSwatches;
    update();
}

void LineChart::setMarkerX(double x, bool enabled) {
    m_markerX = x;
    m_hasMarker = enabled;
    update();
}

void LineChart::setAnnotations(const QList<ChartVLine>& v, const QList<ChartHLine>& hl, const QList<ChartRegion>& r, const QList<ChartPoint>& p) {
    m_vlines = v; m_hlines = hl; m_regions = r; m_points = p;
    update();
}

// حساب مستطيل منطقة الرسم الفعلي بعد استقطاع مساحات العناوين ووسيلة الإيضاح الملتفة
QRectF LineChart::plotRect() const {
    QFont mono(ThemeManager::monoFont());
    mono.setPixelSize(ThemeManager::scaled(9));
    const QFontMetricsF fm(mono);
    const double plotWidth = std::max(1.0, double(width() - 64));
    const double legendWidth = std::max(1.0, double(width()) - 56.0);
    int legendLineCount = 0;
    auto countLines = [&](const QString& source) {
        if (source.isEmpty()) return;
        const QStringList wrappedLines = wrapText(
            fm, displayText(source), std::max(1, static_cast<int>(std::floor(legendWidth - 24.0))));
        legendLineCount += static_cast<int>(wrappedLines.size());
    };
    for (const QString& item : m_legend) countLines(item);
    if (!m_caption.isEmpty()) {
        const QStringList wrappedLines = wrapText(
            fm, displayText(m_caption), std::max(1, static_cast<int>(std::floor(legendWidth))));
        legendLineCount += static_cast<int>(wrappedLines.size());
    }
    const QStringList yLabelLines = wrapText(fm, displayText(m_yLabel), std::max(1, width() - 16));
    const QStringList xLabelLines = wrapText(fm, displayText(m_xLabel), static_cast<int>(std::floor(plotWidth)));
    const int lineHeight = std::max(12, static_cast<int>(std::ceil(fm.height())) + 2);
    const int xLineCount = std::max(1, static_cast<int>(xLabelLines.size()));
    const int lowerReserve = legendLineCount > 0
        ? 54 + (xLineCount + legendLineCount - 2) * lineHeight
        : 42 + (xLineCount - 1) * lineHeight;
    const int plotTop = 12 + std::max(1, static_cast<int>(yLabelLines.size())) * lineHeight;
    return QRectF(46, plotTop,
                  std::max(1.0, static_cast<double>(width() - 64)),
                  std::max(1.0, static_cast<double>(height() - plotTop - lowerReserve)));
}

// استيفاء خطي (Linear Interpolation) للحصول على قيمة y عند موضع x على أول سلسلة خطية
bool LineChart::sampleAt(double x, double* y) const {
    if (!y || !std::isfinite(x) || m_xMax <= m_xMin) return false;
    for (const ChartSeries& series : m_series) {
        if (!series.line || series.points.size() < 2) continue;
        for (qsizetype i = 1; i < series.points.size(); ++i) {
            const QPointF& a = series.points[i - 1];
            const QPointF& b = series.points[i];
            if (!std::isfinite(a.x()) || !std::isfinite(a.y()) || !std::isfinite(b.x()) || !std::isfinite(b.y())) continue;
            const double low = std::min(a.x(), b.x()), high = std::max(a.x(), b.x());
            if (x < low || x > high || a.x() == b.x()) continue;
            const double fraction = (x - a.x()) / (b.x() - a.x());
            const double sample = a.y() + fraction * (b.y() - a.y());
            if (!std::isfinite(sample)) return false;
            *y = sample;
            return true;
        }
    }
    return false;
}

void LineChart::mouseMoveEvent(QMouseEvent* event) {
    if (m_readoutEnabled && plotRect().contains(event->position()) && m_xMax > m_xMin) {
        const QRectF plot = plotRect();
        const double x = m_xMin + (event->position().x() - plot.left()) / plot.width() * (m_xMax - m_xMin);
        double y = 0.0;
        m_hoverValid = sampleAt(x, &y);
        if (m_hoverValid) {
            m_hoverX = x;
            m_hoverY = y;
            emit readoutChanged(x, y, true);
        } else {
            emit readoutChanged(0.0, 0.0, false);
        }
        update();
        event->accept();
        return;
    }
    if (m_hoverValid) {
        m_hoverValid = false;
        emit readoutChanged(0.0, 0.0, false);
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void LineChart::mousePressEvent(QMouseEvent* event) {
    const QRectF plot = plotRect();
    if (m_readoutEnabled && event->button() == Qt::LeftButton && plot.contains(event->position()) && m_xMax > m_xMin) {
        const double x = m_xMin + (event->position().x() - plot.left()) / plot.width() * (m_xMax - m_xMin);
        double y = 0.0;
        if (sampleAt(x, &y)) emit pointClicked(x, y);
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void LineChart::leaveEvent(QEvent* event) {
    if (m_hoverValid) {
        m_hoverValid = false;
        emit readoutChanged(0.0, 0.0, false);
        update();
    }
    QWidget::leaveEvent(event);
}

void LineChart::paintEvent(QPaintEvent*) {
    const Theme& t = ThemeManager::instance().theme();
    QPainter p(this);
    if (m_antialiased)
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.fillRect(rect(), t.canvas);

    QFont mono(ThemeManager::monoFont());
    mono.setPixelSize(ThemeManager::scaled(9));
    p.setFont(mono);
    const QFontMetricsF fm(mono);

    const double plotWidth = std::max(1.0, double(width() - 64));
    const double legendLeft = 46.0;
    const double legendWidth = std::max(1.0, double(width()) - legendLeft - 10.0);
    struct LegendDrawItem {
        QStringList lines;
        QColor color;
        bool swatch = false;
        bool lineSwatch = false;
    };
    QList<LegendDrawItem> legendItems;
    int legendLineCount = 0;
    auto addLegendItem = [&](const QString& source, bool swatch, const QColor& color, bool lineSwatch) {
        if (source.isEmpty()) return;
        const int textWidth = std::max(1, static_cast<int>(std::floor(legendWidth - (swatch ? 24.0 : 0.0))));
        QStringList lines = wrapText(fm, displayText(source), textWidth);
        if (lines.isEmpty()) return;
        legendLineCount += static_cast<int>(lines.size());
        legendItems.push_back({lines, color, swatch, lineSwatch});
    };
    for (int i = 0; i < m_legend.size(); ++i) {
        const QColor color = i < m_legendColors.size() ? m_legendColors.at(i) : QColor();
        addLegendItem(m_legend.at(i), true, color, m_legendLineSwatches);
    }
    addLegendItem(m_caption, false, QColor(), false);

    const QStringList yLabelLines = wrapText(fm, displayText(m_yLabel), std::max(1, width() - 16));
    const QStringList xLabelLines = wrapText(fm, displayText(m_xLabel), static_cast<int>(std::floor(plotWidth)));
    const int lineHeight = std::max(12, static_cast<int>(std::ceil(fm.height())) + 2);
    const int xLineCount = std::max(1, static_cast<int>(xLabelLines.size()));
    const int lowerReserve = legendLineCount > 0
        ? 66 + (xLineCount + legendLineCount - 2) * lineHeight
        : 42 + (xLineCount - 1) * lineHeight;
    bool hasTopVLineLabel = false;
    for (const ChartVLine& v : m_vlines) {
        if (!v.label.isEmpty() && v.labelAtTop) { hasTopVLineLabel = true; break; }
    }
    const int plotTop = 12 + std::max(1, static_cast<int>(yLabelLines.size())) * lineHeight +
                        (hasTopVLineLabel ? lineHeight : 0);
    const QRectF plot(46, plotTop,
                      std::max(1.0, static_cast<double>(width() - 64)),
                      std::max(1.0, static_cast<double>(height() - plotTop - lowerReserve)));
    // دوال التحويل من إحداثيات البيانات إلى إحداثيات البكسل
    auto X = [&](double x) { return plot.left() + (x - m_xMin) / (m_xMax - m_xMin) * plot.width(); };
    auto Y = [&](double y) { return plot.bottom() - (y - m_yMin) / (m_yMax - m_yMin) * plot.height(); };

    // رسم عناوين المحورين Y و X
    p.setPen(t.muted);
    for (int i = 0; i < yLabelLines.size(); ++i)
        drawIsolatedText(p, QPointF(8, 14 + i * lineHeight), yLabelLines[i]);
    for (int i = 0; i < xLabelLines.size(); ++i) {
        const QString& line = xLabelLines[i];
        drawIsolatedText(p, QPointF(plot.right() - fm.horizontalAdvance(line), plot.bottom() + 30 + i * lineHeight), line);
    }

    // رسم المناطق المظللة (خلف البيانات)
    for (const ChartRegion& r : m_regions) {
        QColor fill = r.color.isValid() ? r.color : t.amber;
        fill.setAlpha(34);
        p.fillRect(QRectF(X(r.x0), plot.top(), X(r.x1) - X(r.x0), plot.height()), fill);
        if (!r.label.isEmpty()) {
            p.setPen(r.color.isValid() ? r.color : t.amber);
            drawIsolatedText(p, QPointF(X(r.x0) + 8, plot.top() + 28), displayText(r.label));
        }
    }

    // رسم تدريجات المحورين مع تقليص العدد تلقائياً (stride) لمنع تداخل الأرقام
    p.setPen(QPen(t.border, 1));
    const int xDivisions = std::max(1, m_xTicks);
    double widestXTick = 1.0;
    for (int i = 0; i <= xDivisions; ++i) {
        const double value = m_xMin + (m_xMax - m_xMin) * i / xDivisions;
        widestXTick = std::max(widestXTick, fm.horizontalAdvance(QString::number(value, 'f', m_xDec)));
    }
    const int xLabelSlots = std::max(1, static_cast<int>(plot.width() / (widestXTick + 8.0)));
    const int xStride = std::max(1, static_cast<int>(std::ceil(double(xDivisions) / xLabelSlots)));
    for (int i = 0; i <= xDivisions; ++i) {
        if (i % xStride != 0 && i != xDivisions) continue;
        const double value = m_xMin + (m_xMax - m_xMin) * i / xDivisions;
        p.setPen(t.canvasTick);
        const QString label = QString::number(value, 'f', m_xDec);
        drawIsolatedText(p, QPointF(X(value) - fm.horizontalAdvance(label) / 2.0, plot.bottom() + 14), label);
    }
    const int yDivisions = std::max(1, m_yTicks);
    const int yLabelSlots = std::max(1, static_cast<int>(plot.height() / (fm.height() + 4.0)));
    const int yStride = std::max(1, static_cast<int>(std::ceil(double(yDivisions) / yLabelSlots)));
    for (int i = 0; i <= yDivisions; ++i) {
        if (i % yStride != 0 && i != yDivisions) continue;
        const double value = m_yMin + (m_yMax - m_yMin) * i / yDivisions;
        p.setPen(t.canvasTick);
        const QString label = QString::number(value, 'f', m_yDec);
        drawIsolatedText(p, QPointF(plot.left() - 6 - fm.horizontalAdvance(label), Y(value) + 3), label);
    }

    // شبكة المخطط البياني الخلفية (5 تقسيمات فرعية لكل تدريج رئيسي)
    if (m_backgroundGrid) {
        constexpr int subdivisionsPerTick = 5;
        const int xSubdivisions = xDivisions * subdivisionsPerTick;
        const int ySubdivisions = yDivisions * subdivisionsPerTick;
        QPainterPath minorGrid, majorGrid;
        for (int i = 1; i < xSubdivisions; ++i) {
            const qreal x = plot.left() + plot.width() * i / xSubdivisions;
            QPainterPath& path = (i % subdivisionsPerTick == 0) ? majorGrid : minorGrid;
            path.moveTo(x + 0.5, plot.top());
            path.lineTo(x + 0.5, plot.bottom());
        }
        for (int i = 1; i < ySubdivisions; ++i) {
            const qreal y = plot.top() + plot.height() * i / ySubdivisions;
            QPainterPath& path = (i % subdivisionsPerTick == 0) ? majorGrid : minorGrid;
            path.moveTo(plot.left(), y + 0.5);
            path.lineTo(plot.right(), y + 0.5);
        }
        QColor minorColor = t.canvasGrid;
        minorColor.setAlpha(t.dark ? 58 : 78);
        QColor majorColor = t.canvasGrid;
        majorColor.setAlpha(t.dark ? 106 : 128);
        p.setPen(QPen(minorColor, 0.8));
        p.drawPath(minorGrid);
        p.setPen(QPen(majorColor, 1.0));
        p.drawPath(majorGrid);
    }
    p.setPen(QPen(t.border, 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(plot);

    // رسم المحتوى داخل حدود المخطط (مقصوص بـ setClipRect)
    p.save();
    p.setClipRect(plot.adjusted(-2, -2, 2, 2));
    if (m_hasMarker) {
        p.setPen(QPen(t.dim, 1, Qt::DotLine));
        p.drawLine(QPointF(X(m_markerX), plot.top()), QPointF(X(m_markerX), plot.bottom()));
    }
    for (const ChartHLine& h : m_hlines) {
        p.setPen(QPen(h.color.isValid() ? h.color : t.dim, 1, Qt::DashLine));
        p.drawLine(QPointF(plot.left(), Y(h.y)), QPointF(plot.right(), Y(h.y)));
        p.setPen(t.muted);
        const QString label = displayText(h.label);
        drawIsolatedText(p, QPointF(plot.right() - 8 - fm.horizontalAdvance(label), Y(h.y) - 6), label);
    }
    for (const ChartVLine& v : m_vlines) {
        p.setPen(QPen(v.color.isValid() ? v.color : t.text, 1.4, Qt::DashLine));
        p.drawLine(QPointF(X(v.x), plot.top()), QPointF(X(v.x), plot.bottom()));
    }
    // رسم سلاسل البيانات (المنحنيات، أشرطة عدم اليقين ±1σ، والنقاط)
    for (const ChartSeries& s : m_series) {
        if (s.points.isEmpty()) continue;
        if (s.line) {
            QPolygonF poly;
            for (const QPointF& pt : s.points) poly << QPointF(X(pt.x()), Y(pt.y()));
            p.setPen(QPen(s.color.isValid() ? s.color : t.amber, 1.8));
            p.drawPolyline(poly);
        }
        if (!s.xUncertainties.isEmpty() || !s.yUncertainties.isEmpty()) {
            QColor errorColor = s.color.isValid() ? s.color : (s.markers ? t.sage : t.amber);
            errorColor.setAlpha(210);
            p.setPen(QPen(errorColor, 1.0));
            p.setBrush(Qt::NoBrush);
            for (qsizetype i = 0; i < s.points.size(); ++i) {
                const QPointF& point = s.points[i];
                const double xSigma = i < s.xUncertainties.size() ? s.xUncertainties[i] : 0.0;
                const double ySigma = i < s.yUncertainties.size() ? s.yUncertainties[i] : 0.0;
                if (std::isfinite(xSigma) && xSigma > 0.0) {
                    const double left = X(point.x() - xSigma), right = X(point.x() + xSigma), y = Y(point.y());
                    p.drawLine(QPointF(left, y), QPointF(right, y));
                    p.drawLine(QPointF(left, y - 3), QPointF(left, y + 3));
                    p.drawLine(QPointF(right, y - 3), QPointF(right, y + 3));
                }
                if (std::isfinite(ySigma) && ySigma > 0.0) {
                    const double top = Y(point.y() + ySigma), bottom = Y(point.y() - ySigma), x = X(point.x());
                    p.drawLine(QPointF(x, top), QPointF(x, bottom));
                    p.drawLine(QPointF(x - 3, top), QPointF(x + 3, top));
                    p.drawLine(QPointF(x - 3, bottom), QPointF(x + 3, bottom));
                }
            }
        }
        if (s.markers) {
            p.setPen(Qt::NoPen);
            p.setBrush(s.color.isValid() ? s.color : t.sage);
            for (const QPointF& pt : s.points) p.drawEllipse(QPointF(X(pt.x()), Y(pt.y())), 2.6, 2.6);
        }
    }
    p.restore();

    // مؤشر التقاطع التفاعلي (Crosshair) عند تمرير الفأرة فوق المنحنى
    if (m_readoutEnabled && m_hoverValid) {
        p.save();
        p.setClipRect(plot.adjusted(-2, -2, 2, 2));
        p.setPen(QPen(t.text, 1, Qt::DashLine));
        p.drawLine(QPointF(X(m_hoverX), plot.top()), QPointF(X(m_hoverX), plot.bottom()));
        p.drawLine(QPointF(plot.left(), Y(m_hoverY)), QPointF(plot.right(), Y(m_hoverY)));
        p.setBrush(t.text);
        p.drawEllipse(QPointF(X(m_hoverX), Y(m_hoverY)), 3.2, 3.2);
        p.restore();
    }

    // رسم عناوين الخطوط الرأسية خارج حدود القص (clip) حتى لا تُقطع
    for (const ChartVLine& v : m_vlines) {
        if (v.label.isEmpty()) continue;
        p.setPen(v.color.isValid() ? v.color : t.text);
        const QString label = displayText(v.label);
        const double lw = fm.horizontalAdvance(label);
        drawIsolatedText(p, QPointF(std::min(plot.right() - lw, std::max(plot.left(), X(v.x) - lw / 2)), v.labelAtTop ? plot.top() - 6 : plot.bottom() - 18), label);
    }

    // رسم النقاط المميزة مع أشرطة الخطأ وخطوط التقاطع الخاصة بها
    for (const ChartPoint& pt : m_points) {
        const QColor col = pt.color.isValid() ? pt.color : t.sage;
        if (pt.xUncertainty > 0.0 || pt.yUncertainty > 0.0) {
            p.save();
            p.setClipRect(plot.adjusted(-2, -2, 2, 2));
            p.setPen(QPen(col, 1.1));
            if (std::isfinite(pt.xUncertainty) && pt.xUncertainty > 0.0) {
                const double left = X(pt.x - pt.xUncertainty), right = X(pt.x + pt.xUncertainty), y = Y(pt.y);
                p.drawLine(QPointF(left, y), QPointF(right, y));
                p.drawLine(QPointF(left, y - 3), QPointF(left, y + 3));
                p.drawLine(QPointF(right, y - 3), QPointF(right, y + 3));
            }
            if (std::isfinite(pt.yUncertainty) && pt.yUncertainty > 0.0) {
                const double top = Y(pt.y + pt.yUncertainty), bottom = Y(pt.y - pt.yUncertainty), x = X(pt.x);
                p.drawLine(QPointF(x, top), QPointF(x, bottom));
                p.drawLine(QPointF(x - 3, top), QPointF(x + 3, top));
                p.drawLine(QPointF(x - 3, bottom), QPointF(x + 3, bottom));
            }
            p.restore();
        }
        if (pt.crosshair) {
            p.setPen(QPen(t.dim, 1, Qt::DashLine));
            p.drawLine(QPointF(X(pt.x), Y(pt.y)), QPointF(X(pt.x), plot.bottom()));
            p.drawLine(QPointF(plot.left(), Y(pt.y)), QPointF(X(pt.x), Y(pt.y)));
        }
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        p.drawEllipse(QPointF(X(pt.x), Y(pt.y)), 4, 4);
        if (!pt.label.isEmpty()) {
            p.setPen(t.text);
            QString label = displayText(pt.label);
            const double availableWidth = std::max(0.0, plot.width() - 12.0);
            if (fm.horizontalAdvance(label) > availableWidth && availableWidth > 0.0) {
                qsizetype characters = label.size();
                while (characters > 0 &&
                       fm.horizontalAdvance(label.left(characters) + QStringLiteral("…")) > availableWidth)
                    --characters;
                label = label.left(characters) + QStringLiteral("…");
            }
            const double labelWidth = fm.horizontalAdvance(label);
            if (labelWidth <= availableWidth) {
                const double minimumX = plot.left() + 4.0;
                const double maximumX = std::max(minimumX, plot.right() - labelWidth - 4.0);
                const double rightCandidate = X(pt.x) + 10.0;
                const double preferredX = rightCandidate + labelWidth <= plot.right() - 4.0
                    ? rightCandidate : X(pt.x) - labelWidth - 10.0;
                const double labelX = std::clamp(preferredX, minimumX, maximumX);
                drawIsolatedText(p, QPointF(labelX, Y(pt.y) - 8), label);
            }
        }
    }

    // رسم عناصر وسيلة الإيضاح (Legend) في صفوف ملتفة أسفل عنوان محور X
    double legendY = plot.bottom() + 30 + (xLineCount - 1) * lineHeight + 24;
    for (const LegendDrawItem& item : legendItems) {
        for (int line = 0; line < item.lines.size(); ++line) {
            if (item.swatch && line == 0) {
                if (item.lineSwatch) {
                    const QColor color = item.color.isValid() ? item.color : t.sage;
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap));
                    p.drawLine(QPointF(legendLeft + 1.0, legendY - 3.0),
                               QPointF(legendLeft + 13.0, legendY - 3.0));
                } else {
                    p.setPen(Qt::NoPen);
                    p.setBrush(t.sage);
                    p.drawEllipse(QPointF(legendLeft + 3.0, legendY - 3.0), 3.0, 3.0);
                }
            }
            p.setPen(t.muted);
            const double indent = item.swatch
                ? (line == 0 ? (item.lineSwatch ? 18.0 : 12.0) : 24.0)
                : 0.0;
            drawIsolatedText(p, QPointF(legendLeft + indent, legendY), item.lines[line]);
            legendY += lineHeight;
        }
    }
}

} // namespace phy104
