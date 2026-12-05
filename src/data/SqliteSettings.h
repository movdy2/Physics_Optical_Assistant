#pragma once

#include "Preferences.h"

#include <QString>
#include <QStringList>
#include <QVariant>
#include <memory>

namespace phy104 {

/// The IPreferences implementation of the application: a QSettings-compatible adapter over the
/// `preferences` table of the user database, for the primitive keys the UI keeps.
/// Existing QSettings values are imported once and retained as a recovery source.
///
/// All instances share one process-wide SQLite connection that stays open between calls. A
/// setValue() outside a Transaction scope commits on its own; inside a scope the writes of the
/// whole scope are committed together.
class SqliteSettings : public IPreferences {
public:
    SqliteSettings() = default;

    static void setDatabasePath(const QString& path);
    /// Redirects the one-time import of the legacy QSettings("PHY104", "PHY104OpticalAssistant")
    /// preferences to `path`, an INI file; an empty path restores the real store. The tests use
    /// it so that they never read or write the user's own preferences (the registry on Windows).
    static void setLegacySettingsPath(const QString& path);
    /// The paths the process-wide store is configured with, as the last setDatabasePath() and
    /// setLegacySettingsPath() left them: an empty database path is the default file in the
    /// per-user data directory, an empty legacy path is the real QSettings store. The tests read
    /// them to check that a block gives the store back as it found it.
    static QString configuredDatabasePath();
    static QString configuredLegacySettingsPath();
    static bool initialize(QString* error = nullptr);
    /// Closes the shared connection; the next value() or setValue() opens it again. A Transaction
    /// scope that is still open is rolled back.
    static void close();

    /// Counters of the shared connection, read by the tests.
    struct Statistics {
        int opens = 0;    // connections opened since the last reset
        int commits = 0;  // transactions committed since the last reset
    };
    static Statistics statistics();
    static void resetStatistics();

    QVariant value(const QString& key, const QVariant& defaultValue = {}) const override;
    void setValue(const QString& key, const QVariant& value) const override;
    void beginGroup(const QString& group) override;
    void endGroup() override;
    std::unique_ptr<IPreferences::Transaction> transaction() const override;

    /// One transaction for a block of writes. setValue() inside the scope does not commit, and
    /// the scope commits once when it ends. If any write of the scope failed, or the scope is
    /// rolled back explicitly, none of its writes are kept.
    ///
    /// Scopes nest: an inner scope is a SAVEPOINT, so a failed inner scope is discarded on its
    /// own and the outer scope still commits the rest. value() inside a scope sees the writes
    /// made so far in that scope.
    class Transaction : public IPreferences::Transaction {
    public:
        explicit Transaction(const SqliteSettings& settings);
        ~Transaction();
        Transaction(const Transaction&) = delete;
        Transaction& operator=(const Transaction&) = delete;

        /// Ends the scope now and reports whether its writes were committed.
        bool commit() override;
        /// Ends the scope now and discards its writes.
        void rollback() override;

    private:
        bool finish(bool forceRollback);

        bool m_active = false;        // a transaction or savepoint was started for this scope
        quint64 m_generation = 0;     // connection generation the scope belongs to
        quint64 m_failuresAtStart = 0; // failed writes counted when the scope began
    };

private:
    QStringList m_groups;
    QString fullKey(const QString& key) const;
};

} // namespace phy104
