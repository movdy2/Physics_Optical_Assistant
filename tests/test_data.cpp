// Loads the REAL content database (data/content.sqlite3) and checks it:
//  1. every formula parses and every variable is in the content database
//  2. round trip: for every formula and every variable, solve it back from the others
//  3. the content database itself: identity, schema version, tables, keys, read-only
#include "FormulaEngine.h"
#include "FormulaManager.h"
#include "SqliteContent.h"
#include "LegacyJson.h"
#include "SqliteUserStore.h"
#include "Preferences.h"
#include "SqliteSettings.h"
#include "ExperimentStateKeys.h"
#include "SolverEngine.h"
#include "Units.h"

#include "PhysicsCalculator.h"
#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>
#include <QUuid>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSettings>
#include <QStandardPaths>
#include <QByteArray>
#include <QMetaType>
#include <QHash>
#include <QList>
#include <QPair>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include "BundledContent.h"
#include <algorithm>
#include <vector>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <random>
#include <set>
#include <sstream>

using namespace phy104;

static std::string full(double v) { std::ostringstream o; o << std::setprecision(15) << v; return o.str(); }

// The legacy file stores are no longer part of the application: the fixtures below are written the
// way the versions before the database wrote them, and only the importers read them back.
static bool writeFile(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(bytes) == bytes.size();
}
static QByteArray readFileBytes(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
/// study_hub_notes.json in schema 2, as the last version before the database wrote it.
static QByteArray legacyStudyHubNotes(const QMap<QString, StudyHubNote>& notes) {
    QJsonObject stored;
    for (auto it = notes.begin(); it != notes.end(); ++it)
        stored.insert(it.key(), QJsonObject{{"text", QString::fromStdString(it.value().text)},
                                            {"summary", QString::fromStdString(it.value().summary)}});
    return QJsonDocument(QJsonObject{{"format", "phy104-study-hub-notes"}, {"version", 2}, {"notes", stored}})
        .toJson(QJsonDocument::Indented);
}

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    Q_UNUSED(app);
    // Nothing in this suite may touch the real user data: every standard location (the default
    // preference and session databases included) goes to the test directory instead.
    QStandardPaths::setTestModeEnabled(true);
    const QString dir = DATA_DIR;
    const QString contentPath = dir + "/content.sqlite3";
    SqliteContentDatabase content(contentPath);
    int failures = 0, solved = 0, skipped = 0;
    try {
        if (!content.isReady()) { std::cerr << "content database did not open: " << content.errorString().toStdString() << "\n"; return 1; }
        SqliteVariableRepository vars(content);
        SqliteConstantsRepository consts(content);
        SqliteKeyboardRepository keyboard(content);
        SqlitePresetsRepository presetsRepo(content);
        SqliteReferenceRepository referenceRepo(content);
        SqliteStudyHubRepository studyHub(content);
        SqliteStudyNotesRepository studyNotesRepo(content);
        const auto studyMaterials = studyNotesRepo.loadAll();

        FormulaEngine engine(std::make_unique<SqliteFormulaRepository>(content), vars, consts);
        SolverEngine solver(consts.loadAll());

        std::cout << engine.formulas().size() << " formulas, " << vars.loadAll().size() << " variables, "
                  << consts.loadAll().size() << " constants, " << keyboard.loadAll().size()
                  << " keyboard groups, " << referenceRepo.loadAll().size() << " reference topics, " << studyHub.loadAll().size()
                  << " study chapters, " << studyMaterials.size() << " structured study notes\n";

        for (const auto& w : engine.warnings()) { std::cerr << "DATA WARNING: " << w << "\n"; ++failures; }

        // ---- the content database itself: identity, schema, integrity and read-only behaviour ----
        {
            auto expectContent = [&](bool ok, const std::string& what) { if (!ok) { ++failures; std::cerr << "FAIL: " << what << "\n"; } };
            expectContent(QFileInfo::exists(contentPath), "content database file exists: " + contentPath.toStdString());
            QSqlDatabase check = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("phy104-content-check"));
            check.setDatabaseName(contentPath);
            expectContent(check.open(), "content database opens for inspection");
            if (check.isOpen()) {
                QSqlQuery integrity(check);
                expectContent(integrity.exec(QStringLiteral("PRAGMA quick_check")) && integrity.next() &&
                                  integrity.value(0).toString() == QStringLiteral("ok"),
                              "content database passes quick_check");
                QSqlQuery id(check);
                expectContent(id.exec(QStringLiteral("PRAGMA application_id")) && id.next() && id.value(0).toInt() == 0x50485943,
                              "content database carries the PHYC application id");
                QSqlQuery version(check);
                expectContent(version.exec(QStringLiteral("PRAGMA user_version")) && version.next() && version.value(0).toInt() == 3,
                              "content database is schema version 3");
                QSqlQuery foreignKeys(check);
                expectContent(foreignKeys.exec(QStringLiteral("PRAGMA foreign_key_check")) && !foreignKeys.next(),
                              "content database passes foreign_key_check");
                QSqlQuery formulae(check);
                expectContent(formulae.exec(QStringLiteral("SELECT COUNT(*) FROM formulas")) && formulae.next() &&
                                  formulae.value(0).toInt() == 62,
                              "content database holds the 62 shipped formulas");
                QSqlQuery formulaDescriptionColumn(check);
                bool hasFormulaDescription = false;
                if (formulaDescriptionColumn.exec(QStringLiteral("PRAGMA table_info(formulas)")))
                    while (formulaDescriptionColumn.next())
                        hasFormulaDescription = hasFormulaDescription ||
                                                formulaDescriptionColumn.value(1).toString() == QStringLiteral("description");
                expectContent(hasFormulaDescription, "schema version 3 stores formula descriptions in the formulas table");
                QSqlQuery variableCount(check);
                expectContent(variableCount.exec(QStringLiteral("SELECT COUNT(*) FROM variables")) && variableCount.next() &&
                                  variableCount.value(0).toInt() == 95,
                              "content database holds the 95 shipped variables");
                QSqlQuery translationCount(check);
                expectContent(translationCount.exec(QStringLiteral("SELECT COUNT(*) FROM translations")) && translationCount.next() &&
                                  translationCount.value(0).toInt() == 3067,
                              "content database holds the 3067 bundled translations");
            }
            check.close();
            check = QSqlDatabase();
            QSqlDatabase::removeDatabase(QStringLiteral("phy104-content-check"));
            // the application's connection must refuse writes whatever the file permissions are;
            // a temporary copy is used so a regression can never dirty the shipped file
            {
                QTemporaryDir copyDir;
                const QString copyPath = copyDir.filePath(QStringLiteral("content-copy.sqlite3"));
                expectContent(QFile::copy(contentPath, copyPath), "a copy of the content database can be made");
                SqliteContentDatabase copy(copyPath);
                expectContent(copy.isReady(), "the copy opens and passes validation");
                if (copy.isReady()) {
                    QSqlQuery write(copy.handle());
                    expectContent(!write.exec(QStringLiteral("INSERT INTO formulas(id, sort_order, name, equation, chapter) "
                                                             "VALUES('phy104-must-not-write', 100000, 'x', 'x=1', 'nature_of_light')")),
                                  "the content database connection refuses writes");
                }
            }
            // a plain SQLite file that is not the PHY104 content database fails closed with a readable error
            {
                QTemporaryDir wrongDir;
                const QString wrongPath = wrongDir.filePath(QStringLiteral("not-content.sqlite3"));
                QSqlDatabase plain = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("phy104-wrong-content"));
                plain.setDatabaseName(wrongPath);
                if (plain.open()) {
                    QSqlQuery make(plain);
                    make.exec(QStringLiteral("CREATE TABLE something(id INTEGER PRIMARY KEY)"));
                    make.finish();
                }
                plain.close();
                plain = QSqlDatabase();
                QSqlDatabase::removeDatabase(QStringLiteral("phy104-wrong-content"));
                SqliteContentDatabase wrong(wrongPath);
                expectContent(!wrong.isReady() && !wrong.errorString().isEmpty(),
                              "a foreign SQLite file is rejected with a readable error: " + wrong.errorString().toStdString());
                SqliteContentDatabase missing(wrongDir.filePath(QStringLiteral("does-not-exist.sqlite3")));
                expectContent(!missing.isReady() && missing.errorString().contains(QStringLiteral("missing")),
                              "a missing content database is rejected with a readable error");
            }
        }

        // ---- the bundled assets: meta (release), themes, translations, the generated Nix metadata ----
        // The Qt resources that used to carry these are gone; the shipped database is the store.
        {
            auto expectBundled = [&](bool ok, const std::string& what) { if (!ok) { ++failures; std::cerr << "FAIL: " << what << "\n"; } };
            QSqlDatabase check = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("phy104-bundled-check"));
            check.setDatabaseName(contentPath);
            expectBundled(check.open(), "content database opens for asset inspection");
            if (check.isOpen()) {
                // meta: the release metadata CMake reads at configure time (version.h is generated from this)
                QSqlQuery meta(check);
                expectBundled(meta.exec(QStringLiteral("SELECT key, value FROM meta")), "the meta table reads");
                QHash<QString, QString> metaValues;
                while (meta.next()) metaValues.insert(meta.value(0).toString(), meta.value(1).toString());
                for (const char* key : {"version", "name", "description", "features", "attribution.lead",
                                        "michelson_convention.formula"})
                    expectBundled(metaValues.contains(QString::fromLatin1(key)),
                                  std::string("meta carries ") + key);
                const QString releaseVersion = metaValues.value(QStringLiteral("version"));
                expectBundled(QRegularExpression(QStringLiteral("^\\d+\\.\\d+\\.\\d+$")).match(releaseVersion).hasMatch(),
                              "meta version is MAJOR.MINOR.PATCH: " + releaseVersion.toStdString());
                expectBundled(metaValues.value(QStringLiteral("features")).startsWith(QLatin1Char('[')),
                              "meta features holds the JSON feature list");
                // packaging/nix/version.nix cannot parse SQLite at evaluation time, so it is generated
                // from these rows; this keeps the two from drifting apart.
                QFile nixFile(SOURCE_DIR "/packaging/nix/version.nix");
                expectBundled(nixFile.open(QIODevice::ReadOnly), "packaging/nix/version.nix is readable");
                if (nixFile.isOpen()) {
                    const QString nix = QString::fromUtf8(nixFile.readAll());
                    const QRegularExpression versionLine(QStringLiteral("version = \"([0-9.]+)\""));
                    const QRegularExpression nameLine(QStringLiteral("name = \"([^\"]*)\""));
                    const QRegularExpression descriptionLine(QStringLiteral("description = \"([^\"]*)\""));
                    const QString nixVersion = versionLine.match(nix).captured(1);
                    const QString nixName = nameLine.match(nix).captured(1);
                    const QString nixDescription = descriptionLine.match(nix).captured(1);
                    expectBundled(nixVersion == releaseVersion,
                                  "packaging/nix/version.nix declares the database version (regenerate it from meta)");
                    expectBundled(nixName == metaValues.value(QStringLiteral("name")),
                                  "packaging/nix/version.nix declares the database name");
                    expectBundled(nixDescription == metaValues.value(QStringLiteral("description")),
                                  "packaging/nix/version.nix declares the database description");
                }
                // themes: 16 palettes, dense order, exactly the 41 color keys the UI knows
                QSqlQuery themes(check);
                expectBundled(themes.exec(QStringLiteral("SELECT id, family, label, sort_order, dark FROM themes ORDER BY sort_order")),
                              "the themes table reads");
                QStringList themeIds;
                int darkThemes = 0, order = 0;
                while (themes.next()) {
                    expectBundled(themes.value(3).toInt() == order, "theme orders are dense from 0");
                    ++order;
                    if (themes.value(4).toInt() != 0) ++darkThemes;
                    const QString id = themes.value(0).toString();
                    expectBundled(!themes.value(1).toString().isEmpty() && !themes.value(2).toString().isEmpty(),
                                  "theme has a family and a label: " + id.toStdString());
                    themeIds << id;
                }
                expectBundled(themeIds.size() == 16, "the content database ships the 16 palettes");
                expectBundled(darkThemes == 10, "the content database ships the 10 dark palettes");
                const QStringList colorKeys{
                    "bg", "bgPage", "sidebar", "titleBar", "card", "cardHover", "input", "canvas", "grid", "border", "borderCard",
                    "surface", "surfaceHover", "headerButtonBorder", "placeholder", "okDot", "badDot", "text", "muted", "dim",
                    "accentPrimary", "accentPrimaryHover", "accentPrimaryPressed", "accentPrimaryTint", "accentAmber", "accentAmberHover",
                    "accentAmberPressed", "accentAmberTint", "accentTeal", "accentTealHover", "lime", "error", "errorBg",
                    "yellow", "green", "red", "orange", "blue", "aqua", "amber", "sage"};
                const QRegularExpression colorValue(QStringLiteral("^#[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$"));
                for (const QString& id : themeIds) {
                    QSqlQuery colors(check);
                    colors.prepare(QStringLiteral("SELECT key, value FROM theme_colors WHERE theme_id = ?"));
                    colors.addBindValue(id);
                    expectBundled(colors.exec(), "theme colors read for " + id.toStdString());
                    QSet<QString> seen;
                    while (colors.next()) {
                        const QString key = colors.value(0).toString();
                        const QString value = colors.value(1).toString();
                        expectBundled(colorKeys.contains(key), "theme " + id.toStdString() + " has no unknown color " + key.toStdString());
                        expectBundled(colorValue.match(value).hasMatch(),
                                      "theme " + id.toStdString() + " color " + key.toStdString() + " is a hex color: " + value.toStdString());
                        seen.insert(key);
                    }
                    expectBundled(seen.size() == colorKeys.size(),
                                  "theme " + id.toStdString() + " defines exactly the 41 colors");
                }
            }
            check.close();
            check = QSqlDatabase();
            QSqlDatabase::removeDatabase(QStringLiteral("phy104-bundled-check"));
            try {
                registerBundledContent(content.handle());
                expectBundled(!translationCatalog().arabic().isEmpty(),
                              "registerBundledContent copies the Arabic catalog out of the content database");
                expectBundled(!themeCatalog().themes().isEmpty(),
                              "registerBundledContent copies the themes out of the content database");
            } catch (const std::exception& e) {
                expectBundled(false, std::string("registerBundledContent: ") + e.what());
            }
            const QHash<QString, QString>& arabic = translationCatalog().arabic();
            for (const QString& key : {QStringLiteral("White light"),
                                       QStringLiteral("SCHEMATIC"),
                                       QStringLiteral("Ray fan schematic"),
                                       QStringLiteral("Sound effects: On"),
                                       QStringLiteral("Sound effects: Muted"),
                                       QStringLiteral("Sound volume"),
                                       QStringLiteral("Toggle sound effects mute"),
                                       QStringLiteral("ADJUST d > a"),
                                       QStringLiteral("Equation graph"),
                                       QStringLiteral("Left side"),
                                       QStringLiteral("Right side"),
                                       QStringLiteral("Equation value (SI)"),
                                       QStringLiteral("Enter valid values in all but one field to graph the equation."),
                                       QStringLiteral("Solution"),
                                       QStringLiteral("Mirror mode shows a detailed spherical-mirror ray diagram in the full central workspace.")}) {
                expectBundled(arabic.contains(key) && !arabic.value(key).isEmpty(),
                              "the content database ships the Arabic label: " + key.toStdString());
            }
            const auto hasArabic = [](const QString& text) {
                for (const QChar ch : text)
                    if (ch.unicode() >= 0x0600 && ch.unicode() <= 0x06ff) return true;
                return false;
            };
            for (const Formula& formula : engine.formulas()) {
                const QString description = QString::fromStdString(formula.description);
                expectBundled(!description.isEmpty(), "formula has a concise catalogue description: " + formula.id);
                expectBundled(arabic.contains(description) && hasArabic(arabic.value(description)),
                              "formula description has an Arabic translation: " + formula.id);
            }
            for (const QString& key : {QStringLiteral("Equation graph"), QStringLiteral("Left side"),
                                       QStringLiteral("Right side"), QStringLiteral("Equation value (SI)"),
                                       QStringLiteral("Enter valid values in all but one field to graph the equation."),
                                       QStringLiteral("Solution")}) {
                expectBundled(arabic.contains(key) && hasArabic(arabic.value(key)),
                              "Formula Solver graph label has an Arabic translation: " + key.toStdString());
            }
            const QStringList polarizationDiagramLabels{
                QStringLiteral("Three polarizers"),
                QStringLiteral("For unpolarized input, the first ideal polarizer leaves I₀ = Iᵢₙ/2. A middle polarizer at θ₂ and an analyzer at θ transmit successive cos² projections; both axes are measured from P₁."),
                QStringLiteral("Fresnel interface"),
                QStringLiteral("At Brewster's angle the reflected p-polarized component vanishes. For unpolarized incident light, any remaining reflected component is s-polarized; the reflected and refracted rays are perpendicular."),
                QStringLiteral("THREE POLARIZERS · MALUS’ LAW"), QStringLiteral("Analyzer · θ"),
                QStringLiteral("FRESNEL INTERFACE · BREWSTER ANGLE"), QStringLiteral("Dielectric interface"),
                QStringLiteral("Reflected · s remains"), QStringLiteral("Refracted"),
                QStringLiteral("p-polarized reflection vanishes"), QStringLiteral("Three polarizers and Malus's law"),
                QStringLiteral("Three ideal polarizers show how each transmission axis projects the remaining electric field and changes the transmitted intensity."),
                QStringLiteral("Fresnel reflection at Brewster's angle"),
                QStringLiteral("An incident ray reflects and refracts at a dielectric interface; at Brewster's angle the reflected p-polarized component vanishes.")};
            for (const QString& key : polarizationDiagramLabels)
                expectBundled(arabic.contains(key) && hasArabic(arabic.value(key)),
                              "polarization/Brewster diagram string has an Arabic translation: " + key.toStdString());
            const QString lensRegisterTitle = QStringLiteral("GAUSSIAN LENS REGISTER");
            expectBundled(arabic.contains(lensRegisterTitle) && hasArabic(arabic.value(lensRegisterTitle)),
                          "the thin-lens result register has an Arabic translation");
            const QStringList newFormulaIds{
                "mirror_rotation", "refraction_deviation", "thin_prism_approx", "lensmaker_medium",
                "chromatic_focal_shift", "achromatic_doublet", "second_lens_object_distance", "total_magnification",
                "separated_lenses_power", "magnifier_near_point", "magnifier_relaxed_eye", "microscope_relaxed_eye",
                "microscope_near_point", "telescope_normal_magnification", "telescope_normal_length"};
            const QSet<QString> newVariableIds{
                "dtheta_mirror", "dtheta_reflected", "theta1_refraction", "theta2_refraction", "deviation",
                "n_element", "n_medium", "f_red", "f_violet", "omega1", "omega2", "f1", "f2", "p2", "q1",
                "separation", "M1", "M2", "Mtotal", "P1", "P2", "Psystem", "Dnear", "Mang", "fObjective",
                "fEyepiece", "L_tube", "Ltel"};
            for (const QString& id : newFormulaIds) {
                const Formula* formula = engine.findById(id.toStdString());
                expectBundled(formula != nullptr, "the new formula has a catalog record: " + id.toStdString());
                if (!formula) continue;
                const QString title = QString::fromStdString(formula->name);
                expectBundled(arabic.contains(title) && hasArabic(arabic.value(title)),
                              "the new formula title has an Arabic translation: " + title.toStdString());
                for (const Variable& variable : formula->variables) {
                    if (!newVariableIds.contains(QString::fromStdString(variable.id))) continue;
                    const QString name = QString::fromStdString(variable.name);
                    const QString description = QString::fromStdString(variable.description);
                    expectBundled(arabic.contains(name) && hasArabic(arabic.value(name)),
                                  "the new variable has an Arabic label: " + name.toStdString());
                    expectBundled(arabic.contains(description) && hasArabic(arabic.value(description)),
                                  "the new variable has an Arabic description: " + description.toStdString());
                }
            }
            const auto placeholders = [](const QString& text) {
                QSet<int> indexes;
                for (int i = 0; i + 1 < text.size(); ++i)
                    if (text.at(i) == '%' && text.at(i + 1).isDigit() && text.at(i + 1) != '0') indexes.insert(text.at(i + 1).digitValue());
                return indexes;
            };
            // Strings that are the same in both languages: theme names, file types, formulas,
            // symbols and diagnostic codes (E_INPUT_RANGE is a stable token, not prose).
            const QSet<QString> languageNeutral{
                "%1 (%2)", "= %1 × %2 / %3 + %4", "A4 · PDF", "CSV (.csv)", "Catppuccin", "Dracula",
                "E_INPUT_RANGE", "Excel (.xls)", "Excel + CSV", "FSR = λ / m", "Gruvbox", "I / Imax",
                "I = I₀ cos²θ", "I/Imax", "I/Imax = %1", "I_r / I_r,max", "I_t / I_t,max", "Neon Cyber",
                "Nord", "R = |m| × N_used", "Solarized",
                "Tokyo Night", "a = 0.1 mm", "a sin θ₁ = λ", "d", "Δ = 2d cos θ + λ/2", "Δ = 2d cos θ + λ/2 = mλ",
                "Δdestr = 2d cos θ + λ/2 = (m + 1/2)λ", "Rₚ(θᵢ) = %1", "θB = %1° · R_p(θᵢ) = %2",
                "θB = %1° · Rp(θB) = 0", "θB = atan(%1) = %2°", "θt = %1°", "θᵢ = %1°", "n = sin[(A) = %1°)",
                "n = sin[(A+δmin)/2] / sin(A/2)", "sin θ₁ = %1", "tan θB = n₂ / n₁ = %1",
                "w = 2L tan θ₁ = %1", "|m| ≤ floor(d/λ) = %1", "θB = atan(%1)", "θ_env = %1",
                "θc = asin(n₂ / n₁)", "θ₁ = asin(%1)", "−1 ≤ mλ/d − sin θᵢ ≤ 1"};
            // Translations that leave a placeholder out on purpose: Arabic forms the plural by itself.
            const QSet<QString> placeholderExceptions{QStringLiteral("● Parsed · %1 variable%2 detected")};
            const QStringList markers{QStringLiteral("[cite:"), QStringLiteral("TODO"), QStringLiteral("FIXME"),
                                      QStringLiteral("XXX"), QStringLiteral("Lorem")};
            int neutral = 0, patterns = 0;
            for (auto it = arabic.constBegin(); it != arabic.constEnd(); ++it) {
                const QString key = it.key();
                const QString value = it.value();
                expectBundled(!key.isEmpty() && !value.isEmpty(), "catalog entry is not empty: \"" + key.toStdString() + "\"");
                expectBundled(!hasArabic(key), "catalog key is English: \"" + key.toStdString() + "\"");
                if (key == value) {
                    ++neutral;
                    expectBundled(languageNeutral.contains(key),
                                  "\"" + key.toStdString() + "\" is one of the strings that are the same in both languages");
                } else {
                    expectBundled(hasArabic(value),
                                  "the translation of \"" + key.toStdString() + "\" is Arabic");
                }
                const QSet<int> inKey = placeholders(key), inValue = placeholders(value);
                if (!inKey.isEmpty()) ++patterns;
                if (inKey != inValue)
                    expectBundled(placeholderExceptions.contains(key) && (inValue - inKey).isEmpty(),
                                  "the translation of \"" + key.toStdString() + "\" keeps its placeholders");
                for (const QString& marker : markers)
                    expectBundled(!key.contains(marker) && !value.contains(marker),
                                  "catalog entry \"" + key.toStdString() + "\" has no " + marker.toStdString() + " marker");
            }
            expectBundled(neutral == languageNeutral.size(), "every string listed as the same in both languages is in the catalog");
            expectBundled(patterns > 100, "the catalog has pattern keys");
            for (const QString& key : placeholderExceptions)
                expectBundled(arabic.contains(key) && placeholders(key) != placeholders(arabic.value(key)),
                              "the placeholder exception for \"" + key.toStdString() + "\" still applies");
            // Run-time assembled keys (the sources build them from parts the catalog holds separately).
            // Inlined from the retired tools/i18n/dynamic_keys.json: every one of them must be in the catalog.
            const QStringList dynamicKeys{
                QStringLiteral("CAUCHY / crown glass"),            // ExperimentReports.cpp joins "CAUCHY / " and the glass name
                QStringLiteral("CAUCHY / flint glass"),            // likewise
                QStringLiteral("CAUCHY / heavy flint"),            // likewise
                QStringLiteral("Calculation paused / d must be > 0"),  // ExperimentReports.cpp joins the prefix and the check name
                QStringLiteral("Converging element · NEGLIGIBLE"),       // thick-lens aberration class is appended at run time
                QStringLiteral("Converging element · OVER-CORRECTED"),
                QStringLiteral("Converging element · UNDER-CORRECTED"),
                // ExperimentReports.cpp joins the thick-lens interpretation from the principal-plane
                // distances, the aperture, the aberration class and the ray-crossing sentence; baking
                // the class and the crossing side into the pattern keeps them translated too.
                QStringLiteral("The principal planes are imaginary surfaces inside the glass, %1 cm / %2 cm from the vertices: all distances are measured from them, which is why the thick lens does not obey the thin-lens equation from the vertices. Spherical aberration (third order, D = %3 cm): NEGLIGIBLE — marginal rays cross %4 cm in front of the paraxial focus."),
                QStringLiteral("The principal planes are imaginary surfaces inside the glass, %1 cm / %2 cm from the vertices: all distances are measured from them, which is why the thick lens does not obey the thin-lens equation from the vertices. Spherical aberration (third order, D = %3 cm): NEGLIGIBLE — marginal rays cross %4 cm behind the paraxial focus."),
                QStringLiteral("The principal planes are imaginary surfaces inside the glass, %1 cm / %2 cm from the vertices: all distances are measured from them, which is why the thick lens does not obey the thin-lens equation from the vertices. Spherical aberration (third order, D = %3 cm): UNDER-CORRECTED — marginal rays cross %4 cm in front of the paraxial focus."),
                QStringLiteral("The principal planes are imaginary surfaces inside the glass, %1 cm / %2 cm from the vertices: all distances are measured from them, which is why the thick lens does not obey the thin-lens equation from the vertices. Spherical aberration (third order, D = %3 cm): UNDER-CORRECTED — marginal rays cross %4 cm behind the paraxial focus."),
                QStringLiteral("The principal planes are imaginary surfaces inside the glass, %1 cm / %2 cm from the vertices: all distances are measured from them, which is why the thick lens does not obey the thin-lens equation from the vertices. Spherical aberration (third order, D = %3 cm): OVER-CORRECTED — marginal rays cross %4 cm in front of the paraxial focus."),
                QStringLiteral("The principal planes are imaginary surfaces inside the glass, %1 cm / %2 cm from the vertices: all distances are measured from them, which is why the thick lens does not obey the thin-lens equation from the vertices. Spherical aberration (third order, D = %3 cm): OVER-CORRECTED — marginal rays cross %4 cm behind the paraxial focus."),
                QStringLiteral("The principal planes are imaginary surfaces inside the glass, %1 cm / %2 cm from the vertices: all distances are measured from them, which is why the thick lens does not obey the thin-lens equation from the vertices. Spherical aberration (third order, D = %3 cm): NOT FOCUSED (diverging) — marginal rays cross %4 cm in front of the paraxial focus."),
                QStringLiteral("The principal planes are imaginary surfaces inside the glass, %1 cm / %2 cm from the vertices: all distances are measured from them, which is why the thick lens does not obey the thin-lens equation from the vertices. Spherical aberration (third order, D = %3 cm): NOT FOCUSED (diverging) — marginal rays cross %4 cm behind the paraxial focus."),
                QStringLiteral("Diagram, chart and retained results show the last valid result, not the current inputs."),  // ReportSupport.cpp replaces %RUN% when no run is recorded yet
                QStringLiteral("Diagram, chart and retained results show %1, not the current inputs."),  // the substituted run label stays a pattern argument
                QStringLiteral("Diffraction (%1)"),                // SolverPage.cpp chapter filter item: title + formula count
                QStringLiteral("Diffraction Grating curve"),       // ModelExperimentPages.cpp series name from the experiment and " curve"
                QStringLiteral("Enter %1 ≥ 0."),  // ExperimentReports.cpp validateSigma joins "Enter " + label + " ≥ 0."
                QStringLiteral("Expression is nested too deeply (limit 64)"),  // ParseDepth.h: parser name + " is nested too deeply (limit " + kMaxParseDepth
                QStringLiteral("LaTeX is nested too deeply (limit 64)"),
                QStringLiteral("Michelson Interferometry curve"),
                QStringLiteral("Nature of Light & Propagation (%1)"),
                QStringLiteral("Nou Elan"),                           // hidden family label in Settings → Appearance
                QStringLiteral("Nou Elan themes are now available in Appearance."), // Equation Lab unlock status
                QStringLiteral("Dark Ocean"),                          // hidden Nou Elan variant label
                QStringLiteral("Newton's Rings curve"),
                QStringLiteral("Polarization & Malus's Law (%1)"),
                QStringLiteral("Polarization (Malus & Brewster) curve"),
                QStringLiteral("Scroll Left"),                     // QTabBar's scroller button accessible name; no project file writes it
                QStringLiteral("Scroll Right"),
                QStringLiteral("Single-Slit Diffraction curve"),
                QStringLiteral("Spherical Mirrors & Thin Lenses (%1)"),
                QStringLiteral("TIR & Prisms (%1)"),
                QStringLiteral("The slit width sets the envelope and the separation sets the fine fringes: %1 bright maxima lie inside the central envelope, and the fringe at m = %2 is missing because it lands on the first slit minimum."),  // WaveExperiments.cpp appends the optional clause
                QStringLiteral("The slit width sets the envelope and the separation sets the fine fringes: %1 bright maxima lie inside the central envelope."),
                QStringLiteral("Thin-Film Interference (%1)"),
                QStringLiteral("Thin-Film Interference curve"),
                QStringLiteral("Wave Interference (%1)"),
            };
            for (const QString& dynamicKey : dynamicKeys)
                expectBundled(arabic.contains(dynamicKey),
                              "dynamic key \"" + dynamicKey.toStdString() + "\" is in the catalog");
        }

        // ---- the Arabic glossary: docs/ARABIC_GLOSSARY.md decides how a physics term is written ----
        // The Lua checker was retired with the JSON catalog; these are the same rules: a form in
        // the "Avoid" column appears in no translation, and a term in the "Arabic" column still
        // appears in at least one. Words are compared without marks and with the alef, taa marbuta
        // and alef maqsura spellings folded; the definite article and one proclitic are optional.
        {
            auto expectGlossary = [&](bool ok, const std::string& what) { if (!ok) { ++failures; std::cerr << "GLOSSARY FAIL: " << what << "\n"; } };
            const QHash<QString, QString>& arabic = translationCatalog().arabic();
            QFile glossaryFile(SOURCE_DIR "/docs/ARABIC_GLOSSARY.md");
            expectGlossary(glossaryFile.open(QIODevice::ReadOnly), "docs/ARABIC_GLOSSARY.md is readable");

            const auto isMark = [](ushort cp) {
                switch (cp) {
                case 0x0640: case 0x064B: case 0x064C: case 0x064D: case 0x064E: case 0x064F:
                case 0x0650: case 0x0651: case 0x0652: case 0x0653: case 0x0654: case 0x0655:
                case 0x0670: case 0x061C: case 0x200E: case 0x200F:
                    return true;
                default:
                    return false;
                }
            };
            const auto fold = [](ushort cp) -> ushort {
                switch (cp) {
                case 0x0623: case 0x0625: case 0x0622: case 0x0671: return 0x0627;   // alef spellings
                case 0x0629: return 0x0647;                                          // taa marbuta -> haa
                case 0x0649: return 0x064A;                                          // alef maqsura -> yaa
                default: return cp;
                }
            };
            const auto isArabicLetter = [](ushort cp) {
                return (cp >= 0x0621 && cp <= 0x064A) || (cp >= 0x0671 && cp <= 0x06D3);
            };
            const auto isProclitic = [](ushort cp) {
                return cp == 0x0648 || cp == 0x0628 || cp == 0x0643 || cp == 0x0644 || cp == 0x0641;
            };
            constexpr ushort kAlef = 0x0627, kLam = 0x0644;
            const auto textOf = [](const std::vector<ushort>& cps, std::size_t from) {
                QString s;
                s.reserve(static_cast<int>(cps.size() - from));
                for (std::size_t i = from; i < cps.size(); ++i) s.append(QChar(static_cast<char16_t>(cps[i])));
                return s;
            };
            // Every spelling a word is compared by: itself, without the article, without a proclitic,
            // and without both. Two words are the same when their spellings overlap.
            const auto wordSpellings = [&](const std::vector<ushort>& folded) {
                QStringList out;
                const bool alefLam = folded.size() >= 4 && folded[0] == kAlef && folded[1] == kLam;
                const bool lamLam = folded.size() >= 4 && folded[0] == kLam && folded[1] == kLam;
                const std::vector<ushort> body = (alefLam || lamLam) ? std::vector<ushort>(folded.begin() + 2, folded.end()) : folded;
                out << textOf(folded, 0);
                if (body.size() != folded.size()) out << textOf(body, 0);
                if (!body.empty() && isProclitic(body[0]) && body.size() >= 4) {
                    const std::vector<ushort> stripped(body.begin() + 1, body.end());
                    out << textOf(stripped, 0);
                    if (stripped.size() >= 4 && stripped[0] == kAlef && stripped[1] == kLam)
                        out << textOf(stripped, 2);
                }
                return out;
            };
            // The words of a text: every run of Arabic letters, marks removed, as a list of spellings.
            const auto arabicWords = [&](const QString& text) {
                QList<QStringList> words;
                std::vector<ushort> current;
                const auto flush = [&] {
                    if (current.empty()) return;
                    std::vector<ushort> folded;
                    folded.reserve(current.size());
                    for (ushort cp : current) folded.push_back(fold(cp));
                    words.append(wordSpellings(folded));
                    current.clear();
                };
                for (const QChar ch : text) {
                    const ushort cp = static_cast<ushort>(ch.unicode());
                    if (isMark(cp)) continue;
                    if (isArabicLetter(cp)) current.push_back(cp);
                    else flush();
                }
                flush();
                return words;
            };
            // The accusative ending "ًا" leaves an alef once the tanween is removed, so a word also
            // matches the same word plus one trailing alef ("منشورًا" is "منشور").
            const auto sameWord = [](const QStringList& a, const QStringList& b) {
                const QString alef = QStringLiteral("ا");
                for (const QString& x : a)
                    for (const QString& y : b)
                        if (x == y || x == y + alef || y == x + alef) return true;
                return false;
            };
            const auto findPhrase = [&](const QList<QStringList>& haystack, const QList<QStringList>& phrase) {
                if (phrase.isEmpty() || phrase.size() > haystack.size()) return -1;
                for (int i = 0; i + phrase.size() <= haystack.size(); ++i) {
                    bool match = true;
                    for (int j = 0; j < phrase.size(); ++j)
                        if (!sameWord(haystack[i + j], phrase[j])) { match = false; break; }
                    if (match) return i;
                }
                return -1;
            };

            if (glossaryFile.isOpen() && !arabic.isEmpty()) {
                struct Term {
                    int line = 0;
                    QString english;
                    QString arabic;
                    QList<QList<QStringList>> bannedWords;   // banned phrases, pre-tokenized
                    QStringList bannedRaw;            // for messages
                    QList<QStringList> words;         // pre-tokenized glossary term
                };
                QList<Term> terms;
                int lineNo = 0;
                bool inTable = false;
                const QString document = QString::fromUtf8(glossaryFile.readAll());
                for (const QString& rawLine : document.split('\n')) {
                    ++lineNo;
                    const QString line = rawLine.trimmed();
                    if (!line.startsWith(QLatin1Char('|'))) { inTable = false; continue; }
                    QStringList cells = line.split('|');
                    if (!cells.isEmpty() && cells.front().trimmed().isEmpty()) cells.removeFirst();
                    if (!cells.isEmpty() && cells.back().trimmed().isEmpty()) cells.removeLast();
                    for (QString& cell : cells) cell = cell.trimmed();
                    if (cells.size() >= 3 && cells.at(0) == QLatin1String("English") && cells.at(1) == QLatin1String("Arabic")
                        && cells.at(2) == QLatin1String("Avoid")) {
                        inTable = true;
                        continue;
                    }
                    if (!inTable || (!cells.isEmpty() && QRegularExpression(QStringLiteral("^-+$")).match(cells.at(0)).hasMatch()))
                        continue;
                    const QString english = cells.value(0), arabicTerm = cells.value(1), avoid = cells.value(2);
                    if (english.isEmpty() || arabicTerm.isEmpty()) {
                        expectGlossary(false, QString("ARABIC_GLOSSARY.md:%1: a row needs an English and an Arabic term")
                                              .arg(lineNo).toStdString());
                        continue;
                    }
                    Term term;
                    term.line = lineNo;
                    term.english = english;
                    term.arabic = arabicTerm;
                    term.words = arabicWords(arabicTerm);
                    const QStringList bannedForms = QString(avoid).replace(QChar(0x060C), QLatin1Char(',')).split(',');
                    for (const QString& raw : bannedForms) {
                        const QString form = raw.trimmed();
                        if (form.isEmpty()) continue;
                        const QList<QStringList> words = arabicWords(form);
                        if (words.isEmpty()) continue;
                        term.bannedRaw << form;
                        term.bannedWords.append(words);
                    }
                    terms.append(std::move(term));
                }
                QHash<QString, QString> seenEnglish;
                for (const Term& term : terms) {
                    const QString key = term.english.toLower();
                    if (seenEnglish.contains(key) && seenEnglish.value(key) != term.arabic)
                        expectGlossary(false, QString("ARABIC_GLOSSARY.md:%1: \"%2\" is listed as both \"%3\" and \"%4\"")
                                               .arg(term.line).arg(term.english, seenEnglish.value(key), term.arabic).toStdString());
                    seenEnglish.insert(key, term.arabic);
                }
                QList<QPair<QString, QList<QStringList>>> translationWords;   // {English key, words}
                translationWords.reserve(arabic.size());
                for (auto it = arabic.constBegin(); it != arabic.constEnd(); ++it)
                    translationWords.append({it.key(), arabicWords(it.value())});
                int withBanned = 0, problems = 0;
                for (const Term& term : terms) {
                    if (!term.bannedWords.isEmpty()) ++withBanned;
                    int used = 0;
                    for (const auto& [key, words] : translationWords) {
                        if (findPhrase(words, term.words) >= 0) ++used;
                        for (qsizetype i = 0; i < term.bannedWords.size(); ++i) {
                            if (findPhrase(words, term.bannedWords.at(i)) >= 0) {
                                ++problems;
                                if (problems <= 20)
                                    std::cerr << "GLOSSARY FAIL: banned form \"" << term.bannedRaw.at(i).toStdString()
                                              << "\" (use \"" << term.arabic.toStdString() << "\") in translation \""
                                              << key.left(100).toStdString() << "\"\n";
                            }
                        }
                    }
                    if (used == 0)
                        expectGlossary(false, QString("ARABIC_GLOSSARY.md:%1: \"%2\" is not used by any translation (looked for \"%3\")")
                                               .arg(term.line).arg(term.arabic, term.english).toStdString());
                }
                expectGlossary(problems == 0,
                               QString("%1 banned form(s) appear in the catalog (%2 terms checked)").arg(problems).arg(terms.size()).toStdString());
                std::cout << "glossary ok: " << terms.size() << " terms (" << withBanned << " with a banned form), "
                          << translationWords.size() << " translations scanned\n";
            }
        }

        // ---- the Study Hub: the chapters of the content database, in course order, every rule with its explanation ----
        {
            auto expectData = [&](bool ok, const std::string& what) { if (!ok) { ++failures; std::cerr << "FAIL: " << what << "\n"; } };
            const auto topics = studyHub.loadAll();
            expectData(topics.size() >= 8, "study hub has at least 8 chapters");
            expectData(topics.front().id == "refraction" && topics.front().title.find("Refraction") != std::string::npos,
                       "the study hub keeps the course order of the content database (first chapter)");
            for (const auto& t : topics) {
                expectData(!t.id.empty() && !t.title.empty() && !t.chapter.empty(), "study chapter has id/title/chapter: " + t.title);
                expectData(!t.summary.empty(), "study chapter has a summary: " + t.title);
                expectData(!t.rules.empty(), "study chapter has rules: " + t.title);
                for (const auto& r : t.rules) {
                    expectData(!r.formula.empty(), "rule has a formula: " + t.title);
                    expectData(!r.explain.empty(), "rule is explained: " + t.title);
                }
                for (const auto& c : t.constants) expectData(!c.name.empty() && !c.value.empty(), "constant has name + value: " + t.title);
            }
        }

        // ---- the read-only structured study-note catalog retains every uploaded field ----
        {
            auto expectNotesData = [&](bool ok, const std::string& what) {
                if (!ok) { ++failures; std::cerr << "FAIL: " << what << "\n"; }
            };
            expectNotesData(studyMaterials.size() == 24, "the study-note catalog contains all 24 records");
            const std::vector<std::string> expectedChapters = {
                "Ch1 Reflection & Refraction", "Ch2 Polarization & EM Waves", "Ch3 Mirrors & Lenses",
                "Ch4 Wave Optics", "Ch5 Diffraction & Gratings"};
            std::vector<std::string> chapters;
            std::set<std::string> ids;
            std::set<std::string> types;
            std::size_t contentLines = 0;
            std::size_t equationLines = 0;
            for (const StudyNote& note : studyMaterials) {
                expectNotesData(!note.id.empty() && ids.insert(note.id).second,
                                "study-note IDs are present and unique: " + note.id);
                expectNotesData(!note.chapter.empty() && !note.type.empty() && !note.title.empty(),
                                "study note retains chapter, type and title: " + note.id);
                expectNotesData(!note.content.empty() && !note.equations.empty(),
                                "study note retains key points and equations: " + note.id);
                types.insert(note.type);
                contentLines += note.content.size();
                equationLines += note.equations.size();
                if (chapters.empty() || chapters.back() != note.chapter) chapters.push_back(note.chapter);
                for (const std::string& line : note.content) {
                    expectNotesData(!line.empty(), "study-note content is non-empty: " + note.id);
                    expectNotesData(line.find("[cite:") == std::string::npos,
                                    "study-note content carries no raw citation marker: " + note.id);
                }
                for (const std::string& equation : note.equations)
                    expectNotesData(!equation.empty(), "study-note equation is non-empty: " + note.id);
            }
            expectNotesData(chapters == expectedChapters, "the catalog covers chapters 1 through 5 in order");
            expectNotesData(types == std::set<std::string>{"concept", "exam", "summary"},
                            "all three study-note types are retained");
            expectNotesData(contentLines == 138 && equationLines == 93,
                            "all 138 content points and 93 equations from the bundled catalog are retained");
            const auto hasEquation = [&](const std::string& noteId, const std::string& fragment) {
                const auto note = std::find_if(studyMaterials.begin(), studyMaterials.end(),
                                               [&](const StudyNote& item) { return item.id == noteId; });
                return note != studyMaterials.end() &&
                       std::any_of(note->equations.begin(), note->equations.end(),
                                   [&](const std::string& equation) {
                                       return equation.find(fragment) != std::string::npos;
                                   });
            };
            expectNotesData(hasEquation("ch1_propagation_snell", "\\theta_i = \\theta_r"),
                            "the Law of Reflection appears as a standalone equation");
            expectNotesData(hasEquation("ch1_propagation_snell", "\\frac{v_1}{v_2}"),
                            "the Snell velocity-ratio equivalence is present");
            expectNotesData(hasEquation("ch3_refraction_spherical_surface", "d'=d\\left(\\frac{n_b}{n_a}\\right)"),
                            "apparent depth appears in its unsigned form as well as signed image distance");
            expectNotesData(hasEquation("ch1_dispersion_prism_deviation", "A = r_1 + r_2"),
                            "the prism apex relation is present");
            expectNotesData(hasEquation("ch1_dispersion_prism_deviation", "(n_V-n_R)A"),
                            "the thin-prism angular-dispersion relation is present");
            expectNotesData(hasEquation("ch3_thin_prisms_lens_dispersion", "\\delta_V-\\delta_R"),
                            "dispersive power is linked to prism deviations");
            expectNotesData(hasEquation("ch4_thin_film_reflection_phase", "\\Delta\\phi=\\pi"),
                            "the π reflection phase reversal appears as an equation");
            expectNotesData(hasEquation("ch4_thin_film_reflection_phase", "\\Delta\\phi=0"),
                            "the zero phase reversal appears as an equation");
            expectNotesData(hasEquation("ch4_thin_film_reflection_phase", "t_{\\min}=\\frac{\\lambda_0}{4"),
                            "the quarter-wave anti-reflective coating thickness is present");
            expectNotesData(hasEquation("ch4_newton_michelson", "D_{m,\\text{dark}}^2"),
                            "the Newton dark-ring diameter relation is present");
            expectNotesData(hasEquation("ch4_newton_michelson", "r_{m,\\text{bright}}^2"),
                            "the Newton bright-ring radius relation is present");
            expectNotesData(hasEquation("ch5_single_slit_diffraction", "\\Delta\\theta_{\\text{central}}"),
                            "the small-angle central angular-width relation is present");
            const auto planeMirrorNote = std::find_if(studyMaterials.begin(), studyMaterials.end(), [](const StudyNote& note) {
                return note.id == "ch1_plane_mirrors_ray_limits";
            });
            expectNotesData(planeMirrorNote != studyMaterials.end(), "the plane-mirror note is retained");
            if (planeMirrorNote != studyMaterials.end()) {
                const auto hasContent = [&](const std::string& first, const std::string& second) {
                    return std::any_of(planeMirrorNote->content.begin(), planeMirrorNote->content.end(),
                                       [&](const std::string& line) {
                                           return line.find(first) != std::string::npos &&
                                                  line.find(second) != std::string::npos;
                                       });
                };
                expectNotesData(hasContent("60°", "five images"),
                                "the plane-mirror note retains the qualified 60-degree, five-image example");
                expectNotesData(hasContent("off-center object", "unending"),
                                "the parallel-mirror note states the source's off-center ideal case");
                const bool qualifiedCountContent =
                    hasContent("q = 360°/θ", "angle bisector") &&
                    hasContent("N = floor(q)", "odd q with an off-bisector object");
                const bool qualifiedCountEquation =
                    std::any_of(planeMirrorNote->equations.begin(), planeMirrorNote->equations.end(),
                                [](const std::string& equation) {
                                    return equation.find("q=\\frac{360") != std::string::npos &&
                                           equation.find("N=q-1") != std::string::npos &&
                                           equation.find("angle bisector") != std::string::npos;
                                });
                const bool qualifiedCountOtherCases =
                    std::any_of(planeMirrorNote->equations.begin(), planeMirrorNote->equations.end(),
                                [](const std::string& equation) {
                                    return equation.find("N=q\\quad") != std::string::npos &&
                                           equation.find("odd integer") != std::string::npos &&
                                           equation.find("\\lfloor q\\rfloor") != std::string::npos;
                                });
                expectNotesData(qualifiedCountContent && qualifiedCountEquation && qualifiedCountOtherCases,
                                "the two-mirror image-count rule states all integer and noninteger cases");
            }
        }

        // ---- the legacy Study Hub notes file: read-only import of schema 1 and 2 ----
        {
            const QString path = QDir::tempPath() + "/phy104_study_hub_notes_test.json";
            QFile::remove(path);
            QMap<QString, StudyHubNote> notes{
                {"refraction", {"Snell's law notes", "Angles are measured from the normal."}},
                {"prisms", {"δ = i₁ + i₂ − A", "Minimum deviation gives the refractive index."}}
            };
            QString error;
            auto expectNotes = [&](bool ok, const std::string& what) {
                if (!ok) { ++failures; std::cerr << "FAIL: " << what << "\n"; }
            };
            const QByteArray current = legacyStudyHubNotes(notes);
            expectNotes(writeFile(path, current), "a schema-2 Study Hub notes fixture is written");
            QMap<QString, StudyHubNote> loaded;
            expectNotes(readLegacyStudyHubNotes(path, loaded, &error) && error.isEmpty() && loaded == notes,
                        "Study Hub note text and summary load from the legacy file");
            expectNotes(readFileBytes(path) == current, "reading the legacy notes file leaves it byte-for-byte unchanged");

            // Existing version-1 files stored only a string for each chapter; keep those notes intact.
            const QJsonObject legacyRoot{{"format", "phy104-study-hub-notes"}, {"version", 1},
                                         {"notes", QJsonObject{{"refraction", "legacy note"}}}};
            QFile legacy(path);
            expectNotes(legacy.open(QIODevice::WriteOnly | QIODevice::Truncate), "legacy Study Hub notes file opens");
            if (legacy.isOpen()) {
                legacy.write(QJsonDocument(legacyRoot).toJson());
                legacy.close();
                QMap<QString, StudyHubNote> migrated;
                expectNotes(readLegacyStudyHubNotes(path, migrated, &error) &&
                            migrated.value("refraction").text == "legacy note" && migrated.value("refraction").summary.empty(),
                            "version-1 Study Hub notes load with an empty summary");
            }

            const QByteArray damagedJson("{not valid JSON");
            QFile damaged(path);
            expectNotes(damaged.open(QIODevice::WriteOnly | QIODevice::Truncate), "damaged notes fixture opens");
            if (damaged.isOpen()) {
                damaged.write(damagedJson);
                damaged.close();
                QMap<QString, StudyHubNote> preserved{{"keep", {"retain", "existing in-memory data"}}};
                const auto beforeLoad = preserved;
                expectNotes(!readLegacyStudyHubNotes(path, preserved, &error) && preserved == beforeLoad && !error.isEmpty(),
                            "malformed notes JSON is reported without changing loaded notes");
                const bool intact = damaged.open(QIODevice::ReadOnly) && damaged.readAll() == damagedJson;
                damaged.close();
                expectNotes(intact, "malformed notes JSON remains intact after the rejected import");
            }
            // A version the application does not know is refused the same way, and a file that is
            // not there is not an error at all.
            const QJsonObject futureRoot{{"format", "phy104-study-hub-notes"}, {"version", 3}, {"notes", QJsonObject{}}};
            const QByteArray futureBytes = QJsonDocument(futureRoot).toJson();
            expectNotes(writeFile(path, futureBytes), "unsupported-version notes fixture is written");
            QMap<QString, StudyHubNote> preserved{{"keep", {"retain", "existing in-memory data"}}};
            const auto beforeLoad = preserved;
            expectNotes(!readLegacyStudyHubNotes(path, preserved, &error) && preserved == beforeLoad && !error.isEmpty() &&
                        readFileBytes(path) == futureBytes,
                        "an unsupported notes version is rejected without changing loaded notes or the file");
            QMap<QString, StudyHubNote> none{{"keep", {"retain", "existing in-memory data"}}};
            expectNotes(readLegacyStudyHubNotes(path + ".missing", none, &error) && none.isEmpty() && error.isEmpty(),
                        "a missing legacy notes file yields no notes and is not an error");
            QFile::remove(path);
        }

        // ---- chapters + FormulaManager on the real data ----
        auto expect = [&](bool ok, const std::string& what) { if (!ok) { ++failures; std::cerr << "FAIL: " << what << "\n"; } };
        // The preference store is process-wide: a block that configures it has to close it and give
        // the default paths back, or the blocks that follow open a database in a temporary
        // directory that is gone, or import from a file that no longer exists. Every block that
        // configures the store checks that it gave it back, and so does the end of the suite.
        auto expectStoreHandedBack = [&](const std::string& where) {
            expect(SqliteSettings::configuredDatabasePath().isEmpty() &&
                       SqliteSettings::configuredLegacySettingsPath().isEmpty() &&
                       !QSqlDatabase::connectionNames().contains(QStringLiteral("phy104-settings")),
                   "the process-wide preference store is closed and on its default paths " + where);
        };
        SqliteChapterRepository chapterRepo(content);
        FormulaManager manager(engine, chapterRepo.loadAll());
        const std::vector<std::string> expectedTitles = {
            "Nature of Light & Propagation", "Polarization & Malus's Law", "TIR & Prisms",
            "Spherical Mirrors & Thin Lenses", "Wave Interference", "Thin-Film Interference", "Diffraction"};
        expect(manager.chapters().size() == expectedTitles.size(), "7 chapters");
        for (std::size_t i = 0; i < expectedTitles.size() && i < manager.chapters().size(); ++i)
            expect(manager.chapters()[i].title == expectedTitles[i], "chapter " + expectedTitles[i]);
        const auto counts = manager.countByChapter("");
        int sum = 0;
        for (const auto& c : manager.chapters()) {
            expect(counts.count(c.id) && counts.at(c.id) > 0, "chapter has formulas: " + c.id);
            sum += counts.count(c.id) ? counts.at(c.id) : 0;
        }
        expect(sum == static_cast<int>(engine.formulas().size()), "every formula belongs to a known chapter");
        const Formula* newtonRings = engine.findById("newton_rings");
        const Variable* ringRadius = newtonRings ? newtonRings->findVariable("R") : nullptr;
        expect(newtonRings && newtonRings->equation.find("R") != std::string::npos &&
                   newtonRings->equation.find("L") == std::string::npos &&
                   ringRadius && ringRadius->display == "R" && ringRadius->name == "Radius of curvature",
               "Newton-ring radius equation and input label both use the lens curvature radius R");
        const Formula* michelsonOpd = engine.findById("michelson_opd");
        const Variable* opd = michelsonOpd ? michelsonOpd->findVariable("dopd") : nullptr;
        expect(opd && opd->display == "ΔOPD" && opd->name == "Optical path difference" && opd->unit == "m",
               "the Michelson optical-path-difference symbol is defined and linked to its metre input");
        const auto everything = manager.search("");
        expect(everything.size() == engine.formulas().size(), "empty search returns all formulas");
        expect(everything.front()->chapter == "nature_of_light" && everything.back()->chapter == "diffraction", "chapter sort order");
        expect(manager.search("SNELL").size() == 1 && manager.search("snell_law").size() == 1, "search by name / id");
        expect(manager.search("", "diffraction").size() == 6, "diffraction chapter has 6 formulas");
        expect(FormulaManager::paginate(everything, 0, 5).pageCount == 13, "62 formulas / 5 per page = 13 pages");
        for (const auto& f : engine.formulas()) {
            expect(!f.latex.empty(), "formula has LaTeX: " + f.id);
            for (const auto& v : f.variables) {
                if (v.id == "Dnear")
                    expect(v.defaultValue == "0.25", "the near-point distance defaults to 0.25 m in " + f.id);
                const auto unitOverride = f.unitOverrides.find(v.id);
                const std::string& declared = unitOverride != f.unitOverrides.end() ? unitOverride->second : v.unit;
                if (declared.empty()) continue;
                const auto choices = Units::choicesFor(declared);
                expect(choices.size() > 1 && choices.front() == declared,
                       "Formula Solver offers compatible units for " + f.id + " / " + v.id + " (" + declared + ")");
                for (const auto& choice : choices)
                    expect(choice == "D" || Units::toSI(choice).has_value(),
                           "unit choice converts: " + f.id + " / " + v.id + " / " + choice);
            }
        }

        // ---- newly added course-sheet relations: the worked examples in the Study Hub ----
        const auto expectFormulaValue = [&](const std::string& id, const std::map<std::string, std::string>& inputs,
                                            double expected, const std::string& unit) {
            const Formula* formula = engine.findById(id);
            expect(formula != nullptr, "new formula is present: " + id);
            if (!formula) return;
            const SolveResult result = solver.solve(*formula, inputs);
            expect(result.ok, "new formula solves its worked example: " + id +
                                  (result.ok ? std::string() : " (" + result.error + ")"));
            if (!result.ok) return;
            expect(std::fabs(result.value - expected) <= 1e-6,
                   "new formula matches the worked example: " + id + " expected " + full(expected) +
                       " got " + full(result.value));
            expect(result.unit == unit, "new formula reports the declared unit: " + id);
        };
        expectFormulaValue("mirror_rotation", {{"dtheta_mirror", "4"}, {"dtheta_reflected", ""}}, 8.0, "deg");
        expectFormulaValue("refraction_deviation", {{"theta1_refraction", "50"}, {"theta2_refraction", "30"},
                                                      {"deviation", ""}}, 20.0, "deg");
        expectFormulaValue("thin_prism_approx", {{"n_element", "1.52"}, {"n_medium", "1"}, {"A", "5"},
                                                   {"delta", ""}}, 2.6, "deg");
        expectFormulaValue("lensmaker_medium", {{"n_element", "1.5"}, {"n_medium", "1.33"}, {"R1", "0.10"},
                                                  {"R2", "-0.10"}, {"f_lens", ""}}, 0.391176470588235, "m");
        expectFormulaValue("chromatic_focal_shift", {{"f_red", ""}, {"f_violet", "0.10"}, {"f_lens", "0.20"},
                                                       {"nV", "1.523"}, {"nR", "1.515"}, {"nY", "1.519"}},
                           0.103082851637764, "m");
        expectFormulaValue("achromatic_doublet", {{"omega1", "0.020"}, {"f1", "0.10"}, {"omega2", "0.040"},
                                                    {"f2", ""}}, -0.20, "m");
        expectFormulaValue("achromatic_doublet", {{"f2", "-0.20"}, {"omega1", "0.020"}, {"omega2", "0.040"},
                                                    {"f1", ""}}, 0.10, "m");
        expectFormulaValue("second_lens_object_distance", {{"p2", ""}, {"separation", "0.25"}, {"q1", "0.30"}},
                           -0.05, "m");
        expectFormulaValue("total_magnification", {{"Mtotal", ""}, {"M1", "-2"}, {"M2", "3"}}, -6.0, "");
        expectFormulaValue("separated_lenses_power", {{"Psystem", ""}, {"P1", "10"}, {"P2", "5"},
                                                       {"separation", "0.25"}}, 2.5, "D");
        expectFormulaValue("magnifier_near_point", {{"Mang", ""}, {"Dnear", "0.25"}, {"f_lens", "0.05"}},
                           6.0, "");
        expectFormulaValue("magnifier_relaxed_eye", {{"Mang", ""}, {"Dnear", "0.25"}, {"f_lens", "0.05"}},
                           5.0, "");
        expectFormulaValue("microscope_relaxed_eye", {{"Mang", ""}, {"L_tube", "0.16"}, {"fObjective", "0.004"},
                                                        {"Dnear", "0.25"}, {"fEyepiece", "0.025"}}, -400.0, "");
        expectFormulaValue("microscope_near_point", {{"Mang", ""}, {"L_tube", "0.16"}, {"fObjective", "0.004"},
                                                       {"Dnear", "0.25"}, {"fEyepiece", "0.025"}}, -440.0, "");
        expectFormulaValue("telescope_normal_magnification", {{"Mang", ""}, {"fObjective", "1.0"},
                                                               {"fEyepiece", "0.025"}}, -40.0, "");
        expectFormulaValue("telescope_normal_length", {{"Ltel", ""}, {"fObjective", "1.0"},
                                                        {"fEyepiece", "0.025"}}, 1.025, "m");

        // ---- presets used by the experiment pages
        const OpticsPresets presets = presetsRepo.load();
        expect(presets.findMedium("crown") && std::fabs(presets.findMedium("crown")->n - 1.5) < 1e-9, "crown glass n = 1.5000");
        expect(presets.findMedium("air") && presets.findMedium("air")->n == 1.0, "air n = 1");
        for (const auto& m : presets.media)
            if (m.id != "air" && std::fabs(PhysicsCalculator::cauchyIndex(m.cauchyA, m.cauchyB, 589.3) - m.n) > 2e-4)
                expect(false, "Cauchy terms reproduce n at 589.3 nm: " + m.id);
        expect(!presets.sources.empty() && presets.sources[0].wavelengthNm == 532.0, "first light source is the 532 nm green laser");
        expect(referenceRepo.loadAll().size() >= 4 && referenceRepo.unitDiscipline().rfind("Unit discipline", 0) == 0, "reference topics");

        // ---- the legacy .phy session document: written as the versions before the database wrote it,
        //      read back by the importer, which never changes the file
        {
            const QString path = QDir::tempPath() + "/phy104_test_session.phy";
            SessionLog log;
            RunRecord& first = log.addRun("Prisms", "A 60°", "δmin = 37.1808°", true);
            first.series.id = "prism_sweep";
            first.series.name = "Prism sweep";
            first.series.headers = {"d_o (mm)", "d_i (mm)"};
            first.series.rows = {{10, 15.2}, {20, 12.4}, {30, kNaN}};      // a gap survives the round trip
            first.series.analysis = {{"Fit", "Weighted least squares"}, {"Slope uncertainty (1σ)", "0.015"}};
            const auto expectedAnalysis = first.series.analysis;
            log.addRun("Wave Interference", "532 nm", "β = 3.1920 mm", false);
            log.setNotes("# Notes\nunicode: θ₂ ≥ θc");
            LcdRegister reg; reg.title = "CALCULATION REGISTER"; reg.lines = {"01  n₁ sin θ₁ = n₂ sin θ₂"}; reg.resultLabel = "θ₂"; reg.resultValue = "48.5904°";
            log.setSnapshot({"Refraction & TIR", {{"n₁", "1.5"}, {"θ₁", "30 °"}}, {reg}, "θ₂ = 48.5904°", {}, ""});
            expect(!log.hasExport(), "a fresh session has no recent export");
            ExportRecord recent;
            recent.path = "/home/student/Documents/PHY104/PHY104_refraction.xls";
            recent.format = "Excel (.xls)";
            recent.series = "refraction";
            recent.when = "13 Nov 2026 · 01:42";
            recent.rows = 8;
            recent.columns = 3;
            log.setLastExport(recent);
            const QByteArray document = sessionDocumentBytes(log);
            expect(writeFile(path, document), "a session is written as a .phy document");
            const QJsonObject savedSession = QJsonDocument::fromJson(document).object();
            expect(savedSession.value("version").toInt() == kCurrentSessionFormatVersion,
                   "new sessions use the current versioned .phy format");
            expect(!savedSession.contains("drawing"), "saved session omits removed drawing data");
            SessionLog back;
            expect(readLegacySessionFile(path, back) && back.runs().size() == 2 && back.runs()[1].id == 2 && !back.runs()[1].valid, "session runs restored");
            expect(back.notes() == log.notes(), "session notes restored (UTF-8)");
            const RunRecord& kept = back.runs()[0];
            expect(kept.series.id == "prism_sweep" && kept.series.headers.size() == 2 && kept.series.rows.size() == 3,
                   "the sweep of a saved run survives the .phy file (version 7)");
            expect(kept.series.analysis == expectedAnalysis,
                   "fit and uncertainty metadata survive the saved-series JSON round trip");
            expect(kept.series.rows[2][1] != kept.series.rows[2][1], "a missing cell comes back as NaN, not 0");
            expect(back.runs()[1].series.rows.empty(), "a run without a sweep stays empty");
            const Snapshot* snap = back.snapshot("Refraction & TIR");
            expect(snap && snap->parameters.size() == 2 && snap->parameters[1].second == "30 °", "snapshot parameters restored");
            expect(snap && snap->registers.size() == 1 && snap->registers[0].resultValue == "48.5904°" && snap->registers[0].lines[0] == "01  n₁ sin θ₁ = n₂ sin θ₂",
                   "calculator registers restored");
            expect(snap && snap->notesContent == log.notes(), "snapshot carries the notes after loading");
            expect(back.hasExport() && back.lastExport().path == recent.path && back.lastExport().format == recent.format &&
                   back.lastExport().series == "refraction" && back.lastExport().when == recent.when &&
                   back.lastExport().rows == 8 && back.lastExport().columns == 3, "recent export restored from the .phy file");

            // The importer migrates the schema in memory; the user's file is never rewritten.
            QJsonObject legacySession = savedSession;
            legacySession.insert("version", 5);
            legacySession.insert("drawing", QJsonObject{{"shapes", QJsonArray{QJsonObject{{"type", "pen"}}}}});
            const QByteArray legacyBytes = QJsonDocument(legacySession).toJson();
            expect(writeFile(path, legacyBytes), "legacy session can be written for compatibility check");
            SessionLog legacyBack;
            int sourceVersion = 0;
            expect(readLegacySessionFile(path, legacyBack, &sourceVersion) && sourceVersion == 5 &&
                   legacyBack.notes() == log.notes() && legacyBack.runs().size() == log.runs().size(),
                   "legacy version-5 session data loads");
            expect(readFileBytes(path) == legacyBytes,
                   "reading a legacy session leaves the file byte-for-byte unchanged: it is migrated in memory only");

            // Version 3 predates recent-export metadata. Migration must retain the rest of the session.
            QJsonObject version3 = savedSession;
            version3.insert("version", 3);
            version3.remove("recentExport");
            expect(writeFile(path, QJsonDocument(version3).toJson()), "version-3 fixture can be written");
            SessionLog version3Back;
            expect(readLegacySessionFile(path, version3Back, &sourceVersion) && sourceVersion == 3 &&
                   version3Back.notes() == log.notes() && version3Back.runs().size() == 2,
                   "version-3 sessions without recent-export data still open");
            expect(!version3Back.hasExport(), "migration defaults a missing version-3 recent export to empty");

            const QJsonObject version1{{"format", "phy104-session"}, {"version", 1}, {"session", 1}};
            expect(writeFile(path, QJsonDocument(version1).toJson()), "version-1 fixture can be written");
            SessionLog version1Back;
            expect(readLegacySessionFile(path, version1Back, &sourceVersion) && sourceVersion == 1 &&
                   version1Back.runs().empty() && version1Back.notes().empty(),
                   "version-1 sessions migrate missing run and note fields safely");

            // Exercise each supported source schema with the fields introduced by that version.
            for (int sourceVersion = 1; sourceVersion <= kCurrentSessionFormatVersion; ++sourceVersion) {
                QJsonObject fixture = savedSession;
                fixture.insert("version", sourceVersion);
                if (sourceVersion == 1) {
                    fixture.remove("runs");
                    fixture.remove("notes");
                }
                if (sourceVersion < 3) fixture.remove("equations");
                if (sourceVersion < 4) fixture.remove("recentExport");
                if (sourceVersion < 5) {
                    QJsonArray oldRuns;
                    for (const QJsonValue& value : fixture.value("runs").toArray()) {
                        QJsonObject run = value.toObject();
                        run.remove("series");
                        oldRuns.append(run);
                    }
                    fixture.insert("runs", oldRuns);
                }
                if (sourceVersion < 6) fixture.remove("snapshots");
                if (sourceVersion == 5 || sourceVersion == 6)
                    fixture.insert("drawing", QJsonObject{{"shapes", QJsonArray{QJsonObject{{"type", "pen"}}}}});
                const QByteArray fixtureBytes = QJsonDocument(fixture).toJson();
                const bool fixtureWritten = writeFile(path, fixtureBytes);
                SessionLog migratedVersion;
                int reportedVersion = 0;
                const bool loaded = fixtureWritten && readLegacySessionFile(path, migratedVersion, &reportedVersion);
                expect(loaded && reportedVersion == sourceVersion && migratedVersion.sessionNumber() == log.sessionNumber() &&
                       (sourceVersion == 1 || migratedVersion.runs().size() == log.runs().size()) &&
                       readFileBytes(path) == fixtureBytes,
                       "session migration fixture is accepted in memory from version " + std::to_string(sourceVersion));
            }

            QJsonObject future = savedSession;
            future.insert("version", kCurrentSessionFormatVersion + 1);
            expect(writeFile(path, QJsonDocument(future).toJson()), "future-version fixture can be written");
            SessionLog untouched;
            untouched.setNotes("leave live session untouched");
            expect(!readLegacySessionFile(path, untouched) && untouched.notes() == "leave live session untouched",
                   "an unsupported future format is rejected without mutating the live session");
            QFile::remove(path);
            SessionLog none;
            QString missingError;
            expect(!readLegacySessionFile(QDir::tempPath() + "/does_not_exist.phy", none, nullptr, &missingError) &&
                   !missingError.isEmpty(),
                   "a missing legacy session file is reported; the importer skips a file that is not there");
        }

        // ---- SQLite session migration: transactional copy, round trip, and retained JSON backup ----
        {
            QTemporaryDir directory;
            const QString legacyPath = directory.filePath("optics_lab.phy");
            const QString databasePath = directory.filePath("user_data.sqlite3");
            const QString legacyNotesPath = directory.filePath("study_hub_notes.json");
            QMap<QString, StudyHubNote> originalStudyNotes;
            originalStudyNotes.insert("refraction", StudyHubNote{"Personal note text", "Short recap"});
            const bool notesSaved = writeFile(legacyNotesPath, legacyStudyHubNotes(originalStudyNotes));
            QFile legacyNotesBeforeFile(legacyNotesPath);
            const bool legacyNotesRead = legacyNotesBeforeFile.open(QIODevice::ReadOnly);
            const QByteArray notesBackupBefore = legacyNotesRead ? legacyNotesBeforeFile.readAll() : QByteArray();
            legacyNotesBeforeFile.close();
            expect(notesSaved && legacyNotesRead, "SQLite migration fixture has a legacy Study Hub notes backup");
            SessionLog original;
            DataSeries sweep;
            sweep.id = "refraction";
            sweep.name = "Refraction sweep";
            sweep.headers = {"incident", "refracted"};
            sweep.rows = {{0.0, 0.0}, {30.0, kNaN}};
            original.addRun("Refraction", "Glass to air", "theta = 48 deg", true).series = sweep;
            original.setNotes("Keep this Markdown, including **formatting**.");
            original.setEquations({"n_1 \\sin \\theta_1 = n_2 \\sin \\theta_2"});
            Snapshot currentSnapshot;
            currentSnapshot.experiment = "Refraction";
            currentSnapshot.parameters = {{"n1", "1.5"}, {"theta1", "30 deg"}};
            currentSnapshot.headline = "theta2 = 48 deg";
            currentSnapshot.series = sweep;
            original.setSnapshot(currentSnapshot);
            ExportRecord lastExport;
            lastExport.path = "/tmp/refraction.csv";
            lastExport.format = "CSV (.csv)";
            lastExport.series = "refraction";
            lastExport.when = "2026-11-13";
            lastExport.rows = 2;
            lastExport.columns = 2;
            original.setLastExport(lastExport);
            original.setSessionNumber(42);
            const bool legacySaved = writeFile(legacyPath, sessionDocumentBytes(original));
            QFile legacyBeforeFile(legacyPath);
            const bool legacyRead = legacyBeforeFile.open(QIODevice::ReadOnly);
            const QByteArray backupBefore = legacyRead ? legacyBeforeFile.readAll() : QByteArray();
            legacyBeforeFile.close();
            expect(legacySaved && legacyRead, "SQLite migration fixture has its legacy session backup");
            {
                SqliteUserStore store(databasePath, legacyPath, legacyNotesPath);
                expect(store.isReady(), "SQLite store initializes and imports a valid legacy session: " + store.errorString().toStdString());
                SessionLog imported;
                const bool importedLoaded = store.load(imported);
                expect(importedLoaded && imported.runs().size() == 1 && imported.notes() == original.notes() &&
                       imported.equations() == original.equations() && imported.sessionNumber() == 42 &&
                       imported.runs().front().series.rows.size() == 2 &&
                       imported.runs().front().series.rows[0] == original.runs().front().series.rows[0] &&
                       imported.runs().front().series.rows[1].size() == 2 &&
                       std::isnan(imported.runs().front().series.rows[1][1]) &&
                       imported.snapshot("Refraction") && imported.snapshot("Refraction")->parameters.size() == 2 &&
                       imported.snapshot("Refraction")->series.rows.size() == 2 && imported.hasExport() &&
                       imported.lastExport().path == lastExport.path && imported.lastExport().rows == lastExport.rows,
                       "SQLite import preserves runs, snapshots, sweeps, equations, export metadata and session counter: " +
                           store.errorString().toStdString());
                std::map<std::string, StudyHubNote> importedStudyNotes;
                std::string noteStoreError;
                expect(store.load(importedStudyNotes, noteStoreError) && importedStudyNotes.size() == 1 &&
                       importedStudyNotes.at("refraction") == StudyHubNote{"Personal note text", "Short recap"},
                       "SQLite imports chapter-specific Study Hub text and summary");
                importedStudyNotes["refraction"] = StudyHubNote{"SQLite-only note", "SQLite-only summary"};
                expect(store.save(importedStudyNotes, noteStoreError), "SQLite Study Hub note updates commit atomically");
                imported.setNotes("Updated in SQLite only");
                expect(store.save(imported), "SQLite session writes succeed");
            }
            QFile legacyAfterFile(legacyPath);
            const bool legacyAfterRead = legacyAfterFile.open(QIODevice::ReadOnly);
            const QByteArray backupAfter = legacyAfterRead ? legacyAfterFile.readAll() : QByteArray();
            legacyAfterFile.close();
            expect(legacyAfterRead && backupAfter == backupBefore, "one-time import leaves the original JSON session backup byte-for-byte unchanged");
            QFile legacyNotesAfterFile(legacyNotesPath);
            const bool legacyNotesAfterRead = legacyNotesAfterFile.open(QIODevice::ReadOnly);
            const QByteArray notesBackupAfter = legacyNotesAfterRead ? legacyNotesAfterFile.readAll() : QByteArray();
            legacyNotesAfterFile.close();
            expect(legacyNotesAfterRead && notesBackupAfter == notesBackupBefore,
                   "one-time import leaves the Study Hub JSON backup byte-for-byte unchanged");
            {
                SqliteUserStore reopened(databasePath, legacyPath, legacyNotesPath);
                SessionLog restored;
                std::map<std::string, StudyHubNote> reopenedNotes;
                std::string reopenError;
                expect(reopened.isReady() && reopened.load(restored) && restored.notes() == "Updated in SQLite only" &&
                       reopened.load(reopenedNotes, reopenError) && reopenedNotes.size() == 1 && reopenedNotes.at("refraction") ==
                           StudyHubNote{"SQLite-only note", "SQLite-only summary"},
                       "SQLite session and Study Hub state persist across instances without re-importing backups");
                const QString backupPath = directory.filePath("user-data-backup.sqlite3");
                QString backupError;
                expect(reopened.backupTo(backupPath, &backupError),
                       "SQLite creates a consistent, validated backup snapshot");
                expect(!QFileInfo::exists(backupPath + QStringLiteral("-wal")) &&
                           !QFileInfo::exists(backupPath + QStringLiteral("-shm")),
                       "the SQLite backup is one self-contained file without write-ahead log sidecars");
                expect(!reopened.backupTo(backupPath, &backupError),
                       "SQLite backup refuses to overwrite an existing snapshot");
                SqliteUserStore backupStore(backupPath, directory.filePath("missing-backup-session.phy"));
                SessionLog backedUpSession;
                std::map<std::string, StudyHubNote> backedUpNotes;
                std::string backedUpNotesError;
                expect(backupStore.isReady() && backupStore.load(backedUpSession) &&
                       backedUpSession.notes() == "Updated in SQLite only" && backedUpSession.runs().size() == 1 &&
                       backedUpSession.runs().front().id == original.runs().front().id &&
                       backedUpSession.runs().front().series.rows.size() == 2 &&
                       backedUpSession.snapshot("Refraction") && backedUpSession.snapshot("Refraction")->series.rows.size() == 2 &&
                       backedUpSession.lastExport().path == lastExport.path &&
                       backupStore.load(backedUpNotes, backedUpNotesError) && backedUpNotes == reopenedNotes,
                       "SQLite backup can be reopened with session metadata, runs, snapshots, exports and notes intact");
            }

            // Upgrade an existing SQLite v2 singleton payload into normalized v3 tables.
            const QString oldDatabasePath = directory.filePath("existing-v2.sqlite3");
            const QString oldDatabaseConnection = QStringLiteral("legacy-v2-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
            {
                QSqlDatabase oldDatabase = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), oldDatabaseConnection);
                oldDatabase.setDatabaseName(oldDatabasePath);
                bool oldSchemaReady = oldDatabase.open();
                QSqlQuery oldQuery(oldDatabase);
                oldSchemaReady = oldSchemaReady &&
                    oldQuery.exec(QStringLiteral("CREATE TABLE schema_migrations(version INTEGER PRIMARY KEY, applied_at_utc TEXT NOT NULL)")) &&
                    oldQuery.exec(QStringLiteral("INSERT INTO schema_migrations VALUES(1, 'then'), (2, 'then')")) &&
                    oldQuery.exec(QStringLiteral("CREATE TABLE session_state(id INTEGER PRIMARY KEY CHECK(id=1), payload_json TEXT NOT NULL, updated_at_utc TEXT NOT NULL)"));
                QFile oldPayloadFile(legacyPath);
                oldSchemaReady = oldSchemaReady && oldPayloadFile.open(QIODevice::ReadOnly);
                const QByteArray oldPayload = oldSchemaReady ? oldPayloadFile.readAll() : QByteArray();
                oldPayloadFile.close();
                oldQuery.prepare(QStringLiteral("INSERT INTO session_state(id, payload_json, updated_at_utc) VALUES(1, ?, 'then')"));
                oldQuery.addBindValue(QString::fromUtf8(oldPayload));
                oldSchemaReady = oldSchemaReady && oldQuery.exec();
                oldDatabase.close();
                oldQuery = QSqlQuery();
                oldDatabase = QSqlDatabase();
                QSqlDatabase::removeDatabase(oldDatabaseConnection);
                expect(oldSchemaReady, "legacy SQLite v2 schema and session fixture are created");
            }
            SqliteUserStore upgradedDatabase(oldDatabasePath, directory.filePath("missing-legacy.phy"));
            SessionLog upgradedSession;
            expect(upgradedDatabase.isReady() && upgradedDatabase.load(upgradedSession) &&
                   upgradedSession.runs().size() == original.runs().size() &&
                   upgradedSession.runs().front().id == original.runs().front().id &&
                   upgradedSession.notes() == original.notes(),
                   "schema v3 migrates an existing v2 payload without changing session content");

            for (int sourceVersion = 1; sourceVersion <= kCurrentSessionFormatVersion; ++sourceVersion) {
                const QString sourcePath = directory.filePath(QStringLiteral("legacy-session-v%1.phy").arg(sourceVersion));
                const QString targetPath = directory.filePath(QStringLiteral("legacy-session-v%1.sqlite3").arg(sourceVersion));
                bool sourceReady = true;
                QJsonObject root = sessionDocument(original);
                root.insert("version", sourceVersion);
                if (sourceVersion == 1) {
                    root.remove("runs");
                    root.remove("notes");
                }
                if (sourceVersion < 3) root.remove("equations");
                if (sourceVersion < 4) root.remove("recentExport");
                if (sourceVersion < 5) {
                    QJsonArray runs;
                    for (const QJsonValue& value : root.value("runs").toArray()) {
                        QJsonObject run = value.toObject();
                        run.remove("series");
                        runs.append(run);
                    }
                    root.insert("runs", runs);
                }
                if (sourceVersion < 6) root.remove("snapshots");
                if (sourceVersion == 5 || sourceVersion == 6)
                    root.insert("drawing", QJsonObject{{"shapes", QJsonArray{QJsonObject{{"type", "pen"}}}}});
                const QByteArray fixture = QJsonDocument(root).toJson();
                QFile sourceWrite(sourcePath);
                sourceReady = sourceReady && sourceWrite.open(QIODevice::WriteOnly | QIODevice::Truncate) &&
                    sourceWrite.write(fixture) == fixture.size();
                sourceWrite.close();

                QFile sourceBeforeFile(sourcePath);
                const bool sourceBeforeRead = sourceBeforeFile.open(QIODevice::ReadOnly);
                const QByteArray sourceBefore = sourceBeforeRead ? sourceBeforeFile.readAll() : QByteArray();
                sourceBeforeFile.close();
                SqliteUserStore importedVersion(targetPath, sourcePath);
                SessionLog migratedSession;
                const bool importedSuccessfully = sourceReady && sourceBeforeRead && importedVersion.isReady() &&
                    importedVersion.load(migratedSession);
                bool versionFieldsPreserved = importedSuccessfully && migratedSession.sessionNumber() == original.sessionNumber() &&
                    (sourceVersion == 1 ? migratedSession.runs().empty() && migratedSession.notes().empty()
                                        : migratedSession.runs().size() == original.runs().size() && migratedSession.notes() == original.notes());
                if (sourceVersion >= 3) versionFieldsPreserved = versionFieldsPreserved && migratedSession.equations() == original.equations();
                if (sourceVersion >= 4) versionFieldsPreserved = versionFieldsPreserved && migratedSession.hasExport() &&
                    migratedSession.lastExport().path == original.lastExport().path;
                if (sourceVersion >= 5) versionFieldsPreserved = versionFieldsPreserved &&
                    migratedSession.runs().front().series.rows.size() == original.runs().front().series.rows.size();
                if (sourceVersion >= 6) versionFieldsPreserved = versionFieldsPreserved &&
                    migratedSession.snapshot("Refraction") != nullptr;
                QFile sourceAfterFile(sourcePath);
                const bool sourceAfterRead = sourceAfterFile.open(QIODevice::ReadOnly);
                const QByteArray sourceAfter = sourceAfterRead ? sourceAfterFile.readAll() : QByteArray();
                sourceAfterFile.close();
                expect(versionFieldsPreserved && sourceAfterRead && sourceAfter == sourceBefore,
                       "SQLite imports legacy .phy version " + std::to_string(sourceVersion) +
                       " without changing its source or losing introduced fields (error=" +
                       importedVersion.errorString().toStdString() + ", session=" +
                       std::to_string(migratedSession.sessionNumber()) + ", runs=" +
                       std::to_string(migratedSession.runs().size()) + ", notes=" + migratedSession.notes() +
                       ", equations=" + std::to_string(migratedSession.equations().size()) +
                       ", export=" + std::to_string(migratedSession.hasExport()) +
                       ", snapshots=" + std::to_string(migratedSession.snapshots().size()) + ")");
            }

            const QString rollbackDatabasePath = directory.filePath("transaction-rollback.sqlite3");
            {
                SqliteUserStore rollbackStore(rollbackDatabasePath, directory.filePath("missing-rollback-session.phy"));
                SessionLog beforeSession;
                beforeSession.setNotes("transaction before failure");
                beforeSession.addRun("Refraction", "before", "saved", true);
                std::map<std::string, StudyHubNote> beforeNotes{{"refraction", {"before", "keep this"}}};
                std::string noteError;
                expect(rollbackStore.isReady(), "transaction rollback database initializes: " +
                       rollbackStore.errorString().toStdString());
                const bool initialSessionSaved = rollbackStore.save(beforeSession);
                expect(initialSessionSaved, "initial session for rollback test is saved: " +
                       rollbackStore.errorString().toStdString());
                const bool initialNotesSaved = rollbackStore.save(beforeNotes, noteError);
                expect(initialNotesSaved, "initial notes for rollback test are saved: " + noteError);

                auto executeOnSeparateConnection = [&](const QString& sql, const QString& name) {
                    QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
                    database.setDatabaseName(rollbackDatabasePath);
                    bool ok = false;
                    if (database.open()) {
                        QSqlQuery query(database);
                        ok = query.exec(sql);
                    }
                    database.close();
                    database = QSqlDatabase();
                    QSqlDatabase::removeDatabase(name);
                    return ok;
                };
                expect(executeOnSeparateConnection(
                           QStringLiteral("CREATE TRIGGER fail_session_run BEFORE INSERT ON session_runs BEGIN SELECT RAISE(ABORT, 'test failure'); END"),
                           QStringLiteral("rollback-session-trigger")),
                       "session rollback trigger is installed");
                SessionLog failedSession = beforeSession;
                failedSession.setNotes("must roll back");
                failedSession.addRun("Lenses", "triggered", "failure", true);
                expect(!rollbackStore.save(failedSession), "failed normalized session write is rejected");
                SessionLog restoredSession;
                expect(rollbackStore.load(restoredSession) && restoredSession.notes() == beforeSession.notes() &&
                       restoredSession.runs().size() == 1,
                       "failed session write rolls back rows, metadata and compatibility shadow together");
                expect(executeOnSeparateConnection(QStringLiteral("DROP TRIGGER fail_session_run"),
                                                   QStringLiteral("rollback-session-trigger-drop")),
                       "session rollback trigger is removed");

                expect(executeOnSeparateConnection(
                           QStringLiteral("CREATE TRIGGER fail_study_note BEFORE INSERT ON study_hub_notes BEGIN SELECT RAISE(ABORT, 'test failure'); END"),
                           QStringLiteral("rollback-notes-trigger")),
                       "Study Hub rollback trigger is installed");
                std::map<std::string, StudyHubNote> failedNotes{{"refraction", {"after", "must not persist"}}};
                expect(!rollbackStore.save(failedNotes, noteError), "failed Study Hub replacement is rejected");
                std::map<std::string, StudyHubNote> restoredNotes;
                expect(rollbackStore.load(restoredNotes, noteError) && restoredNotes == beforeNotes,
                       "failed Study Hub replacement preserves the prior notes transactionally");
                expect(executeOnSeparateConnection(QStringLiteral("DROP TRIGGER fail_study_note"),
                                                   QStringLiteral("rollback-notes-trigger-drop")),
                       "Study Hub rollback trigger is removed");
            }

            const QString shadowDatabasePath = directory.filePath("shadow-mismatch.sqlite3");
            {
                SqliteUserStore shadowSeed(shadowDatabasePath, directory.filePath("missing-shadow-session.phy"));
                SessionLog shadowLog;
                shadowLog.setNotes("shadow-original");
                expect(shadowSeed.isReady() && shadowSeed.save(shadowLog),
                       "SQLite shadow mismatch fixture is initialized");
            }
            {
                const QString connection = QStringLiteral("shadow-mismatch-test-") +
                    QUuid::createUuid().toString(QUuid::WithoutBraces);
                QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
                database.setDatabaseName(shadowDatabasePath);
                bool altered = false;
                if (database.open()) {
                    QSqlQuery query(database);
                    altered = query.exec(QStringLiteral("UPDATE session_state SET payload_json = replace(payload_json, 'shadow-original', 'shadow-tampered') WHERE id=1"));
                }
                database.close();
                database = QSqlDatabase();
                QSqlDatabase::removeDatabase(connection);
                expect(altered, "SQLite compatibility shadow fixture can be modified");
            }
            SqliteUserStore shadowMismatch(shadowDatabasePath, directory.filePath("missing-shadow-session.phy"));
            expect(!shadowMismatch.isReady() && shadowMismatch.errorString().contains("do not match"),
                   "SQLite rejects a compatibility shadow that differs from normalized session rows");

            const QString truncatedDatabasePath = directory.filePath("truncated.sqlite3");
            {
                SqliteUserStore truncatedSeed(truncatedDatabasePath, directory.filePath("missing-truncated-session.phy"));
                expect(truncatedSeed.isReady(), "truncation fixture database initializes");
            }
            QFile::remove(truncatedDatabasePath + QStringLiteral("-wal"));
            QFile::remove(truncatedDatabasePath + QStringLiteral("-shm"));
            QFile truncatedDatabase(truncatedDatabasePath);
            const bool truncatedOpened = truncatedDatabase.open(QIODevice::ReadWrite);
            const bool wasTruncated = truncatedOpened && truncatedDatabase.resize(32);
            truncatedDatabase.close();
            SqliteUserStore truncatedStore(truncatedDatabasePath, directory.filePath("missing-truncated-session.phy"));
            expect(wasTruncated && !truncatedStore.isReady(),
                   "a truncated SQLite database fails closed instead of opening as empty state");

            const QString futureDatabasePath = directory.filePath("future-schema.sqlite3");
            {
                const QString connection = QStringLiteral("future-schema-fixture-") +
                    QUuid::createUuid().toString(QUuid::WithoutBraces);
                QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
                database.setDatabaseName(futureDatabasePath);
                bool fixtureReady = database.open();
                if (fixtureReady) {
                    QSqlQuery query(database);
                    fixtureReady = query.exec(QStringLiteral("CREATE TABLE schema_migrations(version INTEGER PRIMARY KEY, applied_at_utc TEXT NOT NULL)")) &&
                        query.exec(QStringLiteral("INSERT INTO schema_migrations VALUES(99, 'future')"));
                }
                database.close();
                database = QSqlDatabase();
                QSqlDatabase::removeDatabase(connection);
                expect(fixtureReady, "future-schema database fixture is created");
            }
            SqliteUserStore futureDatabase(futureDatabasePath, directory.filePath("missing-future-session.phy"));
            expect(!futureDatabase.isReady() && futureDatabase.errorString().contains("newer"),
                   "SQLite refuses to open a database from a newer application version");

            const QString legacyV1Path = directory.filePath("old-session-v1.phy");
            const QJsonObject legacyV1Root{{"format", "phy104-session"}, {"version", 1}, {"session", 5}};
            QFile legacyV1File(legacyV1Path);
            const bool legacyV1Written = legacyV1File.open(QIODevice::WriteOnly) &&
                legacyV1File.write(QJsonDocument(legacyV1Root).toJson()) > 0;
            legacyV1File.close();
            QFile legacyV1BeforeFile(legacyV1Path);
            const bool legacyV1Read = legacyV1BeforeFile.open(QIODevice::ReadOnly);
            const QByteArray legacyV1Before = legacyV1Read ? legacyV1BeforeFile.readAll() : QByteArray();
            legacyV1BeforeFile.close();
            SqliteUserStore oldSessionStore(directory.filePath("old-session.sqlite3"), legacyV1Path);
            SessionLog oldSessionLog;
            expect(legacyV1Written && legacyV1Read && oldSessionStore.isReady() &&
                   oldSessionStore.load(oldSessionLog) && oldSessionLog.sessionNumber() == 5 &&
                   oldSessionLog.runs().empty() && oldSessionLog.notes().empty(),
                   "SQLite imports an oldest-version legacy session through the compatibility codec");
            QFile legacyV1AfterFile(legacyV1Path);
            const bool legacyV1AfterRead = legacyV1AfterFile.open(QIODevice::ReadOnly);
            expect(legacyV1AfterRead && legacyV1AfterFile.readAll() == legacyV1Before,
                   "legacy session migration does not rewrite its original schema-1 source");
            legacyV1AfterFile.close();

            const QString oldNotesPath = directory.filePath("study_hub_notes_v1.json");
            const QJsonObject oldNotesRoot{{"format", "phy104-study-hub-notes"}, {"version", 1},
                                           {"notes", QJsonObject{{"legacy-chapter", "Version one note"}}}};
            QFile oldNotesFile(oldNotesPath);
            const bool oldNotesWritten = oldNotesFile.open(QIODevice::WriteOnly) &&
                oldNotesFile.write(QJsonDocument(oldNotesRoot).toJson()) > 0;
            oldNotesFile.close();
            SqliteUserStore v1NotesStore(directory.filePath("v1-notes.sqlite3"),
                                         directory.filePath("missing-session.phy"), oldNotesPath);
            std::map<std::string, StudyHubNote> v1Notes;
            std::string v1Error;
            expect(oldNotesWritten && v1NotesStore.isReady() && v1NotesStore.load(v1Notes, v1Error) &&
                   v1Notes.size() == 1 && v1Notes.at("legacy-chapter") == StudyHubNote{"Version one note", ""},
                   "SQLite imports version-1 Study Hub notes and defaults the missing summary");

            {
                const QString connection = QStringLiteral("corrupt-test-db");
                QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
                database.setDatabaseName(databasePath);
                const bool opened = database.open();
                bool corrupted = false;
                {
                    QSqlQuery corrupt(database);
                    corrupted = opened && corrupt.exec(QStringLiteral("DELETE FROM session_metadata WHERE id=1"));
                }
                database.close();
                database = QSqlDatabase();
                QSqlDatabase::removeDatabase(connection);
                expect(corrupted, "corrupt database fixture can be written");
            }
            SqliteUserStore corruptStore(databasePath, legacyPath);
            expect(!corruptStore.isReady(), "a damaged normalized session is rejected instead of falling back to the JSON shadow");

            const QString brokenLegacy = directory.filePath("broken.phy");
            QFile broken(brokenLegacy);
            expect(broken.open(QIODevice::WriteOnly) && broken.write("not-json") == 8, "malformed legacy fixture is written");
            broken.close();
            SqliteUserStore rejected(directory.filePath("rejected.sqlite3"), brokenLegacy);
            QFile brokenCheck(brokenLegacy);
            const bool brokenStillExists = brokenCheck.open(QIODevice::ReadOnly) && brokenCheck.readAll() == QByteArray("not-json");
            expect(!rejected.isReady() && brokenStillExists &&
                   rejected.errorString().contains(QStringLiteral("legacy session could not be validated")) &&
                   rejected.errorString().contains(QStringLiteral("retained")),
                   "malformed legacy session blocks migration without altering its source, and the message says so");

            const QString brokenNotesPath = directory.filePath("broken-notes.json");
            QFile brokenNotes(brokenNotesPath);
            expect(brokenNotes.open(QIODevice::WriteOnly) && brokenNotes.write("not-json") == 8,
                   "malformed legacy Study Hub notes fixture is written");
            brokenNotes.close();
            SqliteUserStore rejectedNotes(directory.filePath("rejected-notes.sqlite3"),
                                          directory.filePath("missing-session.phy"), brokenNotesPath);
            QFile brokenNotesCheck(brokenNotesPath);
            const bool brokenNotesStillExists = brokenNotesCheck.open(QIODevice::ReadOnly) &&
                brokenNotesCheck.readAll() == QByteArray("not-json");
            expect(!rejectedNotes.isReady() && brokenNotesStillExists &&
                   rejectedNotes.errorString().contains(QStringLiteral("Could not import personal Study Hub notes")),
                   "malformed Study Hub notes block migration without altering their source, and the message says so");
        }

        // ---- before and after the one-time migration: the same contents through both stores ----
        {
            QTemporaryDir directory;
            const QString legacyPath = directory.filePath("optics_lab.phy");
            const QString legacyNotesPath = directory.filePath("study_hub_notes.json");
            const QString legacySettingsPath = directory.filePath("legacy-preferences.ini");
            const QString databasePath = directory.filePath("user_data.sqlite3");

            // A session as a user would have it: runs with and without a sweep, two snapshots (one
            // with registers), notes, equations and the last export.
            SessionLog original;
            original.setSessionNumber(23);
            original.setNotes("## Lab notes\n\n- θ₂ = 48.5904° — انكسار\n- `n₁ sin θ₁ = n₂ sin θ₂`\n");
            original.setEquations({"n_1 \\sin \\theta_1 = n_2 \\sin \\theta_2", "d \\sin \\theta = m \\lambda"});
            DataSeries sweep;
            sweep.id = "refraction";
            sweep.name = "Refraction sweep";
            sweep.description = "Glass → air · n₁ = 1.5000 · n₂ = 1.0000";
            sweep.note = "sin θ is dimensionless";
            sweep.headers = {"incident", "refracted"};
            sweep.rows = {{0.0, 0.0}, {30.0, kNaN}, {1.0 / 3.0, 1.2345678901234567e-300}};
            sweep.analysis = {{"fit", "linear"}, {"slope", "0.9998"}};
            original.addRun("Refraction & TIR", "Glass → air / 30°", "θ₂ = 48.5904°", true).series = sweep;
            original.addRun("Diffraction Grating", "λ = 600 nm", "θ = 17.46°", true);
            original.addRun("Lenses & Mirrors", "f = 10 cm", "no real image", false);
            Snapshot snapshot;
            snapshot.experiment = "Refraction & TIR";
            snapshot.parameters = {{"n1", "1.5"}, {"n2", "1.0"}, {"theta1", "30°"}};
            snapshot.headline = "θ₂ = 48.5904°";
            snapshot.series = sweep;
            LcdRegister calculation;
            calculation.mode = "REFRACTION";
            calculation.lines = {"n₁ sin θ₁", "n₂ sin θ₂"};
            calculation.resultLabel = "θ₂";
            calculation.resultValue = "48.5904°";
            calculation.extraLines = {"critical angle 41.81°"};
            snapshot.registers = {calculation};
            original.setSnapshot(snapshot);
            Snapshot gratingSnapshot;
            gratingSnapshot.experiment = "Diffraction Grating";
            gratingSnapshot.parameters = {{"lambda", "600 nm"}, {"N", "5000 lines/cm"}};
            gratingSnapshot.headline = "θ = 17.46°";
            original.setSnapshot(gratingSnapshot);
            ExportRecord lastExport;
            lastExport.path = "/home/user/exports/refraction sweep.csv";
            lastExport.format = "CSV (.csv)";
            lastExport.series = "refraction";
            lastExport.when = "13 Nov 2026 · 01:42";
            lastExport.rows = 3;
            lastExport.columns = 2;
            original.setLastExport(lastExport);

            QMap<QString, StudyHubNote> originalNotes;
            originalNotes.insert("refraction", StudyHubNote{"ملاحظة شخصية", "ملخص قصير"});
            originalNotes.insert("grating", StudyHubNote{"Personal note", ""});
            originalNotes.insert("lenses", StudyHubNote{"", "Only a summary"});

            const QList<QPair<QString, QVariant>> originalPreferences{
                {QStringLiteral("ui/theme"), QStringLiteral("gruvbox-dark")},
                {QStringLiteral("ui/dark"), true},
                {QStringLiteral("ui/scale"), QStringLiteral("125")},
                {QStringLiteral("ui/language"), QStringLiteral("ar")},
                {QStringLiteral("ui/lastPage"), 7},
                {QStringLiteral("ui/lastPageSchema"), 1},
                {QStringLiteral("ui/experimentState/Refraction & TIR/n1"), 1.5},
                {QStringLiteral("ui/experimentState/Refraction & TIR/theta1"), 30.25},
                {QStringLiteral("ui/experimentState/Refraction & TIR/stateVersion"), 2},
                {QStringLiteral("ui/experimentState/Refraction & TIR/control/combo/Incident medium"), 2},
                {QStringLiteral("ui/experimentState/Refraction & TIR/control/check/Show labels"), false}};

            const bool fixturesWritten = writeFile(legacyPath, sessionDocumentBytes(original)) &&
                writeFile(legacyNotesPath, legacyStudyHubNotes(originalNotes));
            {
                QSettings legacy(legacySettingsPath, QSettings::IniFormat);
                for (const auto& [key, value] : originalPreferences) legacy.setValue(key, value);
                legacy.sync();
            }
            expect(fixturesWritten, "before/after fixture: the legacy session, notes and preferences are written");
            const auto readAll = [](const QString& path) {
                QFile file(path);
                return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
            };
            const QByteArray legacyBytes = readAll(legacyPath);
            const QByteArray legacyNotesBytes = readAll(legacyNotesPath);
            const QByteArray legacySettingsBytes = readAll(legacySettingsPath);

            // Before: what the old stores return.
            SessionLog before;
            QMap<QString, StudyHubNote> notesBefore;
            QMap<QString, QVariant> preferencesBefore;
            bool beforeLoaded = readLegacySessionFile(legacyPath, before) && readLegacyStudyHubNotes(legacyNotesPath, notesBefore);
            {
                QSettings legacy(legacySettingsPath, QSettings::IniFormat);
                for (const QString& key : legacy.allKeys()) preferencesBefore.insert(key, legacy.value(key));
            }
            beforeLoaded = beforeLoaded && preferencesBefore.size() == originalPreferences.size();
            expect(beforeLoaded && !legacyBytes.isEmpty() && !legacyNotesBytes.isEmpty() && !legacySettingsBytes.isEmpty(),
                   "before the migration the legacy session, notes and preferences are readable");

            // After: the one-time import into the database.
            SqliteSettings::setDatabasePath(databasePath);
            SqliteSettings::setLegacySettingsPath(legacySettingsPath);
            QString settingsError;
            const bool settingsReady = SqliteSettings::initialize(&settingsError);
            {
                SqliteUserStore store(databasePath, legacyPath, legacyNotesPath);
                SessionLog after;
                std::map<std::string, StudyHubNote> notesAfter;
                std::string notesError;
                SqliteSettings preferences;
                const bool afterLoaded = settingsReady && store.isReady() && store.load(after) &&
                    store.load(notesAfter, notesError);
                expect(afterLoaded, "after the import the database holds the session and the Study Hub notes: " +
                       store.errorString().toStdString());

                // The session: every field, compared as the canonical document. The session in the
                // database written back as a .phy file is what the versions before the database wrote.
                expect(sessionDocument(before) == sessionDocument(after) &&
                       sessionDocumentBytes(after) == sessionDocumentBytes(before),
                       "the imported session equals the legacy session field for field and re-exports to the same .phy bytes");

                // The personal Study Hub notes.
                std::map<std::string, StudyHubNote> expectedNotes;
                for (auto it = notesBefore.cbegin(); it != notesBefore.cend(); ++it)
                    expectedNotes.insert({it.key().toStdString(), it.value()});
                expect(notesAfter == expectedNotes, "the imported Study Hub notes equal the legacy notes");

                // The preferences: the same keys with the same type and value.
                int wrongPreferences = 0;
                QString firstWrongPreference;
                for (auto it = preferencesBefore.cbegin(); it != preferencesBefore.cend(); ++it) {
                    const QVariant stored = preferences.value(it.key());
                    if (!stored.isValid() || stored.metaType().id() != it.value().metaType().id() || stored != it.value()) {
                        if (wrongPreferences++ == 0) firstWrongPreference = it.key();
                    }
                }
                expect(wrongPreferences == 0,
                       "the imported preferences equal the legacy preferences with their type" +
                           (wrongPreferences ? ": " + std::to_string(wrongPreferences) + " wrong, first " +
                               firstWrongPreference.toStdString() : std::string()));

                // The tables hold exactly those contents.
                const QString connection = QStringLiteral("parity-counts-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
                QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
                database.setDatabaseName(databasePath);
                const auto scalar = [&](const QString& sql) {
                    int value = -1;
                    if (database.open()) {
                        QSqlQuery query(database);
                        if (query.exec(sql) && query.next()) value = query.value(0).toInt();
                    }
                    database.close();
                    return value;
                };
                const int runRows = scalar(QStringLiteral("SELECT COUNT(*) FROM session_runs"));
                const int snapshotRows = scalar(QStringLiteral("SELECT COUNT(*) FROM session_snapshots"));
                const int equationRows = scalar(QStringLiteral("SELECT COUNT(*) FROM session_equations"));
                const int noteRows = scalar(QStringLiteral("SELECT COUNT(*) FROM study_hub_notes"));
                const int preferenceRows = scalar(QStringLiteral("SELECT COUNT(*) FROM preferences"));
                const int sessionNumber = scalar(QStringLiteral("SELECT session_number FROM session_metadata WHERE id=1"));
                const int markerRows = scalar(QStringLiteral("SELECT COUNT(*) FROM source_imports WHERE source_key IN "
                                                            "('normalized-session-v3','study-hub-notes','qsettings')"));
                database = QSqlDatabase();
                QSqlDatabase::removeDatabase(connection);
                expect(runRows == static_cast<int>(after.runs().size()) &&
                       snapshotRows == static_cast<int>(after.snapshots().size()) &&
                       equationRows == static_cast<int>(after.equations().size()) &&
                       noteRows == static_cast<int>(notesAfter.size()) &&
                       preferenceRows == static_cast<int>(preferencesBefore.size()) &&
                       sessionNumber == after.sessionNumber() && markerRows == 3,
                       "the database holds one row per run, snapshot, equation, note and preference, the session number, and a marker for every import");

                // The sources are untouched.
                expect(readAll(legacyPath) == legacyBytes && readAll(legacyNotesPath) == legacyNotesBytes &&
                       readAll(legacySettingsPath) == legacySettingsBytes,
                       "the import leaves the legacy session, notes and preferences byte-for-byte unchanged");
            }

            // After the migration the database is the only store that changes.
            {
                SqliteUserStore store(databasePath, legacyPath, legacyNotesPath);
                SessionLog edited;
                std::map<std::string, StudyHubNote> editedNotes;
                std::string notesError;
                bool loaded = store.isReady() && store.load(edited) && store.load(editedNotes, notesError);
                edited.addRun("Thick Lens & Aberration", "f = 10 cm", "dᵢ = +15.6 cm", true);
                edited.setNotes("Edited after the migration");
                editedNotes["photometry"] = StudyHubNote{"New note", "New summary"};
                SqliteSettings preferences;
                preferences.setValue(QStringLiteral("ui/lastPage"), 12);
                loaded = loaded && store.save(edited) && store.save(editedNotes, notesError);
                expect(loaded && readAll(legacyPath) == legacyBytes && readAll(legacyNotesPath) == legacyNotesBytes &&
                       readAll(legacySettingsPath) == legacySettingsBytes,
                       "writes after the migration reach the database only; the legacy files keep the content they had at the import");
            }
            {
                SqliteUserStore reopened(databasePath, legacyPath, legacyNotesPath);
                SessionLog session;
                std::map<std::string, StudyHubNote> notes;
                std::string notesError;
                SqliteSettings preferences;
                const bool reopenedLoaded = reopened.isReady() && reopened.load(session) && reopened.load(notes, notesError);
                expect(reopenedLoaded && session.notes() == "Edited after the migration" && session.runs().size() == 4 &&
                       notes.size() == static_cast<std::size_t>(originalNotes.size()) + 1 &&
                       notes.at("photometry") == StudyHubNote{"New note", "New summary"} &&
                       preferences.value(QStringLiteral("ui/lastPage")).toInt() == 12 &&
                       preferences.value(QStringLiteral("ui/theme")).toString() == QStringLiteral("gruvbox-dark"),
                       "a later start reads the edited session, notes and preferences from the database without importing again");
            }

            // A first start that was interrupted after the session: the next start imports what is
            // missing and never imports the session a second time.
            const QString partialDatabasePath = directory.filePath("partial.sqlite3");
            const QString partialLegacyPath = directory.filePath("partial-optics_lab.phy");
            const QString partialNotesPath = directory.filePath("partial-study_hub_notes.json");
            const bool partialCopied = QFile::copy(legacyPath, partialLegacyPath) && QFile::copy(legacyNotesPath, partialNotesPath);
            {
                SqliteUserStore firstStart(partialDatabasePath, partialLegacyPath, partialNotesPath);
                SessionLog session;
                bool ready = firstStart.isReady() && firstStart.load(session);
                session.addRun("Wave Interference (Double-Slit)", "d = 0.2 mm", "Δy = 3.0 mm", true);
                ready = ready && firstStart.save(session);
                expect(partialCopied && ready, "interrupted-start fixture: the session is imported and then edited");
            }
            const auto executeOnPartial = [&](const QString& sql, const QString& name) {
                QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
                database.setDatabaseName(partialDatabasePath);
                bool ok = false;
                if (database.open()) {
                    QSqlQuery query(database);
                    ok = query.exec(sql);
                }
                database.close();
                database = QSqlDatabase();
                QSqlDatabase::removeDatabase(name);
                return ok;
            };
            {
                SqliteUserStore secondStart(partialDatabasePath, partialLegacyPath, partialNotesPath);
                SessionLog session;
                std::map<std::string, StudyHubNote> notes;
                std::string notesError;
                const bool completed = secondStart.isReady() && secondStart.load(session) && secondStart.load(notes, notesError);
                expect(completed && session.runs().size() == 4 && notes.size() == static_cast<std::size_t>(originalNotes.size()) &&
                       notes.at("refraction") == StudyHubNote{"ملاحظة شخصية", "ملخص قصير"} &&
                       readAll(partialLegacyPath) == legacyBytes && readAll(partialNotesPath) == legacyNotesBytes,
                       "a start that follows an interrupted one imports the missing notes and keeps the session it already had");
            }
            SqliteSettings::setDatabasePath(partialDatabasePath);
            const bool partialPreferencesReady = SqliteSettings::initialize(&settingsError);
            const bool partialPreferencesUndone = executeOnPartial(
                QStringLiteral("DELETE FROM preferences"), QStringLiteral("partial-preferences-rows")) &&
                executeOnPartial(QStringLiteral("DELETE FROM source_imports WHERE source_key='qsettings'"),
                                 QStringLiteral("partial-preferences-marker"));
            SqliteSettings::close();
            const bool partialPreferencesRetried = SqliteSettings::initialize(&settingsError);
            {
                SqliteSettings preferences;
                expect(partialPreferencesReady && partialPreferencesUndone && partialPreferencesRetried &&
                       preferences.value(QStringLiteral("ui/theme")).toString() == QStringLiteral("gruvbox-dark") &&
                       preferences.value(QStringLiteral("ui/dark")).toBool() &&
                       preferences.value(QStringLiteral("ui/experimentState/Refraction & TIR/theta1")).toDouble() == 30.25,
                       "an interrupted preferences import runs again on the next start");
            }
            SqliteSettings::close();
            SqliteSettings::setDatabasePath(QString());
            SqliteSettings::setLegacySettingsPath(QString());
            expectStoreHandedBack("after the before/after comparison");
        }

        // ---- in-memory session codec: the same bytes and values as the .phy file ----
        {
            SessionLog original;
            DataSeries sweep;
            sweep.id = "grating";
            sweep.name = "Grating sweep";
            sweep.headers = {"order", "angle"};
            sweep.rows = {{1.0, 12.4}, {2.0, kNaN}};
            original.addRun("Diffraction Grating", "600 nm", "theta = 12.4000 deg", true).series = sweep;
            original.setNotes("Notes with unicode: θ₂ ≥ θc");
            original.setEquations({"d \\sin \\theta = m \\lambda"});
            Snapshot snapshot;
            snapshot.experiment = "Diffraction Grating";
            snapshot.parameters = {{"d", "5000 lines/mm"}};
            snapshot.headline = "theta = 12.4000 deg";
            snapshot.series = sweep;
            original.setSnapshot(snapshot);
            ExportRecord exported;
            exported.path = "/tmp/grating.csv";
            exported.format = "CSV (.csv)";
            exported.series = "grating";
            exported.when = "2026-12-03";
            exported.rows = 2;
            exported.columns = 2;
            original.setLastExport(exported);

            const QString path = QDir::tempPath() + "/phy104_test_session_memory.phy";
            const bool savedToFile = writeFile(path, sessionDocumentBytes(original));
            const QByteArray fileBytes = readFileBytes(path);
            expect(savedToFile && sessionDocumentBytes(original) == fileBytes,
                   "the in-memory encoder produces the bytes of the .phy file");

            SessionLog fromMemory;
            SessionLog fromFile;
            int sourceVersion = 0;
            QString decodeError;
            const bool decoded = decodeSessionDocument(fileBytes, fromMemory, &sourceVersion, &decodeError);
            expect(decoded && decodeError.isEmpty() && sourceVersion == kCurrentSessionFormatVersion &&
                   readLegacySessionFile(path, fromFile) && fromMemory.notes() == fromFile.notes() &&
                   fromMemory.runs().size() == fromFile.runs().size() &&
                   fromMemory.runs().front().series.rows.size() == 2 &&
                   std::isnan(fromMemory.runs().front().series.rows[1][1]) &&
                   fromMemory.snapshots().size() == fromFile.snapshots().size() &&
                   fromMemory.equations() == fromFile.equations() &&
                   fromMemory.lastExport().path == fromFile.lastExport().path &&
                   fromMemory.sessionNumber() == fromFile.sessionNumber(),
                   "the in-memory decoder reads a .phy document into the same session as the file reader");

            SessionLog untouched;
            untouched.setNotes("leave live session untouched");
            expect(!decodeSessionDocument(QByteArray("not-json"), untouched, nullptr, &decodeError) &&
                   untouched.notes() == "leave live session untouched" && !decodeError.isEmpty(),
                   "a rejected document leaves the session untouched and says why");
            QFile::remove(path);
        }

        // ---- the SQLite store encodes and decodes in memory: no temporary files ----
        {
            QTemporaryDir directory;
            SessionLog original;
            DataSeries sweep;
            sweep.id = "refraction";
            sweep.name = "Refraction sweep";
            sweep.headers = {"theta1", "theta2", "R"};
            for (int i = 0; i < 200; ++i) sweep.rows.push_back({0.5 * i, 0.3 * i, 0.01 * i});
            original.addRun("Refraction", "Glass to air", "theta2 = 48.5904 deg", true).series = sweep;
            original.setNotes("encoded in memory");

            SqliteUserStore store(directory.filePath("memory.sqlite3"), directory.filePath("missing-legacy.phy"));
            SessionLog none;
            expect(store.isReady() && !store.load(none) && store.errorString().contains("No session"),
                   "an empty user database reports that no session has been saved yet");
            const bool saved = store.save(original);
            SessionLog loaded;
            const bool loadedOk = saved && store.load(loaded);
            expect(saved && loadedOk && loaded.notes() == original.notes() && loaded.runs().size() == 1 &&
                   loaded.runs().front().series.rows.size() == 200 &&
                   loaded.runs().front().series.rows[199] == sweep.rows[199],
                   "a session encoded in memory round-trips through the SQLite store");

            // The temporary directory is not needed at all: point TMPDIR at a path that does not
            // exist (where the former temp-file round trip could not even create its directory).
            const QByteArray previousTmpDir = qgetenv("TMPDIR");
            qputenv("TMPDIR", QFile::encodeName(directory.filePath("no-such-temp-dir")));
            SessionLog withoutTempDir;
            const bool savedWithoutTempDir = store.save(original);
            const bool loadedWithoutTempDir = savedWithoutTempDir && store.load(withoutTempDir);
            if (previousTmpDir.isEmpty()) qunsetenv("TMPDIR");
            else qputenv("TMPDIR", previousTmpDir);
            expect(savedWithoutTempDir && loadedWithoutTempDir && withoutTempDir.notes() == original.notes(),
                   "a session is saved and loaded without the temporary directory");

            QString shadow;
            const QString connection = QStringLiteral("shadow-bytes-test-") +
                QUuid::createUuid().toString(QUuid::WithoutBraces);
            {
                QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
                database.setDatabaseName(directory.filePath("memory.sqlite3"));
                if (database.open()) {
                    QSqlQuery query(database);
                    if (query.exec(QStringLiteral("SELECT payload_json FROM session_state WHERE id=1")) && query.next())
                        shadow = query.value(0).toString();
                }
                database.close();
                database = QSqlDatabase();
                QSqlDatabase::removeDatabase(connection);
            }
            expect(shadow == QString::fromUtf8(sessionDocumentBytes(original)),
                   "the compatibility shadow is the in-memory session document");
        }

        // ---- QSettings preference import, type preservation, and group path behavior ----
        {
            // The import reads QSettings("PHY104", "PHY104OpticalAssistant"). The real store holds
            // the user's theme, language and last page (the registry on Windows), so the test
            // writes a temporary INI file and points the import at it: nothing real is read,
            // written or restored, whatever happens in between.
            QTemporaryDir settingsDirectory;
            const QString legacyFile = settingsDirectory.filePath("legacy-preferences.ini");
            SqliteSettings::setLegacySettingsPath(legacyFile);
            QSettings legacy(legacyFile, QSettings::IniFormat);
            legacy.setValue("ui/theme", QStringLiteral("tokyo-night-dark"));
            legacy.setValue("ui/scale", QStringLiteral("125"));
            legacy.setValue("ui/language", QStringLiteral("ar"));
            legacy.setValue("ui/lastPage", 17);
            legacy.setValue("ui/dark", false);
            legacy.setValue("ui/experimentState/Refraction & TIR/n1", 1.51);
            legacy.sync();
            expect(QFileInfo::exists(legacyFile) && legacy.fileName() == legacyFile &&
                       QStandardPaths::writableLocation(QStandardPaths::AppDataLocation).contains(QStringLiteral("qttest")),
                       "the legacy preferences and the standard locations are test files, not the user's own");
            const QString settingsDatabase = settingsDirectory.filePath("settings.sqlite3");
            SqliteSettings::setDatabasePath(settingsDatabase);
            QString settingsError;
            const bool initialized = SqliteSettings::initialize(&settingsError);
            SqliteSettings preferences;
            expect(initialized && preferences.value("ui/theme").toString() == "tokyo-night-dark" &&
                   preferences.value("ui/scale").toString() == "125" && preferences.value("ui/language").toString() == "ar" &&
                   preferences.value("ui/lastPage").toInt() == 17 && !preferences.value("ui/dark", true).toBool(),
                   "SQLite imports every application preference family from QSettings with type preservation");
            SqliteSettings experiment;
            experiment.beginGroup("ui/experimentState/Refraction & TIR");
            const QVariant migratedField = experiment.value("n1");
            experiment.endGroup();
            expect(migratedField.isValid() && std::fabs(migratedField.toDouble() - 1.51) < 1e-12,
                   "SQLite preserves typed per-experiment numeric preferences and group keys");
            experiment.beginGroup("ui/experimentState/Lenses & Mirrors");
            experiment.setValue("f", 14.0);
            experiment.endGroup();
            expect(experiment.value("ui/experimentState/Lenses & Mirrors/f").toDouble() == 14.0,
                   "group state resets correctly after each experiment page");

            // A saved window geometry is a QByteArray of arbitrary bytes: the store has to give it
            // back byte for byte, not as whatever survives a QString.
            {
                QByteArray binary;
                for (int byte = 0; byte < 256; ++byte) binary.append(static_cast<char>(byte));
                binary.append(QByteArray::fromHex("00ff00"));   // and the NUL run a geometry really ends with
                SqliteSettings blobs;
                blobs.setValue(QStringLiteral("ui/windowGeometry"), binary);
                const QVariant restored = SqliteSettings{}.value(QStringLiteral("ui/windowGeometry"));
                expect(restored.metaType().id() == QMetaType::QByteArray && restored.toByteArray() == binary,
                       "SQLite stores and returns a binary preference byte for byte");
            }

            // ---- one connection, and a scope that commits its writes together ----
            {
                SqliteSettings::close();
                SqliteSettings::resetStatistics();
                SqliteSettings probe;
                probe.setValue(QStringLiteral("test/one"), 1);
                probe.setValue(QStringLiteral("test/two"), 2);
                const QVariant readBack = probe.value(QStringLiteral("test/one"));
                const SqliteSettings::Statistics afterTwoWrites = SqliteSettings::statistics();
                expect(readBack.toInt() == 1 && afterTwoWrites.opens == 1 && afterTwoWrites.commits == 2 &&
                       QSqlDatabase::connectionNames().contains(QStringLiteral("phy104-settings")),
                       "preference reads and writes share one connection that stays open");

                SqliteSettings::resetStatistics();
                bool scopeCommitted = false;
                {
                    SqliteSettings::Transaction transaction(probe);
                    for (int i = 0; i < 20; ++i) probe.setValue(QStringLiteral("test/batch/%1").arg(i), i);
                    scopeCommitted = transaction.commit();
                }
                const SqliteSettings::Statistics afterScope = SqliteSettings::statistics();
                expect(scopeCommitted && afterScope.commits == 1 && afterScope.opens == 0 &&
                       probe.value(QStringLiteral("test/batch/0")).toInt() == 0 &&
                       probe.value(QStringLiteral("test/batch/19")).toInt() == 19,
                       "a scope commits twenty keys in one transaction on the open connection");

                bool readInsideScope = false;
                {
                    SqliteSettings::Transaction transaction(probe);
                    probe.setValue(QStringLiteral("test/uncommitted"), 7);
                    readInsideScope = probe.value(QStringLiteral("test/uncommitted")).toInt() == 7;
                    transaction.rollback();
                }
                expect(readInsideScope && !probe.value(QStringLiteral("test/uncommitted")).isValid(),
                       "a read inside a scope sees its writes and a rolled-back scope keeps none of them");

                // A trigger installed from another connection rejects one key of the inner scope.
                const QString triggerConnection = QStringLiteral("preference-trigger-test-") +
                    QUuid::createUuid().toString(QUuid::WithoutBraces);
                bool triggerInstalled = false;
                {
                    QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), triggerConnection);
                    database.setDatabaseName(settingsDatabase);
                    if (database.open()) {
                        QSqlQuery query(database);
                        triggerInstalled = query.exec(QStringLiteral(
                            "CREATE TRIGGER fail_preference BEFORE INSERT ON preferences WHEN NEW.key='test/rejected' "
                            "BEGIN SELECT RAISE(ABORT, 'test failure'); END"));
                    }
                    database.close();
                    database = QSqlDatabase();
                    QSqlDatabase::removeDatabase(triggerConnection);
                }
                bool outerCommitted = false;
                bool innerCommitted = true;
                {
                    SqliteSettings::Transaction outer(probe);
                    probe.setValue(QStringLiteral("test/outer"), QStringLiteral("kept"));
                    {
                        SqliteSettings::Transaction inner(probe);
                        probe.setValue(QStringLiteral("test/inner"), QStringLiteral("discarded"));
                        probe.setValue(QStringLiteral("test/rejected"), QStringLiteral("rejected"));
                        innerCommitted = inner.commit();
                    }
                    outerCommitted = outer.commit();
                }
                expect(triggerInstalled && !innerCommitted && outerCommitted &&
                       probe.value(QStringLiteral("test/outer")).toString() == "kept" &&
                       !probe.value(QStringLiteral("test/inner")).isValid() &&
                       !probe.value(QStringLiteral("test/rejected")).isValid(),
                       "a failed write rolls back its own scope and the enclosing scope still commits");

                bool closedWhileScopeOpen = false;
                {
                    SqliteSettings::Transaction transaction(probe);
                    probe.setValue(QStringLiteral("test/closed-scope"), 1);
                    SqliteSettings::close();
                    closedWhileScopeOpen = !QSqlDatabase::connectionNames().contains(QStringLiteral("phy104-settings"));
                }
                expect(closedWhileScopeOpen && !probe.value(QStringLiteral("test/closed-scope")).isValid() &&
                       QSqlDatabase::connectionNames().contains(QStringLiteral("phy104-settings")),
                       "closing the shared connection discards an open scope and the next read reopens it");

                // A scope that starts while the connection is closed opens it. It belongs to that
                // new connection, so it must commit like any other scope.
                SqliteSettings::close();
                bool reopenedScopeCommitted = false;
                {
                    SqliteSettings::Transaction transaction(probe);
                    probe.setValue(QStringLiteral("test/reopened-scope"), 11);
                    reopenedScopeCommitted = transaction.commit();
                }
                expect(reopenedScopeCommitted && probe.value(QStringLiteral("test/reopened-scope")).toInt() == 11,
                       "a scope that opens the shared connection commits its writes");

                // The store the UI reaches through IPreferences is this one: a transaction started
                // through the interface is a scope on the same connection.
                bool interfaceScopeCommitted = false;
                {
                    const std::unique_ptr<IPreferences::Transaction> scope = phy104::preferences().transaction();
                    phy104::preferences().setValue(QStringLiteral("test/interface-scope"), 7);
                    interfaceScopeCommitted = scope->commit();
                }
                expect(interfaceScopeCommitted && probe.value(QStringLiteral("test/interface-scope")).toInt() == 7,
                       "a transaction started through IPreferences commits its writes");
            }
            {
                const QString connection = QStringLiteral("malformed-preference-test-") +
                    QUuid::createUuid().toString(QUuid::WithoutBraces);
                QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
                database.setDatabaseName(settingsDatabase);
                bool corrupted = false;
                if (database.open()) {
                    QSqlQuery query(database);
                    corrupted = query.exec(QStringLiteral("UPDATE preferences SET value_json='not-json' WHERE key='ui/theme'"));
                }
                database.close();
                database = QSqlDatabase();
                QSqlDatabase::removeDatabase(connection);
                SqliteSettings::setDatabasePath(settingsDatabase);
                QString malformedPreferenceError;
                expect(corrupted && !SqliteSettings::initialize(&malformedPreferenceError) &&
                       malformedPreferenceError.contains("ui/theme"),
                       "SQLite rejects a malformed stored preference instead of silently defaulting it");
            }
            // Back to the defaults: nothing that follows may find a path to a deleted database
            // or an import that reads a file this scope is about to remove.
            SqliteSettings::close();
            SqliteSettings::setDatabasePath(QString());
            SqliteSettings::setLegacySettingsPath(QString());
            expectStoreHandedBack("when the preference test ends");
        }

        // ---- every dynamic experiment-state key: the legacy import and the SQLite round trip ----
        {
            // The keys the twelve experiment pages persist (tests/experiment_state_keys.txt). The
            // one-time QSettings import and the SQLite store must keep every one of them with its
            // type: a field stays a double, a control/tab index an int, a check box a bool.
            QString inventoryError;
            const QVector<ExperimentStateKeys::Entry> inventory =
                ExperimentStateKeys::read(QStringLiteral(SOURCE_DIR) + QStringLiteral("/tests/experiment_state_keys.txt"), &inventoryError);
            expect(inventoryError.isEmpty() && inventory.size() >= 100,
                   "the experiment-state key inventory is readable" +
                       (inventoryError.isEmpty() ? std::string() : ": " + inventoryError.toStdString()));

            const auto sentinel = [](const QString& type, int i) -> QVariant {
                if (type == QStringLiteral("double")) return QVariant(1.25 + i * 0.001);
                if (type == QStringLiteral("bool")) return QVariant(i % 2 == 0);
                return QVariant(1000 + i);
            };
            const auto same = [](const QVariant& stored, const QVariant& expected) {
                if (!stored.isValid() || stored.metaType().id() != expected.metaType().id()) return false;
                if (expected.metaType().id() == QMetaType::Double)
                    return std::fabs(stored.toDouble() - expected.toDouble()) <= 1e-12 * std::max(1.0, std::fabs(expected.toDouble()));
                return stored == expected;
            };

            QTemporaryDir directory;
            const QString legacyFile = directory.filePath(QStringLiteral("legacy-preferences.ini"));
            const QString settingsDatabase = directory.filePath(QStringLiteral("settings.sqlite3"));
            SqliteSettings::setLegacySettingsPath(legacyFile);
            SqliteSettings::setDatabasePath(settingsDatabase);
            {
                QSettings legacy(legacyFile, QSettings::IniFormat);
                for (int i = 0; i < inventory.size(); ++i) legacy.setValue(inventory[i].fullKey(), sentinel(inventory[i].type, i));
                legacy.sync();
            }
            QString importError;
            const bool initialized = SqliteSettings::initialize(&importError);

            // The legacy store is the registry on Windows, whose key names are case-insensitive,
            // and Qt's INI backend follows the registry there. Two keys that differ only by case
            // are then a single entry: the name of the first write with the value of the last.
            // Diffraction Grating has one such pair, the order `m` and the illuminated slit count
            // `M`, which shared one value under 4.0.0 on Windows. The SQLite store compares key
            // names case-sensitively everywhere, so the import keeps every entry the legacy store
            // can hold and nothing else.
            bool legacyFoldsCase = false;
            {
                const QString probeFile = directory.filePath(QStringLiteral("case-probe.ini"));
                {
                    QSettings probe(probeFile, QSettings::IniFormat);
                    probe.setValue(QStringLiteral("Group/Key"), 1);
                    probe.setValue(QStringLiteral("Group/key"), 2);
                    probe.sync();
                }
                QSettings probe(probeFile, QSettings::IniFormat);
                legacyFoldsCase = probe.allKeys().size() == 1;
            }
            // For every inventory key: which entry carries its name (the first write of its
            // case-folded key) and which entry carries its value (the last write).
            QVector<int> nameOf(inventory.size());
            QVector<int> valueOf(inventory.size());
            {
                QHash<QString, int> firstByFolded;
                for (int i = 0; i < inventory.size(); ++i) {
                    const QString folded = legacyFoldsCase ? inventory[i].fullKey().toLower() : inventory[i].fullKey();
                    const auto it = firstByFolded.constFind(folded);
                    if (it == firstByFolded.constEnd()) {
                        firstByFolded.insert(folded, i);
                        nameOf[i] = i;
                        valueOf[i] = i;
                    } else {
                        nameOf[i] = it.value();
                        valueOf[it.value()] = i;
                    }
                }
            }
            int foldedKeys = 0;
            for (int i = 0; i < inventory.size(); ++i) if (nameOf[i] != i) ++foldedKeys;

            SqliteSettings preferences;
            int wrong = 0;
            QString firstWrong;
            for (int i = 0; i < inventory.size(); ++i) {
                const QVariant stored = preferences.value(inventory[i].fullKey());
                const bool inLegacyStore = nameOf[i] == i;
                const QVariant expected = inLegacyStore ? sentinel(inventory[i].type, valueOf[i]) : QVariant();
                const bool ok = inLegacyStore ? same(stored, expected) : !stored.isValid();
                if (!ok) {
                    if (wrong++ == 0)
                        firstWrong = QStringLiteral("%1: stored %2, expected %3")
                                         .arg(inventory[i].fullKey(),
                                              QString::fromLatin1(stored.isValid() && stored.typeName() ? stored.typeName() : "nothing"),
                                              inLegacyStore ? QString::fromLatin1(expected.typeName())
                                                            : QStringLiteral("nothing, the legacy store folds it into %1").arg(inventory[nameOf[i]].fullKey()));
                }
            }
            expect(initialized && wrong == 0,
                   "the one-time QSettings import keeps all " + std::to_string(inventory.size() - foldedKeys) +
                       " dynamic experiment-state keys with their type" +
                       (initialized ? (wrong ? ": " + std::to_string(wrong) + " wrong, first " + firstWrong.toStdString() : std::string())
                                    : ": " + importError.toStdString()));

            // The store keeps them as well: write every key again, drop the connection, read back.
            // Every key round-trips there, `m` and `M` included: the database is case-sensitive.
            SqliteSettings::close();
            {
                const SqliteSettings::Transaction transaction(preferences);
                for (int i = 0; i < inventory.size(); ++i)
                    preferences.setValue(inventory[i].fullKey(), sentinel(inventory[i].type, i + 500));
            }
            SqliteSettings::close();
            int lost = 0;
            QString firstLost;
            for (int i = 0; i < inventory.size(); ++i) {
                const QVariant stored = preferences.value(inventory[i].fullKey());
                if (!same(stored, sentinel(inventory[i].type, i + 500))) {
                    if (lost++ == 0) firstLost = inventory[i].fullKey();
                }
            }
            expect(lost == 0,
                   "every dynamic experiment-state key round-trips through the SQLite store with its type" +
                       (lost ? ": " + std::to_string(lost) + " wrong, first " + firstLost.toStdString() : std::string()));

            SqliteSettings::close();
            SqliteSettings::setDatabasePath(QString());
            SqliteSettings::setLegacySettingsPath(QString());
            expectStoreHandedBack("after the dynamic experiment-state keys");
        }

        for (unsigned seed = 1; seed <= 25; ++seed) {   // 25 different random data sets
        std::mt19937 rng(seed);
        auto sample = [&](const std::string& unit) {
            auto u = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng); };
            if (unit == "deg") return u(20, 50);
            if (unit == "rad") return u(0.5, 1.2);
            if (unit.empty())  return u(1.3, 2.5);
            return u(1.0, 5.0);
        };

        for (const auto& formula : engine.formulas()) {
            auto unitOf = [&](const Variable& v) {
                auto it = formula.unitOverrides.find(v.id);
                return it != formula.unitOverrides.end() ? it->second : v.unit;
            };
            std::map<std::string, double> original;
            std::map<std::string, std::string> inputs;
            for (const auto& v : formula.variables) {
                original[v.id] = sample(unitOf(v));
                inputs[v.id] = full(original[v.id]);
            }
            // step 1: compute the first variable from the others
            const std::string first = formula.variables.front().id;
            inputs[first] = "";
            auto base = solver.solve(formula, inputs);
            if (!base.ok) { ++skipped; continue; }             // random numbers not physically valid
            original[first] = base.value;
            inputs[first] = full(base.value);

            // step 2: blank each other variable in turn and recover it
            for (const auto& v : formula.variables) {
                if (v.id == first) continue;
                auto test = inputs;
                test[v.id] = "";
                auto res = solver.solve(formula, test);
                bool good = false;
                if (res.ok) {
                    auto close = [&](double x) {
                        return std::fabs(x - original[v.id]) <= 1e-4 * std::fabs(original[v.id]) + 1e-9; };
                    good = close(res.value);
                    for (double o : res.otherSolutions) good = good || close(o);
                }
                if (good) ++solved;
                else {
                    ++failures;
                    std::cerr << "FAIL: round trip " << formula.id << " / " << v.id << " expected "
                              << original[v.id] << " got " << (res.ok ? full(res.value) : res.error) << "\n";
                }
            }
        }
        }
        std::cout << "round trips ok: " << solved << ", formulas skipped (random values invalid): "
                  << skipped << ", failures: " << failures << "\n";
        expectStoreHandedBack("when the suite ends");
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << "\n";
        return 1;
    }
    return failures == 0 ? 0 : 1;
}
