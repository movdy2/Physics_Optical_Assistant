#include "SphericalRefractionPage.h"

#include "Components.h"
#include "FieldIds.h"
#include "Plots.h"
#include "ThemeManager.h"

#include <QPainter>
#include <QPainterPath>
#include <QSlider>
#include <algorithm>
#include <cmath>

namespace phy104 {
namespace SR = SphericalRefraction;
namespace ER = ExperimentReports;

// A conceptual surface, deliberately not a ray construction or a scale drawing. It does not
// imply that marginal rays at arbitrary angles satisfy the paraxial imaging equation.
class SphericalSurfaceCanvas : public GridCanvas {
public:
    explicit SphericalSurfaceCanvas(QWidget* parent = nullptr) : GridCanvas(parent) {
        setAccessibleName("Spherical refracting interface, illustrative schematic");
        setProperty("accessibleNameSourceKey", QStringLiteral("Spherical refracting interface, illustrative schematic"));
    }
    void setInput(const SR::Input& input) { m_input = input; update(); }
protected:
    void paintDiagram(QPainter& painter, const QRectF& area) override {
        const Theme& theme = ThemeManager::instance().theme();
        const double x = area.center().x(), y = area.center().y();
        const double halfHeight = std::min(area.height() * 0.32, 100.0);
        const double bend = std::min(area.width() * 0.12, 36.0) * (m_input.radius > 0 ? -1.0 : 1.0);
        painter.setPen(QPen(theme.canvasTick, 1, Qt::DashLine));
        painter.drawLine(QPointF(area.left() + 15, y), QPointF(area.right() - 15, y));
        QPainterPath surface;
        surface.moveTo(x - bend, y - halfHeight);
        surface.quadTo(x + bend, y, x - bend, y + halfHeight);
        painter.setPen(QPen(theme.canvasAmber, 3));
        painter.drawPath(surface);
        painter.setPen(theme.canvasText);
        painter.drawText(QRectF(area.left() + 5, y - halfHeight - 40, area.width() * 0.4, 30),
                         Qt::AlignCenter, QStringLiteral("n₁ = %1").arg(m_input.incidentIndex, 0, 'g', 5));
        painter.drawText(QRectF(area.right() - area.width() * 0.4 - 5, y - halfHeight - 40, area.width() * 0.4, 30),
                         Qt::AlignCenter, QStringLiteral("n₂ = %1").arg(m_input.transmittedIndex, 0, 'g', 5));
        painter.drawText(QRectF(area.left(), y + halfHeight + 10, area.width(), 25), Qt::AlignCenter,
                         QStringLiteral("R = %1 m").arg(m_input.radius, 0, 'g', 5));
    }
private:
    SR::Input m_input;
};

SphericalRefractionPage::SphericalRefractionPage(AppContext* context, QWidget* parent)
    : ModelPage("Spherical Surface Refraction", "Paraxial imaging at a single curved interface",
                "Spherical Surface Refraction", context, parent) {
    m_n1 = addField(QString::fromLatin1(FieldIds::refractiveIndex1), "Incident refractive index · n₁", "", 1.0, 4);
    m_n2 = addField(QString::fromLatin1(FieldIds::refractiveIndex2), "Transmitted refractive index · n₂", "", 1.5, 4);
    m_radius = addField(QString::fromLatin1(FieldIds::radiusOfCurvature), "Signed radius · R", "m", 0.1, 4, true);
    m_object = addField(QString::fromLatin1(FieldIds::objectDistance), "Object distance · s", "m", 0.3, 4, true);
    // The shared R slider was designed for positive Newton-ring radii. This surface also has
    // negative radii. The shared s slider uses centimetre-sized steps, unsuitable in metres.
    if (auto* slider = m_radius->findChild<QSlider*>("unitSlider")) slider->setRange(-10000, 10000);
    if (auto* slider = m_object->findChild<QSlider*>("unitSlider")) slider->hide();
    m_canvas = new SphericalSurfaceCanvas;
    build("Spherical interface · schematic", m_canvas, "Image distance vs object distance",
          "Paraxial approximation: small angles only. Positive R places the centre on the outgoing side; positive s denotes a real object.");
    reset();
}

SR::Input SphericalRefractionPage::input() const {
    return {m_n1->value(), m_n2->value(), m_radius->value(), m_object->value()};
}
ModelReport SphericalRefractionPage::compute(const ReportContext& ctx) {
    const auto in = input();
    ModelReport model;
    model.report = ER::sphericalRefraction(in, ctx);
    if (model.report.paused) return model;
    model.report.notices.push_back({"Paraxial approximation", "Small angles only. The interface is illustrative; dimensions are not literal.", false});
    ChartData& chart = model.chart;
    chart.xLabel = "Object distance s (m)";
    chart.yLabel = "Image distance s′ (m)";
    chart.legend = "Image distance";
    // Keep chart arithmetic finite for extreme but otherwise valid numerical inputs.
    const double magnitude = std::abs(in.objectDistance);
    if (magnitude < 1e-8 || magnitude > 1e6) {
        model.report.notices.push_back({"Chart unavailable", "Use an object distance between 10⁻⁸ m and 10⁶ m in magnitude to display a sweep.", false});
        return model;
    }
    chart.xMin = in.objectDistance > 0 ? magnitude * 0.25 : -magnitude * 3.0;
    chart.xMax = in.objectDistance > 0 ? magnitude * 3.0 : -magnitude * 0.25;
    const auto segments = ER::sphericalRefractionSweep(in, chart.xMin, chart.xMax);
    double yLimit = std::max(1.0, magnitude * 10.0);
    const auto current = SR::analyse(in);
    if (current.status == SR::Status::Image)
        yLimit = std::max(yLimit, std::min(std::abs(current.imageDistance) * 1.1, 1e7));
    yLimit = std::min(yLimit, 1e7);
    chart.yMin = -yLimit; chart.yMax = yLimit;
    for (std::size_t i = 0; i < segments.size() && i < 2; ++i) {
        auto& curve = i == 0 ? chart.curve : chart.curve2;
        for (const auto& row : segments[i].rows)
            if (std::abs(row[1]) <= yLimit) curve.emplace_back(row[0], row[1]);
    }
    if (current.status == SR::Status::Image && std::abs(current.imageDistance) <= yLimit)
        chart.marker.emplace_back(in.objectDistance, current.imageDistance);
    return model;
}
void SphericalRefractionPage::updateCanvas() { m_canvas->setInput(input()); }
void SphericalRefractionPage::resetFields() {
    m_n1->setValue(1.0, 4); m_n2->setValue(1.5, 4);
    m_radius->setValue(0.1, 4); m_object->setValue(0.3, 4);
}
QString SphericalRefractionPage::runDescription() const {
    return QStringLiteral("n₁ = %1 · n₂ = %2 · R = %3 m · s = %4 m")
        .arg(m_n1->text(), m_n2->text(), m_radius->text(), m_object->text());
}
DataSeries SphericalRefractionPage::exportSeries(const ModelReport& model) const {
    const double magnitude = std::abs(input().objectDistance);
    if (magnitude < 1e-8 || magnitude > 1e6)
        return ER::sphericalRefractionExport(input(), 0.0, 0.0);
    return ER::sphericalRefractionExport(input(), model.chart.xMin, model.chart.xMax);
}
} // namespace phy104
