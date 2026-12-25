#pragma once
#include "Models.h"

#include <QFrame>
#include <QPointer>
#include <QTextCursor>
#include <vector>

class QHBoxLayout;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QWidget;

namespace phy104 {

class ModeTabs;

/// On-screen scientific keyboard docked under the Equation Lab source editor and the
/// Notes workspace. Keys are grouped into category pages (Greek symbols / Math
/// operators / Functions / Variables) loaded from the content database; pressing a
/// key adds its LaTeX token to a pending buffer shown on the LCD strip, and
/// INSERT / ENTER commits the buffer into the target editor at the saved caret
/// (replacing the selection, with the caret landing inside the first {} or ()).
/// SHIFT latches capital Greek legends, the arrow keys move the source caret, and
/// Esc closes the keyboard without inserting. Key buttons never take focus, so the
/// source editor keeps its caret while the keyboard is open.
///
/// Organization: the Designer form (.ui) owns the static chrome (header, LCD strip,
/// tab host, page stack, control host, insert button); this class builds the
/// category pages and the shared control row in code, owns the pending-buffer
/// state machine, and tracks the target editor's caret.
class ScientificKeyboard : public QFrame {
    Q_OBJECT
public:
    explicit ScientificKeyboard(std::vector<ScientificPage> pages, QWidget* parent = nullptr);

    void setTarget(QPlainTextEdit* target);
    QString pending() const { return m_pending; }
    bool shiftLatched() const { return m_shift; }
    int currentCategory() const;
    /// Index inside `latex` where the caret goes after inserting: inside the first {} or (),
    /// before \right|, else the end.
    static qsizetype caretOffset(const QString& latex);

signals:
    void inserted(const QString& latex);
    void closeRequested();

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    // Construction: the Designer chrome is filled with generated pages and controls.
    QWidget* buildKeyPage(const ScientificPage& page);
    QPushButton* makeKeyButton(const ScientificKey& key, bool roomy, bool latexIcons);
    void buildControls(QHBoxLayout* layout);
    QPushButton* makeControlButton(QHBoxLayout* layout, const QString& label, const QString& command,
                                   const QString& tip, int width);

    // Pending token buffer shown on the LCD strip.
    void pressKey(QPushButton* button);
    void appendToken(const QString& latex);
    bool dropLastToken();
    void clearPending();
    void refreshDisplay();

    // Target editor caret: remembered while the keyboard has focus, restored on insert.
    void rememberSourceCursor();
    QTextCursor sourceCursor() const;
    void insertPending();
    void updateCaption();

    // Shared control row and the SHIFT latch.
    void handleControl(const QString& control, QPushButton* button = nullptr);
    void applyShift();
    void refreshLatexIcons();

    std::vector<ScientificPage> m_pages;
    QPointer<QPlainTextEdit> m_target;
    ModeTabs* m_tabs;
    QStackedWidget* m_stack;
    QLabel *m_display, *m_caption;
    QPushButton* m_insert = nullptr;
    QPushButton* m_shiftButton = nullptr;
    QString m_pending;
    qsizetype m_caret = -1;
    QList<qsizetype> m_tokenLengths;
    QTextCursor m_savedCursor;
    bool m_hasSavedCursor = false;
    bool m_shift = false;
};

} // namespace phy104
