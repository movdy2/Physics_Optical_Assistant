#include "MainWindow.h"
#include "AppContext.h"
#include "ExperimentBase.h"
#include "ExportPage.h"
#include "Icons.h"
#include "LanguageManager.h"
#include "ThemeManager.h"
#include "JsonRepositories.h"
#include "ui_MainWindow.h"

#include <QCloseEvent>
#include <QSettings>
#include <QActionGroup>
#include <QMenu>
#include <QPair>

#include <QAbstractItemView>
#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QLocale>
#include <QListWidget>
#include <QPainter>
#include <QPlainTextEdit>
#include <QSaveFile>
#include <QSysInfo>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QTime>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

namespace phy104 {
namespace {

/// Sidebar item. The background / border come from the style sheet; icon and label are painted here
/// so they are always aligned and vertically centred (also for the two-line "Wave Interference").
class NavButton : public QPushButton {
public:
    NavButton(const QString& title, const QString& icon, QWidget* parent = nullptr) : QPushButton(parent), m_title(title), m_icon(icon) {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName(title);
        setToolTip(QString(title).replace('\n', ' '));
        refreshPixmaps();
        connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { refreshPixmaps(); update(); });
    }
    QString title() const { return m_title; }
    void setTabNavigator(std::function<void(bool)> navigator) { m_tabNavigator = std::move(navigator); }

protected:
    bool focusNextPrevChild(bool next) override {
        if (m_tabNavigator) {
            m_tabNavigator(!next);
            return true;
        }
        return QPushButton::focusNextPrevChild(next);
    }

    void paintEvent(QPaintEvent* e) override {
        QPushButton::paintEvent(e);                                   // style-sheet background and border
        const Theme& t = ThemeManager::instance().theme();
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        const qreal scale = ThemeManager::uiScaleFactor();
        const int iconSize = qRound(18 * scale), left = qRound(14 * scale);
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        const int iconX = rtl ? width() - left - iconSize : left;
        p.drawPixmap(QRect(iconX, (height() - iconSize) / 2, iconSize, iconSize), isChecked() ? m_on : m_off);
        QFont f(ThemeManager::uiFont());
        f.setFamilies(ThemeManager::uiFontFamilies());
        f.setPixelSize(qRound(12 * ThemeManager::uiScaleFactor()));
        f.setWeight(isChecked() ? QFont::Medium : QFont::Normal);
        p.setFont(f);
        p.setPen(isChecked() ? t.amber : t.text);
        const int textLeft = left + iconSize + qRound(12 * scale);
        const int edge = qRound(8 * scale);
        const QRect textRect(rtl ? edge : textLeft, 0, width() - textLeft - edge, height());
        const Qt::Alignment align = rtl ? Qt::AlignVCenter | Qt::AlignRight : Qt::AlignVCenter | Qt::AlignLeft;
        p.drawText(textRect, align | Qt::TextWordWrap, LanguageManager::instance().text(m_title));
    }

private:
    void refreshPixmaps() {
        const Theme& t = ThemeManager::instance().theme();
        const int iconSize = qRound(18 * ThemeManager::uiScaleFactor());
        m_off = Icons::pixmap(m_icon, t.text, iconSize);
        m_on = Icons::pixmap(m_icon, t.amber, iconSize);
    }
    QString m_title, m_icon;
    QPixmap m_off, m_on;
    std::function<void(bool)> m_tabNavigator;
};

} // namespace

