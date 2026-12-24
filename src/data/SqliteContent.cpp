#include "SqliteContent.h"

#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace phy104 {

namespace {

/// The connection must not accept writes, whatever the permissions of the file are.
constexpr int kContentApplicationId = 0x50485943;   // "PHYC"
constexpr int kContentUserVersion = 3;
const char* const kContentTables[] = {
    "chapters", "variables", "formulas", "formula_unit_overrides", "constants",
    "optics_media", "light_sources", "reference_topics", "reference_equations", "unit_discipline",
    "study_topics", "study_rules", "study_topic_constants",
    "study_notes", "study_note_content", "study_note_equations",
    "keyboard_groups", "keyboard_group_keys", "scientific_pages", "scientific_keys",
    "meta", "themes", "theme_colors", "translations",
};

bool execute(QSqlDatabase& db, const QString& sql, QString* error) {
    QSqlQuery query(db);
    if (query.exec(sql)) return true;
    if (error) *error = query.lastError().text();
    return false;
}

/// The read handle or an exception carrying the reason the content database is not ready.
QSqlDatabase contentHandle(const SqliteContentDatabase& database) {
    if (!database.isReady()) {
        const std::string reason = database.errorString().isEmpty()
            ? std::string("the content database is not ready") : database.errorString().toStdString();
        throw std::runtime_error(reason);
    }
    return database.handle();
}

[[noreturn]] void failQuery(const char* context, const QSqlQuery& query) {
    throw std::runtime_error(std::string(context) + ": " + query.lastError().text().toStdString());
}

std::string text(const QSqlQuery& query, int column) { return query.value(column).toString().toStdString(); }

} // namespace

SqliteContentDatabase::SqliteContentDatabase(QString path)
    : m_connectionName(QStringLiteral("phy104-content-") + QUuid::createUuid().toString(QUuid::WithoutBraces)),
      m_path(std::move(path)) {
    const auto fail = [this](QString message) {
        m_error = std::move(message);
        if (m_database.isValid()) m_database.close();
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
    };

    if (!QFileInfo::exists(m_path))
        { fail(QStringLiteral("Content database is missing: %1").arg(m_path)); return; }

    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(m_path);
    m_database.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));   // best effort; query_only below enforces it either way
    if (!m_database.open())
        { fail(m_database.lastError().text()); return; }

    QString error;
    if (!execute(m_database, QStringLiteral("PRAGMA query_only = ON"), &error))
        { fail(QStringLiteral("Could not make the content database read-only: %1").arg(error)); return; }
    {
        QSqlQuery integrity(m_database);
        if (!integrity.exec(QStringLiteral("PRAGMA quick_check")) || !integrity.next() ||
            integrity.value(0).toString() != QStringLiteral("ok")) {
            const QString detail = integrity.lastError().isValid()
                ? integrity.lastError().text() : QStringLiteral("SQLite quick_check reported database corruption.");
            { fail(detail); return; }
        }
    }
    {
        QSqlQuery id(m_database);
        if (!id.exec(QStringLiteral("PRAGMA application_id")) || !id.next())
            { fail(QStringLiteral("Could not read the content database identity.")); return; }
        if (id.value(0).toInt() != kContentApplicationId)
            { fail(QStringLiteral("%1 is not a PHY104 content database. "
                                            "The file may be user_data.sqlite3 or a database of another application.").arg(m_path)); return; }
    }
    {
        QSqlQuery version(m_database);
        if (!version.exec(QStringLiteral("PRAGMA user_version")) || !version.next())
            { fail(QStringLiteral("Could not read the content database version.")); return; }
        const int userVersion = version.value(0).toInt();
        if (userVersion > kContentUserVersion)
            { fail(QStringLiteral("The content database was created by a newer application version.")); return; }
        if (userVersion != kContentUserVersion)
            { fail(QStringLiteral("The content database has no schema version; it is damaged or was not created by PHY104.")); return; }
    }
    {
        std::set<std::string> tables;
        QSqlQuery master(m_database);
        if (!master.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type = 'table'")))
            { fail(master.lastError().text()); return; }
        while (master.next()) tables.insert(master.value(0).toString().toStdString());
        std::ostringstream missing;
        for (const char* table : kContentTables)
            if (tables.find(table) == tables.end()) missing << (missing.tellp() == 0 ? "" : ", ") << table;
        const std::string absent = missing.str();
        if (!absent.empty())
            { fail(QStringLiteral("The content database is damaged: missing table(s) %1.").arg(QString::fromStdString(absent))); return; }
    }
    {
        QSqlQuery foreignKeys(m_database);
        if (!foreignKeys.exec(QStringLiteral("PRAGMA foreign_key_check")))
            { fail(foreignKeys.lastError().text()); return; }
        if (foreignKeys.next())
            { fail(QStringLiteral("The content database failed the SQLite foreign-key check; a table references missing rows.")); return; }
    }
    m_ready = true;
}

