#include "OpticsCanvases.h"
#include "ExperimentReports.h"
#include "NumberFormat.h"
#include "ThickLens.h"
#include "PhysicsCalculator.h"
#include "Spectrum.h"
#include "LanguageManager.h"
#include "ThemeManager.h"

#include <QEvent>
#include <QFontMetricsF>
#include <QImage>
#include <functional>
#include <limits>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <optional>

namespace phy104 {
namespace ER = ExperimentReports;
namespace PC = PhysicsCalculator;
namespace WE = WaveExperiments;
namespace TL = ThickLens;
namespace {

constexpr double kDeg = std::numbers::pi / 180.0;
constexpr double kMichelsonPixelsPerUm = 10.0;
const Theme& th() { return ThemeManager::instance().theme(); }

QFont monoFont(int px, bool bold = false) {
    QFont f(ThemeManager::monoFont());
    f.setPixelSize(px);
    f.setBold(bold);
    return f;
}

/// Text anchored at `pos`: Qt::AlignLeft / AlignRight / AlignHCenter, vertically centred.
/// A caller that assembled the string from parts it translated itself passes translated = true,
/// so that the joined text is not looked up a second time.
void text(QPainter& p, QPointF pos, const QString& s, const QColor& c, int px = 10, Qt::Alignment a = Qt::AlignLeft,
          bool bold = false, bool translated = false) {
    const QString display = translated ? s : LanguageManager::instance().text(s);
    const QFont f = monoFont(px, bold);
    const QFontMetricsF fm(f);
    const double w = fm.horizontalAdvance(display);
    double x = pos.x();
    if (a & Qt::AlignRight) x -= w; else if (a & Qt::AlignHCenter) x -= w / 2;
    p.setFont(f);
    p.setPen(c);
    p.drawText(QPointF(x, pos.y() + fm.ascent() / 2 - 1), display);
}


/// Like text(), but the glyphs sit on a canvas-coloured plate so a label that crosses rays or
/// gridlines stays readable where it lands.
void platedText(QPainter& p, QPointF pos, const QString& s, const QColor& c, int px = 10, Qt::Alignment a = Qt::AlignLeft,
                bool bold = false, bool translated = false) {
    const QString display = translated ? s : LanguageManager::instance().text(s);
    const QFont f = monoFont(px, bold);
    const QFontMetricsF metrics(f);
    const double w = metrics.horizontalAdvance(display);
    double x = pos.x();
    if (a & Qt::AlignRight) x -= w; else if (a & Qt::AlignHCenter) x -= w / 2;
    QColor plate = th().canvas;
    plate.setAlpha(215);
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(plate);
    p.drawRoundedRect(QRectF(x - 4, pos.y() - metrics.height() / 2.0 - 1, w + 8, metrics.height() + 2), 3, 3);
    p.restore();
    text(p, pos, s, c, px, a, bold, translated);
}

/// Equation and numeric callouts are explicit LTR runs, independent of the page's Arabic direction.
void mathText(QPainter& p, QPointF pos, const QString& value, const QColor& color, int px = 9,
              Qt::Alignment align = Qt::AlignLeft, bool bold = false) {
    const QFont f = monoFont(px, bold);
    const QFontMetricsF fm(f);
    const double width = fm.horizontalAdvance(value);
    double x = pos.x();
    if (align & Qt::AlignRight) x -= width;
    else if (align & Qt::AlignHCenter) x -= width / 2.0;
    p.setFont(f);
    p.setPen(color);
    const QRectF bounds(x, pos.y() - fm.height() / 2.0, width + 2.0, fm.height() + 2.0);
    p.drawText(bounds, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine | Qt::TextForceLeftToRight, value);
}

QPointF unit(QPointF v) {
    const double n = std::hypot(v.x(), v.y());
    return n < 1e-9 ? QPointF(1, 0) : v / n;
}

void head(QPainter& p, QPointF tip, QPointF dir, const QColor& c, double size = 7) {
    dir = unit(dir);
    const QPointF base = tip - dir * size, nrm(-dir.y(), dir.x());
    QPolygonF poly;
    poly << tip << base + nrm * size * 0.45 << base - nrm * size * 0.45;
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawPolygon(poly);
}

/// Three light pulses travelling from a to b while a simulation is running
/// (canvasAnimationPhase() > 0, published by GridCanvas::paintEvent). Shared by ray()
/// and partLine() so every live stroke moves the same way.
void travelPulses(QPainter& p, QPointF a, QPointF b, const QColor& c) {
    const double phase = canvasAnimationPhase();
    if (phase <= 0.0 || std::hypot(b.x() - a.x(), b.y() - a.y()) <= 30.0) return;
    QColor pulse = c;
    pulse.setAlpha(235);
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(pulse);
    for (int k = 0; k < 3; ++k) {
        double fraction = phase + k / 3.0;
        fraction -= std::floor(fraction);
        p.drawEllipse(a + (b - a) * fraction, 2.6, 2.6);
    }
    p.restore();
}

/// Stroke of a part the experimenter can move (a mirror face, an object arrow, a slit
/// screen, a polarizer axis): a plain round-capped line like the canvases already drew,
/// plus the travelling pulses while a simulation runs, so the part reads as live rather
/// than fixture. No arrow head and no colour remap: the static stroke stays exactly
/// what the canvas drew before, pixel for pixel.
void partLine(QPainter& p, QPointF a, QPointF b, const QColor& c, double w = 1.6) {
    p.setPen(QPen(c, w, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(a, b);
    travelPulses(p, a, b, c);
}

/// Line a->b with a small arrow head in the middle (rays) when `arrowAt` >= 0.
/// While a simulation is running (canvasAnimationPhase() > 0, published by
/// GridCanvas::paintEvent) solid rays also carry three light pulses travelling from a
/// to b, so every ray diagram moves the same way without each canvas opting in.
void ray(QPainter& p, QPointF a, QPointF b, const QColor& c, double w = 1.6, double arrowAt = 0.5, Qt::PenStyle style = Qt::SolidLine) {
    p.setPen(QPen(c, w, style, Qt::RoundCap));
    p.drawLine(a, b);
    if (arrowAt >= 0 && style == Qt::SolidLine) head(p, a + (b - a) * arrowAt + unit(b - a) * 4, b - a, c, 7);
    if (style == Qt::SolidLine) travelPulses(p, a, b, c);
}

double angleOf(QPointF d) { return std::atan2(-d.y(), d.x()) / kDeg; }

double distanceToSegment(QPointF point, QPointF start, QPointF end) {
    const QPointF segment = end - start;
    const double lengthSquared = QPointF::dotProduct(segment, segment);
    if (lengthSquared <= 1e-9) return std::hypot(point.x() - start.x(), point.y() - start.y());
    const double t = std::clamp(QPointF::dotProduct(point - start, segment) / lengthSquared, 0.0, 1.0);
    const QPointF nearest = start + segment * t;
    return std::hypot(point.x() - nearest.x(), point.y() - nearest.y());
}

/// Arc around `center` from direction u to direction v (screen coordinates).
void arcDirs(QPainter& p, QPointF center, QPointF u, QPointF v, double r, const QColor& c, double w = 1.3) {
    double a0 = angleOf(u), span = angleOf(v) - a0;
    while (span > 180) span -= 360;
    while (span < -180) span += 360;
    p.setPen(QPen(c, w));
    p.setBrush(Qt::NoBrush);
    p.drawArc(QRectF(center.x() - r, center.y() - r, 2 * r, 2 * r), int(a0 * 16), int(span * 16));
}

void legendItem(QPainter& p, QPointF pos, const QString& s, const QColor& c, bool dashed = false) {
    p.setPen(QPen(c, 2, dashed ? Qt::DotLine : Qt::SolidLine));
    p.drawLine(pos + QPointF(0, 0), pos + QPointF(8, 0));
    platedText(p, pos + QPointF(12, 0), s, th().muted, 10);
}

/// Paint a single-line annotation without letting its ink escape the canvas/sub-diagram bounds.
void boundedText(QPainter& p, const QRectF& bounds, QPointF anchor, const QString& source,
                 const QColor& color, int px = 10, Qt::Alignment align = Qt::AlignLeft) {
    const QString display = LanguageManager::instance().text(source);
    const QFontMetricsF metrics(monoFont(px));
    const double width = metrics.horizontalAdvance(display);
    const double pad = 8.0;
    double left = anchor.x();
    if (align & Qt::AlignRight) left -= width;
    else if (align & Qt::AlignHCenter) left -= width / 2.0;
    const double minLeft = bounds.left() + pad;
    const double maxLeft = std::max(minLeft, bounds.right() - pad - width);
    left = std::clamp(left, minLeft, maxLeft);
    const double minY = bounds.top() + metrics.height() / 2.0;
    const double maxY = std::max(minY, bounds.bottom() - metrics.height() / 2.0);
    const double y = std::clamp(anchor.y(), minY, maxY);
    const double adjustedAnchor = left + ((align & Qt::AlignRight) ? width : ((align & Qt::AlignHCenter) ? width / 2.0 : 0.0));
    p.save();
    p.setClipRect(bounds, Qt::IntersectClip);
    text(p, QPointF(adjustedAnchor, y), source, color, px, align);
    p.restore();
}

struct CanvasLegendItem {
    QString label;
    QColor color;
    bool dashed = false;
};

/// Centre legend entries inside a bounded footer, wrapping complete entries onto a second row
/// instead of painting the last labels past the edge on narrow or Arabic-language diagrams.
void adaptiveLegend(QPainter& p, const QRectF& bounds, const QList<CanvasLegendItem>& items) {
    if (items.isEmpty() || bounds.width() <= 0 || bounds.height() <= 0) return;

    constexpr int fontPx = 9;
    constexpr double sampleWidth = 8.0;
    constexpr double labelGap = 4.0;
    constexpr double itemGap = 8.0;
    constexpr double sideMargin = 6.0;
    const QFontMetricsF metrics(monoFont(fontPx));
    const double available = std::max(1.0, bounds.width() - 2.0 * sideMargin);
    QList<double> widths;
    widths.reserve(items.size());
    for (const CanvasLegendItem& item : items) {
        const QString display = LanguageManager::instance().text(item.label);
        widths.push_back(sampleWidth + labelGap + metrics.horizontalAdvance(display));
    }

    struct Row { QList<int> indexes; double width = 0.0; };
    QList<Row> rows;
    for (int i = 0; i < items.size(); ++i) {
        if (rows.isEmpty() ||
            (rows.last().width > 0.0 && rows.last().width + itemGap + widths[i] > available))
            rows.push_back(Row{});
        Row& row = rows.last();
        if (!row.indexes.isEmpty()) row.width += itemGap;
        row.indexes.push_back(i);
        row.width += widths[i];
    }

    const double rowHeight = metrics.height() + 2.0;
    const double totalHeight = rowHeight * static_cast<double>(rows.size());
    const double firstY = bounds.center().y() - totalHeight / 2.0 + rowHeight / 2.0;
    p.save();
    p.setClipRect(bounds, Qt::IntersectClip);
    for (int rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
        const Row& row = rows[rowIndex];
        double x = bounds.left() + sideMargin + std::max(0.0, (available - row.width) / 2.0);
        const double y = firstY + rowIndex * rowHeight;
        for (const int index : row.indexes) {
            const CanvasLegendItem& item = items[index];
            p.setPen(QPen(item.color, 1.8, item.dashed ? Qt::DotLine : Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(x, y), QPointF(x + sampleWidth, y));
            text(p, QPointF(x + sampleWidth + labelGap, y), item.label, th().muted, fontPx);
            x += widths[index] + itemGap;
        }
    }
    p.restore();
}

/// Extends the ray a->b until it leaves the canvas on the right (or left).
QPointF extendTo(QPointF a, QPointF b, double xLimit) {
    const QPointF d = b - a;
    if (std::fabs(d.x()) < 1e-9) return b;
    const double t = (xLimit - a.x()) / d.x();
    return t > 1 ? a + d * t : b;
}

QString describeImage(const PC::ImageResult& img) {
    const double m = std::fabs(img.magnification);
    if (LanguageManager::instance().isArabic()) {
        const QString kind = LanguageManager::instance().text(img.real ? "REAL" : "VIRTUAL");
        const QString orientation = LanguageManager::instance().text(img.upright ? "UPRIGHT" : "INVERTED");
        const QString size = LanguageManager::instance().text(QString::fromStdString(ER::sizeDescription(m)));
        return kind + QString(" ") + orientation + QString(" ") + size;
    }
    return QString(img.real ? "Real" : "Virtual") + QString(" ") + (img.upright ? "upright" : "inverted") + " · " +
           (m > 1.0001 ? "enlarged" : (m < 0.9999 ? "diminished" : "same size"));
}

QString num(double v, int dp = 4) { return QString::number(v, 'f', dp); }

} // namespace

// ============================================================================ Refraction & TIR
RefractionCanvas::RefractionCanvas(QWidget* parent) : GridCanvas(parent) {
    setMinimumSize(220, 280);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
}

void RefractionCanvas::setInput(const RefractionInput& in, const QString& m1, const QString& m2) {
    m_in = in; m_m1 = m1; m_m2 = m2;
    update();
}

QPointF RefractionCanvas::pivot() const {
    const QRectF area(rect());
    const QRectF firstCase(area.left(), area.top(), area.width(), area.height() * 0.47);
    return QPointF(area.center().x() + 10, firstCase.top() + firstCase.height() * 0.52);
}

double RefractionCanvas::incidentRayLength() const {
    const double firstCaseHeight = height() * 0.47;
    return std::min(82.0, firstCaseHeight * 0.46);
}

bool RefractionCanvas::isNearIncidentRay(const QPointF& point) const {
    const QPointF o = pivot();
    const double theta = (m_in.tirMode ? 30.0 : m_in.theta1) * kDeg;
    const QPointF direction(-std::sin(theta), -std::cos(theta));
    return distanceToSegment(point, o + direction * incidentRayLength(), o) <= 12.0;
}

void RefractionCanvas::updateCursor(const QPointF& point) {
    setCursor(m_draggingIncidentRay ? Qt::ClosedHandCursor
                                    : (isNearIncidentRay(point) ? Qt::OpenHandCursor : Qt::ArrowCursor));
}

void RefractionCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && !m_in.tirMode && isNearIncidentRay(event->position())) {
        m_draggingIncidentRay = true;
        grabMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void RefractionCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingIncidentRay) {
        const QPointF delta = event->position() - pivot();
        const double angle = std::clamp(std::atan2(std::fabs(delta.x()), -delta.y()) / kDeg, 0.0, 89.9);
        emit incidenceAngleChanged(angle);
        event->accept();
        return;
    }
    updateCursor(event->position());
    GridCanvas::mouseMoveEvent(event);
}

void RefractionCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingIncidentRay) {
        m_draggingIncidentRay = false;
        releaseMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

bool RefractionCanvas::event(QEvent* event) {
    if (event->type() == QEvent::UngrabMouse && m_draggingIncidentRay) {
        m_draggingIncidentRay = false;
        setCursor(Qt::ArrowCursor);
    }
    return GridCanvas::event(event);
}

void RefractionCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const double thetaA = m_in.tirMode ? 30.0 : m_in.theta1;
    const double thetaB = m_in.tirMode ? m_in.theta1 : ExperimentReports::defaultTirAngle(m_in.n1, m_in.n2);

    auto drawCase = [&](const QRectF& r, const QString& title, double theta, bool labelRefracted) {
        const auto res = PC::refraction(m_in.n1, m_in.n2, theta);
        const QPointF O(r.center().x() + 10, r.top() + r.height() * 0.52);
        const double L = std::min(82.0, r.height() * 0.46);
        const double t1 = theta * kDeg, t2 = res.refractedDeg * kDeg;

        text(p, QPointF(14, r.top() + 16), title, t.amber, 10);
        p.setPen(QPen(t.sage, 1.6));
        p.drawLine(QPointF(20, O.y()), QPointF(a.right() - 20, O.y()));                  // interface
        p.setPen(QPen(t.dim, 1, Qt::DashLine));
        p.drawLine(QPointF(O.x(), O.y() - L - 8), QPointF(O.x(), O.y() + L + 8));        // normal
        text(p, QPointF(20, O.y() - 12), m_m1 + QString(" ") + num(m_in.n1), t.text, 9);
        text(p, QPointF(20, O.y() + 14), m_m2 + QString(" ") + num(m_in.n2), t.text, 9);

        const QPointF inc(-std::sin(t1), -std::cos(t1)), refl(std::sin(t1), -std::cos(t1));
        ray(p, O + inc * L, O, t.amber, 1.8);
        if (labelRefracted) {
            const QPointF handle = O + inc * (L * 0.64);
            p.setPen(QPen(t.amber, 1.2));
            p.setBrush(t.canvas);
            p.drawEllipse(handle, 3.5, 3.5);
        }
        ray(p, O, O + refl * L, t.text, 1.5);
        arcDirs(p, O, QPointF(0, -1), inc, 26, t.text);
        text(p, O + unit(QPointF(0, -1) + inc) * 40, QString::number(theta, 'g', 4) + "°", t.text, 9, Qt::AlignHCenter);
        if (res.totalInternalReflection) {
            arcDirs(p, O, QPointF(0, -1), refl, 26, t.text);
            boundedText(p, r, O + unit(QPointF(0, -1) + refl) * 40,
                        QString::number(theta, 'g', 4) + "°", t.text, 9, Qt::AlignHCenter);
            boundedText(p, r, O + QPointF(40, 30), "No transmitted ray", t.muted, 10);
        } else {
            const QPointF rd(std::sin(t2), std::cos(t2));
            ray(p, O, O + rd * L, t.amber, 1.8);
            arcDirs(p, O, QPointF(0, 1), rd, 30, t.text);
            boundedText(p, r, O + unit(QPointF(0, 1) + rd) * 48,
                        num(res.refractedDeg, 2) + "°", t.text, 9, Qt::AlignHCenter);
            if (labelRefracted)
                boundedText(p, r, O + rd * L + QPointF(6, 4), "Refracted ray", t.text, 9);
        }
    };

    drawCase(QRectF(a.left(), a.top(), a.width(), a.height() * 0.47), "A / REFRACTION", thetaA, true);
    drawCase(QRectF(a.left(), a.top() + a.height() * 0.47, a.width(), a.height() * 0.45), "B / TOTAL INTERNAL REFLECTION", thetaB, false);

    adaptiveLegend(p, QRectF(a.left() + 8, a.bottom() - 42, std::max(1.0, a.width() - 16), 38),
                   {{"Incident / refracted", t.amber}, {"Reflected", t.text}, {"Normal", t.dim, true}});
}

// ============================================================================ TIR (single case)
TirCanvas::TirCanvas(QWidget* parent) : GridCanvas(parent) {
    setMinimumSize(220, 300);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
}

QPointF TirCanvas::pivot() const {
    return QPointF(rect().center().x() - 6, rect().top() + rect().height() * 0.58);
}

double TirCanvas::incidentRayLength() const {
    return std::min(height() * 0.50, width() * 0.34);
}

bool TirCanvas::isNearIncidentRay(const QPointF& point) const {
    const QPointF o = pivot();
    const double theta = m_in.theta1 * kDeg;
    const QPointF direction(-std::sin(theta), -std::cos(theta));
    return distanceToSegment(point, o + direction * incidentRayLength(), o) <= 14.0;
}

void TirCanvas::updateCursor(const QPointF& point) {
    setCursor(m_draggingIncidentRay ? Qt::ClosedHandCursor
                                    : (isNearIncidentRay(point) ? Qt::OpenHandCursor : Qt::ArrowCursor));
}

void TirCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && isNearIncidentRay(event->position())) {
        m_draggingIncidentRay = true;
        grabMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void TirCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingIncidentRay) {
        const QPointF delta = event->position() - pivot();
        const double angle = std::clamp(std::atan2(std::fabs(delta.x()), -delta.y()) / kDeg, 0.0, 89.9);
        emit incidenceAngleChanged(angle);
        event->accept();
        return;
    }
    updateCursor(event->position());
    GridCanvas::mouseMoveEvent(event);
}

void TirCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingIncidentRay) {
        m_draggingIncidentRay = false;
        releaseMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

bool TirCanvas::event(QEvent* event) {
    if (event->type() == QEvent::UngrabMouse && m_draggingIncidentRay) {
        m_draggingIncidentRay = false;
        setCursor(Qt::ArrowCursor);
    }
    return GridCanvas::event(event);
}

void TirCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const auto res = PC::refraction(m_in.n1, m_in.n2, m_in.theta1);
    const auto crit = PC::criticalAngleDeg(m_in.n1, m_in.n2);
    const QPointF O(a.center().x() - 6, a.top() + a.height() * 0.58);
    const double L = std::min(a.height() * 0.50, a.width() * 0.34);
    const double t1 = m_in.theta1 * kDeg;

    boundedText(p, a, QPointF(14, a.top() + 18),
                res.totalInternalReflection ? "TOTAL INTERNAL REFLECTION" : "REFRACTION AND REFLECTION", t.amber, 10);
    boundedText(p, a, QPointF(18, a.top() + 44),
                QString::fromStdString(m_in.name1) + QString(" ") + num(m_in.n1), t.muted, 10);
    boundedText(p, a, QPointF(18, O.y() + 24),
                QString::fromStdString(m_in.name2) + QString(" ") + num(m_in.n2), t.muted, 10);

    p.setPen(QPen(t.dim, 1, Qt::DashLine));                               // normal
    p.drawLine(QPointF(O.x(), a.top() + 28), QPointF(O.x(), a.bottom() - 40));
    boundedText(p, a, QPointF(O.x() + 12, a.top() + 46), "Normal", t.dim, 10);
    p.setPen(QPen(t.sage, 1.6));                                          // interface
    p.drawLine(QPointF(20, O.y()), QPointF(a.right() - 20, O.y()));
    boundedText(p, a, QPointF(a.right() - 24, O.y() + 14), "Interface", t.sage, 10, Qt::AlignRight);

    const QPointF inc(-std::sin(t1), -std::cos(t1)), refl(std::sin(t1), -std::cos(t1));
    ray(p, O + inc * L, O, t.amber, 2.0);
    const QPointF dragHandle = O + inc * (L * 0.64);
    p.setPen(QPen(t.amber, 1.3));
    p.setBrush(t.canvas);
    p.drawEllipse(dragHandle, 4.0, 4.0);
    ray(p, O, O + refl * L, t.text, 1.8);
    boundedText(p, a, O + inc * L * 0.62 + QPointF(-70, 22), "Incident ray", t.amber, 10);
    boundedText(p, a, O + refl * L * 0.62 + QPointF(26, 6), "Reflected ray", t.text, 10);
    arcDirs(p, O, QPointF(0, -1), inc, 56, t.text);
    arcDirs(p, O, QPointF(0, -1), refl, 56, t.text);
    boundedText(p, a, O + unit(QPointF(0, -1) + inc) * 78,
                QString::number(m_in.theta1, 'g', 5) + "°", t.text, 10, Qt::AlignHCenter);
    boundedText(p, a, O + unit(QPointF(0, -1) + refl) * 78,
                QString::number(m_in.theta1, 'g', 5) + "°", t.text, 10, Qt::AlignHCenter);

    if (res.totalInternalReflection) {
        // The note occupies a dedicated footer row: it wraps inside the canvas and stays clear of
        // both the critical-angle comparison and the responsive, potentially two-row legend.
        p.setFont(monoFont(10));
        p.setPen(t.text);
        const QRectF message(a.left() + 14, a.bottom() - 88, std::max(1.0, a.width() - 28), 24);
        p.drawText(message, Qt::AlignHCenter | Qt::AlignVCenter | Qt::TextWordWrap,
                   LanguageManager::instance().text("No propagating transmitted ray"));
    } else {
        const double t2 = res.refractedDeg * kDeg;
        const QPointF rd(std::sin(t2), std::cos(t2));
        ray(p, O, O + rd * L * 0.8, t.amber, 2.0);
        boundedText(p, a, O + rd * L * 0.8 + QPointF(8, 8), "Refracted ray", t.amber, 10);
    }
    if (crit)
        boundedText(p, a, QPointF(18, a.bottom() - 50),
                    QString(" ") + QString(m_in.theta1 > *crit ? ">" : "≤") + QString(" ") + num(*crit), t.amber, 10);
    else
        boundedText(p, a, QPointF(18, a.bottom() - 50), "n₁ ≤ n₂: no critical angle", t.amber, 10);
    adaptiveLegend(p, QRectF(a.left() + 8, a.bottom() - 35, std::max(1.0, a.width() - 16), 31),
                   {{"Incident", t.amber}, {"Reflected", t.text}, {"Normal", t.dim, true}});
}

// ============================================================================ thin lens
LensCanvas::LensCanvas(QWidget* parent) : GridCanvas(parent) {
    setBackgroundGrid(true);
    setMinimumSize(280, 156);
    setAccessibleDescription("Drag the object arrow along the axis to change the object distance.");
    setToolTip("Drag the object arrow to change dₒ.");
}

void LensCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const double f = m_in.f, af = std::fabs(f);
    const bool diverging = f < 0;
    const auto img = PC::imageFormation(m_in.s, f);
    const double axisY = a.top() + a.height() * 0.50, lx = a.center().x();
    const double extent = std::max({m_in.s, 2 * af, img.atInfinity ? 0.0 : std::fabs(img.imageDistance)});
    const double sc = (a.width() / 2 - 44) / std::max(extent, 1e-6);
    const double H = std::min(a.height() * 0.36, 110.0);

    p.setPen(QPen(t.dim, 1));
    p.drawLine(QPointF(24, axisY), QPointF(a.right() - 24, axisY));
    for (double k : {-2.0, -1.0, 1.0, 2.0}) {                                  // 2F, F, F', 2F'
        const double x = lx + k * af * sc;
        p.setPen(QPen(t.dim, 1));
        p.drawLine(QPointF(x, axisY - 4), QPointF(x, axisY + 4));
        text(p, QPointF(x, axisY + 18), std::fabs(k) == 2 ? "2F" : "F", t.muted, 9, Qt::AlignHCenter);
    }
    QPainterPath lens;                                                         // lens outline
    if (!diverging) {
        lens.moveTo(lx, axisY - H); lens.quadTo(lx + 16, axisY, lx, axisY + H); lens.quadTo(lx - 16, axisY, lx, axisY - H);
    } else {
        lens.moveTo(lx - 10, axisY - H); lens.quadTo(lx + 3, axisY, lx - 10, axisY + H);
        lens.lineTo(lx + 10, axisY + H); lens.quadTo(lx - 3, axisY, lx + 10, axisY - H); lens.closeSubpath();
    }
    p.setPen(QPen(t.sage, 1.6));
    p.setBrush(Qt::NoBrush);
    p.drawPath(lens);

    const double hp = std::min(m_in.h * 18.0, H * 0.8);
    const QPointF base(lx - m_in.s * sc, axisY), tip(base.x(), axisY - hp);
    partLine(p, base, tip, t.amber, 2);
    head(p, tip, QPointF(0, -1), t.amber, 8);
    p.setPen(Qt::NoPen); p.setBrush(t.amber);                                    // drag handle on the object shaft
    p.drawEllipse(base + (tip - base) * 0.35, 3.5, 3.5);

    if (img.atInfinity) {
        text(p, QPointF(a.center().x(), a.top() + 22), "Image at infinity (object in the focal plane)", t.error, 10, Qt::AlignHCenter);
    } else {
        const QPointF T(lx + img.imageDistance * sc, axisY - img.magnification * hp);
        // Principal ray 1: parallel to axis → through far focal point (hits lens at object height)
        if (m_showParallelRay) {
            const QPointF h1(lx, tip.y());
            ray(p, tip, h1, t.amber, 1.3);
            if (img.real) {
                ray(p, h1, extendTo(h1, T, a.right() - 10), t.amber, 1.3);
            } else {
                const QPointF away1 = h1 + unit(h1 - T) * 1000;
                ray(p, h1, extendTo(h1, away1, a.right() - 10), t.amber, 1.3);
                ray(p, h1, T, t.muted, 1, -1, Qt::DashLine);                    // virtual extension
            }
        }
        // Principal ray 2: through lens center → undeviated (hits lens at axis height)
        if (m_showCenterRay) {
            const QPointF h2(lx, axisY);
            ray(p, tip, h2, t.amber, 1.3);
            if (img.real) {
                ray(p, h2, extendTo(h2, T, a.right() - 10), t.amber, 1.3);
            } else {
                const QPointF away2 = h2 + unit(h2 - T) * 1000;
                ray(p, h2, extendTo(h2, away2, a.right() - 10), t.amber, 1.3);
                ray(p, h2, T, t.muted, 1, -1, Qt::DashLine);                    // virtual extension
            }
        }
        // Principal ray 3: through focal point → emerges parallel (hits lens at image height)
        if (m_showFocalRay) {
            const QPointF h3(lx, T.y());
            ray(p, tip, h3, t.amber, 1.3);
            if (img.real) {
                ray(p, h3, extendTo(h3, T, a.right() - 10), t.amber, 1.3);
            } else {
                const QPointF away3 = h3 + unit(h3 - T) * 1000;
                ray(p, h3, extendTo(h3, away3, a.right() - 10), t.amber, 1.3);
                ray(p, h3, T, t.muted, 1, -1, Qt::DashLine);                    // virtual extension
            }
        }
        p.setPen(QPen(img.real ? t.text : t.muted, 2, img.real ? Qt::SolidLine : Qt::DashLine));
        p.drawLine(QPointF(T.x(), axisY), T);
        head(p, T, QPointF(0, T.y() < axisY ? -1 : 1), t.text, 8);
        text(p, QPointF(T.x(), T.y() + (T.y() < axisY ? -12 : 16)), "Image", t.text, 10, Qt::AlignHCenter);
        text(p, QPointF(T.x() + 8, a.top() + a.height() * 0.84), QString(" ") + QString::number(std::fabs(img.imageDistance), 'g', 6) + " cm", t.amber, 10);
        text(p, QPointF(12, a.bottom() - 14), describeImage(img) + QString(" ") + num(img.magnification), t.text, 10);
    }
    text(p, QPointF(base.x() + 4, a.top() + a.height() * 0.84), QString(" ") + QString::number(m_in.s, 'g', 6) + " cm", t.text, 10);
}

LensCanvas::ObjectGeom LensCanvas::objectGeometry() const {
    const QRectF a(rect());
    const double f = m_in.f, af = std::fabs(f);
    const auto img = PC::imageFormation(m_in.s, f);
    const double axisY = a.top() + a.height() * 0.50, lx = a.center().x();
    const double extent = std::max({m_in.s, 2 * af, img.atInfinity ? 0.0 : std::fabs(img.imageDistance)});
    const double sc = (a.width() / 2 - 44) / std::max(extent, 1e-6);
    const double H = std::min(a.height() * 0.36, 110.0);
    const double hp = std::min(m_in.h * 18.0, H * 0.8);
    const QPointF base(lx - m_in.s * sc, axisY);
    return {base, QPointF(base.x(), axisY - hp), lx, sc};
}

bool LensCanvas::isNearObject(const QPointF& point) const {
    const ObjectGeom g = objectGeometry();
    return distanceToSegment(point, g.base, g.tip) <= 12.0;
}

void LensCanvas::updateCursor(const QPointF& point) {
    setCursor(m_draggingObject ? Qt::ClosedHandCursor
                               : (isNearObject(point) ? Qt::OpenHandCursor : Qt::ArrowCursor));
}

void LensCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && isNearObject(event->position())) {
        const ObjectGeom g = objectGeometry();
        m_draggingObject = true;
        m_dragScale = g.scale;
        m_dragLensX = g.lensX;
        grabMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void LensCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingObject) {
        const double s = std::clamp((m_dragLensX - event->position().x()) / m_dragScale, 0.1, 1000.0);
        emit objectDistanceChanged(s);
        event->accept();
        return;
    }
    updateCursor(event->position());
    GridCanvas::mouseMoveEvent(event);
}

void LensCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingObject) {
        m_draggingObject = false;
        releaseMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

bool LensCanvas::event(QEvent* event) {
    if (event->type() == QEvent::UngrabMouse && m_draggingObject) {
        m_draggingObject = false;
        setCursor(Qt::ArrowCursor);
    }
    return GridCanvas::event(event);
}

// ============================================================================ spherical mirror
MirrorCanvas::MirrorCanvas(QWidget* parent) : GridCanvas(parent) {
    setBackgroundGrid(true);
    setMinimumSize(280, 156);
    setAccessibleDescription("Drag the object arrow along the axis to change the object distance.");
    setToolTip("Drag the object arrow to change dₒ.");
}

void MirrorCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const double f = m_in.f, af = std::fabs(f);                      // concave: +f, convex: -f
    const auto img = PC::imageFormation(m_in.s, f);
    const bool concave = f > 0;
    const double axisY = a.top() + a.height() * (m_detailed ? 0.50 : 0.46);

    // horizontal layout: everything must fit, including the space BEHIND a convex mirror
    const double di = img.atInfinity ? 0.0 : img.imageDistance;
    const double leftExt = std::max({m_in.s, concave ? 2 * af : 0.0, di > 0 ? di : 0.0});
    const double rightExt = concave ? 0.05 * leftExt : std::max(2 * af, std::fabs(di));
    const double sc = (a.width() - 100) / std::max(leftExt + rightExt, 1e-6);
    const double vx = 44 + leftExt * sc;                             // pole of the mirror
    const double R = 2 * af * sc;
    const double cx = concave ? vx - R : vx + R;                      // centre of curvature

    // Each half is a catalog key of its own; the joined label is not a string any source writes.
    const QString mirrorKind = LanguageManager::instance().text(concave ? "CONCAVE" : "CONVEX");
    const QString imageKind = LanguageManager::instance().text(
        m_detailed ? "PARAXIAL PRINCIPAL RAYS" : (img.atInfinity ? "NO IMAGE" : (img.real ? "REAL IMAGE" : "VIRTUAL IMAGE")));
    platedText(p, QPointF(14, a.top() + 16), mirrorKind + " / " + imageKind, t.amber, 10, Qt::AlignLeft, false, true);
    if (m_detailed) {
        platedText(p, QPointF(18, a.top() + 42), "In front · real space", t.muted, 10);
        platedText(p, QPointF(a.right() - 16, a.top() + 42), "Behind · virtual space", t.muted, 10, Qt::AlignRight);
    }
    p.setPen(QPen(t.dim, 1));
    p.drawLine(QPointF(24, axisY), QPointF(a.right() - 24, axisY));

    p.setPen(QPen(t.sage, 2.2));                                    // mirror arc around the pole
    p.setBrush(Qt::NoBrush);
    const double halfAngle = std::min(36.0, std::asin(std::min(1.0, a.height() * 0.40 / std::max(R, 1.0))) / kDeg);
    p.drawArc(QRectF(cx - R, axisY - R, 2 * R, 2 * R), int((concave ? -halfAngle : 180 - halfAngle) * 16), int(2 * halfAngle * 16));
    if (m_detailed) {                                                // hatching on the back of the mirror
        p.setPen(QPen(t.sage, 1));
        for (int k = -4; k <= 4; ++k) {
            const double ang = k * halfAngle / 4.5 * kDeg;
            const QPointF onArc(cx + (concave ? 1 : -1) * R * std::cos(ang), axisY + R * std::sin(ang));
            p.drawLine(onArc, onArc + QPointF(concave ? 9 : -9, 7));
        }
    }

    const double fx = concave ? vx - af * sc : vx + af * sc;
    for (auto [x, s] : {std::pair{cx, "C"}, std::pair{fx, "F"}, std::pair{vx, "P"}}) {
        p.setPen(QPen(t.dim, 1));
        p.drawLine(QPointF(x, axisY - 4), QPointF(x, axisY + 4));
        text(p, QPointF(x, axisY + 20), s, t.muted, 10, Qt::AlignHCenter);
    }
    const double hp = std::min(m_in.h * 18.0, a.height() * 0.28);
    const QPointF base(vx - m_in.s * sc, axisY), tip(base.x(), axisY - hp);
    partLine(p, base, tip, t.amber, 2);
    head(p, tip, QPointF(0, -1), t.amber, 8);
    p.setPen(Qt::NoPen); p.setBrush(t.amber);                                    // drag handle on the object shaft
    p.drawEllipse(base + (tip - base) * 0.35, 3.5, 3.5);
    if (m_detailed) platedText(p, tip + QPointF(-4, -14), QString(" ") + QString(m_in.h > 0 ? "+" : "") + num(m_in.h, 2) + " cm", t.text, 10);

    if (!img.atInfinity) {
        const double ix = vx - di * sc;
        const QPointF T(ix, axisY - img.magnification * hp);
        const double dy = tip.y() - axisY;
        const double hitX = cx + (concave ? 1 : -1) * std::sqrt(std::max(0.0, R * R - dy * dy));
        // Principal ray 1: parallel to axis → reflects through focal point
        if (m_showParallelRay) {
            const QPointF h1(hitX, tip.y());
            ray(p, tip, h1, t.amber, 1.4);
            if (img.real) ray(p, h1, extendTo(h1, T, 14), t.amber, 1.4);
            else { ray(p, h1, extendTo(h1, h1 + unit(h1 - T) * 1000, 14), t.amber, 1.4); ray(p, h1, T, t.muted, 1, -1, Qt::DashLine); }
        }
        // Principal ray 2: through pole → reflects at equal angle
        if (m_showCenterRay) {
            const QPointF h2(vx, axisY);
            ray(p, tip, h2, t.amber, 1.4);
            if (img.real) ray(p, h2, extendTo(h2, T, 14), t.amber, 1.4);
            else { ray(p, h2, extendTo(h2, h2 + unit(h2 - T) * 1000, 14), t.amber, 1.4); ray(p, h2, T, t.muted, 1, -1, Qt::DashLine); }
        }
        p.setPen(QPen(img.real ? t.text : t.sage, 2, img.real ? Qt::SolidLine : Qt::SolidLine));
        p.drawLine(QPointF(T.x(), axisY), T);
        head(p, T, QPointF(0, T.y() < axisY ? -1 : 1), img.real ? t.text : t.sage, 8);
        if (m_detailed) {
            platedText(p, T + QPointF(-4, -26), img.real ? "Real image" : "Virtual image", t.sage, 10, Qt::AlignHCenter);
            platedText(p, T + QPointF(-4, -12), QString(img.magnification * m_in.h >= 0 ? "+" : "") + num(img.magnification * m_in.h, 4) + " cm", t.sage, 10, Qt::AlignHCenter);
            // dimension lines under the axis
            const double y1 = axisY + hp + 36, y2 = y1 + 36;
            auto dim = [&](double x0, double x1, double y, const QString& label, const QColor& c) {
                p.setPen(QPen(c, 1));
                p.drawLine(QPointF(x0, y), QPointF(x1, y));
                p.drawLine(QPointF(x0, y - 5), QPointF(x0, y + 5));
                p.drawLine(QPointF(x1, y - 5), QPointF(x1, y + 5));
                platedText(p, QPointF((x0 + x1) / 2, y + 16), label, c, 10, Qt::AlignHCenter);
            };
            dim(std::min(base.x(), vx), std::max(base.x(), vx), y1, QString(" ") + QString(m_in.s > 0 ? "+" : "") + num(m_in.s, 2) + " cm", t.muted);
            dim(std::min(ix, vx), std::max(ix, vx), y2, QString(" ") + num(di, 4) + " cm", t.sage);
        } else {
            text(p, QPointF(T.x(), T.y() + (T.y() < axisY ? -12 : 16)), "Image", t.text, 10, Qt::AlignHCenter);
            text(p, QPointF(a.left() + 14, a.bottom() - 34), QString(" ") + QString::number(m_in.s, 'g', 6) + " cm  ·  dᵢ = " +
                 QString::number(std::fabs(di), 'g', 6) + QString(" ") + QString::number(img.magnification, 'g', 5), t.text, 10);
        }
    } else {
        text(p, QPointF(a.center().x(), a.top() + 60), "Image at infinity (object at F)", t.error, 10, Qt::AlignHCenter);
    }
    if (m_detailed) {
        const double ly = a.bottom() - 14;
        legendItem(p, QPointF(14, ly), "Physical rays", t.amber);
        legendItem(p, QPointF(14 + 130, ly), "Backward extensions", t.muted, true);
    } else {
        text(p, QPointF(a.left() + 14, a.bottom() - 14), "Reflecting surface faces the object", t.muted, 10);
    }
}

