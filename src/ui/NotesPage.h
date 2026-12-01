#pragma once
#include "BasePage.h"
#include "Models.h"

#include <vector>

class QToolButton;

namespace phy104 {

class MarkdownWorkspace;
class Panel;
class ScientificKeyboard;

/// Full-screen Markdown notes workspace with a live editor/preview split and a floating scientific keyboard.
/// Data-table export is intentionally kept on its own Export screen; Notes has no export action.
class NotesPage : public BasePage {
    Q_OBJECT
public:
    NotesPage(AppContext* context, std::vector<ScientificPage> keyboardPages, QWidget* parent = nullptr);

private:
    void toggleKeyboard(bool on);

    MarkdownWorkspace* m_notes;
    Panel* m_notesPanel;
    QToolButton* m_keyboardToggle;
    ScientificKeyboard* m_keyboard;
};

} // namespace phy104
