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


/// The words as a sighted reader sees them: the mnemonic marker is not spoken, and runs of
/// whitespace collapse to one space.
QString readable(QString text) {
    text.remove(QLatin1Char('&'));
    return text.simplified();
}

/// The caption of a control, as a string the language walk can look up.
///
/// When LanguageManager has translated a field it records the key it translated *from*, and that
/// key is the thing to return: it is already the exact catalog string. Running `readable()` over it
/// instead does two things that break the lookup - `simplified()` collapses the double space in
/// "INSERT / ENTER  ↵" to one, and removing the mnemonic marker turns "Measurement data && fit"
/// into "Measurement data fit". Both are real keys in the catalog; neither survives being cleaned.
/// So `readable()` is only the fallback, for a caption no translation has touched yet.
QString captionKey(const QObject* owner, const char* field, const QString& displayText) {
    const QString recorded = sourceText(owner, field);
    return recorded.isEmpty() ? readable(displayText) : recorded;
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

        const QString text = captionKey(label, "text", label->text());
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

        const QString text = captionKey(label, "text", label->text());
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
    // A control that names itself already carries a name someone chose: take it as it stands rather
    // than running `readable()` over it, which collapses the whitespace that distinguishes an exact
    // catalog key ("INSERT / ENTER  ↵") from a string no source writes.
    const QString explicitName = control->accessibleName();
    if (!explicitName.isEmpty()) return explicitName;
    if (const auto* button = qobject_cast<const QAbstractButton*>(control)) {
        const QString hint = captionKey(button, "text", button->text());
        if (!hint.isEmpty()) return hint;
    }
    if (const auto* spin = qobject_cast<const QAbstractSpinBox*>(control)) {
        if (const auto* edit = spin->findChild<QLineEdit*>()) {
            // A spin box's placeholder lives on the line edit it paints through, not on the box.
            const QString hint = readable(edit->placeholderText());
            if (!hint.isEmpty()) return hint;
        }
    }
    const QString buddy = buddyCaption(control);
    if (!buddy.isEmpty()) return buddy;
    const QString neighbour = neighbourCaption(control);
    if (!neighbour.isEmpty()) return neighbour;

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
        // NoFocus is an intentional input helper: virtual/scientific/calculator keypads and unit-field
        // steppers keep the caret in the field they type into. The Notes toolbar sets StrongFocus
        // explicitly so its named formatting and snippet actions are keyboard-reachable; forcing focus
        // onto every opt-out here would still break the input helpers.
    }
}
