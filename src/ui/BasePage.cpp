#include "BasePage.h"
#include "AppContext.h"
#include "Icons.h"
#include "LanguageManager.h"
#include "ThemeManager.h"
#include "ui_BasePage.h"

#include <QAction>
#include <QHBoxLayout>
#include <QList>
#include <QMenu>
#include <QPushButton>
#include <QResizeEvent>
#include <QShowEvent>
#include <QPair>
#include <QTabBar>
#include <QTabWidget>
#include <QToolButton>
#include <QVariantMap>
#include <QVBoxLayout>
#include <utility>

namespace phy104 {

BasePage::BasePage(const QString& title, const QString& subtitle, AppContext* context, QWidget* parent, bool showHeader)
    : QWidget(parent), m_ctx(context) {
    Ui::BasePage form;
    form.setupUi(this);

    setObjectName("pageArea");
    form.pageInner->setObjectName("pageInner");
    m_root = form.rootLayout;
    m_content = form.contentLayout;
    m_columnsLayout = form.threeColumnsLayout;
    m_firstColumnLayout = form.firstColumnLayout;
    m_centerColumnLayout = form.centerColumnLayout;
    m_lastColumnLayout = form.lastColumnLayout;
    m_columnsHost = form.threeColumnsHost;
    m_firstColumn = form.firstColumn;
    m_lastColumn = form.lastColumn;
    m_saveButton = form.saveSessionButton;
    m_exportButton = showHeader ? form.exportMenu : nullptr;
    if (!showHeader) delete form.exportMenu;

    // Every page, including workspaces without a title row, uses the same outer rhythm.
    m_root->setContentsMargins(
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::Section),
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::Comfortable));
    m_root->setSpacing(ThemeManager::space(UiSpace::Standard));
    m_content->setSpacing(ThemeManager::space(UiSpace::Comfortable));

    form.pageTitle->setObjectName("pageTitle");
    form.pageSubtitle->setObjectName("pageSubtitle");
    form.pageTitle->setText(title);
    form.pageTitle->setWordWrap(true);
    form.pageTitle->setMinimumWidth(0);
    form.pageSubtitle->setText(subtitle);
    form.pageSubtitle->setWordWrap(true);
    form.pageSubtitle->setMinimumWidth(0);
    form.pageSubtitle->setVisible(!subtitle.isEmpty());
    form.pageHeader->setVisible(showHeader);

    m_saveButton->setCursor(Qt::PointingHandCursor);
    m_saveButton->setFixedHeight(ThemeManager::scaled(36));
    if (m_exportButton) {
        m_exportButton->setCursor(Qt::PointingHandCursor);
        m_exportButton->setFixedHeight(ThemeManager::scaled(36));
        m_exportButton->setMinimumWidth(100);
        auto* exportMenu = new QMenu(m_exportButton);
        for (const auto& entry : {std::pair<const char*, int>{"PDF report…", 0}, {"Excel (.xls)…", 1}, {"CSV (.csv)…", 2}}) {
            QAction* action = exportMenu->addAction(QString::fromUtf8(entry.first));
            const int format = entry.second;
            connect(action, &QAction::triggered, this, [this, format] { emit exportFormatRequested(format); });
        }
        m_exportButton->setMenu(exportMenu);
        const auto refreshExportIcon = [this] {
            m_saveButton->setFixedHeight(ThemeManager::scaled(36));
            m_exportButton->setFixedHeight(ThemeManager::scaled(36));
            m_exportButton->setIcon(Icons::pixmap("download", ThemeManager::instance().theme().primaryOnAccent, 18));
        };
        refreshExportIcon();
        connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshExportIcon);
    }

    connect(m_saveButton, &QPushButton::clicked, this, [this] {
        if (m_ctx->saveSession()) emit m_ctx->userMessage(QString(" ") + m_ctx->sessionFile);
    });
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { updateResponsiveColumns(); });

}

void BasePage::useSaveExportHeader() {
    // Retained for existing page constructors: every BasePage now has this same header by default.
    // Keep the header helper idempotent in case a derived page calls this more than once.
    if (!m_saveButton) return;
    m_saveButton->setText("Save");
    m_saveButton->setMinimumWidth(130);
}

void BasePage::setStatusInfo(const StatusInfo& info, bool paused) {
    m_status = info;
    m_paused = paused;
    emit stateChanged();
}

