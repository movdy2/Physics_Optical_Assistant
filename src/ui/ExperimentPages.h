#pragma once
#include "ExperimentBase.h"

class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QStackedWidget;
class QTabWidget;
class QTableWidget;

namespace phy104 {

class AppContext;
class RegisterView;
class LensCanvas;
class LineChart;
class MirrorCanvas;
class ModeTabs;
class NoticeCard;
class Panel;
class PrismCanvas;
class RefractionCanvas;
class TirCanvas;
class ToggleBar;
class UnitField;
class WaveCanvas;
enum class WaveParticleMode;

/// Thin forwarding layer kept for ReportPage compatibility (QList<ExperimentPage*>).
/// All shared experiment logic lives in ExperimentBase; ExperimentPage adds nothing
/// beyond the constructor and remains abstract (apply()/reset() are pure virtual).
class ExperimentPage : public ExperimentBase {
    Q_OBJECT
public:
    ExperimentPage(const QString& title, const QString& subtitle, const QString& experiment,
                   AppContext* context, QWidget* parent = nullptr)
        : ExperimentBase(title, subtitle, experiment, context, parent) {}
};

/// Experiment 01: Snell's law (two cases) and the single-case total internal reflection screen.
class RefractionPage : public ExperimentPage {
    Q_OBJECT
public:
    explicit RefractionPage(AppContext* context, QWidget* parent = nullptr);
protected:
    void apply(bool record) override;
    void reset() override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
private:
    void onMediumChosen(QComboBox* combo, UnitField* field);
    void onIndexEdited(QComboBox* combo, UnitField* field);
    void setIncidenceAngleFromDiagram(double angleDegrees);
    QString mediumName(QComboBox* combo) const;
    void updateModeTexts();

    ModeTabs* m_mode;
    QComboBox *m_med1, *m_med2;
    UnitField *m_n1, *m_n2, *m_theta;
    UnitField *m_sigmaN1, *m_sigmaN2, *m_sigmaTheta;
    QStackedWidget* m_canvasStack;
    QTabWidget* m_visualizationTabs = nullptr;
    RefractionCanvas* m_canvas;
    TirCanvas* m_tirCanvas;
    LineChart* m_chart;
    Panel *m_diagram, *m_chartPanel, *m_results;
    RegisterView *m_reg1, *m_reg2;
    NoticeCard* m_notice;
    bool m_lastModeTir = false;
};

/// Experiment 02: thin lens and spherical mirror, each using the full central diagram workspace.
class LensesPage : public ExperimentPage {
    Q_OBJECT
public:
    explicit LensesPage(AppContext* context, QWidget* parent = nullptr);
protected:
    void apply(bool record) override;
    void reset() override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
private:
    void updateModeTexts();
    void onTypeChosen();
    void onFocalEdited();
    void onRadiusEdited();

    ModeTabs* m_mode;
    QComboBox* m_type;
    QLabel* m_typeLabel;
    QWidget* m_radiusBlock;
    UnitField *m_f, *m_r, *m_s, *m_h;
    UnitField *m_sigmaF, *m_sigmaS, *m_sigmaH;
    QStackedWidget* m_centerStack;
    QWidget* m_lensRayControls = nullptr;
    QWidget* m_mirrorRayControls = nullptr;
    LensCanvas* m_lens;
    MirrorCanvas *m_mirrorSmall, *m_mirrorBig;
    Panel *m_lensPanel, *m_mirrorSmallPanel, *m_mirrorBigPanel, *m_results;
    RegisterView *m_reg1, *m_reg2;
    NoticeCard* m_notice;
    QLabel* m_caption;
    bool m_syncing = false;
    // ---- Principal-ray toggles (Item 18) ----
    ToggleBar* m_rayParallel = nullptr;
    ToggleBar* m_rayFocal = nullptr;
    ToggleBar* m_rayCenter = nullptr;
};

/// Experiment 03: refraction through a prism, minimum deviation, dispersion.
class PrismsPage : public ExperimentPage {
    Q_OBJECT
public:
    explicit PrismsPage(AppContext* context, QWidget* parent = nullptr);
protected:
    void apply(bool record) override;
    void reset() override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
private:
    double indexOf(QComboBox* combo, double wavelengthNm) const;
    void setMinimumDeviation();
    void applyPreset(double apex, double incidence, const QString& material, const QString& surround);