MirrorCanvas::ObjectGeom MirrorCanvas::objectGeometry() const {
    const QRectF a(rect());
    const double f = m_in.f, af = std::fabs(f);
    const bool concave = f > 0;
    const auto img = PC::imageFormation(m_in.s, f);
    const double axisY = a.top() + a.height() * (m_detailed ? 0.50 : 0.46);
    const double di = img.atInfinity ? 0.0 : img.imageDistance;
    const double leftExt = std::max({m_in.s, concave ? 2 * af : 0.0, di > 0 ? di : 0.0});
    const double rightExt = concave ? 0.05 * leftExt : std::max(2 * af, std::fabs(di));
    const double sc = (a.width() - 100) / std::max(leftExt + rightExt, 1e-6);
    const double vx = 44 + leftExt * sc;                             // pole of the mirror
    const double hp = std::min(m_in.h * 18.0, a.height() * 0.28);
    const QPointF base(vx - m_in.s * sc, axisY);
    return {base, QPointF(base.x(), axisY - hp), vx, sc};
}

bool MirrorCanvas::isNearObject(const QPointF& point) const {
    const ObjectGeom g = objectGeometry();
    return distanceToSegment(point, g.base, g.tip) <= 12.0;
}

void MirrorCanvas::updateCursor(const QPointF& point) {
    setCursor(m_draggingObject ? Qt::ClosedHandCursor
                               : (isNearObject(point) ? Qt::OpenHandCursor : Qt::ArrowCursor));
}

void MirrorCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && isNearObject(event->position())) {
        const ObjectGeom g = objectGeometry();
        m_draggingObject = true;
        m_dragScale = g.scale;
        m_dragPoleX = g.poleX;
        grabMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void MirrorCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingObject) {
        const double s = std::clamp((m_dragPoleX - event->position().x()) / m_dragScale, 0.1, 1000.0);
        emit objectDistanceChanged(s);
        event->accept();
        return;
    }
    updateCursor(event->position());
    GridCanvas::mouseMoveEvent(event);
}

void MirrorCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingObject) {
        m_draggingObject = false;
        releaseMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

bool MirrorCanvas::event(QEvent* event) {
    if (event->type() == QEvent::UngrabMouse && m_draggingObject) {
        m_draggingObject = false;
        setCursor(Qt::ArrowCursor);
    }
    return GridCanvas::event(event);
}

// ============================================================================ prism
PrismCanvas::PrismCanvas(QWidget* parent) : GridCanvas(parent) {
    setBackgroundGrid(true);
    setMinimumSize(280, 250);
    setAccessibleDescription("Drag the incident ray to change the incidence angle on the first face.");
    setToolTip("Drag the incident ray to change i₁.");
}

void PrismCanvas::setInput(const PrismInput& in, const QList<PrismPath>& extra) {
    m_in = in; m_extra = extra;
    update();
}

namespace {
std::optional<QPointF> refractVec(QPointF d, QPointF n, double eta) {   // n points against d
    const double cosi = -(n.x() * d.x() + n.y() * d.y());
    const double k = 1 - eta * eta * (1 - cosi * cosi);
    if (k < 0) return std::nullopt;
    return d * eta + n * (eta * cosi - std::sqrt(k));
}
std::optional<QPointF> lineHit(QPointF p, QPointF d, QPointF q, QPointF e) {
    const double det = d.x() * (-e.y()) - d.y() * (-e.x());
    if (std::fabs(det) < 1e-9) return std::nullopt;
    const double s = ((q.x() - p.x()) * (-e.y()) - (q.y() - p.y()) * (-e.x())) / det;
    return p + d * s;
}
}

void PrismCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const double A = m_in.apex * kDeg, half = A / 2;
    const double H = std::min(a.height() * 0.60, a.width() * 0.40 / std::max(0.2, std::tan(half)));
    const QPointF apex(a.center().x(), a.top() + 40);
    const QPointF left(apex.x() - H * std::tan(half), apex.y() + H), right(apex.x() + H * std::tan(half), apex.y() + H);

    p.setPen(QPen(t.sage, 1.8));
    p.setBrush(Qt::NoBrush);
    p.drawPolygon(QPolygonF({apex, left, right}));

    const QPointF nL(-std::cos(half), -std::sin(half)), nR(std::cos(half), -std::sin(half));   // outward normals
    const QPointF P1 = apex + (left - apex) * 0.55;
    const QPointF faceR = unit(right - apex);

    struct Trace { QPointF d0, d1, P2, d2, X; bool ok = false, tir = false, hasX = false; };
    auto trace = [&](double np, double nm) {
        Trace tr;
        const double nrel = np / nm;
        const double ang = half - m_in.incidence * kDeg;
        tr.d0 = QPointF(std::cos(ang), std::sin(ang));
        const auto d1 = refractVec(tr.d0, nL, 1.0 / nrel);
        if (!d1) return tr;
        tr.d1 = *d1;
        const auto P2 = lineHit(P1, tr.d1, apex, faceR);
        if (!P2) return tr;
        tr.P2 = *P2;
        const double u = QPointF::dotProduct(tr.P2 - apex, faceR) / std::hypot(right.x() - apex.x(), right.y() - apex.y());
        if (u < 0 || u > 1.0001) return tr;
        tr.ok = true;
        const auto d2 = refractVec(tr.d1, -nR, nrel);
        if (!d2) { tr.tir = true; return tr; }
        tr.d2 = *d2;
        if (const auto X = lineHit(P1, tr.d0, tr.P2, tr.d2)) { tr.X = *X; tr.hasX = true; }
        return tr;
    };

    const bool spectrumMode = m_in.dispersion && !m_extra.isEmpty();
    const double rayWidth = spectrumMode ? 1.35 : 1.9;
    const double arrowAt = spectrumMode ? -1.0 : 0.5;
    auto drawPath = [&](const Trace& tr, const QColor& c, bool annotate, bool drawIncident) {
        if (drawIncident) {
            const double sx = (P1.x() - 22) / std::max(0.05, tr.d0.x());
            ray(p, P1 - tr.d0 * sx, P1, c, rayWidth, arrowAt);
        }
        if (!tr.ok) return;
        ray(p, P1, tr.P2, c, rayWidth, arrowAt);
        if (tr.tir) {
            if (annotate) text(p, tr.P2 + QPointF(10, -8), "TIR at the exit face: no emergent ray", t.error, 10);
            return;
        }
        const double ex = (a.right() - 22 - tr.P2.x()) / std::max(0.05, tr.d2.x());
        ray(p, tr.P2, tr.P2 + tr.d2 * std::max(30.0, ex), c, rayWidth, arrowAt);
    };

    const Trace main = trace(m_in.nPrism, m_in.nMedium);
    // normals (gated by toggle)
    if (m_showNormals) {
        p.setPen(QPen(t.dim, 1, Qt::DashLine));
        p.drawLine(P1 - nL * 40, P1 + nL * 60);
        if (main.ok) p.drawLine(main.P2 - nR * 40, main.P2 + nR * 60);
    }

    if (!spectrumMode) {
        // A single ray is still light of one wavelength, so it is drawn in that colour rather than in the UI accent.
        drawPath(main, spectralInk(m_in.wavelengthNm), true, true);
    } else {
        // White light follows one common incident path, then separates into seven thin, arrow-free rays.
        const double sx = (P1.x() - 22) / std::max(0.05, main.d0.x());
        ray(p, P1 - main.d0 * sx, P1, t.text, 1.9, 0.5);
        for (const PrismPath& e : m_extra)
            drawPath(trace(e.nPrism, e.nMedium), e.color, false, false);
    }

    {   // drag handle on the incident ray (both modes share the one incident path)
        const double hsx = (P1.x() - 22) / std::max(0.05, main.d0.x());
        p.setPen(Qt::NoPen); p.setBrush(t.amber);
        p.drawEllipse(P1 - main.d0 * hsx * 0.35, 3.5, 3.5);
    }

    const auto res = PC::prism(m_in.nPrism, m_in.nMedium, m_in.apex, m_in.incidence);
    // construction lines and angle labels (main ray)
    if (main.ok && !main.tir && main.hasX) {
        p.setPen(QPen(t.dim, 1, Qt::DashLine));
        p.drawLine(P1, main.X);
        p.drawLine(main.X, main.P2);
        arcDirs(p, main.X, main.d0, main.d2, 24, t.text);
        text(p, main.P2 + QPointF(26, 44), QString(" ") + num(res.deviation) + "°", t.amber, 10);
    }
    if (m_showBends) {
        arcDirs(p, P1, nL, -main.d0, 24, t.text);
        text(p, P1 + QPointF(-6, -22), QString(" ") + num(m_in.incidence) + "°", t.text, 9, Qt::AlignRight);
        if (main.ok && !main.tir) {
            arcDirs(p, main.P2, nR, main.d2, 24, t.text);
            text(p, main.P2 + QPointF(6, -22), QString(" ") + num(res.i2) + "°", t.text, 9);
            const bool sym = std::fabs(res.r1 - res.r2) < 0.005;
            text(p, (P1 + main.P2) / 2 + QPointF(0, 18), sym ? QString(" ") + QString::number(res.r1, 'g', 6) + "°"
                                                             : QString(" ") + num(res.r1, 2) + QString(" ") + num(res.r2, 2) + "°", t.text, 9, Qt::AlignHCenter);
        }
    }
    arcDirs(p, apex, unit(left - apex), unit(right - apex), 26, t.text);
    text(p, apex + QPointF(0, 44), QString(" ") + QString::number(m_in.apex, 'g', 5) + "°", t.text, 9, Qt::AlignHCenter);
    text(p, QPointF(apex.x(), left.y() - 22), QString(" ") + num(m_in.nPrism / m_in.nMedium), t.text, 9, Qt::AlignHCenter);
    text(p, QPointF(16, P1.y() + 70), spectrumMode ? "White light" : "Incident ray",
         spectrumMode ? t.text : t.amber, 10);

    text(p, QPointF(16, a.bottom() - 36), "δ = i₁ + i₂ - A", t.text, 10);
    const double ly = a.bottom() - 14;
    if (spectrumMode) {
        for (qsizetype i = 0; i < m_extra.size(); ++i) {
            const double x = 16.0 + static_cast<double>(i) * 7.0;
            p.setPen(QPen(m_extra[i].color, 2));
            p.drawLine(QPointF(x, ly), QPointF(x + 5.0, ly));
        }
        text(p, QPointF(66, ly), "Spectrum", t.muted, 10);
    } else {
        legendItem(p, QPointF(16, ly), "Optical path", spectralInk(m_in.wavelengthNm));
    }
    legendItem(p, QPointF(16 + 110, ly), "Glass boundary", t.sage);
    legendItem(p, QPointF(16 + 235, ly), "Normals", t.dim, true);
}

QPointF PrismCanvas::entryPoint() const {
    const QRectF a(rect());
    const double half = m_in.apex * kDeg / 2;
    const double H = std::min(a.height() * 0.60, a.width() * 0.40 / std::max(0.2, std::tan(half)));
    const QPointF apex(a.center().x(), a.top() + 40);
    const QPointF left(apex.x() - H * std::tan(half), apex.y() + H);
    return apex + (left - apex) * 0.55;
}

QPair<QPointF, QPointF> PrismCanvas::incidentSegment() const {
    const QPointF p1 = entryPoint();
    const double half = m_in.apex * kDeg / 2;
    const double ang = half - m_in.incidence * kDeg;                  // paintDiagram's d₀, screen coords (y down)
    const QPointF d0(std::cos(ang), std::sin(ang));
    const double sx = (p1.x() - 22) / std::max(0.05, d0.x());
    return {p1 - d0 * sx, p1};
}

bool PrismCanvas::isNearIncidentRay(const QPointF& point) const {
    const auto seg = incidentSegment();
    return distanceToSegment(point, seg.first, seg.second) <= 12.0;
}

void PrismCanvas::updateCursor(const QPointF& point) {
    setCursor(m_draggingIncidentRay ? Qt::ClosedHandCursor
                                    : (isNearIncidentRay(point) ? Qt::OpenHandCursor : Qt::ArrowCursor));
}

void PrismCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && isNearIncidentRay(event->position())) {
        m_draggingIncidentRay = true;
        grabMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void PrismCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingIncidentRay) {
        const QPointF p1 = entryPoint();
        const QPointF delta = event->position() - p1;
        const double rayAngle = std::atan2(delta.y(), delta.x()) / kDeg;   // screen angle of d₀
        const double incidence = std::clamp(m_in.apex / 2 - rayAngle, 0.0, 89.0);
        emit incidenceAngleChanged(incidence);
        event->accept();
        return;
    }
    updateCursor(event->position());
    GridCanvas::mouseMoveEvent(event);
}

void PrismCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingIncidentRay) {
        m_draggingIncidentRay = false;
        releaseMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

bool PrismCanvas::event(QEvent* event) {
    if (event->type() == QEvent::UngrabMouse && m_draggingIncidentRay) {
        m_draggingIncidentRay = false;
        setCursor(Qt::ArrowCursor);
    }
    return GridCanvas::event(event);
}

// ============================================================================ double slit
WaveCanvas::WaveCanvas(QWidget* parent) : GridCanvas(parent) { setMinimumSize(220, 230); }

void WaveCanvas::setInput(const SlitInput& in, bool wavefronts, bool whiteLight) {
    m_in = in; m_wavefronts = wavefronts; m_whiteLight = whiteLight;
    update();
}

void WaveCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const double cy = a.top() + a.height() * 0.50, bx = a.left() + 106, sx = a.right() - 76;
    const QPointF S1(bx, cy - 22), S2(bx, cy + 22);
    const QColor light = m_whiteLight ? t.text : spectralInk(m_in.wavelengthNm);
    QColor wave = light; wave.setAlpha(m_wavefronts ? 185 : 70);

    text(p, QPointF(14, a.top() + 18), m_whiteLight ? "White light" : "Plane wave", t.text, 10);
    for (int k = -2; k <= 2; ++k) ray(p, QPointF(a.left() + 14, cy + k * 32), QPointF(bx - 12, cy + k * 32), light, 1.8, -1);

    p.save();
    p.setClipRect(QRectF(bx, a.top(), sx - bx, a.height()));
    p.setBrush(Qt::NoBrush);
    // While the simulation runs the wavefronts expand continuously; at phase 0 the
    // rings sit exactly on the static diagram's radii.
    const double waveOffset = animationPhase() > 0.0 ? std::fmod(animationPhase(), 1.0) * 19.0 : 0.0;
    for (const QPointF& s : {S1, S2})
        for (double r = 14 + waveOffset; r < sx - bx + 30; r += 19) {
            p.setPen(QPen(wave, 1.3));
            p.drawEllipse(s, r, r);
        }
    p.restore();

    partLine(p, QPointF(bx, a.top() + 26), QPointF(bx, S1.y() - 5), t.sage, 1.8);
    partLine(p, QPointF(bx, S1.y() + 5), QPointF(bx, S2.y() - 5), t.sage, 1.8);
    partLine(p, QPointF(bx, S2.y() + 5), QPointF(bx, a.bottom() - 26), t.sage, 1.8);
    p.setPen(QPen(t.sage, 1.8));
    p.drawLine(QPointF(sx, a.top() + 30), QPointF(sx, a.bottom() - 30));
    p.setPen(Qt::NoPen);
    p.setBrush(t.amber);
    p.drawEllipse(S1, 3.5, 3.5);
    p.drawEllipse(S2, 3.5, 3.5);
    text(p, S1 + QPointF(8, -4), "S₁", t.text, 9);
    text(p, S2 + QPointF(8, 12), "S₂", t.text, 9);
    text(p, QPointF(sx - 24, a.top() + 18), "Screen", t.text, 10);

    const double lambda = m_in.wavelengthNm * 1e-9;
    const double separation = m_in.separationMm * 1e-3;
    const double slitWidth = m_in.slitWidthMm * 1e-3;
    const int maximumOrder = 6;
    int visibleOrder = maximumOrder;
    double physicalHalfRange = 0.0;
    for (int order = 1; order <= maximumOrder; ++order) {
        const double fringeY = PC::screenPositionForPathDifference(order * lambda, m_in.screenM, separation);
        if (!std::isfinite(fringeY)) {
            visibleOrder = order - 1;
            break;
        }
        physicalHalfRange = fringeY;
    }
    if (!(physicalHalfRange > 0.0))
        physicalHalfRange = std::max(lambda * m_in.screenM / separation, 1e-9) * maximumOrder;
    physicalHalfRange *= 1.08;                          // leave room around the outer bright order
    const double displayHalfHeight = std::max(18.0, std::min(cy - (a.top() + 38.0), (a.bottom() - 38.0) - cy));
    const auto screenY = [&](double physicalY) { return cy - physicalY / physicalHalfRange * displayHalfHeight; };
    const auto intensityAt = [&](double physicalY) {
        double value = PC::relativeIntensityUnequal(physicalY, lambda, m_in.screenM, separation, m_in.intensityRatio);
        if (m_in.showEnvelope && slitWidth > 0.0)
            value *= PC::singleSlitEnvelope(physicalY, lambda, m_in.screenM, slitWidth);
        return std::clamp(value, 0.0, 1.0);
    };

    // These ticks use the exact path-difference equation and are rescaled for legibility:
    // colored marks are constructive orders (Δr = mλ), dim marks are destructive orders
    // (Δr = (m + ½)λ). They illustrate the physics; the plotted profile is the numerical result.
    p.save();
    p.setClipRect(QRectF(sx + 7, a.top() + 30, 28, a.height() - 60));
    p.setPen(Qt::NoPen);
    if (m_whiteLight) {
        static constexpr double kBands[] = {420.0, 470.0, 520.0, 565.0, 610.0, 655.0};
        const double topY = cy - displayHalfHeight;
        const double botY = cy + displayHalfHeight;
        constexpr int kRows = 120;
        const double rowH = std::max(1.0, (botY - topY) / kRows + 0.6);
        for (int row = 0; row < kRows; ++row) {
            const double py = topY + (botY - topY) * (row + 0.5) / kRows;
            const double physY = (cy - py) / displayHalfHeight * physicalHalfRange;
            double rSum = 0.0, gSum = 0.0, bSum = 0.0;
            for (double bandNm : kBands) {
                const double lamBand = bandNm * 1e-9;
                double val = PC::relativeIntensityUnequal(physY, lamBand, m_in.screenM, separation, m_in.intensityRatio);
                if (m_in.showEnvelope && slitWidth > 0.0)
                    val *= PC::singleSlitEnvelope(physY, lamBand, m_in.screenM, slitWidth);
                val = std::clamp(val, 0.0, 1.0);
                const QColor cBand = spectralInk(bandNm);
                rSum += val * cBand.redF();
                gSum += val * cBand.greenF();
                bSum += val * cBand.blueF();
            }
            const double inv = 1.0 / 3.4;
            const QColor rowCol = QColor::fromRgbF(
                static_cast<float>(std::clamp(t.canvas.redF() * 0.25 + rSum * inv, 0.0, 1.0)),
                static_cast<float>(std::clamp(t.canvas.greenF() * 0.25 + gSum * inv, 0.0, 1.0)),
                static_cast<float>(std::clamp(t.canvas.blueF() * 0.25 + bSum * inv, 0.0, 1.0)));
            p.setBrush(rowCol);
            p.drawRect(QRectF(sx + 8, py - rowH * 0.5, 24, rowH));
        }
    } else {
        for (int order = -visibleOrder; order <= visibleOrder; ++order) {
            const double physicalY = PC::screenPositionForPathDifference(order * lambda, m_in.screenM, separation);
            if (!std::isfinite(physicalY)) continue;
            const double fringeIntensity = intensityAt(physicalY);
            if (fringeIntensity < 0.015) continue;                 // an order missing under the finite-width envelope
            QColor fringe = light;
            fringe.setAlpha(45 + static_cast<int>(std::lround(180 * fringeIntensity)));
            p.setBrush(fringe);
            p.drawRoundedRect(QRectF(sx + 8, screenY(physicalY) - 3, 24, 6), 3, 3);
        }
        for (int order = -visibleOrder; order < visibleOrder; ++order) {
            const double targetDifference = (order + 0.5) * lambda;
            const double physicalY = PC::screenPositionForPathDifference(targetDifference, m_in.screenM, separation);
            if (!std::isfinite(physicalY)) continue;
            const double residual = intensityAt(physicalY);
            QColor darkMark = t.dim;
            darkMark.setAlpha(150);
            p.setBrush(darkMark);
            p.drawRoundedRect(QRectF(sx + 11, screenY(physicalY) - 1, 18, 2), 1, 1);
            if (residual > 0.015) {
                QColor residualLight = light;
                residualLight.setAlpha(static_cast<int>(std::lround(170 * residual)));
                p.setBrush(residualLight);
                p.drawRoundedRect(QRectF(sx + 11, screenY(physicalY) - 1, 18, 2), 1, 1);
            }
        }
    }
    p.restore();
    if (m_in.showEnvelope && slitWidth > 0.0)
        text(p, QPointF(sx - 4, a.bottom() - 31), "Fringe brightness follows the sinc² envelope", t.muted, 8, Qt::AlignRight);

    const int displayedOrder = std::clamp(m_in.order, -visibleOrder, visibleOrder);
    double selectedPosition = m_in.order == displayedOrder
        ? (m_in.useExactFormula
            ? PC::fringePositionExact(m_in.order, lambda, m_in.screenM, separation)
            : PC::fringePosition(m_in.order, lambda, m_in.screenM, separation))
        : PC::screenPositionForPathDifference(displayedOrder * lambda, m_in.screenM, separation);
    if (!std::isfinite(selectedPosition)) selectedPosition = 0.0;
    const double selectedPixelY = screenY(selectedPosition);
    for (const QPointF& s : {S1, S2}) ray(p, s, QPointF(sx, selectedPixelY), t.text, 1, -1, Qt::DashLine);
    for (const QPointF& s : {S1, S2}) ray(p, s, QPointF(sx, cy), t.text, 1, -1, Qt::DashLine);
    text(p, QPointF(sx - 10, selectedPixelY - 8), QString("m = %1%2").arg(m_in.order).arg(displayedOrder == m_in.order ? QString() : QString(" · off-scale")),
         t.amber, 9, Qt::AlignRight);
    text(p, QPointF(sx - 10, cy + 12), "m = 0", t.amber, 9, Qt::AlignRight);

    text(p, QPointF(a.left() + 14, cy + 105), QString(" ") + QString::number(m_in.separationMm, 'g', 4) + " mm", t.amber, 10);
    text(p, QPointF((bx + sx) / 2, cy + 128), QString(" ") + QString::number(m_in.screenM, 'f', 3) + " m", t.text, 10, Qt::AlignHCenter);
    text(p, QPointF(a.left() + 14, a.bottom() - 14), "Bright: Δr = mλ   ·   dark: Δr = (m + ½)λ", t.muted, 8);
}