MainWindow::MainWindow(AppContext* ctx, QWidget* parent)
    : QMainWindow(parent), m_ctx(ctx) {
    const auto applyWindowIcon = [this] {
        const Theme& t = ThemeManager::instance().theme();
        setWindowIcon(Icons::get("scan-line", t.amber, t.amber, 64));     // taskbar / alt-tab icon
    };
    applyWindowIcon();

    Ui::MainWindow form;
    form.setupUi(this);
    form.navigationScroll->viewport()->setObjectName("navigationViewport");
    form.brandIconLabel->setPixmap(Icons::pixmap("scan-line", ThemeManager::instance().theme().amber, 22));
    m_pages = form.navigationItemsLayout;
    m_stack = form.pageStack;
    m_savedRunCountLabel = form.sidebarCount;
    m_savedRunCountLabel->setText(QStringLiteral("%1").arg(ctx->log.savedCalculations(), 2, 10, QChar('0')));

    // Keep the activity stream available to existing observers, but do not add a
    // recent-activity panel to the v2.3 shell.
    m_activityLog = new QListWidget(centralWidget());
    m_activityLog->setObjectName("activityLog");
    m_activityLog->hide();

    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);

    // ------------------------------------------------------------------ status bar
    auto makeStatusLabel = [](const QString& role) {
        auto* label = new QLabel;
        label->setObjectName("statusText");
        label->setProperty("statusRole", role);
        label->setFocusPolicy(Qt::NoFocus);
        return label;
    };
    m_statusLeft = makeStatusLabel(QStringLiteral("left"));
    m_statusMid = makeStatusLabel(QStringLiteral("middle"));
    m_statusRight = makeStatusLabel(QStringLiteral("right"));
    statusBar()->setSizeGripEnabled(false);
    statusBar()->addWidget(m_statusLeft);
    for (QLabel* statusLabel : {m_statusMid, m_statusRight}) {
        auto* separator = new QLabel(QStringLiteral("|"));
        separator->setObjectName("statusSeparator");
        separator->setFocusPolicy(Qt::NoFocus);
        statusBar()->addWidget(separator);
        statusBar()->addWidget(statusLabel);
    }
    m_languageButton = new QPushButton;
    m_languageButton->setObjectName("flat");
    m_languageButton->setFocusPolicy(Qt::StrongFocus);
    m_languageButton->setProperty("i18nSkip", true);
    m_themeButton = new QPushButton("☾ Dark");
    m_themeButton->setObjectName("flat");
    m_themeButton->setFocusPolicy(Qt::StrongFocus);
    m_themeButton->setAccessibleName("Toggle dark and light theme");
    m_themeButton->setToolTip("Switch between dark and light themes.");
    m_diagnosticsButton = new QPushButton("Save diagnostics…");
    m_diagnosticsButton->setObjectName("saveDiagnosticsButton");
    m_diagnosticsButton->setFocusPolicy(Qt::StrongFocus);
    m_diagnosticsButton->setAccessibleName("Save diagnostic report");
    m_diagnosticsButton->setToolTip("Save a privacy-conscious report to attach to a bug report.");
    m_diagnosticsButton->hide(); // Available from the Export page only.
    m_settingsButton = new QToolButton(form.sidebarFooter);
    m_settingsButton->setObjectName("settingsButton");
    m_settingsButton->setIcon(Icons::get("settings", ThemeManager::instance().theme().text, ThemeManager::instance().theme().amber, 18));
    m_settingsButton->setIconSize(QSize(18, 18));
    m_settingsButton->setText(LanguageManager::instance().text("Settings"));
    m_settingsButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_settingsButton->setPopupMode(QToolButton::InstantPopup);
    m_settingsButton->setCursor(Qt::PointingHandCursor);
    m_settingsButton->setFocusPolicy(Qt::StrongFocus);
    m_settingsButton->setAccessibleName(LanguageManager::instance().text("Settings"));
    m_settingsButton->setToolTip(LanguageManager::instance().text("Open language, display, and appearance settings."));
    form.footerLayout->addWidget(m_settingsButton);
    refreshLanguageButton();
    auto* uiScaleLabel = new QLabel(QStringLiteral("UI scale"));
    uiScaleLabel->setObjectName("uiScaleLabel");
    uiScaleLabel->setToolTip("Choose automatic display scaling or a fixed interface size.");
    auto* uiScaleSelector = new QComboBox;
    uiScaleLabel->setBuddy(uiScaleSelector);
    uiScaleSelector->setObjectName("uiScaleSelector");
    uiScaleSelector->setAccessibleName("UI scale");
    uiScaleSelector->setToolTip("UI scale: Auto follows the display scale; choose 100%, 125%, or 150% to adjust readability.");
    uiScaleSelector->addItem("Auto", "auto");
    uiScaleSelector->addItem("100%", "100");
    uiScaleSelector->addItem("125%", "125");
    uiScaleSelector->addItem("150%", "150");
    const int savedScaleIndex = uiScaleSelector->findData(ThemeManager::uiScaleMode());
    uiScaleSelector->setCurrentIndex(savedScaleIndex >= 0 ? savedScaleIndex : 0);
    uiScaleSelector->setMinimumWidth(ThemeManager::scaled(76));
    uiScaleSelector->setMaximumWidth(ThemeManager::scaled(96));
    statusBar()->addPermanentWidget(uiScaleLabel);
    statusBar()->addPermanentWidget(uiScaleSelector);
    statusBar()->addPermanentWidget(m_languageButton);
    statusBar()->addPermanentWidget(m_diagnosticsButton);
    statusBar()->addPermanentWidget(m_themeButton);

    auto* settingsMenu = new QMenu(m_settingsButton);
    settingsMenu->setObjectName("sidebarSettingsMenu");
    auto* languageMenu = settingsMenu->addMenu(LanguageManager::instance().text("Interface language"));
    languageMenu->setObjectName("settingsLanguageMenu");
    auto* languageGroup = new QActionGroup(languageMenu);
    languageGroup->setExclusive(true);
    QAction* englishAction = languageMenu->addAction(LanguageManager::instance().text("English"));
    QAction* arabicAction = languageMenu->addAction(LanguageManager::instance().text("Arabic"));
    for (QAction* action : {englishAction, arabicAction}) {
        action->setCheckable(true);
        languageGroup->addAction(action);
    }
    englishAction->setData(QStringLiteral("en"));
    arabicAction->setData(QStringLiteral("ar"));
    connect(englishAction, &QAction::triggered, this, [this] {
        if (LanguageManager::instance().isArabic()) m_languageButton->click();
    });
    connect(arabicAction, &QAction::triggered, this, [this] {
        if (!LanguageManager::instance().isArabic()) m_languageButton->click();
    });

    auto* scaleMenu = settingsMenu->addMenu(LanguageManager::instance().text("Display scale"));
    scaleMenu->setObjectName("settingsScaleMenu");
    auto* scaleGroup = new QActionGroup(scaleMenu);
    scaleGroup->setExclusive(true);
    QList<QAction*> scaleActions;
    const QList<QPair<QString, QString>> scaleOptions{{"Auto", "auto"}, {"100%", "100"}, {"125%", "125"}, {"150%", "150"}};
    for (const auto& [label, mode] : scaleOptions) {
        QAction* action = scaleMenu->addAction(LanguageManager::instance().text(label));
        action->setCheckable(true);
        action->setData(mode);
        scaleGroup->addAction(action);
        scaleActions.push_back(action);
        connect(action, &QAction::triggered, this, [uiScaleSelector, mode] {
            const int index = uiScaleSelector->findData(mode);
            if (index >= 0) uiScaleSelector->setCurrentIndex(index);
        });
    }

    auto* themeMenu = settingsMenu->addMenu(LanguageManager::instance().text("Appearance"));
    themeMenu->setObjectName("settingsThemeMenu");
    auto* themeGroup = new QActionGroup(themeMenu);
    themeGroup->setExclusive(true);
    QList<QMenu*> themeFamilies;
    QList<QAction*> themeActions;
    struct ThemeOption { QString family; QString label; QString id; };
    const QList<ThemeOption> themeOptions{
        {"Gruvbox", "Dark", "gruvbox-dark"}, {"Gruvbox", "Light", "gruvbox-light"},
        {"Catppuccin", "Latte", "catppuccin-latte"}, {"Catppuccin", "Frappé", "catppuccin-frappe"},
        {"Catppuccin", "Macchiato", "catppuccin-macchiato"}, {"Catppuccin", "Mocha", "catppuccin-mocha"},
        {"Nord", "Dark", "nord-dark"}, {"Nord", "Light", "nord-light"},
        {"Dracula", "Dark", "dracula-dark"}, {"Dracula", "Light", "dracula-light"},
        {"Tokyo Night", "Dark", "tokyo-night-dark"}, {"Tokyo Night", "Light", "tokyo-night-light"},
        {"Solarized", "Dark", "solarized-dark"}, {"Solarized", "Light", "solarized-light"}};
    for (const ThemeOption& option : themeOptions) {
        QMenu* familyMenu = nullptr;
        for (QMenu* candidate : themeFamilies)
            if (candidate->property("sourceLabel").toString() == option.family) { familyMenu = candidate; break; }
        if (!familyMenu) {
            familyMenu = themeMenu->addMenu(LanguageManager::instance().text(option.family));
            familyMenu->setProperty("sourceLabel", option.family);
            themeFamilies.push_back(familyMenu);
        }
        QAction* action = familyMenu->addAction(LanguageManager::instance().text(option.label));
        action->setCheckable(true);
        action->setData(option.id);
        action->setProperty("sourceLabel", option.label);
        themeGroup->addAction(action);
        themeActions.push_back(action);
        connect(action, &QAction::triggered, this, [id = option.id] { ThemeManager::instance().apply(*qApp, id); });
    }
    m_settingsButton->setMenu(settingsMenu);
    const auto refreshSettingsMenu = [this, languageMenu, englishAction, arabicAction, scaleMenu, scaleActions,
                                      scaleOptions, themeMenu, themeFamilies, themeActions] {
        const bool arabic = LanguageManager::instance().isArabic();
        languageMenu->setTitle(LanguageManager::instance().text("Interface language"));
        englishAction->setText(LanguageManager::instance().text("English"));
        arabicAction->setText(LanguageManager::instance().text("Arabic"));
        englishAction->setChecked(!arabic);
        arabicAction->setChecked(arabic);
        scaleMenu->setTitle(LanguageManager::instance().text("Display scale"));
        for (int i = 0; i < scaleActions.size(); ++i) {
            scaleActions[i]->setText(LanguageManager::instance().text(scaleOptions[i].first));
            scaleActions[i]->setChecked(scaleOptions[i].second == ThemeManager::uiScaleMode());
        }
        themeMenu->setTitle(LanguageManager::instance().text("Appearance"));
        for (QMenu* familyMenu : themeFamilies) {
            const QString source = familyMenu->property("sourceLabel").toString();
            familyMenu->setTitle(LanguageManager::instance().text(source));
        }
        for (QAction* action : themeActions) {
            action->setText(LanguageManager::instance().text(action->property("sourceLabel").toString()));
            action->setChecked(action->data().toString() == ThemeManager::themeId());
        }
        m_settingsButton->setText(LanguageManager::instance().text("Settings"));
        m_settingsButton->setAccessibleName(LanguageManager::instance().text("Settings"));
        m_settingsButton->setToolTip(LanguageManager::instance().text("Open language, display, and appearance settings."));
    };
    connect(settingsMenu, &QMenu::aboutToShow, this, refreshSettingsMenu);

    addActivity("Application ready");
    m_lastRunCount = ctx->log.savedCalculations();
    const auto recentRuns = ctx->log.recent(2);
    for (auto it = recentRuns.rbegin(); it != recentRuns.rend(); ++it)
        addActivity("Calculated", QString("%1 · %2").arg(QString::fromStdString(SessionLog::runLabel(it->id)),
                                                         QString::fromStdString(it->experiment)));
    if (ctx->log.hasExport()) addActivity("Exported", QFileInfo(QString::fromStdString(ctx->log.lastExport().path)).fileName());
    connect(ctx, &AppContext::runsChanged, this, [this] {
        const int count = m_ctx->log.savedCalculations();
        m_savedRunCountLabel->setText(QStringLiteral("%1").arg(count, 2, 10, QChar('0')));
        if (count > m_lastRunCount && !m_ctx->log.runs().empty()) {
            const RunRecord& run = m_ctx->log.runs().back();
            addActivity("Calculated", QString("%1 · %2").arg(QString::fromStdString(SessionLog::runLabel(run.id)),
                                                               QString::fromStdString(run.experiment)));
        } else if (count < m_lastRunCount) {
            addActivity("Removed saved calculation");
        }
        m_lastRunCount = count;
    });
    connect(ctx, &AppContext::exportRecorded, this, [this] {
        addActivity("Exported", QFileInfo(QString::fromStdString(m_ctx->log.lastExport().path)).fileName());
    });
    connect(ctx, &AppContext::notesAppended, this, [this] { addActivity("Sent result to Notes"); });

    m_messageTimer = new QTimer(this);
    m_messageTimer->setSingleShot(true);
    m_messageTimer->setInterval(4500);
    connect(m_messageTimer, &QTimer::timeout, this, [this] { m_transient.clear(); refreshStatus(); });
    connect(ctx, &AppContext::message, this, &MainWindow::showMessage);
    connect(m_stack, &QStackedWidget::currentChanged, this, [this] { refreshStatus(); });
    connect(m_languageButton, &QPushButton::clicked, this, [this] {
        // Remember untouched built-in notes before the generic pass changes any widget state.
        std::vector<std::pair<QPlainTextEdit*, QString>> builtinEditors;
        for (QPlainTextEdit* editor : findChildren<QPlainTextEdit*>()) {
            if (editor->property("i18nBuiltinContent").toBool())
                builtinEditors.emplace_back(editor, editor->property("i18nBuiltinSource").toString());
        }
        auto& language = LanguageManager::instance();
        language.setLanguage(language.isArabic() ? UiLanguage::English : UiLanguage::Arabic);
        ThemeManager::instance().apply(*qApp, ThemeManager::instance().isDark());
        language.apply(this);
        // Apply the complete starter translation while preserving its canonical source and marker.
        for (const auto& [editor, source] : builtinEditors) {
            if (!editor || source.isEmpty()) continue;
            editor->setProperty("i18nBuiltinContent", true);
            editor->setProperty("i18nBuiltinSource", source);
            language.apply(editor);
            const QString translated = language.text(source);
            editor->setProperty("i18nBuiltinLastText", translated);
            if (editor->toPlainText() != translated) {
                const QSignalBlocker blocker(editor);
                editor->setPlainText(translated);
            }
        }
        refreshActivityLog();
        refreshLanguageButton();
        m_settingsButton->setText(language.text("Settings"));
        m_settingsButton->setAccessibleName(language.text("Settings"));
        m_settingsButton->setToolTip(language.text("Open language, display, and appearance settings."));
        refreshStatus();
    });
    connect(m_themeButton, &QPushButton::clicked, this, [this] { emit themeToggled(!ThemeManager::instance().isDark()); });
    connect(uiScaleSelector, qOverload<int>(&QComboBox::currentIndexChanged), this, [uiScaleSelector](int index) {
        ThemeManager::setUiScaleMode(uiScaleSelector->itemData(index).toString());
        ThemeManager::instance().apply(*qApp, ThemeManager::instance().isDark());
        uiScaleSelector->setMinimumWidth(ThemeManager::scaled(76));
        uiScaleSelector->setMaximumWidth(ThemeManager::scaled(96));
    });
    connect(m_diagnosticsButton, &QPushButton::clicked, this, &MainWindow::saveDiagnosticReport);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this, applyWindowIcon] {
        refreshIcons();
        applyWindowIcon();
        const Theme& theme = ThemeManager::instance().theme();
        m_settingsButton->setIcon(Icons::get("settings", theme.text, theme.amber, 18));
        m_themeButton->setText(ThemeManager::instance().isDark() ? "☾ Dark" : "☀ Light");
    });
    auto* fullScreen = new QShortcut(QKeySequence(Qt::Key_F11), this);            // F11: toggle full screen
    connect(fullScreen, &QShortcut::activated, this, [this] { isFullScreen() ? showMaximized() : showFullScreen(); });
    installShortcuts();
}

