#include "LanguageManager.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDebug>
#include <QEvent>
#include <QGuiApplication>
#include <QGroupBox>
#include <QHash>
#include <QLabel>
#include <QLayout>
#include <QRegularExpression>
#include <QSet>
#include <QVector>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPlainTextEdit>
#include "data/BundledContent.h"
#include "data/Preferences.h"
#include <QSignalBlocker>
#include <QStringList>
#include <QTabBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextEdit>
#include <QTreeWidget>
#include <QWidget>

#include <algorithm>
#include <functional>
#include <utility>

namespace phy104 {
namespace {

/// The one Arabic catalog: the `translations` table of data/content.sqlite3, copied out once at
/// start-up (registerBundledContent). An absent catalog — the content database did not validate —
/// leaves the interface in English.
const QHash<QString, QString>& arabicCatalog() {
    const QHash<QString, QString>& catalog = translationCatalog().arabic();
    if (catalog.isEmpty()) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            qWarning("LanguageManager: the content database has no translations; the interface stays English");
        }
    }
    return catalog;
}

/// Arabic -> English, for text() in English mode. When two English strings share one Arabic
/// translation the smaller key wins; the keys are visited in sorted order so that it is the same
/// on every run and platform (QHash iteration order is not).
const QHash<QString, QString>& englishCatalog() {
    static const QHash<QString, QString> reverse = [] {
        QHash<QString, QString> result;
        const auto& arabic = arabicCatalog();
        QStringList keys = arabic.keys();
        std::sort(keys.begin(), keys.end());
        for (const QString& key : keys) {
            const QString& value = arabic.value(key);
            if (!result.contains(value)) result.insert(value, key);
        }
        return result;
    }();
    return reverse;
}

/// Case-insensitive view of the catalog. A folded key with two different translations is dropped,
/// so "Light" (the theme) and "light" (the noun) can never be confused.
struct FoldedEntry {
    QString key;
    QString value;
};

const QHash<QString, FoldedEntry>& foldedArabicCatalog() {
    static const QHash<QString, FoldedEntry> folded = [] {
        QHash<QString, FoldedEntry> result;
        QSet<QString> ambiguous;
        const auto& arabic = arabicCatalog();
        QStringList keys = arabic.keys();
        std::sort(keys.begin(), keys.end());
        for (const QString& source : keys) {
            const QString key = source.toCaseFolded();
            const auto existing = result.constFind(key);
            if (existing == result.cend()) result.insert(key, FoldedEntry{source, arabic.value(source)});
            else if (existing.value().value != arabic.value(source)) ambiguous.insert(key);
        }
        for (const QString& key : ambiguous) result.remove(key);
        return result;
    }();
    return folded;
}

struct TranslationPattern {
    QString key;
    QRegularExpression expression;
    QString translation;
    QVector<int> argumentIndexes;
    /// Nothing but placeholders and punctuation ("%1 (%2)"): a guard that keeps formula-like text
    /// away from the word fallback, not a sentence. It is tried after the " · " parts.
    bool generic = false;
};

const QVector<TranslationPattern>& translationPatterns() {
    static const QVector<TranslationPattern> patterns = [] {
        QVector<TranslationPattern> result;
        static const QRegularExpression placeholder(QStringLiteral("%([1-9])"));
        const auto& catalog = arabicCatalog();
        QStringList keys = catalog.keys();
        std::sort(keys.begin(), keys.end(), [](const QString& a, const QString& b) {
            return a.size() == b.size() ? a < b : a.size() > b.size();
        });
        for (const QString& key : keys) {
            if (!key.contains(placeholder)) continue;
            QString expression = QStringLiteral("^");
            QVector<int> indexes;
            qsizetype copied = 0;
            auto matches = placeholder.globalMatch(key);
            while (matches.hasNext()) {
                const QRegularExpressionMatch match = matches.next();
                expression += QRegularExpression::escape(key.mid(copied, match.capturedStart() - copied));
                expression += QStringLiteral("(.+?)");
                indexes.push_back(match.captured(1).toInt());
                copied = match.capturedEnd();
            }
            expression += QRegularExpression::escape(key.mid(copied));
            expression += QLatin1Char('$');
            bool generic = true;
            for (const QChar ch : key)
                if (ch.isLetter()) { generic = false; break; }
            result.push_back({key, QRegularExpression(expression, QRegularExpression::CaseInsensitiveOption),
                              catalog.value(key), std::move(indexes), generic});
        }
        return result;
    }();
    return patterns;
}

