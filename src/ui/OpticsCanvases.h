#pragma once
#include "ExperimentReports.h"
#include "WaveExperiments.h"
#include "Plots.h"

#include <QColor>
#include <QCursor>
#include <QImage>
#include <QList>
#include <QPair>
#include <QPoint>
#include <QRectF>
#include <QString>
#include <QSvgRenderer>
#include <QVariantAnimation>
#include <QVector>

#include <cstdint>
#include <vector>

class QEvent;
class QHideEvent;
class QKeyEvent;
class QMouseEvent;
class QShowEvent;
class QVariant;
class QVariantAnimation;
class QWheelEvent;

namespace phy104 {

/// Two incidence cases on one bench: A refraction and B total internal reflection.
class RefractionCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit RefractionCanvas(QWidget* parent = nullptr);
    void setInput(const RefractionInput& in, const QString& medium1, const QString& medium2);
    const RefractionInput& input() const { return m_in; }
    /// Start, stop, or reset visual light pulses; the instantaneous Snell calculation is unaffected.
    void startSimulation();
    void stopSimulation();
    void resetSimulation();
    bool simulationRunning() const;

signals:
    void incidenceAngleChanged(double angleDegrees);

protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool event(QEvent* event) override;

private:
    QPointF pivot() const;
    double incidentRayLength() const;
    bool isNearIncidentRay(const QPointF& point) const;
    void updateCursor(const QPointF& point);

    RefractionInput m_in;
    QString m_m1 = "Glass", m_m2 = "Air";
    QVariantAnimation* m_animation = nullptr;
    bool m_draggingIncidentRay = false;
    bool m_hasStarted = false;
};

/// The single-case screen of the TIR mode: one large ray diagram with all annotations.
class TirCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit TirCanvas(QWidget* parent = nullptr);
    void setInput(const RefractionInput& in) { m_in = in; update(); }
    const RefractionInput& input() const { return m_in; }
    /// Start, stop, or reset visual light pulses; the instantaneous Snell calculation is unaffected.
    void startSimulation();
    void stopSimulation();
    void resetSimulation();
    bool simulationRunning() const;

signals:
    void incidenceAngleChanged(double angleDegrees);

protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool event(QEvent* event) override;

private:
    QPointF pivot() const;
    double incidentRayLength() const;
    bool isNearIncidentRay(const QPointF& point) const;
    void updateCursor(const QPointF& point);

    RefractionInput m_in;
    QVariantAnimation* m_animation = nullptr;
    bool m_draggingIncidentRay = false;
    bool m_hasStarted = false;
};

/// Thin lens with the three principal rays.
class LensCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit LensCanvas(QWidget* parent = nullptr);
    void setInput(const ImagingInput& in) { m_in = in; update(); }
    const ImagingInput& input() const { return m_in; }
    /// Start, stop, or reset schematic principal-ray pulses; results are independent of animation phase.
    void startSimulation();
    void stopSimulation();
    void resetSimulation();
    bool simulationRunning() const;
    /// Current visual handle position for dragging the object-distance arrow.
    QPointF objectDistanceHandlePosition() const;
    void setShowParallelRay(bool on) { m_showParallelRay = on; update(); }
    void setShowFocalRay(bool on)    { m_showFocalRay    = on; update(); }
    void setShowCenterRay(bool on)    { m_showCenterRay    = on; update(); }
    bool showParallelRay() const { return m_showParallelRay; }
    bool showFocalRay()     const { return m_showFocalRay;     }
    bool showCenterRay()    const { return m_showCenterRay;    }
signals:
    /// The object arrow was dragged along the axis; the page re-enters this as dₒ.
    void objectDistanceChanged(double distanceCm);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool event(QEvent* event) override;
private:
    struct ObjectGeom { QPointF base, tip; double lensX = 0.0, scale = 1.0; };
    ObjectGeom objectGeometry() const;
    bool isNearObject(const QPointF& point) const;
    void updateCursor(const QPointF& point);
    ImagingInput m_in;
    QVariantAnimation* m_animation = nullptr;
    bool m_hasStarted = false;
    bool m_showParallelRay = true;
    bool m_showFocalRay     = true;
    bool m_showCenterRay    = true;
    bool m_draggingObject = false;
    double m_dragScale = 1.0;            // px-per-cm frozen at drag start: the drawing rescales as dₒ changes
    double m_dragLensX = 0.0;
};

