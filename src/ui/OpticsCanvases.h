#pragma once
#include "ExperimentReports.h"
#include "WaveExperiments.h"
#include "Plots.h"

#include <QColor>
#include <QCursor>
#include <QList>
#include <QPair>
#include <QPoint>
#include <QRectF>
#include <QString>

class QEvent;
class QMouseEvent;
class QWheelEvent;

namespace phy104 {

/// Two incidence cases on one bench: A refraction and B total internal reflection.
class RefractionCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit RefractionCanvas(QWidget* parent = nullptr);
    void setInput(const RefractionInput& in, const QString& medium1, const QString& medium2);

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
    bool m_draggingIncidentRay = false;
};

/// The single-case screen of the TIR mode: one large ray diagram with all annotations.
class TirCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit TirCanvas(QWidget* parent = nullptr);
    void setInput(const RefractionInput& in) { m_in = in; update(); }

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
    bool m_draggingIncidentRay = false;
};

/// Thin lens with the three principal rays.
class LensCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit LensCanvas(QWidget* parent = nullptr);
    void setInput(const ImagingInput& in) { m_in = in; update(); }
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
    /// Current wavelength-resolved paths, empty when Single ray mode is active.
    const QList<PrismPath>& spectrumPaths() const { return m_extra; }
    void setShowNormals(bool on) { m_showNormals = on; update(); }
    bool showNormals() const { return m_showNormals; }
    void setShowBends(bool on) { m_showBends = on; update(); }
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
};

/// Schematic double slit: plane wave, slits, wavefronts, screen with bright fringes.
class WaveCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit WaveCanvas(QWidget* parent = nullptr);
    void setInput(const SlitInput& in, bool wavefronts, bool whiteLight = false);
    const SlitInput& input() const { return m_in; }
    bool isWhiteLight() const { return m_whiteLight; }
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
private:
    SlitInput m_in;
    bool m_wavefronts = false;
    bool m_whiteLight = false;
};

// ---- the six diagrams of the second Figma batch (each is a function of the same inputs as its report) ----
class NewtonCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit NewtonCanvas(QWidget* p = nullptr) : GridCanvas(p) {
        setBackgroundGrid(true);
        setMinimumSize(220, 260);
    }
    void setInput(const NewtonInput& in, bool whiteLight = false) { m_in = in; m_whiteLight = whiteLight; update(); }
    bool isWhiteLight() const { return m_whiteLight; }
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
private:
    NewtonInput m_in;
    bool m_whiteLight = false;
};
class MichelsonCanvas : public GridCanvas {
    Q_OBJECT
public:
    static constexpr double kMaxInteractiveTravelUm = 5.1;

    explicit MichelsonCanvas(QWidget* p = nullptr);
    void setDisplayData(const MichelsonDisplayData& displayData) { m_display = displayData; update(); }
    void setMirrorMovable(bool movable) { m_mirrorMovable = movable; setCursor(movable ? Qt::OpenHandCursor : Qt::ArrowCursor); }
    /// Local position of the actively movable mirror (M2 in legacy tabs, M1 in wavelength mode).
    QPointF movableMirrorCenter() const;
    /// Logical pixel bounds of the wavelength-colored circular interference inset.
    QRectF fringeFieldRect() const;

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
    bool m_draggingMirror = false;
    bool m_mirrorMovable = true;
    double m_dragOffsetX = 0.0;
    double m_dragOffsetY = 0.0;
};
class ThinFilmCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit ThinFilmCanvas(QWidget* p = nullptr) : GridCanvas(p) { setMinimumSize(220, 230); }
    void setInput(const ThinFilmInput& in) { m_in = in; update(); }
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
private:
    ThinFilmInput m_in;
};
class GratingCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit GratingCanvas(QWidget* p = nullptr) : GridCanvas(p) { setMinimumSize(220, 230); }
    void setInput(const GratingInput& in, bool whiteLight = false) { m_in = in; m_whiteLight = whiteLight; update(); }
    bool isWhiteLight() const { return m_whiteLight; }
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
private:
    GratingInput m_in;
    bool m_whiteLight = false;
};
class SingleSlitCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit SingleSlitCanvas(QWidget* p = nullptr) : GridCanvas(p) { setMinimumSize(220, 230); }
    void setInput(const SingleSlitInput& in) { m_in = in; update(); }
    const SingleSlitInput& input() const { return m_in; }
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
private:
    SingleSlitInput m_in;
};
class PolarizationCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit PolarizationCanvas(QWidget* p = nullptr) : GridCanvas(p) {
        setMinimumSize(220, 230);
        setAccessibleDescription("Drag the analyzer or middle polarizer axis to rotate that polarizer.");
        setToolTip("Drag a transmission axis to rotate that polarizer (θ₂ middle, θ analyzer).");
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
signals:
    /// A transmission axis was dragged; the page re-enters these as θ / θ₂.
    void analyzerAngleChanged(double angleDegrees);
    void middleAngleChanged(double angleDegrees);
    /// The Brewster interface ray was dragged; the page re-enters this as the incidence angle θᵢ.
    void brewsterIncidenceAngleChanged(double angleDegrees);
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool event(QEvent* event) override;
private:
    QPointF polarizerCenter(double fraction) const;   // Malus-row centres, as paintDiagram places them
    bool isNearAxis(const QPointF& point, const QPointF& center, double angleDeg) const;
    QPointF brewsterInterfacePoint() const;
    double brewsterRayLength() const;
    bool isNearBrewsterRay(const QPointF& point) const;
    double axisAngleFromPoint(const QPointF& point, const QPointF& center) const;
    void updateCursor(const QPointF& point);
    PolarizationInput m_in;
    int m_dragKind = 0;                               // 0 none, 1 middle (θ₂), 2 analyzer (θ), 3 Brewster ray
};

/// Thick lens: the real glass shape with both vertices, the principal planes H1/H2, the focal points and
/// the marginal-ray spherical aberration (the paraxial focus and the marginal crossing are both marked).
class ThickLensCanvas : public GridCanvas {
    Q_OBJECT
public:
    explicit ThickLensCanvas(QWidget* p = nullptr) : GridCanvas(p) {
        setMinimumSize(220, 230);
        setCursor(Qt::OpenHandCursor);
    }
    void setInput(const ThickLensInput& in) { m_in = in; update(); }
protected:
    void paintDiagram(QPainter& p, const QRectF& area) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    bool event(QEvent* event) override;
private:
    ThickLensInput m_in;
    double m_zoom = 1.0;
    QPointF m_pan;
    QPointF m_lastPanPoint;
    bool m_panning = false;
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