/// Applies the first catalog pattern that matches the whole string. Returns false when none does.
/// A pattern that matches keeps its arguments verbatim, whatever they contain.
bool translatePattern(const QString& source, QString* translation, QString* keyUsed, bool includeGeneric = true) {
    for (const TranslationPattern& pattern : translationPatterns()) {
        if (pattern.generic && !includeGeneric) continue;
        const QRegularExpressionMatch match = pattern.expression.match(source);
        if (!match.hasMatch()) continue;
        if (keyUsed) *keyUsed = pattern.key;
        QString translated = pattern.translation;
        QHash<int, QString> arguments;
        for (qsizetype i = 0; i < pattern.argumentIndexes.size(); ++i)
            if (!arguments.contains(pattern.argumentIndexes[i])) arguments.insert(pattern.argumentIndexes[i], match.captured(static_cast<int>(i + 1)));
        for (auto it = arguments.cbegin(); it != arguments.cend(); ++it)
            translated.replace(QLatin1Char('%') + QString::number(it.key()), it.value());
        *translation = translated;
        return true;
    }
    return false;
}

struct EmbeddedTranslationPattern {
    QRegularExpression expression;
    QString translation;
};

struct EmbeddedTranslationSet {
    QRegularExpression expression;
    QVector<EmbeddedTranslationPattern> patternsByPriority;
    QHash<QString, int> priorityByFoldedKey;
};

const EmbeddedTranslationSet& embeddedTranslations() {
    static const EmbeddedTranslationSet translations = [] {
        EmbeddedTranslationSet result;
        const auto& catalog = arabicCatalog();
        QHash<QString, QString> keysByFolded;
        QHash<QString, QString> valuesByFolded;
        QSet<QString> ambiguous;
        QStringList catalogKeys = catalog.keys();
        std::sort(catalogKeys.begin(), catalogKeys.end());
        for (const QString& key : catalogKeys) {
            const QString& value = catalog.value(key);
            if (key.size() < 3 || key == value || key.contains(QLatin1Char('%'))) continue;
            bool plainWords = true;
            int letters = 0;
            for (const QChar ch : key) {
                if (ch.isLetter()) {
                    if (ch.unicode() > 0x7f) { plainWords = false; break; }
                    ++letters;
                } else if (!(ch.isSpace() || ch.unicode() == 39 || ch == QLatin1Char('-'))) {
                    plainWords = false;
                    break;
                }
            }
            if (!plainWords || letters < 3) continue;
            const QString folded = key.toCaseFolded();
            if (!keysByFolded.contains(folded)) {
                keysByFolded.insert(folded, key);
                valuesByFolded.insert(folded, value);
            } else if (valuesByFolded.value(folded) != value) {
                // A word such as "light" can be an optical noun or a theme name. Exact catalog
                // matches remain available, but ambiguous meanings are not guessed inside prose.
                ambiguous.insert(folded);
            }
        }
        QStringList keys;
        for (auto it = keysByFolded.cbegin(); it != keysByFolded.cend(); ++it)
            if (!ambiguous.contains(it.key())) keys.push_back(it.value());
        std::sort(keys.begin(), keys.end(), [](const QString& a, const QString& b) {
            return a.size() == b.size() ? a < b : a.size() > b.size();
        });

        QStringList alternatives;
        alternatives.reserve(keys.size());
        result.patternsByPriority.reserve(keys.size());
        for (int priority = 0; priority < keys.size(); ++priority) {
            const QString& key = keys[priority];
            const QString folded = key.toCaseFolded();
            alternatives.push_back(QRegularExpression::escape(key));
            const QString pattern = QStringLiteral("(?<![A-Za-z0-9_])") + QRegularExpression::escape(key) +
                                   QStringLiteral("(?![A-Za-z0-9_])");
            result.patternsByPriority.push_back({QRegularExpression(pattern, QRegularExpression::CaseInsensitiveOption),
                                                 valuesByFolded.value(folded)});
            result.priorityByFoldedKey.insert(folded, priority);
        }
        if (!alternatives.isEmpty()) {
            // One compiled alternation avoids testing every entry against every widget string.
            // The lookahead finds the longest match at each start; translateEmbedded() also recovers
            // shorter boundary-aligned prefixes before applying only the matched patterns in order.
            const QString expression = QStringLiteral("(?=(?<![A-Za-z0-9_])(") +
                                        alternatives.join(QLatin1Char('|')) +
                                        QStringLiteral(")(?![A-Za-z0-9_]))");
            result.expression = QRegularExpression(expression, QRegularExpression::CaseInsensitiveOption);
        }
        return result;
    }();
    return translations;
}