/// Spherical mirror (concave / convex) with two principal rays.
class MirrorCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit MirrorCanvas(QWidget* parent = nullptr);
    void setInput(const ImagingInput& in) { m_in = in; update(); }
    const ImagingInput& input() const { return m_in; }
    /// Start, stop, or reset schematic principal-ray pulses; results are independent of animation phase.
    void startSimulation();
    void stopSimulation();
    void resetSimulation();
    bool simulationRunning() const;
    /// Current visual handle position for dragging the object-distance arrow.
    QPointF objectDistanceHandlePosition() const;
    /// Detailed mode (mirror screen): real / virtual space labels, dimension lines, object and image labels.
    void setDetailed(bool detailed) { m_detailed = detailed; update(); }
    void setShowParallelRay(bool on) { m_showParallelRay = on; update(); }
    void setShowFocalRay(bool on)    { m_showFocalRay    = on; update(); }
    void setShowCenterRay(bool on)   { m_showCenterRay   = on; update(); }
    bool showParallelRay() const { return m_showParallelRay; }
    bool showFocalRay()     const { return m_showFocalRay;     }
    bool showCenterRay()    const { return m_showCenterRay;    }
signals:
    /// The object arrow was dragged along the axis; the page re-enters this as dₒ.
    void objectDistanceChanged(double distanceCm);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool event(QEvent* event) override;
private:
    struct ObjectGeom { QPointF base, tip; double poleX = 0.0, scale = 1.0; };
    ObjectGeom objectGeometry() const;
    bool isNearObject(const QPointF& point) const;
    void updateCursor(const QPointF& point);
    ImagingInput m_in;
    QVariantAnimation* m_animation = nullptr;
    bool m_hasStarted = false;
    bool m_detailed = false;
    bool m_showParallelRay = true;
    bool m_showFocalRay    = true;
    bool m_showCenterRay   = true;
    bool m_draggingObject = false;
    double m_dragScale = 1.0;            // px-per-cm frozen at drag start: the drawing rescales as dₒ changes
    double m_dragPoleX = 0.0;
};

/// The colour of one wavelength on the current theme's canvas: red at 700 nm, green at 550 nm, violet at 400 nm.
/// Dark themes use the observer fit almost as-is; light themes pull it down so a yellow line stays visible on
/// white. Outside 380..780 nm there is no colour, and the theme's lime is returned instead. `darken` is how far a
/// light theme moves toward black - a thin ray needs more than a wide fill. Every diagram that draws light should
/// take its colour from here rather than from a fixed palette.
QColor spectralInk(double wavelengthNm, double darken = 0.62);

/// One wavelength through the prism; one path per visible spectral colour is drawn in dispersion mode.
struct PrismPath {
    QColor color;
    double wavelengthNm = 589.3;
    double nPrism = 1.5;
    double nMedium = 1.0;
};

class PrismCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit PrismCanvas(QWidget* parent = nullptr);
    void setInput(const PrismInput& in, const QList<PrismPath>& extraPaths = {});
    const PrismInput& input() const { return m_in; }
    /// The point where the incident ray meets the first face; incident-ray drags rotate about it.
    QPointF incidentEntryPoint() const { return entryPoint(); }
    /// Source label painted above the incident path, also useful to accessibility/UI regression checks.
    QString sourceCaption() const {
        return m_in.dispersion && !m_extra.isEmpty() ? QStringLiteral("White light") : QStringLiteral("Incident ray");
    }
    /// Current wavelength-resolved paths, empty when Single ray mode is active.
    const QList<PrismPath>& spectrumPaths() const { return m_extra; }
    void setShowNormals(bool on) { m_showNormals = on; update(); }
    bool showNormals() const { return m_showNormals; }
    void setShowBends(bool on) { m_showBends = on; update(); }
    /// Calculate starts the visual pulses; Stop freezes them without disabling incident-ray dragging.
    void startSimulation();
    void stopSimulation();
    void resetSimulation();
    /// Reports the animation state independently from whether the pointer is dragging the ray.
    bool rayAnimationRunning() const;
    double rayAnimationPhase() const { return m_rayAnimationPhase; }
