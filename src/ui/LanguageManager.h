#pragma once

#include <QObject>
#include <QString>

#include <functional>

class QAction;
class QApplication;
class QComboBox;
class QLabel;
class QEvent;
class QListWidgetItem;
class QTableWidgetItem;
class QTreeWidgetItem;
class QWidget;

namespace phy104 {

enum class UiLanguage { English, Arabic };

/// How LanguageManager::text() resolved a source string.
enum class Lookup {
    Exact,       ///< the catalog holds the string itself
    CaseFolded,  ///< the catalog holds it with different letter case
    Pattern,     ///< the catalog key with %1, %2 … placeholders matched
    Fallback,    ///< the catalog has nothing: the word-level replacement ran
};

/// Small offline UI catalog and runtime language switch. Arabic uses a right-to-left layout;
/// equations, symbols and numeric input remain unchanged.
class LanguageManager final : public QObject {
    Q_OBJECT
public:
    static LanguageManager& instance();

    void install(QApplication& app);
    UiLanguage language() const { return m_language; }
    bool isArabic() const { return m_language == UiLanguage::Arabic; }
    void setLanguage(UiLanguage language);

    /// Translates an application-authored string. The generated catalog is consulted first; a
    /// string it does not hold falls back to a word-level replacement, which is why student-authored
    /// text must never be passed here. Mark the widget or item that shows it with setUserContent().
    QString text(const QString& source) const;

    /// `text()` for a widget's own accessible name, honouring the language walk's memory of it.
    ///
    /// A name the walk has already translated is answered as it stands, and a name that differs from
    /// what the walk last wrote is treated as a new key and looked up. A widget that composes a name
    /// itself - UnitField appends its error to its caption - must go through this rather than `text()`
    /// on the caption alone, or clearing the error would put the English caption back under Arabic
    /// and the next pass would look up "caption · reason" as though it were a key.
    QString accessibleText(const QObject* owner, const QString& name) const;

    /// Rewrites asin(...) and acos(...) as sin⁻¹(...) and cos⁻¹(...), the way the course writes the
    /// inverse functions. Apply it to display text only, never to a source string: the catalog is
    /// keyed on the source, so rewriting one there would silently drop its translation.
    static QString inverseNotation(QString text);

    void apply(QWidget* root);

    /// Marks a widget or item as showing student-authored text (variable names, expressions, file
    /// names, paths). The language walk leaves that text exactly as it is.
    static void setUserContent(QWidget* widget);
    static void setUserContent(QTableWidgetItem* item);
    static void setUserContent(QListWidgetItem* item);
    static void setUserContent(QComboBox* combo, int index);
    static void setUserContent(QTreeWidgetItem* item, int column);

    /// Marks a widget whose text is an identifier rather than a sentence: a function name on a key
    /// (asin, sinh), a unit (lines/cm, integer), a series id. The language walk leaves it as it is.
    static void setVerbatim(QWidget* widget);
    /// Marks the text of a widget as an identifier while its tooltip stays translatable: a toolbar
    /// key that types "arcsin" says so in its help.
    static void setVerbatimText(QWidget* widget);

    /// Shows an application-authored string in a label, translated now. The language walk keeps
    /// translating the label on a language change, from the source string remembered here.
    void setTranslatedText(QLabel* label, const QString& source);
    /// The same for one combo item, for a page that rebuilds its items while the app runs.
    void setTranslatedText(QComboBox* combo, int index, const QString& source);

    /// Diagnostics and tests: called with every catalog key text() used (Exact, CaseFolded, Pattern)
    /// and with the source string whenever the catalog had nothing and the fallback ran (Fallback).
    void setLookupObserver(std::function<void(Lookup, const QString&)> observer);

signals:
    /// Emitted by setLanguage(), before the new language is applied to the widgets.
    void languageChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    LanguageManager() = default;
    void applyLayoutDirection();
    QString translateCatalog(const QString& source, bool* resolved = nullptr) const;
    void translateWidget(QWidget* widget);
    void translateAction(QAction* action);
    void translateValue(QObject* owner, const char* field, const QString& value,
                        const std::function<void(const QString&)>& setter);

    QApplication* m_app = nullptr;
    UiLanguage m_language = UiLanguage::English;
    bool m_applying = false;
    std::function<void(Lookup, const QString&)> m_lookupObserver;
};

} // namespace phy104
