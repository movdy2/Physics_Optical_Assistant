#pragma once
#include "ExperimentReports.h"
#include "WaveExperiments.h"
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace phy104 {

/// One saved calculation ("run") shown in the dashboard table.
struct RunRecord {
    int id = 0;
    std::string experiment;     // "Refraction & TIR"
    std::string description;    // "Glass → air / 30°"
    std::string result;         // "θ₂ = 48.5904°"
    bool valid = true;
    DataSeries series;          // the sweep the page published for this run (empty in old sessions)
};

/// What an experiment page is currently showing (used for export and the dashboard cards).
struct Snapshot {
    std::string experiment;
    std::vector<std::pair<std::string, std::string>> parameters;
    std::vector<LcdRegister> registers;
    std::string headline;
    DataSeries series;          // measurement table for export
    std::string notesContent;   // the study notes (Markdown) carried with this snapshot
    ChartData chart{};          // the page's own line chart (model pages); empty for table-only pages
};

/// The last file the Export page wrote ("recent export" card). Remembered in the SQLite session,
/// so it is still there after a restart.
struct ExportRecord {
    std::string path;           // full path of the file
    std::string format;         // "Excel (.xls)" or "CSV (.csv)"; older sessions may store .xlsx
    std::string series;         // id of the exported DataSeries, e.g. "refraction"
    std::string when;           // "13 Nov 2026 · 01:42"
    int rows = 0;
    int columns = 0;
};

/// In-memory state of the lab session: saved runs, session notes and the latest snapshot
/// of every experiment. Persistence is done by the data layer.
class SessionLog {
public:
    /// Appends a run; ids continue after the highest existing id. The reference stays valid while
    /// further runs are added; removeRun() and restoreRuns() end its lifetime.
    RunRecord& addRun(const std::string& experiment, const std::string& description,
                      const std::string& result, bool valid);

    const std::deque<RunRecord>& runs() const { return m_runs; }
    int savedCalculations() const { return static_cast<int>(m_runs.size()); }
    /// Newest first, at most `count` entries.
    std::vector<RunRecord> recent(std::size_t count) const;
    void restoreRuns(std::vector<RunRecord> runs);
    /// Drops one saved calculation (the dashboard's "delete run"); false when the id is unknown.
    bool removeRun(int id);

    /// Stores the snapshot; its `notesContent` is stamped with the current notes.
    void setSnapshot(const Snapshot& snapshot);
    const Snapshot* snapshot(const std::string& experiment) const;
    const std::map<std::string, Snapshot>& snapshots() const { return m_snapshots; }
    /// Used when a session file is loaded: snapshots are restored and re-stamped with the notes.
    void restoreSnapshots(std::map<std::string, Snapshot> snapshots);

    /// Sets the study notes (Markdown). The text is also copied into every snapshot's `notesContent`,
    /// so a snapshot always carries the notes that were current when it was taken.
    void setNotes(std::string text);
    const std::string& notes() const { return m_notes; }

    /// Equation Lab: the written equations (LaTeX), in order.
    const std::vector<std::string>& equations() const { return m_equations; }
    void setEquations(std::vector<std::string> list) { m_equations = std::move(list); }

    /// Latest export across all formats (empty path = nothing exported yet).
    const ExportRecord& lastExport() const { return m_lastExport; }
    bool hasExport() const { return !m_lastExport.path.empty(); }
    void setLastExport(ExportRecord record) { m_lastExport = std::move(record); }

    int sessionNumber() const { return m_sessionNumber; }
    void setSessionNumber(int n) { m_sessionNumber = n; }

    /// Starts a fresh session (the dashboard's "New session"): drops every saved run, snapshot,
    /// the session notes, the Equation Lab equations and the last-export record, and advances the
    /// session number by one. Run ids restart from 1 (they continue after the highest existing
    /// id, and there are none left). The caller is responsible for warning about the discard and
    /// for saving the emptied log.
    void startNewSession();

    /// "#014"
    static std::string runLabel(int id);

private:
    std::deque<RunRecord> m_runs;      // a deque: a reference to a run survives the next addRun()
    std::map<std::string, Snapshot> m_snapshots;
    std::string m_notes;
    std::vector<std::string> m_equations;
    ExportRecord m_lastExport;
    int m_sessionNumber = 7;
};

} // namespace phy104
