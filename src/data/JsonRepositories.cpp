#include "JsonRepositories.h"
#include "JsonLoader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace phy104 {
namespace {

// Reads a string field; throws a readable error if the key is missing (helps find typos in JSON).
std::string str(const QJsonObject& o, const char* key, bool required = true) {
    if (!o.contains(key)) {
        if (required) throw std::runtime_error(std::string("Missing key \"") + key + "\" in JSON object");
        return {};
    }
    return o.value(key).toString().toStdString();
}

std::vector<std::string> strList(const QJsonValue& v) {
    std::vector<std::string> out;
    for (const auto& item : v.toArray()) out.push_back(item.toString().toStdString());
    return out;
}

} // namespace

std::vector<Formula> JsonFormulaRepository::loadAll() const {
    std::vector<Formula> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("formulas").toArray()) {
        const QJsonObject o = item.toObject();
        Formula f;
        f.id = str(o, "id");
        f.name = str(o, "name");
        f.equation = str(o, "equation");
        f.latex = str(o, "latex", false);
        f.chapter = str(o, "chapter");
        f.noSolutionHint = str(o, "noSolutionHint", false);
        const QJsonObject units = o.value("units").toObject();
        for (auto it = units.begin(); it != units.end(); ++it)
            f.unitOverrides[it.key().toStdString()] = it.value().toString().toStdString();
        result.push_back(std::move(f));
    }
    return result;
}

std::vector<Variable> JsonVariableRepository::loadAll() const {
    std::vector<Variable> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("variables").toArray()) {
        const QJsonObject o = item.toObject();
        Variable v;
        v.id = str(o, "id");
        v.display = str(o, "symbol");
        v.name = str(o, "name");
        v.unit = str(o, "unit", false);
        v.description = str(o, "description", false);
        v.latex = str(o, "latex", false);
        result.push_back(std::move(v));
    }
    return result;
}

std::vector<Chapter> JsonChapterRepository::loadAll() const {
    std::vector<Chapter> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("chapters").toArray()) {
        const QJsonObject o = item.toObject();
        result.push_back({str(o, "id"), str(o, "title"), o.value("order").toInt()});
    }
    return result;
}

std::vector<PhysicsConstant> JsonConstantsRepository::loadAll() const {
    std::vector<PhysicsConstant> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("constants").toArray()) {
        const QJsonObject o = item.toObject();
        PhysicsConstant c;
        c.id = str(o, "id");
        c.symbol = str(o, "symbol");
        c.name = str(o, "name");
        if (!o.contains("value") || !o.value("value").isDouble())
            throw std::runtime_error(std::string("Missing or invalid key \"value\" in JSON constant ") + c.id);
        c.value = o.value("value").toDouble();          // numbers in JSON, not strings
        c.unit = str(o, "unit", false);
        c.description = str(o, "description", false);
        result.push_back(std::move(c));
    }
    return result;
}

OpticsPresets JsonPresetsRepository::load() const {
    const QJsonObject root = JsonLoader::loadObject(m_path);
    OpticsPresets presets;
    for (const auto& item : root.value("media").toArray()) {
        const QJsonObject o = item.toObject();
        presets.media.push_back({str(o, "id"), str(o, "name"), o.value("n").toDouble(1.0),
                                 o.value("cauchyA").toDouble(), o.value("cauchyB").toDouble()});
    }
    for (const auto& item : root.value("sources").toArray()) {
        const QJsonObject o = item.toObject();
        presets.sources.push_back({str(o, "id"), str(o, "name"), o.value("wavelengthNm").toDouble(550.0)});
    }
    return presets;
}

std::vector<ReferenceTopic> JsonReferenceRepository::loadAll() const {
    std::vector<ReferenceTopic> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("topics").toArray()) {
        const QJsonObject o = item.toObject();
        result.push_back({str(o, "title"), strList(o.value("equations")), str(o, "note", false)});
    }
    return result;
}

