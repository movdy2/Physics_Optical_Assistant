#include "SqliteSettings.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>
#include <QMutex>
#include <QMutexLocker>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

namespace phy104 {
namespace {

QString& configuredPath() {
    static QString path;
    return path;
}

QString& initializedPath() {
    static QString path;
    return path;
}

QMutex& pathMutex() {
    static QMutex mutex;
    return mutex;
}

QString databasePath() {
    QMutexLocker lock(&pathMutex());
    if (!configuredPath().isEmpty()) return configuredPath();
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/user_data.sqlite3");
}

struct Connection {
    explicit Connection(const QString& path)
        : name(QStringLiteral("phy104-settings-") + QUuid::createUuid().toString(QUuid::WithoutBraces)),
          db(QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name)) {
        db.setDatabaseName(path);
        opened = db.open();
    }
    ~Connection() {
        if (db.isValid()) db.close();
        db = QSqlDatabase();
        QSqlDatabase::removeDatabase(name);
    }
    QString name;
    QSqlDatabase db;
    bool opened = false;
};

QByteArray encode(const QVariant& value) {
    const char* typeName = value.typeName();
    const QJsonObject encoded{{"type", QString::fromLatin1(typeName ? typeName : "QString")},
                              {"value", QJsonValue::fromVariant(value)}};
    return QJsonDocument(encoded).toJson(QJsonDocument::Compact);
}

QVariant decode(const QString& json) {
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8());
    if (!document.isObject()) return {};
    const QJsonObject object = document.object();
    QVariant value = object.value("value").toVariant();
    const QByteArray typeName = object.value("type").toString().toLatin1();
    const QMetaType type = QMetaType::fromName(typeName);
    if (type.isValid() && value.metaType() != type && !value.convert(type)) return {};
    if (!type.isValid()) return {};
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

} // namespace

void SqliteSettings::setDatabasePath(const QString& path) {
    QMutexLocker lock(&pathMutex());
    configuredPath() = path;
    initializedPath().clear();
}

bool SqliteSettings::initialize(QString* error) {
    const QString path = databasePath();
    {
        QMutexLocker lock(&pathMutex());
        if (initializedPath() == path) {
            if (error) error->clear();
            return true;
        }
    }
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        if (error) *error = QStringLiteral("Could not create the user-data directory for preferences.");
        return false;
    }
    Connection connection(path);
    if (!connection.opened) {
        if (error) *error = connection.db.lastError().text();
        return false;
    }
    {
        QSqlQuery integrity(connection.db);
        if (!integrity.exec(QStringLiteral("PRAGMA quick_check")) || !integrity.next() ||
            integrity.value(0).toString() != QStringLiteral("ok")) {
            if (error) *error = integrity.lastError().isValid()
                ? integrity.lastError().text() : QStringLiteral("SQLite quick_check reported database corruption.");
            return false;
        }
    }
    {
        QSqlQuery ledger(connection.db);
        if (!ledger.exec(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type='table' AND name='schema_migrations'"))) {
            if (error) *error = ledger.lastError().text();
            return false;
        }
        if (ledger.next()) {
            QSqlQuery version(connection.db);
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
    if (!ensureSchema(connection.db, error)) return false;

    QSqlQuery marker(connection.db);
    if (!marker.exec(QStringLiteral("SELECT 1 FROM source_imports WHERE source_key='qsettings'"))) {
        if (error) *error = marker.lastError().text();
        return false;
    }
    if (!marker.next()) {
        QSettings legacy(QStringLiteral("PHY104"), QStringLiteral("PHY104OpticalAssistant"));
        if (!connection.db.transaction()) {
            if (error) *error = connection.db.lastError().text();
            return false;
        }
        QSqlQuery insert(connection.db);
        insert.prepare(QStringLiteral("INSERT OR IGNORE INTO preferences(key, value_json) VALUES(?, ?)"));
        for (const QString& key : legacy.allKeys()) {
            insert.bindValue(0, key);
            insert.bindValue(1, QString::fromUtf8(encode(legacy.value(key))));
            if (!insert.exec()) {
                if (error) *error = insert.lastError().text();
                connection.db.rollback();
                return false;
            }
        }
        QSqlQuery saveMarker(connection.db);
        if (!saveMarker.exec(QStringLiteral("INSERT INTO source_imports(source_key, imported_at_utc) VALUES('qsettings', strftime('%Y-%m-%dT%H:%M:%fZ','now'))"))) {
            if (error) *error = saveMarker.lastError().text();
            connection.db.rollback();
            return false;
        }
        if (!connection.db.commit()) {
            if (error) *error = connection.db.lastError().text();
            connection.db.rollback();
            return false;
        }
    }
    {
        QSqlQuery values(connection.db);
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
    {
        QMutexLocker lock(&pathMutex());
        initializedPath() = path;
    }
    if (error) error->clear();
    return true;
}

QString SqliteSettings::fullKey(const QString& key) const {
    QStringList parts = m_groups;
    if (!key.isEmpty()) parts.push_back(key);
    return parts.join(QLatin1Char('/'));
}

QVariant SqliteSettings::value(const QString& key, const QVariant& defaultValue) const {
    if (!initialize()) return defaultValue;
    Connection connection(databasePath());
    if (!connection.opened) return defaultValue;
    QSqlQuery query(connection.db);
    query.prepare(QStringLiteral("SELECT value_json FROM preferences WHERE key=?"));
    query.addBindValue(fullKey(key));
    if (!query.exec() || !query.next()) return defaultValue;
    const QVariant result = decode(query.value(0).toString());
    return result.isValid() ? result : defaultValue;
}

void SqliteSettings::setValue(const QString& key, const QVariant& value) const {
    if (!initialize()) return;
    Connection connection(databasePath());
    if (!connection.opened || !connection.db.transaction()) return;
    QSqlQuery query(connection.db);
    query.prepare(QStringLiteral("INSERT INTO preferences(key, value_json) VALUES(?, ?) ON CONFLICT(key) DO UPDATE SET value_json=excluded.value_json"));
    query.addBindValue(fullKey(key));
    query.addBindValue(QString::fromUtf8(encode(value)));
    if (!query.exec() || !connection.db.commit()) connection.db.rollback();
}

void SqliteSettings::beginGroup(const QString& group) {
    const QString normalized = group.trimmed().replace(QLatin1Char('\\'), QLatin1Char('/'))
        .split(QLatin1Char('/'), Qt::SkipEmptyParts).join(QLatin1Char('/'));
    if (!normalized.isEmpty()) m_groups.push_back(normalized);
}

void SqliteSettings::endGroup() {
    if (!m_groups.isEmpty()) m_groups.removeLast();
}

} // namespace phy104
