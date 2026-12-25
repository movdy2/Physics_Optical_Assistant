#include "StudyHubPage.h"

#include "AppContext.h"
#include "Components.h"
#include "DiagramsPage.h"
#include "Repositories.h"
#include "LanguageManager.h"
#include "LatexRenderer.h"
#include "ThemeManager.h"
#include "ui_StudyHubPage.h"

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSet>
#include <QSizePolicy>
#include <QShowEvent>
#include <QStringList>
#include <QStackedWidget>
#include <QSplitter>
#include <QSignalBlocker>
#include <QStyle>
#include <QTableWidget>
#include <QTimer>
#include <QVector>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <utility>

namespace phy104 {
namespace {

/// Build a compact local, extractive draft from the most informative sentences in a note.
QString extractNoteSummary(const QString& source) {
    const QStringList sentences = source.split(QRegularExpression(QStringLiteral("(?<=[.!?])\\s+|\\n+")), Qt::SkipEmptyParts);
    if (sentences.isEmpty()) return {};

    static const QSet<QString> stopWords = {
        "a", "about", "also", "an", "and", "are", "as", "at", "be", "because", "but", "by", "can",
        "does", "for", "from", "had", "has", "have", "in", "into", "is", "it", "its", "more", "most",
        "not", "of", "on", "or", "our", "only", "so", "that", "the", "their", "then", "there", "these",
        "this", "those", "to", "use", "used", "using", "was", "were", "when", "which", "while", "with",
        "you", "your"
    };
    static const QRegularExpression wordPattern(QStringLiteral("[\\p{L}\\p{N}]{3,}"));
    QHash<QString, int> frequency;
    for (const QString& sentence : sentences) {
        auto words = wordPattern.globalMatch(sentence.toLower());
        while (words.hasNext()) {
            const QString word = words.next().captured();
            if (!stopWords.contains(word)) ++frequency[word];
        }
    }

    struct ScoredSentence { qsizetype index; double score; };
    QVector<ScoredSentence> ranked;
    ranked.reserve(sentences.size());
    for (qsizetype i = 0; i < sentences.size(); ++i) {
        int contentWords = 0;
        double score = 0.0;
        auto words = wordPattern.globalMatch(sentences.at(i).toLower());
        while (words.hasNext()) {
            const QString word = words.next().captured();
            const int count = frequency.value(word);
            if (count > 0) {
                ++contentWords;
                score += 1.0 + std::log(static_cast<double>(count));
            }
        }
        if (contentWords > 0) score /= std::sqrt(static_cast<double>(contentWords));
        if (i == 0) score *= 1.05;                 // slight preference for an opening definition
        ranked.push_back({i, score});
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const ScoredSentence& a, const ScoredSentence& b) {
        return a.score > b.score;
    });

    const qsizetype sentenceCount = sentences.size();
    const qsizetype wanted = std::min<qsizetype>(3, std::max<qsizetype>(1,
        static_cast<qsizetype>(std::ceil(static_cast<double>(sentenceCount) * 0.28))));
    QSet<qsizetype> selected;
    for (qsizetype i = 0; i < wanted && i < ranked.size(); ++i) selected.insert(ranked[i].index);
    QStringList summary;
    for (qsizetype i = 0; i < sentenceCount; ++i)
        if (selected.contains(i)) summary.push_back(sentences.at(i).trimmed());
    return summary.join(" ");
}

/// Row height for a study-material title: the fixed design height, grown when the
/// (possibly longer) localized title wraps at the list's current width.
int studyMaterialRowHeight(const QListWidget* list, const QString& text) {
    const int minimum = ThemeManager::scaled(68);
    const int viewportWidth = list && list->viewport() ? list->viewport()->width() : 0;
    if (viewportWidth <= ThemeManager::scaled(32) || text.isEmpty()) return minimum;
    QFont itemFont = list->font();
    itemFont.setBold(true);   // selected rows draw bold; use its wider metrics
    const int textWidth = viewportWidth - ThemeManager::scaled(32);
    const int wrapped = QFontMetrics(itemFont).boundingRect(
                            QRect(0, 0, textWidth, 1 << 20), Qt::TextWordWrap, text).height();
    return std::max(minimum, wrapped + ThemeManager::scaled(16));   // item top+bottom padding
}

} // namespace

