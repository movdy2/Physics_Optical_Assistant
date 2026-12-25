#pragma once
#include "ExperimentPages.h"
#include "WaveExperiments.h"

class QCheckBox;
class QLabel;
class QSlider;
class QTimer;
class QVBoxLayout;
class QWidget;

namespace phy104 {

class ToggleBar;

/// Shared body of the model experiment screens: controls on the left, diagram + chart in the
/// middle, and a common Results panel on the right.
/// A subclass builds its fields in the constructor and implements compute() / updateCanvas() / resetFields().
class ModelPage : public ExperimentPage {
    Q_OBJECT
protected:
    ModelPage(const QString& title, const QString& subtitle, const QString& experiment, AppContext* context, QWidget* parent);

    UnitField* addField(const QString& id, const QString& label, const QString& unit, double value, int decimals, bool signedValue = false, bool spinner = false, double step = 1);
    /// Creates and binds a field but does not place it, for pages that put it inside a foldout.
    UnitField* makeField(const QString& id, const QString& unit, double value, int decimals, bool signedValue = false);
    /// Dropdown whose items carry a number (item data).
    QComboBox* addCombo(const QString& label, const QStringList& items, const QList<double>& values);
    ModeTabs* addTabs(const QStringList& tabs);
    /// Builds the three columns; call once, after the fields were added. `chartContent` can replace
    /// the default line chart when an experiment needs a different visual display. The optional
    /// center-column stretch weights let that custom view receive enough height when needed.
    void build(const QString& diagramTitle, QWidget* canvas, const QString& chartTitle, const QString& hint,
               int controlColumnWidth = 330, int resultsColumnWidth = 290, QWidget* chartContent = nullptr,
               int diagramStretch = 3, int chartStretch = 2);
    /// Re-captions the diagram and chart panels (the second tabs show a different picture).
    void retitle(const QString& diagramTitle, const QString& chartTitle);
    virtual ModelReport compute(const ReportContext& ctx) = 0;
    virtual void updateCanvas() = 0;
    virtual void resetFields() = 0;
    virtual QString runDescription() const = 0;
    /// Override when an experiment needs export data beyond the first displayed curve.
    virtual DataSeries exportSeries(const ModelReport& model) const;

    /// Calculate and repaint immediately; canvas drags use scheduleApply() to coalesce by frame.
    void apply(bool record) override;
    void reset() override;
    /// Queue one apply per 16 ms frame while a canvas drag is producing pointer-move events.
    void scheduleApply();
    /// Apply queued canvas changes when the 16 ms frame timer expires.
    Q_SLOT void debounceApply();

    QVBoxLayout* m_fieldLayout = nullptr;
    QVBoxLayout* m_actionFooterLayout = nullptr;
    ModeTabs* m_tabs = nullptr;

protected:
    Panel* m_diagram;                          // diagram panel (subclasses may add help button)
    bool m_reportPaused = false;               // last compute() paused; updateCanvas() reads it
private:
    void showChart(const ChartData& c);
    Panel *m_controls, *m_chartPanel, *m_results;
    LineChart* m_chart;
    RegisterView *m_reg1, *m_reg2;
    NoticeCard *m_interpretation, *m_guard;
    QList<QWidget*> m_pending;                 // controls added before build()
    QTimer* m_debounceTimer = nullptr;         // one queued canvas-drag apply per 16 ms frame
};

class NewtonRingsPage : public ModelPage {
    Q_OBJECT
public:
    explicit NewtonRingsPage(AppContext* ctx, QWidget* parent = nullptr);
    bool hasExperimentMotion() const override { return true; }
protected:
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    ModelReport compute(const ReportContext& ctx) override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    UnitField *m_lambda, *m_radius, *m_order, *m_centralGap;
    UnitField *m_sigmaLambda, *m_sigmaRadius, *m_sigmaN;
    QComboBox *m_lightSource = nullptr, *m_medium, *m_viewing;
    QPushButton *m_presetAir, *m_presetWater, *m_presetOil, *m_presetTransmitted;
    bool m_syncing = false;
    class NewtonCanvas* m_canvas;
};

class MichelsonPage : public ModelPage {
    Q_OBJECT
public:
    explicit MichelsonPage(AppContext* ctx, QWidget* parent = nullptr);
    // The Michelson canvas is static, but the shared footer shows Stop on every
    // experiment page; the base start/stop hooks are no-ops for this page.
    bool hasExperimentMotion() const override { return true; }
protected:
    ModelReport compute(const ReportContext& ctx) override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    void setMirrorDisplacement(double displacementUm);
    void setMirrorComponents(int coarseNanometres, int fineTenthsNanometre);
    void syncMirrorSliders(double displacementUm);
    void recordMirrorTravel(double displacementUm);
    void resetFringeCounter(double referencePositionUm);
    void updateCounterReadout();
    void syncWavelengthSlider(double wavelengthNm);
    void updateSplitterReadout();
    void setScenarioPreset(double wavelengthNm, int coarseNanometres, int fineTenthsNanometre,
                           double coherenceLengthUm, int modeIndex, int solveFor);
    MichelsonInput currentInput() const;

