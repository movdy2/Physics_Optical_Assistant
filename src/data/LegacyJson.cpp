#include "LegacyJson.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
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
bool hasChartData(const ChartData& c);
QJsonObject chartToJson(const ChartData& c);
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
    if (hasChartData(s.chart)) result.insert("chart", chartToJson(s.chart));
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

bool hasChartData(const ChartData& c) {
    return !c.curve.empty() || !c.curve2.empty() || !c.marker.empty();
}

QJsonArray pointsToJson(const std::vector<std::pair<double, double>>& points) {
    QJsonArray result;
    for (const auto& [x, y] : points) {
        QJsonArray cell;
        cell.append(std::isfinite(x) ? QJsonValue(x) : QJsonValue(QJsonValue::Null));
        cell.append(std::isfinite(y) ? QJsonValue(y) : QJsonValue(QJsonValue::Null));
        result.append(cell);
    }
    return result;
}

QJsonObject chartToJson(const ChartData& c) {
    return {{"xLabel", QString::fromStdString(c.xLabel)}, {"yLabel", QString::fromStdString(c.yLabel)},
            {"legend", QString::fromStdString(c.legend)}, {"legend2", QString::fromStdString(c.legend2)},
            {"markerLabel", QString::fromStdString(c.markerLabel)},
            {"xMin", c.xMin}, {"xMax", c.xMax}, {"yMin", c.yMin}, {"yMax", c.yMax},
            {"xTicks", c.xTicks}, {"yTicks", c.yTicks}, {"xDecimals", c.xDecimals}, {"yDecimals", c.yDecimals},
            {"curve", pointsToJson(c.curve)}, {"curve2", pointsToJson(c.curve2)}, {"marker", pointsToJson(c.marker)}};
}

std::vector<std::pair<double, double>> pointsFromJson(const QJsonArray& array) {
    std::vector<std::pair<double, double>> points;
    for (const auto& cellValue : array) {
        const QJsonArray cell = cellValue.toArray();
        if (cell.size() != 2 || cell[0].isNull() || cell[1].isNull()) continue;
        points.emplace_back(cell[0].toDouble(), cell[1].toDouble());
    }
    return points;
}

ChartData chartFromJson(const QJsonObject& o) {
    ChartData c;
    c.xLabel = o.value("xLabel").toString().toStdString();
    c.yLabel = o.value("yLabel").toString().toStdString();
    c.legend = o.value("legend").toString().toStdString();
    c.legend2 = o.value("legend2").toString().toStdString();
    c.markerLabel = o.value("markerLabel").toString().toStdString();
    c.xMin = o.value("xMin").toDouble(0.0);
    c.xMax = o.value("xMax").toDouble(1.0);
    c.yMin = o.value("yMin").toDouble(0.0);
    c.yMax = o.value("yMax").toDouble(1.0);
    c.xTicks = o.value("xTicks").toInt(4);
    c.yTicks = o.value("yTicks").toInt(2);
    c.xDecimals = o.value("xDecimals").toInt(1);
    c.yDecimals = o.value("yDecimals").toInt(1);
    c.curve = pointsFromJson(o.value("curve").toArray());
    c.curve2 = pointsFromJson(o.value("curve2").toArray());
    c.marker = pointsFromJson(o.value("marker").toArray());
    return c;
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
    if (o.contains("chart")) s.chart = chartFromJson(o.value("chart").toObject());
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

bool readLegacySessionFile(const QString& path, SessionLog& log, int* sourceVersion, QString* error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        return false;
    }
    const QByteArray bytes = file.readAll();
    file.close();
    return decodeSessionDocument(bytes, log, sourceVersion, error);
}

bool readLegacyStudyHubNotes(const QString& path, QMap<QString, StudyHubNote>& notes, QString* error) {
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

} // namespace phy104
