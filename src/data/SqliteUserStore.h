#pragma once

#include "Repositories.h"
#include "UserDataBackup.h"

#include <QSqlDatabase>
#include <QString>

namespace phy104 {

inline constexpr int kCurrentUserDatabaseSchemaVersion = 3;

/// SQLite-backed user state. Legacy JSON is read only for one-time imports;
/// source files remain unchanged as point-in-time migration inputs. The session is encoded and
/// decoded in memory: saving and loading never touch a temporary file.
class SqliteUserStore final : public ISessionStore, public IStudyHubNotesStore, public IUserDataBackup {
public:
    SqliteUserStore(QString databasePath, QString legacySessionPath, QString legacyNotesPath = {});
    ~SqliteUserStore() override;

    SqliteUserStore(const SqliteUserStore&) = delete;
    SqliteUserStore& operator=(const SqliteUserStore&) = delete;

    bool isReady() const { return m_ready; }
    const QString& errorString() const { return m_error; }
    bool save(const SessionLog& log) const override;
    bool load(SessionLog& log) const override;
    bool load(std::map<std::string, StudyHubNote>& notes, std::string& error) const override;
    bool save(const std::map<std::string, StudyHubNote>& notes, std::string& error) const override;
    /// Writes a consistent, validated SQLite snapshot without overwriting an existing destination.
    bool backupTo(const QString& destinationPath, QString* error = nullptr) const override;

private:
    QString m_connectionName;
    QString m_databasePath;
    QString m_legacySessionPath;
    QString m_legacyNotesPath;
    mutable QSqlDatabase m_database;
    bool m_ready = false;
    bool m_initializing = true;
    mutable QString m_error;

    bool initialize();
    bool normalizeExistingSession();
    bool importLegacySession();
    bool importLegacyStudyHubNotes();
};

} // namespace phy104
