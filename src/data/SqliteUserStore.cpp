#include "SqliteUserStore.h"

#include "JsonRepositories.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMap>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryFile>
#include <QUuid>
#include <utility>

namespace phy104 {
namespace {

QString sqlError(const QSqlQuery& query) {
    return query.lastError().text();
}

bool execute(QSqlDatabase& db, const QString& sql, QString* error = nullptr) {
    QSqlQuery query(db);
    if (query.exec(sql)) return true;
    if (error) *error = query.lastError().text();
    return false;
}

bool encodeSession(const SessionLog& log, QByteArray& payload, QString& error) {
    QTemporaryFile temporary(QDir::tempPath() + QStringLiteral("/phy104-session-XXXXXX.phy"));
    if (!temporary.open()) {
        error = temporary.errorString();
        return false;
    }
    const QString path = temporary.fileName();
    temporary.close();
    // QSaveFile atomically replaces this destination. Windows may reject that replace
    // because QTemporaryFile created the placeholder with restrictive temporary-file
    // attributes; remove the closed placeholder before writing the serialized snapshot.
    if (!QFile::remove(path)) {
        error = QStringLiteral("Could not prepare the temporary session snapshot.");
        return false;
    }
    if (!JsonSessionStore(path).save(log)) {
        error = QStringLiteral("Could not serialize the session snapshot.");
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }
    payload = file.readAll();
    file.close();
    QFile::remove(path);
    error.clear();
    return true;
}

bool decodeSession(const QByteArray& payload, SessionLog& log, QString& error) {
    QTemporaryFile temporary(QDir::tempPath() + QStringLiteral("/phy104-session-XXXXXX.phy"));
    if (!temporary.open()) {
        error = temporary.errorString();
        return false;
    }
    if (temporary.write(payload) != payload.size() || !temporary.flush()) {
        error = temporary.errorString();
        return false;
    }
    const QString path = temporary.fileName();
    temporary.close();
    SessionLog loaded;
    if (!JsonSessionStore(path).load(loaded)) {
        QFile::remove(path);
        error = QStringLiteral("The stored session document is invalid.");
        return false;
    }
    QFile::remove(path);
    log = std::move(loaded);
    error.clear();
    return true;
}

QString compactObject(const QJsonValue& value) {
    return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
}

bool writeNormalizedSession(QSqlDatabase& db, const QByteArray& payload, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject() ||
        document.object().value("format").toString() != QStringLiteral("phy104-session")) {
        if (error) *error = QStringLiteral("Session JSON could not be normalized: ") + parseError.errorString();
        return false;
    }
    const QJsonObject root = document.object();
    QSqlQuery shadow(db);
    shadow.prepare(QStringLiteral("INSERT INTO session_state(id, payload_json, updated_at_utc) VALUES(1, ?, strftime('%Y-%m-%dT%H:%M:%fZ','now')) ON CONFLICT(id) DO UPDATE SET payload_json=excluded.payload_json, updated_at_utc=excluded.updated_at_utc"));
    shadow.addBindValue(QString::fromUtf8(payload));
    if (!shadow.exec()) {
        if (error) *error = shadow.lastError().text();
        return false;
    }

    QSqlQuery metadata(db);
    metadata.prepare(QStringLiteral("INSERT INTO session_metadata(id, session_number, notes, last_export_json) VALUES(1, ?, ?, ?) ON CONFLICT(id) DO UPDATE SET session_number=excluded.session_number, notes=excluded.notes, last_export_json=excluded.last_export_json"));
    metadata.addBindValue(root.value("session").toInt(7));
    metadata.addBindValue(root.value("notes").toString());
    metadata.addBindValue(compactObject(root.value("recentExport")));
    if (!metadata.exec()) {
        if (error) *error = metadata.lastError().text();
        return false;
    }
    if (!execute(db, QStringLiteral("DELETE FROM session_runs"), error) ||
        !execute(db, QStringLiteral("DELETE FROM session_snapshots"), error) ||
        !execute(db, QStringLiteral("DELETE FROM session_equations"), error)) return false;