SqliteContentDatabase::~SqliteContentDatabase() {
    if (m_database.isValid()) m_database.close();
    m_database = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connectionName);
}

std::vector<Formula> SqliteFormulaRepository::loadAll() const {
    QSqlDatabase db = contentHandle(m_database);
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT id, name, equation, latex, chapter, description, no_solution_hint FROM formulas ORDER BY sort_order")))
        failQuery("Could not read the formulas", query);
    std::vector<Formula> result;
    std::map<std::string, std::size_t> indexById;
    while (query.next()) {
        Formula formula;
        formula.id = text(query, 0);
        formula.name = text(query, 1);
        formula.equation = text(query, 2);
        formula.latex = text(query, 3);
        formula.chapter = text(query, 4);
        formula.description = text(query, 5);
        formula.noSolutionHint = text(query, 6);
        indexById.emplace(formula.id, result.size());
        result.push_back(std::move(formula));
    }
    QSqlQuery overrides(db);
    if (!overrides.exec(QStringLiteral("SELECT formula_id, variable, unit FROM formula_unit_overrides")))
        failQuery("Could not read the formula unit overrides", overrides);
    while (overrides.next()) {
        const auto position = indexById.find(text(overrides, 0));
        if (position != indexById.end())
            result[position->second].unitOverrides[text(overrides, 1)] = text(overrides, 2);
    }
    return result;
}

std::vector<Variable> SqliteVariableRepository::loadAll() const {
    QSqlDatabase db = contentHandle(m_database);
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT id, symbol, name, unit, description, latex, default_value FROM variables ORDER BY sort_order")))
        failQuery("Could not read the variables", query);
    std::vector<Variable> result;
    while (query.next()) {
        Variable variable;
        variable.id = text(query, 0);
        variable.display = text(query, 1);
        variable.name = text(query, 2);
        variable.unit = text(query, 3);
        variable.description = text(query, 4);
        variable.latex = text(query, 5);
        variable.defaultValue = text(query, 6);
        result.push_back(std::move(variable));
    }
    return result;
}

std::vector<Chapter> SqliteChapterRepository::loadAll() const {
    QSqlDatabase db = contentHandle(m_database);
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT id, title, sort_order FROM chapters ORDER BY sort_order")))
        failQuery("Could not read the chapters", query);
    std::vector<Chapter> result;
    while (query.next())
        result.push_back({text(query, 0), text(query, 1), query.value(2).toInt()});
    return result;
}

std::vector<PhysicsConstant> SqliteConstantsRepository::loadAll() const {
    QSqlDatabase db = contentHandle(m_database);
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT id, symbol, name, value, unit, description FROM constants ORDER BY sort_order")))
        failQuery("Could not read the constants", query);
    std::vector<PhysicsConstant> result;
    while (query.next()) {
        PhysicsConstant constant;
        constant.id = text(query, 0);
        constant.symbol = text(query, 1);
        constant.name = text(query, 2);
        constant.value = query.value(3).toDouble();
        constant.unit = text(query, 4);
        constant.description = text(query, 5);
        result.push_back(std::move(constant));
    }
    return result;
}