std::vector<StudyTopic> JsonStudyHubRepository::loadAll() const {
    std::vector<StudyTopic> topics;
    for (const auto& item : JsonLoader::loadArray(m_path)) {
        const QJsonObject o = item.toObject();
        StudyTopic topic;
        topic.id = str(o, "id", false);
        topic.title = str(o, "title");
        topic.chapter = str(o, "chapter", false);
        topic.summary = str(o, "summary");
        for (const auto& r : o.value("rules").toArray()) {
            const QJsonObject rule = r.toObject();
            topic.rules.push_back({str(rule, "formula"), str(rule, "explain", false)});
        }
        for (const auto& c : o.value("constants").toArray()) {
            const QJsonObject constant = c.toObject();
            topic.constants.push_back({str(constant, "name"), str(constant, "value")});
        }
        topics.push_back(std::move(topic));
    }
    return topics;
}

std::vector<StudyNote> JsonStudyNotesRepository::loadAll() const {
    const QJsonObject root = JsonLoader::loadObject(m_path);
    const QJsonValue notesValue = root.value("notes");
    if (!notesValue.isArray())
        throw std::runtime_error(std::string("Missing or invalid notes array in ") + m_path.toStdString());

    std::vector<StudyNote> notes;
    const QJsonArray array = notesValue.toArray();
    notes.reserve(static_cast<std::size_t>(array.size()));
    for (const QJsonValue& item : array) {
        if (!item.isObject())
            throw std::runtime_error(std::string("Invalid study note in ") + m_path.toStdString() + ": expected an object");
        const QJsonObject object = item.toObject();
        if (!object.value("content").isArray() || !object.value("equations").isArray())
            throw std::runtime_error(std::string("Invalid study note in ") + m_path.toStdString() + ": content and equations must be arrays");

        StudyNote note;
        note.id = str(object, "id");
        note.chapter = str(object, "chapter");
        note.type = str(object, "type");
        note.title = str(object, "title");
        note.content = strList(object.value("content"));
        note.equations = strList(object.value("equations"));
        notes.push_back(std::move(note));
    }
    return notes;
}

bool loadStudyHubNotes(const QString& path, QMap<QString, StudyHubNote>& notes, QString* error) {
    const QFileInfo info(path);
    if (!info.exists()) {
        notes.clear();
        if (error) error->clear();
        return true;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) *error = "Could not parse Study Hub notes JSON: " + parseError.errorString();
        return false;
    }
    if (!doc.isObject()) {
        if (error) *error = "Study Hub notes file must contain a JSON object.";
        return false;
    }
    const QJsonObject root = doc.object();
    if (root.value("format").toString() != "phy104-study-hub-notes") {
        if (error) *error = "Study Hub notes file has an unknown format.";
        return false;
    }
    const QJsonValue versionValue = root.value("version");
    if (!versionValue.isUndefined() && !versionValue.isDouble()) {
        if (error) *error = "Study Hub notes version must be a number.";
        return false;
    }
    const double versionNumber = versionValue.isUndefined() ? 1.0 : versionValue.toDouble();
    if (versionNumber != 1.0 && versionNumber != 2.0) {
        if (error) *error = "Unsupported Study Hub notes version: " + QString::number(versionNumber);
        return false;
    }
    const int version = static_cast<int>(versionNumber);
    if (!root.value("notes").isObject()) {
        if (error) *error = "Study Hub notes file is missing its notes object.";
        return false;
    }

    QMap<QString, StudyHubNote> loaded;
    const QJsonObject stored = root.value("notes").toObject();
    for (auto it = stored.begin(); it != stored.end(); ++it) {
        StudyHubNote note;
        if (version == 1 && it.value().isString()) {  // version 1: a chapter stored only its note text
            note.text = it.value().toString().toStdString();
        } else if (version == 2 && it.value().isObject()) { // version 2: note text and summary are separate
            const QJsonObject entry = it.value().toObject();
            if ((entry.contains("text") && !entry.value("text").isString()) ||
                (entry.contains("summary") && !entry.value("summary").isString())) {
                if (error) *error = "A Study Hub note has an invalid text or summary field.";
                return false;
            }
            note.text = entry.value("text").toString().toStdString();
            note.summary = entry.value("summary").toString().toStdString();
        } else {
            if (error) *error = "A Study Hub note entry does not match its declared version.";
            return false;
        }
        if (!note.text.empty() || !note.summary.empty()) loaded.insert(it.key(), std::move(note));
    }
    notes = std::move(loaded);
    if (error) error->clear();
    return true;
}

