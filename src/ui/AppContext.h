#pragma once
#include "Repositories.h"
#include "SessionLog.h"
#include "SimulationEvents.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace phy104 {

/// State shared by all pages: the lab session, the optics presets, the formula reference,
/// and the autosave logic. Pages talk to the business layer through this object.
class AppContext : public PhysicsEventSource {
    Q_OBJECT
public:
    AppContext(OpticsPresets presets, std::vector<ReferenceTopic> topics, std::string unitDiscipline,
               std::unique_ptr<ISessionStore> store, QString sessionFile);

    SessionLog log;
    OpticsPresets presets;
    std::vector<ReferenceTopic> topics;
    std::string unitDiscipline;
    QString sessionFile;                         // display name, e.g. "user_data.sqlite3"

    /// An experiment page publishes what it currently shows (dashboard cards, export).
    void publish(const Snapshot& snapshot);
    /// "Calculate & Simulate": appends a run to the session and autosaves.
    void recordRun(const QString& experiment, const QString& description, const QString& result, bool valid);
    /// Dashboard: drops a saved calculation (and its sweep). Returns false when the id is unknown.
    bool deleteRun(int id);
    void setNotes(const QString& markdown);      // autosaves
    /// Equation Lab: replaces the written equations (LaTeX, in order) and writes the session after a typing pause.
    void setEquations(std::vector<std::string> equations);
    /// True while the debounced write of the equations is still pending.
    bool equationsSavePending() const { return m_equationsTimer.isActive(); }
    /// "Send to Notes": appends a Markdown block to the session notes, saves, and tells the notes page to reload.
    void appendNotes(const QString& markdown);
    /// Export modes share the latest file record in SQLite and report it here.
    void recordExport(const ExportRecord& record);
    /// Writes the session to the configured persistence store. Returns false (and emits message) on failure.
    bool saveSession();
    /// "New session" (confirmed on the dashboard): ends the current session — see
    /// SessionLog::startNewSession() — and writes the emptied log to the store at once, so a
    /// restart cannot resurrect the discarded session, then tells the editors to reload.
    void startNewSession();
    /// "Back up user data…": writes a validated snapshot of the whole user database (session, personal
    /// Study Hub notes and preferences) without overwriting an existing file. The caller flushes what
    /// is still on screen first. Returns false and describes the reason on failure.
    bool backupUserData(const QString& destinationPath, QString* error = nullptr) const;
    QString lastSavedTime() const { return m_lastSaved; }
    /// "RUN 014": the number the next saved calculation will get.
    QString nextRunLabel() const;

signals:
    void snapshotChanged();
    void runsChanged();
    void notesSaved();
    void notesAppended();                        // the notes text was changed from outside the editor
    void sessionReset();                         // a new session began: editors reload from the (empty) log
    void exportRecorded();                       // a file was exported: the "recent export" card refreshes
    void message(const QString& text);           // shown in the status bar
    void userMessage(const QString& text);       // a path or file name for the status bar: never translated
    void graphRequested(const QString& experiment);  // "Send to graph": show this experiment's chart in Graphing Tools

private:
    std::map<std::string, DataSeries> m_lastSeries;            // the sweep each screen published last
    std::unique_ptr<ISessionStore> m_store;
    QString m_lastSaved = "--:--";
    QTimer m_equationsTimer;                                 // debounced write of the Equation Lab text
};

} // namespace phy104
