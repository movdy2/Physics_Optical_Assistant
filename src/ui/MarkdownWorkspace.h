#pragma once
#include "Models.h"

#include <QList>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QWidget>
#include <vector>

class QHBoxLayout;
class QLabel;
class QLineEdit;
class QMenu;
class QResizeEvent;
class QSplitter;
class QTextBrowser;
class QTimer;

namespace Ui { class MarkdownWorkspace; }

namespace phy104 {

class MarkdownHighlighter;
class ModeTabs;

/// Plain-text editor for Markdown notes: list continuation on Enter, Tab inserts spaces,
/// and `insertSnippet()` for the toolbar.
class MarkdownEditor : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit MarkdownEditor(QWidget* parent = nullptr);
    /// Inserts `text` at the cursor. "%1" is replaced by the selected text (or removed), and the cursor is
    /// placed where "%1" was - so "$%1$" wraps the selection in dollar signs, or leaves the cursor between them.
    void insertSnippet(const QString& text);
    /// True when the caret has no selection and sits inside an inline `$…$` math span on the current line.
    bool isCursorInsideInlineMath() const;
    /// Puts `level` (1..4) hashes at the start of the current line (0 = remove, same level again = toggle off).
    void setHeadingLevel(int level);
    void toggleBullet();
protected:
    void keyPressEvent(QKeyEvent* event) override;
};

/// Study workspace (Notes & Formula Jotter): Markdown editor + live preview + physics snippet toolbar.
///  * modes: Edit | Split | Preview
///  * Theme-aware syntax highlighting uses the active palette's primary, amber, success, error and aqua text roles.
///  * autosave: `contentChanged()` is emitted ~0.7 s after the last keystroke (and on quit), the page stores it in the session
class MarkdownWorkspace : public QWidget {
    Q_OBJECT
public:
    enum Mode { Edit = 0, Split = 1, Preview = 2 };

    explicit MarkdownWorkspace(QWidget* parent = nullptr);

    /// Shared first-run notes shown in both the standalone Notes page and the Study Hub tab.
    static QString starterNotes();

    /// Loads text without triggering an autosave.
    void setMarkdown(const QString& markdown);
    QString markdown() const;

    /// Editable note title shown in the workspace header. Loading via `setNoteTitle` does not mark unsaved.
    void setNoteTitle(const QString& title);
    QString noteTitle() const;
    QLineEdit* titleEdit() const { return m_titleEdit; }

    /// Adds chapter submenus for all shipped course formulas to the toolbar's Formulas menu.
    void setCourseFormulas(const std::vector<Chapter>& chapters, const std::vector<Formula>& formulas);

    /// Places an extra page-level action (e.g. the Notes scientific keyboard toggle) in the header bar.
    void addHeaderControl(QWidget* control);

    void setMode(Mode mode);
    Mode mode() const { return m_mode; }
    /// Emits contentChanged / titleChanged immediately if there are edits that were not reported yet.
    void flush();
    bool hasUnsavedChanges() const { return m_pending || m_titlePending; }
    void setSavedText(const QString& text);
    void setSavedState(const QString& sourceText, bool unsaved = false);

    /// Normalized vertical scroll position [0, 1] preserved across Edit / Split / Preview and keyboard transitions.
    double scrollRatio() const { return m_scrollRatio; }
    void restoreScrollRatio();

    MarkdownEditor* editor() const { return m_editor; }
    QTextBrowser* preview() const { return m_preview; }

    /// Counts real words (tokens containing letters or digits, excluding bare Markdown punctuation markers).
    static int countWords(const QString& markdown);

    /// "### Given:" / "### Formula:" / "### Substitution & Solution:" layout for a worked problem.
    static QString problemTemplate();
    /// $x$, $$x$$ and \(x\) become inline code so the preview can show them as formulas.
    static QString toPreviewMarkdown(const QString& markdown);
    /// Inserts a named formula at the cursor: a heading plus bulleted `$...$` line on an empty
    /// block, an inline `$...$` snippet otherwise; `forceSnippet` always uses the snippet form.
    void insertFormula(const QString& name, const QString& expression, bool forceSnippet = false);

signals:
    void contentChanged(const QString& markdown);
    void titleChanged(const QString& title);
    void unsavedStateChanged(bool unsaved);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void buildToolbar(Ui::MarkdownWorkspace& form);
    void updateResponsiveSplitter();
    void insertTemplate();
    void snippet(const QString& text);
    void captureScrollRatio(Mode sourceMode);
    void renderPreview();
    void updateStats();
    void restylePreview();
    QString withFormulaImages(const QString& markdown, QList<QPair<QString, QPixmap>>& resources) const;
    void applyTheme();

    Mode m_mode = Split;
    QLineEdit* m_titleEdit = nullptr;
    QHBoxLayout* m_headerExtraLayout = nullptr;
    QMenu* m_formulaMenu = nullptr;
    QList<QMenu*> m_chapterMenus;
    MarkdownEditor* m_editor = nullptr;
    QTextBrowser* m_preview = nullptr;
    QSplitter* m_splitter = nullptr;
    MarkdownHighlighter* m_highlighter;
    ModeTabs* m_modeTabs;
    QLabel *m_stats, *m_saved;
    QTimer *m_saveTimer, *m_previewTimer, *m_statsTimer;
    bool m_loading = false;
    bool m_pending = false;
    bool m_titlePending = false;
    bool m_syncingScroll = false;
    bool m_restoringScroll = false;
    double m_scrollRatio = 0.0;
    double m_editorScrollRatio = -1.0;    // per-pane scroll progress across mode switches; < 0 until that pane is scrolled
    double m_previewScrollRatio = -1.0;
    int m_scrollGeneration = 0;   // bumped on user scrolls so deferred restores cannot clobber them
    int m_lastEditorMaximum = -1;    // bar maximums at the last tracked scroll; a change together with a value clamped
    int m_lastPreviewMaximum = -1;   // to an extreme during a restore marks layout churn, not a user scroll
};

} // namespace phy104