void MainWindow::installShortcuts() {
    const auto add = [this](const QKeySequence& key, auto slot) {
        auto* shortcut = new QShortcut(key, this);
        connect(shortcut, &QShortcut::activated, this, slot);
        m_shortcutKeys << key.toString(QKeySequence::NativeText);
    };
    add(QKeySequence(QKeySequence::Save), [this] {                                           // Ctrl+S: write the .phy session
        if (m_ctx->saveSession()) showMessage(QString(" ") + m_ctx->sessionFile);
    });
    add(QKeySequence(QKeySequence::Print), [this] { openReportPage(); });                     // Ctrl+P: the PDF report mode on Export
    add(QKeySequence(Qt::CTRL | Qt::Key_Return), [this] { triggerPrimaryAction(); });
    add(QKeySequence(Qt::CTRL | Qt::Key_Enter), [this] { triggerPrimaryAction(); });    // numeric keypad
    for (int i = 1; i <= 9; ++i)                                              // Ctrl+1..9: the first nine pages
        add(QKeySequence(Qt::CTRL | static_cast<Qt::Key>(Qt::Key_0 + i)), [this, i] { setCurrentPage(i - 1); });
    add(QKeySequence(Qt::CTRL | Qt::Key_Tab), [this] {                        // Ctrl+Tab: next page
        setCurrentPage((currentPage() + 1) % pageCount());
    });
}