QString translateEmbedded(const QString& source) {
    const EmbeddedTranslationSet& catalog = embeddedTranslations();
    if (!catalog.expression.isValid() || catalog.patternsByPriority.isEmpty()) return source;

    const auto asciiWordCharacter = [](QChar ch) {
        const ushort code = ch.unicode();
        return (code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z') ||
               (code >= '0' && code <= '9') || code == '_';
    };
    QVector<bool> pending(catalog.patternsByPriority.size(), false);
    const auto discoverMatches = [&](const QString& text, int afterPriority) {
        const auto markIfEligible = [&](const QString& folded) {
            const auto priority = catalog.priorityByFoldedKey.constFind(folded);
            if (priority != catalog.priorityByFoldedKey.cend() && priority.value() > afterPriority)
                pending[priority.value()] = true;
        };
        auto matches = catalog.expression.globalMatch(text);
        while (matches.hasNext()) {
            const QRegularExpressionMatch match = matches.next();
            const qsizetype start = match.capturedStart(1);
            const QString matchedText = match.captured(1);
            if (start < 0 || matchedText.isEmpty()) continue;
            markIfEligible(matchedText.toCaseFolded());

            // The alternation returns only the longest matching key at this position. Also retain
            // shorter catalog keys that are prefixes of it: a later-starting higher-priority match
            // can overlap the long key while leaving one of these prefixes available, just as in
            // the original sequential replacement pass ("Clear all chapters" -> "Clear" + "All chapters").
            for (qsizetype length = 1; length < matchedText.size(); ++length) {
                const qsizetype prefixEnd = start + length;
                if (prefixEnd < text.size() && asciiWordCharacter(text.at(prefixEnd))) continue;
                markIfEligible(matchedText.left(length).toCaseFolded());
            }
        }
    };

    QString translated = source;
    discoverMatches(translated, -1);
    for (int priority = 0; priority < pending.size(); ++priority) {
        if (!pending.at(priority)) continue;
        const QString before = translated;
        const EmbeddedTranslationPattern& pattern = catalog.patternsByPriority.at(priority);
        translated.replace(pattern.expression, pattern.translation);
        // The old implementation applied catalog entries sequentially to the already-mutated text.
        // A translation can retain ASCII tokens (for example an optical symbol), so discover any
        // lower-priority matches it introduced before continuing the same ordered pass.
        if (translated != before) discoverMatches(translated, priority);
    }
    return translated;
}

constexpr int kI18nSourceRole = Qt::UserRole + 0x5A0;
constexpr int kI18nLastRole = Qt::UserRole + 0x5A1;
constexpr int kI18nTipSourceRole = Qt::UserRole + 0x5A2;
constexpr int kI18nTipLastRole = Qt::UserRole + 0x5A3;
/// Set on a combo, list, table or tree item whose text the student wrote: the language walk skips it.
constexpr int kI18nSkipRole = Qt::UserRole + 0x5A4;

/// True when the string holds an Arabic letter. A page that translated a string itself
/// (setText(text(...)), setToolTip(text(...)), a canvas label assembled from translated parts)
/// hands the language walk the Arabic result, and no remembered source goes with it. Translating
/// that a second time would run the word-level fallback over Arabic text and report the mixed
/// result as a label without a translation, so text() leaves such a value exactly as it is.
/// Catalog keys are English, so nothing is lost. Arabic-Indic digits are not letters: a number
/// the student typed is still looked up.
bool containsArabicScript(const QString& text) {
    for (const QChar ch : text) {
        if (!ch.isLetter()) continue;
        const char16_t code = ch.unicode();
        if ((code >= 0x0600 && code <= 0x06FF) || (code >= 0x0750 && code <= 0x077F) ||
            (code >= 0x08A0 && code <= 0x08FF) || (code >= 0xFB50 && code <= 0xFDFF) ||
            (code >= 0xFE70 && code <= 0xFEFF))
            return true;
    }
    return false;
}

} // namespace

LanguageManager& LanguageManager::instance() {
    static LanguageManager manager;
    return manager;
}

void LanguageManager::applyLayoutDirection() {
    QGuiApplication::setLayoutDirection(isArabic() ? Qt::RightToLeft : Qt::LeftToRight);
}

void LanguageManager::install(QApplication& app) {
    if (m_app && m_app != &app) m_app->removeEventFilter(this);
    m_app = &app;
    const QString saved = preferences().value("ui/language", "en").toString().toLower();
    m_language = saved == "ar" ? UiLanguage::Arabic : UiLanguage::English;
    app.installEventFilter(this);
    applyLayoutDirection();
}

void LanguageManager::setLanguage(UiLanguage language) {
    m_language = language;
    preferences().setValue("ui/language", isArabic() ? "ar" : "en");
    applyLayoutDirection();
    emit languageChanged(); // pages that build text themselves (history rows, result lines) rebuild it here
}

void LanguageManager::setLookupObserver(std::function<void(Lookup, const QString&)> observer) {
    m_lookupObserver = std::move(observer);
}

void LanguageManager::setUserContent(QWidget* widget) {
    if (widget) widget->setProperty("i18nSkip", true);
}

void LanguageManager::setUserContent(QTableWidgetItem* item) {
    if (item) item->setData(kI18nSkipRole, true);
}

