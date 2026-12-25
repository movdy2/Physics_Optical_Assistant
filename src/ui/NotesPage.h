#pragma once
#include "BasePage.h"
#include "Models.h"

#include <vector>

class QToolButton;
class QWidget;

namespace phy104 {

class MarkdownWorkspace;
class Panel;
class ScientificKeyboard;

/// Full-screen Markdown notes workspace with a live editor/preview split and a docked scientific keyboard.
/// Data-table export is kept on its own Export screen; the header button here exports only the
/// session notes themselves, as a Markdown (.md) file.
class NotesPage : public BasePage {
    Q_OBJECT
public:
    NotesPage(AppContext* context, std::vector<ScientificPage> keyboardPages,
              std::vector<Chapter> chapters = {}, std::vector<Formula> formulas = {},
              QWidget* parent = nullptr);

    /// Write any not-yet-saved editor text to the session now (the workspace's debounce may
    /// still be pending). Used before the session is backed up or replaced by a new one.
    void flushNotes();

private:
    void toggleKeyboard(bool on);
    void exportNotesMarkdown();
    void applyNoteTitleToPanel(const QString& customTitle);
    void refreshSaveStatus();

    MarkdownWorkspace* m_notes = nullptr;
    Panel* m_notesPanel = nullptr;
    QToolButton* m_keyboardToggle = nullptr;
    QToolButton* m_exportMd = nullptr;
    QWidget* m_keyboardSlot = nullptr;
    ScientificKeyboard* m_keyboard = nullptr;
};

} // namespace phy104
