#pragma once

#include <QString>
#include <QStringList>
#include <QVariant>

namespace phy104 {

/// Small QSettings-compatible adapter for the primitive preference keys used by the UI.
/// Existing QSettings values are imported once and retained as a recovery source.
class SqliteSettings {
public:
    SqliteSettings() = default;

    static void setDatabasePath(const QString& path);
    static bool initialize(QString* error = nullptr);

    QVariant value(const QString& key, const QVariant& defaultValue = {}) const;
    void setValue(const QString& key, const QVariant& value) const;
    void beginGroup(const QString& group);
    void endGroup();

private:
    QStringList m_groups;
    QString fullKey(const QString& key) const;
};

} // namespace phy104
