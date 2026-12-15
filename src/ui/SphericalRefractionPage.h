#pragma once

#include "ModelExperimentPages.h"
#include "SphericalRefraction.h"

namespace phy104 {
class SphericalSurfaceCanvas;

/// Paraxial imaging at a single spherical interface.
class SphericalRefractionPage : public ModelPage {
    Q_OBJECT
public:
    explicit SphericalRefractionPage(AppContext* context, QWidget* parent = nullptr);
protected:
    ModelReport compute(const ReportContext& ctx) override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
    DataSeries exportSeries(const ModelReport& model) const override;
private:
    SphericalRefraction::Input input() const;
    UnitField *m_n1, *m_n2, *m_radius, *m_object;
    SphericalSurfaceCanvas* m_canvas;
};
} // namespace phy104