BasePage::Columns BasePage::addThreeColumns(int leftWidth, int rightWidth, bool responsive) {
    Columns c;
    const bool rtl = (layoutDirection() == Qt::RightToLeft);
    const int firstWidth = rtl ? rightWidth : leftWidth;
    const int lastWidth = rtl ? leftWidth : rightWidth;
    auto setColumnWidth = [](QWidget* column, int width) {
        if (width > 0) column->setFixedWidth(width);
        else {
            column->setMinimumWidth(0);
            column->setMaximumWidth(QWIDGETSIZE_MAX);
        }
    };

    setColumnWidth(m_firstColumn, firstWidth);
    setColumnWidth(m_lastColumn, lastWidth);
    m_columnsLayout->setSpacing(ThemeManager::space(UiSpace::Standard));
    for (QVBoxLayout* column : {m_firstColumnLayout, m_centerColumnLayout, m_lastColumnLayout})
        column->setSpacing(ThemeManager::space(UiSpace::Standard));
    m_columnsLayout->setStretch(0, firstWidth > 0 ? 0 : 1);
    m_columnsLayout->setStretch(1, 1);
    m_columnsLayout->setStretch(2, lastWidth > 0 ? 0 : 1);

    m_columnsHost->show();
    if (rtl) {
        c.left = m_lastColumnLayout;
        c.right = m_firstColumnLayout;
    } else {
        c.left = m_firstColumnLayout;
        c.right = m_lastColumnLayout;
    }
    c.center = m_centerColumnLayout;
    m_centerColumn = m_centerColumnLayout->parentWidget();

    if (responsive) {
        m_responsiveEnabled = true;
        m_firstColumnWidth = firstWidth;
        m_lastColumnWidth = lastWidth;
        // Desktop and compact layouts preserve the same semantic reading order on every page.
        m_controlsColumn = c.left->parentWidget();
        m_diagramColumn = c.center->parentWidget();
        m_resultsColumn = c.right->parentWidget();

        m_responsiveTabs = new QTabWidget(this);
        m_responsiveTabs->setObjectName(QStringLiteral("responsiveExperimentTabs"));
        m_responsiveTabs->setDocumentMode(true);
        m_responsiveTabs->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        // Start hidden for pages constructed at desktop width; compact mode will show it.
        m_responsiveTabs->hide();
        m_content->addWidget(m_responsiveTabs, 1);
        updateResponsiveColumns();
    }
    return c;
}

void BasePage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    updateResponsiveColumns();
}

void BasePage::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    updateResponsiveColumns();
}

void BasePage::updateResponsiveColumns() {
    if (!m_responsiveEnabled || !m_responsiveTabs) return;
    const int breakpoint = ThemeManager::scaled(1000);
    const bool compact = m_responsiveActive ? width() < breakpoint + ThemeManager::scaled(48)
                                            : width() < breakpoint;
    if (compact != m_responsiveActive) setResponsiveColumns(compact);
}

void BasePage::setResponsiveColumns(bool compact) {
    if (compact == m_responsiveActive || !m_responsiveTabs) return;
    m_responsiveActive = compact; // Set first to make geometry-triggered re-entry idempotent.

    if (compact) {
        // The Diagram tab has the full page width. Put its diagram and plot side by side so their
        // minimum heights do not push the lower canvas out of the compact viewport.
        m_centerColumnLayout->setDirection(QBoxLayout::LeftToRight);
        for (QWidget* column : {m_firstColumn, m_centerColumn, m_lastColumn}) {
            m_columnsLayout->removeWidget(column);
            column->setMinimumWidth(0);
            column->setMaximumWidth(QWIDGETSIZE_MAX);
            column->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        }
        const QList<QPair<QWidget*, QString>> pages{
            {m_controlsColumn, QStringLiteral("Controls")},
            {m_diagramColumn, QStringLiteral("Diagram")},
            {m_resultsColumn, QStringLiteral("Results")}};
        for (const auto& [column, sourceTitle] : pages) {
            const QString translated = LanguageManager::instance().text(sourceTitle);
            const int index = m_responsiveTabs->addTab(column, translated);
            QVariantMap tabData;
            tabData.insert(QStringLiteral("i18nSource"), sourceTitle);
            tabData.insert(QStringLiteral("i18nLast"), translated);
            if (QTabBar* bar = m_responsiveTabs->findChild<QTabBar*>()) bar->setTabData(index, tabData);
        }
        m_columnsHost->hide();
        m_responsiveTabs->show();
    } else {
        m_centerColumnLayout->setDirection(QBoxLayout::TopToBottom);
        while (m_responsiveTabs->count() > 0) {
            QWidget* column = m_responsiveTabs->widget(0);
            m_responsiveTabs->removeTab(0);
            column->setParent(m_columnsHost);
            // QTabWidget hides a page when it is removed, and reparenting does not undo that.
            // Re-show each column before restoring the desktop layout or its controls and results
            // remain invisible until the page is rebuilt.
            column->show();
        }
        if (m_firstColumnWidth > 0) m_firstColumn->setFixedWidth(m_firstColumnWidth);
        else { m_firstColumn->setMinimumWidth(0); m_firstColumn->setMaximumWidth(QWIDGETSIZE_MAX); }
        if (m_lastColumnWidth > 0) m_lastColumn->setFixedWidth(m_lastColumnWidth);
        else { m_lastColumn->setMinimumWidth(0); m_lastColumn->setMaximumWidth(QWIDGETSIZE_MAX); }
        m_firstColumn->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
        m_centerColumn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        m_lastColumn->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
        m_columnsLayout->addWidget(m_firstColumn);
        m_columnsLayout->addWidget(m_centerColumn);
        m_columnsLayout->addWidget(m_lastColumn);
        m_columnsLayout->setStretch(0, m_firstColumnWidth > 0 ? 0 : 1);
        m_columnsLayout->setStretch(1, 1);
        m_columnsLayout->setStretch(2, m_lastColumnWidth > 0 ? 0 : 1);
        m_responsiveTabs->hide();
        m_columnsHost->show();
    }
    updateGeometry();
}

} // namespace phy104