void LanguageManager::setUserContent(QListWidgetItem* item) {
    if (item) item->setData(kI18nSkipRole, true);
}

void LanguageManager::setUserContent(QComboBox* combo, int index) {
    if (combo && index >= 0 && index < combo->count()) combo->setItemData(index, true, kI18nSkipRole);
}

void LanguageManager::setUserContent(QTreeWidgetItem* item, int column) {
    if (item) item->setData(column, kI18nSkipRole, true);
}

void LanguageManager::setVerbatim(QWidget* widget) {
    setUserContent(widget);
}

void LanguageManager::setVerbatimText(QWidget* widget) {
    if (widget) widget->setProperty("i18nVerbatimText", true);
}

void LanguageManager::setTranslatedText(QLabel* label, const QString& source) {
    if (!label) return;
    label->setProperty("i18nSkip", false);
    const QString translated = text(source);
    // Remember the source so the language walk re-translates from it instead of guessing which
    // language the text currently on screen is in.
    label->setProperty("i18nSource_text", source);
    label->setProperty("i18nLast_text", translated);
    label->setProperty("i18nLanguage_text", isArabic() ? 1 : 0);
    label->setText(translated);
}

void LanguageManager::setTranslatedText(QComboBox* combo, int index, const QString& source) {
    if (!combo || index < 0 || index >= combo->count()) return;
    combo->setItemData(index, false, kI18nSkipRole);
    const QString translated = inverseNotation(text(source));
    combo->setItemData(index, source, kI18nSourceRole);
    combo->setItemData(index, translated, kI18nLastRole);
    combo->setItemText(index, translated);
}

/// Looks the string up in the catalog. *resolved tells whether the catalog answered at all: a key
/// whose translation is the key itself (a formula, a theme name) is an answer, and the word-level
/// fallback must not run on it afterwards.
QString LanguageManager::translateCatalog(const QString& source, bool* resolved) const {
    if (resolved) *resolved = false;
    // Study Hub bullet labels keep the sentence itself as their translation key; translate the
    // decorative prefix separately so all 20 catalog paragraphs can use the existing lesson catalog.
    const QString bulletPrefix = QStringLiteral("•  ");
    if (source.startsWith(bulletPrefix)) {
        const QString body = source.mid(bulletPrefix.size());
        const QString translatedBody = text(body);
        if (translatedBody != body) {
            if (resolved) *resolved = true;
            return bulletPrefix + translatedBody;
        }
    }

    const auto translateSeparatedParts = [this, resolved](const QString& value) {
        for (const QString& separator : {QStringLiteral("  ·  "), QStringLiteral(" · ")}) {
            if (!value.contains(separator)) continue;
            const QStringList parts = value.split(separator, Qt::KeepEmptyParts);
            if (parts.size() < 2 || parts.size() > 3) continue;
            QStringList translatedParts;
            bool changed = false;
            for (const QString& part : parts) {
                const QString translated = text(part);
                changed |= translated != part;
                translatedParts.push_back(translated);
            }
            if (changed) {
                if (resolved) *resolved = true;
                return translatedParts.join(separator);
            }
        }
        return value;
    };

    if (isArabic()) {
        const auto& catalog = arabicCatalog();
        const auto it = catalog.constFind(source);
        if (it != catalog.cend()) {
            if (m_lookupObserver) m_lookupObserver(Lookup::Exact, source);
            if (resolved) *resolved = true;
            return it.value();
        }
        const auto folded = foldedArabicCatalog().constFind(source.toCaseFolded());
        if (folded != foldedArabicCatalog().cend()) {
            if (m_lookupObserver) m_lookupObserver(Lookup::CaseFolded, folded.value().key);
            if (resolved) *resolved = true;
            return folded.value().value;
        }
        QString patterned, patternKey;
        if (translatePattern(source, &patterned, &patternKey, false)) {
            if (m_lookupObserver) m_lookupObserver(Lookup::Pattern, patternKey);
            if (resolved) *resolved = true;
            return patterned;
        }
        // "04 · Wave Interference (Double-Slit)": each part is a sentence of its own, so they are
        // translated before the generic "%1 (%2)" guard, which would keep the whole line verbatim.
        const QString separated = translateSeparatedParts(source);
        if (separated != source) return separated;
        // Paragraph-composed bodies (a validation sentence plus the retained-results frame, joined
        // with a blank line in the core) are translated paragraph by paragraph when every paragraph
        // has a catalog answer of its own; the segments go through translateCatalog itself, so each
        // reports its own lookup kind. This runs after the composed patterns above, so a body with a
        // pattern of its own keeps the whole-string answer; when any paragraph is unanswered the
        // generic patterns below decide, exactly as before.
        const QStringList paragraphs = source.split(QStringLiteral("\n\n"), Qt::KeepEmptyParts);
        if (paragraphs.size() > 1 && paragraphs.size() <= 6) {
            QStringList translatedParagraphs;
            bool everyParagraphResolved = true;
            bool anyParagraphChanged = false;
            for (const QString& paragraph : paragraphs) {
                if (paragraph.trimmed().isEmpty()) {
                    translatedParagraphs.push_back(paragraph);
                    continue;
                }
                bool paragraphResolved = false;
                const QString translated = translateCatalog(paragraph, &paragraphResolved);
                everyParagraphResolved &= paragraphResolved;
                anyParagraphChanged |= paragraphResolved && translated != paragraph;
                translatedParagraphs.push_back(paragraphResolved ? translated : paragraph);
            }
            if (everyParagraphResolved && anyParagraphChanged) {
                if (resolved) *resolved = true;
                return translatedParagraphs.join(QStringLiteral("\n\n"));
            }
        }
        if (translatePattern(source, &patterned, &patternKey)) {
            if (m_lookupObserver) m_lookupObserver(Lookup::Pattern, patternKey);
            if (resolved) *resolved = true;
            return patterned;
        }
        return source;
    }
    const auto it = englishCatalog().constFind(source);
    if (it != englishCatalog().cend()) {
        if (resolved) *resolved = true;
        return it.value();
    }
    return translateSeparatedParts(source);
}

