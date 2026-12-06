#include "SqliteSettings.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

#include <mutex>

namespace phy104 {
namespace {

/// What the process shares: the configured path and the single connection to it. One connection
/// per value()/setValue() call meant an open, a header check and (for writes) a commit each time.
struct Shared {
    std::recursive_mutex mutex;  // guards every field below and every use of the connection; a
                                 // Transaction scope holds it for its whole lifetime
    QString configuredPath;
    QString legacySettingsPath;  // INI file the QSettings import reads instead of the real store
    QString connectionName;      // empty while no connection is registered
    QString openPath;            // file the open connection is attached to
    QSqlDatabase db;
    bool opened = false;
    int depth = 0;               // open Transaction scopes
    quint64 failedWrites = 0;    // writes that failed inside a scope, never reset
    quint64 generation = 0;      // bumped by close(), which ends every scope that is still open
    int opens = 0;
    int commits = 0;
};

Shared& shared() {
    static Shared state;
    return state;
}

/// Caller holds the lock.
QString databasePath() {
    const Shared& s = shared();
    if (!s.configuredPath.isEmpty()) return s.configuredPath;
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/user_data.sqlite3");
}

/// Caller holds the lock. The legacy preferences: the real QSettings store, or the INI file the
/// tests point the import at.
QSettings legacySettings() {
    const Shared& s = shared();
    if (!s.legacySettingsPath.isEmpty()) return QSettings(s.legacySettingsPath, QSettings::IniFormat);
    return QSettings(QStringLiteral("PHY104"), QStringLiteral("PHY104OpticalAssistant"));
}

/// Caller holds the lock.
bool execute(const QString& sql) {
    QSqlQuery query(shared().db);
    return query.exec(sql);
}

/// Caller holds the lock. The savepoint of the scope at `depth` (1 is the first nested scope).
QString savepointName(int depth) {
    return QStringLiteral("phy104_settings_%1").arg(depth);
}

/// Caller holds the lock. Every query on the connection must be gone before this runs.
void closeLocked() {
    Shared& s = shared();
    if (s.depth > 0) s.db.rollback();  // an open scope loses its writes
    s.depth = 0;
    ++s.generation;
    if (s.db.isValid()) s.db.close();
    s.db = QSqlDatabase();
    if (!s.connectionName.isEmpty()) {
        QSqlDatabase::removeDatabase(s.connectionName);
        s.connectionName.clear();
    }
    s.opened = false;
    s.openPath.clear();
}

/// Binary values — a saved window geometry is one — cannot go through QJsonValue::fromVariant(): it
/// has no case for them and falls back to toString(), which drops everything a QString cannot hold
/// and leaves bytes that no longer match the magic number saveGeometry() writes. They are kept as
/// base64 in "blob" instead of "value", so every stored row stays JSON and every other type is
/// unchanged.
bool isBinary(const QVariant& value) {
    return value.metaType().id() == QMetaType::QByteArray;
}

QByteArray encode(const QVariant& value) {
    const char* typeName = value.typeName();
    QJsonObject encoded{{"type", QString::fromLatin1(typeName ? typeName : "QString")}};
    if (isBinary(value)) {
        encoded.insert(QStringLiteral("blob"), QString::fromLatin1(value.toByteArray().toBase64()));
    } else {
        encoded.insert(QStringLiteral("value"), QJsonValue::fromVariant(value));
    }
    return QJsonDocument(encoded).toJson(QJsonDocument::Compact);
}

QVariant decode(const QString& json) {
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8());
    if (!document.isObject()) return {};
    const QJsonObject object = document.object();
    const QByteArray typeName = object.value("type").toString().toLatin1();
    const QMetaType type = QMetaType::fromName(typeName);
    if (!type.isValid()) return {};
    const QJsonValue blob = object.value(QStringLiteral("blob"));
    if (blob.isString()) {
        return QVariant::fromValue(QByteArray::fromBase64(blob.toString().toLatin1()));
    }
    QVariant value = object.value(QStringLiteral("value")).toVariant();
    if (value.metaType() != type && !value.convert(type)) return {};
    return value;
}

bool ensureSchema(QSqlDatabase& db, QString* error) {
    QSqlQuery query(db);
    if (query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS schema_migrations (version INTEGER PRIMARY KEY, applied_at_utc TEXT NOT NULL)")) &&
        query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS preferences (key TEXT PRIMARY KEY, value_json TEXT NOT NULL)")) &&
        query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS source_imports (source_key TEXT PRIMARY KEY, imported_at_utc TEXT NOT NULL)"))) return true;
    if (error) *error = query.lastError().text();
    return false;
}

/// Opens the shared connection and brings its database up to date. On failure nothing stays open.
/// Caller holds the lock.
bool openAndPrepare(const QString& path, QString* error) {
    Shared& s = shared();
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        if (error) *error = QStringLiteral("Could not create the user-data directory for preferences.");
        return false;
    }
    s.connectionName = QStringLiteral("phy104-settings");
    s.db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), s.connectionName);
    s.db.setDatabaseName(path);
    if (!s.db.open()) {
        if (error) *error = s.db.lastError().text();
        return false;
    }
    ++s.opens;
    {
        QSqlQuery integrity(s.db);
        if (!integrity.exec(QStringLiteral("PRAGMA quick_check")) || !integrity.next() ||
            integrity.value(0).toString() != QStringLiteral("ok")) {
            if (error) *error = integrity.lastError().isValid()
                ? integrity.lastError().text() : QStringLiteral("SQLite quick_check reported database corruption.");
            return false;
        }
    }
    {
        QSqlQuery ledger(s.db);
        if (!ledger.exec(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type='table' AND name='schema_migrations'"))) {
            if (error) *error = ledger.lastError().text();
            return false;
        }
        if (ledger.next()) {
            QSqlQuery version(s.db);
            if (!version.exec(QStringLiteral("SELECT COALESCE(MAX(version), 0) FROM schema_migrations"))) {
                if (error) *error = version.lastError().text();
                return false;
            }
            if (version.next() && version.value(0).toInt() > 3) {
                if (error) *error = QStringLiteral("The user-data database was created by a newer application version.");
                return false;
            }
        }
    }
    if (!ensureSchema(s.db, error)) return false;

    QSqlQuery marker(s.db);
    if (!marker.exec(QStringLiteral("SELECT 1 FROM source_imports WHERE source_key='qsettings'"))) {
        if (error) *error = marker.lastError().text();
        return false;
    }
    if (!marker.next()) {
        const QSettings legacy = legacySettings();
        if (!s.db.transaction()) {
            if (error) *error = s.db.lastError().text();
            return false;
        }
        QSqlQuery insert(s.db);
        insert.prepare(QStringLiteral("INSERT OR IGNORE INTO preferences(key, value_json) VALUES(?, ?)"));
        for (const QString& key : legacy.allKeys()) {
            insert.bindValue(0, key);
            insert.bindValue(1, QString::fromUtf8(encode(legacy.value(key))));
            if (!insert.exec()) {
                if (error) *error = insert.lastError().text();
                s.db.rollback();
                return false;
            }
        }
        QSqlQuery saveMarker(s.db);
        if (!saveMarker.exec(QStringLiteral("INSERT INTO source_imports(source_key, imported_at_utc) VALUES('qsettings', strftime('%Y-%m-%dT%H:%M:%fZ','now'))"))) {
            if (error) *error = saveMarker.lastError().text();
            s.db.rollback();
            return false;
        }
        if (!s.db.commit()) {
            if (error) *error = s.db.lastError().text();
            s.db.rollback();
            return false;
        }
    }
    {
        QSqlQuery values(s.db);
        if (!values.exec(QStringLiteral("SELECT key, value_json FROM preferences"))) {
            if (error) *error = values.lastError().text();
            return false;
        }
        while (values.next()) {
            if (!decode(values.value(1).toString()).isValid()) {
                if (error) *error = QStringLiteral("A stored preference is malformed: ") + values.value(0).toString();
                return false;
            }
        }
    }
    return true;
}