bool saveStudyHubNotes(const QString& path, const QMap<QString, StudyHubNote>& notes, QString* error) {
    QMap<QString, StudyHubNote> previous;
    if (!loadStudyHubNotes(path, previous, error)) return false;
    QJsonObject stored;
    for (auto it = notes.begin(); it != notes.end(); ++it) {
        const StudyHubNote& note = it.value();
        stored.insert(it.key(), QJsonObject{{"text", QString::fromStdString(note.text)},
                                            {"summary", QString::fromStdString(note.summary)}});
    }
    const QJsonObject root{{"format", "phy104-study-hub-notes"}, {"version", 2}, {"notes", stored}};
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) *error = file.errorString();
        return false;
    }
    if (file.write(bytes) != bytes.size()) {
        if (error) *error = file.errorString();
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (error) *error = file.errorString();
        return false;
    }
    if (error) error->clear();
    return true;
}

std::string JsonReferenceRepository::unitDiscipline() const {
    const QJsonObject o = JsonLoader::loadObject(m_path).value("unitDiscipline").toObject();
    return str(o, "title", false) + std::string("\n") + str(o, "text", false);
}

namespace {

QJsonObject registerToJson(const LcdRegister& r) {
    auto list = [](const std::vector<std::string>& v) { QJsonArray a; for (const auto& s : v) a.append(QString::fromStdString(s)); return a; };
    return {{"title", QString::fromStdString(r.title)}, {"mode", QString::fromStdString(r.mode)}, {"resultFirst", r.resultFirst},
            {"lines", list(r.lines)}, {"resultLabel", QString::fromStdString(r.resultLabel)}, {"resultValue", QString::fromStdString(r.resultValue)},
            {"extraLines", list(r.extraLines)}, {"footer", QString::fromStdString(r.footer)}, {"isError", r.isError}};
}

LcdRegister registerFromJson(const QJsonObject& o) {
    LcdRegister r;
    r.title = o.value("title").toString().toStdString();
    r.mode = o.value("mode").toString("DEG").toStdString();
    r.resultFirst = o.value("resultFirst").toBool();
    r.lines = strList(o.value("lines"));
    r.resultLabel = o.value("resultLabel").toString().toStdString();
    r.resultValue = o.value("resultValue").toString().toStdString();
    r.extraLines = strList(o.value("extraLines"));
    r.footer = o.value("footer").toString().toStdString();
    r.isError = o.value("isError").toBool();
    return r;
}

QJsonObject seriesToJson(const DataSeries& s);
DataSeries seriesFromJson(const QJsonObject& o);

bool hasSeriesData(const DataSeries& s) {
    return !s.id.empty() || !s.name.empty() || !s.description.empty() || !s.note.empty() ||
        !s.headers.empty() || !s.rows.empty() || !s.analysis.empty();
}

QJsonObject snapshotToJson(const Snapshot& s) {
    QJsonArray params, regs;
    for (const auto& [k, v] : s.parameters) params.append(QJsonObject{{"name", QString::fromStdString(k)}, {"value", QString::fromStdString(v)}});
    for (const LcdRegister& r : s.registers) regs.append(registerToJson(r));
    QJsonObject result{{"experiment", QString::fromStdString(s.experiment)}, {"headline", QString::fromStdString(s.headline)},
                       {"parameters", params}, {"registers", regs}, {"notesContent", QString::fromStdString(s.notesContent)}};
    if (hasSeriesData(s.series)) result.insert("series", seriesToJson(s.series));
    return result;
}

/// A saved run keeps the sweep it produced, so two runs can be overlaid later.
QJsonObject seriesToJson(const DataSeries& s) {
    QJsonArray headers, rows, analysis;
    for (const auto& h : s.headers) headers.append(QString::fromStdString(h));
    for (const auto& [name, value] : s.analysis)
        analysis.append(QJsonObject{{"name", QString::fromStdString(name)}, {"value", QString::fromStdString(value)}});
    for (const auto& row : s.rows) {
        QJsonArray cells;
        for (double v : row) cells.append(std::isfinite(v) ? QJsonValue(v) : QJsonValue(QJsonValue::Null));
        rows.append(cells);
    }
    return {{"id", QString::fromStdString(s.id)}, {"name", QString::fromStdString(s.name)},
            {"description", QString::fromStdString(s.description)}, {"note", QString::fromStdString(s.note)},
            {"headers", headers}, {"rows", rows}, {"analysis", analysis}};
}

DataSeries seriesFromJson(const QJsonObject& o) {
    DataSeries s;
    s.id = o.value("id").toString().toStdString();
    s.name = o.value("name").toString().toStdString();
    s.description = o.value("description").toString().toStdString();
    s.note = o.value("note").toString().toStdString();
    for (const auto& v : o.value("analysis").toArray()) {
        const QJsonObject item = v.toObject();
        s.analysis.emplace_back(item.value("name").toString().toStdString(), item.value("value").toString().toStdString());
    }
    for (const auto& h : o.value("headers").toArray()) s.headers.push_back(h.toString().toStdString());
    for (const auto& rv : o.value("rows").toArray()) {
        std::vector<double> row;
        for (const auto& cell : rv.toArray()) row.push_back(cell.isNull() ? kNaN : cell.toDouble());
        s.rows.push_back(std::move(row));
    }
    return s;
}

Snapshot snapshotFromJson(const QJsonObject& o) {
    Snapshot s;
    s.experiment = o.value("experiment").toString().toStdString();
    s.headline = o.value("headline").toString().toStdString();
    for (const auto& v : o.value("parameters").toArray()) {
        const QJsonObject p = v.toObject();
        s.parameters.emplace_back(p.value("name").toString().toStdString(), p.value("value").toString().toStdString());
    }
    for (const auto& v : o.value("registers").toArray()) s.registers.push_back(registerFromJson(v.toObject()));
    if (o.contains("series")) s.series = seriesFromJson(o.value("series").toObject());
    s.notesContent = o.value("notesContent").toString().toStdString();
    return s;
}

/// Upgrade older files one schema version at a time. Fields introduced over time remain optional,
/// while fields for removed features (legacy drawing payloads) are intentionally discarded.
bool migrateSession(QJsonObject& root, int& sourceVersion) {
    const QJsonValue storedVersion = root.value("version");
    int targetVersion = 0;
    if (storedVersion.isUndefined()) {
        targetVersion = 1; // earliest unversioned .phy sessions used the same root format marker
    } else {
        if (!storedVersion.isDouble()) return false;
        const double numericVersion = storedVersion.toDouble();
        if (!std::isfinite(numericVersion) || numericVersion < 1 ||
            numericVersion > kCurrentSessionFormatVersion || numericVersion != std::floor(numericVersion)) return false;
        targetVersion = static_cast<int>(numericVersion);
    }
    if (targetVersion < 1 || targetVersion > kCurrentSessionFormatVersion) return false;
    sourceVersion = targetVersion;

    while (targetVersion < kCurrentSessionFormatVersion) {
        switch (targetVersion) {
        case 1:
            if (!root.value("runs").isArray()) root.insert("runs", QJsonArray{});
            if (!root.value("notes").isString()) root.insert("notes", QString{});
            targetVersion = 2;
            break;
        case 2:
            if (!root.value("equations").isArray()) root.insert("equations", QJsonArray{});
            targetVersion = 3;
            break;
        case 3:
            if (!root.value("recentExport").isObject()) root.insert("recentExport", QJsonObject{});
            targetVersion = 4;
            break;
        case 4:
            // Version 5 added optional per-run series. Existing runs without a series remain valid.
            targetVersion = 5;
            break;
        case 5:
            root.remove("drawing"); // drawing support was removed; keep the rest of the session intact
            targetVersion = 6;
            break;
        case 6:
            if (!root.value("snapshots").isArray()) root.insert("snapshots", QJsonArray{});
            if (!root.value("equations").isArray()) root.insert("equations", QJsonArray{});
            if (!root.value("recentExport").isObject()) root.insert("recentExport", QJsonObject{});
            root.remove("drawing");
            targetVersion = kCurrentSessionFormatVersion;
            break;
        default:
            return false;
        }
    }
    root.insert("version", targetVersion);
    return true;
}

} // namespace