    ModeTabs* m_mode;
    QComboBox *m_lightSource = nullptr, *m_material, *m_surround;
    QLabel *m_materialLabel, *m_surroundLabel;
    UnitField *m_apex, *m_incidence, *m_lambda;
    UnitField *m_sigmaNPrism, *m_sigmaNMedium, *m_sigmaApex, *m_sigmaIncidence, *m_sigmaLambda;
    QPushButton *m_presetEquilateral, *m_presetMinDev, *m_presetThin, *m_presetHighIndex;
    QPushButton* m_btnMinDev;
    ToggleBar* m_chkNormals;
    ToggleBar* m_chkBends;
    bool m_syncing = false;
    PrismCanvas* m_canvas;
    LineChart* m_chart;
    Panel *m_diagram, *m_chartPanel, *m_results;
    RegisterView* m_reg;
    NoticeCard *m_noticeInline, *m_noticeExit;
    QLabel* m_footnote;
};

/// Experiment 04: Young's double slit.
class WavePage : public ExperimentPage {
    Q_OBJECT
public:
    explicit WavePage(AppContext* context, QWidget* parent = nullptr);
protected:
    void apply(bool record) override;
    void reset() override;
    bool hasExperimentMotion() const override { return true; }
    void startExperimentMotion() override;
    void stopExperimentMotion() override;
private:
    void onPresetChosen();
    void onWavelengthEdited();
    void onParticleModeChanged();
    void setParticleMode(WaveParticleMode mode, bool updateCombo = true);
    void updateMeasurementControls();
    void updateMicroscopeDisplay();
    void recordMicroscopeReading();
    void clearMicroscopeReadings();

    QComboBox *m_source, *m_labMode, *m_inferenceTarget, *m_particleMode;
    WaveParticleMode m_activeParticleMode;
    double m_lastLightWavelengthNm = 532.0;
    double m_lastLightSigmaLambdaNm = 0.0;
    UnitField *m_lambda, *m_d, *m_L, *m_order;
    UnitField *m_sigmaLambda, *m_sigmaD, *m_sigmaL;
    UnitField *m_slitWidth, *m_intensityRatio, *m_measuredPosition, *m_sigmaMeasuredPosition;
    QWidget* m_measurementFields = nullptr;
    QWidget* m_particleRunControls = nullptr;
    QSlider* m_particleRate = nullptr;
    QLabel *m_particleRateCaption = nullptr, *m_particleRateValue = nullptr, *m_detectionCountLabel = nullptr;
    QPushButton* m_clearDetectionsButton = nullptr;
    QLabel *m_microscopeReadout = nullptr, *m_microscopeFit = nullptr;
    QTableWidget* m_microscopeTable = nullptr;
    QPushButton *m_recordMicroscopeReading = nullptr, *m_clearMicroscopeReadings = nullptr;
    std::vector<SlitFringeReading> m_microscopeReadings;
    bool m_preservingSavedMicroscopeReadings = false;
    double m_modelFringeSpacingMm = 0.0;
    ToggleBar* m_chkExact;
    ToggleBar* m_chkEnvelope;
    ModeTabs* m_view;
    WaveCanvas* m_canvas;
    LineChart* m_chart;
    QLabel* m_chartReadout = nullptr;
    QLabel* m_physicsGuide = nullptr;
    Panel *m_diagram, *m_chartPanel, *m_results;
    RegisterView *m_reg1, *m_reg2;
    NoticeCard* m_notice;
};

} // namespace phy104
