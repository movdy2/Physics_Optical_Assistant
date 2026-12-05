#include "JsonRepositories.h"
#include "JsonLoader.h"

#include <QJsonArray>
#include <QJsonObject>
#include <stdexcept>
#include <utility>

namespace phy104 {
namespace {

// Reads a string field; throws a readable error if the key is missing (helps find typos in JSON).
std::string str(const QJsonObject& o, const char* key, bool required = true) {
    if (!o.contains(key)) {
        if (required) throw std::runtime_error(std::string("Missing key \"") + key + "\" in JSON object");
        return {};
    }
    return o.value(key).toString().toStdString();
}

std::vector<std::string> strList(const QJsonValue& v) {
    std::vector<std::string> out;
    for (const auto& item : v.toArray()) out.push_back(item.toString().toStdString());
    return out;
}

} // namespace

std::vector<Formula> JsonFormulaRepository::loadAll() const {
    std::vector<Formula> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("formulas").toArray()) {
        const QJsonObject o = item.toObject();
        Formula f;
        f.id = str(o, "id");
        f.name = str(o, "name");
        f.equation = str(o, "equation");
        f.latex = str(o, "latex", false);
        f.chapter = str(o, "chapter");
        f.noSolutionHint = str(o, "noSolutionHint", false);
        const QJsonObject units = o.value("units").toObject();
        for (auto it = units.begin(); it != units.end(); ++it)
            f.unitOverrides[it.key().toStdString()] = it.value().toString().toStdString();
        result.push_back(std::move(f));
    }
    return result;
}

std::vector<Variable> JsonVariableRepository::loadAll() const {
    std::vector<Variable> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("variables").toArray()) {
        const QJsonObject o = item.toObject();
        Variable v;
        v.id = str(o, "id");
        v.display = str(o, "symbol");
        v.name = str(o, "name");
        v.unit = str(o, "unit", false);
        v.description = str(o, "description", false);
        v.latex = str(o, "latex", false);
        result.push_back(std::move(v));
    }
    return result;
}

std::vector<Chapter> JsonChapterRepository::loadAll() const {
    std::vector<Chapter> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("chapters").toArray()) {
        const QJsonObject o = item.toObject();
        result.push_back({str(o, "id"), str(o, "title"), o.value("order").toInt()});
    }
    return result;
}

std::vector<PhysicsConstant> JsonConstantsRepository::loadAll() const {
    std::vector<PhysicsConstant> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("constants").toArray()) {
        const QJsonObject o = item.toObject();
        PhysicsConstant c;
        c.id = str(o, "id");
        c.symbol = str(o, "symbol");
        c.name = str(o, "name");
        if (!o.contains("value") || !o.value("value").isDouble())
            throw std::runtime_error(std::string("Missing or invalid key \"value\" in JSON constant ") + c.id);
        c.value = o.value("value").toDouble();          // numbers in JSON, not strings
        c.unit = str(o, "unit", false);
        c.description = str(o, "description", false);
        result.push_back(std::move(c));
    }
    return result;
}

OpticsPresets JsonPresetsRepository::load() const {
    const QJsonObject root = JsonLoader::loadObject(m_path);
    OpticsPresets presets;
    for (const auto& item : root.value("media").toArray()) {
        const QJsonObject o = item.toObject();
        presets.media.push_back({str(o, "id"), str(o, "name"), o.value("n").toDouble(1.0),
                                 o.value("cauchyA").toDouble(), o.value("cauchyB").toDouble()});
    }
    for (const auto& item : root.value("sources").toArray()) {
        const QJsonObject o = item.toObject();
        presets.sources.push_back({str(o, "id"), str(o, "name"), o.value("wavelengthNm").toDouble(550.0)});
    }
    return presets;
}

std::vector<ReferenceTopic> JsonReferenceRepository::loadAll() const {
    std::vector<ReferenceTopic> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("topics").toArray()) {
        const QJsonObject o = item.toObject();
        result.push_back({str(o, "title"), strList(o.value("equations")), str(o, "note", false)});
    }
    return result;
}