signals:
    /// The incident ray was dragged; the page re-enters this as the incidence angle i₁.
    void incidenceAngleChanged(double angleDegrees);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool event(QEvent* event) override;
private:
    QPointF entryPoint() const;                       // P₁, where the incident ray meets the first face
    QPair<QPointF, QPointF> incidentSegment() const;  // drawn incident ray, start -> entryPoint()
    bool isNearIncidentRay(const QPointF& point) const;
    void updateCursor(const QPointF& point);
    PrismInput m_in;
    QList<PrismPath> m_extra;
    bool m_showNormals = true;
    bool m_showBends = true;
    bool m_draggingIncidentRay = false;
    bool m_hasStarted = false;
    QVariantAnimation* m_rayAnimation = nullptr;
    double m_rayAnimationPhase = 0.0;
};

/// The source/presentation used by the animated double-slit bench.
enum class WaveParticleMode { CoherentLight, SinglePhoton, Electron };

/// Young double-slit bench with a physically scaled screen; Calculate starts its moving SVG particles and detections.
class WaveCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit WaveCanvas(QWidget* parent = nullptr);
    void setInput(const SlitInput& in, bool wavefronts, bool showMeasuredPosition = false,
                  double measuredPositionMm = 0.0, double sigmaMeasuredPositionMm = 0.0,
                  bool whiteLight = false);
    void setParticleMode(WaveParticleMode mode);
    void setParticleRate(int particlesPerSecond);
    int particleRate() const { return m_particleRate; }
    void clearDetections();
    /// Start or stop the live particle / wavefront simulation from the shared experiment actions.
    void startSimulation();
    void stopSimulation();
    bool simulationRunning() const { return m_simulationRunning; }
    const SlitInput& input() const { return m_in; }
    bool isWhiteLight() const { return m_whiteLight; }
    WaveParticleMode particleMode() const { return m_particleMode; }
    int detectionCount() const { return static_cast<int>(m_detections.size()); }
    int movingParticleCount() const { return static_cast<int>(m_particles.size()); }
    double displayedSlitSeparationPx() const { return m_slitGapPx; }
    QRectF apparatusScreenRect() const { return m_apparatusScreenRect; }
    /// Draggable portion of the screen in the 2D bench view; empty until the first paint.
    QRectF screenProbeRect() const { return m_screenProbeRect; }
    /// Amber handle on the L dimension arrow, separate from the measurement probe.
    QPointF screenDistanceHandlePosition() const { return m_screenDistanceHandlePosition; }
signals:
    void measuredPositionSelected(double positionMm);
    void screenDistanceChanged(double distanceM);
    /// Emitted once when a moving photon/electron reaches the detector, not when detections are cleared.
    void screenDetectionOccurred();
    void detectionCountChanged(int count);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool event(QEvent* event) override;
private:
    struct MovingParticle { double progress = 0.0, screenYMetres = 0.0; bool lowerSlit = false; };
    struct ScreenDetection { double screenYMetres = 0.0, xFraction = 0.5, radius = 1.8; };
    void updateProbeFromPointer(const QPointF& position);
    void advanceAnimation(const QVariant& value);
    void spawnParticle();
    double randomUnit();
    double screenHalfRange() const;
    double relativeIntensity(double yMetres) const;
    double relativeIntensityForWavelength(double yMetres, double wavelengthNm) const;
    bool isNearScreenDistanceHandle(const QPointF& point) const;
    void refreshParticleSvg();

    SlitInput m_in;
    WaveParticleMode m_particleMode = WaveParticleMode::CoherentLight;
    bool m_wavefronts = false;
    bool m_whiteLight = false;
    bool m_showMeasuredPosition = false;
    bool m_draggingProbe = false;
    bool m_draggingScreenDistance = false;
    bool m_hasInput = false;
    bool m_simulationRunning = false;
    bool m_haveAnimationPhase = false;
    double m_phase = 0.0;
    double m_lastPhase = 0.0;
    double m_measuredPositionMm = 0.0;
    double m_sigmaMeasuredPositionMm = 0.0;
    double m_probeCenterY = 0.0;
    double m_probeDisplayHalfHeight = 0.0;
    double m_probePhysicalHalfRangeM = 0.0;
    double m_screenDistanceDragOffsetX = 0.0;
    double m_slitGapPx = 0.0;
    double m_spawnAccumulatorMs = 0.0;
    int m_particleRate = 10;
    std::uint32_t m_randomState = 0x5a17c9e3U;
    QColor m_particleColor;
    QVector<MovingParticle> m_particles;
    QVector<ScreenDetection> m_detections;
    QRectF m_apparatusScreenRect;
    QRectF m_screenProbeRect;
    QPointF m_screenDistanceHandlePosition{-1.0, -1.0};
    QVariantAnimation* m_animation = nullptr;
    QSvgRenderer m_photonRenderer;
    QSvgRenderer m_electronRenderer;
};