void MainWindow::triggerPrimaryAction() {
    QWidget* page = m_stack->currentWidget();
    if (!page) return;
    for (QPushButton* b : page->findChildren<QPushButton*>()) {
        if (!b->isVisibleTo(page) || !b->isEnabled()) continue;
        const QString text = b->text();
        if (b->property("primaryAction").toBool() ||
            text == LanguageManager::instance().text("Solve") ||
            text == LanguageManager::instance().text("Evaluate")) { b->click(); return; }
    }
}

void MainWindow::openReportPage() {
    for (int i = 0; i < m_stack->count(); ++i) {
        if (auto* exportPage = qobject_cast<ExportPage*>(m_stack->widget(i))) {
            exportPage->showPdfReport();
            setCurrentPage(i);
            return;
        }
    }
}

QString MainWindow::statusLeftText() const { return m_statusLeft ? m_statusLeft->text() : QString(); }

bool MainWindow::writeDiagnosticReport(const QString& path) const {
    QStringList lines{
        QStringLiteral("PHY104 Optical Assistant diagnostic report"),
        QStringLiteral("Generated (UTC): %1").arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODate)),
        QStringLiteral("Application version: %1").arg(QCoreApplication::applicationVersion()),
        QStringLiteral("Qt version: %1").arg(QString::fromLatin1(qVersion())),
        QStringLiteral("Operating system: %1 (%2 %3)").arg(QSysInfo::prettyProductName(),
            QSysInfo::kernelType(), QSysInfo::kernelVersion()),
        QStringLiteral("CPU architecture: %1").arg(QSysInfo::currentCpuArchitecture()),
        QStringLiteral("Locale: %1").arg(QLocale().name()),
        QStringLiteral("Interface language: %1").arg(LanguageManager::instance().isArabic() ? "Arabic" : "English"),
        QStringLiteral("Theme: %1").arg(ThemeManager::instance().isDark() ? "Dark" : "Light"),
        QStringLiteral("Current page: %1").arg(pageName(currentPage())),
        QStringLiteral(".phy session schema: %1").arg(kCurrentSessionFormatVersion),
        QStringLiteral("Saved calculation count: %1").arg(m_ctx ? m_ctx->log.savedCalculations() : 0),
        QStringLiteral("Privacy: this report excludes notes, experiment inputs, and filesystem paths.")
    };
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    const QByteArray contents = (lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8();
    return file.write(contents) == contents.size() && file.commit();
}