QString LanguageManager::inverseNotation(QString text) {
    // U+207B SUPERSCRIPT MINUS, not a hyphen: it is the character the interface already uses for
    // negative exponents (m⁻¹ in the optical-power lesson), so the two read consistently.
    text.replace(QStringLiteral("asin("), QStringLiteral("sin⁻¹("));
    text.replace(QStringLiteral("acos("), QStringLiteral("cos⁻¹("));
    return text;
}

/// The grating core marks a truncated order list as "… %MORE%(count) more": a core string
/// cannot know the interface language, and a catalog pattern would keep the mark verbatim
/// inside its argument ("Order angles: %1."). Both languages expand the mark here, at the
/// funnel every displayed, noted and reported copy passes through.
QString expandMoreOrdersMark(const QString& source, bool arabic) {
    static const QRegularExpression mark(QStringLiteral("%MORE%\\s*\\((\\d+)\\)\\s*more"));
    QString expanded = source;
    if (!arabic) {
        expanded.replace(mark, QStringLiteral("\\1 more orders"));
        return expanded;
    }
    // Arabic number agreement: the dual for two omitted orders, the plural for 3-10, and the
    // singular for 11 or more (21 رتبة أخرى, 5 رتب أخرى, رتبتان أخريتان).
    qsizetype offset = 0;
    QRegularExpressionMatch match;
    while ((match = mark.match(expanded, offset)).hasMatch()) {
        const QString count = match.captured(1);
        const int n = count.toInt();
        const QString tail = n == 2 ? QStringLiteral("رتتبان أخريتان")
                             : (n >= 3 && n <= 10 ? QStringLiteral("رتب أخرى")
                                                 : QStringLiteral("رتبة أخرى"));
        const qsizetype start = match.capturedStart();
        const QString replacement = count + QLatin1Char(' ') + tail;
        expanded.replace(start, match.capturedLength(), replacement);
        offset = start + replacement.size();
    }
    return expanded;
}

QString LanguageManager::text(const QString& source) const {
    if (source.isEmpty()) return source;
    // Already translated: a page that called text() itself, or a delegate that paints the text of
    // an item the walk translated, hands the Arabic back. Looking it up again would split it on
    // " · " and run the word-level fallback over Arabic words, so it is returned unchanged.
    if (isArabic() && containsArabicScript(source)) return source;

    bool resolved = false;
    const QString translated = translateCatalog(source, &resolved);
    if (resolved || translated != source) return expandMoreOrdersMark(translated, isArabic());

    // Status and error labels pad their text with a space; the catalog holds the sentence alone.
    const QString trimmed = source.trimmed();
    if (trimmed.size() != source.size()) {
        bool paddedResolved = false;
        const QString padded = translateCatalog(trimmed, &paddedResolved);
        if (paddedResolved || padded != trimmed) {
            const qsizetype start = source.indexOf(trimmed);
            return expandMoreOrdersMark(source.left(start) + padded + source.mid(start + trimmed.size()), isArabic());
        }
    }

    if (!isArabic()) return expandMoreOrdersMark(source, false);

    // Last resort for application-authored strings only: the catalog does not hold this one, so
    // replace the words it does know. Student-authored text never gets here (setUserContent()).
    // Expand the mark first so the word fallback cannot mangle its "more".
    if (m_lookupObserver) m_lookupObserver(Lookup::Fallback, source);
    return translateEmbedded(expandMoreOrdersMark(source, true));
}