StudyHubPage::StudyHubPage(std::vector<StudyTopic> topics, std::vector<StudyNote> studyNotes,
                           AppContext* context, DiagramsPage* opticalSetups, IStudyHubNotesStore* notesStore,
                           QString notesDatabasePath, QWidget* parent)
    : BasePage("Study Hub", "Chapters, study notes and optical setups", context, parent),
      m_topics(std::move(topics)), m_studyMaterials(std::move(studyNotes)),
      m_notesFilePath(std::move(notesDatabasePath)), m_notesStore(notesStore) {
    // ---------------------------------------------------------------- Designer-defined Study Hub sections; chapter and note content is data-driven
    auto* studyHubFormHost = new QWidget;
    Ui::StudyHubPage ui;
    ui.setupUi(studyHubFormHost);
    content()->addWidget(studyHubFormHost, 1);

    m_sections = new ModeTabs({"Chapters", "Notes", "Optical Setups"});
    m_sections->setObjectName("hubSectionTabs");
    ui.studyHubTabsLayout->addWidget(m_sections);
    m_sectionStack = ui.studyHubSections;
    m_sectionStack->setObjectName("hubSections");
    const auto makeScrollablePage = [](QStackedWidget* stack, QWidget* page, const QString& name) {
        const int index = stack->indexOf(page);
        stack->removeWidget(page);
        auto* scroll = new QScrollArea(stack);
        scroll->setObjectName(name);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setWidget(page);
        stack->insertWidget(index, scroll);
        return scroll;
    };
    makeScrollablePage(m_sectionStack, ui.chaptersPage, QStringLiteral("hubChaptersScroll"));
    makeScrollablePage(m_sectionStack, ui.opticalSetupsPage, QStringLiteral("hubSetupsScroll"));
    m_sectionStack->setCurrentIndex(m_sections->current());
    m_chaptersLayout = qobject_cast<QBoxLayout*>(ui.chaptersColumns);
    ui.chaptersColumns->setObjectName("hubChaptersColumns");
    m_chapterListColumn = ui.chapterListColumn;
    m_summaryColumn = ui.chapterMiddleColumn;
    m_constantsColumn = ui.constantsColumn;

    ui.chaptersPanel->setObjectName("panel");
    ui.chaptersHeader->setObjectName("panelHeader");
    ui.chaptersBody->setObjectName("panelBody");
    ui.chaptersTitle->setObjectName("panelTitle");
    ui.chaptersMeta->setObjectName("panelMeta");
    ui.chaptersMeta->setText(QString::number(m_topics.size()));
    m_list = ui.studyTopics;
    m_list->setObjectName("studyTopics");
    m_list->setWordWrap(true);
    m_list->setTextElideMode(Qt::ElideNone);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    // Rows keep the shared 68px height only while both text lines fit the fixed
    // 252px chapter column. A title that wraps there needs another line of height;
    // at the shared height the delegate elides the overflow ("Refraction & total
    // internal …") even though the full title is in the tooltip and summary.
    QFont itemFont = m_list->font();
    itemFont.setPixelSize(ThemeManager::scaled(13));
    const QFontMetrics itemMetrics(itemFont);
    const int itemTextWidth = ThemeManager::scaled(252 - 64);
    const auto wrappedLines = [&itemMetrics, itemTextWidth](const QString& value) {
        int lines = 1;
        int lineWidth = 0;
        const int spaceWidth = itemMetrics.horizontalAdvance(QStringLiteral(" "));
        for (const QString& word : value.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
            const int wordWidth = itemMetrics.horizontalAdvance(word);
            if (lineWidth > 0 && lineWidth + spaceWidth + wordWidth > itemTextWidth) {
                ++lines;
                lineWidth = wordWidth;
            } else {
                lineWidth += (lineWidth > 0 ? spaceWidth : 0) + wordWidth;
            }
        }
        return lines;
    };
    for (const StudyTopic& topic : m_topics) {
        const QString chapter = QString::fromStdString(topic.chapter);
        const QString title = QString::fromStdString(topic.title);
        auto* item = new QListWidgetItem(chapter + QLatin1Char('\n') + title);
        item->setData(Qt::AccessibleTextRole, chapter + QStringLiteral(" — ") + title);
        item->setToolTip(chapter + QStringLiteral(" · ") + title);
        const int textLines = wrappedLines(chapter) + wrappedLines(title);
        const int rowHeight = ThemeManager::scaled(68)
            + std::max(0, textLines - 2) * itemMetrics.lineSpacing();
        item->setSizeHint(QSize(0, rowHeight));
        m_list->addItem(item);
    }

    ui.summaryPanel->setObjectName("panel");
    ui.summaryHeader->setObjectName("panelHeader");
    ui.summaryBody->setObjectName("panelBody");
    ui.summaryPanelTitle->setObjectName("panelTitle");
    m_chapter = ui.chapterLabel;
    m_chapter->setObjectName("studyChapterEyebrow");
    m_title = ui.topicTitle;
    m_title->setObjectName("studyTitle");
    m_summary = ui.topicSummary;
    m_summary->setObjectName("studyBody");

    ui.rulesPanel->setObjectName("panel");
    ui.rulesHeader->setObjectName("panelHeader");
    ui.rulesBody->setObjectName("panelBody");
    ui.rulesTitle->setObjectName("panelTitle");
    ui.rulesMeta->setObjectName("panelMeta");
    m_rulesPanelTitle = ui.rulesTitle;
    ui.rulesScroll->setObjectName("hubRulesScroll");
    ui.rulesScroll->viewport()->setAutoFillBackground(false);
    ui.rulesScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_rules = ui.rulesContentLayout;
    ui.rulesContent->setObjectName("hubRulesContent");

    ui.constantsPanel->setObjectName("panel");
    ui.constantsHeader->setObjectName("panelHeader");
    ui.constantsBody->setObjectName("panelBody");
    ui.constantsTitle->setObjectName("panelTitle");
    ui.constantsMeta->setObjectName("panelMeta");
    m_constantsMeta = ui.constantsMeta;
    m_constants = ui.chapterConstants;
    m_constants->setObjectName("chapterConstants");
    m_constants->setAccessibleName(QStringLiteral("Chapter constants"));
    m_constants->setAccessibleDescription(QStringLiteral("A two-column reference table pairing each constant name with its value."));
    m_constants->setHorizontalHeaderLabels({"Name", "Value"});
    m_constants->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_constants->setAlternatingRowColors(true);   // QSS bands odd rows with @card@
    m_constants->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_constants->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_constants->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_constants->setWordWrap(true);
    m_constants->setTextElideMode(Qt::ElideNone);
    m_constants->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_constants->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_constants->verticalHeader()->setMinimumSectionSize(ThemeManager::scaled(36));
    m_constants->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_constants->verticalHeader()->hide();

    m_noteViews = new ModeTabs({"Study material", "My notes"});
    m_noteViews->setObjectName("hubNoteTabs");
    ui.studyHubNoteTabsLayout->addWidget(m_noteViews);
    m_noteStack = ui.studyHubNoteViews;
    m_noteStack->setObjectName("hubNoteViews");
    makeScrollablePage(m_noteStack, ui.studyMaterialCatalogPage, QStringLiteral("hubMaterialsScroll"));
    makeScrollablePage(m_noteStack, ui.personalNotesPage, QStringLiteral("studyHubPersonalNotesScroll"));
    m_noteStack->setCurrentIndex(m_noteViews->current());
    m_catalogColumnsLayout = qobject_cast<QBoxLayout*>(ui.catalogColumns);
    ui.catalogColumns->setObjectName("hubCatalogColumns");
    m_catalogFilterLayout = qobject_cast<QBoxLayout*>(ui.catalogFilterLayout);
    ui.catalogFilterLayout->setObjectName("hubFilterLayout");

    ui.studyMaterialsPanel->setObjectName("panel");
    m_studyMaterialsPanel = ui.studyMaterialsPanel;
    ui.studyMaterialsHeader->setObjectName("panelHeader");
    ui.studyMaterialsBody->setObjectName("panelBody");
    ui.studyMaterialsTitle->setObjectName("panelTitle");
    ui.studyMaterialsMeta->setObjectName("panelMeta");
    m_studyMaterialListMeta = ui.studyMaterialsMeta;
    m_studyMaterialListMeta->setText(QString::number(m_studyMaterials.size()));
    m_studyMaterialSearch = ui.studyMaterialSearch;
    m_studyMaterialSearch->setObjectName("hubCatalogSearch");
    m_studyMaterialSearch->setAccessibleName(QStringLiteral("Search study materials"));
    m_studyMaterialSearch->setToolTip(QStringLiteral("Search note titles, chapters, key points and equations."));
    m_studyMaterialSearch->setMinimumWidth(0);
    m_studyMaterialChapterFilter = ui.studyMaterialChapterFilter;
    m_studyMaterialChapterFilter->setObjectName("hubCatalogChapterFilter");
    m_studyMaterialChapterFilter->setAccessibleName(QStringLiteral("Filter study materials by chapter"));
    m_studyMaterialChapterFilter->setToolTip(QStringLiteral("Show study materials from a selected chapter."));
    m_studyMaterialChapterFilter->setMinimumWidth(0);
    m_studyMaterialChapterFilter->setMaximumWidth(260);
    m_studyMaterialChapterFilter->addItem("All chapters", QString());
    QSet<QString> studyChapters;
    for (const StudyNote& note : m_studyMaterials) {
        const QString chapterName = QString::fromStdString(note.chapter);
        if (studyChapters.contains(chapterName)) continue;
        studyChapters.insert(chapterName);
        m_studyMaterialChapterFilter->addItem(chapterName, chapterName);
    }
    m_studyMaterialList = ui.studyMaterialList;
    m_studyMaterialList->setObjectName("hubCatalogList");
    m_studyMaterialList->setWordWrap(true);
    m_studyMaterialList->setTextElideMode(Qt::ElideNone);
    m_studyMaterialList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_studyMaterialList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

    ui.studyMaterialDetailPanel->setObjectName("panel");
    ui.studyMaterialDetailHeader->setObjectName("panelHeader");
    ui.studyMaterialDetailPanelBody->setObjectName("panelBody");
    ui.studyMaterialDetailPanelTitle->setObjectName("panelTitle");
    m_studyMaterialMeta = ui.studyMaterialMeta;
    m_studyMaterialMeta->setObjectName("hubNoteMeta");
    m_studyMaterialTitle = ui.studyMaterialTitle;
    m_studyMaterialTitle->setObjectName("hubNoteTitle");
    ui.studyMaterialDetailScroll->setObjectName("hubNoteDetailScroll");
    ui.studyMaterialDetailScroll->viewport()->setAutoFillBackground(false);
    ui.studyMaterialDetailScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui.studyMaterialDetailContents->setObjectName("hubNoteDetailBody");
    m_studyMaterialBody = ui.studyMaterialDetailLayout;

    ui.personalNotesPanel->setObjectName("panel");
    ui.personalNotesHeader->setObjectName("panelHeader");
    ui.personalNotesBody->setObjectName("panelBody");
    ui.personalNotesTitle->setObjectName("panelTitle");
    ui.personalNotesMeta->setObjectName("panelMeta");
    ui.noteChapterLabel->setObjectName("fieldLabel");
    ui.notesEditorLabel->setObjectName("fieldLabel");
    ui.noteSummaryLabel->setObjectName("fieldLabel");
    // The caption is drawn above each control, so without a buddy the association is only visual:
    // a screen reader reaches the chapter box and the two editors and announces "combo box" and
    // "text" with no indication of which note field it is.
    //
    // The buddy is the part that carries the caption. It matters most for the chapter box, because
    // what Qt reports as a combo box's accessible name is not dependable across platforms: on Linux
    // it is the current item (the topic title), on Windows the name set on the widget. Neither
    // replaces a caption, so the label is bound to the box directly rather than relying on the name.
    // The two editors are plain text controls, where the name set below is read as given.
    ui.noteChapterLabel->setBuddy(ui.studyHubNoteChapter);
    ui.notesEditorLabel->setBuddy(ui.studyHubNoteEditor);
    ui.noteSummaryLabel->setBuddy(ui.studyHubNoteSummaryEditor);
    ui.studyHubNoteChapter->setAccessibleName(ui.noteChapterLabel->text());
    ui.studyHubNoteEditor->setAccessibleName(ui.notesEditorLabel->text());
    ui.studyHubNoteSummaryEditor->setAccessibleName(ui.noteSummaryLabel->text());
    m_noteChapter = ui.studyHubNoteChapter;
    m_noteChapter->setObjectName("hubPersonalChapterCombo");
    for (const StudyTopic& topic : m_topics)
        m_noteChapter->addItem(QString::fromStdString(topic.title), noteKey(topic));
    m_notesEditor = ui.studyHubNoteEditor;
    m_notesEditor->setObjectName("hubNoteEditor");
    m_noteSummaryEditor = ui.studyHubNoteSummaryEditor;
    m_noteSummaryEditor->setObjectName("hubSummaryEditor");
    m_summarizeNoteButton = ui.studyHubSummarizeNote;
    m_summarizeNoteButton->setObjectName("studyHubSummarizeNote");
    m_summarizeNoteButton->setEnabled(false);
    m_noteEditors = ui.studyHubNoteSplit;
    m_noteEditors->setObjectName("hubPersonalSplit");
    m_noteEditors->setStretchFactor(0, 2);
    m_noteEditors->setStretchFactor(1, 1);
    m_noteStatus = ui.studyHubNoteStatus;
    m_noteStatus->setObjectName("caption");

    std::string notesError;
    if (!m_notesStore || !m_notesStore->load(m_studyNotes, notesError)) {
        m_notesLoadError = QString::fromStdString(notesError);
        m_notesLoadFailed = true;
        m_noteChapter->setEnabled(false);
        m_notesEditor->setReadOnly(true);
        m_noteSummaryEditor->setReadOnly(true);
        m_summarizeNoteButton->setEnabled(false);
    }
    m_noteSaveTimer = new QTimer(this);
    m_noteSaveTimer->setSingleShot(true);
    m_noteSaveTimer->setInterval(650);
    connect(m_noteSaveTimer, &QTimer::timeout, this, &StudyHubPage::saveCurrentNote);
    connect(m_noteChapter, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        flushStudyNotes();
        loadCurrentNote();
    });
    const auto queueStudyNoteSave = [this] {
        if (m_loadingNote || m_notesLoadFailed) return;
        setNoteStatus(QString(" ") + QFileInfo(m_notesFilePath).fileName(), true);
        m_noteSaveTimer->start();
    };
    connect(m_notesEditor, &QPlainTextEdit::textChanged, this, queueStudyNoteSave);
    connect(m_noteSummaryEditor, &QPlainTextEdit::textChanged, this, queueStudyNoteSave);
    connect(m_notesEditor, &QPlainTextEdit::textChanged, this, [this] {
        m_summarizeNoteButton->setEnabled(!m_notesLoadFailed && !m_notesEditor->toPlainText().trimmed().isEmpty());
    });
    connect(m_summarizeNoteButton, &QPushButton::clicked, this, [this] {
        m_noteSummaryEditor->setPlainText(extractNoteSummary(m_notesEditor->toPlainText()));
    });
    loadCurrentNote();
    if (m_notesLoadFailed)
        setNoteStatus(QString(" ") + m_notesLoadError, true);

    connect(m_noteViews, &ModeTabs::currentChanged, m_noteStack, &QStackedWidget::setCurrentIndex);
    connect(m_studyMaterialSearch, &QLineEdit::textChanged, this, [this](const QString&) { filterStudyMaterials(); });
    connect(m_studyMaterialChapterFilter, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { filterStudyMaterials(); });
    connect(m_studyMaterialList, &QListWidget::currentRowChanged, this, &StudyHubPage::showStudyMaterial);
    filterStudyMaterials();

    // ---------------------------------------------------------------- full optical setup gallery
    ui.opticalSetupsLayout->addWidget(opticalSetups);

    connect(m_sections, &ModeTabs::currentChanged, this, [this](int index) {
        m_sectionStack->setCurrentIndex(index);
        updateResponsiveLayout();
        // The stack applies its new page geometry after the signal returns. Re-read the actual
        // viewport width then, rather than keeping the compact mode measured while this page was
        // still hidden.
        QTimer::singleShot(0, this, [this] { updateResponsiveLayout(); });
    });
    connect(m_list, &QListWidget::currentRowChanged, this, &StudyHubPage::selectTopic);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, &StudyHubPage::updateResponsiveLayout);
    if (!m_topics.empty()) m_list->setCurrentRow(0);
    updateResponsiveLayout();
}

