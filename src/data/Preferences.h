#pragma once
// The preferences of the application, behind an interface: the UI and the business layer name
// IPreferences only, never the store that keeps them.
#include <QString>
#include <QVariant>

#include <memory>

namespace phy104 {

/// The preferences the application keeps for the user (theme, interface scale, language, the
/// last page, the experiment pages' field values and control states): grouped, typed key/value
/// pairs. The data layer provides the SQLite implementation and the tests provide fakes.
class IPreferences {
public:
    virtual ~IPreferences() = default;
    /// The value stored under `key` in the current group, or `defaultValue` when there is none.
    virtual QVariant value(const QString& key, const QVariant& defaultValue = {}) const = 0;
    virtual void setValue(const QString& key, const QVariant& value) const = 0;
    /// Enters a group; every following key is `<group>/<key>` until endGroup(). Groups nest.
    virtual void beginGroup(const QString& group) = 0;
    virtual void endGroup() = 0;

    /// One transaction for a block of writes. setValue() inside the scope does not commit, and
    /// the scope commits once when it ends. If any write of the scope failed, or the scope is
    /// rolled back explicitly, none of its writes are kept.
    ///
    /// Scopes nest: an inner scope is a savepoint, so a failed inner scope is discarded on its
    /// own and the outer scope still commits the rest. value() inside a scope sees the writes
    /// made so far in that scope.
    class Transaction {
    public:
        virtual ~Transaction() = default;
        /// Ends the scope now and reports whether its writes were committed.
        virtual bool commit() = 0;
        /// Ends the scope now and discards its writes.
        virtual void rollback() = 0;
    };
    /// Starts a transaction. It ends when the returned object is destroyed.
    virtual std::unique_ptr<Transaction> transaction() const = 0;
};

/// The process-wide preferences: the SQLite preferences in the user database. The tests point
/// that store at a temporary database (SqliteSettings::setDatabasePath).
IPreferences& preferences();

} // namespace phy104