void LanguageManager::translateValue(QObject* owner, const char* field, const QString& value,
                                     const std::function<void(const QString&)>& setter) {
    if (!owner) return;
    const QByteArray sourceProperty = QByteArray("i18nSource_") + field;
    const QByteArray lastProperty = QByteArray("i18nLast_") + field;
    const QByteArray languageProperty = QByteArray("i18nLanguage_") + field;
    const QVariant previousTarget = owner->property(lastProperty.constData());
    const int currentLanguage = isArabic() ? 1 : 0;
    if (previousTarget.isValid() && value == previousTarget.toString() &&
        owner->property(languageProperty.constData()).toInt() == currentLanguage)
        return; // paint events are frequent; an unchanged, already translated field needs no regex work
    const QString source = previousTarget.isValid() && value == previousTarget.toString()
        ? owner->property(sourceProperty.constData()).toString() : value;
    // text() returns a string that is already Arabic unchanged; the notation rewrite is applied to
    // the display copy only, so `source` stays the catalog key it was looked up with.
    const QString translated = inverseNotation(text(source));
    owner->setProperty(sourceProperty.constData(), source);
    owner->setProperty(lastProperty.constData(), translated);
    owner->setProperty(languageProperty.constData(), currentLanguage);
    if (translated != value && setter) setter(translated);
}

QString LanguageManager::accessibleText(const QObject* owner, const QString& name) const {
    if (!owner) return text(name);
    // The same two properties translateValue() keeps, read without writing: a name that still equals
    // what the walk last wrote is already translated, and anything else is a key to look up.
    const QVariant last = owner->property("i18nLast_accessibleName");
    const QString source = last.isValid() && name == last.toString()
        ? owner->property("i18nSource_accessibleName").toString() : name;
    return text(source);
}

void LanguageManager::translateAction(QAction* action) {
    if (!action || action->property("i18nSkip").toBool()) return;
    translateValue(action, "text", action->text(), [action](const QString& v) { action->setText(v); });
    translateValue(action, "toolTip", action->toolTip(), [action](const QString& v) { action->setToolTip(v); });
    translateValue(action, "statusTip", action->statusTip(), [action](const QString& v) { action->setStatusTip(v); });
}