/// Caller holds the lock. Runs one upsert on the open connection; no commit.
bool upsert(const QString& key, const QVariant& value) {
    QSqlQuery query(shared().db);
    query.prepare(QStringLiteral("INSERT INTO preferences(key, value_json) VALUES(?, ?) ON CONFLICT(key) DO UPDATE SET value_json=excluded.value_json"));
    query.addBindValue(key);
    query.addBindValue(QString::fromUtf8(encode(value)));
    return query.exec();
}

} // namespace

void SqliteSettings::setDatabasePath(const QString& path) {
    std::lock_guard lock(shared().mutex);
    shared().configuredPath = path;
    closeLocked();  // also when the path is unchanged: the next initialize() starts from the file
}

void SqliteSettings::setLegacySettingsPath(const QString& path) {
    std::lock_guard lock(shared().mutex);
    shared().legacySettingsPath = path;
}

QString SqliteSettings::configuredDatabasePath() {
    std::lock_guard lock(shared().mutex);
    return shared().configuredPath;
}

QString SqliteSettings::configuredLegacySettingsPath() {
    std::lock_guard lock(shared().mutex);
    return shared().legacySettingsPath;
}

bool SqliteSettings::initialize(QString* error) {
    std::lock_guard lock(shared().mutex);
    Shared& s = shared();
    const QString path = databasePath();
    if (s.opened && s.openPath == path) {
        if (error) error->clear();
        return true;
    }
    closeLocked();
    if (!openAndPrepare(path, error)) {
        closeLocked();
        return false;
    }
    s.opened = true;
    s.openPath = path;
    if (error) error->clear();
    return true;
}

