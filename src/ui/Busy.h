#pragma once

#include <QString>
#include <QtGlobal>

class QWidget;

/// A wait state for the work a page does on the GUI thread: writing an export, printing a report,
/// backing up the user database.
///
/// Nothing showed any of that before. The click returned later with a message, and until then the
/// window looked idle, so the natural reaction was to click again. A scope puts a wait cursor on the
/// application, disables the control that started the work (so the second click cannot start it a
/// second time) and asks Qt to repaint once, which is what makes the cursor appear before the work
/// blocks the event loop. Destroying the scope restores all three, including on the early returns
/// that make up most of the error paths in an export.
class Busy {
public:
    /// `action` may be null when there is no single control to disable; the cursor is still shown.
    explicit Busy(QWidget* action = nullptr);
    ~Busy();
    Busy(const Busy&) = delete;
    Busy& operator=(const Busy&) = delete;

    /// How many wait states are open right now. 0 means the interface is idle.
    static int depth();
    /// How many wait states have been opened since the process started. Tests use it to prove that an
    /// action announces itself instead of running silently.
    static quint64 scopes();

private:
    QWidget* m_action = nullptr;
    bool m_actionWasEnabled = true;
};
