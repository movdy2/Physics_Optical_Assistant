#pragma once

#include <QString>

class QWidget;

/// Screen-reader and keyboard hygiene for the controls the pages build in code.
///
/// Most of the interface is assembled in C++ rather than in a .ui file, so nothing fills in the two
/// things a screen reader needs: a name (`QAccessible::Name`, which Qt only synthesises from a
/// button's text) and a focus policy that Tab can reach. This namespace walks a page once and repairs
/// both, using the words the interface already shows the student rather than inventing new ones.
///
/// `nameControls` is idempotent: a control that already carries an accessible name keeps it, so a page
/// that names its controls explicitly (a field whose visible label is a unit suffix, say) is never
/// overwritten.
namespace Accessibility {

/// True for the widgets a student can operate: buttons, drop-downs, text fields, spin boxes and
/// sliders. A widget inside another one of those (a spin box's own line edit, a combo box's line
/// edit) is not counted twice: it is not a separate tab stop and it has no name of its own.
bool isInteractiveControl(const QWidget* widget);

/// The name `nameControls` would give `control`, without changing anything. Empty when the control
/// offers nothing to read: no accessible name, text, placeholder, caption label, tooltip or name.
QString suggestedName(const QWidget* control);

/// Names every interactive control under `root`. Cheap enough to run on every page switch; it only
/// writes when something is missing. Focus policy is left alone: see the note in the implementation.
void nameControls(QWidget* root);

} // namespace Accessibility