// ============================================================================ the six diagrams of the second Figma batch
namespace {
QColor mix(const QColor& a, const QColor& b, double t) {
    t = std::clamp(t, 0.0, 1.0);
    // QColor's floating-point constructor takes floats; narrow explicitly after interpolation.
    const auto blend = [t](double first, double second) {
        return static_cast<float>(first + (second - first) * t);
    };
    return QColor::fromRgbF(blend(a.redF(), b.redF()), blend(a.greenF(), b.greenF()), blend(a.blueF(), b.blueF()));
}
} // namespace

QColor spectralInk(double wavelengthNm, double darken) {
    const Theme& t = th();
    const Rgb rgb = Spectrum::wavelengthToRgb(wavelengthNm);
    if (rgb.zero()) return t.lime;
    QColor ink = QColor::fromRgbF(float(rgb.r), float(rgb.g), float(rgb.b));
    if (t.dark) ink = mix(ink, QColor(0x28, 0x28, 0x28), 0.15);
    else ink = mix(QColor(0, 0, 0), ink, darken);
    return ink;
}

/// The same colour for a filled area: violet and deep blue are barely distinguishable from a dark canvas, so on a
/// dark theme they are lifted toward white before the alpha is applied. Keeps the hue, raises the lightness.
/// Nothing outside this file needs it, so it stays internal.
namespace {
QColor spectralFill(double wavelengthNm) {
    const Theme& t = th();
    QColor ink = spectralInk(wavelengthNm, 0.55);
    if (t.dark && wavelengthNm < 500.0) ink = mix(ink, QColor(255, 255, 255), 0.35);
    return ink;
}
} // namespace

void NewtonCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing, true);
    const int m = static_cast<int>(std::lround(std::max(0.0, m_in.order)));
    const bool transmitted = m_in.transmitted;
    const double order = transmitted ? m + 0.5 : double(m);                  // transmitted dark rings sit at half orders
    const double lam = m_in.lambdaNm * 1e-9, r = std::sqrt(order * lam * m_in.radiusM / m_in.n);
    text(p, QPointF(14, a.top() + 18), QString("R = ") + num(m_in.radiusM, 4) + " m", t.amber, 10);

    // Left column: plano-convex lens resting on flat glass plate (zero overlap with the interference aperture)
    const double leftZoneRight = a.left() + a.width() * 0.48;
    const double cx = (a.left() + 18.0 + leftZoneRight) / 2.0;
    const double hw = std::max(48.0, (leftZoneRight - (a.left() + 18.0)) / 2.0 - 8.0);
    const double y0 = a.top() + 42.0;
    const QRectF plate(cx - hw - 6.0, a.top() + a.height() * 0.40, 2.0 * hw + 12.0, 12.0);
    const double yb = plate.top() - 20.0;
    QPainterPath lens;
    lens.moveTo(cx - hw, y0);
    lens.lineTo(cx + hw, y0);
    lens.lineTo(cx + hw, yb);
    lens.quadTo(cx, 2.0 * plate.top() - yb, cx - hw, yb);
    lens.closeSubpath();
    QColor glass = t.blue;
    glass.setAlpha(44);
    p.setPen(QPen(t.sage, 1.5));
    p.setBrush(glass);
    p.drawPath(lens);
    p.setBrush(Qt::NoBrush);
    p.drawRect(plate);
    text(p, QPointF(cx - hw + 10.0, y0 + 18.0), "Glass lens", t.muted, 9);
    text(p, QPointF(cx - hw + 10.0, plate.top() - 6.0), QString("n = ") + num(m_in.n, 4), t.muted, 9);
    text(p, QPointF(cx, plate.bottom() + 15.0), "Contact · t = 0", t.muted, 9, Qt::AlignHCenter);
    const double gx = cx + hw * 0.58;
    const double k = (plate.top() - yb) / (hw * hw);                         // gap at x: parabola of the curved face
    const double gap = k * (gx - cx) * (gx - cx);
    p.setPen(QPen(t.text, 1.6));
    p.drawLine(QPointF(gx, plate.top() - gap), QPointF(gx, plate.top()));
    text(p, QPointF(gx + 5.0, plate.top() - gap / 2.0 + 3.0), "t(r)", t.muted, 9);

    // Right column: antialiased vector interference rings following r_m = sqrt(m * lambda * R / n)
    const double rightAvailW = a.right() - (leftZoneRight + 16.0) - 20.0;
    const double rightAvailH = a.height() - 48.0;
    const double discRadius = std::clamp(std::min(rightAvailW, rightAvailH) / 2.0, 44.0, 145.0);
    const QPointF c(a.right() - discRadius - 22.0, a.bottom() - discRadius - 18.0);
    const double rs = 0.78 * discRadius / std::sqrt(std::max(1.0, order));
    const QColor fringeInk = spectralInk(m_in.lambdaNm);

    QRadialGradient ringGrad(c, discRadius);
    constexpr int kStops = 160;
    static constexpr double kWhiteBands[] = {415.0, 455.0, 500.0, 545.0, 585.0, 625.0, 665.0};
    const double refLamNm = std::max(380.0, m_in.lambdaNm);
    for (int i = 0; i < kStops; ++i) {
        const double frac = static_cast<double>(i) / (kStops - 1);
        const double rho = frac * discRadius;
        if (m_whiteLight) {
            double rAcc = 0.0, gAcc = 0.0, bAcc = 0.0, wAcc = 0.0;
            for (double bandNm : kWhiteBands) {
                const double mmBand = (rho * rho) / std::max(1e-9, rs * rs) * (refLamNm / bandNm);
                const double bandI = transmitted ? std::pow(std::cos(std::numbers::pi * mmBand), 2)
                                                 : std::pow(std::sin(std::numbers::pi * mmBand), 2);
                const QColor cBand = spectralInk(bandNm);
                rAcc += bandI * cBand.redF();
                gAcc += bandI * cBand.greenF();
                bAcc += bandI * cBand.blueF();
                wAcc += bandI;
            }
            const double meanI = std::clamp(wAcc / std::size(kWhiteBands), 0.0, 1.0);
            const QColor polyCol = wAcc > 1e-6
                ? QColor::fromRgbF(static_cast<float>(std::clamp(rAcc / wAcc, 0.0, 1.0)),
                                   static_cast<float>(std::clamp(gAcc / wAcc, 0.0, 1.0)),
                                   static_cast<float>(std::clamp(bAcc / wAcc, 0.0, 1.0)))
                : t.canvas;
            ringGrad.setColorAt(frac, mix(t.canvas, polyCol, meanI));
        } else {
            const double mm = (rho * rho) / std::max(1e-9, rs * rs);
            const double intensity = transmitted ? std::pow(std::cos(std::numbers::pi * mm), 2)
                                                 : std::pow(std::sin(std::numbers::pi * mm), 2);
            ringGrad.setColorAt(frac, mix(t.canvas, fringeInk, intensity));
        }
    }
    p.setPen(QPen(t.border, 1.2));
    p.setBrush(ringGrad);
    p.drawEllipse(c, discRadius, discRadius);

    // Crisp vector dark-ring contours at exact physical radii r_k = sqrt(k * lambda * R / n)
    p.setBrush(Qt::NoBrush);
    if (!m_whiteLight) {
        const double maxOrderVisible = (discRadius * discRadius) / std::max(1e-9, rs * rs);
        QColor darkStroke = t.canvas;
        darkStroke.setAlpha(185);
        p.setPen(QPen(darkStroke, 1.1));
        for (int kRing = 1; kRing <= std::min(40, static_cast<int>(std::floor(maxOrderVisible))); ++kRing) {
            const double rk = rs * std::sqrt(transmitted ? (kRing - 0.5) : double(kRing));
            if (rk > 1.5 && rk < discRadius - 1.5)
                p.drawEllipse(c, rk, rk);
        }
    }

    // Selected order contour (tinted from the beam hue toward neutral text so channel dominance stays pure)
    const double rSelPx = rs * std::sqrt(std::max(0.0, order));
    if (rSelPx > 1.5 && rSelPx < discRadius - 1.0) {
        QColor markerPen = m_whiteLight ? t.text : mix(fringeInk, t.text, 0.45);
        p.setPen(QPen(markerPen, 1.5, Qt::DashLine));
        p.drawEllipse(c, rSelPx, rSelPx);
    }

    // Travelling sheen while the simulation runs: a soft band sweeps around the ring field,
    // clipped to the disc so the contours and labels outside it stay untouched.
    if (canvasAnimationPhase() > 0.0) {
        p.save();
        QPainterPath discClip;
        discClip.addEllipse(c, discRadius, discRadius);
        p.setClipPath(discClip);
        p.translate(c);
        p.rotate(canvasAnimationPhase() * 360.0);
        QColor sheen = t.text;
        sheen.setAlpha(46);
        QColor sheenClear = sheen;
        sheenClear.setAlpha(0);
        QLinearGradient sheenGrad(-discRadius, 0, discRadius, 0);
        sheenGrad.setColorAt(0.0, sheenClear);
        sheenGrad.setColorAt(0.42, sheenClear);
        sheenGrad.setColorAt(0.5, sheen);
        sheenGrad.setColorAt(0.58, sheenClear);
        sheenGrad.setColorAt(1.0, sheenClear);
        p.setPen(Qt::NoPen);
        p.fillRect(QRectF(-discRadius, -discRadius, 2 * discRadius, 2 * discRadius), sheenGrad);
        p.restore();
    }
    text(p, QPointF(c.x(), c.y() - discRadius - 8.0),
         m_whiteLight ? "WHITE LIGHT · SPECTRUM" : (transmitted ? "TRANSMITTED RINGS" : "REFLECTED RINGS"),
         t.amber, 9, Qt::AlignHCenter);

    const double infoTop = std::max(plate.bottom() + 34.0, a.top() + a.height() * 0.58);
    text(p, QPointF(14, infoTop), transmitted ? "TRANSMITTED FIELD" : "REFLECTED FIELD", t.amber, 10);
    const QString sub = m < 10 ? QString(QChar(0x2080 + m)) : QString("(m)");
    text(p, QPointF(14, infoTop + 18), transmitted ? "Bright center · first dark at m = ½" : "Dark center · m = 0", t.muted, 9);
    text(p, QPointF(14, infoTop + 34), QString("m = ") + QString::number(m) + QString("   ·   r") + sub + QString(" = ") + num(r * 1e3, 4) + " mm", t.text, 9);
    text(p, QPointF(14, infoTop + 50), QString("D") + sub + QString(" = ") + num(2 * r * 1e3, 4) + " mm", t.text, 9);
    text(p, QPointF(14, a.bottom() - 14), transmitted ? "Dark rings: 2nt = (m + ½)λ" : "Dark rings: 2nt = mλ", t.muted, 9);
}

MichelsonCanvas::MichelsonCanvas(QWidget* parent) : GridCanvas(parent) {
    setMinimumSize(300, 280);
    setMouseTracking(true);
    setAccessibleName("Michelson interferometer optical bench");
    setAccessibleDescription("In the laser-wavelength view drag movable M1 vertically; in the legacy views drag M2 horizontally.");
    setToolTip("Drag the amber movable mirror. M1 displacement d is active in Laser wavelength mode.");
}

QPointF MichelsonCanvas::movableMirrorCenter() const {
    const double splitterX = width() * 0.40;
    const double referenceY = bsY();
    if (m_display.wavelengthMode) {
        const double homeY = referenceY - 70.0;
        const double d = std::clamp(m_display.displacementUm, -kMaxInteractiveTravelUm, kMaxInteractiveTravelUm);
        return QPointF(splitterX, homeY - d * kMichelsonPixelsPerUm);
    }
    const double m2x = width() - 70.0;
    const double travel = std::clamp(m_display.displacementUm, -kMaxInteractiveTravelUm, kMaxInteractiveTravelUm);
    return QPointF(m2x + travel * kMichelsonPixelsPerUm, referenceY);
}

double MichelsonCanvas::bsY() const { return height() * 0.48; }

QRectF MichelsonCanvas::fringeFieldRect() const {
    const QRectF area(rect());
    const double fieldBottom = area.bottom() - 20.0;
    const double mirrorClearanceTop = area.top() + area.height() * 0.48 + 28.0;
    const double availableHeight = std::max(72.0, fieldBottom - mirrorClearanceTop);
    const double targetSize = std::min({area.width() * 0.42, area.height() * 0.44, 220.0, availableHeight});
    const int imageSize = std::clamp(static_cast<int>(std::lround(targetSize)), 72, 220);
    return QRectF(area.right() - imageSize - 8.0, fieldBottom - imageSize, imageSize, imageSize);
}

bool MichelsonCanvas::isNearMovableMirror(const QPointF& point) const {
    const QPointF mirror = movableMirrorCenter();
    const QRectF hit = m_display.wavelengthMode
        ? QRectF(mirror.x() - 28.0, mirror.y() - 11.0, 56.0, 22.0)
        : QRectF(mirror.x() - 12.0, mirror.y() - 28.0, 24.0, 56.0);
    return hit.contains(point);
}

void MichelsonCanvas::mousePressEvent(QMouseEvent* event) {
    if (m_mirrorMovable && event->button() == Qt::LeftButton && isNearMovableMirror(event->position())) {
        m_draggingMirror = true;
        const QPointF center = movableMirrorCenter();
        m_dragOffsetX = event->position().x() - center.x();
        m_dragOffsetY = event->position().y() - center.y();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    event->ignore();
}

void MichelsonCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingMirror) {
        double displacement = 0.0;
        if (m_display.wavelengthMode) {
            const double homeY = bsY() - 70.0;
            const double centerY = event->position().y() - m_dragOffsetY;
            displacement = (homeY - centerY) / kMichelsonPixelsPerUm;
            displacement = std::clamp(displacement, -kMaxInteractiveTravelUm, kMaxInteractiveTravelUm);
        } else {
            const double m2HomeX = width() - 70.0;
            const double centerX = event->position().x() - m_dragOffsetX;
            displacement = (centerX - m2HomeX) / kMichelsonPixelsPerUm;
            displacement = std::clamp(displacement, -kMaxInteractiveTravelUm, kMaxInteractiveTravelUm);
        }
        emit mirrorDisplacementChanged(std::round(displacement * 10000.0) / 10000.0);
        event->accept();
        return;
    }
    setCursor(m_mirrorMovable && isNearMovableMirror(event->position()) ? Qt::OpenHandCursor : Qt::ArrowCursor);
    event->ignore();
}

void MichelsonCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingMirror) {
        m_draggingMirror = false;
        setCursor(m_mirrorMovable && isNearMovableMirror(event->position()) ? Qt::OpenHandCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }
    event->ignore();
}

void MichelsonCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& theme = th();
    const double dUm = m_display.displacementUm;
    const QPointF splitter(a.left() + a.width() * 0.40, a.top() + a.height() * 0.48);
    const double m1HomeY = splitter.y() - 70.0;
    const double m1Y = m_display.wavelengthMode ? m1HomeY - dUm * kMichelsonPixelsPerUm : m1HomeY;
    const double m2HomeX = a.right() - 70.0;
    const double m2X = m_display.wavelengthMode ? m2HomeX : m2HomeX + dUm * kMichelsonPixelsPerUm;
    const QPointF m1(splitter.x(), m1Y);
    const QPointF m2(m2X, splitter.y());
    const QPointF source(a.left() + 32.0, splitter.y());
    const QPointF detector(splitter.x(), a.bottom() - 76.0);
    const double dDisplay = std::clamp(dUm, -kMaxInteractiveTravelUm, kMaxInteractiveTravelUm);
    // One laser, one colour: both arms carry the same wavelength, so both are drawn in it. The returning half of
    // an arm is drawn lighter, which is what distinguishes the two directions rather than a second hue.
    const QColor beam = spectralInk(m_display.wavelengthNm);
    const QColor returnBeam = mix(theme.canvas, beam, 0.55);

    platedText(p, QPointF(a.left() + 12, a.top() + 16),
         m_display.wavelengthMode ? "MICHELSON · LASER WAVELENGTH" : "MICHELSON · INTERFEROMETER",
         theme.amber, 10, Qt::AlignLeft, true);

    // Two perpendicular arms recombine at the beam splitter; all optical labels occupy fixed callout zones.
    ray(p, source + QPointF(8, 0), QPointF(splitter.x() - 14, splitter.y()), beam, 1.8);
    ray(p, QPointF(splitter.x() - 4, splitter.y() - 14), QPointF(m1.x() - 4, m1.y() + 4), beam, 1.6);
    ray(p, QPointF(m1.x() + 4, m1.y() + 4), QPointF(splitter.x() + 4, splitter.y() - 14), returnBeam, 1.3);
    ray(p, QPointF(splitter.x() + 14, splitter.y() - 4), QPointF(m2.x() - 4, splitter.y() - 4), beam, 1.6);
    ray(p, QPointF(m2.x() - 4, splitter.y() + 4), QPointF(splitter.x() + 14, splitter.y() + 4), returnBeam, 1.3);
    ray(p, QPointF(splitter.x(), splitter.y() + 14), detector, beam, 1.8);

    p.setPen(QPen(theme.sage, 1.8));
    p.setBrush(theme.card);
    p.drawRoundedRect(QRectF(splitter.x() - 11, splitter.y() - 11, 22, 22), 3, 3);
    p.drawLine(QPointF(splitter.x() - 11, splitter.y() + 11), QPointF(splitter.x() + 11, splitter.y() - 11));

    // Compensating plate CP matches the glass thickness of BS in the other arm.
    p.setPen(QPen(theme.blue, 3.0, Qt::SolidLine, Qt::RoundCap));
    const double cpY = splitter.y() - 34.0;
    p.drawLine(QPointF(splitter.x() - 8, cpY), QPointF(splitter.x() + 8, cpY));
    p.drawLine(QPointF(splitter.x() - 8, cpY + 5), QPointF(splitter.x() + 8, cpY + 5));

    // M1 and M2 mirror faces, with the movable face and its grab target highlighted amber.
    // The movable face carries the travelling pulses; the fixed face stays plain.
    if (m_display.wavelengthMode) {
        partLine(p, QPointF(m1.x() - 20, m1.y()), QPointF(m1.x() + 20, m1.y()), theme.amber, 4.0);
        p.setPen(QPen(theme.sage, 4.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(m2.x(), m2.y() - 20), QPointF(m2.x(), m2.y() + 20));
    } else {
        p.setPen(QPen(theme.sage, 4.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(m1.x() - 20, m1.y()), QPointF(m1.x() + 20, m1.y()));
        partLine(p, QPointF(m2.x(), m2.y() - 20), QPointF(m2.x(), m2.y() + 20), theme.amber, 4.0);
    }

    p.setPen(QPen(theme.dim, 1, Qt::DashLine));
    if (m_display.wavelengthMode && std::fabs(dUm) > 1e-5)
        p.drawLine(QPointF(m1.x() + 25, m1.y()), QPointF(m1.x() + 25, m1HomeY));
    if (!m_display.wavelengthMode && std::fabs(dUm) > 1e-5)
        p.drawLine(QPointF(m2HomeX, splitter.y() - 24), QPointF(m2HomeX, splitter.y() + 24));

    platedText(p, QPointF(source.x(), source.y() - 18), "S · laser", theme.text, 9, Qt::AlignHCenter);
    platedText(p, QPointF(splitter.x(), splitter.y() + 26), "BS · beam splitter", theme.text, 9, Qt::AlignHCenter);
    platedText(p, QPointF(splitter.x() + 18, cpY + 14), "CP · compensator", theme.blue, 8);
    platedText(p, QPointF(splitter.x() - 10, (splitter.y() + m1.y()) / 2), "M1 arm", theme.muted, 8, Qt::AlignRight);
    platedText(p, QPointF((splitter.x() + m2.x()) / 2, splitter.y() - 12), "M2 arm", theme.muted, 8, Qt::AlignHCenter);
    platedText(p, QPointF(m1.x() - 24, m1.y() + (m_display.wavelengthMode ? 18.0 : -11.0)),
         m_display.wavelengthMode ? "M1 · movable" : "M1 · fixed",
         m_display.wavelengthMode ? theme.amber : theme.muted, 9, Qt::AlignRight);
    platedText(p, QPointF(m2.x() - 7, m2.y() - 27), m_display.wavelengthMode ? "M2 · fixed" : "M2 · movable",
         m_display.wavelengthMode ? theme.muted : theme.amber, 9, Qt::AlignRight);
    platedText(p, QPointF(detector.x(), detector.y() + 14), "Detector", theme.muted, 9, Qt::AlignHCenter);

    if (m_display.wavelengthMode) {
        // Virtual images are shown in a separate, dimensioned inset so they do not imply
        // that the schematic arm lengths are to scale.
        mathText(p, QPointF(a.right() - 86, a.top() + 38), "M1′ ↕ M2 = d", theme.blue, 8);
        const double mirrorSeparation = 8.0 * std::fabs(dUm);
        const double mirrorY = a.top() + 68.0;
        const double mirrorX0 = a.right() - 124.0;
        const double mirrorX1 = a.right() - 92.0;
        p.setPen(QPen(theme.blue, 2.0, Qt::DashLine));
        p.drawLine(QPointF(mirrorX0, mirrorY - mirrorSeparation / 2.0),
                   QPointF(mirrorX1, mirrorY - mirrorSeparation / 2.0));
        p.drawLine(QPointF(mirrorX0, mirrorY + mirrorSeparation / 2.0),
                   QPointF(mirrorX1, mirrorY + mirrorSeparation / 2.0));
        mathText(p, QPointF(a.left() + 12, a.top() + 38), "S₁ ↕ S₂ = 2d", theme.muted, 8);
        const double sourceSeparation = 2.0 * mirrorSeparation;
        const QPointF virtualSource(a.left() + 19, a.top() + 88);
        p.setPen(QPen(theme.blue, 1.2));
        p.setBrush(theme.blue);
        p.drawEllipse(QPointF(virtualSource.x(), virtualSource.y() - sourceSeparation / 2.0), 2.5, 2.5);
        p.drawEllipse(QPointF(virtualSource.x(), virtualSource.y() + sourceSeparation / 2.0), 2.5, 2.5);
        p.setPen(QPen(theme.blue, 1, Qt::DashLine));
        p.drawLine(QPointF(virtualSource.x(), virtualSource.y() - sourceSeparation / 2.0),
                   QPointF(virtualSource.x(), virtualSource.y() + sourceSeparation / 2.0));
    }

    // A sampled interference field produced by WaveExperiments::michelsonDisplayData. Scale the
    // inset with the canvas, but keep it in the clear bay below M2 and above the readout so the
    // circular pattern is legible without covering the optical bench.
    const QRectF fieldRect = fringeFieldRect();
    const int imageSize = qRound(fieldRect.width());
    const int resolution = m_display.fieldResolution;
    const QColor fringeColor = spectralFill(m_display.wavelengthNm);
    const QPointF fieldTopLeft = fieldRect.topLeft();
    p.setRenderHint(QPainter::Antialiasing, true);
    if (resolution > 0 && m_display.circularIntensity.size() == static_cast<std::size_t>(resolution * resolution)) {
        // Check whether the field is radially symmetric (untilt Haidinger rings) vs tilted Fizeau wedge fringes
        const int mid = resolution / 2;
        const double leftVal = m_display.circularIntensity[static_cast<std::size_t>(mid * resolution + std::max(0, mid - resolution / 4))];
        const double rightVal = m_display.circularIntensity[static_cast<std::size_t>(mid * resolution + std::min(resolution - 1, mid + resolution / 4))];
        const double upVal = m_display.circularIntensity[static_cast<std::size_t>(std::max(0, mid - resolution / 4) * resolution + mid)];
        const bool symmetric = std::fabs(leftVal - rightVal) < 1e-3 && std::fabs(leftVal - upVal) < 1e-3;
        if (symmetric) {
            QRadialGradient grad(fieldRect.center(), fieldRect.width() / 2.0);
            const int halfRes = std::max(1, resolution / 2);
            for (int i = 0; i <= halfRes; ++i) {
                const double frac = static_cast<double>(i) / halfRes;
                const double fx = mid + frac * (resolution / 2.0 - 0.5);
                const int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, resolution - 1);
                const int x1 = std::clamp(x0 + 1, 0, resolution - 1);
                const double alpha = fx - x0;
                const double v0 = std::max(0.0, m_display.circularIntensity[static_cast<std::size_t>(mid * resolution + x0)]);
                const double v1 = std::max(0.0, m_display.circularIntensity[static_cast<std::size_t>(mid * resolution + x1)]);
                grad.setColorAt(frac, mix(theme.canvas, fringeColor, v0 + (v1 - v0) * alpha));
            }
            p.setPen(QPen(theme.border, 1.1));
            p.setBrush(grad);
            p.drawEllipse(fieldRect);
        } else {
            const qreal pixelRatio = std::max<qreal>(1.0, devicePixelRatioF());
            const int rasterSize = std::max(1, qRound(imageSize * pixelRatio));
            QImage field(rasterSize, rasterSize, QImage::Format_ARGB32_Premultiplied);
            field.setDevicePixelRatio(pixelRatio);
            field.fill(Qt::transparent);
            for (int y = 0; y < rasterSize; ++y) {
                for (int x = 0; x < rasterSize; ++x) {
                    const double nx = (x + 0.5 - rasterSize / 2.0) / (rasterSize / 2.0);
                    const double ny = (y + 0.5 - rasterSize / 2.0) / (rasterSize / 2.0);
                    if (nx * nx + ny * ny > 1.0) continue;
                    const double gx = std::clamp((x + 0.5) * resolution / rasterSize - 0.5, 0.0, resolution - 1.001);
                    const double gy = std::clamp((y + 0.5) * resolution / rasterSize - 0.5, 0.0, resolution - 1.001);
                    const int x0 = static_cast<int>(gx), y0 = static_cast<int>(gy);
                    const double tx = gx - x0, ty = gy - y0;
                    const auto at = [&](int ix, int iy) {
                        return std::max(0.0, m_display.circularIntensity[static_cast<std::size_t>(iy * resolution + ix)]);
                    };
                    const double val = (1 - ty) * ((1 - tx) * at(x0, y0) + tx * at(x0 + 1, y0)) +
                                       ty * ((1 - tx) * at(x0, y0 + 1) + tx * at(x0 + 1, y0 + 1));
                    field.setPixelColor(x, y, mix(theme.canvas, fringeColor, val));
                }
            }
            p.save();
            QPainterPath clip;
            clip.addEllipse(fieldRect);
            p.setClipPath(clip);
            p.drawImage(fieldRect, field);
            p.restore();
            p.setPen(QPen(theme.border, 1.1));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(fieldRect);
        }
    } else {
        p.setPen(QPen(theme.border, 1.1));
        p.setBrush(theme.canvas);
        p.drawEllipse(fieldRect);
    }
    platedText(p, QPointF(fieldTopLeft.x() + imageSize / 2.0, fieldTopLeft.y() - 7), "FRINGE VIEW", theme.amber, 8, Qt::AlignHCenter);

    // Detector response: the same sampled phase as a one-dimensional trace in the band between
    // the Detector label and the metrics row (drawn only when the canvas has room for it).
    if (!m_display.detectorIntensity.empty() && a.height() > 320.0) {
        const double stripW = std::min(96.0, a.width() * 0.26);
        const double stripH = 10.0;
        const QRectF strip(detector.x() - stripW / 2, a.bottom() - 52.0, stripW, stripH);
        p.setPen(QPen(theme.border, 1));
        p.setBrush(theme.card);
        p.drawRoundedRect(strip, 3, 3);
        QPainterPath trace;
        const qsizetype count = m_display.detectorIntensity.size();
        const double lastSample = static_cast<double>(std::max<qsizetype>(1, count - 1));
        for (qsizetype i = 0; i < count; ++i) {
            const double sampleFraction = static_cast<double>(i) / lastSample;
            const QPointF pt(strip.left() + 2.0 + (strip.width() - 4.0) * sampleFraction,
                             strip.bottom() - 1.0 - std::clamp(m_display.detectorIntensity[static_cast<std::size_t>(i)], 0.0, 1.0) * (stripH - 2.0));
            if (i == 0) trace.moveTo(pt); else trace.lineTo(pt);
        }
        p.setPen(QPen(beam, 1.2));
        p.setBrush(Qt::NoBrush);
        p.drawPath(trace);
    }

    // Live measurements are laid out in fixed-width cells, with no overlap against the fringe inset.
    const double metricsY = a.bottom() - 10.0;
    const QString phaseText = QString("φ = %1°").arg(m_display.wrappedPhaseDeg, 0, 'f', 1);
    const QString intensityText = QString("I/Imax = %1").arg(m_display.normalizedIntensity, 0, 'f', 3);
    const QString dText = QString("d = %1 µm").arg(dDisplay, 0, 'f', 4);
    const QString deltaText = QString("Δ = %1 nm").arg(m_display.pathDifferenceNm, 0, 'f', 1);
    const QString nText = QString("N = %1").arg(m_display.fringeCount, 0, 'f', 3);
    const QString lambdaText = QString("λ = %1 nm").arg(m_display.wavelengthNm, 0, 'f', 1);
    mathText(p, QPointF(a.left() + 12, metricsY - 46), phaseText, theme.text, 8);
    mathText(p, QPointF(a.left() + 112, metricsY - 46), intensityText, theme.text, 8);
    mathText(p, QPointF(a.left() + 12, metricsY - 28), dText, theme.text, 8);
    mathText(p, QPointF(a.left() + 112, metricsY - 28), deltaText, theme.text, 8);
    mathText(p, QPointF(a.left() + 12, metricsY - 10), nText, theme.text, 8);
    mathText(p, QPointF(a.left() + 112, metricsY - 10), lambdaText, theme.text, 8);
}

void ThinFilmCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const double left = a.left() + 40, right = a.right() - 40;
    const double filmTop = a.top() + a.height() * 0.38;
    const double thick = std::clamp(m_in.thicknessNm / 400.0, 0.12, 1.0) * 90;
    const double filmBot = filmTop + thick;
    const bool transmission = m_in.transmission;
    const bool colours = m_in.colours;
    const bool topRev = m_in.n > 1.0;
    const bool botRev = m_in.n2 > m_in.n;
    const bool oneReversal = topRev != botRev;
    // Snell's law: sin(θₜ) = sin(θ₀)/n (n₀ = 1.0)
    const double sinThetaT = std::sin(std::fabs(m_in.thetaDeg) * kDeg) / m_in.n;
    const double cosThetaT = std::sqrt(std::max(0.0, 1.0 - sinThetaT * sinThetaT));
    const double opd = 2.0 * m_in.n * m_in.thicknessNm * cosThetaT;
    // The model's own R(λ), so the diagram cannot drift from the register and the chart.
    const auto reflectance = [&](double wavelength) {
        return thinFilmReflectance(m_in.thicknessNm, 1.0, m_in.n, m_in.n2, wavelength, m_in.thetaDeg);
    };

    const bool oblique = std::fabs(m_in.thetaDeg) > 0.5;
    // The beam is the chosen wavelength; the film and substrate stay neutral so the light reads as light.
    // In Colours mode the film instead carries the integrated swatch colour and the beam is white light.
    const QColor beam = spectralInk(m_in.lambdaNm);
    const FilmColour fc = colours ? thinFilmColour(m_in.thicknessNm, m_in.n, m_in.n2, m_in.thetaDeg) : FilmColour{};
    const QColor swatch = colours ? QColor(QString::fromStdString(fc.hex)) : QColor();
    text(p, QPointF(14, a.top() + 18), QString(colours ? "FILM COLOUR · WHITE LIGHT" : oblique ? "OBLIQUE INCIDENCE" : "NORMAL INCIDENCE") +
                                    (transmission ? " · TRANSMITTED BEAM" : colours ? "" : " · SINGLE FILM"), t.amber, 10);
    QColor film = t.blue; film.setAlpha(60);
    if (colours) { film = swatch; film.setAlpha(235); }
    QColor sub = t.sage; sub.setAlpha(40);
    p.setPen(Qt::NoPen);
    p.setBrush(film); p.drawRect(QRectF(left, filmTop, right - left, thick));
    p.setBrush(sub); p.drawRect(QRectF(left, filmBot, right - left, a.bottom() - filmBot - 70));
    p.setPen(QPen(t.sage, 1.5)); p.drawLine(QPointF(left, filmTop), QPointF(right, filmTop));
    partLine(p, QPointF(left, filmBot), QPointF(right, filmBot), t.sage, 1.5);
    text(p, QPointF(left + 6, filmTop - 12), "Air · n₀ = 1.0000", t.muted, 10);
    text(p, QPointF(left + 6, filmTop + thick / 2), QString("Film · n = ") + num(m_in.n, 4), t.text, 10);
    text(p, QPointF(left + 6, filmBot + 16), QString("Substrate · n₂ = ") + num(m_in.n2, 4), t.muted, 10);
    const double x0 = a.center().x() - 20;
    const double dy = oblique ? 24.0 : 0.0;
    const double dx = oblique ? 40.0 : 60.0;
    if (oblique) {
        p.setPen(QPen(t.dim, 1, Qt::DashLine));
        p.drawLine(QPointF(x0, a.top() + 40), QPointF(x0, filmBot + 4));   // surface normal θ is measured from
        text(p, QPointF(x0 - dx - 40, a.top() + 44), QString("θ = ") + num(m_in.thetaDeg, 1) + "°", t.muted, 9);
    }
    // A π badge sits on each boundary where the reflected wave reverses (reflection off a higher index).
    if (!colours) {
        if (topRev) text(p, QPointF(x0 - 14, filmTop - 10), "π", t.amber, 11, Qt::AlignRight, true);
        if (botRev) text(p, QPointF(x0 + 22, filmBot + 12), "π", t.amber, 11, Qt::AlignLeft, true);
    }
    if (colours) {
        ray(p, QPointF(x0 - dx, a.top() + 54 - dy), QPointF(x0, filmTop), t.text, 1.8);   // white incident light
        text(p, QPointF(x0 - dx, a.top() + 54 - dy + 16), "white light", t.muted, 9);
        ray(p, QPointF(x0, filmTop), QPointF(x0 + dx, a.top() + 54 + dy), swatch, 2.2);    // reflected film colour
        text(p, QPointF(a.right() - 12, a.top() + 54 + dy), "reflected light", t.text, 10, Qt::AlignRight);
        if (a.width() > 380.0) {
            const QRectF box(a.right() - 108, a.top() + 34, 96, 34);
            p.setPen(QPen(t.border, 1));
            p.setBrush(swatch);
            p.drawRoundedRect(box, 4, 4);
            text(p, QPointF(box.center().x(), box.bottom() + 14), "film colour", t.muted, 8, Qt::AlignHCenter);
        }
        // Reflected spectrum: every visible wavelength, bright where R(λ) is high, with the chosen λ marked.
        const QRectF strip(left, a.bottom() - 118, right - left, 18);
        const int stripSteps = 240;
        for (int i = 0; i < stripSteps; ++i) {
            const double w = 400.0 + 300.0 * i / (stripSteps - 1);
            QColor band = spectralInk(w);
            band.setAlpha(static_cast<int>(35 + 220 * reflectance(w)));
            p.setPen(QPen(band, strip.width() / stripSteps + 0.5));
            const double x = strip.left() + strip.width() * i / (stripSteps - 1);
            p.drawLine(QPointF(x, strip.top()), QPointF(x, strip.bottom()));
        }
        p.setPen(QPen(t.border, 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(strip);
        text(p, QPointF(strip.left(), strip.bottom() + 13), "400", t.muted, 8);
        text(p, QPointF(strip.left() + strip.width() * 1.0 / 3.0, strip.bottom() + 13), "500", t.muted, 8, Qt::AlignHCenter);
        text(p, QPointF(strip.left() + strip.width() * 2.0 / 3.0, strip.bottom() + 13), "600", t.muted, 8, Qt::AlignHCenter);
        text(p, QPointF(strip.right(), strip.bottom() + 13), "700 nm", t.muted, 8, Qt::AlignRight);
        text(p, QPointF(strip.left(), strip.top() - 16), "reflected spectrum R(λ)", t.muted, 9);
        if (m_in.lambdaNm >= 400.0 && m_in.lambdaNm <= 700.0) {
            const double mx = strip.left() + strip.width() * (m_in.lambdaNm - 400.0) / 300.0;
            p.setPen(QPen(t.text, 1.5));
            p.drawLine(QPointF(mx, strip.top() - 4), QPointF(mx, strip.bottom() + 4));
            text(p, QPointF(mx, strip.top() - 16), "your λ", t.text, 9, Qt::AlignHCenter);
        }
        text(p, QPointF(14, a.bottom() - 46), QString("OPD = 2nt·cosθₜ = ") + num(opd) + " nm", t.muted, 10);
        if (m_in.lambdaNm >= 400.0 && m_in.lambdaNm <= 700.0)
            text(p, QPointF(14, a.bottom() - 30), QString("R(your λ) = ") + num(reflectance(m_in.lambdaNm), 4) + " at " + num(m_in.lambdaNm) + " nm", t.muted, 10);
        else
            text(p, QPointF(14, a.bottom() - 30), "your λ is outside the visible 400–700 nm band", t.muted, 10);
        text(p, QPointF(14, a.bottom() - 14),
             fc.hueNm > 0 ? QString("Strongest: ") + QString::fromStdString(fc.dominantName)
                          : QString("No dominant wavelength — pale/grey film"), t.muted, 10);
        return;
    }
    ray(p, QPointF(x0 - dx, a.top() + 54 - dy), QPointF(x0, filmTop), beam, 1.8);                   // incident ray
    text(p, QPointF(x0 - dx, a.top() + 54 - dy + 16), "incident", t.muted, 9);
    if (transmission) {
        ray(p, QPointF(x0, filmTop), QPointF(x0 + 20, filmBot), beam, 1.3);                     // T1 through the film
        ray(p, QPointF(x0 + 20, filmBot), QPointF(x0 + 34, a.bottom() - 80), beam, 1.8);         // T2 down through the substrate
        text(p, QPointF(x0 + 38, a.bottom() - 80), "T = 1 − R", beam, 10);
        ray(p, QPointF(x0 + 20, filmBot), QPointF(x0 + 6, filmTop), t.dim, 1.1, -1, Qt::DashLine);   // weak internal bounce
        text(p, QPointF(x0 + 24, filmBot - 8), "higher-order bounces neglected", t.dim, 8);
    } else {
        const QPointF r1End(x0 + dx, a.top() + 54 + dy);
        ray(p, QPointF(x0, filmTop), r1End, beam, 1.6);                                                // R1: reflected at top
        text(p, r1End + QPointF(8, 3),
             QString("R₁ · ") + (topRev ? "reversal" : "no reversal"), beam, 9);
        ray(p, QPointF(x0, filmTop), QPointF(x0 + 14, filmBot), beam, 1.3);
        ray(p, QPointF(x0 + 14, filmBot), QPointF(x0 + 28, filmTop), beam, 1.3);
        const QPointF r2End(x0 + dx + 28, a.top() + 92 + dy);
        ray(p, QPointF(x0 + 28, filmTop), r2End, beam, 1.6);                                           // R2
        text(p, r2End + QPointF(8, 3),
             QString("R₂ · ") + (botRev ? "reversal" : "no reversal"), beam, 9);
    }
    p.setPen(QPen(t.text, 1)); p.drawLine(QPointF(right - 24, filmTop), QPointF(right - 24, filmBot));
    text(p, QPointF(right - 30, filmTop + thick / 2), QString("t = ") + num(m_in.thicknessNm) + " nm", t.text, 10, Qt::AlignRight);
    text(p, QPointF(14, a.bottom() - 46), QString("OPD = 2nt·cosθₜ = ") + num(opd) + " nm", t.muted, 10);
    if (transmission) {
        const double trans = 1.0 - reflectance(m_in.lambdaNm);
        text(p, QPointF(14, a.bottom() - 30), QString("I_t/I_t,max = ") + (oneReversal ? "cos²" : "sin²") + " " + num(trans, 4), t.muted, 10);
        text(p, QPointF(14, a.bottom() - 14), QString("Bright: 2nt·cosθₜ = ") + QString(oneReversal ? "qλ" : "(q + ½)λ"), t.muted, 10);
    } else {
        text(p, QPointF(14, a.bottom() - 30), QString("I_r/I_r,max = ") + (oneReversal ? "sin²" : "cos²") + " " + num(reflectance(m_in.lambdaNm), 4), t.muted, 10);
        text(p, QPointF(14, a.bottom() - 14), QString("Bright: 2nt·cosθₜ = ") + QString(oneReversal ? "(q + ½)λ" : "qλ"), t.muted, 10);
    }
}

void GratingCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const double d = 0.01 / std::max(1e-9, m_in.linesPerCm), lam = m_in.lambdaNm * 1e-9;
    text(p, QPointF(14, a.top() + 18), (std::fabs(m_in.incidenceDeg) < 0.5 ? "NORMAL INCIDENCE" : QString(" ") + num(m_in.incidenceDeg, 1) + "°") +
                                QString(" ") + num(d * 1e6, 4) + " µm", t.amber, 10);
    if (m_in.orderList)                                                        // second tab: every peak is the subject
        text(p, QPointF(a.right() - 14, a.top() + 18), QString(" ") + num(d / lam, 4), t.amber, 10, Qt::AlignRight);
    const QPointF g(a.left() + a.width() * 0.28, a.top() + a.height() * 0.36);
    const double by = a.bottom() - 62, bw = a.width() - 120, bx = a.left() + 60;
    const double maxHalfV = std::max(38.0, std::min(g.y() - (a.top() + 34.0), (by - 40.0) - g.y()));
    const double sx = a.right() - 72, len = sx - g.x();
    const QColor light = m_whiteLight ? t.text : spectralInk(m_in.lambdaNm);
    for (int k = -1; k <= 1; ++k) ray(p, QPointF(a.left() + 24, g.y() + k * 18), QPointF(g.x() - 6, g.y() + k * 18), light, 1.4, -1);
    p.setPen(QPen(t.dim, 5, Qt::DotLine)); p.drawLine(QPointF(g.x(), g.y() - maxHalfV), QPointF(g.x(), g.y() + maxHalfV));
    p.setPen(QPen(t.sage, 2)); p.drawLine(QPointF(sx, g.y() - maxHalfV), QPointF(sx, g.y() + maxHalfV));
    const auto orders = WaveExperiments::allowedGratingOrders(m_in.linesPerCm, m_in.lambdaNm, m_in.incidenceDeg);
    const int mSel = static_cast<int>(std::lround(m_in.order));
    const double sSel = mSel * lam / d - std::sin(m_in.incidenceDeg * std::numbers::pi / 180);
    const bool selPropagates = std::fabs(sSel) <= 1.0;
    const double thSel = selPropagates ? std::asin(std::clamp(sSel, -1.0, 1.0)) : 0.0;
    auto orderRayEnd = [&](double th2) {
        double rLen = len * 0.92;
        const double sinT = std::fabs(std::sin(th2));
        const double cosT = std::max(0.15, std::cos(th2));
        if (cosT > 0.0) rLen = std::min(rLen, (len - 4.0) / cosT);
        if (sinT > 1e-4) rLen = std::min(rLen, maxHalfV / sinT);
        return QPointF(g.x() + rLen * std::cos(th2), g.y() - rLen * std::sin(th2));
    };
    static constexpr double kGratingBands[] = {405.0, 450.0, 500.0, 545.0, 590.0, 630.0, 670.0};
    if (m_whiteLight) {
        const double sinInc = std::sin(m_in.incidenceDeg * std::numbers::pi / 180.0);
        for (int m : orders) {
            if (m == 0) {
                const QPointF end = orderRayEnd(std::asin(std::clamp(-sinInc, -1.0, 1.0)));
                partLine(p, g, end, t.text, 2.0);
                text(p, end + QPointF(6, 3), "0", t.text, 9);
                continue;
            }
            QPointF midEnd;
            bool anyBand = false;
            for (double bandNm : kGratingBands) {
                const double sBand = m * (bandNm * 1e-9) / d - sinInc;
                if (std::fabs(sBand) > 1.0) continue;
                const QPointF end = orderRayEnd(std::asin(sBand));
                partLine(p, g, end, spectralInk(bandNm), 1.35);
                midEnd = end;
                anyBand = true;
            }
            if (anyBand)
                text(p, midEnd + QPointF(6, 3), (m > 0 ? "+" : "") + QString::number(m),
                     m == mSel ? t.amber : t.muted, 9);
        }
    } else {
        for (int m : orders) {
            const double s = m * lam / d - std::sin(m_in.incidenceDeg * std::numbers::pi / 180);
            const double th2 = std::asin(std::clamp(s, -1.0, 1.0));
            const QPointF end = orderRayEnd(th2);
            const bool selected = m == mSel || m_in.orderList;
            partLine(p, g, end, selected ? t.amber : light, selected ? 2.2 : 1.3);
            text(p, end + QPointF(6, 3), (m > 0 ? "+" : "") + QString::number(m), selected ? t.amber : t.muted, 9);
        }
    }
    // Ray angle visualizer: incidence angle and selected diffracted order angle
    text(p, QPointF(a.left() + 24, g.y() - maxHalfV - 6), QString("θᵢ = ") + num(m_in.incidenceDeg, 1) + "°", t.muted, 9);
    if (selPropagates) {
        const QPointF selEnd = orderRayEnd(thSel);
        text(p, QPointF(std::min(a.right() - 12.0, selEnd.x() + 26.0), std::max(a.top() + 30.0, selEnd.y() - 8.0)),
             QString("θₘ = ") + num(thSel * 180 / std::numbers::pi, 2) + "°", t.amber, 9, Qt::AlignRight);
    } else {
        text(p, QPointF(g.x() + 40, g.y() - 40), "θₘ: no real angle", t.muted, 9);
    }
    // angular screen: sharp allowed orders (polychromatic spectral bands in white-light mode)
    text(p, QPointF(14, by - 22),
         m_whiteLight ? "WHITE LIGHT · SPECTRUM" : "ANGULAR SCREEN · SHARP ALLOWED ORDERS", t.amber, 10);
    p.setPen(Qt::NoPen); p.setBrush(t.bg); p.drawRect(QRectF(bx, by - 14, bw, 30));
    if (m_whiteLight) {
        const double sinInc = std::sin(m_in.incidenceDeg * std::numbers::pi / 180.0);
        for (int m : orders) {
            if (m == 0) {
                const double th0 = std::asin(std::clamp(-sinInc, -1.0, 1.0)) * 180.0 / std::numbers::pi;
                const double x0 = bx + bw / 2.0 + th0 / 90.0 * bw / 2.0;
                p.setBrush(t.text);
                p.drawRect(QRectF(x0 - 2.0, by - 12.0, 4.0, 26.0));
                text(p, QPointF(x0, by + 28.0), "0", t.muted, 9, Qt::AlignHCenter);
                continue;
            }
            for (double bandNm : kGratingBands) {
                const double sBand = m * (bandNm * 1e-9) / d - sinInc;
                if (std::fabs(sBand) > 1.0) continue;
                const double thDeg = std::asin(sBand) * 180.0 / std::numbers::pi;
                const double xb = bx + bw / 2.0 + thDeg / 90.0 * bw / 2.0;
                p.setBrush(spectralInk(bandNm));
                p.drawRect(QRectF(xb - 1.5, by - 12.0, 3.0, 26.0));
            }
            const double thMid = std::asin(std::clamp(m * lam / d - sinInc, -1.0, 1.0)) * 180.0 / std::numbers::pi;
            text(p, QPointF(bx + bw / 2.0 + thMid / 90.0 * bw / 2.0, by + 28.0),
                 QString::number(m), t.muted, 9, Qt::AlignHCenter);
        }
    } else {
        for (int m : orders) {
            const double th2 = std::asin(std::clamp(m * lam / d - std::sin(m_in.incidenceDeg * std::numbers::pi / 180), -1.0, 1.0)) * 180 / std::numbers::pi;
            const double x = bx + bw / 2 + th2 / 90.0 * bw / 2;
            const bool selected = m == static_cast<int>(std::lround(m_in.order));
            p.setBrush(selected || m_in.orderList ? t.amber : light); p.drawRect(QRectF(x - 2, by - 12, 4, 26));
            text(p, QPointF(x, by + 28), QString::number(m), t.muted, 9, Qt::AlignHCenter);
        }
    }
    if (!orders.empty()) {
        // Label the bar strip with the angles of its outermost orders. At oblique incidence the
        // pattern is asymmetric, so each end uses its own order and the same −sin θᵢ term as the bars.
        const double sinI = std::sin(m_in.incidenceDeg * std::numbers::pi / 180);
        const double lo = std::asin(std::clamp(orders.front() * lam / d - sinI, -1.0, 1.0)) * 180 / std::numbers::pi;
        const double hi = std::asin(std::clamp(orders.back() * lam / d - sinI, -1.0, 1.0)) * 180 / std::numbers::pi;
        text(p, QPointF(a.center().x(), a.bottom() - 10), num(lo, 2) + QString("° … ") + num(hi, 2) + "°", t.muted, 10, Qt::AlignHCenter);
    }
}

void SingleSlitCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const double aa = m_in.widthMm * 1e-3, lam = m_in.lambdaNm * 1e-9;
    const double s1 = std::min(1.0, lam / aa), theta = std::asin(s1);
    const double geometryTheta = m_in.exactGeometry ? theta : s1;
    text(p, QPointF(14, a.top() + 24), QString("slit a = ") + num(m_in.widthMm, 4) + " mm", t.amber, 10);
    if (m_in.envelope) {
        // Each half is a catalog key of its own; the joined label carries the measured distance.
        const QString pattern = LanguageManager::instance().text(m_in.envelopeOnly ? "envelope only" : "two-slit fringes");
        text(p, QPointF(14, a.top() + 40),
             QString("d = ") + num(m_in.separationMm, 4) + " mm" + QStringLiteral(" · ") + pattern,
             t.muted, 9, Qt::AlignLeft, false, true);
    }
    const QPointF g(a.left() + a.width() * 0.26, a.top() + a.height() * 0.50);
    const double sx = a.right() - 110, gap = 18;
    const QColor light = spectralInk(m_in.lambdaNm);
    for (int k = -2; k <= 2; ++k) ray(p, QPointF(a.left() + 20, g.y() + k * 14), QPointF(g.x() - 8, g.y() + k * 14), light, 1.3);
    p.setPen(QPen(t.text, 1.5, Qt::DashLine)); p.drawLine(QPointF(g.x(), a.top() + 40), QPointF(g.x(), g.y() - gap / 2)); p.drawLine(QPointF(g.x(), g.y() + gap / 2), QPointF(g.x(), a.bottom() - 40));
    p.setPen(QPen(t.sage, 2)); p.drawLine(QPointF(sx, a.top() + 40), QPointF(sx, a.bottom() - 40));
    text(p, QPointF(sx - 6, a.top() + 34), QString("screen · L = ") + num(m_in.screenM, 2) + " m", t.sage, 9, Qt::AlignRight);
    const double span = std::min(0.49 * std::numbers::pi, std::max(0.004, 3.2 * theta));
    const double halfProfileH = std::max(24.0, (a.height() - 100.0) / 2.0);
    const double yEdge = halfProfileH * std::clamp(geometryTheta / span, 0.08, 1.0);
    QColor lobe = spectralFill(m_in.lambdaNm); lobe.setAlpha(35);
    p.setPen(Qt::NoPen); p.setBrush(lobe);
    p.drawPolygon(QPolygonF({g, QPointF(sx, g.y() - yEdge), QPointF(sx, g.y() + yEdge)}));
    p.setPen(QPen(light, 1.4, Qt::DashLine));
    p.drawLine(g, QPointF(sx, g.y() - yEdge)); p.drawLine(g, QPointF(sx, g.y() + yEdge));
    p.setPen(QPen(t.dim, 1, Qt::DashLine));
    p.drawLine(QPointF(g.x(), g.y()), QPointF(sx, g.y()));
    text(p, QPointF(g.x() + 6, g.y() - 5), "θ = 0", t.dim, 9);
    const double minimumLabelOffset = std::max(yEdge, 14.0);
    const double minimumLabelTop = std::clamp(g.y() - minimumLabelOffset, a.top() + 50.0, a.bottom() - 50.0);
    const double minimumLabelBottom = std::clamp(g.y() + minimumLabelOffset, a.top() + 50.0, a.bottom() - 50.0);
    text(p, QPointF(a.right() - 8, minimumLabelTop), "−1st min", t.muted, 9, Qt::AlignRight);
    text(p, QPointF(a.right() - 8, minimumLabelBottom), "+1st min", t.muted, 9, Qt::AlignRight);
    // Intensity profile to the right of the screen. On the Envelope tab this
    // becomes the true two-slit pattern multiplied by the single-slit sinc² envelope.
    QPolygonF profile, envelopeProfile;
    for (int k = -200; k <= 200; ++k) {
        const double fraction = k / 200.0;
        const double ang = span * fraction;
        const double beta = std::numbers::pi * aa * std::sin(ang) / lam;
        const double envelope = std::fabs(beta) < 1e-9 ? 1.0 : std::pow(std::sin(beta) / beta, 2);
        const double intensity = m_in.envelope && !m_in.envelopeOnly
            ? WE::doubleSlitEnvelopeIntensity(ang / kDeg, m_in.widthMm, m_in.separationMm, m_in.lambdaNm)
            : envelope;
        const double y = g.y() - halfProfileH * fraction;
        if (m_in.envelope && !m_in.envelopeOnly)
            envelopeProfile << QPointF(sx + 8 + envelope * 70, y);
        profile << QPointF(sx + 8 + intensity * 70, y);
    }
    p.setBrush(Qt::NoBrush);
    if (!envelopeProfile.isEmpty()) {
        p.setPen(QPen(t.amber, 1.0, Qt::DashLine));
        p.drawPolyline(envelopeProfile);
    }
    p.setPen(QPen(t.text, 1.5));
    p.drawPolyline(profile);
    if (m_in.geometry) {                                                     // second tab: where each propagating minimum lands
        auto minimumPosition = [&](int order) {
            const double sinTheta = order * lam / aa;
            if (sinTheta >= 1.0) return std::numeric_limits<double>::quiet_NaN();
            return m_in.exactGeometry ? m_in.screenM * std::tan(std::asin(sinTheta)) : m_in.screenM * sinTheta;
        };
        double yl1 = -1.0;
        for (int k = 3; k >= 1; --k) {
            const double y = minimumPosition(k);
            if (!std::isfinite(y)) continue;
            const double yl = std::min((sx - g.x()) * std::fabs(y) / std::max(1e-12, m_in.screenM), (a.height() - 90) / 2.0);
            if (k == 1) yl1 = yl;
            p.setPen(QPen(t.dim, 1.2, Qt::DashLine));
            p.drawLine(g, QPointF(sx, g.y() - yl));
            p.drawLine(g, QPointF(sx, g.y() + yl));
            p.drawLine(QPointF(sx - 5, g.y() - yl), QPointF(sx + 5, g.y() - yl));
            p.drawLine(QPointF(sx - 5, g.y() + yl), QPointF(sx + 5, g.y() + yl));
        }
        if (yl1 > 0) {   // central-maximum width bracket between the first minima on the screen
            const double bx = sx - 16;
            p.setPen(QPen(t.sage, 1.4));
            p.drawLine(QPointF(bx, g.y() - yl1), QPointF(bx, g.y() + yl1));
            p.drawLine(QPointF(bx, g.y() - yl1), QPointF(sx, g.y() - yl1));
            p.drawLine(QPointF(bx, g.y() + yl1), QPointF(sx, g.y() + yl1));
            text(p, QPointF(bx - 4, g.y() - 6), "w", t.sage, 10, Qt::AlignRight);
        }
        auto positionText = [&](int order) {
            const double y = minimumPosition(order);
            return std::isfinite(y) ? QString("m%1 ±%2 mm").arg(order).arg(num(y * 1e3, 4))
                                    : QString("m%1: no finite screen minimum").arg(order);
        };
        QColor bg = t.surface; bg.setAlpha(220);
        p.setPen(Qt::NoPen); p.setBrush(bg);
        p.drawRoundedRect(QRectF(a.left() + 8, a.bottom() - 62, a.width() * 0.60, 50), 4, 4);
        text(p, QPointF(a.left() + 16, a.bottom() - 46), positionText(1) + " · " + positionText(2), t.text, 9);
        text(p, QPointF(a.left() + 16, a.bottom() - 30), positionText(3) + QString(" · w = ") + num(m_in.exactGeometry
             ? 2 * m_in.screenM * std::tan(theta) * 1e3
             : 2 * m_in.screenM * (m_in.lambdaNm * 1e-9 / (m_in.widthMm * 1e-3)) * 1e3, 4) + " mm", t.text, 9);
    } else {
        const double wExact = 2 * m_in.screenM * std::tan(theta) * 1e3;
        const double wApprox = 2 * m_in.screenM * (m_in.lambdaNm * 1e-9 / (m_in.widthMm * 1e-3)) * 1e3;
        const double wDisp = m_in.exactGeometry ? wExact : wApprox;
        // Overlay box at bottom-left for intensity readouts
        {
            QColor bg = t.surface; bg.setAlpha(200);
            p.setPen(Qt::NoPen); p.setBrush(bg);
            p.drawRoundedRect(QRectF(a.left() + 8, a.bottom() - 44, a.width() * 0.42, 30), 4, 4);
            text(p, QPointF(a.left() + 16, a.bottom() - 30), QString("w = ") + (m_in.exactGeometry ? "2L tan θ₁" : "≈ 2L λ/a") + QString(" ") + num(wDisp, 5) + " mm", t.text, 10);
            text(p, QPointF(a.left() + 16, a.bottom() - 14), "Minima: a sin θ = mλ", t.text, 10);
        }
        {   // central-maximum width bracket between the first minima on the screen
            const double bx = sx - 16;
            p.setPen(QPen(t.sage, 1.4));
            p.drawLine(QPointF(bx, g.y() - yEdge), QPointF(bx, g.y() + yEdge));
            p.drawLine(QPointF(bx, g.y() - yEdge), QPointF(sx, g.y() - yEdge));
            p.drawLine(QPointF(bx, g.y() + yEdge), QPointF(sx, g.y() + yEdge));
            text(p, QPointF(bx - 4, g.y() - 6), "w", t.sage, 10, Qt::AlignRight);
        }
    }
}

void PolarizationCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    if (m_in.brewster) {
        // The selected θᵢ drives the rays; θB stays visible as the material-pair reference where Rp = 0.
        const bool matchedMedia = m_in.n1 == m_in.n2;
        const double thB = std::atan(m_in.n2 / m_in.n1), degB = thB * 180 / std::numbers::pi;
        const double thI = std::clamp(m_in.incidenceAngleDeg, 0.0, 90.0) * kDeg;
        const double sinT = (m_in.n1 / m_in.n2) * std::sin(thI);
        const double criticalAngle = m_in.n1 > m_in.n2 ? std::asin(m_in.n2 / m_in.n1) : 0.0;
        const double criticalTolerance = 8.0 * std::numeric_limits<double>::epsilon();
        const bool totalInternalReflection = m_in.n1 > m_in.n2 && thI > criticalAngle + criticalTolerance;
        const double thT = totalInternalReflection ? 0.0 : std::asin(std::clamp(sinT, -1.0, 1.0));
        const double brewsterSinT = (m_in.n1 / m_in.n2) * std::sin(thB);
        const double brewsterCt = std::sqrt(std::max(0.0, 1 - brewsterSinT * brewsterSinT));
        const double brewsterC = std::cos(thB);
        const double asB = (m_in.n1 * brewsterC - m_in.n2 * brewsterCt) /
                           (m_in.n1 * brewsterC + m_in.n2 * brewsterCt);
        const double rsB = asB * asB;
        auto reflectance = [&](double theta, bool pPolarized) {
            if (m_in.n1 == m_in.n2) return 0.0;
            const double transmittedSine = (m_in.n1 / m_in.n2) * std::sin(theta);
            if (transmittedSine >= 1.0) return 1.0;
            const double ct = std::sqrt(std::max(0.0, 1 - transmittedSine * transmittedSine));
            const double c = std::cos(theta);
            const double numerator = pPolarized ? m_in.n2 * c - m_in.n1 * ct : m_in.n1 * c - m_in.n2 * ct;
            const double denominator = pPolarized ? m_in.n2 * c + m_in.n1 * ct : m_in.n1 * c + m_in.n2 * ct;
            const double amplitude = numerator / denominator;
            return amplitude * amplitude;
        };
        const double rpI = reflectance(thI, true), rsI = reflectance(thI, false);
        text(p, QPointF(14, a.top() + 18), matchedMedia ? QStringLiteral("MATCHED MEDIA · NO REFLECTION")
                                                        : QStringLiteral("BREWSTER · DRAG THE RAY"), t.amber, 10);
        text(p, QPointF(14, a.top() + 34), matchedMedia ? QStringLiteral("Rₚ = Rₛ = 0 for every θᵢ")
                                                        : QString("θB = ") + num(degB, 4) + "° · Rp(θB) = 0", t.muted, 9);
        const double y0 = a.top() + a.height() * 0.42;
        const QPointF o(a.center().x(), y0);
        const double L = std::min(a.height() * 0.30, 110.0);
        QColor glass = t.blue; glass.setAlpha(45);
        p.setPen(Qt::NoPen); p.setBrush(glass);
        p.drawRect(QRectF(a.left() + 20, y0, a.width() - 40, a.bottom() - y0 - 76));
        p.setPen(QPen(t.sage, 1.8)); p.drawLine(QPointF(a.left() + 20, y0), QPointF(a.right() - 20, y0));
        text(p, QPointF(a.left() + 26, y0 - 8), QString("n₁ = ") + num(m_in.n1, 4), t.muted, 10);
        text(p, QPointF(a.left() + 26, y0 + 18), QString("n₂ = ") + num(m_in.n2, 4), t.muted, 10);
        p.setPen(QPen(t.dim, 1, Qt::DashLine)); p.drawLine(o + QPointF(0, -L - 12), o + QPointF(0, L));
        ray(p, o + QPointF(-std::sin(thI) * L, -std::cos(thI) * L), o, t.amber, 1.8);        // incident at θᵢ
        if (!matchedMedia)
            ray(p, o, o + QPointF(std::sin(thI) * L, -std::cos(thI) * L), t.amber, 1.6);       // reflected at θᵢ
        if (!totalInternalReflection)
            ray(p, o, o + QPointF(std::sin(thT) * L, std::cos(thT) * L), t.amber, 1.4);        // Snell's law
        text(p, o + QPointF(-L * 0.70, -L * 0.30), QString("θᵢ = ") + num(m_in.incidenceAngleDeg, 2) + "°", t.text, 10, Qt::AlignRight);
        text(p, o + QPointF(L * 0.26, -L * 0.62), QString("Rₚ(θᵢ) = ") + num(rpI, 4), t.amber, 9);
        text(p, o + QPointF(L * 0.26, L * 0.55), totalInternalReflection
                  ? QStringLiteral("total internal reflection")
                  : QString("θt = ") + num(thT / kDeg, 2) + "°", t.muted, 9);
        text(p, QPointF(14, a.bottom() - 58), QString("n₂/n₁ = ") + num(m_in.n2 / m_in.n1, 5), t.muted, 10);
        text(p, QPointF(14, a.bottom() - 42), QString("at θᵢ: Rₚ = ") + num(rpI, 4) + " · Rₛ = " + num(rsI, 4), t.text, 10);
        text(p, QPointF(14, a.bottom() - 26), matchedMedia ? QStringLiteral("matched indices · θB not unique")
                                                          : QString("at θB: Rₚ = 0 · Rₛ = ") + num(rsB, 4) + " · rays perpendicular", t.muted, 9);
        text(p, QPointF(14, a.bottom() - 10), matchedMedia ? QStringLiteral("unpolarized reflectance = 0%")
                                                           : QString("unpolarized at θB = ") + num((rsB / 2) * 100, 3) + "%", t.muted, 10);
        return;
    }
    // Three polarizers in a row; the middle axis sits θ₂ from P₁ so crossed P₁/P₂ still pass light at 45°.
    const double i1 = m_in.unpolarized ? m_in.incidentIntensity / 2 : m_in.incidentIntensity;
    const double mid = m_in.middleAngleDeg * std::numbers::pi / 180;
    // Wave plate between P1 and the middle polarizer: same Jones transform as the core model, so
    // the drawn ellipse and the reported intensities describe the same state.
    const bool hasPlate = m_in.wavePlate == 1 || m_in.wavePlate == 2;
    std::complex<double> plateEx{0.0, 0.0}, plateEy{0.0, 0.0};
    double i2 = i1 * std::pow(std::cos(mid), 2);
    if (hasPlate) {
        const double gamma = m_in.wavePlate == 1 ? std::numbers::pi / 2 : std::numbers::pi;
        const double thp = m_in.plateAxisDeg * std::numbers::pi / 180;
        const double c = std::cos(thp), s = std::sin(thp);
        const std::complex<double> fast = std::polar(1.0, gamma / 2), slow = std::polar(1.0, -gamma / 2);
        const double amp = std::sqrt(std::max(0.0, i1));
        const std::complex<double> rotatedEx = fast * (c * amp), rotatedEy = slow * (-s * amp);
        plateEx = c * rotatedEx - s * rotatedEy;
        plateEy = s * rotatedEx + c * rotatedEy;
        i2 = std::norm(std::cos(mid) * plateEx + std::sin(mid) * plateEy);
    }
    const double ang = m_in.angleDeg * std::numbers::pi / 180;
    const double iOut = i2 * std::pow(std::cos(ang - mid), 2);
    const double iOutDisp = iOut < 1e-12 ? 0.0 : iOut;   // clamp tiny residual at θ = 90°
    const double i2Disp = i2 < 1e-12 ? 0.0 : i2;
    const double half = a.top() + a.height() * 0.50;
    text(p, QPointF(14, a.top() + 18), "A / MALUS · AXIS ROTATION", t.amber, 10);
    const double cy = a.top() + a.height() * 0.22;
    const QPointF p1(a.left() + a.width() * 0.26, cy), pM(a.left() + a.width() * 0.52, cy), p2(a.left() + a.width() * 0.78, cy);
    const double plateX = (p1.x() + pM.x()) / 2.0;
    ray(p, QPointF(a.left() + 14, cy), p1 - QPointF(28, 0), t.sage, 1.4);
    if (hasPlate) {
        ray(p, p1 + QPointF(28, 0), QPointF(plateX - 9, cy), t.sage, 1.4);
        ray(p, QPointF(plateX + 9, cy), pM - QPointF(28, 0), t.sage, 1.4);
    } else {
        ray(p, p1 + QPointF(28, 0), pM - QPointF(28, 0), t.sage, 1.4);
    }
    ray(p, pM + QPointF(28, 0), p2 - QPointF(28, 0), t.sage, 1.4);
    ray(p, p2 + QPointF(28, 0), QPointF(a.right() - 10, cy), t.amber, 1.4);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(t.sage, 1.6)); p.drawEllipse(p1, 22, 38); p.drawLine(p1 + QPointF(0, -34), p1 + QPointF(0, 34));
    p.setPen(QPen(t.sage, 1.6)); p.drawEllipse(pM, 22, 38);
    partLine(p, pM + QPointF(-std::sin(mid) * 34, -std::cos(mid) * 34), pM + QPointF(std::sin(mid) * 34, std::cos(mid) * 34), t.sage, 1.6);
    p.setPen(QPen(t.amber, 1.6)); p.drawEllipse(p2, 22, 38);
    partLine(p, p2 + QPointF(-std::sin(ang) * 34, -std::cos(ang) * 34), p2 + QPointF(std::sin(ang) * 34, std::cos(ang) * 34), t.amber, 1.6);
    if (hasPlate) {
        const double thp = m_in.plateAxisDeg * std::numbers::pi / 180;
        QColor plateFill = t.amber;
        plateFill.setAlpha(38);
        p.setBrush(plateFill);
        p.setPen(QPen(t.amber, 1.6));
        p.drawRoundedRect(QRectF(plateX - 6, cy - 34, 12, 68), 4, 4);
        const QPointF axisDir(std::sin(thp) * 30, std::cos(thp) * 30);
        partLine(p, QPointF(plateX, cy) - axisDir, QPointF(plateX, cy) + axisDir, t.amber, 1.6);   // fast-axis tick
        // Polarization ellipse after the plate, centred on the beam before the middle polarizer:
        // semi-axes from the Stokes parameters, azimuth along the canvas's polarizer-axis convention.
        const double eXm = std::norm(plateEx), eYm = std::norm(plateEy);
        const double s1v = eXm - eYm;
        const double s2v = 2.0 * (plateEx.real() * plateEy.real() + plateEx.imag() * plateEy.imag());
        const double s0v = eXm + eYm;
        const double linearPart = std::hypot(s1v, s2v);
        const double axisRatio = s0v > 0 && s0v + linearPart > 0
            ? std::sqrt(std::max(0.0, (s0v - linearPart) / (s0v + linearPart))) : 0.0;
        const double azimuth = 0.5 * std::atan2(s2v, s1v);
        const QPointF glyph((plateX + pM.x()) / 2.0, cy);
        const double glyphRadius = 14.0;
        const QPointF majorDir(std::sin(azimuth), std::cos(azimuth));
        const QPointF minorDir(std::cos(azimuth), -std::sin(azimuth));
        QPainterPath ellipsePath;
        for (int k = 0; k <= 40; ++k) {
            const double tt = 2 * std::numbers::pi * k / 40.0;
            const QPointF pt = glyph + majorDir * (glyphRadius * std::cos(tt))
                                     + minorDir * (glyphRadius * axisRatio * std::sin(tt));
            if (k == 0) ellipsePath.moveTo(pt); else ellipsePath.lineTo(pt);
        }
        p.setBrush(t.canvas);
        p.setPen(QPen(t.amber, 1.4));
        p.drawPath(ellipsePath);
        p.setBrush(Qt::NoBrush);
        p.drawLine(glyph - majorDir * glyphRadius, glyph + majorDir * glyphRadius);
    }
    p.setPen(Qt::NoPen);                                                                       // drag handles on the axis tips
    p.setBrush(t.sage);  p.drawEllipse(pM + QPointF(-std::sin(mid) * 34, -std::cos(mid) * 34), 3.5, 3.5);
    p.setBrush(t.amber); p.drawEllipse(p2 + QPointF(-std::sin(ang) * 34, -std::cos(ang) * 34), 3.5, 3.5);
    text(p, QPointF(a.left() + 14, cy - 22), QString("Iin = ") + num(m_in.incidentIntensity, 4) + " W/m²", t.muted, 9);
    text(p, QPointF((p1.x() + pM.x()) / 2.0, cy - 46), QString("I₁ = ") + num(i1, 4) + " W/m²", t.muted, 9, Qt::AlignHCenter);
    if (hasPlate)
        text(p, QPointF(plateX, cy - 32), (m_in.wavePlate == 1 ? QStringLiteral("QWP θp=") : QStringLiteral("HWP θp=")) + num(m_in.plateAxisDeg, 2) + "°", t.amber, 9, Qt::AlignHCenter);
    else if (m_in.unpolarized)
        text(p, QPointF((p1.x() + pM.x()) / 2.0, cy - 32), "(½ Iin)", t.dim, 8, Qt::AlignHCenter);
    text(p, QPointF((pM.x() + p2.x()) / 2.0, cy - 46), QString("I₂ = ") + num(i2Disp, 4) + " W/m²", t.muted, 9, Qt::AlignHCenter);
    if (m_in.unpolarized) {
        // star / mixed arrows showing multiple polarization directions before P1
        p.setPen(QPen(t.muted, 1.2));
        for (double ka : {0.0, 0.8, 1.6, 2.4, 3.1}) {
            const double ax = p1.x() - 42, ay = p1.y() - 14;
            const double dx = std::cos(ka) * 10, dy = std::sin(ka) * 10;
            p.drawLine(QPointF(ax, ay), QPointF(ax + dx, ay + dy));
        }
        text(p, QPointF(p1.x() - 52, cy - 34), "unpolarized", t.muted, 8);
    }
    text(p, QPointF(a.right() - 10, cy - 22), QString("Iout = ") + num(iOutDisp, 5) + " W/m²", t.amber, 9, Qt::AlignRight);
    text(p, p1 + QPointF(0, 54), "P₁ axis 0°", t.muted, 9, Qt::AlignHCenter);
    text(p, pM + QPointF(0, 54), QString("θ₂ = ") + num(m_in.middleAngleDeg, 4) + "°", t.muted, 9, Qt::AlignHCenter);
    text(p, p2 + QPointF(0, 54), QString("θ = ") + num(m_in.angleDeg, 4) + "°", t.muted, 9, Qt::AlignHCenter);
    text(p, QPointF(a.center().x(), cy + 76), QString("θ₂ = ") + num(m_in.middleAngleDeg, 4) + "° · θ = " + num(m_in.angleDeg, 4) + "° from P₁", t.text, 10, Qt::AlignHCenter);

    text(p, QPointF(14, half + 14), "B / BREWSTER · INTERFACE ANGLE", t.amber, 10);
    const double thB = std::atan(m_in.n2 / m_in.n1), o_y = half + (a.bottom() - half) * 0.58;
    const QPointF o(a.right() - a.width() * 0.30, o_y);
    const double L = 70;
    p.setPen(QPen(t.sage, 1.6)); p.drawLine(QPointF(a.left() + a.width() * 0.45, o.y()), QPointF(a.right() - 14, o.y()));
    p.setPen(QPen(t.dim, 1, Qt::DashLine)); p.drawLine(o + QPointF(0, -L), o + QPointF(0, L));
    ray(p, o + QPointF(-std::sin(thB) * L, -std::cos(thB) * L), o, t.amber, 1.6);
    ray(p, o, o + QPointF(std::sin(thB) * L, -std::cos(thB) * L), t.amber, 1.6);
    ray(p, o, o + QPointF(std::cos(thB) * L, std::sin(thB) * L), t.amber, 1.3);                // refracted: 90° − θB from normal
    text(p, o + QPointF(18, -L * 0.62), QString("θB = ") + num(thB * 180 / std::numbers::pi, 4) + "°", t.amber, 10);
    text(p, o + QPointF(24, L * 0.62), QString("θt = ") + num(90 - thB * 180 / std::numbers::pi, 4) + "°", t.muted, 10);
    text(p, QPointF(a.left() + a.width() * 0.46, o.y() + 22), QString("n₂ = ") + num(m_in.n2, 4), t.muted, 10);
    text(p, QPointF(14, half + 40), QString("n₂/n₁ = ") + num(m_in.n2 / m_in.n1, 5), t.muted, 10);
    text(p, QPointF(14, half + 56), QString("θB = ") + num(thB * 180 / std::numbers::pi, 6) + "°", t.muted, 10);
    text(p, QPointF(14, half + 76), "Measured from normal,", t.muted, 10);
    text(p, QPointF(14, half + 92), "not between polarizer axes.", t.muted, 10);
}

QPointF PolarizationCanvas::polarizerCenter(double fraction) const {
    const QRectF a(rect());
    return QPointF(a.left() + a.width() * fraction, a.top() + a.height() * 0.22);
}

bool PolarizationCanvas::isNearAxis(const QPointF& point, const QPointF& center, double angleDeg) const {
    const double r = angleDeg * kDeg;
    const QPointF dir(std::sin(r) * 34, std::cos(r) * 34);
    return distanceToSegment(point, center - dir, center + dir) <= 12.0;
}

QPointF PolarizationCanvas::brewsterInterfacePoint() const {
    const QRectF area(rect());
    return QPointF(area.center().x(), area.top() + area.height() * 0.42);
}

double PolarizationCanvas::brewsterRayLength() const {
    return std::min(height() * 0.30, 110.0);
}