QJsonObject sessionDocument(const SessionLog& log) {
    QJsonArray runs;
    for (const RunRecord& r : log.runs()) {
        QJsonObject run{{"id", r.id}, {"experiment", QString::fromStdString(r.experiment)},
                        {"description", QString::fromStdString(r.description)},
                        {"result", QString::fromStdString(r.result)}, {"valid", r.valid}};
        if (!r.series.rows.empty() || !r.series.headers.empty()) run.insert("series", seriesToJson(r.series));
        runs.append(run);
    }
    QJsonArray equations;
    for (const std::string& e : log.equations()) equations.append(QString::fromStdString(e));
    QJsonArray snapshots;
    for (const auto& [name, snap] : log.snapshots()) snapshots.append(snapshotToJson(snap));
    QJsonObject recentExport;                                  // the "recent export" card of the Export page
    if (log.hasExport()) {
        const ExportRecord& e = log.lastExport();
        recentExport = {{"path", QString::fromStdString(e.path)}, {"format", QString::fromStdString(e.format)},
                        {"series", QString::fromStdString(e.series)}, {"when", QString::fromStdString(e.when)},
                        {"rows", e.rows}, {"columns", e.columns}};
    }
    return {{"format", "phy104-session"}, {"version", kCurrentSessionFormatVersion}, {"session", log.sessionNumber()},
            {"notes", QString::fromStdString(log.notes())}, {"runs", runs}, {"snapshots", snapshots},
            {"equations", equations}, {"recentExport", recentExport}};
}