    QSqlQuery run(db);
    run.prepare(QStringLiteral("INSERT INTO session_runs(run_id, ordinal, experiment, description, result, valid, series_json) VALUES(?, ?, ?, ?, ?, ?, ?)"));
    int ordinal = 0;
    for (const QJsonValue& value : root.value("runs").toArray()) {
        const QJsonObject row = value.toObject();
        run.bindValue(0, row.value("id").toInt());
        run.bindValue(1, ordinal++);
        run.bindValue(2, row.value("experiment").toString());
        run.bindValue(3, row.value("description").toString());
        run.bindValue(4, row.value("result").toString());
        run.bindValue(5, row.value("valid").toBool(true));
        run.bindValue(6, row.contains("series") ? compactObject(row.value("series")) : QStringLiteral(""));
        if (!run.exec()) {
            if (error) *error = run.lastError().text();
            return false;
        }
    }

    QSqlQuery snapshot(db);
    snapshot.prepare(QStringLiteral("INSERT INTO session_snapshots(experiment, ordinal, payload_json) VALUES(?, ?, ?)"));
    ordinal = 0;
    for (const QJsonValue& value : root.value("snapshots").toArray()) {
        const QJsonObject row = value.toObject();
        snapshot.bindValue(0, row.value("experiment").toString());
        snapshot.bindValue(1, ordinal++);
        snapshot.bindValue(2, compactObject(row));
        if (!snapshot.exec()) {
            if (error) *error = snapshot.lastError().text();
            return false;
        }
    }

    QSqlQuery equation(db);
    equation.prepare(QStringLiteral("INSERT INTO session_equations(ordinal, equation) VALUES(?, ?)"));
    ordinal = 0;
    for (const QJsonValue& value : root.value("equations").toArray()) {
        equation.bindValue(0, ordinal++);
        equation.bindValue(1, value.toString());
        if (!equation.exec()) {
            if (error) *error = equation.lastError().text();
            return false;
        }
    }
    if (error) error->clear();
    return true;
}

bool normalizedSessionPayload(QSqlDatabase& db, QByteArray& payload, QString* error) {
    QJsonObject root{{"format", QStringLiteral("phy104-session")}, {"version", kCurrentSessionFormatVersion}};
    QSqlQuery metadata(db);
    if (!metadata.exec(QStringLiteral("SELECT session_number, notes, last_export_json FROM session_metadata WHERE id=1"))) {
        if (error) *error = metadata.lastError().text();
        return false;
    }
    if (!metadata.next()) {
        if (error) *error = QStringLiteral("Normalized session metadata is missing.");
        return false;
    }
    root.insert("session", metadata.value(0).toInt());
    root.insert("notes", metadata.value(1).toString());
    QJsonParseError exportError;
    const QJsonDocument exportDocument = QJsonDocument::fromJson(metadata.value(2).toString().toUtf8(), &exportError);
    if (exportError.error != QJsonParseError::NoError || !exportDocument.isObject()) {
        if (error) *error = QStringLiteral("The stored latest-export record is invalid.");
        return false;
    }
    root.insert("recentExport", exportDocument.object());

    QJsonArray runs;
    QSqlQuery run(db);
    if (!run.exec(QStringLiteral("SELECT run_id, experiment, description, result, valid, series_json FROM session_runs ORDER BY ordinal"))) {
        if (error) *error = run.lastError().text();
        return false;
    }
    while (run.next()) {
        QJsonObject row{{"id", run.value(0).toInt()}, {"experiment", run.value(1).toString()},
                        {"description", run.value(2).toString()}, {"result", run.value(3).toString()},
                        {"valid", run.value(4).toBool()}};
        const QString series = run.value(5).toString();
        if (!series.isEmpty()) {
            QJsonParseError seriesError;
            const QJsonDocument seriesDocument = QJsonDocument::fromJson(series.toUtf8(), &seriesError);
            if (seriesError.error != QJsonParseError::NoError || !seriesDocument.isObject()) {
                if (error) *error = QStringLiteral("A stored run data series is invalid.");
                return false;
            }
            row.insert("series", seriesDocument.object());
        }
        runs.append(row);
    }
    root.insert("runs", runs);

    QJsonArray snapshots;
    QSqlQuery snapshot(db);
    if (!snapshot.exec(QStringLiteral("SELECT payload_json FROM session_snapshots ORDER BY ordinal"))) {
        if (error) *error = snapshot.lastError().text();
        return false;
    }
    while (snapshot.next()) {
        QJsonParseError snapshotError;
        const QJsonDocument snapshotDocument = QJsonDocument::fromJson(snapshot.value(0).toString().toUtf8(), &snapshotError);
        if (snapshotError.error != QJsonParseError::NoError || !snapshotDocument.isObject()) {
            if (error) *error = QStringLiteral("A stored experiment snapshot is invalid.");
            return false;
        }
        snapshots.append(snapshotDocument.object());
    }
    root.insert("snapshots", snapshots);

    QJsonArray equations;
    QSqlQuery equation(db);
    if (!equation.exec(QStringLiteral("SELECT equation FROM session_equations ORDER BY ordinal"))) {
        if (error) *error = equation.lastError().text();
        return false;
    }
    while (equation.next()) equations.append(equation.value(0).toString());
    root.insert("equations", equations);
    payload = QJsonDocument(root).toJson(QJsonDocument::Compact);
    if (error) error->clear();
    return true;
}

} // namespace