bool PolarizationCanvas::isNearBrewsterRay(const QPointF& point) const {
    const QPointF pivot = brewsterInterfacePoint();
    const double angle = std::clamp(m_in.incidenceAngleDeg, 0.0, 90.0) * kDeg;
    const double length = brewsterRayLength();
    const QPointF incident = pivot + QPointF(-std::sin(angle), -std::cos(angle)) * length;
    if (distanceToSegment(point, incident, pivot) <= 14.0) return true;
    if (m_in.n1 == m_in.n2) return false;
    const QPointF reflected = pivot + QPointF(std::sin(angle), -std::cos(angle)) * length;
    return distanceToSegment(point, pivot, reflected) <= 14.0;
}

double PolarizationCanvas::axisAngleFromPoint(const QPointF& point, const QPointF& center) const {
    const QPointF d = point - center;
    double deg = std::atan2(d.x(), -d.y()) / kDeg;      // 0 = vertical axis, 90 = horizontal
    while (deg < 0) deg += 180;                          // an axis line has no arrowhead: fold to [0, 90]
    while (deg >= 180) deg -= 180;
    if (deg > 90) deg = 180 - deg;
    return std::clamp(deg, 0.0, 90.0);
}

void PolarizationCanvas::updateCursor(const QPointF& point) {
    if (m_in.brewster) {
        const bool nearRay = isNearBrewsterRay(point);
        setCursor(m_dragKind == 3 ? Qt::ClosedHandCursor : (nearRay ? Qt::OpenHandCursor : Qt::ArrowCursor));
        return;
    }
    const bool near = isNearAxis(point, polarizerCenter(0.52), m_in.middleAngleDeg)
                   || isNearAxis(point, polarizerCenter(0.78), m_in.angleDeg);
    setCursor(m_dragKind != 0 ? Qt::ClosedHandCursor : (near ? Qt::OpenHandCursor : Qt::ArrowCursor));
}

void PolarizationCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_in.brewster) {
        const QPointF pos = event->position();
        if (isNearBrewsterRay(pos)) {
            m_dragKind = 3;
            grabMouse();
            updateCursor(pos);
            event->accept();
            return;
        }
    }
    if (event->button() == Qt::LeftButton && !m_in.brewster) {
        const QPointF pos = event->position();
        const QPointF cM = polarizerCenter(0.52), cA = polarizerCenter(0.78);
        // Grab whichever axis is nearer the pointer when both are within reach (crossed axes overlap).
        const double rM = m_in.middleAngleDeg * kDeg, rA = m_in.angleDeg * kDeg;
        const double dM = distanceToSegment(pos, cM - QPointF(std::sin(rM) * 34, std::cos(rM) * 34),
                                                   cM + QPointF(std::sin(rM) * 34, std::cos(rM) * 34));
        const double dA = distanceToSegment(pos, cA - QPointF(std::sin(rA) * 34, std::cos(rA) * 34),
                                                   cA + QPointF(std::sin(rA) * 34, std::cos(rA) * 34));
        if (std::min(dM, dA) <= 12.0) {
            m_dragKind = dM <= dA ? 1 : 2;
            grabMouse();
            updateCursor(pos);
            event->accept();
            return;
        }
    }
    GridCanvas::mousePressEvent(event);
}

void PolarizationCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_dragKind == 3) {
        emit brewsterIncidenceAngleChanged(axisAngleFromPoint(event->position(), brewsterInterfacePoint()));
        event->accept();
        return;
    }
    if (m_dragKind == 1) {
        emit middleAngleChanged(axisAngleFromPoint(event->position(), polarizerCenter(0.52)));
        event->accept();
        return;
    }
    if (m_dragKind == 2) {
        emit analyzerAngleChanged(axisAngleFromPoint(event->position(), polarizerCenter(0.78)));
        event->accept();
        return;
    }
    updateCursor(event->position());
    GridCanvas::mouseMoveEvent(event);
}

void PolarizationCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_dragKind != 0) {
        m_dragKind = 0;
        releaseMouse();
        updateCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

bool PolarizationCanvas::event(QEvent* event) {
    if (event->type() == QEvent::UngrabMouse && m_dragKind != 0) {
        m_dragKind = 0;
        setCursor(Qt::ArrowCursor);
    }
    return GridCanvas::event(event);
}

// ============================================================================ dashboard previews
PreviewIcon::PreviewIcon(Kind kind, QWidget* parent) : QWidget(parent), m_kind(kind) {
    // Preferred size is the artwork's own; it is allowed to shrink so the card's text keeps
    // its width. Setting a fixed size here is what squeezed the cards into clipping.
    setMinimumSize(60, 61);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
}

void PreviewIcon::paintEvent(QPaintEvent*) {
    const Theme& t = th();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), t.canvas);
    // The geometry below is authored on the 130x132 canvas; draw it at whatever size the
    // card gives us instead of letting the drawing overflow a shrunken widget.
    p.scale(width() / qreal(ArtWidth), height() / qreal(ArtHeight));
    p.setPen(QPen(t.amber, 1.4));
    p.setBrush(Qt::NoBrush);
    const qreal aw = ArtWidth;
    const qreal ah = ArtHeight;
    const QPointF c(aw / 2.0, ah / 2.0);
    switch (m_kind) {
    case Refraction:
        p.drawLine(QPointF(8, c.y()), QPointF(aw - 8, c.y()));
        p.drawLine(QPointF(c.x() - 40, c.y() - 55), QPointF(c.x() + 40, c.y() + 55));
        p.drawLine(QPointF(c.x() + 40, c.y() - 55), QPointF(c.x() - 10, c.y()));
        p.drawLine(QPointF(c.x(), 14), QPointF(c.x(), ah - 14));
        p.drawLine(QPointF(c.x() - 25, c.y() - 55), QPointF(c.x() + 38, c.y() + 25));
        break;
    case Lens: {
        QPainterPath lens;
        lens.moveTo(c.x() + 18, 12); lens.quadTo(c.x() + 36, c.y(), c.x() + 18, ah - 12);
        lens.quadTo(c.x(), c.y(), c.x() + 18, 12);
        p.drawPath(lens);
        p.drawRect(QRectF(12, c.y() - 28, 80, 26));
        p.drawLine(QPointF(12, c.y() - 28), QPointF(aw - 12, c.y() + 40));
        p.drawLine(QPointF(12, c.y() - 2), QPointF(aw - 12, c.y() + 40));
        break;
    }
    case Prism:
        p.drawPolygon(QPolygonF({QPointF(c.x(), 22), QPointF(c.x() - 40, ah - 22), QPointF(c.x() + 40, ah - 22)}));
        p.drawLine(QPointF(c.x() - 22, c.y() + 8), QPointF(c.x() + 22, c.y() + 8));
        break;
    case Waves:
        for (int k = 0; k < 2; ++k) {
            QPainterPath wave;
            const double y = c.y() + (k ? 14 : -14);
            wave.moveTo(10, y); wave.quadTo(c.x(), y + (k ? 42 : -42), aw - 10, y);
            wave.quadTo(c.x(), y + (k ? -42 : 42), 10, y);
            p.drawPath(wave);
        }
        break;
    }
}

// ============================================================================ Thick lens
void ThickLensCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    p.save();
    const QPointF centre = a.center();
    p.translate(centre + m_pan);
    p.scale(m_zoom, m_zoom);
    p.translate(-centre);
    ThickLensInput in = m_in;
    const TL::Result r = TL::analyse(in);
    const double axisY = a.top() + a.height() * 0.52;
    p.setPen(QPen(t.dim, 1));
    p.drawLine(QPointF(20, axisY), QPointF(a.right() - 20, axisY));
    if (!r.valid) {
        text(p, QPointF(a.center().x(), a.center().y()), "Element not usable", t.error, 11, Qt::AlignHCenter);
        if (!r.error.empty()) text(p, QPointF(a.center().x(), a.center().y() + 18), QString::fromStdString(r.error), t.muted, 9, Qt::AlignHCenter);
        p.restore();
        return;
    }

    const double f = std::fabs(r.focalLength);
    // Frame the element itself and, outside the Spectrum tab, the entered object/image pair,
    // so the dₒ/dᵢ arrows below stay on screen instead of running off the edges.
    double extent = std::max({f * 2.4, in.thickness * 4.0, in.diameter * 2.4});
    if (!in.spectrum && !r.atInfinity)
        extent = std::max({extent, in.objectDistance * 1.12, std::fabs(r.h2 + r.imageFromH2) * 1.12});
    const double sc = (a.width() / 2 - 40) / std::max(extent, 1e-6);
    // the lens body is drawn at least 26 px thick so a thin element is still visible
    const double tPx = std::max(26.0, in.thickness * sc);
    const double v1x = a.center().x() - tPx / 2;                        // front vertex
    const double v2x = v1x + tPx;
    const double sag = std::min(a.height() * 0.30, 26.0);               // how strongly the surfaces curve on screen

    // ---- glass body: two arcs (a biconvex lens bulges outwards, a biconcave one pinches in).
    // A flat surface (|R| beyond the elementName threshold) stays flat, and the bulge shrinks as
    // the radius grows, like a real sagitta - the drawing follows the same signs the maths uses.
    const double halfD = std::min(a.height() * 0.34, 96.0);
    QPainterPath body;
    const auto bulge = [&](double x, double radius) {
        if (std::fabs(radius) > 1.0e5) return QPointF(x, 0);            // plano surface (preset uses R = ∞)
        const double k = std::clamp(10.0 / std::fabs(radius), 0.25, 2.0);
        // With the signed-radius convention, positive curvature shifts the upper surface right;
        // a negative radius shifts it left. Thus a biconvex lens is thick at the axis, concave thin.
        const double amount = (radius > 0 ? 1.0 : -1.0) * sag * k;
        return QPointF(x + amount, 0);
    };
    const QPointF topL = bulge(v1x, in.r1), topR = bulge(v2x, in.r2);
    body.moveTo(topL.x(), axisY - halfD);
    body.cubicTo(topL.x() + (topR.x() - topL.x()) * 0.35, axisY - halfD - sag * 0.15,
                 topL.x() + (topR.x() - topL.x()) * 0.65, axisY - halfD - sag * 0.15, topR.x(), axisY - halfD);
    body.lineTo(topR.x(), axisY + halfD);
    body.cubicTo(topL.x() + (topR.x() - topL.x()) * 0.65, axisY + halfD + sag * 0.15,
                 topL.x() + (topR.x() - topL.x()) * 0.35, axisY + halfD + sag * 0.15, topL.x(), axisY + halfD);
    body.closeSubpath();
    QColor glass = t.blue; glass.setAlpha(70);
    p.setPen(QPen(t.sage, 1.6));
    p.setBrush(glass);
    p.drawPath(body);

    // ---- axis marks: vertices, principal planes, focal points (F and F′ bracket the planes)
    const auto tick = [&](double x, const QString& label, const QColor& c, bool dashed) {
        p.setPen(QPen(c, dashed ? 1 : 1.4, dashed ? Qt::DashLine : Qt::DotLine));
        p.drawLine(QPointF(x, axisY - halfD - 12), QPointF(x, axisY + halfD + 12));
        text(p, QPointF(x, axisY + halfD + 24), label, c, 9, Qt::AlignHCenter);
    };
    tick(v1x, "V₁", t.muted, false);
    tick(v2x, "V₂", t.muted, false);
    tick(v1x + r.h1 * sc, "H₁", t.amber, true);
    tick(v2x + r.h2 * sc, "H₂", t.amber, true);
    tick(v1x + r.frontFocal * sc, "F", t.sage, false);
    if (!in.spectrum) tick(v2x + r.backFocal * sc, "F′", t.sage, false);

    const double h = std::min(in.diameter / 2.0, halfD / sc);
    const QPointF entryL(v1x - 30, axisY - h * sc), entryR(v1x - 30, axisY + h * sc);
    const QPointF entries[2] = {entryL, entryR};   // the two marginal-ray heights, top and bottom
    // Outgoing ray through a focal point: to the focus itself when it is real, or away from the
    // virtual focus (extended to the right edge) when the element spreads the beam.
    const auto bentRay = [&](const QPointF& entry, double focusX, const QColor& c, double w) {
        if (focusX > entry.x()) {
            ray(p, entry, QPointF(focusX, axisY), c, w);
        } else {
            const QPointF dir = entry - QPointF(focusX, axisY);
            const double s = (a.right() - 24 - entry.x()) / std::max(1.0, dir.x());
            ray(p, entry, entry + dir * s, c, w);
        }
    };

    if (in.spectrum) {
        // One element in three colours: parallel rays in the red/green/blue of each line, bent to
        // that line's own focus. The split is a fraction of a millimetre on this scale, so the
        // foci ticks coincide - the numbers are in the readout below and on the chart.
        const TL::GlassCurve glassCurve = TL::glassFor(in.n);
        for (double nm : {486.1, 587.6, 656.3}) {
            ThickLensInput s = in;
            s.n = TL::cauchyIndex(glassCurve.a, glassCurve.b, nm);
            const TL::Result rs = TL::analyse(s);
            if (!rs.valid) continue;
            const QColor c = spectralInk(nm);
            for (const QPointF& e : entries) {
                ray(p, QPointF(24, e.y()), e, c, 1.4);
                bentRay(e, v2x + rs.backFocal * sc, c, 1.2);
            }
        }
        tick(v2x + r.backFocal * sc, "F′", t.sage, false);
    } else if (r.converging) {
        // ---- marginal rays from infinity: they cross the axis in front of the paraxial focus
        const double paraxialX = v2x + r.backFocal * sc;
        const double marginalX = v2x + r.marginalFocus * sc;
        for (const QPointF& e : entries) {
            ray(p, QPointF(24, e.y()), e, t.amber, 1.5);
            ray(p, e, QPointF(marginalX, axisY), t.amber, 1.3);
        }
        p.setPen(QPen(t.sage, 1.2, Qt::DashLine));
        p.drawLine(QPointF(paraxialX, axisY - 26), QPointF(paraxialX, axisY + 26));
        if (std::fabs(marginalX - paraxialX) > 1.5) {                       // the aberration is visible
            p.setPen(QPen(t.error, 1.2, Qt::DashLine));
            p.drawLine(QPointF(marginalX, axisY - 16), QPointF(marginalX, axisY + 16));
            text(p, QPointF((paraxialX + marginalX) / 2, axisY - 34), "ΔSA", t.error, 9, Qt::AlignHCenter);
        }
    } else {
        // Diverging element: parallel light spreads as if from the virtual front focus - the
        // outgoing rays bend away from the axis instead of crossing it.
        for (const QPointF& e : entries) {
            ray(p, QPointF(24, e.y()), e, t.amber, 1.5);
            bentRay(e, v2x + r.backFocal * sc, t.amber, 1.3);
        }
    }

    // ---- the entered object and its image (principal-plane construction, chief ray through H₁H₂)
    if (!in.spectrum && !r.atInfinity && r.valid) {
        const double objX = v1x - in.objectDistance * sc;
        const double objH = halfD * 0.55;
        const QPointF objTip(objX, axisY - objH);
        const double imgX = v2x + r.h2 * sc + r.imageFromH2 * sc;
        const double imgH = std::clamp(std::fabs(r.magnification) * objH, halfD * 0.18, halfD * 0.95);
        const QPointF imgTip(imgX, axisY + (r.magnification < 0 ? imgH : -imgH));
        ray(p, objTip, imgTip, t.sage, 1.1, -1);
        p.setPen(QPen(t.text, 1.6));
        p.drawLine(QPointF(objX, axisY), objTip);
        head(p, objTip, QPointF(0, -1), t.text, 8);
        text(p, QPointF(objX, axisY + 15), "dₒ", t.text, 9, Qt::AlignHCenter);
        p.setPen(QPen(r.real ? t.sage : t.dim, 1.6, r.real ? Qt::SolidLine : Qt::DashLine));
        p.drawLine(QPointF(imgX, axisY), imgTip);
        head(p, imgTip, QPointF(0, r.magnification < 0 ? 1 : -1), r.real ? t.sage : t.dim, 8);
        text(p, QPointF(imgX, r.magnification < 0 ? imgTip.y() + 14 : axisY + 15), "dᵢ", r.real ? t.sage : t.dim, 9, Qt::AlignHCenter);
    }

    // ---- the labels of the design
    platedText(p, QPointF(20, a.top() + 18), "THICK LENS · PRINCIPAL PLANES", t.amber, 10);
    platedText(p, QPointF(a.right() - 20, a.top() + 18), QString::fromStdString(r.element).toUpper(), t.amber, 10, Qt::AlignRight);
    platedText(p, QPointF(a.center().x(), a.top() + 52), "H₁ offset from V₁ · H₂ from V₂ · distances in cm", t.muted, 8, Qt::AlignHCenter);
    if (in.spectrum) {
        const TL::GlassCurve glassCurve = TL::glassFor(in.n);
        const auto focalAt = [&](double nm) {
            ThickLensInput s = in;
            s.n = TL::cauchyIndex(glassCurve.a, glassCurve.b, nm);
            const TL::Result rs = TL::analyse(s);
            return rs.valid ? rs.focalLength : 0.0;
        };
        platedText(p, QPointF(20, a.bottom() - 34), QString("f(486.1 nm) = ") + num(focalAt(486.1), 2) + QString(" cm · f(656.3 nm) = ") + num(focalAt(656.3), 2) + " cm", t.muted, 10);
        platedText(p, QPointF(20, a.bottom() - 18), QString("t = ") + num(in.thickness, 2) + QString(" cm · D = ") + num(in.diameter, 2) + " cm", t.muted, 10);
    } else {
        platedText(p, QPointF(20, a.bottom() - 34), QString("f = ") + num(r.focalLength, 2) + QString(" cm · BFL = ") + num(r.backFocal, 2) + " cm", t.muted, 10);
        platedText(p, QPointF(20, a.bottom() - 18), QString("t = ") + num(in.thickness, 2) + QString(" cm · D = ") + num(in.diameter, 2) + QString(" cm · ") + QString::fromStdString(r.saClass), t.muted, 10);
    }
    if (!in.spectrum && r.converging)
        platedText(p, QPointF(a.right() - 20, a.bottom() - 52), QString("marginal (h = %1 cm) vs paraxial focus").arg(num(h, 2)), t.dim, 9, Qt::AlignRight);
    p.restore();
}

void ThickLensCanvas::wheelEvent(QWheelEvent* event) {
    const QPoint angleDelta = event->angleDelta();
    const QPoint pixelDelta = event->pixelDelta();
    const double steps = angleDelta.y() != 0 ? angleDelta.y() / 120.0 : pixelDelta.y() / 120.0;
    if (steps == 0.0) {
        event->ignore();
        return;
    }

    const double oldZoom = m_zoom;
    const double factor = std::pow(1.2, std::clamp(steps, -8.0, 8.0));
    const double newZoom = std::clamp(oldZoom * factor, 0.5, 4.0);
    if (std::abs(newZoom - oldZoom) < 1.0e-9) {
        event->accept();
        return;
    }

    // Keep the point under the pointer fixed as the user zooms in or out.
    const QPointF centre = rect().center();
    const QPointF offset = event->position() - centre;
    m_pan = offset - (offset - m_pan) * (newZoom / oldZoom);
    m_zoom = newZoom;
    update();
    event->accept();
}

void ThickLensCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_panning = true;
        m_lastPanPoint = event->position();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void ThickLensCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_panning) {
        m_pan += event->position() - m_lastPanPoint;
        m_lastPanPoint = event->position();
        update();
        event->accept();
        return;
    }
    GridCanvas::mouseMoveEvent(event);
}

void ThickLensCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_panning) {
        m_panning = false;
        m_lastPanPoint = {};
        setCursor(Qt::OpenHandCursor);
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

void ThickLensCanvas::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_panning = false;
        m_lastPanPoint = {};
        m_zoom = 1.0;
        m_pan = {};
        setCursor(Qt::OpenHandCursor);
        update();
        event->accept();
        return;
    }
    GridCanvas::mouseDoubleClickEvent(event);
}

bool ThickLensCanvas::event(QEvent* event) {
    if (event->type() == QEvent::UngrabMouse && m_panning) {
        m_panning = false;
        m_lastPanPoint = {};
        setCursor(Qt::OpenHandCursor);
    }
    return GridCanvas::event(event);
}

} // namespace phy104
