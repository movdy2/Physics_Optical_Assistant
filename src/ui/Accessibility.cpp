#include "ui/Accessibility.h"

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QByteArray>
#include <QComboBox>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QLineEdit>
#include <QVariant>
#include <QWidget>

namespace {

/// The catalog key behind a translated field. `LanguageManager` records what it translated *from* in
/// `i18nSource_<field>`, so a name derived from a button's caption can be the English key rather than
/// the Arabic sentence now displayed. The distinction matters twice: the walk translates a name by
/// lookup, and a name copied from translated text is a key no source writes.
QString sourceText(const QObject* owner, const char* field) {
    if (!owner) return QString();
    const QByteArray property = QByteArrayLiteral("i18nSource_") + field;
    const QVariant value = owner->property(property.constData());
    return value.isValid() ? value.toString() : QString();
}


/// True when `widget` sits inside another control: a spin box's line edit, a combo box's editable
/// field. Those are painted by their parent, take the parent's name and are not their own tab stop.
bool nestedInsideControl(const QWidget* widget) {
    for (const QWidget* parent = widget->parentWidget(); parent; parent = parent->parentWidget()) {
        if (qobject_cast<const QAbstractSpinBox*>(parent) || qobject_cast<const QComboBox*>(parent))
            return true;
        if (parent->isWindow()) break;
    }
    return false;
}

/// The caption a designer attached with `QLabel::setBuddy`, which is how a page labels a control it
/// built itself.
QString buddyCaption(const QWidget* control) {
    const QWidget* scope = control->window();
    if (!scope) scope = control->parentWidget();
    if (!scope) return QString();
    const QList<QLabel*> labels = scope->findChildren<QLabel*>();
    for (const QLabel* label : labels) {
        if (label->buddy() != control) continue;
        if (label->property("i18nSkip").toBool()) continue;   // student-authored text, never a name
        const QString key = sourceText(label, "text");
        if (!key.isEmpty()) return key;
        const QString text = label->text();
        if (!text.isEmpty()) return text;
    }
    return QString();
}

/// The caption a form put immediately before the control in the same row. Most of these pages are
/// assembled with `addRow(caption, field)`, where the caption is a plain `QLabel` whose buddy was
/// never set — the label is right there, but the association exists only in the layout.
QString neighbourCaption(const QWidget* control) {
    const QWidget* parent = control->parentWidget();
    if (!parent) return QString();
    const QLayout* layout = parent->layout();
    if (!layout) return QString();
    int index = -1;
    for (int i = 0; i < layout->count(); ++i) {
        QLayoutItem* item = layout->itemAt(i);
        if (!item) continue;
        if (item->widget() == control) { index = i; break; }
        if (item->layout() && item->layout()->indexOf(const_cast<QWidget*>(control)) >= 0) { index = i; break; }
    }
    for (int i = index - 1; i >= 0; --i) {
        QLayoutItem* item = layout->itemAt(i);
        const auto* label = item ? qobject_cast<const QLabel*>(item->widget()) : nullptr;
        if (!label) continue;
        if (label->property("i18nSkip").toBool()) continue;
        const QString key = sourceText(label, "text");
        if (!key.isEmpty()) return key;
        const QString text = label->text();
        if (!text.isEmpty()) return text;
    }
    return QString();
}

} // namespace

bool Accessibility::isInteractiveControl(const QWidget* widget) {
    if (!widget) return false;
    if (nestedInsideControl(widget)) return false;
    return qobject_cast<const QAbstractButton*>(widget) || qobject_cast<const QComboBox*>(widget) ||
           qobject_cast<const QLineEdit*>(widget) || qobject_cast<const QAbstractSpinBox*>(widget) ||
           qobject_cast<const QAbstractSlider*>(widget);
}

QString Accessibility::suggestedName(const QWidget* control) {
    if (!control) return QString();
    // The words already on screen, in the order a sighted student would read them: a name the page
    // chose itself, the button's own text, the greyed hint of an empty field, the caption attached with
    // setBuddy, the caption beside it, and only then the tooltip, which is invisible until the pointer
    // rests on the control. Each step prefers the catalog key LanguageManager recorded over the
    // translated text now displayed, so the name is a string the walk can translate.
    //
    // Every string is copied verbatim, never tidied. A "tidied" copy is a different string from the one
    // the catalog holds - collapsing the double space in a key's caption, or unescaping the "&&" a .ui
    // file writes for a literal ampersand - and the walk then looks up a string no source contains and
    // reports it as untranslated. Two of them survived a whole review cycle that way.
    const QString explicitName = control->accessibleName();
    if (!explicitName.isEmpty()) return explicitName;
    // A key that types an identifier ("arcsin") is marked verbatim: its text is left alone by the
    // language walk, so copying it into the name would put an untranslatable string in front of a screen
    // reader *and* into the walk's lookup. Its tooltip is still translatable, so the tooltip is the name.
    const bool textIsIdentifier = control->property("i18nVerbatimText").toBool();
    if (const auto* button = qobject_cast<const QAbstractButton*>(control); button && !textIsIdentifier) {
        QString text = sourceText(button, "text");
        if (text.isEmpty()) text = button->text();
        if (!text.isEmpty()) return text;
    }
    if (const auto* edit = qobject_cast<const QLineEdit*>(control)) {
        QString hint = sourceText(edit, "placeholder");
        if (hint.isEmpty()) hint = edit->placeholderText();
        if (!hint.isEmpty()) return hint;
    }
    if (const auto* spin = qobject_cast<const QAbstractSpinBox*>(control)) {
        if (const auto* edit = spin->findChild<QLineEdit*>()) {
            QString hint = sourceText(edit, "placeholder");
            if (hint.isEmpty()) hint = edit->placeholderText();
            if (!hint.isEmpty()) return hint;
        }
    }
    const QString buddy = buddyCaption(control);
    if (!buddy.isEmpty()) return buddy;
    const QString neighbour = neighbourCaption(control);
    if (!neighbour.isEmpty()) return neighbour;
    QString tip = sourceText(control, "toolTip");
    if (tip.isEmpty()) tip = control->toolTip();
    if (!tip.isEmpty()) return tip;
    // No objectName fallback and no "current item" fallback. Both are identifiers rather than names
    // ("clearLogButton", "d_o (mm)"), and the language walk treats an accessible name as a catalog key:
    // an identifier no source writes is looked up, misses, and is reported as an untranslated label. A
    // control with none of the strings above is left unnamed and the audit counts it, which is the
    // honest outcome - the fix for that control belongs in the page that built it, not here.
    return QString();
}

void Accessibility::nameControls(QWidget* root) {
    if (!root) return;
    QList<QWidget*> pending{root};
    while (!pending.isEmpty()) {
        QWidget* widget = pending.takeLast();
        pending.append(widget->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly));
        if (!isInteractiveControl(widget)) continue;
        if (widget->accessibleName().trimmed().isEmpty()) {
            const QString name = suggestedName(widget);
            if (!name.isEmpty()) widget->setAccessibleName(name);
        }
        // Focus policy is deliberately not touched here. Every interactive Qt widget already defaults to
        // a Tab-reachable policy (StrongFocus, or WheelFocus on a combo box), so a control that reports
        // NoFocus was set that way on purpose: the virtual and scientific keyboards keep the caret in the
        // field they type into, and the notes toolbar leaves it in the editor. Overriding those would
        // break the flows they exist for.
    }
}