std::vector<StudyTopic> JsonStudyHubRepository::loadAll() const {
    std::vector<StudyTopic> topics;
    for (const auto& item : JsonLoader::loadArray(m_path)) {
        const QJsonObject o = item.toObject();
        StudyTopic topic;
        topic.id = str(o, "id", false);
        topic.title = str(o, "title");
        topic.chapter = str(o, "chapter", false);
        topic.summary = str(o, "summary");
        for (const auto& r : o.value("rules").toArray()) {
            const QJsonObject rule = r.toObject();
            topic.rules.push_back({str(rule, "formula"), str(rule, "explain", false)});
        }
        for (const auto& c : o.value("constants").toArray()) {
            const QJsonObject constant = c.toObject();
            topic.constants.push_back({str(constant, "name"), str(constant, "value")});
        }
        topics.push_back(std::move(topic));
    }
    return topics;
}

std::vector<StudyNote> JsonStudyNotesRepository::loadAll() const {
    const QJsonObject root = JsonLoader::loadObject(m_path);
    const QJsonValue notesValue = root.value("notes");
    if (!notesValue.isArray())
        throw std::runtime_error(std::string("Missing or invalid notes array in ") + m_path.toStdString());

    std::vector<StudyNote> notes;
    const QJsonArray array = notesValue.toArray();
    notes.reserve(static_cast<std::size_t>(array.size()));
    for (const QJsonValue& item : array) {
        if (!item.isObject())
            throw std::runtime_error(std::string("Invalid study note in ") + m_path.toStdString() + ": expected an object");
        const QJsonObject object = item.toObject();
        if (!object.value("content").isArray() || !object.value("equations").isArray())
            throw std::runtime_error(std::string("Invalid study note in ") + m_path.toStdString() + ": content and equations must be arrays");

        StudyNote note;
        note.id = str(object, "id");
        note.chapter = str(object, "chapter");
        note.type = str(object, "type");
        note.title = str(object, "title");
        note.content = strList(object.value("content"));
        note.equations = strList(object.value("equations"));
        notes.push_back(std::move(note));
    }
    return notes;
}

std::string JsonReferenceRepository::unitDiscipline() const {
    const QJsonObject o = JsonLoader::loadObject(m_path).value("unitDiscipline").toObject();
    return str(o, "title", false) + std::string("\n") + str(o, "text", false);
}

std::vector<KeyboardGroup> JsonKeyboardRepository::loadAll() const {
    std::vector<KeyboardGroup> result;
    for (const auto& item : JsonLoader::loadObject(m_path).value("groups").toArray()) {
        const QJsonObject o = item.toObject();
        result.push_back({str(o, "name"), strList(o.value("keys"))});
    }
    return result;
}

} // namespace phy104

namespace phy104 {

std::vector<ScientificPage> JsonKeyboardRepository::scientific() const {
    std::vector<ScientificPage> pages;
    for (const auto& pv : JsonLoader::loadObject(m_path).value("scientific").toArray()) {
        const QJsonObject po = pv.toObject();
        ScientificPage page;
        page.name = po.value("name").toString().toStdString();
        for (const auto& rv : po.value("rows").toArray()) {
            std::vector<ScientificKey> row;
            for (const auto& kv : rv.toArray()) {
                const QJsonObject k = kv.toObject();
                ScientificKey key;
                key.legend = k.value("legend").toString().toStdString();
                key.latex = k.value("latex").toString().toStdString();
                key.shiftLegend = k.value("shiftLegend").toString().toStdString();
                key.shiftLatex = k.value("shiftLatex").toString().toStdString();
                key.control = k.value("control").toString().toStdString();
                row.push_back(std::move(key));
            }
            page.rows.push_back(std::move(row));
        }
        pages.push_back(std::move(page));
    }
    return pages;
}

} // namespace phy104