SqliteUserStore::SqliteUserStore(QString databasePath, QString legacySessionPath, QString legacyNotesPath)
    : m_connectionName(QStringLiteral("phy104-userdata-") + QUuid::createUuid().toString(QUuid::WithoutBraces)),
      m_databasePath(std::move(databasePath)), m_legacySessionPath(std::move(legacySessionPath)),
      m_legacyNotesPath(std::move(legacyNotesPath)) {
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(m_databasePath);
    m_ready = initialize();
    m_initializing = false;
}

SqliteUserStore::~SqliteUserStore() {
    if (m_database.isValid()) m_database.close();
    m_database = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool SqliteUserStore::initialize() {
    if (!QDir().mkpath(QFileInfo(m_databasePath).absolutePath())) {
        m_error = QStringLiteral("Could not create the user-data directory.");
        return false;
    }
    if (!m_database.open()) {
        m_error = m_database.lastError().text();
        return false;
    }
    {
        QSqlQuery integrity(m_database);
        if (!integrity.exec(QStringLiteral("PRAGMA quick_check")) || !integrity.next() ||
            integrity.value(0).toString() != QStringLiteral("ok")) {
            m_error = integrity.lastError().isValid()
                ? integrity.lastError().text() : QStringLiteral("SQLite quick_check reported database corruption.");
            return false;
        }
    }
    if (!execute(m_database, QStringLiteral("PRAGMA foreign_keys = ON"), &m_error) ||
        !execute(m_database, QStringLiteral("PRAGMA journal_mode = WAL"), &m_error) ||
        !execute(m_database, QStringLiteral("PRAGMA synchronous = FULL"), &m_error)) return false;

    if (!m_database.transaction()) {
        m_error = m_database.lastError().text();
        return false;
    }
    if (!execute(m_database, QStringLiteral("CREATE TABLE IF NOT EXISTS schema_migrations (version INTEGER PRIMARY KEY, applied_at_utc TEXT NOT NULL)"), &m_error)) {
        m_database.rollback();
        return false;
    }
    int latestSchema = 0;
    {
        QSqlQuery versions(m_database);
        if (!versions.exec(QStringLiteral("SELECT COALESCE(MAX(version), 0) FROM schema_migrations"))) {
            m_error = sqlError(versions);
            m_database.rollback();
            return false;
        }
        if (versions.next()) latestSchema = versions.value(0).toInt();
    }
    if (latestSchema > kCurrentUserDatabaseSchemaVersion) {
        m_error = QStringLiteral("The user-data database was created by a newer application version.");
        m_database.rollback();
        return false;
    }
    const bool schemaOk =
        execute(m_database, QStringLiteral("CREATE TABLE IF NOT EXISTS session_state (id INTEGER PRIMARY KEY CHECK(id = 1), payload_json TEXT NOT NULL, updated_at_utc TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')))"), &m_error) &&
        execute(m_database, QStringLiteral("CREATE TABLE IF NOT EXISTS session_metadata (id INTEGER PRIMARY KEY CHECK(id=1), session_number INTEGER NOT NULL, notes TEXT NOT NULL, last_export_json TEXT NOT NULL)"), &m_error) &&
        execute(m_database, QStringLiteral("CREATE TABLE IF NOT EXISTS session_runs (run_id INTEGER PRIMARY KEY, ordinal INTEGER NOT NULL UNIQUE, experiment TEXT NOT NULL, description TEXT NOT NULL, result TEXT NOT NULL, valid INTEGER NOT NULL, series_json TEXT NOT NULL DEFAULT '')"), &m_error) &&
        execute(m_database, QStringLiteral("CREATE TABLE IF NOT EXISTS session_snapshots (experiment TEXT PRIMARY KEY, ordinal INTEGER NOT NULL UNIQUE, payload_json TEXT NOT NULL)"), &m_error) &&
        execute(m_database, QStringLiteral("CREATE TABLE IF NOT EXISTS session_equations (ordinal INTEGER PRIMARY KEY, equation TEXT NOT NULL)"), &m_error) &&
        execute(m_database, QStringLiteral("CREATE TABLE IF NOT EXISTS study_hub_notes (chapter_key TEXT PRIMARY KEY, text TEXT NOT NULL DEFAULT '', summary TEXT NOT NULL DEFAULT '')"), &m_error) &&
        execute(m_database, QStringLiteral("CREATE TABLE IF NOT EXISTS preferences (key TEXT PRIMARY KEY, value_json TEXT NOT NULL)"), &m_error) &&
        execute(m_database, QStringLiteral("CREATE TABLE IF NOT EXISTS source_imports (source_key TEXT PRIMARY KEY, imported_at_utc TEXT NOT NULL)"), &m_error) &&
        execute(m_database, QStringLiteral("INSERT OR IGNORE INTO schema_migrations(version, applied_at_utc) VALUES(1, strftime('%Y-%m-%dT%H:%M:%fZ','now'))"), &m_error) &&
        execute(m_database, QStringLiteral("INSERT OR IGNORE INTO schema_migrations(version, applied_at_utc) VALUES(2, strftime('%Y-%m-%dT%H:%M:%fZ','now'))"), &m_error) &&
        execute(m_database, QStringLiteral("INSERT OR IGNORE INTO schema_migrations(version, applied_at_utc) VALUES(3, strftime('%Y-%m-%dT%H:%M:%fZ','now'))"), &m_error);
    if (!schemaOk) {
        m_database.rollback();
        return false;
    }
    if (!m_database.commit()) {
        m_error = m_database.lastError().text();
        m_database.rollback();
        return false;
    }
    if (!normalizeExistingSession() || !importLegacySession() || !importLegacyStudyHubNotes()) return false;

    QSqlQuery payloadExists(m_database);
    if (!payloadExists.exec(QStringLiteral("SELECT 1 WHERE EXISTS(SELECT 1 FROM session_state WHERE id=1) OR EXISTS(SELECT 1 FROM session_metadata WHERE id=1)"))) {
        m_error = sqlError(payloadExists);
        return false;
    }
    if (payloadExists.next()) {
        SessionLog validated;
        if (!load(validated)) return false;
    }
    return true;
}

bool SqliteUserStore::normalizeExistingSession() {
    QSqlQuery imported(m_database);
    if (!imported.exec(QStringLiteral("SELECT 1 FROM source_imports WHERE source_key='normalized-session-v3'"))) {
        m_error = sqlError(imported);
        return false;
    }
    if (imported.next()) return true;

    QByteArray oldPayload;
    bool hadOldSession = false;
    {
        QSqlQuery oldSession(m_database);
        if (!oldSession.exec(QStringLiteral("SELECT payload_json FROM session_state WHERE id=1"))) {
            m_error = sqlError(oldSession);
            return false;
        }
        hadOldSession = oldSession.next();
        if (hadOldSession) oldPayload = oldSession.value(0).toString().toUtf8();
    }
    QByteArray payload;
    if (hadOldSession) {
        SessionLog decoded;
        QString decodeError;
        if (!decodeSession(oldPayload, decoded, decodeError) || !encodeSession(decoded, payload, decodeError)) {
            m_error = QStringLiteral("Could not migrate the existing SQLite session: ") + decodeError;
            return false;
        }
    }
    if (!m_database.transaction()) {
        m_error = m_database.lastError().text();
        return false;
    }
    if (hadOldSession && !writeNormalizedSession(m_database, payload, &m_error)) {
        m_database.rollback();
        return false;
    }
    QSqlQuery marker(m_database);
    if (!marker.exec(QStringLiteral("INSERT INTO source_imports(source_key, imported_at_utc) VALUES('normalized-session-v3', strftime('%Y-%m-%dT%H:%M:%fZ','now'))"))) {
        m_error = marker.lastError().text();
        m_database.rollback();
        return false;
    }
    if (!m_database.commit()) {
        m_error = m_database.lastError().text();
        m_database.rollback();
        return false;
    }
    return true;
}

bool SqliteUserStore::importLegacySession() {
    QSqlQuery existing(m_database);
    if (!existing.exec(QStringLiteral("SELECT 1 FROM session_state WHERE id=1"))) {
        m_error = sqlError(existing);
        return false;
    }
    if (existing.next()) return true;
    if (!QFileInfo::exists(m_legacySessionPath)) return true;

    SessionLog legacy;
    // Parse through a private copy: the legacy JSON loader may upgrade old schemas in place.
    QTemporaryFile copy(QDir::tempPath() + QStringLiteral("/phy104-import-XXXXXX.phy"));
    if (!copy.open()) {
        m_error = copy.errorString();
        return false;
    }
    QFile source(m_legacySessionPath);
    if (!source.open(QIODevice::ReadOnly)) {
        m_error = source.errorString();
        return false;
    }
    const QByteArray bytes = source.readAll();
    if (copy.write(bytes) != bytes.size() || !copy.flush()) {
        m_error = copy.errorString();
        return false;
    }
    const QString temporaryPath = copy.fileName();
    copy.close();
    if (!JsonSessionStore(temporaryPath).load(legacy)) {
        m_error = QStringLiteral("The legacy session could not be validated; its source was retained.");
        return false;
    }
    return save(legacy);
}

bool SqliteUserStore::importLegacyStudyHubNotes() {
    QSqlQuery imported(m_database);
    if (!imported.exec(QStringLiteral("SELECT 1 FROM source_imports WHERE source_key='study-hub-notes'"))) {
        m_error = sqlError(imported);
        return false;
    }
    if (imported.next()) return true;

    QMap<QString, StudyHubNote> legacyNotes;
    if (!m_legacyNotesPath.isEmpty() && QFileInfo::exists(m_legacyNotesPath)) {
        QString error;
        if (!loadStudyHubNotes(m_legacyNotesPath, legacyNotes, &error)) {
            m_error = QStringLiteral("Could not import personal Study Hub notes: ") + error;
            return false;
        }
    }
    if (!m_database.transaction()) {
        m_error = m_database.lastError().text();
        return false;
    }
    QSqlQuery insertNote(m_database);
    insertNote.prepare(QStringLiteral("INSERT OR IGNORE INTO study_hub_notes(chapter_key, text, summary) VALUES(?, ?, ?)"));
    for (auto it = legacyNotes.cbegin(); it != legacyNotes.cend(); ++it) {
        insertNote.bindValue(0, it.key());
        insertNote.bindValue(1, QString::fromStdString(it.value().text));
        insertNote.bindValue(2, QString::fromStdString(it.value().summary));
        if (!insertNote.exec()) {
            m_error = insertNote.lastError().text();
            m_database.rollback();
            return false;
        }
    }
    QSqlQuery marker(m_database);
    if (!marker.exec(QStringLiteral("INSERT INTO source_imports(source_key, imported_at_utc) VALUES('study-hub-notes', strftime('%Y-%m-%dT%H:%M:%fZ','now'))"))) {
        m_error = marker.lastError().text();
        m_database.rollback();
        return false;
    }
    if (!m_database.commit()) {
        m_error = m_database.lastError().text();
        m_database.rollback();
        return false;
    }
    return true;
}

bool SqliteUserStore::save(const SessionLog& log) const {
    if ((!m_ready && !m_initializing) || !m_database.isOpen()) return false;
    QByteArray payload;
    if (!encodeSession(log, payload, m_error)) return false;
    if (!m_database.transaction()) {
        m_error = m_database.lastError().text();
        return false;
    }
    if (!writeNormalizedSession(m_database, payload, &m_error)) {
        m_database.rollback();
        return false;
    }
    if (!m_database.commit()) {
        m_error = m_database.lastError().text();
        m_database.rollback();
        return false;
    }
    m_error.clear();
    return true;
}

bool SqliteUserStore::load(SessionLog& log) const {
    if (!m_database.isOpen()) return false;
    QSqlQuery marker(m_database);
    if (!marker.exec(QStringLiteral("SELECT 1 FROM source_imports WHERE source_key='normalized-session-v3'"))) {
        m_error = sqlError(marker);
        return false;
    }
    if (!marker.next()) {
        m_error = QStringLiteral("The SQLite session schema has not completed its migration.");
        return false;
    }
    QByteArray payload;
    QString error;
    if (!normalizedSessionPayload(m_database, payload, &error)) {
        QSqlQuery exists(m_database);
        if (exists.exec(QStringLiteral("SELECT 1 FROM session_state WHERE id=1")) && !exists.next())
            return JsonSessionStore(m_legacySessionPath).load(log);
        m_error = error;
        return false;
    }
    QSqlQuery shadow(m_database);
    if (!shadow.exec(QStringLiteral("SELECT payload_json FROM session_state WHERE id=1")) || !shadow.next()) {
        m_error = shadow.lastError().isValid()
            ? shadow.lastError().text() : QStringLiteral("The compatibility session shadow is missing.");
        return false;
    }
    QJsonParseError normalizedParseError;
    QJsonParseError shadowParseError;
    const QJsonDocument normalizedDocument = QJsonDocument::fromJson(payload, &normalizedParseError);
    const QJsonDocument shadowDocument = QJsonDocument::fromJson(shadow.value(0).toString().toUtf8(), &shadowParseError);
    if (normalizedParseError.error != QJsonParseError::NoError || !normalizedDocument.isObject() ||
        shadowParseError.error != QJsonParseError::NoError || !shadowDocument.isObject() ||
        normalizedDocument.object() != shadowDocument.object()) {
        m_error = QStringLiteral("The normalized session and compatibility shadow do not match.");
        return false;
    }
    SessionLog loaded;
    if (!decodeSession(payload, loaded, error)) {
        m_error = error;
        return false;
    }
    log = std::move(loaded);
    m_error.clear();
    return true;
}

bool SqliteUserStore::load(std::map<std::string, StudyHubNote>& notes, std::string& error) const {
    if (!m_ready || !m_database.isOpen()) {
        error = m_error.toStdString();
        return false;
    }
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("SELECT chapter_key, text, summary FROM study_hub_notes ORDER BY chapter_key"))) {
        error = query.lastError().text().toStdString();
        return false;
    }
    std::map<std::string, StudyHubNote> loaded;
    while (query.next()) {
        loaded.emplace(query.value(0).toString().toStdString(), StudyHubNote{
            query.value(1).toString().toStdString(), query.value(2).toString().toStdString()});
    }
    notes = std::move(loaded);
    error.clear();
    return true;
}

