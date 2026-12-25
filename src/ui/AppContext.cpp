#include "AppContext.h"

#include "data/UserDataBackup.h"

#include <QTime>

#include <algorithm>

namespace phy104 {
namespace {

/// The Equation Lab writes the session after this much silence. Longer than the 700 ms of the notes editor: a LaTeX
/// writer pauses between tokens, and every write is a blocking round trip through the session store.
constexpr int kEquationsSaveDelayMs = 1500;

} // namespace

AppContext::AppContext(OpticsPresets p, std::vector<ReferenceTopic> t, std::string unit,
                       std::unique_ptr<ISessionStore> store, QString file)
    : presets(std::move(p)), topics(std::move(t)), unitDiscipline(std::move(unit)),
      sessionFile(std::move(file)), m_store(std::move(store)) {
    if (m_store && m_store->load(log)) m_lastSaved = "restored";      // previous session
    m_equationsTimer.setSingleShot(true);
    m_equationsTimer.setInterval(kEquationsSaveDelayMs);
    connect(&m_equationsTimer, &QTimer::timeout, this, [this] { saveSession(); });
}

void AppContext::publish(const Snapshot& snapshot) {
    log.setSnapshot(snapshot);
    m_lastSeries[snapshot.experiment] = snapshot.series;       // what a saved run of this page will carry
    emit snapshotChanged();
}

void AppContext::recordRun(const QString& experiment, const QString& description, const QString& result, bool valid) {
    RunRecord& run = log.addRun(experiment.toStdString(), description.toStdString(), result.toStdString(), valid);
    auto series = m_lastSeries.find(experiment.toStdString());
    if (series != m_lastSeries.end() && !series->second.rows.empty())
        run.series = series->second;                           // the sweep stays attached to its run
    emit runsChanged();
    saveSession();
    // The run label and the computed result are shown as they are: neither is an interface sentence.
    emit userMessage(QString(" ") + QString::fromStdString(SessionLog::runLabel(log.runs().back().id)) + QString(" ") + result);
}

bool AppContext::deleteRun(int id) {
    if (!log.removeRun(id)) return false;
    emit runsChanged();
    saveSession();
    emit userMessage(QString(" ") + QString::fromStdString(SessionLog::runLabel(id)));
    return true;
}

void AppContext::setNotes(const QString& markdown) {
    log.setNotes(markdown.toStdString());
    saveSession();
    emit notesSaved();
}

void AppContext::setEquations(std::vector<std::string> equations) {
    log.setEquations(std::move(equations));                           // in memory at once
    m_equationsTimer.start();                                         // on disk after the next pause: a crash loses at most that pause
}

void AppContext::appendNotes(const QString& markdown) {
    QString text = QString::fromStdString(log.notes());
    if (!text.isEmpty() && !text.endsWith('\n')) text += '\n';
    setNotes(text + (text.isEmpty() ? "" : "\n") + markdown);
    emit notesAppended();
    emit message("Sent to Notes");
}

void AppContext::recordExport(const ExportRecord& record) {
    log.setLastExport(record);
    saveSession();                                             // the recent export survives a restart
    emit exportRecorded();
    emit userMessage(QString(" ") + QString::fromStdString(record.path));
}

bool AppContext::saveSession() {
    if (!m_store) return false;
    const bool ok = m_store->save(log);
    if (ok) {
        m_lastSaved = QTime::currentTime().toString("HH:mm");
        m_equationsTimer.stop();                                     // this write already carries the equations that were waiting
    } else {
        emit userMessage(QString(" ") + sessionFile);                // the debounced write stays pending and tries again
    }
    return ok;
}

void AppContext::startNewSession() {
    m_equationsTimer.stop();               // a pending write belongs to the session being ended
    m_lastSeries.clear();                  // sweeps published by the old session must not attach to new runs
    log.startNewSession();
    saveSession();                         // the emptied session reaches disk before anything republishes into it
    emit runsChanged();
    emit snapshotChanged();
    emit notesAppended();                  // the notes editor reloads the (now empty) notes
    emit sessionReset();                   // the Equation Lab reloads its (now empty) equations
    emit message("New session started");
}

bool AppContext::backupUserData(const QString& destinationPath, QString* error) const {
    const auto* backup = dynamic_cast<const IUserDataBackup*>(m_store.get());
    if (!backup) {
        if (error) *error = QStringLiteral("This session store cannot be backed up.");
        return false;
    }
    return backup->backupTo(destinationPath, error);
}

QString AppContext::nextRunLabel() const {
    int next = 1;
    for (const auto& r : log.runs()) next = std::max(next, r.id + 1);
    return QString(" ") + QString::number(next).rightJustified(3, '0');
}

} // namespace phy104