StudyHubPage::~StudyHubPage() { flushStudyNotes(); }

void StudyHubPage::resizeEvent(QResizeEvent* event) {
    BasePage::resizeEvent(event);
    updateResponsiveLayout();
    QTimer::singleShot(0, this, [this] { updateResponsiveLayout(); });
}

void StudyHubPage::showEvent(QShowEvent* event) {
    BasePage::showEvent(event);
    // Study Hub is constructed while it is a hidden page in the main stack. At that point its
    // Designer geometry can be narrower than the eventual window, so the first responsive pass
    // may choose the compact layout. Re-evaluate both now and after the parent layout has settled.
    updateResponsiveLayout();
    QTimer::singleShot(0, this, [this] { updateResponsiveLayout(); });
}

void StudyHubPage::updateResponsiveLayout() {
    const int availableWidth = m_sectionStack ? m_sectionStack->width() : width();
    const bool compactChapters = availableWidth < ThemeManager::scaled(980);
    const bool compactCatalog = availableWidth < ThemeManager::scaled(900);
    const bool stackedFilters = availableWidth < ThemeManager::scaled(620);
    constexpr int unconstrained = QWIDGETSIZE_MAX;

    if (m_chaptersLayout) {
        m_chaptersLayout->setDirection(compactChapters ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        m_chaptersLayout->setStretch(0, 0);
        m_chaptersLayout->setStretch(1, 1);
        m_chaptersLayout->setStretch(2, 0);
        const auto setColumnWidth = [compactChapters, unconstrained](QWidget* column, int width) {
            if (!column) return;
            column->setMinimumWidth(compactChapters ? 0 : width);
            column->setMaximumWidth(compactChapters ? unconstrained : width);
            column->setMinimumHeight(compactChapters ? ThemeManager::scaled(230) : 0);
        };
        setColumnWidth(m_chapterListColumn, ThemeManager::scaled(252));
        setColumnWidth(m_constantsColumn, ThemeManager::scaled(250));
        if (m_summaryColumn) m_summaryColumn->setMinimumHeight(compactChapters ? ThemeManager::scaled(340) : 0);
        if (m_list) m_list->setMinimumHeight(ThemeManager::scaled(compactChapters ? 200 : 160));
    }

    if (m_catalogColumnsLayout) {
        m_catalogColumnsLayout->setDirection(compactCatalog ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        m_catalogColumnsLayout->setStretch(0, compactCatalog ? 0 : 0);
        m_catalogColumnsLayout->setStretch(1, 1);
        if (m_studyMaterialsPanel) {
            m_studyMaterialsPanel->setMinimumWidth(compactCatalog ? 0 : ThemeManager::scaled(250));
            m_studyMaterialsPanel->setMaximumWidth(compactCatalog ? unconstrained : ThemeManager::scaled(330));
            m_studyMaterialsPanel->setMinimumHeight(compactCatalog ? ThemeManager::scaled(250) : 0);
        }
        if (m_catalogFilterLayout) {
            m_catalogFilterLayout->setDirection(stackedFilters ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
            m_catalogFilterLayout->setStretch(0, stackedFilters ? 0 : 1);
            m_catalogFilterLayout->setStretch(1, 0);
            if (m_studyMaterialChapterFilter)
                m_studyMaterialChapterFilter->setMaximumWidth(stackedFilters ? unconstrained : ThemeManager::scaled(260));
        }
    }
    if (m_noteEditors) {
        m_noteEditors->setOrientation(compactCatalog ? Qt::Vertical : Qt::Horizontal);
    }
    if (m_studyMaterialList) {
        for (int row = 0; row < m_studyMaterialList->count(); ++row) {
            QListWidgetItem* item = m_studyMaterialList->item(row);
            item->setSizeHint(QSize(0, studyMaterialRowHeight(m_studyMaterialList, item->text())));
        }
    }
}

QString StudyHubPage::noteKey(const StudyTopic& topic) const {
    if (!topic.id.empty()) return QString::fromStdString(topic.id);
    if (!topic.chapter.empty()) return QString::fromStdString(topic.chapter);
    return QString::fromStdString(topic.title);
}

void StudyHubPage::filterStudyMaterials() {
    if (!m_studyMaterialList) return;
    const QString query = m_studyMaterialSearch->text().trimmed().toCaseFolded();
    const QString selectedChapter = m_studyMaterialChapterFilter->currentData().toString();
    const int previousIndex = m_studyMaterialList->currentItem()
                                  ? m_studyMaterialList->currentItem()->data(Qt::UserRole).toInt() : -1;
    const QSignalBlocker blocker(m_studyMaterialList);
    m_studyMaterialList->clear();

    int selectedRow = -1;
    for (std::size_t i = 0; i < m_studyMaterials.size(); ++i) {
        const StudyNote& note = m_studyMaterials[i];
        const QString chapter = QString::fromStdString(note.chapter);
        if (!selectedChapter.isEmpty() && chapter != selectedChapter) continue;

        QStringList searchable;
        const auto addSearchTerm = [&searchable](const QString& source) {
            searchable.push_back(source);
            const QString localized = LanguageManager::instance().text(source);
            if (localized != source) searchable.push_back(localized);
        };
        addSearchTerm(QString::fromStdString(note.id));
        addSearchTerm(chapter);
        addSearchTerm(QString::fromStdString(note.type));
        addSearchTerm(QString::fromStdString(note.title));
        for (const std::string& line : note.content) addSearchTerm(QString::fromStdString(line));
        for (const std::string& equation : note.equations) searchable.push_back(QString::fromStdString(equation));
        if (!query.isEmpty() && !searchable.join(QLatin1Char(' ')).toCaseFolded().contains(query)) continue;

        const QString title = QString::fromStdString(note.title);
        auto* item = new QListWidgetItem(title);
        item->setData(Qt::UserRole, static_cast<int>(i));
        item->setData(Qt::AccessibleTextRole, title + QStringLiteral(" — ") + chapter);
        item->setToolTip(chapter + QStringLiteral(" · ") + QString::fromStdString(note.type));
        item->setSizeHint(QSize(0, studyMaterialRowHeight(m_studyMaterialList,
                                                           LanguageManager::instance().text(title))));
        const int row = m_studyMaterialList->count();
        m_studyMaterialList->addItem(item);
        if (static_cast<int>(i) == previousIndex) selectedRow = row;
    }

    if (selectedRow < 0 && m_studyMaterialList->count() > 0) selectedRow = 0;
    m_studyMaterialList->setCurrentRow(selectedRow);
    m_studyMaterialListMeta->setText(QStringLiteral("%1 / %2")
                                          .arg(m_studyMaterialList->count())
                                          .arg(static_cast<qulonglong>(m_studyMaterials.size())));
    LanguageManager::instance().apply(m_studyMaterialList);
    showStudyMaterial(selectedRow);
}

void StudyHubPage::showStudyMaterial(int row) {
    clearLayout(m_studyMaterialBody);
    if (row < 0 || row >= m_studyMaterialList->count()) {
        m_studyMaterialMeta->clear();
        m_studyMaterialTitle->setText(LanguageManager::instance().text("No study materials match your filters."));
        return;
    }

    const int index = m_studyMaterialList->item(row)->data(Qt::UserRole).toInt();
    if (index < 0 || index >= static_cast<int>(m_studyMaterials.size())) return;
    const StudyNote& note = m_studyMaterials[static_cast<std::size_t>(index)];
    const QString chapter = QString::fromStdString(note.chapter);
    const QString type = QString::fromStdString(note.type);
    m_studyMaterialMeta->setText(chapter + QStringLiteral("  ·  ") + type.toUpper() + QStringLiteral("  ·  ") +
                                 QString::fromStdString(note.id));
    m_studyMaterialTitle->setText(QString::fromStdString(note.title));

    auto* pointsHeading = new QLabel(LanguageManager::instance().text("Key points"));
    pointsHeading->setObjectName("studyMaterialSectionHeading");
    pointsHeading->setProperty("studyMaterialSection", "keyPoints");
    m_studyMaterialBody->addWidget(pointsHeading);
    for (const std::string& line : note.content) {
        const QString text = QString::fromStdString(line);
        auto* point = new QLabel(QStringLiteral("•  ") + text);
        point->setObjectName("hubNotePoint");
        point->setProperty("studyNoteContent", text);
        point->setWordWrap(true);
        point->setAlignment(Qt::AlignTop | Qt::AlignLeading);
        point->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_studyMaterialBody->addWidget(point);
    }

    if (!note.equations.empty()) {
        auto* equationsHeading = new QLabel(LanguageManager::instance().text("Equations"));
        equationsHeading->setObjectName("studyMaterialSectionHeading");
        equationsHeading->setProperty("studyMaterialSection", "equations");
        m_studyMaterialBody->addWidget(equationsHeading);
        for (const std::string& source : note.equations) {
            auto* equationScroll = new QScrollArea;
            equationScroll->setObjectName("hubNoteEquationScroll");
            equationScroll->setWidgetResizable(false);
            equationScroll->setMinimumWidth(0);
            equationScroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            equationScroll->setFrameShape(QFrame::NoFrame);
            equationScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
            equationScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

            auto* equation = new LatexWidget;
            equation->setObjectName("hubNoteEquation");
            equation->setProperty("rawEquation", QString::fromStdString(source));
            equation->setAlignLeft(true);
            equation->setPointSize(15.0);
            equation->setLatex(QString::fromStdString(source));
            const auto fitEquation = [equation, equationScroll] {
                const QSize equationSize = equation->sizeHint();
                equation->resize(equationSize);
                equationScroll->setFixedHeight(qMax(58, equationSize.height() + 20));
            };
            fitEquation();
            connect(&ThemeManager::instance(), &ThemeManager::themeChanged, equation, fitEquation);
            equationScroll->setWidget(equation);
            m_studyMaterialBody->addWidget(equationScroll);
        }
    }
    m_studyMaterialBody->addStretch(1);
    LanguageManager::instance().apply(m_studyMaterialMeta);
    LanguageManager::instance().apply(m_studyMaterialTitle);
    LanguageManager::instance().apply(m_studyMaterialBody->parentWidget());
}

void StudyHubPage::loadCurrentNote() {
    if (!m_notesEditor || !m_noteSummaryEditor) return;
    const QString key = m_noteChapter ? m_noteChapter->currentData().toString() : QString();
    const auto storedNote = m_studyNotes.find(key.toStdString());
    const StudyHubNote note = storedNote == m_studyNotes.end() ? StudyHubNote{} : storedNote->second;
    m_loadingNote = true;
    m_notesEditor->setPlainText(QString::fromStdString(note.text));
    m_noteSummaryEditor->setPlainText(QString::fromStdString(note.summary));
    m_loadedNoteKey = key;
    m_loadingNote = false;
    if (key.isEmpty()) setNoteStatus("Select a chapter to write its notes.");
    else setNoteStatus(QString(" ") + QFileInfo(m_notesFilePath).fileName(), true);
}

void StudyHubPage::setNoteStatus(const QString& text, bool verbatim) {
    if (!m_noteStatus) return;
    m_noteStatus->setProperty("i18nSkip", verbatim);
    m_noteStatus->setText(text);
}

void StudyHubPage::saveCurrentNote() {
    if (m_notesLoadFailed || !m_notesEditor || !m_noteSummaryEditor || m_loadedNoteKey.isEmpty()) return;
    const StudyHubNote note{m_notesEditor->toPlainText().toStdString(), m_noteSummaryEditor->toPlainText().toStdString()};
    const std::string key = m_loadedNoteKey.toStdString();
    const auto previous = m_studyNotes.find(key);
    if (note.text.empty() && note.summary.empty()) {
        if (previous != m_studyNotes.end()) {
            m_studyNotes.erase(previous);
            m_notesDirty = true;
        }
    } else if (previous == m_studyNotes.end() || previous->second != note) {
        m_studyNotes[key] = note;
        m_notesDirty = true;
    }
    if (!m_notesDirty) return;
    std::string error;
    if (m_notesStore && m_notesStore->save(m_studyNotes, error)) {
        m_notesDirty = false;
        // The file name is the %1 of a catalog pattern, so it is never passed through the word fallback.
        setNoteStatus(LanguageManager::instance().text("Saved notes %1").arg(QFileInfo(m_notesFilePath).fileName()));
    } else {
        const QString message = QString::fromStdString(error);
        setNoteStatus(QString(" ") + message, true);
        emit m_ctx->userMessage(QString(" ") + message);
    }
}

void StudyHubPage::flushStudyNotes() {
    if (m_noteSaveTimer && m_noteSaveTimer->isActive()) m_noteSaveTimer->stop();
    saveCurrentNote();
}

int StudyHubPage::currentSection() const { return m_sections->current(); }

void StudyHubPage::selectSection(int index) {
    if (index < 0 || index >= m_sectionStack->count()) return;
    m_sections->setCurrent(index);             // ModeTabs does not emit for programmatic changes
    m_sectionStack->setCurrentIndex(index);
    updateResponsiveLayout();
    QTimer::singleShot(0, this, [this] { updateResponsiveLayout(); });
}

void StudyHubPage::selectTopic(int row) {
    if (row < 0 || row >= int(m_topics.size())) return;
    const StudyTopic& topic = m_topics[std::size_t(row)];

    const QString chapter = QString::fromStdString(topic.chapter);
    m_chapter->setText(chapter.toUpper());
    if (m_constantsMeta) m_constantsMeta->setText(chapter.toUpper());
    m_title->setText(QString::fromStdString(topic.title));
    m_summary->setText(QString::fromStdString(topic.summary));
    m_rulesPanelTitle->setText(QString(" ") + QString::fromStdString(topic.title));

    clearLayout(m_rules);
    for (const StudyRule& rule : topic.rules) {
        auto* formula = new LatexWidget;
        formula->setAlignLeft(true);
        formula->setLatex(LatexRenderer::fromPlainMath(QString::fromStdString(rule.formula)));
        m_rules->addWidget(formula);
        if (!rule.explain.empty()) {
            auto* explain = new QLabel(QString::fromStdString(rule.explain));
            explain->setObjectName("hubBody");
            explain->setWordWrap(true);
            m_rules->addWidget(explain);
        }
    }
    m_rules->addStretch(1);

    // Clear the previous chapter's cell widgets as well as its items before reusing rows.
    m_constants->setRowCount(0);
    m_constants->setRowCount(int(topic.constants.size()));
    static const QRegularExpression simpleNumber(QStringLiteral("^[≈±+−-]?\\s*\\d+(?:\\.\\d+)?°?$"));
    static const QRegularExpression scientificNumber(
        QStringLiteral("^([+-]?\\d+(?:\\.\\d+)?)[eE]([+-]?\\d+)(?:\\s+(.+))?$"));
    static const QRegularExpression quantityWithUnit(
        QStringLiteral("^([≈±+−-]?\\s*\\d+(?:\\.\\d+)?)\\s+(/mm|nm|mm|µm|μm|cm|m|sr|C|m/s|F/m|H/m|J·s)$"));
    const auto unitToLatex = [](const QString& rawUnit) -> QString {
        const QString u = rawUnit.trimmed();
        if (u.isEmpty()) return {};
        if (u == QStringLiteral("/mm")) return QStringLiteral("\\mathrm{mm}^{-1}");
        if (u == QStringLiteral("µm") || u == QStringLiteral("μm")) return QStringLiteral("\\mu\\mathrm{m}");
        const qsizetype slash = u.indexOf(QLatin1Char('/'));
        if (slash > 0 && slash + 1 < u.size()) {
            return QStringLiteral("\\mathrm{%1}\\cdot\\mathrm{%2}^{-1}")
                .arg(u.left(slash), u.mid(slash + 1));
        }
        const qsizetype midDot = u.indexOf(QChar(0x00B7));
        if (midDot > 0 && midDot + 1 < u.size()) {
            return QStringLiteral("\\mathrm{%1}\\cdot\\mathrm{%2}")
                .arg(u.left(midDot), u.mid(midDot + 1));
        }
        return QStringLiteral("\\mathrm{%1}").arg(u);
    };
    for (int r = 0; r < int(topic.constants.size()); ++r) {
        const QString name = QString::fromStdString(topic.constants[std::size_t(r)].name);
        const QString value = QString::fromStdString(topic.constants[std::size_t(r)].value);
        auto* nameItem = new QTableWidgetItem(name);
        auto* valueItem = new QTableWidgetItem(value);
        nameItem->setData(Qt::AccessibleTextRole, name);
        nameItem->setData(Qt::AccessibleDescriptionRole, QStringLiteral("Constant name"));
        valueItem->setData(Qt::AccessibleTextRole, value);
        valueItem->setData(Qt::AccessibleDescriptionRole, QStringLiteral("Value paired with ") + name);
        nameItem->setToolTip(name);
        valueItem->setToolTip(QStringLiteral("%1: %2").arg(name, value));
        m_constants->setItem(r, 0, nameItem);
        m_constants->setItem(r, 1, valueItem);
        // Convert numbers, scientific notation, and standard optical quantities with upright
        // units + thin space, while retaining the original table item as the selectable/copyable text.
        QString latex;
        const QString trimmed = value.trimmed();
        const auto scientific = scientificNumber.match(trimmed);
        const auto withUnit = quantityWithUnit.match(trimmed);
        if (simpleNumber.match(trimmed).hasMatch()) {
            latex = LatexRenderer::fromPlainMath(trimmed);
        } else if (scientific.hasMatch()) {
            const QString unitLatex = unitToLatex(scientific.captured(3));
            latex = scientific.captured(1) + QStringLiteral("\\times 10^{") + scientific.captured(2) + QLatin1Char('}');
            if (!unitLatex.isEmpty()) latex += QStringLiteral("\\,") + unitLatex;
        } else if (withUnit.hasMatch()) {
            latex = LatexRenderer::fromPlainMath(withUnit.captured(1)) + QStringLiteral("\\,") + unitToLatex(withUnit.captured(2));
        } else if (trimmed == QStringLiteral("4π sr")) {
            latex = QStringLiteral("4\\pi\\,\\mathrm{sr}");
        } else if (trimmed.contains(QLatin1Char('=')) || trimmed.contains(QLatin1Char('<'))) {
            latex = LatexRenderer::fromPlainMath(trimmed);
        }
        if (!latex.isEmpty() && LatexRenderer::validate(latex)) {
            // LatexWidget paints a transparent formula over this table cell. Keep the raw
            // item text for selection/accessibility, but hide its duplicate visual rendering.
            valueItem->setForeground(QBrush(QColor(0, 0, 0, 0), Qt::SolidPattern));
            auto* math = new LatexWidget(m_constants);
            math->setObjectName("hubConstantMath");
            math->setPointSize(12);
            math->setAlignLeft(true);
            math->setAccessibleName(value);
            math->setAccessibleDescription(QStringLiteral("%1: %2").arg(name, value));
            math->setToolTip(QStringLiteral("%1: %2").arg(name, value));
            math->setProperty("themeSurfaceRole", QStringLiteral("surface"));
            math->setAttribute(Qt::WA_StyledBackground);
            math->setAttribute(Qt::WA_TransparentForMouseEvents);
            if (math->style()) {
                math->style()->unpolish(math);
                math->style()->polish(math);
            }
            math->setLatex(latex);
            valueItem->setSizeHint(QSize(math->sizeHint().width() + ThemeManager::scaled(18),
                                         std::max(ThemeManager::scaled(36), math->sizeHint().height())));
            m_constants->setCellWidget(r, 1, math);
        }
    }
    m_constants->resizeRowsToContents();
}

} // namespace phy104