// ---- the six diagrams of the second Figma batch (each is a function of the same inputs as its report) ----
class NewtonRingPatternWidget : public QWidget {
    Q_OBJECT
public:
    explicit NewtonRingPatternWidget(QWidget* parent = nullptr);
    void setSamples(const std::vector<NewtonRingSample>& samples, bool transmitted);
    const std::vector<NewtonRingSample>& samples() const { return m_samples; }
    bool isTransmitted() const { return m_transmitted; }
protected:
    void paintEvent(QPaintEvent* event) override;
private:
    std::vector<NewtonRingSample> m_samples;
    bool m_transmitted = false;
};

class NewtonCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit NewtonCanvas(QWidget* p = nullptr);
    void setInput(const NewtonInput& in);
    const NewtonInput& input() const { return m_in; }
    /// Start, stop, or reset the travelling light pulse on the incident/reflected rays; calculations are unaffected.
    void startSimulation();
    void stopSimulation();
    void resetSimulation();
    bool simulationRunning() const;
    /// The selected-order-centred physical dark-ring samples used by export and Graphing Tools.
    std::vector<NewtonRingSample> ringSamples(int sampleCount = 13) const;
    /// Center vertex of the lens underside, also used by the painter to position the lens.
    QPointF lensApexPosition() const;
    /// Schematic sagitta of the lower glass surface, derived from the current curvature radius.
    double lensSagittaPx() const;
signals:
    /// Dragging the lens apex changes the central air-film gap t₀.
    void centralGapChanged(double gapNm);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
private:
    bool isNearGapHandle(const QPointF& point) const;
    NewtonInput m_in;
    QVariantAnimation* m_animation = nullptr;
    bool m_hasStarted = false;
    bool m_draggingGap = false;
    double m_gapDragStartY = 0.0;
    double m_gapDragStartNm = 0.0;
};
class MichelsonCanvas : public GridCanvas {
    Q_OBJECT
public:
    static constexpr double kMaxInteractiveTravelUm = 5.1;

    explicit MichelsonCanvas(QWidget* p = nullptr);
    void setDisplayData(const MichelsonDisplayData& displayData) { m_display = displayData; update(); }
    void setMirrorMovable(bool movable) { m_mirrorMovable = movable; setCursor(movable ? Qt::OpenHandCursor : Qt::ArrowCursor); }
    /// Start, stop, or reset the travelling beam pulses through both interferometer arms; calculations are unaffected.
    void startSimulation();
    void stopSimulation();
    void resetSimulation();
    bool simulationRunning() const;
    /// Local position of the actively movable mirror (M2 in legacy tabs, M1 in wavelength mode).
    QPointF movableMirrorCenter() const;
private:
    double bsY() const;

signals:
    void mirrorDisplacementChanged(double displacementUm);

protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    bool isNearMovableMirror(const QPointF& point) const;

    MichelsonDisplayData m_display;
    QVariantAnimation* m_animation = nullptr;
    bool m_hasStarted = false;
    bool m_draggingMirror = false;
    bool m_mirrorMovable = true;
    double m_dragOffsetX = 0.0;
    double m_dragOffsetY = 0.0;
};