void MainWindow::saveDiagnosticReport() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString path = QFileDialog::getSaveFileName(this, "Save diagnostic report",
        QDir(base).filePath("PHY104-diagnostic.txt"), "Text files (*.txt)");
    if (path.isEmpty()) return;
    showMessage(writeDiagnosticReport(path) ? "Diagnostic report saved." : "Could not save diagnostic report.");
}

QString MainWindow::pageName(int index) const {
    for (const NavEntry& entry : m_nav)
        if (entry.page == index)
            if (const auto* button = static_cast<const NavButton*>(entry.button)) return button->title();
    return {};
}

void MainWindow::addActivity(const QString& action, const QString& detail) {
    if (!m_activityLog) return;
    m_activityEntries.insert(m_activityEntries.begin(), {action, detail, QTime::currentTime().toString("HH:mm")});
    if (m_activityEntries.size() > 3) m_activityEntries.resize(3);
    refreshActivityLog();
}

void MainWindow::refreshActivityLog() {
    if (!m_activityLog) return;
    m_activityLog->clear();
    for (const ActivityEntry& entry : m_activityEntries) {
        QString text = LanguageManager::instance().text(entry.action);
        if (!entry.detail.isEmpty()) text += QString(" ") + LanguageManager::instance().text(entry.detail);
        auto* item = new QListWidgetItem(entry.time + QString(" ") + text);
        item->setToolTip(item->text());
        m_activityLog->addItem(item);
    }
}

