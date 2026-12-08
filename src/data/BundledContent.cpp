#include "BundledContent.h"

#include "SqliteContent.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QRegularExpression>
#include <stdexcept>
#include <utility>

namespace phy104 {

namespace {

/// The copy the catalogs serve. registerBundledContent() fills it before any UI is created;
/// the catalog accessors afterwards only read it, so no locking is needed. (Named distinctly
/// from the session's Snapshot, which is a different datatype.)
struct BundledSnapshot {
    QList<BundledTheme> themes;                  // sorted by order
    QHash<QString, QString> translations;
};

BundledSnapshot& bundledSnapshot() {
    static BundledSnapshot current;
    return current;
}

class MemoryThemeCatalog : public IThemeCatalog {
public:
    const QList<BundledTheme>& themes() const override { return bundledSnapshot().themes; }
};

class MemoryTranslationCatalog : public ITranslationCatalog {
public:
    const QHash<QString, QString>& arabic() const override { return bundledSnapshot().translations; }
};

[[noreturn]] void fail(const QString& message) {
    throw std::runtime_error(message.toStdString());
}

QSqlQuery prepare(const QSqlDatabase& database, const QString& sql) {
    QSqlQuery query(database);
    if (!query.exec(sql)) fail(QStringLiteral("Could not read the content database: %1").arg(query.lastError().text()));
    return query;
}

QString text(const QSqlQuery& query, int column) { return query.value(column).toString(); }

} // namespace

IThemeCatalog& themeCatalog() {
    static MemoryThemeCatalog catalog;
    return catalog;
}

ITranslationCatalog& translationCatalog() {
    static MemoryTranslationCatalog catalog;
    return catalog;
}

void registerBundledContent(const QSqlDatabase& database) {
    // The values must survive QColor parsing only in the UI layer; here they are checked for shape.
    // Every theme uses #rrggbb (#rrggbbaa would also pass); anything else fails closed.
    static const QRegularExpression colorFormat(QStringLiteral("^#[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$"));
    static const int kThemeColorCount = 41;

    BundledSnapshot fresh;
    {
        QSqlQuery query = prepare(database, QStringLiteral(
            "SELECT id, family, label, sort_order, dark FROM themes ORDER BY sort_order"));
        while (query.next()) {
            BundledTheme theme;
            theme.id = text(query, 0);
            theme.family = text(query, 1);
            theme.label = text(query, 2);
            theme.order = query.value(3).toInt();
            theme.dark = query.value(4).toInt() != 0;
            if (theme.id.isEmpty() || theme.family.isEmpty() || theme.label.isEmpty())
                fail(QStringLiteral("A theme in the content database has no id, family or label."));
            fresh.themes.push_back(std::move(theme));
        }
    }
    if (fresh.themes.isEmpty())
        fail(QStringLiteral("The content database has no themes."));
    for (int index = 0; index < fresh.themes.size(); ++index) {
        BundledTheme& theme = fresh.themes[index];
        QSqlQuery colors(database);
        colors.prepare(QStringLiteral("SELECT key, value FROM theme_colors WHERE theme_id = ?"));
        colors.addBindValue(theme.id);
        if (!colors.exec()) fail(QStringLiteral("Could not read the colors of theme \"%1\": %2").arg(theme.id, colors.lastError().text()));
        QHash<QString, QString> values;
        while (colors.next()) {
            const QString key = text(colors, 0);
            const QString value = text(colors, 1);
            if (values.contains(key))
                fail(QStringLiteral("Theme \"%1\" defines color \"%2\" twice.").arg(theme.id, key));
            if (value.isEmpty() || !colorFormat.match(value).hasMatch())
                fail(QStringLiteral("Theme \"%1\" has a missing or malformed color \"%2\": \"%3\".").arg(theme.id, key, value));
            values.insert(key, value);
        }
        if (values.size() != kThemeColorCount)
            fail(QStringLiteral("Theme \"%1\" has %2 colors; expected %3.").arg(theme.id).arg(values.size()).arg(kThemeColorCount));
        theme.colors = std::move(values);
    }
    // The order column defines the display order and must be dense and unique.
    for (int index = 0; index < fresh.themes.size(); ++index)
        if (fresh.themes.at(index).order != index)
            fail(QStringLiteral("The themes of the content database are not numbered densely from 0 (theme \"%1\" is %2).")
                     .arg(fresh.themes.at(index).id).arg(fresh.themes.at(index).order));

    {
        QSqlQuery query = prepare(database, QStringLiteral("SELECT key, translation FROM translations"));
        while (query.next()) {
            const QString key = text(query, 0);
            const QString value = text(query, 1);
            if (key.isEmpty() || value.isEmpty())
                fail(QStringLiteral("The content database has an empty translation key or value."));
            fresh.translations.insert(key, value);
        }
    }
    if (fresh.translations.isEmpty())
        fail(QStringLiteral("The content database has no translations."));

    bundledSnapshot() = std::move(fresh);   // replace any previous registration (tests re-register freely)
}

} // namespace phy104
