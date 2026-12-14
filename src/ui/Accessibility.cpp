#include "ui/Accessibility.h"

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QLineEdit>
#include <QWidget>

namespace {

QString readable(QString text) {
    text.remove(QLatin1Char('&'));   // the mnemonic marker is not spoken
    return text.simplified();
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
        const QString text = readable(label->text());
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
        const QLayoutItem* item = layout->itemAt(i);
        if (!item) continue;
        if (item->widget() == control) { index = i; break; }
        if (item->layout() && item->layout()->indexOf(const_cast<QWidget*>(control)) >= 0) { index = i; break; }
    }
    for (int i = index - 1; i >= 0; --i) {
        const QLayoutItem* item = layout->itemAt(i);
        const auto* label = item ? qobject_cast<const QLabel*>(item->widget()) : nullptr;
        if (!label) continue;
        const QString text = readable(label->text());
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
    // chose itself, the button's own text, the greyed hint of an empty field, the item a drop-down
    // shows, the caption attached with setBuddy, the caption beside it, and only then the tooltip,
    // which is invisible until the pointer rests on the control.
    const QString explicitName = readable(control->accessibleName());
    if (!explicitName.isEmpty()) return explicitName;
    if (const auto* button = qobject_cast<const QAbstractButton*>(control)) {
        const QString text = readable(button->text());
        if (!text.isEmpty()) return text;
    }
    if (const auto* edit = qobject_cast<const QLineEdit*>(control)) {
        const QString hint = readable(edit->placeholderText());
        if (!hint.isEmpty()) return hint;
    }
    if (const auto* combo = qobject_cast<const QComboBox*>(control)) {
        const QString current = readable(combo->currentText());
        if (!current.isEmpty()) return current;
    }
    if (const auto* spin = qobject_cast<const QAbstractSpinBox*>(control)) {
        if (const auto* edit = spin->findChild<QLineEdit*>()) {
            const QString hint = readable(edit->placeholderText());
            if (!hint.isEmpty()) return hint;
        }
    }
    const QString buddy = buddyCaption(control);
    if (!buddy.isEmpty()) return buddy;
    const QString neighbour = neighbourCaption(control);
    if (!neighbour.isEmpty()) return neighbour;
    const QString tip = readable(control->toolTip());
    if (!tip.isEmpty()) return tip;
    return readable(control->objectName());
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