QByteArray sessionDocumentBytes(const SessionLog& log) {
    return QJsonDocument(sessionDocument(log)).toJson(QJsonDocument::Indented);
}

void sessionLogFromDocument(const QJsonObject& root, SessionLog& log) {
    SessionLog loaded;
    std::vector<RunRecord> runs;
    for (const auto& item : root.value("runs").toArray()) {
        const QJsonObject o = item.toObject();
        RunRecord run;
        run.id = o.value("id").toInt();
        run.experiment = str(o, "experiment", false);
        run.description = str(o, "description", false);
        run.result = str(o, "result", false);
        run.valid = o.value("valid").toBool(true);
        if (o.contains("series")) run.series = seriesFromJson(o.value("series").toObject());   // introduced in version 5
        runs.push_back(std::move(run));
    }
    loaded.restoreRuns(std::move(runs));
    loaded.setNotes(root.value("notes").toString().toStdString());
    std::map<std::string, Snapshot> snapshots;
    for (const auto& v : root.value("snapshots").toArray()) {
        Snapshot snap = snapshotFromJson(v.toObject());
        snapshots[snap.experiment] = std::move(snap);
    }
    loaded.restoreSnapshots(std::move(snapshots));                // re-stamped with the loaded notes
    loaded.setSessionNumber(root.value("session").toInt(loaded.sessionNumber()));
    std::vector<std::string> equations;
    for (const auto& e : root.value("equations").toArray()) equations.push_back(e.toString().toStdString());
    loaded.setEquations(std::move(equations));
    const QJsonObject recent = root.value("recentExport").toObject();
    if (!recent.isEmpty()) {
        ExportRecord e;
        e.path = str(recent, "path", false);
        e.format = str(recent, "format", false);
        e.series = str(recent, "series", false);
        e.when = str(recent, "when", false);
        e.rows = recent.value("rows").toInt();
        e.columns = recent.value("columns").toInt();
        loaded.setLastExport(std::move(e));
    }
    log = std::move(loaded); // parse/validate first so a rejected document leaves the live session untouched
}

