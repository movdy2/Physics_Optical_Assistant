#include "SessionLog.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

namespace phy104 {

RunRecord& SessionLog::addRun(const std::string& experiment, const std::string& description,
                              const std::string& result, bool valid) {
    int next = 1;
    for (const auto& r : m_runs) next = std::max(next, r.id + 1);
    RunRecord run;                       // field by field: RunRecord gained `series`, so an aggregate
    run.id = next;                       // initialiser would trip -Wmissing-field-initializers
    run.experiment = experiment;
    run.description = description;
    run.result = result;
    run.valid = valid;
    m_runs.push_back(std::move(run));
    return m_runs.back();
}

std::vector<RunRecord> SessionLog::recent(std::size_t count) const {
    std::vector<RunRecord> out(m_runs.rbegin(), m_runs.rend());
    if (out.size() > count) out.resize(count);
    return out;
}

void SessionLog::restoreRuns(std::vector<RunRecord> runs) {
    m_runs.assign(std::make_move_iterator(runs.begin()), std::make_move_iterator(runs.end()));
}

bool SessionLog::removeRun(int id) {
    const auto it = std::find_if(m_runs.begin(), m_runs.end(), [id](const RunRecord& r) { return r.id == id; });
    if (it == m_runs.end()) return false;
    m_runs.erase(it);
    return true;
}

void SessionLog::setNotes(std::string text) {
    m_notes = std::move(text);
    for (auto& [name, snap] : m_snapshots) snap.notesContent = m_notes;
}

void SessionLog::setSnapshot(const Snapshot& snapshot) {
    Snapshot copy = snapshot;
    copy.notesContent = m_notes;
    m_snapshots[snapshot.experiment] = std::move(copy);
}

void SessionLog::restoreSnapshots(std::map<std::string, Snapshot> snapshots) {
    m_snapshots = std::move(snapshots);
    for (auto& [name, snap] : m_snapshots) snap.notesContent = m_notes;
}

const Snapshot* SessionLog::snapshot(const std::string& experiment) const {
    const auto it = m_snapshots.find(experiment);
    return it == m_snapshots.end() ? nullptr : &it->second;
}

void SessionLog::startNewSession() {
    m_runs.clear();
    m_snapshots.clear();
    m_notes.clear();
    m_equations.clear();
    m_lastExport = ExportRecord{};
    ++m_sessionNumber;
}

std::string SessionLog::runLabel(int id) {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "#%03d", id);
    return buffer;
}

} // namespace phy104