bool SqliteUserStore::save(const std::map<std::string, StudyHubNote>& notes, std::string& error) const {
    if (!m_ready || !m_database.isOpen()) {
        error = m_error.toStdString();
        return false;
    }
    if (!m_database.transaction()) {
        error = m_database.lastError().text().toStdString();
        return false;
    }
    if (!execute(m_database, QStringLiteral("DELETE FROM study_hub_notes"), &m_error)) {
        error = m_error.toStdString();
        m_database.rollback();
        return false;
    }
    QSqlQuery insert(m_database);
    insert.prepare(QStringLiteral("INSERT INTO study_hub_notes(chapter_key, text, summary) VALUES(?, ?, ?)"));
    for (const auto& [key, note] : notes) {
        insert.bindValue(0, QString::fromStdString(key));
        insert.bindValue(1, QString::fromStdString(note.text));
        insert.bindValue(2, QString::fromStdString(note.summary));
        if (!insert.exec()) {
            error = insert.lastError().text().toStdString();
            m_database.rollback();
            return false;
        }
    }
    if (!m_database.commit()) {
        error = m_database.lastError().text().toStdString();
        m_database.rollback();
        return false;
    }
    error.clear();
    return true;
}

bool SqliteUserStore::backupTo(const QString& destinationPath, QString* error) const {
    auto fail = [error](const QString& message) {
        if (error) *error = message;
        return false;
    };
    if (!m_ready || !m_database.isOpen())
        return fail(m_error.isEmpty() ? QStringLiteral("The user-data database is not ready.") : m_error);

    const QString destination = QFileInfo(destinationPath).absoluteFilePath();
    if (destination == QFileInfo(m_databasePath).absoluteFilePath())
        return fail(QStringLiteral("Choose a different path for the backup."));
    if (QFileInfo::exists(destination))
        return fail(QStringLiteral("The backup destination already exists; it will not be overwritten."));
    if (!QDir().mkpath(QFileInfo(destination).absolutePath()))
        return fail(QStringLiteral("Could not create the backup directory."));

    const QString temporaryPath = destination + QStringLiteral(".partial-") +
        QUuid::createUuid().toString(QUuid::WithoutBraces) + QStringLiteral(".sqlite3");
    QSqlQuery snapshot(m_database);
    snapshot.prepare(QStringLiteral("VACUUM INTO ?"));
    snapshot.addBindValue(temporaryPath);
    if (!snapshot.exec()) {
        const QString message = snapshot.lastError().text();
        QFile::remove(temporaryPath);
        return fail(QStringLiteral("Could not create a consistent SQLite snapshot: ") + message);
    }
    snapshot.finish();

    bool valid = false;
    const QString connectionName = QStringLiteral("phy104-backup-validation-") +
        QUuid::createUuid().toString(QUuid::WithoutBraces);
    {
        QSqlDatabase checkDb = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        checkDb.setDatabaseName(temporaryPath);
        if (checkDb.open()) {
            QSqlQuery integrity(checkDb);
            const bool integrityOk = integrity.exec(QStringLiteral("PRAGMA quick_check")) && integrity.next() &&
                integrity.value(0).toString() == QStringLiteral("ok");
            integrity.finish();
            QSqlQuery version(checkDb);
            valid = integrityOk && version.exec(QStringLiteral("SELECT MAX(version) FROM schema_migrations")) &&
                version.next() && version.value(0).toInt() == kCurrentUserDatabaseSchemaVersion;
            checkDb.close();
        }
        checkDb = QSqlDatabase();
    }
    QSqlDatabase::removeDatabase(connectionName);
    if (!valid) {
        QFile::remove(temporaryPath);
        return fail(QStringLiteral("The backup failed validation and was discarded."));
    }
    if (!QFile::rename(temporaryPath, destination)) {
        QFile::remove(temporaryPath);
        return fail(QStringLiteral("Could not publish the validated backup file."));
    }
    if (error) error->clear();
    return true;
}

} // namespace phy104
