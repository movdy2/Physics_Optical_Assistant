#pragma once

#include <QObject>

namespace phy104 {

/// Qt-only event contract for live simulations. Keep this at the UI boundary: the numerical
/// optics/core layer remains independent of Qt, while QObject-based simulation producers can
/// publish events without knowing about audio or other UI services.
class PhysicsEventSource : public QObject {
    Q_OBJECT
public:
    explicit PhysicsEventSource(QObject* parent = nullptr) : QObject(parent) {}

signals:
    void collisionOccurred();
    void bounceOccurred();
    void gravityChanged(bool enabled);
    void bodySpawned();
    void simulationReset();
};

} // namespace phy104