/// A large, physics-driven circular Michelson fringe field for the simulator's lower display.
/// It reuses the model's sampled interference pattern rather than plotting intensity against mirror travel.
class MichelsonFringePatternWidget : public QWidget {
    Q_OBJECT
public:
    explicit MichelsonFringePatternWidget(QWidget* parent = nullptr);
    void setDisplayData(const MichelsonDisplayData& displayData);
    /// Bounds of the rendered circular fringe field, in logical pixels.
    QRectF fringeFieldRect() const;
    /// Current phase of the illustrative specular glint travelling around the fringe field.
    double glintPhase() const { return m_glintPhase; }
    bool glintAnimationRunning() const;
    /// Disable the decorative glint motion for deterministic screenshot capture; enabled by default.
    void setGlintAnimationEnabled(bool enabled);

    QSize sizeHint() const override { return QSize(460, 280); }
    QSize minimumSizeHint() const override { return QSize(220, 200); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void updateAccessibleDescription();

    double m_wavelengthNm = 632.8;
    double m_pathDifferenceNm = 0.0;
    double m_normalizedIntensity = 1.0;
    int m_fieldResolution = 0;
    std::vector<double> m_circularIntensity;
    bool m_lowCoherence = false;
    QVariantAnimation* m_glintAnimation = nullptr;
    double m_glintPhase = 0.0;
    bool m_glintAnimationEnabled = true;
};

/// The concentric Newton's-rings field for the lower display panel, mirroring the Michelson
/// fringe-pattern widget: the lens/plate diagram stays uncluttered and the rings live in
/// their own panel. Rings are stroked at the same order radii behind the selected-ring
/// readout, the radius-squared chart (in Graphing Tools), and the report.
class NewtonRingsPanelWidget : public QWidget {
    Q_OBJECT
public:
    explicit NewtonRingsPanelWidget(QWidget* parent = nullptr);
    void setInput(const NewtonInput& input, bool whiteLight = false);
    bool isWhiteLight() const { return m_whiteLight; }
    /// Bounds of the rendered circular ring field, in logical pixels.
    QRectF ringFieldRect() const;
    /// Current phase of the illustrative specular glint travelling around the selected fringe.
    double glintPhase() const { return m_glintPhase; }
    bool glintAnimationRunning() const;
    /// Disable the decorative glint motion for deterministic screenshot capture; enabled by default.
    void setGlintAnimationEnabled(bool enabled);

    QSize sizeHint() const override { return QSize(460, 280); }
    QSize minimumSizeHint() const override { return QSize(220, 200); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void updateAccessibleDescription();

    NewtonInput m_in;
    bool m_whiteLight = false;
    QVariantAnimation* m_glintAnimation = nullptr;
    double m_glintPhase = 0.0;
    bool m_glintAnimationEnabled = true;
};

class ThinFilmCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit ThinFilmCanvas(QWidget* p = nullptr);
    void setInput(const ThinFilmInput& in) { m_in = in; update(); }
    const ThinFilmInput& input() const { return m_in; }
    /// The amber handle on the lower film interface, also used by the drag hit target.
    QPointF thicknessHandlePosition() const;
    /// Start, stop, or reset the travelling light pulses on the rays; calculations are unaffected.
    void startSimulation();
    void stopSimulation();
    void resetSimulation();
    bool simulationRunning() const;
signals:
    void thicknessChanged(double thicknessNm);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
private:
    bool isNearThicknessHandle(const QPointF& point) const;
    ThinFilmInput m_in;
    QVariantAnimation* m_animation = nullptr;
    bool m_hasStarted = false;
    bool m_draggingThickness = false;
};
class GratingCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit GratingCanvas(QWidget* p = nullptr);
    void setInput(const GratingInput& in, bool whiteLight = false) { m_in = in; m_whiteLight = whiteLight; update(); }
    const GratingInput& input() const { return m_in; }
    bool isWhiteLight() const { return m_whiteLight; }
    /// Start/stop the visual light pulse; calculation and report values remain instantaneous.
    void startSimulation();
    void stopSimulation();
    void resetSimulation();
    bool simulationRunning() const { return m_simulationRunning; }
    /// Current selected-order angle in degrees, or NaN when that order does not propagate.
    double selectedOrderAngleDegrees() const;
    /// The marked adjacent slit used to adjust grating spacing and line density.
    QPointF densityHandlePosition() const;
    /// Schematized angular-maximum width, proportional to 1/M for the illuminated slit count.
    double angularPeakWidthPx() const;
signals:
    void lineDensityChanged(double linesPerCm);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
private:
    bool isNearDensityHandle(const QPointF& point) const;
    GratingInput m_in;
    QVariantAnimation* m_animation = nullptr;
    bool m_simulationRunning = false;
    bool m_hasStarted = false;
    bool m_draggingDensity = false;
    bool m_whiteLight = false;
};
class SingleSlitCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit SingleSlitCanvas(QWidget* p = nullptr);
    void setInput(const SingleSlitInput& in, bool whiteLight = false) { m_in = in; m_whiteLight = whiteLight; update(); }
    const SingleSlitInput& input() const { return m_in; }
    bool isWhiteLight() const { return m_whiteLight; }
    void setAnimationEnabled(bool enabled);
    /// The checkbox enables the effect; Calculate/Stop controls whether this run is moving.
    void startSimulation();
    void stopSimulation();
    bool animationEnabled() const { return m_animationEnabled; }
    bool simulationRunning() const { return m_simulationRunning; }
    /// Last-painted schematic geometry, exposed for drag hit-testing and regression tests.
    QRectF apertureRect() const { return m_apertureRect; }
    QRectF secondApertureRect() const { return m_secondApertureRect; }
    QRectF screenRect() const { return m_screenRect; }
    double displayedSlitWidthPx() const { return m_apertureHeightPx; }
    double displayedSlitSeparationPx() const { return m_slitSeparationPx; }
    double displayedFirstMinimumSpanPx() const { return m_firstMinimumSpanPx; }
