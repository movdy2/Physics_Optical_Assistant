#pragma once
#include "ExperimentPages.h"

namespace phy104 {

/// Experiment 12: a real glass element - two radii, a finite centre thickness, a finite aperture.
/// Tabs: "Thick lens" (power, principal planes, imaging, spherical aberration) and "Spectrum"
/// (the same element in red / green / blue through Cauchy's law).
class ThickLensPage : public ExperimentPage {
    Q_OBJECT
public:
    explicit ThickLensPage(AppContext* ctx, QWidget* parent = nullptr);
    bool hasExperimentMotion() const override { return true; }

    /// "Biconvex (converging)" for the current radii - used by the interaction test.
    QString elementName() const;

protected:
    void apply(bool record) override;
    void reset() override;
    void startExperimentMotion() override;
    void stopExperimentMotion() override;

private:
    void onTypeChosen();
    void updateFigures();
    /// Re-selects the Element type entry the current radii actually describe, so the control,
    /// the diagram label and the result register cannot disagree (a hand-edited sign used to
    /// leave "Biconvex · converging" selected over a BICONCAVE drawing).
    void syncTypeWithRadii();

    UnitField *m_n, *m_nMedium, *m_r1, *m_r2, *m_thickness, *m_diameter, *m_object;
    UnitField *m_sigmaN = nullptr, *m_sigmaNMedium = nullptr, *m_sigmaR1 = nullptr, *m_sigmaR2 = nullptr, *m_sigmaThickness = nullptr;
    double m_lastCurvedR1 = 10.0, m_lastCurvedR2 = 10.0;
    bool m_r1FlatByType = false, m_r2FlatByType = false;
    QComboBox* m_type = nullptr;
    QLabel* m_typeLabel = nullptr;
    ModeTabs* m_tabs = nullptr;
    class ThickLensCanvas* m_canvas = nullptr;
    LineChart* m_chart = nullptr;
    Panel *m_diagram = nullptr, *m_chartPanel = nullptr, *m_results = nullptr;
    NoticeCard* m_notice = nullptr;
    RegisterView *m_reg1 = nullptr, *m_reg2 = nullptr;
    QLabel* m_caption = nullptr;
};

} // namespace phy104
