#include "SoundManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QSoundEffect>
#include <QStringList>
#include <QUrl>
#include <QDebug>

#include <algorithm>
#include <cmath>

namespace phy104 {
namespace {

struct SoundSpec {
    SoundManager::SoundId id;
    const char* fileName;
};

constexpr std::array<SoundSpec, static_cast<std::size_t>(SoundManager::SoundId::Count)> kSoundFiles{{
    {SoundManager::SoundId::Collision, "collision.wav"},
    {SoundManager::SoundId::Bounce, "bounce.wav"},
    {SoundManager::SoundId::Launch, "launch.wav"},
    {SoundManager::SoundId::GravityOn, "gravity_on.wav"},
    {SoundManager::SoundId::GravityOff, "gravity_off.wav"},
    {SoundManager::SoundId::Reset, "reset.wav"},
    {SoundManager::SoundId::ButtonClick, "button_click.wav"},
    {SoundManager::SoundId::PageNavigate, "page_navigate.wav"},
    {SoundManager::SoundId::ItemMove, "item_move.wav"},
}};

} // namespace

// Deterministic screenshot runs (main.cpp sets PHY104_NO_ANIMATIONS for --screenshots) must stay
// silent: the same signal ThemeManager::animationsEnabled consults, mirrored here so the audio
// layer is safe for any caller, not only MainWindow's load gating.
bool deterministicScreenshotRun() {
    const QString setting = qEnvironmentVariable("PHY104_NO_ANIMATIONS");
    return !(setting.isEmpty() || setting == QStringLiteral("0") ||
             setting.compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0);
}

SoundManager::SoundManager(QObject* parent) : QObject(parent) {
    m_clock.start();
}

std::size_t SoundManager::indexOf(SoundId id) {
    return static_cast<std::size_t>(id);
}

QString SoundManager::soundDirectory() const {
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("assets/sounds"));
}

void SoundManager::loadAll() {
    if (m_loaded || deterministicScreenshotRun()) return; // headless capture runs need no audio init
    m_loaded = true;

    const QDir directory(soundDirectory());
    QStringList missingFiles;
    for (const SoundSpec& spec : kSoundFiles) {
        const QString filePath = directory.filePath(QString::fromLatin1(spec.fileName));
        const QFileInfo fileInfo(filePath);
        if (!fileInfo.exists() || !fileInfo.isFile()) {
            missingFiles.push_back(QString::fromLatin1(spec.fileName));
            continue;
        }

        auto* effect = new QSoundEffect(this);
        effect->setLoopCount(1);
        effect->setVolume(m_volume);
        effect->setMuted(m_muted);
        m_sounds[indexOf(spec.id)].effect = effect;

        connect(effect, &QSoundEffect::statusChanged, this, [effect, filePath] {
            if (effect->status() == QSoundEffect::Error) {
                qWarning().noquote() << "SoundManager: could not load sound effect:" << filePath;
            }
        });
        effect->setSource(QUrl::fromLocalFile(fileInfo.absoluteFilePath()));
    }

    if (!missingFiles.isEmpty()) {
        // App/test windows can be recreated several times in one process. Report a missing set once
        // per path rather than flooding the log on each window construction.
        static QSet<QString> warnedMissingSets;
        const QString warningKey = directory.absolutePath() + QLatin1Char('\n') + missingFiles.join(QLatin1Char('\n'));
        if (!warnedMissingSets.contains(warningKey)) {
            warnedMissingSets.insert(warningKey);
            qWarning().noquote() << "SoundManager: sound files missing under"
                                 << directory.absolutePath() << "(" << missingFiles.join(QStringLiteral(", "))
                                 << "); affected effects will be silent.";
        }
    }
}

void SoundManager::play(SoundId id) {
    // Deterministic screenshot runs stay silent: not even a request is routed while the
    // capture helper drives the UI, so nothing can depend on audio side effects there.
    if (deterministicScreenshotRun()) return;
    const std::size_t index = indexOf(id);
    if (index >= m_sounds.size() || m_muted) return;

    // This reports the semantic request, not successful playback: clips are optional and may still
    // be loading, unavailable, or inside their cooldown. Keeping it ahead of those checks makes
    // event routing observable without making the physics/UI layer depend on audio hardware.
    emit effectRequested(id);
    if (!m_loaded) return;

    SoundEntry& entry = m_sounds[index];
    if (!entry.effect || entry.effect->status() != QSoundEffect::Ready) return;

    const qint64 now = m_clock.elapsed();
    if (now - entry.lastPlayedMs < kCooldownMs) return;
    entry.lastPlayedMs = now;
    entry.effect->play();
}

void SoundManager::setVolume(float volume) {
    const float safeVolume = std::isfinite(volume) ? std::clamp(volume, 0.0F, 1.0F) : 0.0F;
    if (m_volume == safeVolume) return;
    m_volume = safeVolume;
    for (const SoundEntry& entry : m_sounds)
        if (entry.effect) entry.effect->setVolume(m_volume);
    emit volumeChanged(m_volume);
}

void SoundManager::setMuted(bool muted) {
    if (m_muted == muted) return;
    m_muted = muted;
    for (const SoundEntry& entry : m_sounds)
        if (entry.effect) entry.effect->setMuted(m_muted);
    emit mutedChanged(m_muted);
}

void SoundManager::connectPhysicsEvents(PhysicsEventSource* source) {
    if (m_eventSource.data() == source) return;
    if (m_eventSource) disconnect(m_eventSource.data(), nullptr, this, nullptr);
    m_eventSource = source;
    if (!source) return;

    connect(source, &PhysicsEventSource::collisionOccurred,
            this, &SoundManager::onCollisionOccurred);
    connect(source, &PhysicsEventSource::bounceOccurred,
            this, &SoundManager::onBounceOccurred);
    connect(source, &PhysicsEventSource::gravityChanged,
            this, &SoundManager::onGravityChanged);
    connect(source, &PhysicsEventSource::bodySpawned,
            this, &SoundManager::onBodySpawned);
    connect(source, &PhysicsEventSource::simulationReset,
            this, &SoundManager::onSimulationReset);
}

void SoundManager::onCollisionOccurred() {
    play(SoundId::Collision);
}

void SoundManager::onBounceOccurred() {
    play(SoundId::Bounce);
}

void SoundManager::onGravityChanged(bool enabled) {
    play(enabled ? SoundId::GravityOn : SoundId::GravityOff);
}

void SoundManager::onBodySpawned() {
    play(SoundId::Launch);
}

void SoundManager::onSimulationReset() {
    play(SoundId::Reset);
}

} // namespace phy104
