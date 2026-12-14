#include "ui/Busy.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QGuiApplication>
#include <QWidget>

namespace {
int openScopes = 0;
quint64 openedScopes = 0;
} // namespace

Busy::Busy(QWidget* action) : m_action(action) {
    if (m_action) {
        m_actionWasEnabled = m_action->isEnabled();
        m_action->setEnabled(false);   // the second click must not start the work twice
    }
    ++openScopes;
    ++openedScopes;
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    // Paint the cursor and the disabled button now: the work below blocks the event loop, so nothing
    // after this line reaches the screen until it is finished.
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

Busy::~Busy() {
    QGuiApplication::restoreOverrideCursor();
    if (m_action) m_action->setEnabled(m_actionWasEnabled);
    --openScopes;
}

int Busy::depth() { return openScopes; }

quint64 Busy::scopes() { return openedScopes; }
