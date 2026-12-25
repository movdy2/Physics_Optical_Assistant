#include "NotesPage.h"
#include "AppContext.h"
#include "Components.h"
#include "ExportService.h"
#include "data/Preferences.h"
#include "LanguageManager.h"
#include "MarkdownWorkspace.h"
#include "ScientificKeyboard.h"
#include "ThemeManager.h"
#include "ui_NotesPage.h"

#include <QDir>
#include <QFileDialog>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QStandardPaths>
#include <QSizePolicy>
#include <QToolButton>
#include <algorithm>
#include <utility>

namespace phy104 {

NotesPage::NotesPage(AppContext* ctx, std::vector<ScientificPage> keyboardPages,
                     std::vector<Chapter> chapters, std::vector<Formula> formulas, QWidget* parent)
    : BasePage("Notes", "MARKDOWN STUDY WORKSPACE / Write, edit and preview your lab notes", ctx, parent) {
    if (exportButton()) exportButton()->hide();
    m_notesPanel = new Panel("Session notes", LanguageManager::instance().text(QStringLiteral("Autosave on")));
    auto* notesContent = new QWidget;
    Ui::NotesPage form;
    form.setupUi(notesContent);
    m_keyboardToggle = form.notesKeyboard;
    m_keyboardSlot = form.keyboardSlot;

    m_notes = new MarkdownWorkspace;
    m_notes->setMinimumHeight(ThemeManager::scaled(160));
    m_notes->setCourseFormulas(chapters, formulas);
    m_keyboardToggle->setMinimumHeight(ThemeManager::scaled(30));
    m_keyboardToggle->setCursor(Qt::PointingHandCursor);
    m_notes->addHeaderControl(m_keyboardToggle);
    m_exportMd = new QToolButton(this);
    m_exportMd->setObjectName(QStringLiteral("notesExportMd"));
    m_exportMd->setText(LanguageManager::instance().text(QStringLiteral("Export .md")));
    m_exportMd->setMinimumHeight(ThemeManager::scaled(30));
    m_exportMd->setCursor(Qt::PointingHandCursor);
    m_notes->addHeaderControl(m_exportMd);
    m_keyboard = new ScientificKeyboard(std::move(keyboardPages), this);
    m_keyboard->setTarget(m_notes->editor());
    m_keyboard->setMinimumSize(0, ThemeManager::scaled(205));
    m_keyboard->setMaximumHeight(std::clamp(ThemeManager::scaled(255), 210, 295));
    m_keyboard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_keyboard->hide();
    m_keyboardSlot->hide();
    form.keyboardSlotLayout->addWidget(m_keyboard);

    const QString saved = QString::fromStdString(ctx->log.notes());
    const bool showingStarter = saved.isEmpty();
    const QString initialNotes = showingStarter ? MarkdownWorkspace::starterNotes() : saved;
    m_notes->setMarkdown(initialNotes);
    if (showingStarter) {
        m_notes->editor()->setProperty("i18nBuiltinSource", initialNotes);
        m_notes->editor()->setProperty("i18nBuiltinLastText", initialNotes);
        m_notes->editor()->setProperty("i18nBuiltinContent", true);
    }
    const QString savedTitle = preferences().value(QStringLiteral("notes/title")).toString().trimmed();
    m_notes->setNoteTitle(savedTitle);
    applyNoteTitleToPanel(savedTitle);
    form.editorSlotLayout->addWidget(m_notes, 1);


    m_notesPanel->body()->setContentsMargins(
        ThemeManager::space(UiSpace::Section), 0,
        ThemeManager::space(UiSpace::Section), ThemeManager::space(UiSpace::Comfortable));
    m_notesPanel->body()->addWidget(notesContent, 1);
    content()->addWidget(m_notesPanel, 1);
    refreshSaveStatus();

    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        m_notes->setMinimumHeight(ThemeManager::scaled(160));
        m_keyboardToggle->setMinimumHeight(ThemeManager::scaled(30));
        m_keyboard->setMinimumSize(0, ThemeManager::scaled(205));
        m_keyboard->setMaximumHeight(std::clamp(ThemeManager::scaled(255), 210, 295));
    });
    connect(m_exportMd, &QToolButton::clicked, this, &NotesPage::exportNotesMarkdown);

    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, [this] {
        const QString key = m_keyboardToggle->isChecked()
            ? QStringLiteral("⌨ Keyboard · open") : QStringLiteral("⌨ Keyboard");
        m_keyboardToggle->setText(LanguageManager::instance().text(key));
        if (m_exportMd) m_exportMd->setText(LanguageManager::instance().text(QStringLiteral("Export .md")));
        applyNoteTitleToPanel(m_notes->noteTitle());
        refreshSaveStatus();
    });

    connect(m_keyboardToggle, &QToolButton::toggled, this, &NotesPage::toggleKeyboard);
    connect(m_keyboard, &ScientificKeyboard::closeRequested, this, [this] {
        m_keyboardToggle->setChecked(false);
        m_notes->editor()->setFocus(Qt::OtherFocusReason);
    });

    // autosave: the workspace reports its content ~0.7 s after the last keystroke; the context stores it in the
    // session log (and into every snapshot's notesContent) and commits to SQLite
    connect(m_notes, &MarkdownWorkspace::unsavedStateChanged, this, [this] { refreshSaveStatus(); });
    connect(m_notes, &MarkdownWorkspace::titleChanged, this, [this](const QString& title) {
        preferences().setValue(QStringLiteral("notes/title"), title);
        applyNoteTitleToPanel(title);
        if (m_ctx) m_ctx->saveSession();
        refreshSaveStatus();
    });
    connect(m_notes, &MarkdownWorkspace::contentChanged, ctx, &AppContext::setNotes);
    connect(ctx, &AppContext::notesAppended, this, [this] {
        m_notes->setMarkdown(QString::fromStdString(m_ctx->log.notes()));
        refreshSaveStatus();
    });
    connect(ctx, &AppContext::notesSaved, this, [this] {
        const QString latest = QString::fromStdString(m_ctx->log.notes());
        if (m_notes->markdown() != latest) m_notes->setMarkdown(latest);   // keep the Study Hub editor in sync
        refreshSaveStatus();
    });
}

