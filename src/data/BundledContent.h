#pragma once
// The bundled, read-only assets that ship inside data/content.sqlite3 and are the UI's data
// sources: the selectable themes and the one Arabic catalog. This header is the interface between
// that database and the presentation layer — the UI names these types, never a SQLite handle or a
// table name. The data layer copies the rows out once at start-up (see registerBundledContent in
// SqliteContent.h, called by App before any UI is created); a row that fails validation throws
// there, so the application fails closed instead of starting with half a palette or no catalog.
// The application never writes the database; edit it with the sqlite3 tool (docs/CONTENT.md).
#include <QHash>
#include <QList>
#include <QString>

namespace phy104 {

/// One selectable palette: metadata plus its semantic colors. `colors` holds exactly the keys the
/// theme system knows (41 at the time of writing), every value a valid Qt color string.
struct BundledTheme {
    QString id;
    QString family;
    QString label;
    int order = 0;
    bool dark = true;
    QHash<QString, QString> colors;
};

/// The bundled themes in display order. Empty until registerBundledContent() has run; that cannot
/// happen in a normal run, because App registers the content database before creating the UI.
class IThemeCatalog {
public:
    virtual ~IThemeCatalog() = default;
    virtual const QList<BundledTheme>& themes() const = 0;   // sorted by order
};

/// The bundled Arabic catalog: English source string -> Arabic translation, one row per key
/// (translations table of the content database). Empty until registerBundledContent() has run;
/// LanguageManager then behaves as if the catalog were absent, exactly like a missing catalog file.
class ITranslationCatalog {
public:
    virtual ~ITranslationCatalog() = default;
    virtual const QHash<QString, QString>& arabic() const = 0;
};

IThemeCatalog& themeCatalog();
ITranslationCatalog& translationCatalog();

} // namespace phy104