void LanguageManager::translateWidget(QWidget* widget) {
    if (!widget || widget->property("i18nSkip").toBool()) return;
    auto update = [this](QObject* owner, const char* field, const QString& value, const auto& setter) {
        translateValue(owner, field, value, setter);
    };
    auto updateItem = [this](const QString& value, const QVariant& sourceValue, const QVariant& targetValue,
                             const auto& setter, const auto& store) {
        const QString source = targetValue.isValid() && value == targetValue.toString() ? sourceValue.toString() : value;
        const QString translated = text(source);
        store(source, translated);
        if (translated != value) setter(translated);
    };

    // A key that types a function name keeps the name as its text; its tooltip is still translated.
    const bool verbatimText = widget->property("i18nVerbatimText").toBool();
    if (auto* label = qobject_cast<QLabel*>(widget))
        if (!verbatimText) update(label, "text", label->text(), [label](const QString& v) { label->setText(v); });
    if (auto* button = qobject_cast<QAbstractButton*>(widget)) {
        if (!verbatimText) update(button, "text", button->text(), [button](const QString& v) { button->setText(v); });
        update(button, "toolTip", button->toolTip(), [button](const QString& v) { button->setToolTip(v); });
        // A button with no name of its own reports its text as the accessible name, so a key that
        // types an identifier ("arcsin") would be looked up as prose after being deliberately kept
        // verbatim - which is how "arcsin" reached the catalog walk as an untranslated label. The
        // tooltip above is the part of such a button that is prose, and it is still translated.
        if (!verbatimText)
            update(button, "accessibleName", button->accessibleName(), [button](const QString& v) { button->setAccessibleName(v); });
    }
    if (auto* group = qobject_cast<QGroupBox*>(widget))
        update(group, "title", group->title(), [group](const QString& v) { group->setTitle(v); });
    update(widget, "windowTitle", widget->windowTitle(), [widget](const QString& v) { widget->setWindowTitle(v); });
    update(widget, "toolTip", widget->toolTip(), [widget](const QString& v) { widget->setToolTip(v); });
    // A segmented control names itself after its tabs ("Reflected / Dark rings"). Each label is a
    // catalog key of its own, so they are translated one by one; the joined name is not a string
    // any source writes, and looking it up as one left it in English.
    const QStringList accessibleParts = widget->property("accessibleNameParts").toStringList();
    if (!accessibleParts.isEmpty()) {
        QStringList translated;
        translated.reserve(accessibleParts.size());
        for (const QString& part : accessibleParts) translated << text(part);
        widget->setAccessibleName(translated.join(QStringLiteral(" / ")));
    } else {
        // A field's unit is part of its spoken name but is never part of its caption key. It is appended
        // after the caption is looked up, and a widget that carries one skips the generic name walk
        // entirely: that walk treats the *current* name as a key, so "σ(λ) · nm" would be looked up as
        // one string - a key no source writes, which both drops the unit and reports 26 labels as
        // untranslated in the Arabic interface. The caption alone is the key; the symbol is placed.
        const QString spokenUnit = widget->property("accessibleUnitText").toString();
        const QString accessibleSource = widget->property("accessibleNameSourceKey").toString();
        const auto withUnit = [&spokenUnit](const QString& caption) {
            return spokenUnit.isEmpty() ? caption : caption + QStringLiteral(" · ") + spokenUnit;
        };
        if (!spokenUnit.isEmpty()) {
            // `labeled()` puts the caption key on the edit itself, so this is the key and never a
            // composed name. An empty key leaves the name alone rather than looking at its own output.
            if (!accessibleSource.isEmpty()) widget->setAccessibleName(withUnit(text(accessibleSource)));
        } else {
            // A key marked verbatim reports its own text as the accessible name, so this generic
            // walk would put the identifier straight back into the catalog - it runs for every
            // widget, after the button branch above has declined to translate that button's text.
            // That is how "arcsin" was still reported as an untranslated label once its text was
            // being skipped.
            if (!verbatimText)
                update(widget, "accessibleName", widget->accessibleName(), [widget](const QString& v) { widget->setAccessibleName(v); });
            if (!accessibleSource.isEmpty()) widget->setAccessibleName(text(accessibleSource));
        }
    }

    if (auto* edit = qobject_cast<QLineEdit*>(widget))
        update(edit, "placeholder", edit->placeholderText(), [edit](const QString& v) { edit->setPlaceholderText(v); });
    if (auto* edit = qobject_cast<QTextEdit*>(widget))
        update(edit, "placeholder", edit->placeholderText(), [edit](const QString& v) { edit->setPlaceholderText(v); });
    if (auto* edit = qobject_cast<QPlainTextEdit*>(widget)) {
        update(edit, "placeholder", edit->placeholderText(), [edit](const QString& v) { edit->setPlaceholderText(v); });
        // Only the untouched app-provided starter note is eligible for localization. Once the
        // student edits it, the flag is cleared and their authored content is never rewritten.
        if (edit->property("i18nBuiltinContent").toBool()) {
            const QString source = edit->property("i18nBuiltinSource").toString();
            const QString translated = text(source.isEmpty() ? edit->toPlainText() : source);
            edit->setProperty("i18nBuiltinLastText", translated);
            if (translated != edit->toPlainText()) {
                const QSignalBlocker blocker(edit);
                edit->setPlainText(translated);
            }
        }
    }

    if (auto* combo = qobject_cast<QComboBox*>(widget)) {
        const QSignalBlocker blocker(combo);
        for (int i = 0; i < combo->count(); ++i) {
            if (combo->itemData(i, kI18nSkipRole).toBool()) continue;
            const QVariant source = combo->itemData(i, kI18nSourceRole);
            const QVariant target = combo->itemData(i, kI18nLastRole);
            updateItem(combo->itemText(i), source, target,
                [combo, i](const QString& v) { combo->setItemText(i, v); },
                [combo, i](const QString& s, const QString& t) {
                    combo->setItemData(i, s, kI18nSourceRole);
                    combo->setItemData(i, t, kI18nLastRole);
                });
        }
    }
    if (auto* tabs = qobject_cast<QTabWidget*>(widget)) {
        QTabBar* bar = tabs->findChild<QTabBar*>();
        for (int i = 0; i < tabs->count(); ++i) {
            const QVariant source = bar ? bar->tabData(i).toMap().value(QStringLiteral("i18nSource")) : QVariant();
            const QVariant target = bar ? bar->tabData(i).toMap().value(QStringLiteral("i18nLast")) : QVariant();
            updateItem(tabs->tabText(i), source, target,
                [tabs, i](const QString& v) { tabs->setTabText(i, v); },
                [bar, i](const QString& s, const QString& t) {
                    if (!bar) return;
                    QVariantMap data = bar->tabData(i).toMap();
                    data.insert(QStringLiteral("i18nSource"), s);
                    data.insert(QStringLiteral("i18nLast"), t);
                    bar->setTabData(i, data);
                });
        }
    }
    if (auto* tabBar = qobject_cast<QTabBar*>(widget)) {
        for (int i = 0; i < tabBar->count(); ++i) {
            const QVariantMap data = tabBar->tabData(i).toMap();
            updateItem(tabBar->tabText(i), data.value(QStringLiteral("i18nSource")), data.value(QStringLiteral("i18nLast")),
                [tabBar, i](const QString& v) { tabBar->setTabText(i, v); },
                [tabBar, i](const QString& s, const QString& t) {
                    QVariantMap updated = tabBar->tabData(i).toMap();
                    updated.insert(QStringLiteral("i18nSource"), s);
                    updated.insert(QStringLiteral("i18nLast"), t);
                    tabBar->setTabData(i, updated);
                });
        }
    }
    if (auto* list = qobject_cast<QListWidget*>(widget)) {
        // A translated item must not look like an edit: Equation Lab starts a re-evaluation on
        // itemChanged, which would rebuild the table in English and paint it back, for ever.
        const QSignalBlocker blocker(list);
        for (int i = 0; i < list->count(); ++i) {
            auto* item = list->item(i);
            if (item->data(kI18nSkipRole).toBool()) continue;
            updateItem(item->text(), item->data(kI18nSourceRole), item->data(kI18nLastRole),
                [item](const QString& v) { item->setText(v); },
                [item](const QString& s, const QString& t) { item->setData(kI18nSourceRole, s); item->setData(kI18nLastRole, t); });
            updateItem(item->toolTip(), item->data(kI18nTipSourceRole), item->data(kI18nTipLastRole),
                [item](const QString& v) { item->setToolTip(v); },
                [item](const QString& s, const QString& t) { item->setData(kI18nTipSourceRole, s); item->setData(kI18nTipLastRole, t); });
        }
    }
    if (auto* table = qobject_cast<QTableWidget*>(widget)) {
        const QSignalBlocker blocker(table);
        const auto updateTableItem = [&updateItem](QTableWidgetItem* item) {
            if (!item || item->data(kI18nSkipRole).toBool()) return;
            updateItem(item->text(), item->data(kI18nSourceRole), item->data(kI18nLastRole),
                [item](const QString& v) { item->setText(v); },
                [item](const QString& s, const QString& t) { item->setData(kI18nSourceRole, s); item->setData(kI18nLastRole, t); });
        };
        for (int row = 0; row < table->rowCount(); ++row)
            for (int col = 0; col < table->columnCount(); ++col) updateTableItem(table->item(row, col));
        for (int col = 0; col < table->columnCount(); ++col) updateTableItem(table->horizontalHeaderItem(col));
        for (int row = 0; row < table->rowCount(); ++row) updateTableItem(table->verticalHeaderItem(row));
    }
    if (auto* tree = qobject_cast<QTreeWidget*>(widget)) {
        const QSignalBlocker blocker(tree);
        const int columns = tree->columnCount();
        const auto updateTreeItem = [&updateItem, columns](QTreeWidgetItem* item) {
            if (!item) return;
            for (int col = 0; col < columns; ++col) {
                if (item->data(col, kI18nSkipRole).toBool()) continue;
                const QVariant source = item->data(col, kI18nSourceRole);
                const QVariant target = item->data(col, kI18nLastRole);
                updateItem(item->text(col), source, target,
                    [item, col](const QString& v) { item->setText(col, v); },
                    [item, col](const QString& s, const QString& t) {
                        item->setData(col, kI18nSourceRole, s);
                        item->setData(col, kI18nLastRole, t);
                    });
            }
        };
        updateTreeItem(tree->headerItem());
        std::function<void(QTreeWidgetItem*)> translateItem = [&](QTreeWidgetItem* item) {
            if (!item) return;
            updateTreeItem(item);
            for (int i = 0; i < item->childCount(); ++i) translateItem(item->child(i));
        };
        for (int i = 0; i < tree->topLevelItemCount(); ++i) translateItem(tree->topLevelItem(i));
    }

    if (auto* menu = qobject_cast<QMenu*>(widget)) {
        update(menu, "menuTitle", menu->title(), [menu](const QString& v) { menu->setTitle(v); });
        for (QAction* action : menu->actions()) translateAction(action);
    }
    for (QAction* action : widget->actions()) translateAction(action);
}

void LanguageManager::apply(QWidget* root) {
    if (!root) return;
    applyLayoutDirection();
    root->setLayoutDirection(isArabic() ? Qt::RightToLeft : Qt::LeftToRight);
    m_applying = true;
    translateWidget(root);
    const auto widgets = root->findChildren<QWidget*>();
    for (QWidget* widget : widgets) {
        translateWidget(widget);
        widget->update(); // custom-painted diagrams and charts also redraw in the selected language
    }
    m_applying = false;
    root->updateGeometry();
    if (QLayout* layout = root->layout()) layout->activate();
    root->update();
}

bool LanguageManager::eventFilter(QObject* watched, QEvent* event) {
    if (m_applying || !event) return false;
    switch (event->type()) {
    case QEvent::Show:
    case QEvent::Polish:
    case QEvent::Paint:
    case QEvent::LanguageChange:
        if (auto* widget = qobject_cast<QWidget*>(watched)) {
            m_applying = true;
            translateWidget(widget);
            m_applying = false;
        }
        break;
    default:
        break;
    }
    return false;
}

} // namespace phy104