void NotesPage::exportNotesMarkdown() {
    flushNotes();   // the debounced autosave may still hold the last keystrokes
    const QString markdown = m_notes ? m_notes->markdown() : QString();
    if (markdown.trimmed().isEmpty()) {
        if (m_ctx) emit m_ctx->message(QStringLiteral("Nothing to export yet"));
        return;
    }
    const QString suggested = ExportService::fileStem(m_notes->noteTitle(), QStringLiteral("session-notes"))
        + QStringLiteral(".md");
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
        + QStringLiteral("/PHY104");
    const QString path = QFileDialog::getSaveFileName(
        this, LanguageManager::instance().text(QStringLiteral("Export notes (.md)")),
        QDir(directory).filePath(suggested), QStringLiteral("Markdown (*.md)"));
    if (path.isEmpty()) return;

    QString error;
    if (!ExportService::writeMarkdownFile(path, markdown, &error)) {
        if (m_ctx) emit m_ctx->userMessage(error);   // the path stays verbatim
        return;
    }
    if (m_ctx) {
        m_ctx->recordExport(ExportService::makeRecord(path, QStringLiteral("Markdown (.md)"),
                                                      "session_notes", 0, 0));
    }
}

void NotesPage::flushNotes() {
    if (m_notes) m_notes->flush();
}

void NotesPage::applyNoteTitleToPanel(const QString& customTitle) {
    if (!m_notesPanel) return;
    QLabel* panelTitle = m_notesPanel->findChild<QLabel*>(QStringLiteral("panelTitle"));
    const QString trimmed = customTitle.trimmed();
    if (trimmed.isEmpty()) {
        if (panelTitle) {
            panelTitle->setProperty("i18nSkip", false);
            LanguageManager::instance().setTranslatedText(panelTitle, QStringLiteral("Session notes"));
        } else {
            m_notesPanel->setTitle(LanguageManager::instance().text(QStringLiteral("Session notes")));
        }
    } else {
        if (panelTitle) LanguageManager::setUserContent(panelTitle);
        m_notesPanel->setTitle(trimmed);
    }
}

void NotesPage::refreshSaveStatus() {
    if (!m_notes || !m_notesPanel || !m_ctx) return;
    const bool unsaved = m_notes->hasUnsavedChanges();
    QString statusSource;
    if (unsaved) {
        statusSource = QStringLiteral("Unsaved changes");
    } else if (m_ctx->lastSavedTime() == QStringLiteral("--:--")) {
        statusSource = QStringLiteral("Autosave on");
    } else {
        statusSource = QStringLiteral("Saved %1").arg(m_ctx->lastSavedTime());
    }
    m_notes->setSavedState(statusSource, unsaved);
    m_notesPanel->setMeta(LanguageManager::instance().text(statusSource));
}

void NotesPage::toggleKeyboard(bool on) {
    if (m_keyboard->parentWidget()) m_keyboard->parentWidget()->setVisible(on);
    m_keyboard->setVisible(on);
    m_keyboardToggle->setText(LanguageManager::instance().text(
        on ? QStringLiteral("⌨ Keyboard · open") : QStringLiteral("⌨ Keyboard")));
    if (!on) {
        if (layout()) layout()->activate();
        m_notes->restoreScrollRatio();
        m_notes->editor()->ensureCursorVisible();
        m_notes->editor()->setFocus(Qt::OtherFocusReason);
        return;
    }
    if (m_notes->mode() == MarkdownWorkspace::Preview) m_notes->setMode(MarkdownWorkspace::Split);
    // The keyboard is docked in its own layout row, so opening it reduces editor height instead of covering content.
    // Put the caret inside a formula ($…$) unless it is already inside an inline math span.
    if (!m_notes->editor()->isCursorInsideInlineMath()) {
        m_notes->editor()->insertSnippet(QStringLiteral("$%1$"));
    }
    m_keyboard->setTarget(m_notes->editor());
    if (layout()) layout()->activate();
    m_notes->restoreScrollRatio();
    m_notes->editor()->ensureCursorVisible();
    m_keyboard->setFocus(Qt::OtherFocusReason);
}

} // namespace phy104