OpticsPresets SqlitePresetsRepository::load() const {
    QSqlDatabase db = contentHandle(m_database);
    OpticsPresets presets;
    QSqlQuery media(db);
    if (!media.exec(QStringLiteral("SELECT id, name, n, cauchy_a, cauchy_b FROM optics_media ORDER BY sort_order")))
        failQuery("Could not read the media presets", media);
    while (media.next())
        presets.media.push_back({text(media, 0), text(media, 1), media.value(2).toDouble(),
                                 media.value(3).toDouble(), media.value(4).toDouble()});
    QSqlQuery sources(db);
    if (!sources.exec(QStringLiteral("SELECT id, name, wavelength_nm FROM light_sources ORDER BY sort_order")))
        failQuery("Could not read the light source presets", sources);
    while (sources.next())
        presets.sources.push_back({text(sources, 0), text(sources, 1), sources.value(2).toDouble()});
    return presets;
}

std::vector<ReferenceTopic> SqliteReferenceRepository::loadAll() const {
    QSqlDatabase db = contentHandle(m_database);
    QSqlQuery topics(db);
    if (!topics.exec(QStringLiteral("SELECT title, note FROM reference_topics ORDER BY sort_order")))
        failQuery("Could not read the reference topics", topics);
    std::vector<ReferenceTopic> result;
    while (topics.next())
        result.push_back({text(topics, 0), {}, text(topics, 1)});
    std::map<std::string, std::size_t> indexByTitle;
    for (std::size_t i = 0; i < result.size(); ++i) indexByTitle.emplace(result[i].title, i);
    QSqlQuery equations(db);
    if (!equations.exec(QStringLiteral("SELECT topic_title, equation FROM reference_equations ORDER BY topic_title, sort_order")))
        failQuery("Could not read the reference equations", equations);
    while (equations.next()) {
        const auto position = indexByTitle.find(text(equations, 0));
        if (position != indexByTitle.end())
            result[position->second].equations.push_back(text(equations, 1));
    }
    return result;
}

std::string SqliteReferenceRepository::unitDiscipline() const {
    QSqlDatabase db = contentHandle(m_database);
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT title, text FROM unit_discipline WHERE id = 1")))
        failQuery("Could not read the unit discipline note", query);
    if (!query.next())
        throw std::runtime_error("The content database has no unit discipline entry.");
    return text(query, 0) + std::string("\n") + text(query, 1);
}

std::vector<StudyTopic> SqliteStudyHubRepository::loadAll() const {
    QSqlDatabase db = contentHandle(m_database);
    QSqlQuery topics(db);
    if (!topics.exec(QStringLiteral("SELECT id, title, chapter, summary FROM study_topics ORDER BY sort_order")))
        failQuery("Could not read the Study Hub topics", topics);
    std::vector<StudyTopic> result;
    while (topics.next()) {
        StudyTopic topic;
        topic.id = text(topics, 0);
        topic.title = text(topics, 1);
        topic.chapter = text(topics, 2);
        topic.summary = text(topics, 3);
        result.push_back(std::move(topic));
    }
    std::map<std::string, std::size_t> indexById;
    for (std::size_t i = 0; i < result.size(); ++i) indexById.emplace(result[i].id, i);
    QSqlQuery rules(db);
    if (!rules.exec(QStringLiteral("SELECT topic_id, formula, explain FROM study_rules ORDER BY topic_id, sort_order")))
        failQuery("Could not read the Study Hub rules", rules);
    while (rules.next()) {
        const auto position = indexById.find(text(rules, 0));
        if (position != indexById.end())
            result[position->second].rules.push_back({text(rules, 1), text(rules, 2)});
    }
    QSqlQuery constants(db);
    if (!constants.exec(QStringLiteral("SELECT topic_id, name, value FROM study_topic_constants ORDER BY topic_id, sort_order")))
        failQuery("Could not read the Study Hub constants", constants);
    while (constants.next()) {
        const auto position = indexById.find(text(constants, 0));
        if (position != indexById.end())
            result[position->second].constants.push_back({text(constants, 1), text(constants, 2)});
    }
    return result;
}

