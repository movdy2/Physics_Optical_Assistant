#pragma once
// A store that can write a consistent snapshot of everything it holds. The session store interface
// in src/core stays Qt-free and covers one table group; a backup is a whole-database operation
// (session, personal notes and preferences), so it has an interface of its own in the data layer.
#include <QString>

namespace phy104 {

class IUserDataBackup {
public:
    virtual ~IUserDataBackup() = default;
    /// Writes a validated snapshot to destinationPath. Never overwrites an existing file.
    virtual bool backupTo(const QString& destinationPath, QString* error = nullptr) const = 0;
};

/// The schema version of the user database this build writes. A database or a snapshot from a
/// newer version is refused; the diagnostic report names the version.
int userDatabaseSchemaVersion();

} // namespace phy104