    UnitField *m_lambda, *m_dx, *m_coherenceLength, *m_plateThickness, *m_plateIndex;
    UnitField *m_fringeCount, *m_viewAngle;
    UnitField *m_sigmaLambda = nullptr, *m_sigmaDx = nullptr, *m_sigmaN = nullptr, *m_sigmaFringeCount = nullptr;
    QComboBox* m_solveFor;
    QSlider *m_lambdaSlider, *m_dxSlider, *m_dxFineSlider, *m_nSlider, *m_tiltSlider, *m_balanceSlider;
    QComboBox *m_medium, *m_reference;
    ToggleBar* m_fringeZoom = nullptr;
    QLabel *m_balanceReadout = nullptr, *m_counterReadout = nullptr;
    QPushButton *m_measureLambda = nullptr;
    QPushButton *m_presetHeNe = nullptr, *m_presetSodium = nullptr, *m_presetWhite = nullptr;
    QPushButton *m_presetMeasureLambda = nullptr, *m_presetMeasureTravel = nullptr, *m_presetLigo = nullptr;
    double m_measurementStartUm = 0.0;
    double m_accumulatedTravelUm = 0.0;
    double m_lastMirrorPositionUm = 0.0;
    int m_lastTravelDirection = 0;
    bool m_measurementReversed = false;
    bool m_syncing = false;
    class MichelsonCanvas* m_canvas;
    class MichelsonFringePatternWidget* m_fringePattern;
};

class ThinFilmPage : public ModelPage {
    Q_OBJECT
public:
    explicit ThinFilmPage(AppContext* ctx, QWidget* parent = nullptr);
    bool hasExperimentMotion() const override { return true; }
    /// The swatch of the "Colours" tab ("#rrggbb"), empty on the other tabs.
    QString colourSwatch();
protected:
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    ModelReport compute(const ReportContext& ctx) override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    QComboBox* m_lightSource = nullptr;
    UnitField *m_lambda, *m_n, *m_n2, *m_t, *m_theta;
    UnitField *m_sigmaLambda, *m_sigmaN, *m_sigmaN2, *m_sigmaT, *m_sigmaTheta;
    QPushButton *m_presetSoap, *m_presetOil, *m_presetTransmission, *m_presetSoapColours, *m_presetOilColours;
    bool m_syncing = false;
    QLabel* m_swatch = nullptr;
    class ThinFilmCanvas* m_canvas;
};

class GratingPage : public ModelPage {
    Q_OBJECT
public:
    explicit GratingPage(AppContext* ctx, QWidget* parent = nullptr);
protected:
    ModelReport compute(const ReportContext& ctx) override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    QComboBox* m_lightSource = nullptr;
    UnitField *m_density, *m_lambda, *m_lambda2, *m_order, *m_slits;
    ToggleBar* m_lambda2On = nullptr;                               // master switch for the λ₂ field (off forces λ₂ = 0)
    QWidget* m_uncertaintyPanel = nullptr;                          // Transmission/Orders σ foldout
    QWidget* m_resolutionUncertaintyPanel = nullptr;                // Resolution σ foldout (shown only on that tab)
    UnitField *m_sigmaDensity, *m_sigmaLambda, *m_sigmaIncidence;   // 1σ on N, λ and θᵢ
    UnitField *m_sigmaResDensity, *m_sigmaResLambda;                // 1σ on the Resolution tab's N and λ
    QComboBox* m_incidence;
    QPushButton *m_presetStandard, *m_presetHighDensity, *m_presetResolution;
    bool m_syncing = false;
    class GratingCanvas* m_canvas;
};

class SingleSlitPage : public ModelPage {
    Q_OBJECT
public:
    explicit SingleSlitPage(AppContext* ctx, QWidget* parent = nullptr);
protected:
    ModelReport compute(const ReportContext& ctx) override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
private:
    UnitField *m_width, *m_lambda, *m_screen, *m_separation;
    UnitField *m_sigmaWidth = nullptr, *m_sigmaLambda = nullptr;
    QComboBox *m_wave, *m_scale, *m_exactGeom;
    ToggleBar* m_showEnvelopeOnly;
    ToggleBar* m_centralZoom;
    ToggleBar* m_animateLight = nullptr;
    QWidget* m_envelopeDiagramOptions = nullptr;
    QPushButton *m_presetStandard, *m_presetGeometry, *m_presetEnvelope;
    bool m_syncing = false;
    class SingleSlitCanvas* m_canvas;
};

class PolarizationPage : public ModelPage {
    Q_OBJECT
public:
    explicit PolarizationPage(AppContext* ctx, QWidget* parent = nullptr);
protected:
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    ModelReport compute(const ReportContext& ctx) override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    UnitField *m_intensity, *m_angle, *m_middleAngle, *m_plateAxis, *m_sigmaAngle;
    QComboBox *m_beam, *m_wavePlate;
    class PolarizationCanvas* m_canvas;
};

class BrewsterPage : public ModelPage {
    Q_OBJECT
public:
    explicit BrewsterPage(AppContext* ctx, QWidget* parent = nullptr);
    bool hasExperimentMotion() const override { return true; }
protected:
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
    ModelReport compute(const ReportContext& ctx) override;
    void updateCanvas() override;
    void resetFields() override;
    QString runDescription() const override;
private:
    UnitField *m_n1, *m_n2, *m_incidence;
    UnitField *m_sigmaN1, *m_sigmaN2;
    class PolarizationCanvas* m_canvas;
};

} // namespace phy104