std::vector<StudyNote> SqliteStudyNotesRepository::loadAll() const {
    QSqlDatabase db = contentHandle(m_database);
    QSqlQuery notes(db);
    if (!notes.exec(QStringLiteral("SELECT id, chapter, type, title FROM study_notes ORDER BY sort_order")))
        failQuery("Could not read the study notes", notes);
    std::vector<StudyNote> result;
    while (notes.next()) {
        StudyNote note;
        note.id = text(notes, 0);
        note.chapter = text(notes, 1);
        note.type = text(notes, 2);
        note.title = text(notes, 3);
        result.push_back(std::move(note));
    }
    std::map<std::string, std::size_t> indexById;
    for (std::size_t i = 0; i < result.size(); ++i) indexById.emplace(result[i].id, i);
    QSqlQuery content(db);
    if (!content.exec(QStringLiteral("SELECT note_id, line FROM study_note_content ORDER BY note_id, sort_order")))
        failQuery("Could not read the study note lines", content);
    while (content.next()) {
        const auto position = indexById.find(text(content, 0));
        if (position != indexById.end())
            result[position->second].content.push_back(text(content, 1));
    }
    QSqlQuery equations(db);
    if (!equations.exec(QStringLiteral("SELECT note_id, equation FROM study_note_equations ORDER BY note_id, sort_order")))
        failQuery("Could not read the study note equations", equations);
    while (equations.next()) {
        const auto position = indexById.find(text(equations, 0));
        if (position != indexById.end())
            result[position->second].equations.push_back(text(equations, 1));
    }
    return result;
}

std::vector<KeyboardGroup> SqliteKeyboardRepository::loadAll() const {
    QSqlDatabase db = contentHandle(m_database);
    QSqlQuery groups(db);
    if (!groups.exec(QStringLiteral("SELECT name FROM keyboard_groups ORDER BY sort_order")))
        failQuery("Could not read the keyboard groups", groups);
    std::vector<KeyboardGroup> result;
    while (groups.next())
        result.push_back({text(groups, 0), {}});
    std::map<std::string, std::size_t> indexByName;
    for (std::size_t i = 0; i < result.size(); ++i) indexByName.emplace(result[i].name, i);
    QSqlQuery keys(db);
    if (!keys.exec(QStringLiteral("SELECT group_name, key FROM keyboard_group_keys ORDER BY group_name, sort_order")))
        failQuery("Could not read the keyboard keys", keys);
    while (keys.next()) {
        const auto position = indexByName.find(text(keys, 0));
        if (position != indexByName.end())
            result[position->second].keys.push_back(text(keys, 1));
    }
    return result;
}

std::vector<ScientificPage> SqliteKeyboardRepository::scientific() const {
    QSqlDatabase db = contentHandle(m_database);
    QSqlQuery pages(db);
    if (!pages.exec(QStringLiteral("SELECT name FROM scientific_pages ORDER BY sort_order")))
        failQuery("Could not read the scientific keyboard pages", pages);
    std::vector<std::string> names;
    while (pages.next()) names.push_back(text(pages, 0));
    QSqlQuery keys(db);
    keys.prepare(QStringLiteral("SELECT row_index, column_index, legend, latex, shift_legend, shift_latex, control "
                                "FROM scientific_keys WHERE page_name = ? ORDER BY row_index, column_index"));
    std::vector<ScientificPage> result;
    for (const std::string& name : names) {
        keys.bindValue(0, QString::fromStdString(name));
        if (!keys.exec()) failQuery("Could not read the scientific keyboard keys", keys);
        ScientificPage page;
        page.name = name;
        int currentRow = -1;
        while (keys.next()) {
            const int row = keys.value(0).toInt();
            if (row != currentRow) {
                page.rows.emplace_back();
                currentRow = row;
            }
            ScientificKey key;
            key.legend = text(keys, 2);
            key.latex = text(keys, 3);
            key.shiftLegend = text(keys, 4);
            key.shiftLatex = text(keys, 5);
            key.control = text(keys, 6);
            if (!page.rows.empty()) page.rows.back().push_back(std::move(key));
        }
        keys.finish();
        result.push_back(std::move(page));
    }
    return result;
}

} // namespace phy104
