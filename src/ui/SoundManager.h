#pragma once

#include "SimulationEvents.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>

#include <array>
#include <cstddef>
#include <cstdint>

class QSoundEffect;

namespace phy104 {

/// Preloaded, low-latency sound effects for simulation and the existing app UI.
///
/// SoundManager owns its QSoundEffects and listens to PhysicsEventSource signals for simulation
/// events. MainWindow requests the existing button/navigation sounds, while optical canvases report
/// completed drag interactions through their UI signal. The clips are read from `assets/sounds`.
class SoundManager final : public QObject {
    Q_OBJECT
public:
    enum class SoundId : std::uint8_t {
        Collision,
        Bounce,
        Launch,
        GravityOn,
        GravityOff,
        Reset,
        ButtonClick,
        PageNavigate,
        ItemMove,
        Count
    };
    Q_ENUM(SoundId)

    explicit SoundManager(QObject* parent = nullptr);
    ~SoundManager() override = default;

    /// Preload the optional WAV clips. Missing files are warned about and left disabled.
    /// Calling this more than once is safe.
    void loadAll();
    /// Play a preloaded clip unless it is muted or still inside its per-sound cooldown.
    void play(SoundId id);

    /// Set normalized effect volume in [0, 1]; out-of-range values are clamped, non-finite values become silence.
    void setVolume(float volume);
    float volume() const { return m_volume; }
    void setMuted(bool muted);
    bool isMuted() const { return m_muted; }

    /// Connect (or replace) the simulation event source using typed Qt signal/slot connections.
    void connectPhysicsEvents(PhysicsEventSource* source);

public slots:
    void onCollisionOccurred();
    void onBounceOccurred();
    void onGravityChanged(bool enabled);
    void onBodySpawned();
    void onSimulationReset();

signals:
    /// Logical, unmuted effect request emitted before optional-asset/readiness checks.
    /// This observes routing; it is not confirmation of audible playback.
    void effectRequested(SoundId id);
    void mutedChanged(bool muted);
    /// Emitted after a clamped volume change has been applied to the loaded effects.
    void volumeChanged(float volume);

private:
    static constexpr std::size_t kSoundCount = static_cast<std::size_t>(SoundId::Count);
    static constexpr qint64 kCooldownMs = 50;

    struct SoundEntry {
        QSoundEffect* effect = nullptr;
        qint64 lastPlayedMs = -kCooldownMs;
    };

    static std::size_t indexOf(SoundId id);
    QString soundDirectory() const;

    std::array<SoundEntry, kSoundCount> m_sounds{};
    QElapsedTimer m_clock;
    QPointer<PhysicsEventSource> m_eventSource;
    float m_volume = 0.65F;
    bool m_muted = false;
    bool m_loaded = false;
};

} // namespace phy104