signals:
    void screenDistanceChanged(double distanceM);
    void slitSeparationChanged(double separationMm);
    void slitWidthChanged(double widthMm);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
private:
    void updateDragCursor(const QPointF& point);
    SingleSlitInput m_in;
    bool m_whiteLight = false;
    QVariantAnimation* m_animation = nullptr;
    bool m_animationEnabled = true;
    bool m_simulationRunning = false;
    QRectF m_apertureRect;
    QRectF m_secondApertureRect;
    QRectF m_screenRect;
    double m_apertureHeightPx = 0.0;
    double m_slitSeparationPx = 0.0;
    double m_firstMinimumSpanPx = 0.0;
    double m_screenMinCenterX = 0.0;
    double m_screenMaxCenterX = 0.0;
    double m_dragPointerOffset = 0.0;
    double m_dragAnchorY = 0.0;
    double m_dragAnchorCenterY = 0.0;
    double m_dragEdgeOffset = 0.0;
    double m_dragEdgeSide = 1.0;
    int m_dragKind = 0; // 0 none, 1 screen (L), 2 slit pair (d), 3 aperture edge (a)
};
class PolarizationCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit PolarizationCanvas(QWidget* p = nullptr) : GridCanvas(p) {
        setInteractiveItemMoveFeedbackEnabled(true);
        setMinimumSize(220, 230);
        setAccessibleDescription("Drag the analyzer or middle polarizer axis to rotate that polarizer.");
        setToolTip("Drag a transmission axis to rotate that polarizer (θ₂ middle, θ analyzer).");
        m_animation = new QVariantAnimation(this);
        m_animation->setStartValue(0.0);
        m_animation->setEndValue(1.0);
        m_animation->setDuration(1400);
        m_animation->setLoopCount(-1);
        m_animation->setEasingCurve(QEasingCurve::Linear);
        connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
            const double phase = value.toDouble();
            m_animationPhase = phase < 0.0 ? 0.0 : (phase > 1.0 ? 1.0 : phase);
            update();
        });
    }
    void setInput(const PolarizationInput& in) {
        m_in = in;
        if (m_in.brewster && m_in.n1 == m_in.n2) {
            setAccessibleDescription("Matched media do not reflect light. Drag the incident ray to change θᵢ.");
            setToolTip("Matched indices give zero reflection at every angle. Drag the incident ray to vary θᵢ.");
        } else if (m_in.brewster) {
            setAccessibleDescription("Drag the incident or reflected ray to change θᵢ; the chart marks Brewster's angle θB.");
            setToolTip("Drag the incident or reflected ray to vary θᵢ. Brewster's angle θB remains the zero-Rp reference.");
        } else {
            setAccessibleDescription("Drag the analyzer or middle polarizer axis to rotate that polarizer.");
            setToolTip("Drag a transmission axis to rotate that polarizer (θ₂ middle, θ analyzer).");
        }
        update();
    }
    void startSimulation();
    void stopSimulation();
