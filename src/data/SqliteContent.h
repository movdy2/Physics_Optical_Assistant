#pragma once
// SQLite implementation of the read-only bundled-content repository interfaces (core/Repositories.h):
// data/content.sqlite3 ships with the application and holds the course content — formulas, variables,
// constants, chapters, keyboard definitions, presets, reference topics, Study Hub content and the
// study-note catalog. It is NOT user state (that is user_data.sqlite3, see SqliteUserStore.h) and the
// application never writes it; it is opened read-only. To change the content, edit
// data/content.sqlite3 with the sqlite3 tool and commit the result (see docs/CONTENT.md).
//
// User state used to share the JSON files' home; the split is deliberate: app updates may replace
// content.sqlite3 wholesale, while user_data.sqlite3 must never be overwritten by an update.
#include "Repositories.h"
#include <QSqlDatabase>
#include <QString>

namespace phy104 {

/// Opens data/content.sqlite3 read-only and validates it before any repository reads a row:
/// SQLite quick_check, the "PHYC" application id, schema version 3 and the presence of every
/// table the repositories need. A missing, unreadable or foreign file fails closed with a
/// readable error instead of starting with empty content. The connection is forced
/// query-only, so the content is never written through this path. The database must outlive
/// the repositories constructed on it.
///
/// Schema version 3 adds concise formula descriptions to schema version 2. Schema version 2 is
/// version 1 (the course content) plus bundled assets the UI used to load from Qt resources: the
/// selectable themes (`themes` + `theme_colors`), the Arabic catalog (`translations`, with the
/// source file each entry came from in `owner`) and release metadata (`meta`, which CMake reads at
/// configure time; see docs/CONTENT.md).
class SqliteContentDatabase {
public:
    explicit SqliteContentDatabase(QString path);
    ~SqliteContentDatabase();

    SqliteContentDatabase(const SqliteContentDatabase&) = delete;
    SqliteContentDatabase& operator=(const SqliteContentDatabase&) = delete;

    bool isReady() const { return m_ready; }
    const QString& errorString() const { return m_error; }
    /// The shared, validated connection. Repositories must check isReady() before using it.
    QSqlDatabase handle() const { return m_database; }

private:
    QString m_connectionName;
    QString m_path;
    QString m_error;
    QSqlDatabase m_database;
    bool m_ready = false;
};

class SqliteFormulaRepository : public IFormulaRepository {
public:
    explicit SqliteFormulaRepository(const SqliteContentDatabase& database) : m_database(database) {}
    std::vector<Formula> loadAll() const override;
private:
    const SqliteContentDatabase& m_database;
};

class SqliteVariableRepository : public IVariableRepository {
public:
    explicit SqliteVariableRepository(const SqliteContentDatabase& database) : m_database(database) {}
    std::vector<Variable> loadAll() const override;
private:
    const SqliteContentDatabase& m_database;
};

class SqliteChapterRepository : public IChapterRepository {
public:
    explicit SqliteChapterRepository(const SqliteContentDatabase& database) : m_database(database) {}
    std::vector<Chapter> loadAll() const override;
private:
    const SqliteContentDatabase& m_database;
};

class SqliteConstantsRepository : public IConstantsRepository {
public:
    explicit SqliteConstantsRepository(const SqliteContentDatabase& database) : m_database(database) {}
    std::vector<PhysicsConstant> loadAll() const override;
private:
    const SqliteContentDatabase& m_database;
};

class SqlitePresetsRepository : public IPresetsRepository {
public:
    explicit SqlitePresetsRepository(const SqliteContentDatabase& database) : m_database(database) {}
    OpticsPresets load() const override;
private:
    const SqliteContentDatabase& m_database;
};

class SqliteReferenceRepository : public IReferenceRepository {
public:
    explicit SqliteReferenceRepository(const SqliteContentDatabase& database) : m_database(database) {}
    std::vector<ReferenceTopic> loadAll() const override;
    std::string unitDiscipline() const override;
private:
    const SqliteContentDatabase& m_database;
};

/// data/content.sqlite3 — the Study Hub topics in course order.
class SqliteStudyHubRepository : public IStudyHubRepository {
public:
    explicit SqliteStudyHubRepository(const SqliteContentDatabase& database) : m_database(database) {}
    std::vector<StudyTopic> loadAll() const override;
private:
    const SqliteContentDatabase& m_database;
};

/// Read-only study-note catalog, kept separate from user-authored Study Hub notes.
class SqliteStudyNotesRepository : public IStudyNotesRepository {
public:
    explicit SqliteStudyNotesRepository(const SqliteContentDatabase& database) : m_database(database) {}
    std::vector<StudyNote> loadAll() const override;
private:
    const SqliteContentDatabase& m_database;
};

class SqliteKeyboardRepository : public IKeyboardRepository {
public:
    explicit SqliteKeyboardRepository(const SqliteContentDatabase& database) : m_database(database) {}
    std::vector<KeyboardGroup> loadAll() const override;
    std::vector<ScientificPage> scientific() const override;
private:
    const SqliteContentDatabase& m_database;
};

/// Copies the themes and the Arabic catalog out of a validated content database into the
/// process-wide catalogs of BundledContent.h. Called once at start-up, before any UI is created
/// (ui/App.cpp); a row that does not validate throws std::runtime_error, so the application fails
/// closed the same way it does for a damaged content database. Safe to call again: the new copy
/// replaces the old.
void registerBundledContent(const QSqlDatabase& database);

} // namespace phy104
