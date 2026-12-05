#pragma once
// The inventory of the preference keys the eleven experiment pages persist
// (tests/experiment_state_keys.txt). The interaction test checks it against the live pages and
// against the keys written to SQLite; the data test imports every key from legacy QSettings and
// round-trips it through the SQLite store.
#include <QFile>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTextStream>
#include <QVector>

namespace ExperimentStateKeys {

struct Entry {
    QString experiment;   // "Refraction & TIR"
    QString key;          // relative to ui/experimentState/<experiment>
    QString type;         // "double", "int" or "bool": what saveState() writes

    QString fullKey() const { return QStringLiteral("ui/experimentState/%1/%2").arg(experiment, key); }
    QString line() const { return experiment + QLatin1Char('\t') + key + QLatin1Char('\t') + type; }
    bool operator==(const Entry& other) const {
        return experiment == other.experiment && key == other.key && type == other.type;
    }
};

/// The comment block every inventory file starts with.
inline QString header() {
    return QStringLiteral(
        "# Inventory of the preference keys the eleven experiment pages persist (ExperimentBase::saveState).\n"
        "#\n"
        "# One key per line: <experiment> TAB <key> TAB <type>. The key is relative to the page's\n"
        "# `ui/experimentState/<experiment>` group; the type is what saveState() writes (double for a\n"
        "# bound input field, int for `stateVersion` and for mode, combo and slider controls, bool for\n"
        "# check boxes). The pages come in the order of the sidebar, the keys of a page sorted.\n"
        "#\n"
        "# tests/test_interaction.cpp (experimentStateKeysMatchTheInventory) fails when the pages, this\n"
        "# file and the keys written to the SQLite preferences disagree, and when a key depends on the\n"
        "# interface language. tests/test_data.cpp imports every key from legacy QSettings and\n"
        "# round-trips it through SQLite with its type.\n"
        "#\n"
        "# Regenerate the file after adding, renaming or removing a persisted field or control:\n"
        "#   PHY104_STATE_KEYS_DUMP=tests/experiment_state_keys.txt QT_QPA_PLATFORM=offscreen \\\n"
        "#     <build>/tests/test_interaction experimentStateKeysMatchTheInventory\n"
        "#\n");
}

/// The type saveState() writes for a key: int for `stateVersion` and for mode, combo and slider
/// controls, bool for check boxes, double for a bound input field.
inline QString typeOf(const QString& key) {
    if (key == QStringLiteral("stateVersion")) return QStringLiteral("int");
    if (key.startsWith(QStringLiteral("control/check/"))) return QStringLiteral("bool");
    if (key.startsWith(QStringLiteral("control/"))) return QStringLiteral("int");
    return QStringLiteral("double");
}

/// Reads the inventory. `error` is set when the file cannot be read or a line is malformed, carries
/// the wrong type or is listed twice; the result is empty then.
inline QVector<Entry> read(const QString& path, QString* error) {
    QVector<Entry> entries;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = QStringLiteral("cannot read %1").arg(path);
        return entries;
    }
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    QSet<QString> seen;
    int lineNumber = 0;
    while (!in.atEnd()) {
        const QString line = in.readLine();
        ++lineNumber;
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        const QStringList fields = line.split(QLatin1Char('\t'));
        if (fields.size() != 3 || fields[0].isEmpty() || fields[1].isEmpty() || fields[2] != typeOf(fields[1])) {
            if (error) *error = QStringLiteral("%1:%2: expected <experiment> TAB <key> TAB <type of the key>").arg(path).arg(lineNumber);
            return {};
        }
        const QString id = fields[0] + QLatin1Char('\t') + fields[1];
        if (seen.contains(id)) {
            if (error) *error = QStringLiteral("%1:%2: the key is listed twice").arg(path).arg(lineNumber);
            return {};
        }
        seen.insert(id);
        entries.push_back({fields[0], fields[1], fields[2]});
    }
    if (error) error->clear();
    return entries;
}

/// Writes the inventory: the header, then one line per entry.
inline bool write(const QString& path, const QVector<Entry>& entries, QString* error) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        if (error) *error = QStringLiteral("cannot write %1").arg(path);
        return false;
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << header();
    for (const Entry& entry : entries) out << entry.line() << '\n';
    out.flush();
    if (file.error() != QFileDevice::NoError) {
        if (error) *error = QStringLiteral("cannot write %1: %2").arg(path, file.errorString());
        return false;
    }
    if (error) error->clear();
    return true;
}

} // namespace ExperimentStateKeys