signals:
    /// A transmission axis was dragged; the page re-enters these as θ / θ₂.
    void analyzerAngleChanged(double angleDegrees);
    void middleAngleChanged(double angleDegrees);
    /// The Brewster interface ray was dragged; the page re-enters this as the incidence angle θᵢ.
    void brewsterIncidenceAngleChanged(double angleDegrees);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool event(QEvent* event) override;
private:
    QPointF polarizerCenter(double fraction) const;   // Malus-row centres, as paintDiagram places them
    double polarizerAxisHalfLength() const;
    bool isNearAxis(const QPointF& point, const QPointF& center, double angleDeg) const;
    QPointF brewsterInterfacePoint() const;
    double brewsterRayLength() const;
    bool isNearBrewsterRay(const QPointF& point) const;
    double axisAngleFromPoint(const QPointF& point, const QPointF& center) const;
    void updateCursor(const QPointF& point);
    PolarizationInput m_in;
    int m_dragKind = 0;                               // 0 none, 1 middle (θ₂), 2 analyzer (θ), 3 Brewster ray
    QVariantAnimation* m_animation = nullptr;
    bool m_simulationRunning = false;
};

/// Thick lens: the real glass shape with both vertices, the principal planes H1/H2, the focal points and
/// the marginal-ray spherical aberration (the paraxial focus and the marginal crossing are both marked).
class ThickLensCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit ThickLensCanvas(QWidget* p = nullptr);
    void setInput(const ThickLensInput& in) { m_in = in; update(); }
    const ThickLensInput& input() const { return m_in; }
    /// Screen-space tip of the object arrow (empty when no object is drawn).
    QPointF objectDistanceHandlePosition() const;
    /// Start, stop, or reset the travelling light pulses on the rays; calculations are unaffected.
    void startSimulation();
    void stopSimulation();
    void resetSimulation();
    bool simulationRunning() const;
    /// Current pan/zoom view state (wheel, drag, '+'/'-' keys, double-click reset).
    double zoomLevel() const { return m_zoom; }
    QPointF panOffset() const { return m_pan; }
signals:
    void objectDistanceChanged(double distanceCm);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool event(QEvent* event) override;
private:
    QRectF objectDistanceHandleRect() const;
    double objectDistancePixelsPerCm() const;
    ThickLensInput m_in;
    QVariantAnimation* m_animation = nullptr;
    bool m_hasStarted = false;
    double m_zoom = 1.0;
    QPointF m_pan;
    QPointF m_lastPanPoint;
    bool m_panning = false;
    bool m_draggingObject = false;
    QPointF m_dragObjectStartPosition;
    double m_dragObjectStartDistance = 0.0;
    double m_dragObjectPixelsPerCm = 1.0;
    double m_dragObjectPointerOffsetX = 0.0;
};

/// Small amber line drawing for the dashboard cards.
///
/// The artwork is drawn on a fixed 130x132 canvas and scaled to fit the widget, so the
/// card decides how much room the preview gets. The featured cards are narrow enough at
/// 1280x800 that a fixed 130px preview left the text column about 40px and Qt painted the
/// title on top of the drawing; the preview has to be able to give width back.
class PreviewIcon : public QWidget {
    Q_OBJECT
public:
    enum Kind { Refraction, Lens, Prism, Waves };
    static constexpr int ArtWidth = 130;
    static constexpr int ArtHeight = 132;
    explicit PreviewIcon(Kind kind, QWidget* parent = nullptr);
protected:
    void paintEvent(QPaintEvent*) override;
    QSize sizeHint() const override { return QSize(ArtWidth, ArtHeight); }
private:
    Kind m_kind;
};

} // namespace phy104