void MainWindow::refreshStatus() {
    BasePage::StatusInfo info;
    if (auto* page = qobject_cast<BasePage*>(m_stack->currentWidget())) info = page->statusInfo();
    if (!m_statusLeft || !m_statusMid || !m_statusRight) return;
    m_statusLeft->setText(m_transient.isEmpty()
        ? LanguageManager::instance().text(info.left)
        : LanguageManager::instance().text(m_transient));
    m_statusMid->setText(LanguageManager::instance().text(info.mid));
    m_statusRight->setText(LanguageManager::instance().text(info.right));
    for (QLabel* label : {m_statusLeft, m_statusMid, m_statusRight}) {
        label->setProperty("error", info.error);
        label->style()->unpolish(label);
        label->style()->polish(label);
    }
}

void MainWindow::showMessage(const QString& text) {
    m_transient = text;
    m_messageTimer->start();
    refreshStatus();
}

int MainWindow::pageCount() const { return m_stack->count(); }
int MainWindow::currentPage() const { return m_stack->currentIndex(); }
QWidget* MainWindow::page(int index) const { return m_stack->widget(index); }
int MainWindow::indexOf(QWidget* page) const { return m_stack->indexOf(page); }

QList<QPushButton*> MainWindow::navButtons() const {
    QList<QPushButton*> out;
    for (const NavEntry& e : m_nav) out << e.button;
    return out;
}