bool decodeSessionDocument(const QByteArray& bytes, SessionLog& log, int* sourceVersion, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject() ||
        doc.object().value("format").toString() != "phy104-session") {
        if (error) *error = parseError.error != QJsonParseError::NoError
            ? QStringLiteral("The session document is not valid JSON: ") + parseError.errorString()
            : QStringLiteral("The session document is not a phy104-session document.");
        return false;
    }
    QJsonObject root = doc.object();
    int version = 0;
    if (!migrateSession(root, version)) { // unknown future versions must not overwrite user data
        if (error) *error = QStringLiteral("The session document uses an unsupported format version.");
        return false;
    }
    if (sourceVersion) *sourceVersion = version;
    sessionLogFromDocument(root, log);
    if (error) error->clear();
    return true;
}

bool JsonSessionStore::save(const SessionLog& log) const {
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile file(m_path);                                   // atomic: never leaves a half-written file
    if (!file.open(QIODevice::WriteOnly)) return false;
    const QByteArray contents = sessionDocumentBytes(log);
    return file.write(contents) == contents.size() && file.commit();
}

bool JsonSessionStore::load(SessionLog& log) const {
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    const QByteArray contents = file.readAll();
    file.close(); // release the original before atomically replacing a migrated file on Windows
    int sourceVersion = 0;
    if (!decodeSessionDocument(contents, log, &sourceVersion)) return false;
    if (sourceVersion < kCurrentSessionFormatVersion) save(log); // atomically rewrite in the current schema
    return true;
}

std::vector<KeyboardGroup> JsonKeyboardRepository::loadAll() const {
    std::vector<KeyboardGroup> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("groups").toArray()) {
        const QJsonObject o = item.toObject();
        result.push_back({str(o, "name"), strList(o.value("keys"))});
    }
    return result;
}

} // namespace phy104

namespace phy104 {

std::vector<ScientificPage> JsonKeyboardRepository::scientific() const {
    std::vector<ScientificPage> pages;
    for (const auto& pv : JsonLoader::loadObject(m_path).value("scientific").toArray()) {
        const QJsonObject po = pv.toObject();
        ScientificPage page;
        page.name = po.value("name").toString().toStdString();
        for (const auto& rv : po.value("rows").toArray()) {
            std::vector<ScientificKey> row;
            for (const auto& kv : rv.toArray()) {
                const QJsonObject k = kv.toObject();
                ScientificKey key;
                key.legend = k.value("legend").toString().toStdString();
                key.latex = k.value("latex").toString().toStdString();
                key.shiftLegend = k.value("shiftLegend").toString().toStdString();
                key.shiftLatex = k.value("shiftLatex").toString().toStdString();
                key.control = k.value("control").toString().toStdString();
                row.push_back(std::move(key));
            }
            page.rows.push_back(std::move(row));
        }
        pages.push_back(std::move(page));
    }
    return pages;
}

} // namespace phy104
