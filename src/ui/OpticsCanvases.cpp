#include "OpticsCanvases.h"
#include "ExperimentReports.h"
#include "NumberFormat.h"
#include "ThickLens.h"
#include "PhysicsCalculator.h"
#include "Spectrum.h"
#include "LanguageManager.h"
#include "ThemeManager.h"

#include <QAbstractAnimation>
#include <QEvent>
#include <QFile>
#include <QFontMetricsF>
#include <QHideEvent>
#include <QImage>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QShowEvent>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <functional>
#include <iterator>
#include <limits>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <optional>
#include <vector>

namespace phy104 {
namespace ER = ExperimentReports;
namespace PC = PhysicsCalculator;
namespace WE = WaveExperiments;
namespace TL = ThickLens;
namespace {

QColor mix(const QColor& a, const QColor& b, double t);
constexpr double kNewtonWhiteReferenceNm = 550.0;
constexpr double kWaveWhiteBandsNm[] = {420.0, 470.0, 520.0, 565.0, 610.0, 655.0};

constexpr double kDeg = std::numbers::pi / 180.0;
constexpr double kMichelsonPixelsPerUm = 10.0;
constexpr double kMichelsonBenchVerticalFraction = 0.38;
constexpr double kDoubleSlitMinScreenDistanceM = 0.05;
constexpr double kDoubleSlitMaxScreenDistanceM = 10.0;
constexpr double kDoubleSlitScreenLeftFraction = 0.32;
constexpr double kDoubleSlitScreenRightGutterPx = 28.0;
const Theme& th() { return ThemeManager::instance().theme(); }

void drawLightPulse(QPainter& p, const QPointF& point, const QColor& color) {
    p.save();
    const QColor glow = color.lighter(165);
    p.setPen(QPen(glow, 1.1));
    p.setBrush(th().canvas);
    p.drawEllipse(point, 4.0, 4.0);
    p.setPen(Qt::NoPen);
    p.setBrush(glow);
    p.drawEllipse(point, 1.6, 1.6);
    p.restore();
}

/// One pulse travels to the boundary, then the reflected and transmitted pulses leave together.
void drawSplitLightPulses(QPainter& p, double phase, const QPointF& incomingStart, const QPointF& boundary,
                          const QPointF& reflectedEnd, const std::optional<QPointF>& transmittedEnd,
                          const QColor& color) {
    constexpr double incomingFraction = 0.38;
    phase = std::clamp(phase, 0.0, 1.0);
    if (phase < incomingFraction) {
        const double alongIncoming = phase / incomingFraction;
        drawLightPulse(p, incomingStart + (boundary - incomingStart) * alongIncoming, color);
        return;
    }
    const double alongOutgoing = (phase - incomingFraction) / (1.0 - incomingFraction);
    drawLightPulse(p, boundary + (reflectedEnd - boundary) * alongOutgoing, color);
    if (transmittedEnd)
        drawLightPulse(p, boundary + (*transmittedEnd - boundary) * alongOutgoing, color);
}

void drawBentLightPulse(QPainter& p, double phase, const QPointF& start, const QPointF& bend,
                        const QPointF& end, const QColor& color) {
    const QPointF incoming = bend - start;
    const QPointF outgoing = end - bend;
    const double incomingLength = std::hypot(incoming.x(), incoming.y());
    const double outgoingLength = std::hypot(outgoing.x(), outgoing.y());
    const double totalLength = incomingLength + outgoingLength;
    if (totalLength < 1e-6) return;

    double travelled = std::clamp(phase, 0.0, 1.0) * totalLength;
    QPointF position;
    if (travelled <= incomingLength || outgoingLength < 1e-6) {
        position = start + incoming * (incomingLength < 1e-6 ? 0.0 : travelled / incomingLength);
    } else {
        travelled -= incomingLength;
        position = bend + outgoing * (travelled / outgoingLength);
    }
    drawLightPulse(p, position, color);
}

/// One pulse follows a multi-segment route at constant speed (the phase is the fraction of the
/// whole route length travelled), so a beam path that bends at a splitter or a mirror reads as a
/// single travelling pulse instead of one pulse per segment.
void drawRoutePulse(QPainter& p, double phase, const std::vector<QPointF>& waypoints, const QColor& color) {
    if (waypoints.size() < 2) return;
    double totalLength = 0.0;
    for (std::size_t i = 1; i < waypoints.size(); ++i)
        totalLength += std::hypot(waypoints[i].x() - waypoints[i - 1].x(), waypoints[i].y() - waypoints[i - 1].y());
    if (totalLength < 1e-6) return;

    double travelled = std::clamp(phase, 0.0, 1.0) * totalLength;
    for (std::size_t i = 1; i < waypoints.size(); ++i) {
        const QPointF segment = waypoints[i] - waypoints[i - 1];
        const double segmentLength = std::hypot(segment.x(), segment.y());
        if (travelled <= segmentLength || i == waypoints.size() - 1) {
            const double fraction = segmentLength < 1e-6 ? 0.0 : std::clamp(travelled / segmentLength, 0.0, 1.0);
            drawLightPulse(p, waypoints[i - 1] + segment * fraction, color);
            return;
        }
        travelled -= segmentLength;
    }
}

struct DoubleSlitScreenTravel {
    double minimumX;
    double maximumX;
};

DoubleSlitScreenTravel doubleSlitScreenTravel(const QRectF& area) {
    const double width = area.width();
    const double slitX = area.left() + width * 0.34;
    const double screenWidth = std::clamp(width * 0.055, 12.0, 20.0);
    const double minimumX = slitX + width * kDoubleSlitScreenLeftFraction;
    const double maximumX = std::max(minimumX, area.right() - screenWidth - kDoubleSlitScreenRightGutterPx);
    return {minimumX, maximumX};
}

double logarithmicFraction(double value, double minimum, double maximum) {
    if (!(value > 0.0) || !(minimum > 0.0) || !(maximum > minimum)) return 0.0;
    return std::clamp(std::log(value / minimum) / std::log(maximum / minimum), 0.0, 1.0);
}

double doubleSlitScreenLeft(const QRectF& area, double screenDistanceM) {
    const DoubleSlitScreenTravel travel = doubleSlitScreenTravel(area);
    const double fraction = logarithmicFraction(screenDistanceM, kDoubleSlitMinScreenDistanceM,
                                                kDoubleSlitMaxScreenDistanceM);
    return travel.minimumX + (travel.maximumX - travel.minimumX) * fraction;
}

double doubleSlitScreenDistanceAtLeft(const QRectF& area, double screenLeft) {
    const DoubleSlitScreenTravel travel = doubleSlitScreenTravel(area);
    const double fraction = std::clamp((screenLeft - travel.minimumX) /
                                       std::max(1.0, travel.maximumX - travel.minimumX), 0.0, 1.0);
    return kDoubleSlitMinScreenDistanceM *
           std::pow(kDoubleSlitMaxScreenDistanceM / kDoubleSlitMinScreenDistanceM, fraction);
}

QFont monoFont(int px, bool bold = false) {
    QFont f(ThemeManager::monoFont());
    f.setPixelSize(px);
    f.setBold(bold);
    return f;
}

/// Bidi-isolate Latin/numeric runs (LRI ... PDI) so a signed distance stays "+3.00 cm" on an
/// Arabic (RTL) page instead of reordering to "cm 3.00+". Mirrors drawIsolatedText() in Plots.cpp;
/// the isolate marks are zero-width, so callers keep measuring the raw string.
QString isolateLtrRuns(const QString& value) {
    const auto isArabic = [](QChar ch) {
        const ushort code = ch.unicode();
        return (code >= 0x0600 && code <= 0x08FF) || (code >= 0xFB50 && code <= 0xFEFF);
    };
    bool containsArabic = false;
    for (const QChar ch : value) {
        if (isArabic(ch)) {
            containsArabic = true;
            break;
        }
    }
    if (!containsArabic) {
        return QString(QChar(ushort(0x2066))) + value + QChar(ushort(0x2069)); // LRI ... PDI
    }
    QString isolated;
    bool inLtrRun = false;
    for (const QChar ch : value) {
        if (!isArabic(ch) && !inLtrRun) {
            isolated.append(QChar(ushort(0x2066))); // LRI: start of a left-to-right run
            inLtrRun = true;
        } else if (isArabic(ch) && inLtrRun) {
            isolated.append(QChar(ushort(0x2069))); // PDI: end of the run
            inLtrRun = false;
        }
        isolated.append(ch);
    }
    if (inLtrRun) isolated.append(QChar(ushort(0x2069)));
    return isolated;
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
    p.drawText(QPointF(x, pos.y() + fm.ascent() / 2 - 1), isolateLtrRuns(display));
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

/// Diagrams and charts draw on `canvas`, not on a page or a card, so a palette whose `muted`, `dim`, `amber`
/// or `sage` falls short of the WCAG floor there gets the adjusted variant instead. Only the four colours
/// with a derived counterpart are touched; every other line and fill keeps exactly what the palette author
/// chose, and no palette's stored values are modified.
QColor onCanvas(const QColor& c) {
    const Theme& t = th();
    if (c == t.muted) return t.canvasText;
    if (c == t.dim) return t.canvasTick;
    if (c == t.amber) return t.canvasAmber;
    if (c == t.sage) return t.canvasSage;
    return c;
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
            p.setPen(QPen(onCanvas(item.color), 1.8, item.dashed ? Qt::DotLine : Qt::SolidLine, Qt::RoundCap));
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

double newtonGapOffsetPx(double gapNm) {
    // The diagram is schematic: 10 pixels per micrometre exaggerates the physical separation
    // enough to remain visible, while keeping the glass safely inside the canvas at large inputs.
    if (!std::isfinite(gapNm) || gapNm <= 0.0) return 0.0;
    return std::clamp(gapNm * 0.01, 0.0, 24.0);
}

double thickLensDiagramExtent(const ThickLensInput& in, const TL::Result& result) {
    double extent = std::max({std::fabs(result.focalLength) * 2.4, in.thickness * 4.0, in.diameter * 2.4});
    if (!in.spectrum) {
        const double imageDistance = !result.atInfinity && std::isfinite(result.h2 + result.imageFromH2)
            ? std::fabs(result.h2 + result.imageFromH2) : 0.0;
        // Add the object span even when its image is at infinity: the finite object handle remains
        // on screen and draggable at the front focal plane.
        extent = std::max(extent, imageDistance * 1.12) + std::max(0.0, in.objectDistance) * 1.12;
    }
    return std::max(extent, 1e-6);
}

double thinFilmMaximumThicknessPx(double areaHeight) {
    const double filmTop = areaHeight * 0.38;
    return std::max(13.0, std::min(90.0, areaHeight - 70.0 - filmTop - 3.0));
}

double thinFilmThicknessPx(double thicknessNm, double areaHeight) {
    constexpr double minimumThicknessPx = 12.0;
    constexpr double responseNm = 600.0;
    const double maximum = thinFilmMaximumThicknessPx(areaHeight);
    const double safeThickness = std::isfinite(thicknessNm) ? std::max(0.0, thicknessNm) : 0.0;
    // A smooth asymptotic scale keeps the lower interface responsive across typed values rather
    // than making the layer stop moving at an arbitrary 400 nm schematic cutoff.
    return minimumThicknessPx + (maximum - minimumThicknessPx) * safeThickness / (safeThickness + responseNm);
}

double thinFilmThicknessFromY(double y, double areaHeight) {
    constexpr double minimumThicknessPx = 12.0;
    constexpr double responseNm = 600.0;
    const double span = std::max(1.0, thinFilmMaximumThicknessPx(areaHeight) - minimumThicknessPx);
    const double fraction = std::clamp((y - areaHeight * 0.38 - minimumThicknessPx) / span, 0.0, 0.95);
    return std::clamp(responseNm * fraction / (1.0 - fraction), 0.0, 2000.0);
}

double gratingPitchPx(double linesPerCm) {
    constexpr double minimumDensity = 100.0;
    constexpr double maximumDensity = 6000.0;
    const double safeDensity = std::isfinite(linesPerCm)
        ? std::clamp(linesPerCm, minimumDensity, maximumDensity) : 5000.0;
    return 36.0 - 28.0 * (safeDensity - minimumDensity) / (maximumDensity - minimumDensity);
}

double gratingDensityForPitch(double pitchPx) {
    constexpr double minimumDensity = 100.0;
    constexpr double maximumDensity = 6000.0;
    const double fraction = std::clamp((36.0 - pitchPx) / 28.0, 0.0, 1.0);
    return minimumDensity + fraction * (maximumDensity - minimumDensity);
}

} // namespace

// ============================================================================ Refraction & TIR
RefractionCanvas::RefractionCanvas(QWidget* parent) : GridCanvas(parent) {
    setInteractiveItemMoveFeedbackEnabled(true);
    setMinimumSize(220, 280);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(1200);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_animationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

bool RefractionCanvas::simulationRunning() const {
    return m_animation && m_animation->state() == QAbstractAnimation::Running;
}

void RefractionCanvas::startSimulation() {
    m_hasStarted = true;
    if (m_animation && m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void RefractionCanvas::stopSimulation() {
    if (m_animation) m_animation->stop();
    update();
}

void RefractionCanvas::resetSimulation() {
    stopSimulation();
    m_hasStarted = false;
    m_animationPhase = 0.0;
    update();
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
        const QPointF incidentStart = O + inc * L;
        const QPointF reflectedEnd = O + refl * L;
        std::optional<QPointF> transmittedEnd;
        ray(p, incidentStart, O, t.amber, 1.8);
        if (labelRefracted) {
            const QPointF handle = O + inc * (L * 0.64);
            p.setPen(QPen(t.amber, 1.2));
            p.setBrush(t.canvas);
            p.drawEllipse(handle, 3.5, 3.5);
        }
        ray(p, O, reflectedEnd, t.text, 1.5);
        arcDirs(p, O, QPointF(0, -1), inc, 26, t.text);
        text(p, O + unit(QPointF(0, -1) + inc) * 40, QString::number(theta, 'g', 4) + "°", t.text, 9, Qt::AlignHCenter);
        if (res.totalInternalReflection) {
            arcDirs(p, O, QPointF(0, -1), refl, 26, t.text);
            boundedText(p, r, O + unit(QPointF(0, -1) + refl) * 40,
                        QString::number(theta, 'g', 4) + "°", t.text, 9, Qt::AlignHCenter);
            boundedText(p, r, O + QPointF(40, 30), "No transmitted ray", t.muted, 10);
        } else {
            const QPointF rd(std::sin(t2), std::cos(t2));
            transmittedEnd = O + rd * L;
            ray(p, O, *transmittedEnd, t.amber, 1.8);
            arcDirs(p, O, QPointF(0, 1), rd, 30, t.text);
            boundedText(p, r, O + unit(QPointF(0, 1) + rd) * 48,
                        num(res.refractedDeg, 2) + "°", t.text, 9, Qt::AlignHCenter);
            if (labelRefracted)
                boundedText(p, r, O + rd * L + QPointF(6, 4), "Refracted ray", t.text, 9);
        }
        if (m_hasStarted)
            drawSplitLightPulses(p, m_animationPhase, incidentStart, O, reflectedEnd, transmittedEnd, t.amber);
    };

    drawCase(QRectF(a.left(), a.top(), a.width(), a.height() * 0.47), "A / REFRACTION", thetaA, true);
    drawCase(QRectF(a.left(), a.top() + a.height() * 0.47, a.width(), a.height() * 0.45), "B / TOTAL INTERNAL REFLECTION", thetaB, false);

    adaptiveLegend(p, QRectF(a.left() + 8, a.bottom() - 42, std::max(1.0, a.width() - 16), 38),
                   {{"Incident / refracted", t.amber}, {"Reflected", t.text}, {"Normal", t.dim, true}});
}

// ============================================================================ TIR (single case)
TirCanvas::TirCanvas(QWidget* parent) : GridCanvas(parent) {
    setInteractiveItemMoveFeedbackEnabled(true);
    setMinimumSize(220, 300);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(1200);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_animationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

bool TirCanvas::simulationRunning() const {
    return m_animation && m_animation->state() == QAbstractAnimation::Running;
}

void TirCanvas::startSimulation() {
    m_hasStarted = true;
    if (m_animation && m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void TirCanvas::stopSimulation() {
    if (m_animation) m_animation->stop();
    update();
}

void TirCanvas::resetSimulation() {
    stopSimulation();
    m_hasStarted = false;
    m_animationPhase = 0.0;
    update();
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

    p.setPen(QPen(onCanvas(t.dim), 1, Qt::DashLine));                               // normal
    p.drawLine(QPointF(O.x(), a.top() + 28), QPointF(O.x(), a.bottom() - 40));
    boundedText(p, a, QPointF(O.x() + 12, a.top() + 46), "Normal", t.dim, 10);
    p.setPen(QPen(onCanvas(t.sage), 1.6));                                          // interface
    p.drawLine(QPointF(20, O.y()), QPointF(a.right() - 20, O.y()));
    boundedText(p, a, QPointF(a.right() - 24, O.y() + 14), "Interface", t.sage, 10, Qt::AlignRight);

    const QPointF inc(-std::sin(t1), -std::cos(t1)), refl(std::sin(t1), -std::cos(t1));
    const QPointF incidentStart = O + inc * L;
    const QPointF reflectedEnd = O + refl * L;
    std::optional<QPointF> transmittedEnd;
    ray(p, incidentStart, O, t.amber, 2.0);
    const QPointF dragHandle = O + inc * (L * 0.64);
    p.setPen(QPen(onCanvas(t.amber), 1.3));
    p.setBrush(t.canvas);
    p.drawEllipse(dragHandle, 4.0, 4.0);
    ray(p, O, reflectedEnd, t.text, 1.8);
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
        p.setPen(onCanvas(t.text));
        const QRectF message(a.left() + 14, a.bottom() - 88, std::max(1.0, a.width() - 28), 24);
        p.drawText(message, Qt::AlignHCenter | Qt::AlignVCenter | Qt::TextWordWrap,
                   LanguageManager::instance().text("No propagating transmitted ray"));
    } else {
        const double t2 = res.refractedDeg * kDeg;
        const QPointF rd(std::sin(t2), std::cos(t2));
        transmittedEnd = O + rd * L * 0.8;
        ray(p, O, *transmittedEnd, t.amber, 2.0);
        boundedText(p, a, *transmittedEnd + QPointF(8, 8), "Refracted ray", t.amber, 10);
    }
    if (m_hasStarted)
        drawSplitLightPulses(p, m_animationPhase, incidentStart, O, reflectedEnd, transmittedEnd, t.amber);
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
    setInteractiveItemMoveFeedbackEnabled(true);
    setBackgroundGrid(true);
    setMinimumSize(280, 220);
    setAccessibleDescription("Drag the object arrow along the axis to change the object distance.");
    setToolTip("Drag the object arrow to change dₒ.");
    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(1400);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_animationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

bool LensCanvas::simulationRunning() const {
    return m_animation && m_animation->state() == QAbstractAnimation::Running;
}

void LensCanvas::startSimulation() {
    m_hasStarted = true;
    if (m_animation && m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void LensCanvas::stopSimulation() {
    if (m_animation) m_animation->stop();
    update();
}

void LensCanvas::resetSimulation() {
    stopSimulation();
    m_hasStarted = false;
    m_animationPhase = 0.0;
    update();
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
    p.drawEllipse(objectDistanceHandlePosition(), 3.5, 3.5);

    if (img.atInfinity) {
        text(p, QPointF(a.center().x(), a.top() + 22), "Image at infinity (object in the focal plane)", t.error, 10, Qt::AlignHCenter);
    } else {
        const QPointF T(lx + img.imageDistance * sc, axisY - img.magnification * hp);
        const auto drawPrincipalRay = [&](const QPointF& hit) {
            ray(p, tip, hit, t.amber, 1.3);
            const QPointF physicalEnd = img.real
                ? extendTo(hit, T, a.right() - 10)
                : extendTo(hit, hit + unit(hit - T) * 1000, a.right() - 10);
            ray(p, hit, physicalEnd, t.amber, 1.3);
            if (!img.real) ray(p, hit, T, t.muted, 1, -1, Qt::DashLine); // virtual extension is not a light path
            if (m_hasStarted) drawBentLightPulse(p, m_animationPhase, tip, hit, physicalEnd, t.amber);
        };
        // Principal ray 1: parallel to axis → through far focal point (hits lens at object height)
        if (m_showParallelRay) drawPrincipalRay(QPointF(lx, tip.y()));
        // Principal ray 2: through lens center → undeviated (hits lens at axis height)
        if (m_showCenterRay) drawPrincipalRay(QPointF(lx, axisY));
        // Principal ray 3: through focal point → emerges parallel (hits lens at image height)
        if (m_showFocalRay) drawPrincipalRay(QPointF(lx, T.y()));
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

QPointF LensCanvas::objectDistanceHandlePosition() const {
    const ObjectGeom geometry = objectGeometry();
    return geometry.base + (geometry.tip - geometry.base) * 0.35;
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
    setInteractiveItemMoveFeedbackEnabled(true);
    setBackgroundGrid(true);
    setMinimumSize(280, 220);
    setAccessibleDescription("Drag the object arrow along the axis to change the object distance.");
    setToolTip("Drag the object arrow to change dₒ.");
    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(1400);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_animationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

bool MirrorCanvas::simulationRunning() const {
    return m_animation && m_animation->state() == QAbstractAnimation::Running;
}

void MirrorCanvas::startSimulation() {
    m_hasStarted = true;
    if (m_animation && m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void MirrorCanvas::stopSimulation() {
    if (m_animation) m_animation->stop();
    update();
}

void MirrorCanvas::resetSimulation() {
    stopSimulation();
    m_hasStarted = false;
    m_animationPhase = 0.0;
    update();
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
    p.drawEllipse(objectDistanceHandlePosition(), 3.5, 3.5);
    if (m_detailed) text(p, tip + QPointF(-4, -14), QString(" ") + QString(m_in.h > 0 ? "+" : "") + num(m_in.h, 2) + " cm", t.text, 10);

    if (!img.atInfinity) {
        const double ix = vx - di * sc;
        const QPointF T(ix, axisY - img.magnification * hp);
        const double dy = tip.y() - axisY;
        const double hitX = cx + (concave ? 1 : -1) * std::sqrt(std::max(0.0, R * R - dy * dy));
        const auto drawPrincipalRay = [&](const QPointF& hit) {
            ray(p, tip, hit, t.amber, 1.4);
            const QPointF physicalEnd = img.real
                ? extendTo(hit, T, 14)
                : extendTo(hit, hit + unit(hit - T) * 1000, 14);
            ray(p, hit, physicalEnd, t.amber, 1.4);
            if (!img.real) ray(p, hit, T, t.muted, 1, -1, Qt::DashLine); // virtual extension is not a light path
            if (m_hasStarted) drawBentLightPulse(p, m_animationPhase, tip, hit, physicalEnd, t.amber);
        };
        // Principal ray 1: parallel to axis → reflects through focal point
        if (m_showParallelRay) drawPrincipalRay(QPointF(hitX, tip.y()));
        // Principal ray 2: through pole → reflects at equal angle
        if (m_showCenterRay) drawPrincipalRay(QPointF(vx, axisY));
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

    // Header labels are plated text: drawing them after the rays lets their plates
    // sit over a long principal ray instead of the ray striking through the glyphs.
    platedText(p, QPointF(14, a.top() + 16), mirrorKind + " / " + imageKind, t.amber, 10, Qt::AlignLeft, false, true);
    if (m_detailed) {
        platedText(p, QPointF(18, a.top() + 42), "In front · real space", t.muted, 10);
        platedText(p, QPointF(a.right() - 16, a.top() + 42), "Behind · virtual space", t.muted, 10, Qt::AlignRight);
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

QPointF MirrorCanvas::objectDistanceHandlePosition() const {
    const ObjectGeom geometry = objectGeometry();
    return geometry.base + (geometry.tip - geometry.base) * 0.35;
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
    setInteractiveItemMoveFeedbackEnabled(true);
    setBackgroundGrid(true);
    setMinimumSize(280, 250);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
    setAccessibleDescription("Drag the incident ray or amber handle to change the incidence angle on the first face.");
    setToolTip("Drag the incident ray or amber handle to change i₁.");
    m_rayAnimation = new QVariantAnimation(this);
    m_rayAnimation->setStartValue(0.0);
    m_rayAnimation->setEndValue(1.0);
    m_rayAnimation->setDuration(960);
    m_rayAnimation->setLoopCount(-1);
    m_rayAnimation->setEasingCurve(QEasingCurve::Linear);
    connect(m_rayAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_rayAnimationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

bool PrismCanvas::rayAnimationRunning() const {
    return m_rayAnimation && m_rayAnimation->state() == QAbstractAnimation::Running;
}

void PrismCanvas::startSimulation() {
    m_hasStarted = true;
    if (m_rayAnimation && m_rayAnimation->state() == QAbstractAnimation::Stopped) m_rayAnimation->start();
}

void PrismCanvas::stopSimulation() {
    if (m_rayAnimation) m_rayAnimation->stop();
    update();
}

void PrismCanvas::resetSimulation() {
    stopSimulation();
    m_hasStarted = false;
    m_rayAnimationPhase = 0.0;
    update();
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
    const bool showLightPulses = m_hasStarted;
    const auto drawLightPulse = [&](QPointF from, QPointF to, const QColor& color, double phase) {
        if (!showLightPulses) return;
        const QPointF center = from + (to - from) * std::clamp(phase, 0.0, 1.0);
        QColor halo = color;
        halo.setAlpha(125);
        QColor edge = color;
        edge.setAlpha(0);
        QRadialGradient glow(center, 8.5);
        glow.setColorAt(0.0, QColor(255, 255, 230, 225));
        glow.setColorAt(0.28, halo);
        glow.setColorAt(1.0, edge);
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(center, 8.5, 8.5);
        p.setBrush(QColor(255, 255, 235, 230));
        p.drawEllipse(center, 1.8, 1.8);
    };
    auto drawPath = [&](const Trace& tr, const QColor& c, bool annotate, bool drawIncident, double phase) {
        if (drawIncident) {
            const double sx = (P1.x() - 22) / std::max(0.05, tr.d0.x());
            const QPointF source = P1 - tr.d0 * sx;
            ray(p, source, P1, c, rayWidth, arrowAt);
            drawLightPulse(source, P1, c, phase);
        }
        if (!tr.ok) return;
        ray(p, P1, tr.P2, c, rayWidth, arrowAt);
        drawLightPulse(P1, tr.P2, c, std::fmod(phase + 0.34, 1.0));
        if (tr.tir) {
            if (annotate) text(p, tr.P2 + QPointF(10, -8), "TIR at the exit face: no emergent ray", t.error, 10);
            return;
        }
        const double ex = (a.right() - 22 - tr.P2.x()) / std::max(0.05, tr.d2.x());
        const QPointF exitEnd = tr.P2 + tr.d2 * std::max(30.0, ex);
        ray(p, tr.P2, exitEnd, c, rayWidth, arrowAt);
        drawLightPulse(tr.P2, exitEnd, c, std::fmod(phase + 0.68, 1.0));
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
        drawPath(main, spectralInk(m_in.wavelengthNm), true, true, m_rayAnimationPhase);
    } else {
        // White light follows one common incident path, then separates into seven thin, arrow-free rays.
        const double sx = (P1.x() - 22) / std::max(0.05, main.d0.x());
        const QPointF source = P1 - main.d0 * sx;
        ray(p, source, P1, t.text, 1.9, 0.5);
        drawLightPulse(source, P1, t.text, m_rayAnimationPhase);
        for (qsizetype i = 0; i < m_extra.size(); ++i) {
            const PrismPath& e = m_extra[i];
            const double phase = std::fmod(m_rayAnimationPhase + static_cast<double>(i) * 0.08, 1.0);
            drawPath(trace(e.nPrism, e.nMedium), e.color, false, false, phase);
        }
    }

    {   // drag handle on the incident ray (both modes share the one incident path)
        const double hsx = (P1.x() - 22) / std::max(0.05, main.d0.x());
        const QPointF handle = P1 - main.d0 * hsx * 0.35;
        if (m_draggingIncidentRay || cursor().shape() == Qt::OpenHandCursor) {
            p.setPen(QPen(t.canvasAmber, 1.2));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(handle, 8.0, 8.0);
        }
        p.setPen(QPen(t.canvas, 1.0));
        p.setBrush(t.canvasAmber);
        p.drawEllipse(handle, 4.2, 4.2);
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
    text(p, QPointF(16, P1.y() + 70), sourceCaption(), spectrumMode ? t.text : t.amber, 10);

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
    // The ray is thin, but its continuous grab corridor should remain forgiving for mouse,
    // touchpad and stylus users; the amber handle itself gets the same hit area.
    return distanceToSegment(point, seg.first, seg.second) <= 18.0;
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
        update();
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void PrismCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingIncidentRay) {
        // Match RefractionCanvas/TirCanvas: measure the incident direction from the fixed entry
        // point, not from the pointer's original grab offset. Keep the recovered ray right-going
        // even if the pointer briefly crosses the prism face during a drag.
        QPointF rayDirection = entryPoint() - event->position();
        if (rayDirection.x() < 0.0) rayDirection = -rayDirection;
        if (std::hypot(rayDirection.x(), rayDirection.y()) > 2.0) {
            const double rayAngle = std::atan2(rayDirection.y(), rayDirection.x()) / kDeg;
            const double incidence = std::clamp(m_in.apex / 2.0 - rayAngle, 0.0, 89.0);
            emit incidenceAngleChanged(incidence);
        }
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
        update();
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

bool PrismCanvas::event(QEvent* event) {
    if (event->type() == QEvent::UngrabMouse && m_draggingIncidentRay) {
        m_draggingIncidentRay = false;
        setCursor(Qt::ArrowCursor);
        update();
    }
    return GridCanvas::event(event);
}

// ============================================================================ double slit
WaveCanvas::WaveCanvas(QWidget* parent) : GridCanvas(parent) {
    setInteractiveItemMoveFeedbackEnabled(true);
    setMinimumSize(280, 260);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
    setAccessibleName("2D Young's double-slit live optical bench");
    setAccessibleDescription("An animated two-dimensional double-slit experiment. Drag the amber L dimension handle to move the screen and change L; the slit gap follows d. In measurement mode, click or drag the screen probe to choose a fringe position.");
    setToolTip("Live 2D bench · drag the amber L handle to move the screen, d changes the slit gap, and detections accumulate one particle at a time.");

    QFile electronFile(QStringLiteral(":/icons/electron-particle.svg"));
    if (electronFile.open(QIODevice::ReadOnly)) m_electronRenderer.load(electronFile.readAll());
    refreshParticleSvg();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        refreshParticleSvg();
        update();
    });

    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(900);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, &WaveCanvas::advanceAnimation);
}

void WaveCanvas::setParticleMode(WaveParticleMode mode) {
    if (m_particleMode == mode) return;
    m_particleMode = mode;
    m_particles.clear();
    m_detections.clear();
    m_spawnAccumulatorMs = 0.0;
    emit detectionCountChanged(0);
    update();
}

void WaveCanvas::setParticleRate(int particlesPerSecond) {
    m_particleRate = std::clamp(particlesPerSecond, 1, 50);
}

void WaveCanvas::clearDetections() {
    m_particles.clear();
    m_detections.clear();
    m_spawnAccumulatorMs = 0.0;
    emit detectionCountChanged(0);
    update();
}

void WaveCanvas::startSimulation() {
    m_simulationRunning = true;
    if (!m_animation || !isVisible() || m_animation->state() == QAbstractAnimation::Running) return;
    m_phase = 0.0;
    m_animationPhase = 0.0;
    m_lastPhase = 0.0;
    m_haveAnimationPhase = true;
    if (m_particles.isEmpty()) spawnParticle();
    m_animation->start();
}

void WaveCanvas::stopSimulation() {
    m_simulationRunning = false;
    if (m_animation) m_animation->stop();
    m_animationPhase = 0.0;
    m_haveAnimationPhase = false;
    update();
}

void WaveCanvas::setInput(const SlitInput& in, bool wavefronts, bool showMeasuredPosition,
                          double measuredPositionMm, double sigmaMeasuredPositionMm, bool whiteLight) {
    const bool whiteLightChanged = m_whiteLight != whiteLight;
    const bool experimentChanged = !m_hasInput ||
        std::fabs(m_in.wavelengthNm - in.wavelengthNm) > 1e-12 ||
        std::fabs(m_in.separationMm - in.separationMm) > 1e-12 ||
        std::fabs(m_in.screenM - in.screenM) > 1e-12 ||
        std::fabs(m_in.slitWidthMm - in.slitWidthMm) > 1e-12 ||
        std::fabs(m_in.intensityRatio - in.intensityRatio) > 1e-12 ||
        m_in.showEnvelope != in.showEnvelope || whiteLightChanged;
    const bool wavelengthChanged = !m_hasInput || std::fabs(m_in.wavelengthNm - in.wavelengthNm) > 1e-12;
    m_in = in;
    m_hasInput = true;
    m_wavefronts = wavefronts;
    m_whiteLight = whiteLight;
    m_showMeasuredPosition = showMeasuredPosition;
    if (!m_showMeasuredPosition && m_draggingProbe) {
        m_draggingProbe = false;
        setCursor(Qt::ArrowCursor);
    }
    m_measuredPositionMm = std::isfinite(measuredPositionMm) ? std::max(0.0, measuredPositionMm) : 0.0;
    m_sigmaMeasuredPositionMm = std::isfinite(sigmaMeasuredPositionMm) ? std::max(0.0, sigmaMeasuredPositionMm) : 0.0;
    if (experimentChanged) {
        m_particles.clear();
        m_detections.clear();
        m_spawnAccumulatorMs = 0.0;
        emit detectionCountChanged(0);
    }
    if (wavelengthChanged || whiteLightChanged) refreshParticleSvg();
    update();
}

double WaveCanvas::screenHalfRange() const {
    // The screen has a fixed 40 mm physical height. Keeping that scale independent of λL/d makes
    // fringe spacing visibly expand or contract as the experiment is changed, rather than auto-zooming
    // every setting back to the same-looking six fringes.
    double halfRange = 0.020;
    if (m_showMeasuredPosition) {
        const double observedExtent = (m_measuredPositionMm + 2.0 * m_sigmaMeasuredPositionMm) * 1e-3;
        if (std::isfinite(observedExtent)) halfRange = std::max(halfRange, observedExtent * 1.10);
    }
    return std::max(halfRange, 1e-9);
}

double WaveCanvas::relativeIntensityForWavelength(double yMetres, double wavelengthNm) const {
    const double lambda = wavelengthNm * 1e-9;
    const double separation = m_in.separationMm * 1e-3;
    const double slitWidth = m_in.slitWidthMm * 1e-3;
    if (!(lambda > 0.0) || !(separation > 0.0) || !(m_in.screenM > 0.0) ||
        !std::isfinite(lambda) || !std::isfinite(separation) || !std::isfinite(m_in.screenM)) return 0.0;
    double value = PC::relativeIntensityUnequal(yMetres, lambda, m_in.screenM, separation, m_in.intensityRatio);
    if (m_in.showEnvelope && slitWidth > 0.0)
        value *= PC::singleSlitEnvelope(yMetres, lambda, m_in.screenM, slitWidth);
    return std::isfinite(value) ? std::clamp(value, 0.0, 1.0) : 0.0;
}

double WaveCanvas::relativeIntensity(double yMetres) const {
    if (!m_whiteLight) return relativeIntensityForWavelength(yMetres, m_in.wavelengthNm);
    double totalIntensity = 0.0;
    for (double bandNm : kWaveWhiteBandsNm)
        totalIntensity += relativeIntensityForWavelength(yMetres, bandNm);
    return totalIntensity / static_cast<double>(std::size(kWaveWhiteBandsNm));
}

void WaveCanvas::refreshParticleSvg() {
    const QColor wavelengthColor = m_whiteLight ? th().text : spectralInk(m_in.wavelengthNm);
    if (!m_particleColor.isValid() || wavelengthColor != m_particleColor) {
        m_particleColor = wavelengthColor;
        QFile photonFile(QStringLiteral(":/icons/photon-particle.svg"));
        if (photonFile.open(QIODevice::ReadOnly)) {
            QByteArray svg = photonFile.readAll();
            svg.replace("__PARTICLE_COLOR__", wavelengthColor.name(QColor::HexRgb).toUtf8());
            m_photonRenderer.load(svg);
        }
    }
}

void WaveCanvas::showEvent(QShowEvent* event) {
    GridCanvas::showEvent(event);
    if (m_simulationRunning) startSimulation();
}

void WaveCanvas::hideEvent(QHideEvent* event) {
    if (m_animation) m_animation->stop();
    m_haveAnimationPhase = false;
    GridCanvas::hideEvent(event);
}

void WaveCanvas::advanceAnimation(const QVariant& value) {
    const double phase = std::clamp(value.toDouble(), 0.0, 1.0);
    if (!m_haveAnimationPhase) {
        m_lastPhase = phase;
        m_haveAnimationPhase = true;
        m_phase = phase;
        m_animationPhase = phase;
        update();
        return;
    }

    double phaseDelta = phase - m_lastPhase;
    if (phaseDelta < -0.5) phaseDelta += 1.0;
    else if (phaseDelta < 0.0) phaseDelta = 0.0;
    m_lastPhase = phase;
    m_phase = phase;
    m_animationPhase = phase;

    constexpr double particleTravelMs = 820.0;
    const double elapsedMs = phaseDelta * 900.0;
    bool detectionsChanged = false;
    for (qsizetype i = m_particles.size(); i > 0;) {
        --i;
        MovingParticle& particle = m_particles[i];
        particle.progress += elapsedMs / particleTravelMs;
        if (particle.progress >= 1.0) {
            m_detections.push_back({particle.screenYMetres, randomUnit(), 1.5 + randomUnit() * 0.9});
            if (m_detections.size() > 720) m_detections.remove(0, m_detections.size() - 720);
            m_particles.removeAt(i);
            detectionsChanged = true;
            emit screenDetectionOccurred();
        }
    }

    const double emissionIntervalMs = 1000.0 / static_cast<double>(m_particleRate);
    m_spawnAccumulatorMs += elapsedMs;
    int emitted = 0;
    while (m_spawnAccumulatorMs >= emissionIntervalMs && emitted < 64) {
        m_spawnAccumulatorMs -= emissionIntervalMs;
        spawnParticle();
        ++emitted;
    }
    update();
    if (detectionsChanged) emit detectionCountChanged(static_cast<int>(m_detections.size()));
}

double WaveCanvas::randomUnit() {
    // A tiny deterministic generator is sufficient for this visual detector and keeps UI tests repeatable.
    m_randomState ^= m_randomState << 13;
    m_randomState ^= m_randomState >> 17;
    m_randomState ^= m_randomState << 5;
    return static_cast<double>(m_randomState) / static_cast<double>(std::numeric_limits<std::uint32_t>::max());
}

void WaveCanvas::spawnParticle() {
    const double halfRange = screenHalfRange();
    double candidate = 0.0;
    for (int attempt = 0; attempt < 96; ++attempt) {
        candidate = (2.0 * randomUnit() - 1.0) * halfRange;
        if (randomUnit() <= relativeIntensity(candidate)) break;
    }
    m_particles.push_back({0.0, candidate, randomUnit() >= 0.5});
}

void WaveCanvas::updateProbeFromPointer(const QPointF& position) {
    if (!m_showMeasuredPosition || m_probeDisplayHalfHeight <= 0.0 || m_probePhysicalHalfRangeM <= 0.0) return;
    const double relativeY = (m_probeCenterY - position.y()) / m_probeDisplayHalfHeight;
    const double physicalY = std::clamp(relativeY, -1.0, 1.0) * m_probePhysicalHalfRangeM;
    emit measuredPositionSelected(std::fabs(physicalY) * 1e3);
}

bool WaveCanvas::isNearScreenDistanceHandle(const QPointF& point) const {
    const QPointF handle = m_screenDistanceHandlePosition;
    return handle.x() >= 0.0 && QRectF(handle.x() - 11.0, handle.y() - 10.0, 22.0, 20.0).contains(point);
}

void WaveCanvas::mousePressEvent(QMouseEvent* event) {
    // Prefer this specific dimension grip to the more general measurement probe if their hit targets
    // ever meet; measurement mode should not steal an L drag for yₘ.
    if (event->button() == Qt::LeftButton && isNearScreenDistanceHandle(event->position())) {
        m_draggingScreenDistance = true;
        m_screenDistanceDragOffsetX = m_screenDistanceHandlePosition.x() - event->position().x();
        grabMouse();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && m_showMeasuredPosition && m_screenProbeRect.contains(event->position())) {
        m_draggingProbe = true;
        setCursor(Qt::ClosedHandCursor);
        updateProbeFromPointer(event->position());
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void WaveCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingProbe) {
        updateProbeFromPointer(event->position());
        event->accept();
        return;
    }
    if (m_draggingScreenDistance) {
        const QRectF area(rect());
        const double screenLeft = event->position().x() + m_screenDistanceDragOffsetX + 6.0;
        emit screenDistanceChanged(doubleSlitScreenDistanceAtLeft(area, screenLeft));
        event->accept();
        return;
    }
    setCursor(isNearScreenDistanceHandle(event->position()) ||
              (m_showMeasuredPosition && m_screenProbeRect.contains(event->position()))
        ? Qt::OpenHandCursor : Qt::ArrowCursor);
    GridCanvas::mouseMoveEvent(event);
}

void WaveCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingProbe) {
        m_draggingProbe = false;
        setCursor(m_showMeasuredPosition && m_screenProbeRect.contains(event->position())
            ? Qt::OpenHandCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && m_draggingScreenDistance) {
        m_draggingScreenDistance = false;
        releaseMouse();
        setCursor(isNearScreenDistanceHandle(event->position()) ? Qt::OpenHandCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

void WaveCanvas::leaveEvent(QEvent* event) {
    if (!m_draggingProbe && !m_draggingScreenDistance) setCursor(Qt::ArrowCursor);
    GridCanvas::leaveEvent(event);
}

bool WaveCanvas::event(QEvent* event) {
    if (event->type() == QEvent::UngrabMouse && (m_draggingProbe || m_draggingScreenDistance)) {
        m_draggingProbe = false;
        m_draggingScreenDistance = false;
        setCursor(Qt::ArrowCursor);
    }
    return GridCanvas::event(event);
}

void WaveCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const QColor wavelengthColor = spectralInk(m_in.wavelengthNm);
    const QColor particleInk = m_whiteLight ? t.text
        : (m_particleMode == WaveParticleMode::Electron ? t.canvasBlue : wavelengthColor);
    const double screenTop = a.top() + 38.0;
    const double screenBottom = a.bottom() - 47.0;
    const double cy = (screenTop + screenBottom) * 0.5;
    const double screenHeight = std::max(1.0, screenBottom - screenTop);
    const double bx = a.left() + a.width() * 0.34;
    const double screenWidth = std::clamp(a.width() * 0.055, 12.0, 20.0);

    const auto logFraction = [](double value, double minimum, double maximum) {
        if (!(value > 0.0) || !(minimum > 0.0) || !(maximum > minimum)) return 0.0;
        return std::clamp(std::log(value / minimum) / std::log(maximum / minimum), 0.0, 1.0);
    };
    // The screen and its drag handle share one mapping, reaching a compact 28 px gutter for the ±y labels.
    const double sx = doubleSlitScreenLeft(a, m_in.screenM);
    const QRectF screenRect(sx, screenTop, screenWidth, screenHeight);
    const double separationControl = logFraction(m_in.separationMm, 0.01, 5.0);
    const double minGap = std::clamp(screenHeight * 0.10, 14.0, 24.0);
    const double maxGap = std::clamp(screenHeight * 0.42, 44.0, 90.0);
    const double slitGap = minGap + (maxGap - minGap) * separationControl;
    const QPointF S1(bx, cy - slitGap * 0.5), S2(bx, cy + slitGap * 0.5);
    const double physicalHalfRange = screenHalfRange();
    const double displayHalfHeight = std::max(1.0, screenHeight * 0.5);
    const auto screenY = [&](double physicalY) {
        return cy - physicalY / physicalHalfRange * displayHalfHeight;
    };
    m_slitGapPx = slitGap;
    m_apparatusScreenRect = screenRect;

    QString modeLabel = m_whiteLight ? QStringLiteral("WHITE LIGHT · SPECTRUM") : QStringLiteral("COHERENT LIGHT");
    if (m_particleMode == WaveParticleMode::SinglePhoton)
        modeLabel = m_whiteLight ? QStringLiteral("SINGLE PHOTONS · WHITE SPECTRUM") : QStringLiteral("SINGLE PHOTONS");
    else if (m_particleMode == WaveParticleMode::Electron) modeLabel = QStringLiteral("ELECTRONS · λdB = %1 nm")
        .arg(QString::number(m_in.wavelengthNm, 'g', 4));
    text(p, QPointF(a.left() + 12.0, a.top() + 16.0), "YOUNG'S DOUBLE SLIT", t.canvasAmber, 9, Qt::AlignLeft, true);
    boundedText(p, a, QPointF(a.right() - 12.0, a.top() + 16.0),
                QString("%1 · %2 detections").arg(modeLabel).arg(m_detections.size(), 3, 10, QChar('0')),
                t.canvasText, 8, Qt::AlignRight);

    // A pulsing laser source and marching plane-wave fronts make the propagation direction explicit.
    const QRectF laser(a.left() + 8.0, cy - 13.0, 44.0, 26.0);
    const QPointF nozzle(laser.right() + 3.0, cy);
    QColor haloCenter = particleInk;
    haloCenter.setAlpha(108);
    QColor haloEdge = particleInk;
    haloEdge.setAlpha(0);
    QRadialGradient laserGlow(nozzle, 24.0);
    laserGlow.setColorAt(0.0, haloCenter);
    laserGlow.setColorAt(1.0, haloEdge);
    p.setPen(Qt::NoPen);
    p.setBrush(laserGlow);
    p.drawEllipse(nozzle, 24.0, 18.0);
    p.setPen(QPen(t.border, 1.0));
    p.setBrush(t.card);
    p.drawRoundedRect(laser, 4.0, 4.0);
    p.setPen(QPen(onCanvas(t.text), 1.0));
    p.setBrush(particleInk);
    p.drawEllipse(QPointF(laser.right() - 2.0, cy), 3.1, 3.1);
    const QString sourceLabel = m_particleMode == WaveParticleMode::Electron ? QStringLiteral("E-GUN")
        : (m_particleMode == WaveParticleMode::SinglePhoton ? QStringLiteral("1 PHOTON")
           : (m_whiteLight ? QStringLiteral("WHITE LIGHT") : QStringLiteral("LASER")));
    text(p, laser.center() + QPointF(0.0, 1.0), sourceLabel, t.text, 7, Qt::AlignHCenter, true);

    const QPointF beamStart(laser.right() + 5.0, cy);
    const QPointF beamEnd(bx - 8.0, cy);
    QColor beamGlow = particleInk;
    beamGlow.setAlpha(48);
    p.setPen(QPen(beamGlow, 7.0, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(beamStart, beamEnd);
    p.setPen(QPen(particleInk, 1.8, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(beamStart, beamEnd);
    head(p, beamEnd, QPointF(1.0, 0.0), particleInk, 6.0);
    const double beamLength = std::max(0.0, beamEnd.x() - beamStart.x());
    for (int pulse = 0; pulse < 2 && beamLength > 0.0; ++pulse) {
        const double along = std::fmod(m_phase + pulse * 0.5, 1.0);
        const QPointF pulseCenter(beamStart.x() + beamLength * along, cy);
        QColor pulseInk = particleInk;
        pulseInk.setAlpha(150);
        p.setPen(Qt::NoPen);
        p.setBrush(pulseInk);
        p.drawEllipse(pulseCenter, 2.0, 2.0);
    }
    const double planeShift = m_phase * 15.0;
    for (double x = beamStart.x() + 8.0 + planeShift; x < bx - 10.0; x += 15.0) {
        QColor planeWave = particleInk;
        planeWave.setAlpha(m_wavefronts ? 150 : 66);
        p.setPen(QPen(planeWave, 1.0));
        p.drawLine(QPointF(x, screenTop + 4.0), QPointF(x, screenBottom - 4.0));
    }

    const double lambda = m_in.wavelengthNm * 1e-9;
    const double separation = m_in.separationMm * 1e-3;
    const auto intensityAt = [&](double y) { return relativeIntensity(y); };
    const auto intensityAtWavelength = [this](double y, double wavelengthNm) {
        return relativeIntensityForWavelength(y, wavelengthNm);
    };

    QPainterPath illumination;
    illumination.moveTo(S1);
    illumination.lineTo(screenRect.left(), screenTop);
    illumination.lineTo(screenRect.left(), screenBottom);
    illumination.lineTo(S2);
    illumination.closeSubpath();
    QLinearGradient field(S1.x(), cy, screenRect.left(), cy);
    QColor fieldNear = particleInk;
    fieldNear.setAlpha(22);
    QColor fieldFar = particleInk;
    fieldFar.setAlpha(4);
    field.setColorAt(0.0, fieldNear);
    field.setColorAt(1.0, fieldFar);
    p.setPen(Qt::NoPen);
    p.setBrush(field);
    p.drawPath(illumination);

    // Circular Huygens wavefronts expand and reset continuously; intensity mode keeps them faint,
    // while the wavefront tab gives them more weight without replacing the same live apparatus.
    p.save();
    p.setClipRect(QRectF(bx, screenTop, std::max(1.0, screenRect.left() - bx), screenHeight));
    for (const QPointF& source : {S1, S2}) {
        const double firstRadius = 8.0 + m_phase * 22.0;
        for (double radius = firstRadius; radius < screenRect.left() - bx + 18.0; radius += 23.0) {
            QColor wave = particleInk;
            wave.setAlpha(m_wavefronts ? 192 : 82);
            p.setPen(QPen(wave, m_wavefronts ? 1.45 : 1.0));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(source, radius, radius);
        }
    }
    p.restore();

    // The barrier is a single plate. Its drawn slit gap tracks d with a clearly labeled schematic scale.
    p.setPen(QPen(onCanvas(t.sage), 3.0, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(bx, screenTop + 5.0), QPointF(bx, S1.y() - 4.0));
    p.drawLine(QPointF(bx, S1.y() + 4.0), QPointF(bx, S2.y() - 4.0));
    p.drawLine(QPointF(bx, S2.y() + 4.0), QPointF(bx, screenBottom - 5.0));
    p.setPen(Qt::NoPen);
    p.setBrush(t.canvasAmber);
    p.drawEllipse(S1, 3.5, 3.5);
    p.drawEllipse(S2, 3.5, 3.5);
    text(p, S1 + QPointF(8.0, -5.0), "S₁", t.canvasText, 8);
    text(p, S2 + QPointF(8.0, 12.0), "S₂", t.canvasText, 8);

    // Every screen row uses the same path-difference physics as the chart; the physical y scale is fixed.
    p.fillRect(screenRect, t.card);
    const int screenRows = std::max(1, static_cast<int>(std::ceil(screenRect.height())));
    QColor whiteInks[std::size(kWaveWhiteBandsNm)];
    if (m_whiteLight) {
        for (std::size_t band = 0; band < std::size(kWaveWhiteBandsNm); ++band)
            whiteInks[band] = spectralInk(kWaveWhiteBandsNm[band]);
    }
    for (int row = 0; row < screenRows; ++row) {
        const double pixelY = screenTop + row + 0.5;
        const double physicalY = (cy - pixelY) / displayHalfHeight * physicalHalfRange;
        QColor screenInk;
        if (m_whiteLight) {
            double red = 0.0, green = 0.0, blue = 0.0, totalIntensity = 0.0;
            for (std::size_t band = 0; band < std::size(kWaveWhiteBandsNm); ++band) {
                const double intensity = intensityAtWavelength(physicalY, kWaveWhiteBandsNm[band]);
                red += intensity * whiteInks[band].redF();
                green += intensity * whiteInks[band].greenF();
                blue += intensity * whiteInks[band].blueF();
                totalIntensity += intensity;
            }
            const double meanIntensity = std::clamp(totalIntensity / std::size(kWaveWhiteBandsNm), 0.0, 1.0);
            const QColor spectrum = totalIntensity > 1e-9
                ? QColor::fromRgbF(static_cast<float>(std::clamp(red / totalIntensity, 0.0, 1.0)),
                                   static_cast<float>(std::clamp(green / totalIntensity, 0.0, 1.0)),
                                   static_cast<float>(std::clamp(blue / totalIntensity, 0.0, 1.0)))
                : t.card;
            screenInk = mix(t.card, spectrum, meanIntensity);
        } else {
            screenInk = particleInk;
            screenInk.setAlpha(24 + static_cast<int>(std::lround(220.0 * intensityAt(physicalY))));
        }
        p.fillRect(QRectF(screenRect.left() + 2.0, pixelY, std::max(1.0, screenRect.width() - 4.0), 1.2), screenInk);
    }
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(t.border, 1.0));
    p.drawRect(screenRect);
    p.setPen(QPen(onCanvas(t.dim), 1.0, Qt::DashLine));
    p.drawLine(QPointF(bx + 5.0, cy), QPointF(screenRect.left() - 3.0, cy));
    boundedText(p, a, QPointF(screenRect.center().x(), a.top() + 29.0), "SCREEN", t.canvasText, 8, Qt::AlignHCenter);
    boundedText(p, a, QPointF(screenRect.right() + 5.0, screenTop + 5.0), "+y", t.muted, 8);
    boundedText(p, a, QPointF(screenRect.right() + 5.0, screenBottom - 4.0), "−y", t.muted, 8);

    // Constructive and destructive orders are overlaid on the exact screen profile.
    p.save();
    p.setClipRect(screenRect.adjusted(-2.0, 0.0, 2.0, 0.0));
    p.setPen(Qt::NoPen);
    constexpr int visibleOrder = 12;
    if (!m_whiteLight) {
        for (int order = -visibleOrder; order <= visibleOrder; ++order) {
            const double position = PC::screenPositionForPathDifference(order * lambda, m_in.screenM, separation);
            if (!std::isfinite(position) || std::fabs(position) > physicalHalfRange) continue;
            const double value = intensityAt(position);
            if (value < 0.015) continue;
            QColor mark = particleInk;
            mark.setAlpha(45 + static_cast<int>(std::lround(180.0 * value)));
            p.setBrush(mark);
            p.drawRoundedRect(QRectF(screenRect.left() + 1.0, screenY(position) - 2.4,
                                      screenRect.width() - 2.0, 4.8), 2.0, 2.0);
        }
        for (int order = -visibleOrder; order < visibleOrder; ++order) {
            const double position = PC::screenPositionForPathDifference((order + 0.5) * lambda, m_in.screenM, separation);
            if (!std::isfinite(position) || std::fabs(position) > physicalHalfRange) continue;
            p.setBrush(t.canvasTick);
            p.drawRoundedRect(QRectF(screenRect.left() + 3.0, screenY(position) - 0.8,
                                      screenRect.width() - 6.0, 1.6), 0.8, 0.8);
        }
    }
    p.restore();

    // The animated detector dots accumulate along the screen with probability proportional to I(y).
    p.save();
    p.setClipRect(screenRect);
    for (const ScreenDetection& detection : m_detections) {
        const QPointF point(screenRect.left() + 2.0 + detection.xFraction * std::max(1.0, screenRect.width() - 4.0),
                            screenY(detection.screenYMetres));
        QColor dot = particleInk;
        dot.setAlpha(220);
        p.setPen(QPen(t.canvas, 0.7));
        p.setBrush(dot);
        p.drawEllipse(point, detection.radius, detection.radius);
    }
    p.restore();

    int displayedOrder = std::clamp(m_in.order, -visibleOrder, visibleOrder);
    double predictedPosition = m_in.order == displayedOrder
        ? (m_in.useExactFormula
            ? PC::fringePositionExact(m_in.order, lambda, m_in.screenM, separation)
            : PC::fringePosition(m_in.order, lambda, m_in.screenM, separation))
        : PC::screenPositionForPathDifference(displayedOrder * lambda, m_in.screenM, separation);
    if (!std::isfinite(predictedPosition)) predictedPosition = 0.0;
    const double predictedPixelY = std::clamp(screenY(predictedPosition), screenTop + 2.0, screenBottom - 2.0);
    for (const QPointF& slit : {S1, S2})
        ray(p, slit, QPointF(screenRect.left(), predictedPixelY), t.canvasText, 0.9, -1, Qt::DashLine);
    p.setPen(QPen(t.canvasAmber, 1.2, Qt::DashLine));
    p.drawLine(QPointF(bx + 4.0, predictedPixelY), QPointF(screenRect.left() - 1.0, predictedPixelY));

    if (m_showMeasuredPosition) {
        const double observedY = std::clamp(screenY(m_measuredPositionMm * 1e-3), screenTop + 2.0, screenBottom - 2.0);
        const double sigmaPixels = m_sigmaMeasuredPositionMm * 1e-3 / physicalHalfRange * displayHalfHeight;
        QColor uncertainty = t.sage;
        uncertainty.setAlpha(58);
        const double uncertaintyTop = std::max(screenTop, observedY - sigmaPixels);
        const double uncertaintyBottom = std::min(screenBottom, observedY + sigmaPixels);
        if (uncertaintyBottom > uncertaintyTop)
            p.fillRect(QRectF(screenRect.left() - 3.0, uncertaintyTop,
                              screenRect.width() + 6.0, uncertaintyBottom - uncertaintyTop), uncertainty);
        p.setPen(QPen(t.canvasSage, 1.7));
        p.drawLine(QPointF(screenRect.left() - 4.0, observedY), QPointF(screenRect.right() + 4.0, observedY));
        p.setBrush(t.canvasSage);
        p.drawEllipse(QPointF(screenRect.center().x(), observedY), 3.0, 3.0);
        mathText(p, QPointF(screenRect.left() - 6.0, observedY - 8.0),
                 QString("P · yₘ = %1 mm").arg(QString::number(m_measuredPositionMm, 'f', 3)),
                 t.canvasSage, 8, Qt::AlignRight, true);
    } else {
        p.setPen(QPen(t.canvasAmber, 1.7));
        p.drawLine(QPointF(screenRect.left() - 4.0, predictedPixelY), QPointF(screenRect.right() + 4.0, predictedPixelY));
        p.setBrush(t.canvasAmber);
        p.drawEllipse(QPointF(screenRect.center().x(), predictedPixelY), 3.0, 3.0);
        mathText(p, QPointF(screenRect.left() - 6.0, predictedPixelY - 8.0),
                 QString("m = %1").arg(m_in.order), t.canvasAmber, 8, Qt::AlignRight, true);
    }

    // Animated photon / electron: source -> one slit -> a sampled screen location.
    const auto mixPoint = [](const QPointF& first, const QPointF& second, double amount) {
        amount = std::clamp(amount, 0.0, 1.0);
        return first + (second - first) * amount;
    };
    for (const MovingParticle& particle : m_particles) {
        const QPointF slit = particle.lowerSlit ? S2 : S1;
        const QPointF source(beamStart.x(), cy);
        const QPointF impact(screenRect.left() - 1.0, screenY(particle.screenYMetres));
        QPointF position;
        if (particle.progress < 0.24) {
            const double u = particle.progress / 0.24;
            position = mixPoint(source, slit, u * u * (3.0 - 2.0 * u));
        } else {
            const double u = (particle.progress - 0.24) / 0.76;
            position = mixPoint(slit, impact, u * u * (3.0 - 2.0 * u));
        }
        QColor trail = particleInk;
        trail.setAlpha(94);
        p.setPen(QPen(trail, 2.1, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(position - QPointF(7.0, 0.0), position);
        const double radius = m_particleMode == WaveParticleMode::SinglePhoton ? 11.0 : 10.0;
        const QRectF particleBounds(position.x() - radius * 0.5, position.y() - radius * 0.5, radius, radius);
        QSvgRenderer& renderer = m_particleMode == WaveParticleMode::Electron ? m_electronRenderer : m_photonRenderer;
        if (renderer.isValid()) renderer.render(&p, particleBounds);
        else {
            p.setPen(Qt::NoPen);
            p.setBrush(particleInk);
            p.drawEllipse(position, 3.0, 3.0);
        }
    }

    // Dimension arrows move with the apparatus; both are labeled schematic, while the screen data is physical.
    auto doubleArrow = [&](QPointF start, QPointF end, const QColor& color) {
        const QColor ink = onCanvas(color);
        p.setPen(QPen(ink, 1.0));
        p.drawLine(start, end);
        head(p, start, start - end, ink, 5.0);
        head(p, end, end - start, ink, 5.0);
    };
    doubleArrow(QPointF(bx - 10.0, S1.y()), QPointF(bx - 10.0, S2.y()), t.amber);
    mathText(p, QPointF(bx - 14.0, cy + slitGap * 0.5 + 13.0),
             QString("d = %1 mm").arg(QString::number(m_in.separationMm, 'g', 4)), t.canvasAmber, 8);
    const double distanceY = a.bottom() - 25.0;
    doubleArrow(QPointF(bx + 8.0, distanceY), QPointF(screenRect.left() - 6.0, distanceY), t.text);
    m_screenDistanceHandlePosition = QPointF(screenRect.left() - 6.0, distanceY);
    p.setPen(QPen(t.canvas, 1.0)); p.setBrush(t.canvasAmber);
    p.drawEllipse(m_screenDistanceHandlePosition, 3.5, 3.5);
    mathText(p, QPointF((bx + screenRect.left()) * 0.5, distanceY - 8.0),
             QString("L = %1 m").arg(QString::number(m_in.screenM, 'g', 4)), t.canvasText, 8, Qt::AlignHCenter);

    m_probeCenterY = cy;
    m_probeDisplayHalfHeight = displayHalfHeight;
    m_probePhysicalHalfRangeM = physicalHalfRange;
    m_screenProbeRect = screenRect.adjusted(-7.0, 0.0, 7.0, 0.0);
    const QString beta = QString::number(lambda * m_in.screenM / separation * 1e3, 'g', 4);
    const QString halfRangeMm = QString::number(physicalHalfRange * 1e3, 'g', 3);
    const QString footer = m_showMeasuredPosition
        ? QString("Drag P · β=%1 mm · span ±%2 mm").arg(beta, halfRangeMm)
        : QString("β=%1 mm · screen ±%2 mm · d,L live").arg(beta, halfRangeMm);
    boundedText(p, QRectF(a.left() + 6.0, a.bottom() - 14.0, a.width() - 12.0, 14.0),
                QPointF(a.center().x(), a.bottom() - 7.0), footer, t.muted, 8, Qt::AlignHCenter);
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

QImage michelsonFringeFieldImage(const std::vector<double>& circularIntensity, int resolution,
                                 int logicalSize, qreal pixelRatio, const QColor& background,
                                 const QColor& fringeColor) {
    const int rasterSize = std::max(1, qRound(logicalSize * pixelRatio));
    QImage field(rasterSize, rasterSize, QImage::Format_ARGB32_Premultiplied);
    field.setDevicePixelRatio(pixelRatio);
    field.fill(Qt::transparent);
    if (resolution <= 0 || circularIntensity.size() != static_cast<std::size_t>(resolution * resolution))
        return field;

    for (int y = 0; y < rasterSize; ++y) {
        for (int x = 0; x < rasterSize; ++x) {
            const double nx = (x + 0.5 - rasterSize / 2.0) / (rasterSize / 2.0);
            const double ny = (y + 0.5 - rasterSize / 2.0) / (rasterSize / 2.0);
            if (nx * nx + ny * ny > 1.0) continue;
            const int sx = std::clamp(static_cast<int>((x + 0.5) * resolution / rasterSize), 0, resolution - 1);
            const int sy = std::clamp(static_cast<int>((y + 0.5) * resolution / rasterSize), 0, resolution - 1);
            const double intensity = circularIntensity[static_cast<std::size_t>(sy * resolution + sx)];
            if (intensity >= 0.0)
                field.setPixelColor(x, y, mix(background, fringeColor, std::clamp(intensity, 0.0, 1.0)));
        }
    }
    return field;
}
} // namespace

NewtonRingPatternWidget::NewtonRingPatternWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(180, 190);
    setAccessibleName("Newton's rings dark-fringe pattern");
    setAccessibleDescription("Concentric dark-ring guides are plotted from the same radii used by the Newton's Rings calculation.");
}

void NewtonRingPatternWidget::setSamples(const std::vector<NewtonRingSample>& samples, bool transmitted) {
    m_samples = samples;
    m_transmitted = transmitted;
    const double outerRadiusMm = m_samples.empty() ? 0.0 : m_samples.back().radiusMm;
    const QString mode = m_transmitted ? QStringLiteral("transmitted") : QStringLiteral("reflected");
    setAccessibleDescription(QStringLiteral("Newton's Rings %1 dark-fringe pattern with %2 computed ring samples; outer radius %3 mm.")
                                 .arg(mode)
                                 .arg(m_samples.size())
                                 .arg(outerRadiusMm, 0, 'f', 4));
    update();
}

void NewtonRingPatternWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    const Theme& theme = th();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), theme.canvas);

    constexpr qreal headerHeight = 22.0;
    constexpr qreal footerHeight = 18.0;
    const qreal availableWidth = std::max<qreal>(0.0, width() - 24.0);
    const qreal availableHeight = std::max<qreal>(0.0, height() - headerHeight - footerHeight - 8.0);
    const qreal diameter = std::min({availableWidth, availableHeight, 220.0});
    if (diameter <= 0.0) return;
    const QRectF field((width() - diameter) / 2.0,
                       headerHeight + std::max<qreal>(0.0, (availableHeight - diameter) / 2.0),
                       diameter, diameter);

    const QColor fieldColor = m_transmitted ? theme.surface : theme.canvas;
    const QColor fringeColor = m_transmitted ? theme.canvasBlue : theme.canvasLime;
    painter.setPen(QPen(theme.border, 1.0));
    painter.setBrush(fieldColor);
    painter.drawEllipse(field);

    double outerRadiusMm = 0.0;
    for (const NewtonRingSample& sample : m_samples)
        if (std::isfinite(sample.radiusMm) && sample.radiusMm > outerRadiusMm)
            outerRadiusMm = sample.radiusMm;
    const qreal maxPixelRadius = field.width() * 0.43;
    if (outerRadiusMm > 0.0) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(fringeColor, 1.5));
        for (const NewtonRingSample& sample : m_samples) {
            if (!std::isfinite(sample.radiusMm) || sample.radiusMm <= 0.0) continue;
            const qreal radius = maxPixelRadius * sample.radiusMm / outerRadiusMm;
            painter.drawEllipse(field.center(), radius, radius);
        }
    } else if (!m_samples.empty()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(fringeColor);
        painter.drawEllipse(field.center(), 3.0, 3.0);
    }

    const QString mode = m_transmitted ? QStringLiteral("TRANSMITTED") : QStringLiteral("REFLECTED");
    text(painter, QPointF(width() / 2.0, 14.0), QStringLiteral("NEWTON DARK RINGS · ") + mode,
         theme.amber, 9, Qt::AlignHCenter, true);
    text(painter, QPointF(width() / 2.0, height() - 5.0),
         QStringLiteral("Computed radii · Dₘ = 2rₘ"), theme.canvasText, 8, Qt::AlignHCenter);
}

std::vector<NewtonRingSample> NewtonCanvas::ringSamples(int sampleCount) const {
    return WE::newtonRingPattern(m_in, sampleCount);
}

NewtonCanvas::NewtonCanvas(QWidget* parent) : GridCanvas(parent) {
    setBackgroundGrid(true);
    setMinimumSize(220, 260);
    setMouseTracking(true);
    setAccessibleName("Newton's rings movable lens gap");
    setAccessibleDescription("Drag the amber lens apex vertically to change the central gap t₀; upward increases the gap.");
    setToolTip("Drag the amber lens apex vertically to change the central gap t₀.");
    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(1400);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_animationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

bool NewtonCanvas::simulationRunning() const {
    return m_animation && m_animation->state() == QAbstractAnimation::Running;
}

void NewtonCanvas::startSimulation() {
    m_hasStarted = true;
    if (m_animation && m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void NewtonCanvas::stopSimulation() {
    if (m_animation) m_animation->stop();
    update();
}

void NewtonCanvas::resetSimulation() {
    stopSimulation();
    m_hasStarted = false;
    m_animationPhase = 0.0;
    update();
}

void NewtonCanvas::setInput(const NewtonInput& in) {
    m_in = in;
    update();
}

bool NewtonCanvas::isNearGapHandle(const QPointF& point) const {
    const QPointF apex = lensApexPosition();
    return QRectF(apex.x() - 16.0, apex.y() - 16.0, 32.0, 32.0).contains(point);
}

void NewtonCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && isNearGapHandle(event->position())) {
        m_draggingGap = true;
        m_gapDragStartY = event->position().y();
        m_gapDragStartNm = std::clamp(std::isfinite(m_in.centralGapNm) ? m_in.centralGapNm : 0.0, 0.0, 2000.0);
        grabMouse();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void NewtonCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingGap) {
        constexpr double nanometresPerPixel = 100.0; // matches the 0.01 px/nm schematic lift
        const double gapNm = std::clamp(m_gapDragStartNm + (m_gapDragStartY - event->position().y()) * nanometresPerPixel,
                                        0.0, 2000.0);
        emit centralGapChanged(gapNm);
        event->accept();
        return;
    }
    setCursor(isNearGapHandle(event->position()) ? Qt::OpenHandCursor : Qt::ArrowCursor);
    GridCanvas::mouseMoveEvent(event);
}

void NewtonCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingGap) {
        m_draggingGap = false;
        releaseMouse();
        setCursor(isNearGapHandle(event->position()) ? Qt::OpenHandCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

QPointF NewtonCanvas::lensApexPosition() const {
    return QPointF(width() / 2.0, height() * 0.40 - newtonGapOffsetPx(m_in.centralGapNm));
}

double NewtonCanvas::lensSagittaPx() const {
    const double radiusM = std::isfinite(m_in.radiusM) && m_in.radiusM > 0.0 ? m_in.radiusM : 1.0;
    const double centerThicknessPx = std::max(0.0, height() * 0.40 - 52.0);
    const double maxSagittaPx = std::max(0.0, std::min(42.0, centerThicknessPx * 0.8));
    // Match the experiment's t(r) = t₀ + r²/(2R) relation: for a fixed schematic aperture,
    // sagitta is proportional to 1/R. Keep the 1 m default at its original 22 px curvature.
    return std::clamp(22.0 / radiusM, 0.0, maxSagittaPx);
}

void NewtonCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    // The ring field itself lives in the lower NewtonRingsPanelWidget panel; this diagram
    // draws only the lens, the plate, and the film gap between them. Keep the display-side
    // values inside the same safe bounds used by the calculation.
    const double index = std::isfinite(m_in.n) && m_in.n > 0.0 ? m_in.n : 1.0;
    const double radiusM = std::isfinite(m_in.radiusM) && m_in.radiusM > 0.0 ? m_in.radiusM : 1.0;
    const double gapNm = std::isfinite(m_in.centralGapNm) ? std::max(0.0, m_in.centralGapNm) : 0.0;
    text(p, QPointF(14, a.top() + 18), QString(" ") + num(radiusM, 4) + " m", t.amber, 10);

    const double cx = a.center().x(), hw = a.width() / 2 - 34;
    const QRectF plate(a.left() + 30, a.top() + a.height() * 0.40, a.width() - 60, 14);
    const QPointF apex = lensApexPosition();
    const double gapPx = plate.top() - apex.y();
    const double sag = lensSagittaPx();                                     // shallower for larger R, steeper for smaller R
    const double y0 = a.top() + 52 - gapPx;
    const double yb = apex.y() - sag;
    QPainterPath lens;
    lens.moveTo(cx - hw, y0); lens.lineTo(cx + hw, y0); lens.lineTo(cx + hw, yb);
    lens.quadTo(cx, apex.y() + sag, cx - hw, yb);
    lens.closeSubpath();
    QColor glass = t.blue; glass.setAlpha(40);
    p.setPen(QPen(t.sage, 1.5)); p.setBrush(glass); p.drawPath(lens);
    // The amber contact point is both the physical t₀ reference and the direct-manipulation handle.
    p.setPen(QPen(t.canvas, 1.0)); p.setBrush(t.canvasAmber); p.drawEllipse(apex, 4.0, 4.0);
    // The flat glass plate under the lens, drawn as a filled slab: the air film between the
    // curved face and this plate is the t0/t(r) gap drawn below, so the plate itself must
    // read as the solid underneath it (it was previously stroked in the canvas colour).
    QColor plateGlass = t.blue; plateGlass.setAlpha(85);
    p.setPen(QPen(t.sage, 1.5)); p.setBrush(plateGlass); p.drawRect(plate);
    text(p, QPointF(cx - hw + 18, y0 + 22), "Glass lens", t.muted, 10);
    text(p, QPointF(plate.left() + 10, plate.center().y()), "Flat glass plate", t.muted, 10);
    text(p, QPointF(cx - hw + 18, plate.top() - 6), QString(" ") + num(index, 4), t.muted, 10);
    p.setPen(QPen(t.amber, 1.2, Qt::DashLine));
    p.drawLine(QPointF(cx, apex.y()), QPointF(cx, plate.top()));
    text(p, QPointF(cx, plate.bottom() + 16), QString("t₀ = ") + num(gapNm, 0) + " nm", t.muted, 10, Qt::AlignHCenter);
    const double gx = cx + hw * 0.5;
    const double gap = gapPx + sag * std::pow((gx - cx) / hw, 2);          // t(r): central gap plus curved-face sag
    p.setPen(QPen(t.text, 2)); p.drawLine(QPointF(gx, plate.top() - gap), QPointF(gx, plate.top()));
    text(p, QPointF(gx + 6, plate.top() - gap / 2), "t(r)", t.muted, 10);

    // The observing ray at near-normal incidence, offset from the centre so the t0 gauge and the
    // apex handle stay readable. The pulse rides the bent path only while the simulation runs;
    // the static diagram keeps the plain rays, like every other bench in this file.
    const double impactX = cx - hw * 0.30;
    const QPointF impact(impactX, plate.top());
    const QPointF rayStart(impactX - 52.0, a.top() + 24.0);
    const QPointF rayEnd(impactX + 52.0, a.top() + 24.0);
    ray(p, rayStart, impact, t.amber, 1.6, -1.0);
    ray(p, impact, rayEnd, t.amber, 1.6, -1.0);
    if (m_hasStarted)
        drawBentLightPulse(p, m_animationPhase, rayStart, impact, rayEnd, t.amber);
}

MichelsonFringePatternWidget::MichelsonFringePatternWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(minimumSizeHint());
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAccessibleName("Circular Michelson fringe pattern");
    setToolTip("Circular Michelson fringes · bright and dark rings show constructive and destructive interference.");
    updateAccessibleDescription();
    m_glintAnimation = new QVariantAnimation(this);
    m_glintAnimation->setStartValue(0.0);
    m_glintAnimation->setEndValue(1.0);
    m_glintAnimation->setDuration(4200);
    m_glintAnimation->setLoopCount(-1);
    m_glintAnimation->setEasingCurve(QEasingCurve::Linear);
    connect(m_glintAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_glintPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, [this] {
        updateAccessibleDescription();
        update();
    });
}

bool MichelsonFringePatternWidget::glintAnimationRunning() const {
    return m_glintAnimation && m_glintAnimation->state() == QAbstractAnimation::Running;
}

void MichelsonFringePatternWidget::setGlintAnimationEnabled(bool enabled) {
    m_glintAnimationEnabled = enabled;
    if (!m_glintAnimation) return;
    if (!enabled) {
        m_glintAnimation->stop();
        m_glintPhase = 0.0;
        update();
    } else if (isVisible()) {
        if (m_glintAnimation->state() == QAbstractAnimation::Paused) m_glintAnimation->resume();
        else if (m_glintAnimation->state() == QAbstractAnimation::Stopped) m_glintAnimation->start();
    }
}

void MichelsonFringePatternWidget::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    if (!m_glintAnimation || !m_glintAnimationEnabled) return;
    if (m_glintAnimation->state() == QAbstractAnimation::Paused) m_glintAnimation->resume();
    else if (m_glintAnimation->state() == QAbstractAnimation::Stopped) m_glintAnimation->start();
}

void MichelsonFringePatternWidget::hideEvent(QHideEvent* event) {
    if (m_glintAnimation && m_glintAnimation->state() == QAbstractAnimation::Running)
        m_glintAnimation->pause();
    QWidget::hideEvent(event);
}

void MichelsonFringePatternWidget::setDisplayData(const MichelsonDisplayData& displayData) {
    m_wavelengthNm = std::isfinite(displayData.wavelengthNm) && displayData.wavelengthNm > 0.0
        ? displayData.wavelengthNm : 632.8;
    m_pathDifferenceNm = std::isfinite(displayData.pathDifferenceNm) ? displayData.pathDifferenceNm : 0.0;
    m_normalizedIntensity = std::clamp(std::isfinite(displayData.normalizedIntensity)
        ? displayData.normalizedIntensity : 0.5, 0.0, 1.0);
    m_lowCoherence = displayData.lowCoherence;
    const int resolution = std::clamp(displayData.fieldResolution, 0, 512);
    const std::size_t expectedSamples = static_cast<std::size_t>(resolution) * resolution;
    if (resolution > 0 && displayData.circularIntensity.size() == expectedSamples) {
        m_fieldResolution = resolution;
        m_circularIntensity = displayData.circularIntensity;
    } else {
        m_fieldResolution = 0;
        m_circularIntensity.clear();
    }
    updateAccessibleDescription();
    update();
}

QRectF MichelsonFringePatternWidget::fringeFieldRect() const {
    constexpr qreal kHeaderHeight = 24.0;
    constexpr qreal kFooterHeight = 23.0;
    constexpr qreal kContentGap = 8.0;
    const qreal availableWidth = std::max<qreal>(0.0, width() - 24.0);
    const qreal availableHeight = std::max<qreal>(0.0, height() - kHeaderHeight - kFooterHeight - kContentGap);
    const qreal diameter = std::min({availableWidth, availableHeight, 280.0});
    const qreal left = (width() - diameter) / 2.0;
    const qreal top = kHeaderHeight + std::max<qreal>(0.0, (availableHeight - diameter) / 2.0);
    return QRectF(left, top, diameter, diameter);
}

void MichelsonFringePatternWidget::updateAccessibleDescription() {
    const QString source = m_lowCoherence
        ? QStringLiteral("Circular Michelson fringe pattern. Low coherence leaves the field unresolved; the simulator's predicted fringe maxima are not visible. Wavelength λ = %1 nm; path difference Δ = %2 nm; normalized intensity I/Imax = %3.")
        : QStringLiteral("Circular Michelson fringe pattern. Bright rings mark constructive maxima and dark rings mark minima. Wavelength λ = %1 nm; path difference Δ = %2 nm; normalized intensity I/Imax = %3.");
    const QString description = LanguageManager::instance().text(source)
        .arg(m_wavelengthNm, 0, 'f', 1)
        .arg(m_pathDifferenceNm, 0, 'f', 1)
        .arg(m_normalizedIntensity, 0, 'f', 3);
    setAccessibleDescription(description);
}

void MichelsonFringePatternWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    const Theme& theme = th();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), theme.canvas);

    const QRectF fieldRect = fringeFieldRect();
    if (fieldRect.width() <= 0.0 || fieldRect.height() <= 0.0) return;

    const qreal pixelRatio = std::max<qreal>(1.0, devicePixelRatioF());
    const int imageSize = qRound(fieldRect.width());
    const QImage field = michelsonFringeFieldImage(m_circularIntensity, m_fieldResolution, imageSize,
                                                    pixelRatio, theme.canvas, spectralFill(m_wavelengthNm));
    painter.drawImage(fieldRect, field);
    // A restrained specular glint travels around the fringe field while the widget is on screen,
    // the same surface-light cue the Newton's-rings panel uses. It is composited over the sampled
    // field and never changes the calculated intensity, path difference, or readout.
    if (glintAnimationRunning()) {
        const double orbit = fieldRect.width() * 0.30;
        const double angle = m_glintPhase * 2.0 * std::numbers::pi;
        const QPointF glintCenter = fieldRect.center() + QPointF(std::cos(angle), std::sin(angle)) * orbit;
        const double glowRadius = std::clamp(fieldRect.width() * 0.13, 12.0, 24.0);
        const int glintAlpha = qRound(70.0 + 34.0 * (0.5 + 0.5 * std::sin(angle)));
        QRadialGradient glint(glintCenter, glowRadius);
        glint.setColorAt(0.0, QColor(255, 255, 255, glintAlpha));
        glint.setColorAt(0.28, QColor(255, 255, 255, glintAlpha / 2));
        glint.setColorAt(1.0, QColor(255, 255, 255, 0));
        QPainterPath fringeClip;
        fringeClip.addEllipse(fieldRect);
        painter.save();
        painter.setClipPath(fringeClip, Qt::IntersectClip);
        painter.setCompositionMode(QPainter::CompositionMode_Screen);
        painter.setPen(Qt::NoPen);
        painter.setBrush(glint);
        painter.drawEllipse(glintCenter, glowRadius, glowRadius);
        painter.restore();
    }
    painter.setPen(QPen(theme.border, 1.2));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(fieldRect);

    text(painter, QPointF(width() / 2.0, 13.0), QStringLiteral("CIRCULAR FRINGES"),
         theme.amber, 9, Qt::AlignHCenter, true);
    const QString readout = QStringLiteral("λ = %1 nm · Δ = %2 nm")
        .arg(m_wavelengthNm, 0, 'f', 1)
        .arg(m_pathDifferenceNm, 0, 'f', 1);
    mathText(painter, QPointF(width() / 2.0, height() - 18.0), readout, theme.text, 8, Qt::AlignHCenter);
    const QString caption = m_lowCoherence
        ? QStringLiteral("Low coherence · fringes unresolved")
        : QStringLiteral("Bright = constructive · dark = destructive");
    text(painter, QPointF(width() / 2.0, height() - 6.0), caption,
         m_lowCoherence ? theme.muted : theme.limeText, 8, Qt::AlignHCenter, true);
}

NewtonRingsPanelWidget::NewtonRingsPanelWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(minimumSizeHint());
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAccessibleName("Newton's rings pattern");
    setToolTip("Concentric Newton's rings · the amber ellipse marks the selected dark ring.");
    updateAccessibleDescription();
    m_glintAnimation = new QVariantAnimation(this);
    m_glintAnimation->setStartValue(0.0);
    m_glintAnimation->setEndValue(1.0);
    m_glintAnimation->setDuration(4200);
    m_glintAnimation->setLoopCount(-1);
    m_glintAnimation->setEasingCurve(QEasingCurve::Linear);
    connect(m_glintAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_glintPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, [this] {
        updateAccessibleDescription();
        update();
    });
}

void NewtonRingsPanelWidget::setInput(const NewtonInput& input, bool whiteLight) {
    m_in = input;
    m_whiteLight = whiteLight;
    updateAccessibleDescription();
    update();
}

bool NewtonRingsPanelWidget::glintAnimationRunning() const {
    return m_glintAnimation && m_glintAnimation->state() == QAbstractAnimation::Running;
}

void NewtonRingsPanelWidget::setGlintAnimationEnabled(bool enabled) {
    m_glintAnimationEnabled = enabled;
    if (!m_glintAnimation) return;
    if (!enabled) {
        m_glintAnimation->stop();
        m_glintPhase = 0.0;
        update();
    } else if (isVisible()) {
        if (m_glintAnimation->state() == QAbstractAnimation::Paused) m_glintAnimation->resume();
        else if (m_glintAnimation->state() == QAbstractAnimation::Stopped) m_glintAnimation->start();
    }
}

void NewtonRingsPanelWidget::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    if (!m_glintAnimation || !m_glintAnimationEnabled) return;
    if (m_glintAnimation->state() == QAbstractAnimation::Paused) m_glintAnimation->resume();
    else if (m_glintAnimation->state() == QAbstractAnimation::Stopped) m_glintAnimation->start();
}

void NewtonRingsPanelWidget::hideEvent(QHideEvent* event) {
    if (m_glintAnimation && m_glintAnimation->state() == QAbstractAnimation::Running)
        m_glintAnimation->pause();
    QWidget::hideEvent(event);
}

QRectF NewtonRingsPanelWidget::ringFieldRect() const {
    constexpr qreal kHeaderHeight = 96.0;
    constexpr qreal kFooterHeight = 36.0;
    constexpr qreal kContentGap = 8.0;
    const qreal availableWidth = std::max<qreal>(0.0, width() - 24.0);
    const qreal availableHeight = std::max<qreal>(0.0, height() - kHeaderHeight - kFooterHeight - kContentGap);
    const qreal diameter = std::min({availableWidth, availableHeight, 280.0});
    const qreal left = (width() - diameter) / 2.0;
    const qreal top = kHeaderHeight + std::max<qreal>(0.0, (availableHeight - diameter) / 2.0);
    return QRectF(left, top, diameter, diameter);
}

void NewtonRingsPanelWidget::updateAccessibleDescription() {
    const QString mode = m_whiteLight ? QStringLiteral("WHITE LIGHT · SPECTRUM")
                                      : (m_in.transmitted ? QStringLiteral("TRANSMITTED FIELD")
                                                        : QStringLiteral("REFLECTED FIELD"));
    const int order = static_cast<int>(std::lround(
        std::isfinite(m_in.order) ? std::clamp(m_in.order, 0.0, 1.0e9) : 0.0));
    const QString description = LanguageManager::instance().text(QStringLiteral("Newton's rings pattern · %1 · selected order m = %2"))
        .arg(LanguageManager::instance().text(mode))
        .arg(order);
    setAccessibleDescription(description);
}

void NewtonRingsPanelWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    const Theme& t = th();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), t.canvas);

    // Same sanitized display-side values the lens diagram uses. The phase order starts at
    // 2nt0/lambda; the curved gap adds r^2*n/(lambda*R) to it, so the
    // ring radii below are the shared order radii behind the selected-ring readout, the
    // radius-squared chart, and the report.
    const double safeOrder = std::isfinite(m_in.order) ? std::clamp(m_in.order, 0.0, 1.0e9) : 0.0;
    const int m = static_cast<int>(std::lround(safeOrder));
    const bool transmitted = m_in.transmitted;
    const double order = transmitted ? m + 0.5 : double(m);                  // transmitted dark rings sit at half orders
    const double lambdaNm = std::isfinite(m_in.lambdaNm) && m_in.lambdaNm > 0.0 ? m_in.lambdaNm : 600.0;
    const double index = std::isfinite(m_in.n) && m_in.n > 0.0 ? m_in.n : 1.0;
    const double radiusM = std::isfinite(m_in.radiusM) && m_in.radiusM > 0.0 ? m_in.radiusM : 1.0;
    const double gapNm = std::isfinite(m_in.centralGapNm) ? std::max(0.0, m_in.centralGapNm) : 0.0;
    NewtonInput displayInput = m_in;
    displayInput.lambdaNm = lambdaNm;
    displayInput.n = index;
    displayInput.radiusM = radiusM;
    displayInput.centralGapNm = gapNm;
    const double lam = lambdaNm * 1e-9, t0 = gapNm * 1e-9;
    const double centerOrder = 2.0 * index * t0 / lam;
    double selectedRadiusMm = 0.0;
    const bool selectedRingExists = WE::newtonRingRadiusMm(displayInput, order, selectedRadiusMm);
    const double r = selectedRingExists ? selectedRadiusMm * 1e-3 : 0.0;
    const double baseRadiusMm = std::sqrt(radiusM * lambdaNm * 1e-3 / index);

    // Clear concentric vector rings on the shared order radii: the local phase order grows as
    // q(rho) = 2nt0/lambda + (rho/rs)^2, so the bright maxima sit at integer (transmitted) or
    // half-integer (reflected) q and every ring is stroked at exactly rho = rs*sqrt(q - q0) --
    // the same radii behind the selected-ring ellipse below, the radius-squared chart, and the
    // report -- instead of a blurred intensity bitmap.
    const QRectF fringeBounds = ringFieldRect();
    if (fringeBounds.width() <= 0.0 || fringeBounds.height() <= 0.0) return;
    const int size = static_cast<int>(std::lround(fringeBounds.width()));
    const QPointF c = fringeBounds.center();
    const double rs = 0.82 * (size / 2.0) / std::sqrt(std::max(1.0, order));
    const double selectedRho = selectedRingExists && baseRadiusMm > 0.0 && std::isfinite(baseRadiusMm)
        ? rs * selectedRadiusMm / baseRadiusMm : 0.0;
    const double maxLocalOrder = centerOrder + (size / 2.0) * (size / 2.0) / (rs * rs);
    p.save();
    {
        QPainterPath fringeClip;
        fringeClip.addEllipse(fringeBounds);
        p.setClipPath(fringeClip, Qt::IntersectClip);
    }
    // Field background: the centre extreme (dark at contact in reflection, bright in
    // transmission), so the strokes below draw only the opposite ring family.
    p.setPen(Qt::NoPen);
    p.setBrush(transmitted ? spectralInk(lambdaNm) : t.canvas);
    p.drawEllipse(fringeBounds);
    const auto ringWidth = [rs](double rho) {
        return rho > 1.0 ? std::clamp(rs * rs / (2.0 * rho) * 0.62, 1.2, 7.0) : 7.0;
    };
    const double orderSpan = (size / 2.0) * (size / 2.0) / (rs * rs);
    const auto orderWindow = [m](double firstPhase, double lastPhase, double phaseOffset) {
        constexpr int maxOrder = 1'000'000'000;
        if (!std::isfinite(firstPhase) || !std::isfinite(lastPhase) || lastPhase < firstPhase)
            return std::pair<int, int>{0, 0};
        int first = static_cast<int>(std::clamp(std::ceil(firstPhase - phaseOffset), 0.0, double(maxOrder)));
        int last = static_cast<int>(std::clamp(std::floor(lastPhase - phaseOffset), 0.0, double(maxOrder)));
        if (last < first) return std::pair<int, int>{0, 0};
        if (last - first + 1 > 1024) {
            first = std::clamp(m - 64, first, last - 1023);
        }
        return std::pair<int, int>{first, last - first + 1};
    };
    const auto sampleRadiusPx = [rs, baseRadiusMm](const NewtonRingSample& sample) {
        if (!(baseRadiusMm > 0.0) || !std::isfinite(baseRadiusMm) ||
            !std::isfinite(sample.radiusMm) || sample.radiusMm < 0.0)
            return -1.0;
        return rs * sample.radiusMm / baseRadiusMm;
    };

    if (m_whiteLight) {
        static constexpr double whiteBands[] = {415.0, 455.0, 500.0, 545.0, 585.0, 625.0, 665.0};
        const double whiteCenterOrder = 2.0 * index * t0 / (kNewtonWhiteReferenceNm * 1e-9);
        for (double bandNm : whiteBands) {
            const double bandScale = kNewtonWhiteReferenceNm / bandNm;
            const double bandCenter = whiteCenterOrder * bandScale;
            const double bandMax = bandCenter + orderSpan * bandScale;
            const QColor bandInk = spectralInk(bandNm);
            NewtonInput bandInput = displayInput;
            bandInput.lambdaNm = bandNm;
            bandInput.transmitted = !transmitted; // the visible fringe strokes are the complementary extrema
            const double phaseOffset = bandInput.transmitted ? 0.5 : 0.0;
            const auto [firstOrder, sampleCount] = orderWindow(bandCenter, bandMax, phaseOffset);
            const std::vector<NewtonRingSample> bandSamples =
                WE::newtonRingPattern(bandInput, firstOrder, sampleCount);
            double lastRho = -1.0;
            for (const NewtonRingSample& sample : bandSamples) {
                const double rho = sampleRadiusPx(sample);
                if (rho < 1.0 || rho - lastRho < 0.7) continue;
                lastRho = rho;
                // Higher orders wash out as the finite bandpasses stop overlapping.
                const double fade = std::exp(-0.30 * std::max(0.0, sample.phaseOrder - bandCenter));
                QColor ringInk = transmitted ? t.canvas : bandInk;
                ringInk.setAlpha(qRound(255.0 * std::clamp(fade, 0.0, 1.0)));
                p.setPen(QPen(ringInk, ringWidth(rho)));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(c, rho, rho);
            }
        }
    } else {
        NewtonInput brightInput = displayInput;
        // The field strokes are the half-order family: bright maxima in reflection and dark minima in transmission.
        brightInput.transmitted = true;
        const double phaseOffset = brightInput.transmitted ? 0.5 : 0.0;
        const auto [firstOrder, sampleCount] = orderWindow(centerOrder, maxLocalOrder, phaseOffset);
        const std::vector<NewtonRingSample> brightSamples =
            WE::newtonRingPattern(brightInput, firstOrder, sampleCount);
        double lastRho = -1.0;
        for (const NewtonRingSample& sample : brightSamples) {
            const double rho = sampleRadiusPx(sample);
            if (rho < 1.0 || rho - lastRho < 0.7) continue;
            lastRho = rho;
            // Reflected: bright rings on the dark field. Transmitted: dark rings on the bright field.
            p.setPen(QPen(transmitted ? t.canvas : spectralInk(lambdaNm), ringWidth(rho)));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(c, rho, rho);
        }
    }
    p.restore();
    // A restrained specular glint travels around one visible fringe while the canvas is on screen.
    // It is a surface-light cue only: it is composited over the display image and never changes the
    // calculated radial intensity, selected-ring radius, report, or chart.
    if (glintAnimationRunning()) {
        const double orbit = std::clamp(selectedRho, size * 0.14, size * 0.42);
        const double angle = m_glintPhase * 2.0 * std::numbers::pi;
        const QPointF glintCenter = c + QPointF(std::cos(angle), std::sin(angle)) * orbit;
        const double glowRadius = std::clamp(size * 0.13, 12.0, 24.0);
        const int glintAlpha = qRound(70.0 + 34.0 * (0.5 + 0.5 * std::sin(angle)));
        QRadialGradient glint(glintCenter, glowRadius);
        glint.setColorAt(0.0, QColor(255, 255, 255, glintAlpha));
        glint.setColorAt(0.28, QColor(255, 255, 255, glintAlpha / 2));
        glint.setColorAt(1.0, QColor(255, 255, 255, 0));
        QPainterPath fringeClip;
        fringeClip.addEllipse(fringeBounds);
        p.save();
        p.setClipPath(fringeClip, Qt::IntersectClip);
        p.setCompositionMode(QPainter::CompositionMode_Screen);
        p.setPen(Qt::NoPen);
        p.setBrush(glint);
        p.drawEllipse(glintCenter, glowRadius, glowRadius);
        p.restore();
    }
    p.setPen(QPen(t.amber, 1.2)); p.setBrush(Qt::NoBrush);
    if (selectedRingExists) p.drawEllipse(c, selectedRho, selectedRho);
    p.setPen(QPen(t.border, 1.2));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(fringeBounds);

    text(p, QPointF(14, 18), m_whiteLight ? "WHITE LIGHT · SPECTRUM" : (transmitted ? "TRANSMITTED FIELD" : "REFLECTED FIELD"), t.amber, 10);
    const QString sub = m < 10 ? QString(QChar(0x2080 + m)) : QString("(m)");
    if (gapNm == 0.0)
        text(p, QPointF(14, 38), transmitted ? "Bright center · first dark at m = ½" : "Dark center: m = 0", t.muted, 10);
    else
        text(p, QPointF(14, 38), QString("q₀ = ") + num(centerOrder, 3), t.muted, 10);
    text(p, QPointF(14, 54), QString("m = ") + QString::number(m), t.muted, 10);
    if (selectedRingExists) {
        text(p, QPointF(14, 70), QString("r") + sub + QString(" ") + num(r * 1e3, 4) + " mm", t.muted, 10);
        text(p, QPointF(14, 86), QString("D") + sub + QString(" ") + num(2 * r * 1e3, 4) + " mm", t.muted, 10);
    } else {
        text(p, QPointF(14, 70), QString("r") + sub + "² < 0", t.muted, 10);
    }
    text(p, QPointF(14, height() - 30), "Radius ≠ diameter.", t.muted, 10);
    text(p, QPointF(14, height() - 14), transmitted ? "Dark rings: 2nt(r) = (m + ½)λ." : "Dark rings: 2nt(r) = mλ.", t.muted, 10);
}

MichelsonCanvas::MichelsonCanvas(QWidget* parent) : GridCanvas(parent) {
    setInteractiveItemMoveFeedbackEnabled(true);
    setMinimumSize(300, 280);
    setMouseTracking(true);
    setAccessibleName("Michelson interferometer optical bench");
    setAccessibleDescription("In the laser-wavelength view drag movable M1 vertically; in the legacy views drag M2 horizontally.");
    setToolTip("Drag the amber movable mirror. M1 displacement d is active in Laser wavelength mode.");
    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(1600);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_animationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

bool MichelsonCanvas::simulationRunning() const {
    return m_animation && m_animation->state() == QAbstractAnimation::Running;
}

void MichelsonCanvas::startSimulation() {
    m_hasStarted = true;
    if (m_animation && m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void MichelsonCanvas::stopSimulation() {
    if (m_animation) m_animation->stop();
    update();
}

void MichelsonCanvas::resetSimulation() {
    stopSimulation();
    m_hasStarted = false;
    m_animationPhase = 0.0;
    update();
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

double MichelsonCanvas::bsY() const { return height() * kMichelsonBenchVerticalFraction; }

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
    const QPointF splitter(a.left() + a.width() * 0.40,
                           a.top() + a.height() * kMichelsonBenchVerticalFraction);
    const double m1HomeY = splitter.y() - 70.0;
    const double m1Y = m_display.wavelengthMode ? m1HomeY - dUm * kMichelsonPixelsPerUm : m1HomeY;
    const double m2HomeX = a.right() - 70.0;
    const double m2X = m_display.wavelengthMode ? m2HomeX : m2HomeX + dUm * kMichelsonPixelsPerUm;
    const QPointF m1(splitter.x(), m1Y);
    const QPointF m2(m2X, splitter.y());
    // Laser-source box on the splitter axis, matching the Double-Slit and Single-Slit benches.
    const QRectF laser(a.left() + 8.0, splitter.y() - 13.0, 44.0, 26.0);
    const QPointF nozzle(laser.right() + 3.0, splitter.y());
    const QPointF detector(splitter.x(), a.bottom() - 76.0);
    const double dDisplay = std::clamp(dUm, -kMaxInteractiveTravelUm, kMaxInteractiveTravelUm);
    // One laser, one colour: both arms carry the same wavelength, so both are drawn in it. The returning half of
    // an arm is drawn lighter, which is what distinguishes the two directions rather than a second hue.
    const QColor beam = spectralInk(m_display.wavelengthNm);
    const QColor returnBeam = mix(theme.canvas, beam, 0.55);

    platedText(p, QPointF(a.left() + 12, a.top() + 16),
         m_display.wavelengthMode ? "MICHELSON · LASER WAVELENGTH" : "MICHELSON · INTERFEROMETER",
         theme.amber, 10, Qt::AlignLeft, true);

    // Glowing nozzle and rounded source box; the beam leaves the box's right face.
    QColor haloCenter = beam;
    haloCenter.setAlpha(108);
    QColor haloEdge = beam;
    haloEdge.setAlpha(0);
    QRadialGradient laserGlow(nozzle, 24.0);
    laserGlow.setColorAt(0.0, haloCenter);
    laserGlow.setColorAt(1.0, haloEdge);
    p.setPen(Qt::NoPen);
    p.setBrush(laserGlow);
    p.drawEllipse(nozzle, 24.0, 18.0);
    p.setPen(QPen(theme.border, 1.0));
    p.setBrush(theme.card);
    p.drawRoundedRect(laser, 4.0, 4.0);
    p.setPen(QPen(onCanvas(theme.text), 1.0));
    p.setBrush(beam);
    p.drawEllipse(QPointF(laser.right() - 2.0, splitter.y()), 3.1, 3.1);
    text(p, laser.center() + QPointF(0.0, 1.0), QStringLiteral("LASER"), theme.text, 7, Qt::AlignHCenter, true);

    // Two perpendicular arms recombine at the beam splitter; all optical labels occupy fixed callout zones.
    ray(p, QPointF(laser.right() + 5.0, splitter.y()), QPointF(splitter.x() - 14, splitter.y()), beam, 1.8);
    ray(p, QPointF(splitter.x() - 4, splitter.y() - 14), QPointF(m1.x() - 4, m1.y() + 4), beam, 1.6);
    ray(p, QPointF(m1.x() + 4, m1.y() + 4), QPointF(splitter.x() + 4, splitter.y() - 14), returnBeam, 1.3);
    ray(p, QPointF(splitter.x() + 14, splitter.y() - 4), QPointF(m2.x() - 4, splitter.y() - 4), beam, 1.6);
    ray(p, QPointF(m2.x() - 4, splitter.y() + 4), QPointF(splitter.x() + 14, splitter.y() + 4), returnBeam, 1.3);
    ray(p, QPointF(splitter.x(), splitter.y() + 14), detector, beam, 1.8);

    if (m_hasStarted) {
        // One pulse per arm, half a loop apart: both arms carry light together, and the offset
        // keeps the two pulses from travelling through the splitter in lockstep.
        const QPointF laserOut(laser.right() + 5.0, splitter.y());
        const QPointF toDetector(splitter.x(), splitter.y() + 14.0);
        drawRoutePulse(p, m_animationPhase,
                       {laserOut, QPointF(splitter.x() - 14, splitter.y()),
                        QPointF(splitter.x() - 4, splitter.y() - 14), QPointF(m1.x() - 4, m1.y() + 4),
                        QPointF(m1.x() + 4, m1.y() + 4), QPointF(splitter.x() + 4, splitter.y() - 14),
                        toDetector, detector},
                       beam);
        drawRoutePulse(p, std::fmod(m_animationPhase + 0.5, 1.0),
                       {laserOut, QPointF(splitter.x() - 14, splitter.y()),
                        QPointF(splitter.x() + 14, splitter.y() - 4), QPointF(m2.x() - 4, splitter.y() - 4),
                        QPointF(m2.x() - 4, splitter.y() + 4), QPointF(splitter.x() + 14, splitter.y() + 4),
                        toDetector, detector},
                       beam);
    }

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

    text(p, QPointF(laser.center().x(), laser.top() - 6), "S", theme.text, 9, Qt::AlignHCenter);
    text(p, QPointF(splitter.x(), splitter.y() + 26), "BS · beam splitter", theme.text, 9, Qt::AlignHCenter);
    text(p, QPointF(splitter.x() + 20, cpY - 8), "CP · compensator", theme.blue, 9);
    text(p, QPointF(splitter.x() - 10, (splitter.y() + m1.y()) / 2), "M1 arm", theme.muted, 8, Qt::AlignRight);
    text(p, QPointF((splitter.x() + m2.x()) / 2, splitter.y() - 12), "M2 arm", theme.muted, 8, Qt::AlignHCenter);
    text(p, QPointF(m1.x() - 24, m1.y() + (m_display.wavelengthMode ? 18.0 : -5.0)),
         m_display.wavelengthMode ? "M1 · movable" : "M1 · fixed",
         m_display.wavelengthMode ? theme.amber : theme.muted, 9, Qt::AlignRight);
    platedText(p, QPointF(m2.x() - 7, m2.y() - 27), m_display.wavelengthMode ? "M2 · fixed" : "M2 · movable",
         m_display.wavelengthMode ? theme.muted : theme.amber, 9, Qt::AlignRight);
    // Keep the detector label just to the right of its beam endpoint; the lower metric block
    // occupies the left side of the same canvas in compact and desktop layouts.
    text(p, QPointF(detector.x() + 24.0, detector.y() + 6.0), "Detector", theme.muted, 9, Qt::AlignLeft);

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

    // The circular fringe field lives in the lower Fringe Pattern panel; the bench stays clear of it.

    // Detector response: the same sampled phase as a one-dimensional trace in the band between
    // the Detector label and the metrics row (drawn only when the canvas has room for it).
    if (!m_display.detectorIntensity.empty() && a.height() > 240.0) {
        const double stripW = std::min(96.0, a.width() * 0.26);
        const double stripH = 10.0;
        const QRectF strip(detector.x() - stripW / 2, a.bottom() - 64.0, stripW, stripH);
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
    // Three compact rows sit below the detector trace, leaving its label and strip in a separate band.
    const double metricsBottom = a.bottom() - 18.0;
    const QString phaseText = QString("φ = %1°").arg(m_display.wrappedPhaseDeg, 0, 'f', 1);
    const QString intensityText = QString("I/Imax = %1").arg(m_display.normalizedIntensity, 0, 'f', 3);
    const QString dText = QString("d = %1 µm").arg(dDisplay, 0, 'f', 4);
    const QString deltaText = QString("Δ = %1 nm").arg(m_display.pathDifferenceNm, 0, 'f', 1);
    const QString nText = QString("N = %1").arg(m_display.fringeCount, 0, 'f', 3);
    const QString lambdaText = QString("λ = %1 nm").arg(m_display.wavelengthNm, 0, 'f', 1);
    mathText(p, QPointF(a.left() + 12, metricsBottom - 24), phaseText, theme.text, 8);
    mathText(p, QPointF(a.left() + 112, metricsBottom - 24), intensityText, theme.text, 8);
    mathText(p, QPointF(a.left() + 12, metricsBottom - 12), dText, theme.text, 8);
    mathText(p, QPointF(a.left() + 112, metricsBottom - 12), deltaText, theme.text, 8);
    mathText(p, QPointF(a.left() + 12, metricsBottom), nText, theme.text, 8);
    mathText(p, QPointF(a.left() + 112, metricsBottom), lambdaText, theme.text, 8);
}

ThinFilmCanvas::ThinFilmCanvas(QWidget* parent) : GridCanvas(parent) {
    setMinimumSize(220, 230);
    setMouseTracking(true);
    setAccessibleName("Thin-film thickness handle");
    setAccessibleDescription("Drag the amber handle on the lower film boundary to change thickness t.");
    setToolTip("Drag the amber handle on the lower film boundary to change thickness t.");
    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(1200);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_animationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

bool ThinFilmCanvas::simulationRunning() const {
    return m_animation && m_animation->state() == QAbstractAnimation::Running;
}

void ThinFilmCanvas::startSimulation() {
    m_hasStarted = true;
    if (m_animation && m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void ThinFilmCanvas::stopSimulation() {
    if (m_animation) m_animation->stop();
    update();
}

void ThinFilmCanvas::resetSimulation() {
    stopSimulation();
    m_hasStarted = false;
    m_animationPhase = 0.0;
    update();
}

QPointF ThinFilmCanvas::thicknessHandlePosition() const {
    const QRectF area(rect());
    const double filmTop = area.top() + area.height() * 0.38;
    return QPointF(area.right() - 64.0,
                   filmTop + thinFilmThicknessPx(m_in.thicknessNm, area.height()));
}

bool ThinFilmCanvas::isNearThicknessHandle(const QPointF& point) const {
    const QPointF handle = thicknessHandlePosition();
    return QRectF(handle.x() - 13.0, handle.y() - 13.0, 26.0, 26.0).contains(point);
}

void ThinFilmCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && isNearThicknessHandle(event->position())) {
        m_draggingThickness = true;
        grabMouse();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void ThinFilmCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingThickness) {
        emit thicknessChanged(thinFilmThicknessFromY(event->position().y(), height()));
        event->accept();
        return;
    }
    setCursor(isNearThicknessHandle(event->position()) ? Qt::OpenHandCursor : Qt::ArrowCursor);
    GridCanvas::mouseMoveEvent(event);
}

void ThinFilmCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingThickness) {
        m_draggingThickness = false;
        releaseMouse();
        setCursor(isNearThicknessHandle(event->position()) ? Qt::OpenHandCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

void ThinFilmCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const double left = a.left() + 40, right = a.right() - 40;
    const double filmTop = a.top() + a.height() * 0.38;
    const double thick = thinFilmThicknessPx(m_in.thicknessNm, a.height());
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
    p.setPen(QPen(t.sage, 1.5)); p.drawLine(QPointF(left, filmTop), QPointF(right, filmTop)); p.drawLine(QPointF(left, filmBot), QPointF(right, filmBot));
    // The amber grip sits on the lower interface in every display mode, including Colours.
    p.setPen(QPen(t.canvas, 1.0)); p.setBrush(t.canvasAmber);
    p.drawEllipse(QPointF(right - 24.0, filmBot), 4.0, 4.0);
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

GratingCanvas::GratingCanvas(QWidget* parent) : GridCanvas(parent) {
    setMinimumSize(220, 230);
    setMouseTracking(true);
    setAccessibleName("Diffraction grating spacing handle");
    setAccessibleDescription("Drag the amber adjacent-slit handle vertically to change grating spacing and line density N.");
    setToolTip("Drag the amber adjacent-slit handle vertically to change grating line density N.");
    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(1800);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_animationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

void GratingCanvas::startSimulation() {
    m_simulationRunning = true;
    m_hasStarted = true;
    if (!m_animation || !isVisible()) return;
    if (m_animation->state() == QAbstractAnimation::Paused) m_animation->resume();
    else if (m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void GratingCanvas::stopSimulation() {
    m_simulationRunning = false;
    if (m_animation) m_animation->stop();
    update();
}

void GratingCanvas::resetSimulation() {
    stopSimulation();
    m_hasStarted = false;
    m_animationPhase = 0.0;
    update();
}

void GratingCanvas::showEvent(QShowEvent* event) {
    GridCanvas::showEvent(event);
    if (m_simulationRunning) startSimulation();
}

void GratingCanvas::hideEvent(QHideEvent* event) {
    if (m_animation && m_animation->state() == QAbstractAnimation::Running) m_animation->pause();
    GridCanvas::hideEvent(event);
}

QPointF GratingCanvas::densityHandlePosition() const {
    const QRectF area(rect());
    const QPointF grating(area.left() + area.width() * 0.30, area.top() + area.height() * 0.40);
    return grating + QPointF(0.0, gratingPitchPx(m_in.linesPerCm));
}

double GratingCanvas::angularPeakWidthPx() const {
    const double slitCount = std::isfinite(m_in.slits) ? std::max(1.0, m_in.slits) : 1.0;
    return std::clamp(80.0 / slitCount, 1.2, 18.0);
}

double GratingCanvas::selectedOrderAngleDegrees() const {
    const double linesPerCm = std::isfinite(m_in.linesPerCm) ? std::max(1.0, m_in.linesPerCm) : 5000.0;
    const double lambdaNm = std::isfinite(m_in.lambdaNm) ? std::max(1.0, m_in.lambdaNm) : 600.0;
    const double incidenceDeg = std::clamp(std::isfinite(m_in.incidenceDeg) ? m_in.incidenceDeg : 0.0, -80.0, 80.0);
    const int selectedOrder = std::isfinite(m_in.order) ? static_cast<int>(std::lround(m_in.order)) : 1;
    const double spacingM = 0.01 / linesPerCm;
    const double sine = selectedOrder * lambdaNm * 1e-9 / spacingM - std::sin(incidenceDeg * kDeg);
    if (!std::isfinite(sine) || std::fabs(sine) > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    return std::asin(std::clamp(sine, -1.0, 1.0)) / kDeg;
}

bool GratingCanvas::isNearDensityHandle(const QPointF& point) const {
    const QPointF handle = densityHandlePosition();
    return QRectF(handle.x() - 13.0, handle.y() - 13.0, 26.0, 26.0).contains(point);
}

void GratingCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && isNearDensityHandle(event->position())) {
        m_draggingDensity = true;
        grabMouse();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void GratingCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingDensity) {
        const double centreY = height() * 0.40;
        const double pitch = std::clamp(event->position().y() - centreY, 8.0, 36.0);
        emit lineDensityChanged(std::clamp(gratingDensityForPitch(pitch), 100.0, 6000.0));
        event->accept();
        return;
    }
    setCursor(isNearDensityHandle(event->position()) ? Qt::OpenHandCursor : Qt::ArrowCursor);
    GridCanvas::mouseMoveEvent(event);
}

void GratingCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingDensity) {
        m_draggingDensity = false;
        releaseMouse();
        setCursor(isNearDensityHandle(event->position()) ? Qt::OpenHandCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

void GratingCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    const double linesPerCm = std::isfinite(m_in.linesPerCm) ? std::max(1.0, m_in.linesPerCm) : 5000.0;
    const double lambdaNm = std::isfinite(m_in.lambdaNm) ? std::max(1.0, m_in.lambdaNm) : 600.0;
    const double d = 0.01 / linesPerCm, lam = lambdaNm * 1e-9;
    const double incidenceDeg = std::clamp(std::isfinite(m_in.incidenceDeg) ? m_in.incidenceDeg : 0.0, -80.0, 80.0);
    const double incidenceRad = incidenceDeg * kDeg;
    const double slitPitch = gratingPitchPx(linesPerCm);
    const double slitCount = std::isfinite(m_in.slits) ? std::max(1.0, m_in.slits) : 1.0;
    const double peakWidthPx = angularPeakWidthPx();
    // Keep an invalid λ₂ (including an order range beyond the core enumeration cap) out of the
    // display overlay; its field-level pause explains the problem instead of showing an empty fan.
    const bool secondWavelengthEnabled = !m_in.resolutionMode && std::isfinite(m_in.lambda2Nm) && m_in.lambda2Nm > 0.0;
    const std::vector<int> secondOrders = secondWavelengthEnabled
        ? WaveExperiments::allowedGratingOrders(linesPerCm, m_in.lambda2Nm, incidenceDeg) : std::vector<int>{};
    const bool hasSecondWavelength = secondWavelengthEnabled && !secondOrders.empty();
    const QColor light = spectralInk(lambdaNm);

    boundedText(p, a, QPointF(a.left() + 14.0, a.top() + 18.0),
                QString("N = %1 lines/cm · d = %2 µm").arg(num(linesPerCm, 0), num(d * 1e6, 4)), t.amber, 9);
    QString settings = QString("λ₁ = %1 nm · M = %2 slits").arg(num(lambdaNm, 1)).arg(qRound(slitCount));
    if (hasSecondWavelength) settings += QString(" · λ₂ = %1 nm").arg(num(m_in.lambda2Nm, 1));
    boundedText(p, a, QPointF(a.left() + 14.0, a.top() + 32.0), settings, t.muted, 8);
    legendItem(p, QPointF(a.left() + 14.0, a.top() + 48.0),
               QString("λ₁ %1 nm").arg(num(lambdaNm, 1)), light);
    if (hasSecondWavelength)
        legendItem(p, QPointF(a.left() + 104.0, a.top() + 48.0),
                   QString("λ₂ %1 nm").arg(num(m_in.lambda2Nm, 1)), spectralInk(m_in.lambda2Nm), true);
    if (m_in.resolutionMode) {
        const double selectedOrder = std::max(1.0, m_in.order);
        boundedText(p, a, QPointF(a.right() - 14.0, a.top() + 18.0),
                    QString("RESOLUTION · R = %1").arg(num(selectedOrder * slitCount, 0)), t.amber, 8, Qt::AlignRight);
    } else if (m_in.orderList) {
        boundedText(p, a, QPointF(a.right() - 14.0, a.top() + 18.0), QString("d/λ₁ = %1").arg(num(d / lam, 4)),
                    t.amber, 8, Qt::AlignRight);
    }
    const QPointF g(a.left() + a.width() * 0.30, a.top() + a.height() * 0.40);
    const double sx = a.right() - 60, len = sx - g.x();
    const double inputStartX = a.left() + 24.0, inputEndX = g.x() - 6.0;
    const double inputDx = inputEndX - inputStartX;
    for (int k = -1; k <= 1; ++k) {
        const double gratingY = g.y() + k * 20.0;
        const QPointF start(inputStartX, gratingY - inputDx * std::tan(incidenceRad));
        ray(p, start, QPointF(inputEndX, gratingY), light, 1.4, -1);
    }
    p.setPen(QPen(t.dim, 4, Qt::DotLine)); p.drawLine(QPointF(g.x(), g.y() - 70), QPointF(g.x(), g.y() + 70));
    const int visibleSlits = std::max(1, static_cast<int>(std::floor(70.0 / slitPitch)));
    for (int slit = -visibleSlits; slit <= visibleSlits; ++slit) {
        const double y = g.y() + slit * slitPitch;
        p.setPen(QPen(slit == 0 ? t.canvasSage : t.muted, slit == 0 ? 1.8 : 1.1));
        p.drawLine(QPointF(g.x() - 8.0, y), QPointF(g.x() + 8.0, y));
    }
    const QPointF densityHandle(g.x(), g.y() + slitPitch);
    p.setPen(QPen(t.canvas, 1.0)); p.setBrush(t.canvasAmber);
    p.drawEllipse(densityHandle, 4.0, 4.0);
    p.setPen(QPen(t.sage, 2)); p.drawLine(QPointF(sx, g.y() - 100), QPointF(sx, g.y() + 100));
    const auto orders = WaveExperiments::allowedGratingOrders(linesPerCm, lambdaNm, incidenceDeg);
    const int mSel = std::isfinite(m_in.order) ? static_cast<int>(std::lround(m_in.order)) : 1;
    const double selectedAngleDeg = selectedOrderAngleDegrees();
    const bool selPropagates = std::isfinite(selectedAngleDeg);
    const double thSel = selPropagates ? selectedAngleDeg * kDeg : 0.0;
    const double sinIncidence = std::sin(incidenceRad);
    const auto angleForOrder = [d, sinIncidence](int order, double wavelength) {
        const double sine = order * wavelength * 1e-9 / d - sinIncidence;
        return std::asin(std::clamp(sine, -1.0, 1.0));
    };
    const auto orderRayEnd = [&g, len](double th2) {
        return QPointF(g.x() + len * std::cos(th2) * 0.92, g.y() - len * std::sin(th2) * 0.92);
    };
    for (int m : orders) {
        const double th2 = angleForOrder(m, lambdaNm);
        const QPointF end(g.x() + len * std::cos(th2) * 0.92, g.y() - len * std::sin(th2) * 0.92);
        const bool selected = m == mSel;
        // Keep every order in λ₁'s spectral colour; line weight and the order label identify the selected m.
        p.setPen(QPen(light, selected ? 2.2 : 1.3));
        p.drawLine(g, end);
        text(p, end + QPointF(6, 0), (m > 0 ? "+" : "") + QString::number(m), selected ? t.amber : t.muted, 10);
    }
    if (hasSecondWavelength) {
        const QColor secondLight = spectralInk(m_in.lambda2Nm);
        for (int m : secondOrders) {
            const double th2 = angleForOrder(m, m_in.lambda2Nm);
            const QPointF end(g.x() + len * std::cos(th2) * 0.92, g.y() - len * std::sin(th2) * 0.92);
            p.setPen(QPen(secondLight, 1.3, Qt::DashLine));
            p.drawLine(g, end);
            boundedText(p, a, end + QPointF(6.0, 10.0), (m > 0 ? "+" : "") + QString::number(m),
                        t.text, 8);
        }
    }
    // The travelling pulses are a live-view effect only. Report/export code renders inactive pages;
    // keeping their capture static prevents the animation phase from changing exported diagrams.
    if (m_hasStarted && isVisible()) {
        const auto drawPulse = [&p](const QPointF& point, const QColor& colour) {
            p.save();
            p.setRenderHint(QPainter::Antialiasing, true);
            QColor glow = colour;
            glow.setAlpha(75);
            p.setPen(Qt::NoPen);
            p.setBrush(glow);
            p.drawEllipse(point, 7.0, 7.0);
            QColor core = colour.lighter(155);
            core.setAlpha(245);
            p.setBrush(core);
            p.drawEllipse(point, 3.0, 3.0);
            p.restore();
        };
        const double phase = std::clamp(m_animationPhase, 0.0, 1.0);
        const QPointF incidentStart(inputStartX, g.y() - inputDx * std::tan(incidenceRad));
        const QPointF incidentEnd(g.x() + 8.0, g.y() + 14.0 * std::tan(incidenceRad));
        drawPulse(incidentStart + (incidentEnd - incidentStart) * phase, light);
        if (selPropagates) {
            const QPointF selectedEnd(g.x() + len * std::cos(thSel) * 0.92,
                                      g.y() - len * std::sin(thSel) * 0.92);
            drawPulse(g + (selectedEnd - g) * phase, light);
        }
    }
    // Ray angle visualizer: incidence angle and selected diffracted order angle
    text(p, QPointF(a.left() + 24, g.y() - 80), QString("θᵢ = ") + num(incidenceDeg, 1) + "°", t.muted, 9);
    if (selPropagates) {
        const QPointF selEnd = orderRayEnd(thSel);
        text(p, QPointF(std::min(a.right() - 12.0, selEnd.x() + 26.0), std::max(a.top() + 30.0, selEnd.y() - 8.0)),
             QString("θₘ = ") + num(thSel * 180 / std::numbers::pi, 2) + "°", t.amber, 9, Qt::AlignRight);
    } else {
        text(p, QPointF(g.x() + 40, g.y() - 40), "θₘ: no real angle", t.muted, 9);
    }
    const double by = a.bottom() - 62.0, bw = a.width() - 120.0, bx = a.left() + 60.0;
    // angular screen: sharp allowed orders (polychromatic spectral bands in white-light mode)
    text(p, QPointF(14, by - 22),
         m_whiteLight ? "WHITE LIGHT · SPECTRUM" : "ANGULAR SCREEN · SHARP ALLOWED ORDERS", t.amber, 10);
    p.setPen(Qt::NoPen); p.setBrush(t.bg); p.drawRect(QRectF(bx, by - 14, bw, 30));
    for (int m : orders) {
        const double th2 = angleForOrder(m, lambdaNm) / kDeg;
        const double x = bx + bw / 2 + th2 / 90.0 * bw / 2;
        const bool selected = m == mSel;
        const QRectF orderBar(x - peakWidthPx / 2.0, by - 12.0, peakWidthPx, 26.0);
        p.setPen(Qt::NoPen);
        if (selected) p.setPen(QPen(t.amber, 1.1));
        p.setBrush(light);
        p.drawRect(orderBar);
        text(p, QPointF(x, by + 28), QString::number(m), t.muted, 9, Qt::AlignHCenter);
    }
    if (hasSecondWavelength) {
        const QColor secondLight = spectralInk(m_in.lambda2Nm);
        for (int m : secondOrders) {
            const double th2 = angleForOrder(m, m_in.lambda2Nm) / kDeg;
            const double x = bx + bw / 2 + th2 / 90.0 * bw / 2;
            p.setPen(QPen(secondLight, 1.0));
            p.setBrush(secondLight);
            p.drawRect(QRectF(x - std::max(1.0, peakWidthPx * 0.55) / 2.0, by - 9.0,
                              std::max(1.0, peakWidthPx * 0.55), 20.0));
        }
    }
    if (m_in.resolutionMode) {
        const double rayleighDeltaNm = lambdaNm / (std::max(1.0, m_in.order) * slitCount);
        text(p, QPointF(a.center().x(), a.bottom() - 10.0),
             QString("Rayleigh δλ = %1 nm · peak width ∝ 1/M").arg(num(rayleighDeltaNm, 3)),
             t.muted, 9, Qt::AlignHCenter);
    } else if (!orders.empty()) {
        // Label the bar strip with the angles of its outermost orders. At oblique incidence the
        // pattern is asymmetric, so each end uses its own order and the same −sin θᵢ term as the bars.
        const double lo = angleForOrder(orders.front(), lambdaNm) / kDeg;
        const double hi = angleForOrder(orders.back(), lambdaNm) / kDeg;
        text(p, QPointF(a.center().x(), a.bottom() - 10), num(lo, 2) + QString("° … ") + num(hi, 2) + "°", t.muted, 10, Qt::AlignHCenter);
    }
}

SingleSlitCanvas::SingleSlitCanvas(QWidget* parent) : GridCanvas(parent) {
    setInteractiveItemMoveFeedbackEnabled(true);
    setMinimumSize(280, 260);
    setAccessibleName("Live single-slit diffraction bench");
    setAccessibleDescription("Schematic optical bench, not to scale. The slit opening width a changes the aperture, L moves the screen and changes the diffraction pattern, and d changes the spacing of the two slits on the Envelope tab. Drag the screen horizontally to change L; drag a slit-width edge or arrow vertically to change a; drag a slit face or the d dimension handle vertically to change d. The screen pattern uses a fixed ±25 mm span.");
    setToolTip("Schematic live bench · drag the screen horizontally to change L, a slit-width edge/arrow vertically to change a, or a slit face / d handle vertically to change d on the Envelope tab. The pattern uses a fixed ±25 mm screen span.");
    setMouseTracking(true);
    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(1320); // Preserve the previous 30 fps / 40-frame light cycle.
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_animationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

void SingleSlitCanvas::setAnimationEnabled(bool enabled) {
    m_animationEnabled = enabled;
    if (!m_animation) return;
    if (!m_animationEnabled) {
        m_animation->stop();
    } else if (m_simulationRunning && isVisible()) {
        if (m_animation->state() == QAbstractAnimation::Paused) m_animation->resume();
        else if (m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
    }
    update();
}

void SingleSlitCanvas::startSimulation() {
    m_simulationRunning = true;
    if (!m_animationEnabled || !m_animation || !isVisible()) return;
    if (m_animation->state() == QAbstractAnimation::Paused) m_animation->resume();
    else if (m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void SingleSlitCanvas::stopSimulation() {
    m_simulationRunning = false;
    if (m_animation) m_animation->stop();
    update();
}

void SingleSlitCanvas::showEvent(QShowEvent* event) {
    GridCanvas::showEvent(event);
    if (m_simulationRunning) startSimulation();
}

void SingleSlitCanvas::hideEvent(QHideEvent* event) {
    if (m_animation && m_animation->state() == QAbstractAnimation::Running) m_animation->pause();
    GridCanvas::hideEvent(event);
}

void SingleSlitCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    m_apertureRect = {};
    m_secondApertureRect = {};
    m_screenRect = {};
    m_apertureHeightPx = 0.0;
    m_slitSeparationPx = 0.0;
    m_firstMinimumSpanPx = 0.0;
    m_screenMinCenterX = 0.0;
    m_screenMaxCenterX = 0.0;

    const double widthMm = m_in.widthMm;
    const double wavelengthNm = m_in.lambdaNm;
    const double screenM = m_in.screenM;
    const bool twoSlits = m_in.envelope && !m_in.envelopeOnly;
    if (!std::isfinite(widthMm) || widthMm <= 0.0 ||
        !std::isfinite(wavelengthNm) || wavelengthNm <= 0.0 ||
        !std::isfinite(screenM) || screenM <= 0.0 ||
        (twoSlits && (!std::isfinite(m_in.separationMm) || m_in.separationMm <= 0.0))) {
        text(p, QPointF(a.center().x(), a.center().y()), "Enter valid slit and screen values", t.error, 10, Qt::AlignHCenter);
        return;
    }

    const double lambdaOverWidth = wavelengthNm * 1e-6 / widthMm;
    if (!std::isfinite(lambdaOverWidth) || lambdaOverWidth >= 1.0) {
        text(p, QPointF(a.center().x(), a.center().y()), "No finite first minimum · require λ/a < 1", t.error, 10, Qt::AlignHCenter);
        return;
    }
    // Keep the apparatus and its handles visible when the two openings overlap (d ≤ a). The
    // report is paused for that geometry, but hiding the whole bench would also hide the handles
    // needed to change a or d back into a valid range.
    const bool invalidSlitSpacing = twoSlits && m_in.separationMm <= widthMm;

    const auto logFraction = [](double value, double minimum, double maximum) {
        if (!(value > 0.0) || !(minimum > 0.0) || !(maximum > minimum)) return 0.0;
        return std::clamp(std::log(value / minimum) / std::log(maximum / minimum), 0.0, 1.0);
    };

    // The apparatus is schematic, but the screen carries a fixed ±25 mm scale. This keeps the
    // changing central-lobe width visible instead of auto-zooming it back to the same size.
    constexpr double physicalHalfRangeM = 0.025;
    const double screenTop = a.top() + 42.0;
    const double screenBottom = a.bottom() - 58.0;
    const double screenHeight = std::max(1.0, screenBottom - screenTop);
    const double centerY = (screenTop + screenBottom) * 0.5;
    const double displayHalfHeight = screenHeight * 0.5;
    const double slitX = a.left() + a.width() * 0.30;
    const double screenWidth = std::clamp(a.width() * 0.025, 9.0, 14.0);
    const double minimumScreenX = slitX + std::max(52.0, a.width() * 0.10);
    const double maximumScreenX = std::max(minimumScreenX + 30.0, a.right() - screenWidth - 14.0);
    m_screenMinCenterX = minimumScreenX + screenWidth * 0.5;
    m_screenMaxCenterX = maximumScreenX + screenWidth * 0.5;
    const double screenX = minimumScreenX +
        (maximumScreenX - minimumScreenX) * logFraction(screenM, 0.05, 10.0);
    const QRectF screenRect(screenX, screenTop, screenWidth, screenHeight);
    m_screenRect = screenRect;

    const double widthFraction = logFraction(widthMm, 0.01, 0.5);
    const double openingHeight = 7.0 + 29.0 * widthFraction;
    const double slitSeparation = twoSlits
        ? 12.0 + 44.0 * logFraction(m_in.separationMm, 0.01, 5.0)
        : 0.0;
    const double firstCenter = twoSlits ? centerY - slitSeparation * 0.5 : centerY;
    const double secondCenter = twoSlits ? centerY + slitSeparation * 0.5 : centerY;
    m_apertureHeightPx = openingHeight;
    m_slitSeparationPx = slitSeparation;

    const auto screenY = [centerY, displayHalfHeight, physicalHalfRangeM](double yMetres) {
        return centerY - yMetres / physicalHalfRangeM * displayHalfHeight;
    };
    const auto firstMinimumPosition = [&](int order) {
        const double sine = order * lambdaOverWidth;
        if (!(sine < 1.0)) return std::numeric_limits<double>::quiet_NaN();
        return screenM * (m_in.exactGeometry ? std::tan(std::asin(sine)) : sine);
    };
    const double firstMinimumM = firstMinimumPosition(1);
    if (std::isfinite(firstMinimumM))
        m_firstMinimumSpanPx = 2.0 * std::min(std::fabs(firstMinimumM), physicalHalfRangeM) /
            physicalHalfRangeM * displayHalfHeight;

    // White light sums the same per-band patterns incoherently (the bands are mutually
    // incoherent, so intensities add); the apparatus ink goes neutral while the screen
    // bands below carry the dispersed colours.
    static constexpr double whiteBands[] = {415.0, 455.0, 500.0, 545.0, 585.0, 625.0, 665.0};
    const QColor wavelengthColor = m_whiteLight ? t.canvasText : spectralInk(wavelengthNm);
    text(p, QPointF(a.left() + 12.0, a.top() + 16.0), "SINGLE SLIT", t.canvasAmber, 9, Qt::AlignLeft, true);
    const QString modeText = invalidSlitSpacing ? QStringLiteral("ADJUST d > a")
        : twoSlits ? QStringLiteral("TWO SLITS · ENVELOPE")
        : (m_in.envelope ? QStringLiteral("SINC² ENVELOPE ONLY")
                         : (m_in.geometry ? QStringLiteral("MINIMA ON THE SCREEN") : QStringLiteral("INTENSITY ON THE SCREEN")));
    boundedText(p, a, QPointF(a.right() - 12.0, a.top() + 16.0),
                m_whiteLight ? modeText + QStringLiteral(" · WHITE LIGHT") : modeText,
                invalidSlitSpacing ? t.error : t.canvasText, 8, Qt::AlignRight);

    // A softly pulsing laser, moving plane-wave fronts and beam pulses animate the incoming light.
    const double lightPulse = 0.5 + 0.5 * std::sin(2.0 * std::numbers::pi * m_animationPhase);
    const QRectF laser(a.left() + 8.0, centerY - 12.0, 38.0, 24.0);
    const QPointF laserDiode(laser.right() - 2.0, centerY);
    QColor glowCore = wavelengthColor;
    glowCore.setAlpha(82 + static_cast<int>(42.0 * lightPulse));
    QColor glowMiddle = wavelengthColor;
    glowMiddle.setAlpha(24 + static_cast<int>(20.0 * lightPulse));
    QColor glowEdge = wavelengthColor;
    glowEdge.setAlpha(0);
    QRadialGradient laserGlow(laserDiode, 15.0);
    laserGlow.setColorAt(0.0, glowCore);
    laserGlow.setColorAt(0.42, glowMiddle);
    laserGlow.setColorAt(1.0, glowEdge);
    p.setPen(Qt::NoPen);
    p.setBrush(laserGlow);
    p.drawEllipse(laserDiode, 15.0, 11.0);
    p.setPen(QPen(t.border, 1.0));
    p.setBrush(t.card);
    p.drawRoundedRect(laser, 4.0, 4.0);
    p.setPen(Qt::NoPen);
    p.setBrush(wavelengthColor);
    p.drawEllipse(laserDiode, 2.6 + 0.9 * lightPulse, 2.6 + 0.9 * lightPulse);
    text(p, laser.center() + QPointF(0.0, 1.0), "LASER", t.text, 7, Qt::AlignHCenter, true);

    const QPointF beamStart(laser.right() + 3.0, centerY);
    const QPointF beamEnd(slitX - 5.0, centerY);
    QColor beamGlow = wavelengthColor;
    beamGlow.setAlpha(28 + static_cast<int>(32.0 * lightPulse));
    p.setPen(QPen(beamGlow, 8.0, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(beamStart, beamEnd);
    QColor beam = wavelengthColor;
    beam.setAlpha(72 + static_cast<int>(40.0 * lightPulse));
    p.setPen(QPen(beam, 2.0, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(beamStart, beamEnd);
    const double beamLength = std::max(0.0, beamEnd.x() - beamStart.x());
    for (int pulse = 0; pulse < 2 && beamLength > 0.0; ++pulse) {
        const double along = std::fmod(m_animationPhase + pulse * 0.5, 1.0);
        QColor pulseInk = wavelengthColor;
        pulseInk.setAlpha(170);
        p.setPen(Qt::NoPen);
        p.setBrush(pulseInk);
        p.drawEllipse(QPointF(beamStart.x() + beamLength * along, centerY), 2.0, 2.0);
    }

    const double waveHalfHeight = twoSlits ? (slitSeparation + openingHeight) * 0.5 + 4.0
                                           : std::max(15.0, openingHeight * 0.5 + 4.0);
    const double waveSpacing = 17.0;
    const double waveShift = m_animationPhase * waveSpacing;
    for (double x = laser.right() + 10.0 + waveShift; x < slitX - 10.0; x += waveSpacing) {
        QColor wave = wavelengthColor;
        wave.setAlpha(70 + static_cast<int>(24.0 * lightPulse));
        p.setPen(QPen(wave, 1.0));
        p.drawLine(QPointF(x, centerY - waveHalfHeight), QPointF(x, centerY + waveHalfHeight));
    }

    // Translate a and, on the Envelope tab, d into visible openings. The drawing is expressly
    // schematic; the actual minima below use the entered physical dimensions.
    QVector<QPair<double, double>> openingIntervals;
    openingIntervals.push_back({firstCenter - openingHeight * 0.5, firstCenter + openingHeight * 0.5});
    m_apertureRect = QRectF(slitX - 3.0, firstCenter - openingHeight * 0.5, 6.0, openingHeight);
    if (twoSlits) {
        openingIntervals.push_back({secondCenter - openingHeight * 0.5, secondCenter + openingHeight * 0.5});
        m_secondApertureRect = QRectF(slitX - 3.0, secondCenter - openingHeight * 0.5, 6.0, openingHeight);
    }
    std::sort(openingIntervals.begin(), openingIntervals.end(), [](const auto& first, const auto& second) {
        return first.first < second.first;
    });

    const double boundedFirstMinimum = std::isfinite(firstMinimumM)
        ? std::clamp(firstMinimumM, -physicalHalfRangeM, physicalHalfRangeM) : physicalHalfRangeM;
    const double upperMinimumY = screenY(boundedFirstMinimum);
    const double lowerMinimumY = screenY(-boundedFirstMinimum);
    QVector<double> slitCenters{firstCenter};
    if (twoSlits) slitCenters.push_back(secondCenter);
    p.save();
    p.setClipRect(QRectF(slitX, screenTop, std::max(1.0, screenRect.left() - slitX), screenHeight));
    p.setPen(Qt::NoPen);
    if (m_whiteLight) {
        for (double bandNm : whiteBands) {
            const double bandSine = bandNm * 1e-6 / widthMm;
            if (!(bandSine < 1.0)) continue;
            const double bandMinimumM = screenM * (m_in.exactGeometry ? std::tan(std::asin(bandSine)) : bandSine);
            const double bandBounded = std::clamp(bandMinimumM, -physicalHalfRangeM, physicalHalfRangeM);
            QColor bandFill = spectralFill(bandNm);
            bandFill.setAlpha(twoSlits ? 8 : 13);
            p.setBrush(bandFill);
            for (double sourceY : slitCenters) {
                QPainterPath diffractionLobe;
                diffractionLobe.moveTo(slitX + 3.0, sourceY - openingHeight * 0.5);
                diffractionLobe.lineTo(screenRect.left(), screenY(bandBounded));
                diffractionLobe.lineTo(screenRect.left(), screenY(-bandBounded));
                diffractionLobe.lineTo(slitX + 3.0, sourceY + openingHeight * 0.5);
                diffractionLobe.closeSubpath();
                p.drawPath(diffractionLobe);
            }
        }
    } else {
        QColor lobeColor = spectralFill(wavelengthNm);
        lobeColor.setAlpha(twoSlits ? 14 : 24);
        p.setBrush(lobeColor);
        for (double sourceY : slitCenters) {
            QPainterPath diffractionLobe;
            diffractionLobe.moveTo(slitX + 3.0, sourceY - openingHeight * 0.5);
            diffractionLobe.lineTo(screenRect.left(), upperMinimumY);
            diffractionLobe.lineTo(screenRect.left(), lowerMinimumY);
            diffractionLobe.lineTo(slitX + 3.0, sourceY + openingHeight * 0.5);
            diffractionLobe.closeSubpath();
            p.drawPath(diffractionLobe);
        }
    }
    p.setPen(QPen(wavelengthColor, 1.0, Qt::DashLine));
    for (double sourceY : slitCenters) {
        p.drawLine(QPointF(slitX + 3.0, sourceY), QPointF(screenRect.left(), upperMinimumY));
        p.drawLine(QPointF(slitX + 3.0, sourceY), QPointF(screenRect.left(), lowerMinimumY));
    }
    p.restore();

    // Huygens wavelets expand from each open aperture; the moving arcs make diffraction visible in the air gap.
    const double wavefrontReach = std::max(1.0, screenRect.left() - slitX);
    p.save();
    p.setClipRect(QRectF(slitX, screenTop, wavefrontReach, screenHeight));
    for (double sourceY : slitCenters) {
        const double firstRadius = 8.0 + m_animationPhase * 22.0;
        for (double radius = firstRadius; radius < wavefrontReach + 18.0; radius += 23.0) {
            QColor wavefront = wavelengthColor;
            wavefront.setAlpha(34 + static_cast<int>(24.0 * lightPulse));
            p.setPen(QPen(wavefront, 1.1, Qt::DotLine));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(QPointF(slitX, sourceY), radius, radius);
        }
    }
    p.restore();

    // The screen position follows L; the fringe bands use y = L tan(theta) on a fixed physical span.
    p.fillRect(screenRect, t.card);
    const int screenRows = std::max(1, static_cast<int>(std::ceil(screenHeight)));
    p.save();
    p.setClipRect(screenRect);
    const double screenBreathing = 0.93 + 0.07 * lightPulse;
    for (int row = 0; row < screenRows; ++row) {
        const double pixelY = screenTop + row + 0.5;
        const double physicalY = (centerY - pixelY) / displayHalfHeight * physicalHalfRangeM;
        const double angleDeg = std::atan(physicalY / screenM) / kDeg;
        if (m_whiteLight && !invalidSlitSpacing) {
            // Each visible band contributes its own sinc² (or fringed-envelope) profile.
            // The bands add incoherently, so they must composite additively: with the
            // default source-over mode the last band painted would win and the centre
            // would take that band's colour instead of staying near-white, while the
            // shoulders separate into spectral colours as long waves spread wider.
            p.setCompositionMode(QPainter::CompositionMode_Plus);
            for (double bandNm : whiteBands) {
                const double rawBand = twoSlits
                    ? WE::doubleSlitEnvelopeIntensity(angleDeg, widthMm, m_in.separationMm, bandNm)
                    : WE::singleSlitIntensity(angleDeg, widthMm, bandNm);
                const double bandIntensity = std::isfinite(rawBand) ? std::clamp(rawBand, 0.0, 1.0) : 0.0;
                if (bandIntensity <= 0.0) continue;
                QColor band = spectralInk(bandNm);
                band.setAlpha(static_cast<int>(std::lround(235.0 * bandIntensity * screenBreathing)));
                p.fillRect(QRectF(screenRect.left() + 1.0, pixelY, std::max(1.0, screenRect.width() - 2.0), 1.2), band);
            }
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            continue;
        }
        const double rawIntensity = invalidSlitSpacing ? 0.0 : twoSlits
            ? WE::doubleSlitEnvelopeIntensity(angleDeg, widthMm, m_in.separationMm, wavelengthNm)
            : WE::singleSlitIntensity(angleDeg, widthMm, wavelengthNm);
        const double intensity = std::isfinite(rawIntensity) ? std::clamp(rawIntensity, 0.0, 1.0) : 0.0;
        QColor band = wavelengthColor;
        band.setAlpha(static_cast<int>(std::lround(240.0 * intensity * screenBreathing)));
        p.fillRect(QRectF(screenRect.left() + 1.0, pixelY, std::max(1.0, screenRect.width() - 2.0), 1.2), band);
    }

    // When an expanding Huygens front reaches the screen, add a small wavelength-coloured response
    // at its intersection. The steady fringe profile remains the time-averaged intensity pattern.
    const double screenArrivalX = screenRect.left() + screenRect.width() * 0.5;
    p.setPen(Qt::NoPen);
    for (double sourceY : slitCenters) {
        const double firstRadius = 8.0 + m_animationPhase * 22.0;
        for (double radius = firstRadius; radius < wavefrontReach + 18.0; radius += 23.0) {
            if (radius < wavefrontReach) continue;
            const double arrivalStrength = std::clamp(1.0 - (radius - wavefrontReach) / 18.0, 0.0, 1.0);
            const double halfSpan = std::sqrt(std::max(0.0, radius * radius - wavefrontReach * wavefrontReach));
            for (double sign : {-1.0, 1.0}) {
                const double y = sourceY + sign * halfSpan;
                if (y < screenTop || y > screenBottom) continue;
                const double physicalY = (centerY - y) / displayHalfHeight * physicalHalfRangeM;
                const double angleDeg = std::atan(physicalY / screenM) / kDeg;
                const double rawIntensity = invalidSlitSpacing ? 0.0 : twoSlits
                    ? WE::doubleSlitEnvelopeIntensity(angleDeg, widthMm, m_in.separationMm, wavelengthNm)
                    : WE::singleSlitIntensity(angleDeg, widthMm, wavelengthNm);
                const double intensity = std::isfinite(rawIntensity) ? std::clamp(rawIntensity, 0.0, 1.0) : 0.0;
                const double glowStrength = invalidSlitSpacing ? 0.0 : arrivalStrength * (0.25 + 0.75 * intensity);
                QColor glowCenter = wavelengthColor;
                glowCenter.setAlpha(static_cast<int>(std::lround(125.0 * glowStrength)));
                QColor arrivalGlowEdge = wavelengthColor;
                arrivalGlowEdge.setAlpha(0);
                const QPointF spot(screenArrivalX, y);
                QRadialGradient arrivalGlow(spot, 7.0);
                arrivalGlow.setColorAt(0.0, glowCenter);
                arrivalGlow.setColorAt(1.0, arrivalGlowEdge);
                p.setBrush(arrivalGlow);
                p.drawEllipse(spot, 7.0, 7.0);
            }
        }
    }
    p.restore();
    p.setPen(QPen(t.border, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawRect(screenRect);
    p.setPen(QPen(t.canvasTick, 1.0, Qt::DashLine));
    p.drawLine(QPointF(screenRect.left() - 3.0, centerY), QPointF(screenRect.right() + 3.0, centerY));
    boundedText(p, a, QPointF(screenRect.center().x(), screenTop - 8.0), "SCREEN · ±25 mm", t.canvasText, 8, Qt::AlignHCenter);

    // Dark-fringe marks are tied to the physical first/second/third minima, not a fixed pixel pattern.
    for (int order = 1; order <= 3; ++order) {
        const double position = firstMinimumPosition(order);
        if (!std::isfinite(position) || std::fabs(position) > physicalHalfRangeM) continue;
        for (double sign : {-1.0, 1.0}) {
            const double y = screenY(sign * position);
            p.setPen(QPen(t.canvasAmber, order == 1 ? 1.2 : 0.8, Qt::DashLine));
            p.drawLine(QPointF(screenRect.left() - 2.0, y), QPointF(screenRect.right() + 2.0, y));
            if (m_in.geometry) {
                p.setPen(QPen(t.canvasText, 0.8, Qt::DashLine));
                p.drawLine(QPointF(slitX + 3.0, firstCenter), QPointF(screenRect.left(), y));
            }
        }
    }
    if (std::isfinite(firstMinimumM)) {
        const double bracketX = screenRect.left() - 7.0;
        const double yTop = screenY(std::clamp(firstMinimumM, -physicalHalfRangeM, physicalHalfRangeM));
        const double yBottom = screenY(std::clamp(-firstMinimumM, -physicalHalfRangeM, physicalHalfRangeM));
        p.setPen(QPen(t.canvasSage, 1.2));
        p.drawLine(QPointF(bracketX, yTop), QPointF(bracketX, yBottom));
        p.drawLine(QPointF(bracketX, yTop), QPointF(screenRect.left(), yTop));
        p.drawLine(QPointF(bracketX, yBottom), QPointF(screenRect.left(), yBottom));
        mathText(p, QPointF(bracketX - 3.0, centerY - 8.0), "w", t.canvasSage, 8, Qt::AlignRight);
    }

    // The slit plate is drawn with real gaps that follow the entered aperture width.
    p.setPen(QPen(onCanvas(t.sage), 3.0, Qt::SolidLine, Qt::FlatCap));
    double plateY = screenTop;
    for (const auto& interval : openingIntervals) {
        const double openingTop = std::clamp(interval.first, screenTop, screenBottom);
        const double openingBottom = std::clamp(interval.second, screenTop, screenBottom);
        if (openingTop > plateY + 0.5)
            p.drawLine(QPointF(slitX, plateY), QPointF(slitX, openingTop));
        plateY = std::max(plateY, openingBottom);
    }
    if (plateY < screenBottom - 0.5)
        p.drawLine(QPointF(slitX, plateY), QPointF(slitX, screenBottom));
    QColor apertureGlow = wavelengthColor;
    apertureGlow.setAlpha(115);
    p.setPen(Qt::NoPen);
    p.setBrush(apertureGlow);
    p.drawRect(m_apertureRect);
    if (twoSlits) p.drawRect(m_secondApertureRect);
    p.setPen(QPen(t.canvasAmber, 1.0));
    p.drawLine(QPointF(slitX - 7.0, centerY), QPointF(slitX + 7.0, centerY));
    boundedText(p, a, QPointF(slitX, screenTop - 8.0), twoSlits ? "S₁ / S₂" : "SLIT", t.canvasText, 8, Qt::AlignHCenter);

    auto doubleArrow = [&](QPointF start, QPointF end, const QColor& color, double size = 4.5) {
        const QColor ink = onCanvas(color);
        p.setPen(QPen(ink, 1.0));
        p.drawLine(start, end);
        head(p, start, start - end, ink, size);
        head(p, end, end - start, ink, size);
    };
    if (twoSlits) {
        const double dimensionX = slitX - 12.0;
        doubleArrow(QPointF(dimensionX, firstCenter), QPointF(dimensionX, secondCenter), t.amber, 4.0);
        mathText(p, QPointF(dimensionX - 3.0, firstCenter - openingHeight * 0.5 - 7.0),
                 QString("d=%1 mm").arg(QString::number(m_in.separationMm, 'g', 3)), t.canvasAmber, 8, Qt::AlignRight);
        const double widthX = slitX + 12.0;
        doubleArrow(QPointF(widthX, firstCenter - openingHeight * 0.5),
                    QPointF(widthX, firstCenter + openingHeight * 0.5), t.sage, 3.5);
    } else {
        const double widthX = slitX + 13.0;
        doubleArrow(QPointF(widthX, centerY - openingHeight * 0.5),
                    QPointF(widthX, centerY + openingHeight * 0.5), t.sage, 3.5);
        mathText(p, QPointF(slitX - 6.0, centerY - openingHeight * 0.5 - 18.0),
                 QString("a=%1 mm").arg(QString::number(widthMm, 'g', 3)), t.canvasText, 8, Qt::AlignRight);
    }

    // L has both a schematic dimension line and an actual screen displacement.
    const double dimensionY = a.bottom() - 29.0;
    doubleArrow(QPointF(slitX + 7.0, dimensionY), QPointF(screenRect.center().x(), dimensionY), t.text, 4.0);
    mathText(p, QPointF((slitX + screenRect.center().x()) * 0.5, dimensionY - 9.0),
             QString("L=%1 m").arg(QString::number(screenM, 'g', 3)), t.canvasText, 8, Qt::AlignHCenter);

    const double centralWidthMm = std::isfinite(firstMinimumM) ? 2.0 * firstMinimumM * 1e3
                                                               : std::numeric_limits<double>::quiet_NaN();
    QString footer;
    if (m_in.envelope && m_in.envelopeOnly)
        footer = QString("a=%1 mm · L=%2 m · sinc² only · d unused")
            .arg(QString::number(widthMm, 'g', 3), QString::number(screenM, 'g', 3));
    else if (twoSlits)
        footer = QString("a=%1 mm · d=%2 mm · central w=%3 mm")
            .arg(QString::number(widthMm, 'g', 3), QString::number(m_in.separationMm, 'g', 3),
                 QString::number(centralWidthMm, 'g', 3));
    else
        footer = QString("a=%1 mm · L=%2 m · central w=%3 mm")
            .arg(QString::number(widthMm, 'g', 3), QString::number(screenM, 'g', 3),
                 QString::number(centralWidthMm, 'g', 3));
    boundedText(p, QRectF(a.left() + 8.0, a.bottom() - 16.0, a.width() - 16.0, 14.0),
                QPointF(a.center().x(), a.bottom() - 8.0), footer, t.muted, 8, Qt::AlignHCenter);
}

void SingleSlitCanvas::updateDragCursor(const QPointF& point) {
    if (m_dragKind != 0) {
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (!m_screenRect.isEmpty() && m_screenRect.adjusted(-5.0, -4.0, 5.0, 4.0).contains(point)) {
        setCursor(Qt::OpenHandCursor);
        return;
    }
    const bool twoSlits = m_in.envelope && !m_in.envelopeOnly && !m_secondApertureRect.isEmpty();
    const double slitX = m_apertureRect.center().x();
    const double centerY = m_screenRect.center().y();
    if (twoSlits) {
        const QRectF separationHandle(slitX - 18.0, centerY - m_slitSeparationPx * 0.5 - 6.0,
                                      12.0, m_slitSeparationPx + 12.0);
        if (separationHandle.contains(point)) {
            setCursor(Qt::SizeVerCursor);
            return;
        }
    }
    const auto faceHit = [&](const QRectF& aperture) {
        return !aperture.isEmpty() && aperture.adjusted(-4.0, -3.0, 4.0, 3.0).contains(point);
    };
    const auto widthHandleHit = [&](double center) {
        const QRectF widthHandle(slitX + 7.0, center - m_apertureHeightPx * 0.5 - 5.0,
                                 12.0, m_apertureHeightPx + 10.0);
        return widthHandle.contains(point);
    };
    const auto widthEdgeHit = [&](const QRectF& aperture) {
        if (aperture.isEmpty()) return false;
        const QRectF topEdge(aperture.left() - 4.0, aperture.top() - 3.0, aperture.width() + 8.0, 6.0);
        const QRectF bottomEdge(aperture.left() - 4.0, aperture.bottom() - 3.0, aperture.width() + 8.0, 6.0);
        return topEdge.contains(point) || bottomEdge.contains(point);
    };
    const bool widthDragTarget = widthHandleHit(m_apertureRect.center().y()) ||
        widthEdgeHit(m_apertureRect) || widthEdgeHit(m_secondApertureRect) ||
        (!twoSlits && faceHit(m_apertureRect));
    if ((twoSlits && (faceHit(m_apertureRect) || faceHit(m_secondApertureRect))) || widthDragTarget) {
        setCursor(Qt::SizeVerCursor);
        return;
    }
    setCursor(Qt::ArrowCursor);
}

void SingleSlitCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && !m_screenRect.isEmpty() && m_screenMinCenterX < m_screenMaxCenterX) {
        const QPointF point = event->position();
        if (m_screenRect.adjusted(-5.0, -4.0, 5.0, 4.0).contains(point)) {
            m_dragKind = 1;
            m_dragPointerOffset = m_screenRect.center().x() - point.x();
            setCursor(Qt::ClosedHandCursor);
            event->accept();
            return;
        }

        const bool twoSlits = m_in.envelope && !m_in.envelopeOnly && !m_secondApertureRect.isEmpty();
        const double slitX = m_apertureRect.center().x();
        const double centerY = m_screenRect.center().y();
        const double firstCenter = m_apertureRect.center().y();
        const double secondCenter = m_secondApertureRect.center().y();
        const auto faceHit = [&](const QRectF& aperture) {
            return !aperture.isEmpty() && aperture.adjusted(-4.0, -3.0, 4.0, 3.0).contains(point);
        };
        const auto widthHandleHit = [&](double openingCenter) {
            const QRectF widthHandle(slitX + 7.0, openingCenter - m_apertureHeightPx * 0.5 - 5.0,
                                     12.0, m_apertureHeightPx + 10.0);
            return widthHandle.contains(point);
        };
        const auto widthEdgeHit = [&](const QRectF& aperture) {
            if (aperture.isEmpty()) return false;
            const QRectF topEdge(aperture.left() - 4.0, aperture.top() - 3.0, aperture.width() + 8.0, 6.0);
            const QRectF bottomEdge(aperture.left() - 4.0, aperture.bottom() - 3.0, aperture.width() + 8.0, 6.0);
            return topEdge.contains(point) || bottomEdge.contains(point);
        };

        if (twoSlits) {
            const QRectF separationHandle(slitX - 18.0, centerY - m_slitSeparationPx * 0.5 - 6.0,
                                          12.0, m_slitSeparationPx + 12.0);
            if (separationHandle.contains(point)) {
                const double upperCenter = centerY - m_slitSeparationPx * 0.5;
                const double lowerCenter = centerY + m_slitSeparationPx * 0.5;
                m_dragAnchorCenterY = centerY;
                m_dragAnchorY = std::fabs(point.y() - upperCenter) <= std::fabs(point.y() - lowerCenter)
                    ? upperCenter : lowerCenter;
                m_dragPointerOffset = m_dragAnchorY - point.y();
                m_dragKind = 2;
                setCursor(Qt::ClosedHandCursor);
                event->accept();
                return;
            }
        }

        const bool firstWidthHit = widthHandleHit(firstCenter) || widthEdgeHit(m_apertureRect);
        const bool secondWidthHit = widthEdgeHit(m_secondApertureRect);
        if (firstWidthHit || secondWidthHit || (!twoSlits && faceHit(m_apertureRect))) {
            const double openingCenter = secondWidthHit && !firstWidthHit ? secondCenter : firstCenter;
            m_dragAnchorCenterY = openingCenter;
            m_dragEdgeSide = point.y() < openingCenter ? -1.0 : 1.0;
            const double edgeY = openingCenter + m_dragEdgeSide * m_apertureHeightPx * 0.5;
            m_dragEdgeOffset = edgeY - point.y();
            m_dragKind = 3;
            setCursor(Qt::ClosedHandCursor);
            event->accept();
            return;
        }

        // Grabbing a slit face moves that slit; the other opening follows symmetrically around the centre.
        if (twoSlits && (faceHit(m_apertureRect) || faceHit(m_secondApertureRect))) {
            const double selectedCenter = faceHit(m_secondApertureRect) &&
                (!faceHit(m_apertureRect) || std::fabs(point.y() - secondCenter) < std::fabs(point.y() - firstCenter))
                ? secondCenter : firstCenter;
            const double upperCenter = centerY - m_slitSeparationPx * 0.5;
            const double lowerCenter = centerY + m_slitSeparationPx * 0.5;
            m_dragAnchorCenterY = centerY;
            m_dragAnchorY = std::fabs(selectedCenter - upperCenter) < 1e-6 ? upperCenter : lowerCenter;
            m_dragPointerOffset = m_dragAnchorY - point.y();
            m_dragKind = 2;
            setCursor(Qt::ClosedHandCursor);
            event->accept();
            return;
        }
    }
    GridCanvas::mousePressEvent(event);
}

void SingleSlitCanvas::mouseMoveEvent(QMouseEvent* event) {
    const QPointF point = event->position();
    if (m_dragKind == 1) {
        const double centerX = std::clamp(point.x() + m_dragPointerOffset, m_screenMinCenterX, m_screenMaxCenterX);
        const double fraction = (centerX - m_screenMinCenterX) / (m_screenMaxCenterX - m_screenMinCenterX);
        const double distance = 0.05 * std::pow(10.0 / 0.05, fraction);
        emit screenDistanceChanged(distance);
        event->accept();
        return;
    }
    if (m_dragKind == 2) {
        const double slitCenter = point.y() + m_dragPointerOffset;
        const double separationPx = std::clamp(2.0 * std::fabs(slitCenter - m_dragAnchorCenterY), 12.0, 56.0);
        const double fraction = (separationPx - 12.0) / 44.0;
        const double separationMm = 0.01 * std::pow(5.0 / 0.01, fraction);
        emit slitSeparationChanged(separationMm);
        event->accept();
        return;
    }
    if (m_dragKind == 3) {
        const double draggedEdge = point.y() + m_dragEdgeOffset;
        const double openingPx = std::clamp(2.0 * m_dragEdgeSide * (draggedEdge - m_dragAnchorCenterY), 7.0, 36.0);
        const double fraction = (openingPx - 7.0) / 29.0;
        const double widthMm = 0.01 * std::pow(0.5 / 0.01, fraction);
        emit slitWidthChanged(widthMm);
        event->accept();
        return;
    }
    updateDragCursor(point);
    GridCanvas::mouseMoveEvent(event);
}

void SingleSlitCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_dragKind != 0) {
        m_dragKind = 0;
        updateDragCursor(event->position());
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

void PolarizationCanvas::startSimulation() {
    m_simulationRunning = true;
    if (!m_animation || !isVisible()) return;
    if (m_animation->state() == QAbstractAnimation::Paused) m_animation->resume();
    else if (m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void PolarizationCanvas::stopSimulation() {
    m_simulationRunning = false;
    if (m_animation) m_animation->stop();
    update();
}

void PolarizationCanvas::showEvent(QShowEvent* event) {
    GridCanvas::showEvent(event);
    if (m_simulationRunning) startSimulation();
}

void PolarizationCanvas::hideEvent(QHideEvent* event) {
    if (m_animation && m_animation->state() == QAbstractAnimation::Running) m_animation->pause();
    GridCanvas::hideEvent(event);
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
    // The Malus page uses the full central diagram: three enlarged, evenly spaced polarizers
    // centered vertically, with their handles and captions kept on the same responsive geometry.
    const double i1 = m_in.unpolarized ? m_in.incidentIntensity / 2 : m_in.incidentIntensity;
    const double mid = m_in.middleAngleDeg * std::numbers::pi / 180;
    double i2 = i1 * std::pow(std::cos(mid), 2);
    // Wave plate between P1 and the middle polarizer: its Jones matrix turns P1's linear output
    // into the plate field, and the middle polarizer projects that field, so I2 follows the plate
    // state instead of plain cos^2(theta2). The same field draws the ellipse below.
    const bool hasPlate = m_in.wavePlate == 1 || m_in.wavePlate == 2;
    std::complex<double> plateEx{0.0, 0.0}, plateEy{0.0, 0.0};
    const double plateAng = m_in.plateAxisDeg * std::numbers::pi / 180;
    if (hasPlate) {
        const double gamma = m_in.wavePlate == 1 ? std::numbers::pi / 2 : std::numbers::pi;
        const double cs = std::cos(plateAng), sn = std::sin(plateAng);
        const std::complex<double> fast = std::polar(1.0, gamma / 2), slow = std::polar(1.0, -gamma / 2);
        plateEx = fast * (cs * cs) + slow * (sn * sn);
        plateEy = cs * sn * (fast - slow);
        i2 = i1 * std::norm(std::cos(mid) * plateEx + std::sin(mid) * plateEy);
    }
    const double ang = m_in.angleDeg * std::numbers::pi / 180;
    const double iOut = i2 * std::pow(std::cos(ang - mid), 2);
    const double iOutDisp = iOut < 1e-12 ? 0.0 : iOut;
    const double i2Disp = i2 < 1e-12 ? 0.0 : i2;
    const double cy = a.top() + a.height() * 0.50;
    const double axisLength = polarizerAxisHalfLength();
    const double bodyHalfWidth = std::max(20.0, axisLength * 0.52);
    const QPointF p1 = polarizerCenter(0.22);
    const QPointF pM = polarizerCenter(0.50);
    const QPointF p2 = polarizerCenter(0.78);

    text(p, QPointF(a.center().x(), a.top() + 18), "A / MALUS · AXIS ROTATION", t.amber, 10, Qt::AlignHCenter, true);
    text(p, QPointF(a.left() + 12, a.top() + 36),
         QString("Iin = ") + num(m_in.incidentIntensity, 4) + " W/m² · " +
             (m_in.unpolarized ? QStringLiteral("unpolarized") : QStringLiteral("polarized")),
         t.muted, 8);

    const double readingY = cy - axisLength - 16.0;
    text(p, QPointF(p1.x(), readingY), QString("I₁ = ") + num(i1, 4) + " W/m²", t.muted, 8, Qt::AlignHCenter);
    text(p, QPointF(pM.x(), readingY), QString("I₂ = ") + num(i2Disp, 4) + " W/m²", t.muted, 8, Qt::AlignHCenter);
    text(p, QPointF(p2.x(), readingY), QString("Iout = ") + num(iOutDisp, 5) + " W/m²", t.amber, 8, Qt::AlignHCenter);

    ray(p, QPointF(a.left() + 10, cy), p1 - QPointF(bodyHalfWidth + 6, 0), t.sage, 2.0);
    ray(p, p1 + QPointF(bodyHalfWidth + 6, 0), pM - QPointF(bodyHalfWidth + 6, 0), t.sage, 2.0);
    ray(p, pM + QPointF(bodyHalfWidth + 6, 0), p2 - QPointF(bodyHalfWidth + 6, 0), t.sage, 2.0);
    ray(p, p2 + QPointF(bodyHalfWidth + 6, 0), QPointF(a.right() - 10, cy), t.amber, 2.0);
    // Travelling pulses ride the beam while the simulation runs; each segment's pulse size and
    // brightness follow that segment's intensity, so rotating the analyzer visibly starves the
    // output beam in step with the controls and the I1/I2/Iout readings above.
    {
        const double phase = canvasAnimationPhase();
        const double iRef = std::max({m_in.incidentIntensity, i1, i2, iOut, 1e-30});
        struct Segment { QPointF from, to; double intensity; QColor color; };
        const Segment segments[] = {
            {QPointF(a.left() + 10, cy), p1 - QPointF(bodyHalfWidth + 6, 0), m_in.incidentIntensity, t.sage},
            {p1 + QPointF(bodyHalfWidth + 6, 0), pM - QPointF(bodyHalfWidth + 6, 0), i1, t.sage},
            {pM + QPointF(bodyHalfWidth + 6, 0), p2 - QPointF(bodyHalfWidth + 6, 0), i2, t.sage},
            {p2 + QPointF(bodyHalfWidth + 6, 0), QPointF(a.right() - 10, cy), iOut, t.amber},
        };
        for (const Segment& segment : segments) {
            const double level = std::clamp(segment.intensity / iRef, 0.0, 1.0);
            if (level < 0.01) continue;
            for (int k = 0; k < 3; ++k) {
                const double frac = std::fmod(phase + k / 3.0, 1.0);
                const QPointF at = segment.from + (segment.to - segment.from) * frac;
                QColor glow = segment.color;
                glow.setAlpha(qRound(70 + 170 * level));
                p.setPen(Qt::NoPen);
                p.setBrush(glow);
                const double pulseRadius = 2.0 + 2.5 * level;
                p.drawEllipse(at, pulseRadius, pulseRadius);
            }
        }
    }

    const auto drawPolarizer = [&](const QPointF& center, double angle, const QColor& color) {
        const QPointF axis(std::sin(angle) * axisLength, std::cos(angle) * axisLength);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(color, 2.0));
        p.drawEllipse(center, bodyHalfWidth, axisLength * 1.08);
        p.drawLine(center - axis, center + axis);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(center - axis, 4.0, 4.0);
    };
    drawPolarizer(p1, 0.0, t.sage);
    drawPolarizer(pM, mid, t.sage);
    drawPolarizer(p2, ang, t.amber);

    if (hasPlate) {
        const QPointF plateC((p1.x() + pM.x()) / 2, cy);
        const double plateHalfH = axisLength * 0.92;
        QColor plateFill = t.canvas; plateFill.setAlpha(230);
        p.setPen(QPen(t.blue, 1.6)); p.setBrush(plateFill);
        p.drawRoundedRect(QRectF(plateC.x() - 9.0, cy - plateHalfH, 18.0, plateHalfH * 2), 3, 3);
        const QPointF tickDir(std::sin(plateAng), std::cos(plateAng));
        p.setPen(QPen(t.blue, 2.0));
        p.drawLine(plateC - tickDir * plateHalfH * 0.78, plateC + tickDir * plateHalfH * 0.78);
        // Polarization ellipse of the plate output (Stokes semi-axes), above the beam midpoint.
        const double exN = std::norm(plateEx), eyN = std::norm(plateEy);
        const double s1 = exN - eyN;
        const double s2 = 2.0 * (plateEx.real() * plateEy.real() + plateEx.imag() * plateEy.imag());
        const double s0 = exN + eyN;
        const double linearPart = std::hypot(s1, s2);
        const double ratio = s0 > 0 ? std::sqrt(std::max(0.0, (s0 - linearPart) / 2) / std::max(1e-30, (s0 + linearPart) / 2)) : 0.0;
        const double azimuth = 0.5 * std::atan2(s2, s1);
        p.save();
        p.translate(QPointF(plateC.x(), readingY));
        p.rotate(std::atan2(-std::cos(azimuth), std::sin(azimuth)) * 180 / std::numbers::pi);
        p.setPen(QPen(t.sage, 1.4)); p.setBrush(Qt::NoBrush);
        p.drawEllipse(QRectF(-15.0, -15.0 * ratio, 30.0, 30.0 * ratio));
        p.restore();
        const QString stateWord = ratio < 1e-6 ? QStringLiteral("linear")
                                  : (ratio > 1.0 - 1e-6 ? QStringLiteral("circular") : QStringLiteral("elliptical"));
        text(p, QPointF(plateC.x(), cy + axisLength + 17),
             QString(m_in.wavePlate == 1 ? QStringLiteral("QWP") : QStringLiteral("HWP")) + QStringLiteral(" \u00b7 ") +
                 LanguageManager::instance().text(stateWord),
             t.blue, 8, Qt::AlignHCenter, true);
    }

    if (m_in.unpolarized) {
        p.setPen(QPen(t.muted, 1.3));
        const double starX = (a.left() + p1.x() - bodyHalfWidth) * 0.5;
        for (double direction : {0.0, 0.8, 1.6, 2.4, 3.1}) {
            const QPointF delta(std::cos(direction) * 7.0, std::sin(direction) * 7.0);
            p.drawLine(QPointF(starX, cy) - delta, QPointF(starX, cy) + delta);
        }
    }

    text(p, p1 + QPointF(0, axisLength + 17), "P₁ axis 0°", t.muted, 8, Qt::AlignHCenter);
    text(p, pM + QPointF(0, axisLength + 17), QString("P₂ · θ₂ = ") + num(m_in.middleAngleDeg, 3) + "°",
         t.muted, 8, Qt::AlignHCenter);
    text(p, p2 + QPointF(0, axisLength + 17), QString("Analyzer · θ = ") + num(m_in.angleDeg, 3) + "°",
         t.muted, 8, Qt::AlignHCenter);
    text(p, QPointF(a.center().x(), a.bottom() - 32),
         QString("Iout = I₂ cos²(θ − θ₂)"), t.text, 9, Qt::AlignHCenter, true);
}

QPointF PolarizationCanvas::polarizerCenter(double fraction) const {
    const QRectF a(rect());
    return QPointF(a.left() + a.width() * fraction, a.top() + a.height() * 0.50);
}

double PolarizationCanvas::polarizerAxisHalfLength() const {
    const QRectF a(rect());
    // The Malus schematic is a horizontal row inside a tall compact canvas. Let the polarizers
    // grow with the available height while keeping clear space at both canvas edges: the body
    // ellipse reaches 1.08x this length past the centre, so 0.20 of the height leaves the
    // artwork inside the middle three-fifths even in the compact Diagram tab.
    return std::clamp(std::min(a.height() * 0.20, a.width() * 0.16), 32.0, 100.0);
}

bool PolarizationCanvas::isNearAxis(const QPointF& point, const QPointF& center, double angleDeg) const {
    const double r = angleDeg * kDeg;
    const double axisLength = polarizerAxisHalfLength();
    const QPointF dir(std::sin(r) * axisLength, std::cos(r) * axisLength);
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
    const bool near = isNearAxis(point, polarizerCenter(0.50), m_in.middleAngleDeg)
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
        const QPointF cM = polarizerCenter(0.50), cA = polarizerCenter(0.78);
        // Grab whichever axis is nearer the pointer when both are within reach (crossed axes overlap).
        const double rM = m_in.middleAngleDeg * kDeg, rA = m_in.angleDeg * kDeg;
        const double axisLength = polarizerAxisHalfLength();
        const double dM = distanceToSegment(pos, cM - QPointF(std::sin(rM) * axisLength, std::cos(rM) * axisLength),
                                                   cM + QPointF(std::sin(rM) * axisLength, std::cos(rM) * axisLength));
        const double dA = distanceToSegment(pos, cA - QPointF(std::sin(rA) * axisLength, std::cos(rA) * axisLength),
                                                   cA + QPointF(std::sin(rA) * axisLength, std::cos(rA) * axisLength));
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
        emit middleAngleChanged(axisAngleFromPoint(event->position(), polarizerCenter(0.50)));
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
ThickLensCanvas::ThickLensCanvas(QWidget* parent) : GridCanvas(parent) {
    setMinimumSize(220, 230);
    setMouseTracking(true);
    setCursor(Qt::OpenHandCursor);
    setFocusPolicy(Qt::ClickFocus);
    setAccessibleName("Thick-lens object-distance handle");
    setAccessibleDescription("Drag the object arrow horizontally to change object distance dₒ; drag elsewhere to pan, use the wheel or the '+' and '-' keys to zoom, and double-click to reset.");
    setToolTip("Drag the object arrow horizontally to change dₒ. Drag elsewhere to pan; wheel or '+'/'-' to zoom; double-click to reset.");
    m_animation = new QVariantAnimation(this);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setDuration(1400);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_animationPhase = std::clamp(value.toDouble(), 0.0, 1.0);
        update();
    });
}

bool ThickLensCanvas::simulationRunning() const {
    return m_animation && m_animation->state() == QAbstractAnimation::Running;
}

void ThickLensCanvas::startSimulation() {
    m_hasStarted = true;
    if (m_animation && m_animation->state() == QAbstractAnimation::Stopped) m_animation->start();
}

void ThickLensCanvas::stopSimulation() {
    if (m_animation) m_animation->stop();
    update();
}

void ThickLensCanvas::resetSimulation() {
    stopSimulation();
    m_hasStarted = false;
    m_animationPhase = 0.0;
    update();
}

double ThickLensCanvas::objectDistancePixelsPerCm() const {
    if (m_in.spectrum) return 0.0;
    const TL::Result r = TL::analyse(m_in);
    if (!r.valid) return 0.0;
    const QRectF area(rect());
    const double extent = thickLensDiagramExtent(m_in, r);
    const double scale = (area.width() / 2.0 - 40.0) / extent;
    return scale * m_zoom;
}

QPointF ThickLensCanvas::objectDistanceHandlePosition() const {
    if (objectDistancePixelsPerCm() <= 0.0) return QPointF(-1.0, -1.0);
    const TL::Result r = TL::analyse(m_in);
    const QRectF area(rect());
    const QPointF centre = area.center();
    const double extent = thickLensDiagramExtent(m_in, r);
    const double scale = (area.width() / 2.0 - 40.0) / extent;
    const double thicknessPx = std::max(26.0, m_in.thickness * scale);
    const double vertexX = area.center().x() - thicknessPx / 2.0;
    const double axisY = area.top() + area.height() * 0.48;
    const double halfDiameter = std::min(area.height() * 0.18, 96.0);
    const double objectX = vertexX - m_in.objectDistance * scale;
    const QPointF diagramTip(objectX, axisY - halfDiameter * 0.55);
    return centre + m_pan + (diagramTip - centre) * m_zoom;
}

QRectF ThickLensCanvas::objectDistanceHandleRect() const {
    const QPointF tip = objectDistanceHandlePosition();
    const TL::Result r = TL::analyse(m_in);
    if (objectDistancePixelsPerCm() <= 0.0 || tip.x() < 0.0 || !r.valid) return {};
    const QRectF area(rect());
    const QPointF centre = area.center();
    const double axisY = area.top() + area.height() * 0.48;
    const double baseY = centre.y() + m_pan.y() + (axisY - centre.y()) * m_zoom;
    return QRectF(QPointF(tip.x() - 11.0, tip.y() - 10.0),
                  QPointF(tip.x() + 11.0, baseY + 10.0)).normalized();
}

void ThickLensCanvas::paintDiagram(QPainter& p, const QRectF& a) {
    const Theme& t = th();
    p.save();
    const QPointF centre = a.center();
    p.translate(centre + m_pan);
    p.scale(m_zoom, m_zoom);
    p.translate(-centre);
    ThickLensInput in = m_in;
    const TL::Result r = TL::analyse(in);
    const double axisY = a.top() + a.height() * 0.48;
    p.setPen(QPen(t.dim, 1));
    p.drawLine(QPointF(20, axisY), QPointF(a.right() - 20, axisY));
    if (!r.valid) {
        p.restore();
        text(p, QPointF(a.center().x(), a.center().y() - 8), "Element not usable", t.error, 11, Qt::AlignHCenter);
        if (!r.error.empty()) text(p, QPointF(a.center().x(), a.center().y() + 12), QString::fromStdString(r.error), t.muted, 9, Qt::AlignHCenter);
        return;
    }

    // Frame the element itself and, outside the Spectrum tab, the entered object/image pair.
    // The additive object span leaves dₒ's arrow responsive instead of letting auto-fit cancel
    // its horizontal movement when the object distance is the largest value in the frame.
    const double extent = thickLensDiagramExtent(in, r);
    const double sc = (a.width() / 2 - 40) / extent;
    // the lens body is drawn at least 26 px thick so a thin element is still visible
    const double tPx = std::max(26.0, in.thickness * sc);
    const double v1x = a.center().x() - tPx / 2;                        // front vertex
    const double v2x = v1x + tPx;
    const double sag = std::min(a.height() * 0.30, 26.0);               // how strongly the surfaces curve on screen

    // ---- glass body: two arcs (a biconvex lens bulges outwards, a biconcave one pinches in).
    // A flat surface (|R| beyond the elementName threshold) stays flat, and the bulge shrinks as
    // the radius grows, like a real sagitta - the drawing follows the same signs the maths uses.
    const double halfD = std::min(a.height() * 0.18, 96.0);
    QPainterPath body;
    const auto bulge = [&](double x, double radius) {
        if (std::fabs(radius) > TL::kFlatRadiusThresholdCm) return QPointF(x, 0); // plane-like surface sentinel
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
    struct AxialTick { double x; QString label; QColor color; };
    std::vector<AxialTick> axialTicks;
    const auto tick = [&](double x, const QString& label, const QColor& c, bool dashed) {
        p.setPen(QPen(c, dashed ? 1 : 1.4, dashed ? Qt::DashLine : Qt::DotLine));
        p.drawLine(QPointF(x, axisY - halfD - 10), QPointF(x, axisY + halfD + 10));
        axialTicks.push_back({x, label, c});
    };
    tick(v1x, "V₁", t.muted, false);
    tick(v2x, "V₂", t.muted, false);
    tick(v1x + r.h1 * sc, "H₁", t.amber, true);
    tick(v2x + r.h2 * sc, "H₂", t.amber, true);
    tick(v1x + r.frontFocal * sc, "F", t.sage, false);
    tick(v2x + r.backFocal * sc, "F′", t.sage, false);
    std::sort(axialTicks.begin(), axialTicks.end(), [](const AxialTick& lhs, const AxialTick& rhs) {
        return lhs.x < rhs.x;
    });
    const QFontMetricsF tickMetrics(monoFont(9));
    std::vector<double> rowRightEdges(3, -std::numeric_limits<double>::infinity());
    for (const AxialTick& mark : axialTicks) {
        if (mark.x < a.left() + 4.0 || mark.x > a.right() - 4.0) continue;
        const double labelWidth = tickMetrics.horizontalAdvance(mark.label);
        const double labelLeft = std::clamp(mark.x - labelWidth / 2.0,
                                            a.left() + 4.0, a.right() - labelWidth - 4.0);
        int row = 0;
        while (row < 2 && labelLeft < rowRightEdges[static_cast<size_t>(row)] + 4.0) ++row;
        rowRightEdges[static_cast<size_t>(row)] = labelLeft + labelWidth;
        text(p, QPointF(labelLeft + labelWidth / 2.0,
                        axisY + halfD + 12.0 + row * 11.0), mark.label,
             mark.color, 9, Qt::AlignHCenter);
    }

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
    if (!in.spectrum && r.valid) {
        const double objX = v1x - in.objectDistance * sc;
        const double objH = halfD * 0.55;
        const QPointF objTip(objX, axisY - objH);
        p.setPen(QPen(t.text, 1.6));
        p.drawLine(QPointF(objX, axisY), objTip);
        head(p, objTip, QPointF(0, -1), t.text, 8);
        p.setPen(QPen(t.canvas, 1.0)); p.setBrush(t.canvasAmber); p.drawEllipse(objTip, 3.5, 3.5);
        text(p, QPointF(objX, axisY + 15), QString("dₒ = %1 cm").arg(num(in.objectDistance, 1)), t.text, 8, Qt::AlignHCenter);
        if (r.atInfinity) {
            // The object remains finite and draggable at the front focus, although its image is at ∞.
            text(p, QPointF(a.right() - 20, axisY + 15), "dᵢ → ∞", t.sage, 9, Qt::AlignRight);
        } else {
            const double imgX = v2x + r.h2 * sc + r.imageFromH2 * sc;
            const double imgH = std::clamp(std::fabs(r.magnification) * objH, halfD * 0.18, halfD * 0.95);
            const QPointF imgTip(imgX, axisY + (r.magnification < 0 ? imgH : -imgH));
            ray(p, objTip, imgTip, t.sage, 1.1, -1);
            p.setPen(QPen(r.real ? t.sage : t.dim, 1.6, r.real ? Qt::SolidLine : Qt::DashLine));
            p.drawLine(QPointF(imgX, axisY), imgTip);
            head(p, imgTip, QPointF(0, r.magnification < 0 ? 1 : -1), r.real ? t.sage : t.dim, 8);
            text(p, QPointF(imgX, r.magnification < 0 ? imgTip.y() + 14 : axisY + 15),
                 QString("dᵢ = %1 cm").arg(num(r.imageFromH2, 1)), r.real ? t.sage : t.dim, 8, Qt::AlignHCenter);
        }
    }

    p.restore(); // keep the heading, scale cue, and readout fixed while the optical construction pans/zooms

    const int detailSize = a.width() < 420.0 ? 7 : 8;
    const QString heading = in.spectrum ? QStringLiteral("THICK LENS · SPECTRUM")
                                        : QStringLiteral("THICK LENS · PRINCIPAL PLANES");
    const QString element = QString::fromStdString(r.element).toUpper();
    if (a.width() < 420.0) {
        text(p, QPointF(a.center().x(), a.top() + 13), heading, t.amber, 9, Qt::AlignHCenter);
        text(p, QPointF(a.center().x(), a.top() + 27), element, t.amber, 8, Qt::AlignHCenter);
        text(p, QPointF(a.center().x(), a.top() + 40), "AXIAL POSITIONS IN cm · BODY SCHEMATIC", t.muted, 7, Qt::AlignHCenter);
    } else {
        text(p, QPointF(a.left() + 16, a.top() + 18), heading, t.amber, 10);
        text(p, QPointF(a.right() - 16, a.top() + 18), element, t.amber, 9, Qt::AlignRight);
        text(p, QPointF(a.center().x(), a.top() + 34), "AXIAL DISTANCES IN cm", t.muted, 8, Qt::AlignHCenter);
    }
    if (in.spectrum) {
        const TL::GlassCurve glassCurve = TL::glassFor(in.n);
        const auto focalAt = [&](double nm) {
            ThickLensInput s = in;
            s.n = TL::cauchyIndex(glassCurve.a, glassCurve.b, nm);
            const TL::Result rs = TL::analyse(s);
            return rs.valid ? rs.focalLength : 0.0;
        };
        const QString colourFocus = QString("f(486 nm) = %1 · f(656 nm) = %2 cm")
            .arg(num(focalAt(486.1), 2), num(focalAt(656.3), 2));
        const QString aperture = QString("t = %1 cm · D = %2 cm")
            .arg(num(in.thickness, 2), num(in.diameter, 2));
        const Qt::Alignment alignment = a.width() < 420.0 ? Qt::AlignHCenter : Qt::AlignLeft;
        const double x = alignment == Qt::AlignHCenter ? a.center().x() : a.left() + 16;
        text(p, QPointF(x, a.bottom() - 34), colourFocus, t.muted, detailSize, alignment);
        text(p, QPointF(x, a.bottom() - 18), aperture, t.muted, detailSize, alignment);
    } else {
        const QString focal = QString("f = %1 cm · BFL = %2 cm")
            .arg(num(r.focalLength, 2), num(r.backFocal, 2));
        const QString aperture = a.width() < 420.0
            ? QString("D = %1 cm · h = %2 cm · ΔSA = %3 cm")
                  .arg(num(in.diameter, 2), num(h, 2), num(r.longitudinalSa, 2))
            : QString("t = %1 cm · D = %2 cm · ΔSA = %3 cm · %4")
                  .arg(num(in.thickness, 2), num(in.diameter, 2), num(r.longitudinalSa, 2), QString::fromStdString(r.saClass));
        const Qt::Alignment alignment = a.width() < 420.0 ? Qt::AlignHCenter : Qt::AlignLeft;
        const double x = alignment == Qt::AlignHCenter ? a.center().x() : a.left() + 16;
        text(p, QPointF(x, a.bottom() - 34), focal, t.muted, detailSize, alignment);
        text(p, QPointF(x, a.bottom() - 18), aperture, t.muted, detailSize, alignment);
        if (r.converging && a.width() >= 600.0)
            text(p, QPointF(a.right() - 16, a.bottom() - 18),
                 QString("h = %1 cm · marginal vs paraxial").arg(num(h, 2)), t.dim, 8, Qt::AlignRight);
    }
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
        if (objectDistanceHandleRect().contains(event->position())) {
            m_draggingObject = true;
            m_dragObjectStartPosition = objectDistanceHandlePosition();
            m_dragObjectStartDistance = m_in.objectDistance;
            m_dragObjectPixelsPerCm = std::max(1e-6, objectDistancePixelsPerCm());
            m_dragObjectPointerOffsetX = event->position().x() - m_dragObjectStartPosition.x();
            grabMouse();
            setCursor(Qt::SizeHorCursor);
            event->accept();
            return;
        }
        m_panning = true;
        m_lastPanPoint = event->position();
        grabMouse();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    GridCanvas::mousePressEvent(event);
}

void ThickLensCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (m_draggingObject) {
        const double draggedTipX = event->position().x() - m_dragObjectPointerOffsetX;
        const double distance = m_dragObjectStartDistance -
            (draggedTipX - m_dragObjectStartPosition.x()) / m_dragObjectPixelsPerCm;
        emit objectDistanceChanged(std::clamp(distance, 0.1, 200.0));
        event->accept();
        return;
    }
    if (m_panning) {
        m_pan += event->position() - m_lastPanPoint;
        m_lastPanPoint = event->position();
        update();
        event->accept();
        return;
    }
    setCursor(objectDistanceHandleRect().contains(event->position()) ? Qt::SizeHorCursor : Qt::OpenHandCursor);
    GridCanvas::mouseMoveEvent(event);
}

void ThickLensCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_draggingObject) {
        m_draggingObject = false;
        releaseMouse();
        setCursor(objectDistanceHandleRect().contains(event->position()) ? Qt::SizeHorCursor : Qt::OpenHandCursor);
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && m_panning) {
        m_panning = false;
        m_lastPanPoint = {};
        releaseMouse();
        setCursor(Qt::OpenHandCursor);
        event->accept();
        return;
    }
    GridCanvas::mouseReleaseEvent(event);
}

void ThickLensCanvas::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        if (m_draggingObject || m_panning) releaseMouse();
        m_draggingObject = false;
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

void ThickLensCanvas::keyPressEvent(QKeyEvent* event) {
    double factor = 1.0;
    if (event->key() == Qt::Key_Plus || event->key() == Qt::Key_Equal || event->text() == QStringLiteral("+"))
        factor = 1.2;
    else if (event->key() == Qt::Key_Minus || event->text() == QStringLiteral("-"))
        factor = 1.0 / 1.2;
    else {
        GridCanvas::keyPressEvent(event);
        return;
    }
    m_zoom = std::clamp(m_zoom * factor, 0.5, 4.0);
    update();
    event->accept();
}

bool ThickLensCanvas::event(QEvent* event) {
    if (event->type() == QEvent::UngrabMouse && (m_panning || m_draggingObject)) {
        m_panning = false;
        m_draggingObject = false;
        m_lastPanPoint = {};
        setCursor(Qt::OpenHandCursor);
    }
    return GridCanvas::event(event);
}

} // namespace phy104