int MainWindow::addPage(const QString& title, const QString& icon, QWidget* page) {
    const int index = m_stack->addWidget(page);
    if (auto* base = qobject_cast<BasePage*>(page))
        connect(base, &BasePage::stateChanged, this, [this] { refreshStatus(); });
    addNavButton(title, icon, index);
    return index;
}

void MainWindow::addNavAlias(const QString& title, const QString& icon, int pageIndex) {
    addNavButton(title, icon, pageIndex);
}

void MainWindow::hideNavEntry(const QString& title) {
    for (const NavEntry& entry : m_nav) {
        if (entry.button->accessibleName() == title) {
            entry.button->hide();
            return;
        }
    }
}

void MainWindow::addNavButton(const QString& title, const QString& icon, int pageIndex) {
    const bool wraps = title.contains(" (") && title.size() > 22;
    auto* b = new NavButton(title, icon);
    b->setObjectName("navItem");
    if (wraps) b->setMinimumHeight(qRound(48 * ThemeManager::uiScaleFactor()));
    m_navGroup->addButton(b);
    m_pages->addWidget(b);
    m_nav.push_back({b, icon, pageIndex});
    b->setTabNavigator([this, b](bool backwards) {
        const auto current = std::find_if(m_nav.begin(), m_nav.end(), [b](const NavEntry& entry) { return entry.button == b; });
        if (current == m_nav.end() || m_nav.empty()) return;
        const int count = static_cast<int>(m_nav.size());
        const int start = static_cast<int>(std::distance(m_nav.begin(), current));
        for (int step = 1; step <= count; ++step) {
            int index = (start + (backwards ? -step : step)) % count;
            if (index < 0) index += count;
            QPushButton* candidate = m_nav[static_cast<std::size_t>(index)].button;
            if (candidate->isHidden() || !candidate->isEnabled()) continue;
            candidate->setFocus(Qt::TabFocusReason);
            return;
        }
    });
    if (m_nav.size() > 1)
        QWidget::setTabOrder(m_nav[m_nav.size() - 2].button, b); // keep keyboard traversal within the visible sidebar sequence
    connect(b, &QPushButton::clicked, this, [this, pageIndex] { setCurrentPage(pageIndex); });
    if (m_nav.size() == 1) b->setChecked(true);
}

