#pragma once
// The JSON formats of the versions before the SQLite database.
//
// Nothing here writes a file. `optics_lab.phy` and `study_hub_notes.json` are only ever read, for
// the one-time import into the database, and are left byte-for-byte unchanged. The ".phy" session
// document itself is still produced in memory: the database keeps it as its compatibility shadow.
#include "Repositories.h"

#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QString>

namespace phy104 {

/// Current schema version for the ".phy" session JSON format.
inline constexpr int kCurrentSessionFormatVersion = 7;

/// The session as a document in the current schema.
QJsonObject sessionDocument(const SessionLog& log);
/// The document as a ".phy" file body: indented UTF-8 JSON in the current schema.
QByteArray sessionDocumentBytes(const SessionLog& log);
/// Fills `log` from a document in the current schema (as produced by sessionDocument()).
void sessionLogFromDocument(const QJsonObject& root, SessionLog& log);
/// Parses and migrates a ".phy" document in memory. `log` is left untouched when the document is
/// rejected; `sourceVersion` receives the schema version the document was written with.
bool decodeSessionDocument(const QByteArray& bytes, SessionLog& log, int* sourceVersion = nullptr,
                           QString* error = nullptr);

/// Reads a legacy `optics_lab.phy` file. The file is opened read-only and never rewritten, so an
/// older schema is migrated in the parsed copy only. A missing or unreadable file, malformed JSON
/// and an unsupported version are reported and leave `log` untouched.
bool readLegacySessionFile(const QString& path, SessionLog& log, int* sourceVersion = nullptr,
                           QString* error = nullptr);

/// Reads a legacy `study_hub_notes.json` file (schema 1 or 2). A missing file is not an error and
/// yields no notes; malformed or unsupported files are reported and leave `notes` untouched.
bool readLegacyStudyHubNotes(const QString& path, QMap<QString, StudyHubNote>& notes,
                             QString* error = nullptr);

} // namespace phy104
