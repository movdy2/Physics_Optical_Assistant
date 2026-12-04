#pragma once
// JSON implementations of the repository interfaces declared in core/Repositories.h
#include "Repositories.h"
#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QString>

namespace phy104 {

class JsonFormulaRepository : public IFormulaRepository {
public:
    explicit JsonFormulaRepository(QString path) : m_path(std::move(path)) {}
    std::vector<Formula> loadAll() const override;
private:
    QString m_path;
};

class JsonVariableRepository : public IVariableRepository {
public:
    explicit JsonVariableRepository(QString path) : m_path(std::move(path)) {}
    std::vector<Variable> loadAll() const override;
private:
    QString m_path;
};

class JsonChapterRepository : public IChapterRepository {
public:
    explicit JsonChapterRepository(QString path) : m_path(std::move(path)) {}
    std::vector<Chapter> loadAll() const override;
private:
    QString m_path;
};

class JsonConstantsRepository : public IConstantsRepository {
public:
    explicit JsonConstantsRepository(QString path) : m_path(std::move(path)) {}
    std::vector<PhysicsConstant> loadAll() const override;
private:
    QString m_path;
};

class JsonPresetsRepository : public IPresetsRepository {
public:
    explicit JsonPresetsRepository(QString path) : m_path(std::move(path)) {}
    OpticsPresets load() const override;
private:
    QString m_path;
};

class JsonReferenceRepository : public IReferenceRepository {
public:
    explicit JsonReferenceRepository(QString path) : m_path(std::move(path)) {}
    std::vector<ReferenceTopic> loadAll() const override;
    std::string unitDiscipline() const override;
private:
    QString m_path;
};

/// data/study_hub.json - a JSON array of chapters (order = course order, no map: the names are the titles).
class JsonStudyHubRepository : public IStudyHubRepository {
public:
    explicit JsonStudyHubRepository(QString path) : m_path(std::move(path)) {}
    std::vector<StudyTopic> loadAll() const override;
private:
    QString m_path;
};

/// Read-only data/notes.json catalog, kept separate from user-authored Study Hub notes.
class JsonStudyNotesRepository : public IStudyNotesRepository {
public:
    explicit JsonStudyNotesRepository(QString path) : m_path(std::move(path)) {}
    std::vector<StudyNote> loadAll() const override;
private:
    QString m_path;
};

/// Legacy user-writable JSON file codec used only for migration and recovery: chapter key -> note text and summary.
/// Returns false for malformed/unsupported files without modifying `notes`, so migration never discards user data.
bool loadStudyHubNotes(const QString& path, QMap<QString, StudyHubNote>& notes, QString* error = nullptr);
/// Refuses to overwrite an existing malformed/unsupported notes file.
bool saveStudyHubNotes(const QString& path, const QMap<QString, StudyHubNote>& notes, QString* error = nullptr);

/// Current schema version for the ".phy" session JSON format.
inline constexpr int kCurrentSessionFormatVersion = 7;

/// In-memory session codec. The legacy ".phy" store and the SQLite user store share it, so a
/// session is built and parsed without a temporary file, and one file never goes through two
/// different codecs.
QJsonObject sessionDocument(const SessionLog& log);
/// The document as a ".phy" file body: indented UTF-8 JSON in the current schema.
QByteArray sessionDocumentBytes(const SessionLog& log);
/// Fills `log` from a document in the current schema (as produced by sessionDocument()).
void sessionLogFromDocument(const QJsonObject& root, SessionLog& log);
/// Parses and migrates a ".phy" document. `log` is left untouched when the document is rejected;
/// `sourceVersion` receives the schema version the document was written with.
bool decodeSessionDocument(const QByteArray& bytes, SessionLog& log, int* sourceVersion = nullptr,
                           QString* error = nullptr);

/// Legacy ".phy" session codec. Kept for backwards-compatible import/export and recovery;
/// the application now uses SqliteUserStore as the writable session repository.
class JsonSessionStore : public ISessionStore {
public:
    explicit JsonSessionStore(QString path) : m_path(std::move(path)) {}
    bool save(const SessionLog& log) const override;
    bool load(SessionLog& log) const override;
    const QString& path() const { return m_path; }
private:
    QString m_path;
};

class JsonKeyboardRepository : public IKeyboardRepository {
public:
    explicit JsonKeyboardRepository(QString path) : m_path(std::move(path)) {}
    std::vector<KeyboardGroup> loadAll() const override;
    std::vector<ScientificPage> scientific() const override;
private:
    QString m_path;
};

} // namespace phy104