void MainWindow::setCurrentPage(int index) {
    if (index < 0 || index >= m_stack->count()) return;
    const bool changed = index != m_stack->currentIndex();
    m_stack->setCurrentIndex(index);
    m_diagnosticsButton->setVisible(qobject_cast<ExportPage*>(m_stack->widget(index)) != nullptr);
    for (const NavEntry& e : m_nav)
        if (e.page == index) { e.button->setChecked(true); break; }
    // Restore this page's saved field values the first time it becomes visible.
    if (changed) {
        addActivity("Opened", pageName(index));
        if (auto* page = qobject_cast<ExperimentBase*>(m_stack->widget(index))) {
            QSettings settings(QStringLiteral("PHY104"), QStringLiteral("PHY104OpticalAssistant"));
            if (!page->stateRestored()) page->restoreState(settings);
        }
    }
}

void MainWindow::refreshIcons() {
    for (const NavEntry& e : m_nav) e.button->update();
}

void MainWindow::refreshLanguageButton() {
    if (!m_languageButton) return;
    const bool arabic = LanguageManager::instance().isArabic();
    m_languageButton->setText(arabic ? "English" : "العربية");
    m_languageButton->setToolTip(arabic ? "التبديل إلى الإنجليزية" : "Switch the interface to Arabic");
    m_languageButton->setAccessibleName(arabic ? "التبديل إلى الإنجليزية" : "Switch to Arabic");
}

void MainWindow::restoreLastPage() {
    QSettings settings(QStringLiteral("PHY104"), QStringLiteral("PHY104OpticalAssistant"));
    const int last = settings.value(QStringLiteral("ui/lastPage"), 0).toInt();
    if (last >= 0 && last < m_stack->count()) setCurrentPage(last);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    QSettings settings(QStringLiteral("PHY104"), QStringLiteral("PHY104OpticalAssistant"));
    settings.setValue(QStringLiteral("ui/lastPage"), m_stack->currentIndex());
    // Persist every experiment page's bound field values so they survive a restart.
    for (int i = 0; i < m_stack->count(); ++i) {
        if (auto* page = qobject_cast<ExperimentBase*>(m_stack->widget(i)))
            page->saveState(settings);
    }
    QMainWindow::closeEvent(event);
}

} // namespace phy104