void SqliteSettings::close() {
    std::lock_guard lock(shared().mutex);
    closeLocked();
}

SqliteSettings::Statistics SqliteSettings::statistics() {
    std::lock_guard lock(shared().mutex);
    const Shared& s = shared();
    return Statistics{s.opens, s.commits};
}

void SqliteSettings::resetStatistics() {
    std::lock_guard lock(shared().mutex);
    shared().opens = 0;
    shared().commits = 0;
}

QString SqliteSettings::fullKey(const QString& key) const {
    QStringList parts = m_groups;
    if (!key.isEmpty()) parts.push_back(key);
    return parts.join(QLatin1Char('/'));
}

QVariant SqliteSettings::value(const QString& key, const QVariant& defaultValue) const {
    std::lock_guard lock(shared().mutex);
    if (!initialize()) return defaultValue;
    QSqlQuery query(shared().db);
    query.prepare(QStringLiteral("SELECT value_json FROM preferences WHERE key=?"));
    query.addBindValue(fullKey(key));
    if (!query.exec() || !query.next()) return defaultValue;
    const QVariant result = decode(query.value(0).toString());
    return result.isValid() ? result : defaultValue;
}

void SqliteSettings::setValue(const QString& key, const QVariant& value) const {
    std::lock_guard lock(shared().mutex);
    if (!initialize()) return;
    Shared& s = shared();
    if (s.depth > 0) {  // the enclosing Transaction scope decides when and whether this is committed
        if (!upsert(fullKey(key), value)) ++s.failedWrites;
        return;
    }
    if (!s.db.transaction()) return;
    if (upsert(fullKey(key), value) && s.db.commit()) {
        ++s.commits;
        return;
    }
    s.db.rollback();
}

void SqliteSettings::beginGroup(const QString& group) {
    const QString normalized = group.trimmed().replace(QLatin1Char('\\'), QLatin1Char('/'))
        .split(QLatin1Char('/'), Qt::SkipEmptyParts).join(QLatin1Char('/'));
    if (!normalized.isEmpty()) m_groups.push_back(normalized);
}

void SqliteSettings::endGroup() {
    if (!m_groups.isEmpty()) m_groups.removeLast();
}

std::unique_ptr<IPreferences::Transaction> SqliteSettings::transaction() const {
    return std::make_unique<Transaction>(*this);
}

SqliteSettings::Transaction::Transaction(const SqliteSettings& settings) {
    std::lock_guard lock(shared().mutex);
    Shared& s = shared();
    if (!settings.initialize()) return;
    m_generation = s.generation;   // the connection this scope runs on: initialize() may have just opened it
    m_failuresAtStart = s.failedWrites;
    if (s.depth == 0) m_active = s.db.transaction();
    else m_active = execute(QStringLiteral("SAVEPOINT ") + savepointName(s.depth));
    if (m_active) ++s.depth;
}

SqliteSettings::Transaction::~Transaction() {
    finish(false);
}

bool SqliteSettings::Transaction::commit() {
    return finish(false);
}

void SqliteSettings::Transaction::rollback() {
    finish(true);
}

bool SqliteSettings::Transaction::finish(bool forceRollback) {
    std::lock_guard lock(shared().mutex);
    if (!m_active) return false;
    m_active = false;
    Shared& s = shared();
    if (s.generation != m_generation) return false;  // close() already rolled this scope back
    const bool failed = forceRollback || s.failedWrites != m_failuresAtStart;
    s.failedWrites = m_failuresAtStart;  // a failed nested scope is rolled back on its own; the
                                         // enclosing scope keeps only its own failures
    --s.depth;
    if (s.depth == 0) {
        if (!failed && s.db.commit()) {
            ++s.commits;
            return true;
        }
        s.db.rollback();
        return false;
    }
    const QString name = savepointName(s.depth);
    if (failed) execute(QStringLiteral("ROLLBACK TO ") + name);
    execute(QStringLiteral("RELEASE ") + name);
    return !failed;
}

} // namespace phy104
