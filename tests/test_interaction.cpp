// Drives the REAL application with simulated mouse clicks and key presses (QtTest) and checks
// that every control does something. This is the regression test for "a button does not work".
#include "App.h"
#include "FieldIds.h"
#include "DataExport.h"
#include "ui/Accessibility.h"
#include "ui/Busy.h"
#include "ui/AppContext.h"
#include "ui/Components.h"
#include "ui/DashboardPage.h"
#include "ui/DiagramsPage.h"
#include "ui/ExperimentPages.h"
#include "ui/GraphingPage.h"
#include "ui/MainWindow.h"
#include "ui/SoundManager.h"
#include "ui/EquationLabPage.h"
#include "ui/ExperimentBase.h"
#include "ui/ExportPage.h"
#include "ui/GraphingPage.h"
#include "ui/ExportService.h"
#include "ui/RecentExportPanel.h"
#include "ui/MarkdownHighlighter.h"
#include "ui/LatexRenderer.h"
#include "ui/ModelExperimentPages.h"
#include "ui/NourElAin.h"
#include "ui/ScientificKeyboard.h"
#include "ui/MarkdownWorkspace.h"
#include "ui/MathSolverPage.h"
#include "ui/NourElAin.h"
#include "ui/NotesPage.h"
#include "ui/OpticsCanvases.h"
#include "ui/Plots.h"
#include "ui/ReportPage.h"
#include "ui/SolverPage.h"
#include "ui/StudyHubPage.h"
#include "ui/ThickLensPage.h"
#include "ThickLens.h"
#include "ui/SvgDiagramView.h"
#include "version.h"
#include "SqliteContent.h"
#include "data/BundledContent.h"
#include "ui/ThemeManager.h"
#include "ui/LanguageManager.h"
#include "ui/VirtualKeyboard.h"
#include "Preferences.h"
#include "SqliteSettings.h"
#include "ExperimentStateKeys.h"

#include <QAbstractAnimation>
#include <QAbstractItemModel>
#include <QApplication>
#include <QBoxLayout>
#include <QGuiApplication>
#include <QAccessible>
#include <QAction>
#include <QBoxLayout>
#include <QColor>
#include <QCheckBox>
#include <QDate>
#include <QComboBox>
#include <QElapsedTimer>
#include <QImage>
#include <QHash>
#include <QHeaderView>
#include <QIcon>
#include <QMetaType>
#include <QStringList>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QKeySequence>
#include <QLayoutItem>
#include <QSignalSpy>
#include <QRegularExpression>
#include <QPalette>
#include <QPainter>
#include <QTextBlock>
#include <QTextLayout>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QUrl>
#include <QUuid>
#include <QSplitter>
#include <QSizePolicy>
#include <QSlider>
#include <QScrollBar>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QScrollArea>
#include <QSet>
#include <QPlainTextEdit>
#include <QPainter>
#include <QPixmap>
#include <QPoint>
#include <QPropertyAnimation>
#include <QPointF>
#include <QRawFont>
#include <QRect>
#include <QPushButton>
#include <QStandardPaths>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QVBoxLayout>
#include <QDialog>
#include <QTest>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextOption>
#include <QTextBrowser>
#include <QTextEdit>
#include <QTabWidget>
#include <QTextFragment>
#include <QTextImageFormat>
#include <QTextList>
#include <QTextStream>
#include <QToolButton>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <tuple>
#include <utility>
#include <vector>

using namespace phy104;

namespace {

QPushButton* findButton(QWidget* root, const QString& text) {
    for (auto* b : root->findChildren<QPushButton*>())
        if (b->text().trimmed() == text && b->isVisibleTo(root->window())) return b;
    return nullptr;
}

QPushButton* findControl(QWidget* root, const QString& id) {
    for (auto* button : root->findChildren<QPushButton*>())
        if (button->property("controlId").toString() == id && button->isVisibleTo(root->window())) return button;
    return nullptr;
}

void click(QWidget* w) {
    QVERIFY2(w, "widget to click not found");
    QVERIFY2(w->isVisibleTo(w->window()), qPrintable(w->metaObject()->className() + QString(" is not visible")));
    QVERIFY2(w->isEnabled(), qPrintable(w->metaObject()->className() + QString(" is disabled")));
    QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, w->rect().center());
}

int soundRequestCount(const QSignalSpy& requests, SoundManager::SoundId id) {
    return static_cast<int>(std::count_if(requests.cbegin(), requests.cend(), [id](const QList<QVariant>& arguments) {
        return !arguments.isEmpty() && arguments.front().toInt() == static_cast<int>(id);
    }));
}

bool soundRequestPresent(const QSignalSpy& requests, SoundManager::SoundId id) {
    return soundRequestCount(requests, id) > 0;
}

int expandVisibleResultDetails(QWidget* root) {
    int expanded = 0;
    for (QToolButton* button : root->findChildren<QToolButton*>("resultDetailsToggle")) {
        if (!button->isVisibleTo(root->window()) || button->isChecked()) continue;
        QTest::mouseClick(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
        ++expanded;
    }
    QApplication::processEvents();
    return expanded;
}

/// Types text like a keyboard does, including characters outside Latin-1 (QTest::keyClicks cannot send θ or ₁).
void typeText(QWidget* w, const QString& text) {
    for (const QChar ch : text) {
        if (ch == QLatin1Char('\n')) QTest::keyClick(w, Qt::Key_Return);
        else if (ch == QLatin1Char('\t')) QTest::keyClick(w, Qt::Key_Tab);
        else if (ch.unicode() < 128) QTest::keyClick(w, ch.toLatin1());
        else QTest::sendKeyEvent(QTest::Click, w, Qt::Key_unknown, QString(ch), Qt::NoModifier);
    }
}

/// Click into the field, replace its text by typing (no Enter!).
void typeInto(UnitField* f, const QString& text) {
    QTest::mouseClick(f->edit(), Qt::LeftButton);
    f->edit()->selectAll();
    QTest::keyClicks(f->edit(), text);
}

QStringList allLabelTexts(QWidget* root) {
    QApplication::processEvents();                              // newly created labels are shown by the event loop
    QStringList out;
    for (auto* l : root->findChildren<QLabel*>()) if (l->isVisibleTo(root->window())) out << l->text();
    return out;
}

QString bigValue(QWidget* page, int index = 0) {
    QApplication::processEvents();
    QList<QLabel*> bigs;
    for (auto* l : page->findChildren<QLabel*>("lcdBig")) if (l->isVisibleTo(page->window())) bigs << l;
    return index < bigs.size() ? bigs[index]->text() : QString();
}

bool waitForBigValue(QWidget* page, const QString& expected, int timeoutMs = 1500) {
    QElapsedTimer timer;
    timer.start();
    do {
        QApplication::processEvents();
        if (bigValue(page) == expected) return true;
        QTest::qWait(10);
    } while (timer.elapsed() < timeoutMs);
    return bigValue(page) == expected;
}

QString modelPageState(QWidget* page) {
    QStringList fields;
    for (UnitField* field : page->findChildren<UnitField*>()) {
        bool ok = false;
        const double value = field->value(&ok);
        fields << QStringLiteral("%1=%2 (ok=%3, value=%4)")
                      .arg(field->property("fieldId").toString(), field->text())
                      .arg(ok).arg(value, 0, 'g', 8);
    }
    const auto* tabs = page->findChild<ModeTabs*>();
    bool calculateEnabled = true;
    for (QPushButton* button : page->findChildren<QPushButton*>())
        if (button->property("controlId").toString() == QLatin1String("calculate")) calculateEnabled = button->isEnabled();
    return QStringLiteral("tab=%1 calculateEnabled=%2 fields=[%3]")
        .arg(tabs ? tabs->current() : -1).arg(calculateEnabled)
        .arg(fields.join(QStringLiteral("; ")));
}

/// The real tab buttons inside a ModeTabs strip (objectName "modeTab").
QPushButton* modeTab(QWidget* page, const QString& label) {
    for (auto* b : page->findChildren<QPushButton*>(QStringLiteral("modeTab")))
        if (b->text() == label) return b;
    return nullptr;
}

QComboBox* comboWith(QWidget* page, const QString& itemText) {
    for (auto* c : page->findChildren<QComboBox*>())
        for (int i = 0; i < c->count(); ++i)
            if (c->itemText(i) == itemText) return c;
    return nullptr;
}

/// Picks an item the way the pages listen to it: `activated` is only emitted for user choices.
void chooseItem(QComboBox* c, int index) {
    QVERIFY2(c, "combo not found");
    c->setCurrentIndex(index);
    c->activated(index);
}

} // namespace

/// What one pass over the interface in Arabic says about the catalog.
struct CatalogWalk {
    QSet<QString> usedKeys;      // catalog keys the interface looked up
    QSet<QString> fallbackOnly;  // strings the catalog lacks that the word-level fallback still translates
    QSet<QString> untranslated;  // strings the catalog lacks that stay English
};

class InteractionTest : public QObject {
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_tmp;
    std::unique_ptr<App> m_app;

    QString sessionFile() const { return m_tmp->path() + "/session.phy"; }
    QString databaseFile() const { return m_tmp->path() + "/user_data.sqlite3"; }
    MainWindow& win() { return m_app->window(); }
    void go(int page) { win().setCurrentPage(page); QApplication::processEvents(); }
    int idx(QWidget* w) { return win().indexOf(w); }
    void goTo(QWidget* w) { go(idx(w)); }
    void chooseLanguage(UiLanguage language) {
        QToolButton* settings = win().settingsButton();
        QMenu* menu = settings ? settings->menu() : nullptr;
        QMenu* languageMenu = menu ? menu->findChild<QMenu*>(QStringLiteral("settingsLanguageMenu")) : nullptr;
        const QString target = language == UiLanguage::Arabic ? QStringLiteral("ar") : QStringLiteral("en");
        if (!languageMenu) return;
        for (QAction* action : languageMenu->actions()) {
            if (action->data().toString() == target) {
                action->trigger();
                QApplication::processEvents();
                return;
            }
        }
    }
    void toggleLanguage() {
        chooseLanguage(LanguageManager::instance().isArabic() ? UiLanguage::English : UiLanguage::Arabic);
    }

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        LanguageManager::instance().setLanguage(UiLanguage::English);
        QGuiApplication::setLayoutDirection(Qt::RightToLeft); // emulate an Arabic OS locale
        LanguageManager::instance().install(*qApp);
        QCOMPARE(QGuiApplication::layoutDirection(), Qt::LeftToRight);
        ThemeManager::loadFonts();
    }
    void init() {
        m_tmp = std::make_unique<QTemporaryDir>();
        QVERIFY2(m_tmp->isValid(), "could not create an isolated interaction-test directory");
        SqliteSettings::setDatabasePath(databaseFile());
        // The one-time import of the legacy preferences must not read the user's own store (the
        // registry on Windows, ~/.qttest on Unix): give it an empty file inside the test directory.
        SqliteSettings::setLegacySettingsPath(m_tmp->filePath(QStringLiteral("legacy-preferences.ini")));
        LanguageManager::instance().setLanguage(UiLanguage::English);
        ThemeManager::setUiScaleMode(QStringLiteral("auto"));
        // No theme call here: App applies it once it has registered the bundled catalog, which is
        // the only point where the id can resolve. Applying one earlier is a silent no-op.
        m_app = std::make_unique<App>(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});
        win().resize(1280, 800);
        win().show();
        QVERIFY(QTest::qWaitForWindowExposed(&win()));
    }
    void cleanup() {
        m_app.reset();
        SqliteSettings::close();   // release the shared preferences connection before the directory is removed
        SqliteSettings::setDatabasePath(QString());
        SqliteSettings::setLegacySettingsPath(QString());
        m_tmp.reset();
    }
    void cleanupTestCase() { m_app.reset(); }

    void experimentModeToggleAndVisualizationStateSurviveLeavingAndReopeningPages() {
        goTo(m_app->wave);
        auto* tabs = m_app->wave->findChild<ModeTabs*>(QStringLiteral("waveModeTabs"));
        auto* envelope = m_app->wave->findChild<QCheckBox*>(QStringLiteral("showEnvelopeToggle"));
        auto* source = comboWith(m_app->wave, QStringLiteral("Custom λ"));
        auto* labMode = m_app->wave->findChild<QComboBox*>(QStringLiteral("doubleSlitLabMode"));
        auto* inferenceTarget = m_app->wave->findChild<QComboBox*>(QStringLiteral("doubleSlitInferenceTarget"));
        QVERIFY(tabs && envelope && source && labMode && inferenceTarget && source->count() > 1);
        source->setCurrentIndex(source->count() - 1);
        labMode->setCurrentIndex(1);
        inferenceTarget->setCurrentIndex(2);
        auto* wavefronts = modeTab(m_app->wave, QStringLiteral("Wavefronts"));
        QVERIFY(wavefronts);
        if (!envelope->isChecked()) click(envelope);
        click(wavefronts);
        QCOMPARE(tabs->current(), 1);
        QVERIFY(envelope->isChecked());

        goTo(m_app->michelson);
        auto* fringeZoom = m_app->michelson->findChild<ToggleBar*>(QStringLiteral("michelsonFringeZoom"));
        QVERIFY(fringeZoom);
        // The control panel stretches the toggle horizontally, while QCheckBox's native hit area
        // covers its visible track and label. Click the track itself rather than the blank trailing
        // area at the midpoint of a wide row.
        if (!fringeZoom->isChecked())
            QTest::mouseClick(fringeZoom, Qt::LeftButton, Qt::NoModifier,
                              QPoint(10, fringeZoom->height() / 2));
        QCOMPARE(fringeZoom->focusPolicy(), Qt::StrongFocus);
        fringeZoom->setFocus(Qt::OtherFocusReason);
        QVERIFY(fringeZoom->hasFocus());
        QTest::keyClick(fringeZoom, Qt::Key_Space);
        QVERIFY(!fringeZoom->isChecked());
        QTest::keyClick(fringeZoom, Qt::Key_Space);
        QVERIFY(fringeZoom->isChecked());

        goTo(m_app->refraction); // leaving saves the current experiment state
        goTo(m_app->wave);
        m_app.reset();
        m_app = std::make_unique<App>(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});
        win().resize(1280, 800);
        win().show();
        QVERIFY(QTest::qWaitForWindowExposed(&win()));
        goTo(m_app->wave);
        tabs = m_app->wave->findChild<ModeTabs*>(QStringLiteral("waveModeTabs"));
        envelope = m_app->wave->findChild<QCheckBox*>(QStringLiteral("showEnvelopeToggle"));
        source = comboWith(m_app->wave, QStringLiteral("Custom λ"));
        labMode = m_app->wave->findChild<QComboBox*>(QStringLiteral("doubleSlitLabMode"));
        inferenceTarget = m_app->wave->findChild<QComboBox*>(QStringLiteral("doubleSlitInferenceTarget"));
        QVERIFY(tabs && envelope && source && labMode && inferenceTarget);
        QCOMPARE(tabs->current(), 1);
        QVERIFY(envelope->isChecked());
        QCOMPARE(source->currentIndex(), source->count() - 1);
        QCOMPARE(labMode->currentIndex(), 1);
        QCOMPARE(inferenceTarget->currentIndex(), 2);

        goTo(m_app->michelson);
        fringeZoom = m_app->michelson->findChild<ToggleBar*>(QStringLiteral("michelsonFringeZoom"));
        QVERIFY(fringeZoom);
        QTRY_VERIFY_WITH_TIMEOUT(fringeZoom->isChecked(), 1000);

        goTo(m_app->refraction);
        // The Refraction visualization tabs are gone (the chart lives in Graphing Tools):
        // no diagram/chart selection is persisted any more.
        QVERIFY(!m_app->refraction->findChild<QTabWidget*>(QStringLiteral("refractionVisualizationTabs")));
    }

    void experimentControlsCarryUniquePersistentStateKeys() {
        // Every mode strip, user-selectable keyed tab, combo, check box and slider of an experiment
        // page carries its own persistentStateKey: control/<type>/<key>, never a name or a position.
        const QList<ExperimentBase*> pages{m_app->refraction, m_app->lenses, m_app->prisms, m_app->wave,
            m_app->polarization, m_app->brewster, m_app->singleSlit, m_app->grating, m_app->thinFilm, m_app->michelson,
            m_app->newton, m_app->thickLens};
        QCOMPARE(pages.size(), 12);
        int keyed = 0;
        for (ExperimentBase* page : pages) {
            QSet<QString> keys;
            for (QWidget* widget : page->findChildren<QWidget*>()) {
                QString type;
                if (qobject_cast<ModeTabs*>(widget)) type = QStringLiteral("mode");
                else if (qobject_cast<QTabWidget*>(widget)) {
                    // Responsive page tabs are layout scaffolding. Only an explicitly keyed tab
                    // widget represents a user selection that should survive a page restart.
                    if (widget->property("persistentStateKey").toString().trimmed().isEmpty()) continue;
                    type = QStringLiteral("tab");
                }
                else if (qobject_cast<QComboBox*>(widget)) type = QStringLiteral("combo");
                else if (qobject_cast<QCheckBox*>(widget)) type = QStringLiteral("check");
                else if (qobject_cast<QSlider*>(widget)) {
                    // A slider inside a UnitField is that field's second way of setting the value,
                    // not a control of its own: the field is persisted under its binding id, and the
                    // handle simply follows it. Only a page-level slider needs a key of its own.
                    if (qobject_cast<UnitField*>(widget->parentWidget())) continue;
                    type = QStringLiteral("slider");
                }
                else continue;
                const QString id = widget->property("persistentStateKey").toString().trimmed();
                QVERIFY2(!id.isEmpty(), qPrintable(QStringLiteral("%1: a %2 control has no persistentStateKey")
                                                       .arg(page->experimentName(), type)));
                const QString key = type + QLatin1Char('/') + id;
                QVERIFY2(!keys.contains(key), qPrintable(QStringLiteral("%1: two %2 controls share the key \"%3\"")
                                                             .arg(page->experimentName(), type, id)));
                keys.insert(key);
                ++keyed;
            }
        }
        QVERIFY2(keyed >= 40, qPrintable(QStringLiteral("only %1 keyed controls were found").arg(keyed)));
        // the keys the round-trip test above relies on
        QCOMPARE(m_app->wave->findChild<ModeTabs*>(QStringLiteral("waveModeTabs"))->property("persistentStateKey").toString(),
                 QStringLiteral("View"));
        QCOMPARE(m_app->wave->findChild<QCheckBox*>(QStringLiteral("showEnvelopeToggle"))->property("persistentStateKey").toString(),
                 QStringLiteral("Show diffraction envelope"));
        QCOMPARE(comboWith(m_app->wave, QStringLiteral("Custom λ"))->property("persistentStateKey").toString(),
                 QStringLiteral("Light source · λ preset"));
    }

    void experimentPagesShareTheSameControlComponents() {
        const QList<ExperimentBase*> pages{m_app->refraction, m_app->lenses, m_app->prisms, m_app->wave,
            m_app->polarization, m_app->brewster, m_app->singleSlit, m_app->grating, m_app->thinFilm, m_app->michelson,
            m_app->newton, m_app->thickLens};
        for (ExperimentBase* page : pages) {
            bool foundControls = false;
            for (Panel* panel : page->findChildren<Panel*>()) {
                auto* title = panel->findChild<QLabel*>(QStringLiteral("panelTitle"));
                if (!title || title->text() != QStringLiteral("Experiment controls")) continue;
                foundControls = true;
                QVERIFY2(panel->property("experimentControlsPanel").toBool(),
                         qPrintable(page->experimentName() + QStringLiteral(" bypasses the shared controls-panel setup")));
                QCOMPARE(panel->objectName(), QStringLiteral("panel"));
                QCOMPARE(panel->body()->spacing(), ThemeManager::space(UiSpace::Comfortable));
                QScrollArea* scroll = nullptr;
                for (QScrollArea* candidate : panel->findChildren<QScrollArea*>())
                    if (candidate->property("experimentControlsScroll").toBool()) scroll = candidate;
                auto* footer = panel->findChild<QFrame*>(QStringLiteral("experimentActionFooter"));
                QVERIFY2(scroll && footer, qPrintable(page->experimentName() + QStringLiteral(" has no shared controls scroll/footer")));
                QVERIFY(!scroll->widget()->isAncestorOf(footer));
                bool hasCalculate = false;
                for (QPushButton* button : footer->findChildren<QPushButton*>())
                    hasCalculate |= button->property("controlId").toString() == QStringLiteral("calculate");
                QVERIFY(hasCalculate);
                QVERIFY(footer->findChild<QPushButton*>(QStringLiteral("sendToNotes")));
            }
            QVERIFY2(foundControls, qPrintable(page->experimentName() + QStringLiteral(" has no Experiment controls panel")));

            for (ModeTabs* tabs : page->findChildren<ModeTabs*>()) {
                QVERIFY2(tabs->property("segmentedControl").toBool(),
                         qPrintable(page->experimentName() + QStringLiteral(" has an unsegmented mode selector")));
                QVERIFY(tabs->layout());
                QCOMPARE(tabs->layout()->spacing(), ThemeManager::space(UiSpace::Micro));
            }
            for (QCheckBox* option : page->findChildren<QCheckBox*>()) {
                QVERIFY2(option->property("compactOption").toBool(),
                         qPrintable(page->experimentName() + QStringLiteral(" has a checkbox outside the shared diagram-options component")));
                auto* toggle = qobject_cast<ToggleBar*>(option);
                QVERIFY2(toggle, qPrintable(page->experimentName() + QStringLiteral(" has a native checkbox instead of the shared toggle bar")));
                QCOMPARE(toggle->focusPolicy(), Qt::StrongFocus);
                QVERIFY(toggle->sizeHint().height() >= ThemeManager::scaled(28));
            }
            for (QToolButton* foldout : page->findChildren<QToolButton*>()) {
                if (foldout->objectName() != QStringLiteral("experimentFoldout") &&
                    foldout->objectName() != QStringLiteral("uncertaintyToggle")) continue;
                QVERIFY(foldout->property("foldoutControl").toBool());
                QCOMPARE(foldout->arrowType(), foldout->isChecked() ? Qt::DownArrow : Qt::RightArrow);
            }
        }
    }

    /// The dynamic experiment-state keys (docs/SQLITE_MIGRATION_PLAN.md, item 6): the inventory in
    /// tests/experiment_state_keys.txt is what the pages persist, it does not depend on the
    /// interface language, and the pages write exactly these keys into the SQLite preferences.
    void experimentStateKeysMatchTheInventory() {
        QStringList problems;
        const auto collect = [this, &problems] {
            QVector<ExperimentStateKeys::Entry> entries;
            const QList<ExperimentBase*> pages{m_app->refraction, m_app->lenses, m_app->prisms, m_app->wave,
                m_app->polarization, m_app->brewster, m_app->singleSlit, m_app->grating, m_app->thinFilm, m_app->michelson,
                m_app->newton, m_app->thickLens};
            if (pages.size() != 12) problems << QStringLiteral("the app has %1 experiment pages, not 12").arg(pages.size());
            for (ExperimentBase* page : pages) {
                const QStringList keys = page->stateKeys();
                QSet<QString> seen;
                for (const QString& key : keys) {
                    if (key.isEmpty() || key != key.trimmed() || key.contains(QLatin1Char('\t')) || key.contains(QLatin1Char('\n')))
                        problems << QStringLiteral("%1: malformed key \"%2\"").arg(page->experimentName(), key);
                    if (seen.contains(key))
                        problems << QStringLiteral("%1: the key \"%2\" is used twice").arg(page->experimentName(), key);
                    seen.insert(key);
                }
                if (!seen.contains(QStringLiteral("stateVersion")))
                    problems << QStringLiteral("%1: stateVersion is missing").arg(page->experimentName());
                QStringList sorted = keys;
                sorted.sort();
                const QString owner = ExperimentStateKeys::ownerOf(page->metaObject());
                for (const QString& key : sorted)
                    entries.push_back({page->experimentName(), key, ExperimentStateKeys::typeOf(key), owner});
            }
            return entries;
        };

        const QVector<ExperimentStateKeys::Entry> english = collect();
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
        QVERIFY2(english.size() >= 100, qPrintable(QStringLiteral("only %1 experiment-state keys were found").arg(english.size())));

        const QString dump = qEnvironmentVariable("PHY104_STATE_KEYS_DUMP");
        if (!dump.isEmpty()) {
            QString error;
            const bool written = ExperimentStateKeys::write(dump, english, &error);
            QVERIFY2(written, qPrintable(error));
            QSKIP(qPrintable(QStringLiteral("inventory written to %1").arg(dump)));
        }

        const QString path = QStringLiteral(SOURCE_DIR) + QStringLiteral("/tests/experiment_state_keys.txt");
        QString error;
        const QVector<ExperimentStateKeys::Entry> listed = ExperimentStateKeys::read(path, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QSet<QString> live, file;
        for (const auto& entry : english) live.insert(entry.line());
        for (const auto& entry : listed) file.insert(entry.line());
        QStringList added, removed;
        for (const QString& line : live) if (!file.contains(line)) added << line;
        for (const QString& line : file) if (!live.contains(line)) removed << line;
        added.sort();
        removed.sort();
        QVERIFY2(added.isEmpty() && removed.isEmpty(), qPrintable(QStringLiteral(
                     "tests/experiment_state_keys.txt is not what the pages persist: %1 key(s) added, %2 removed.\n"
                     "  added:   %3\n  removed: %4\n"
                     "Regenerate the file with PHY104_STATE_KEYS_DUMP=tests/experiment_state_keys.txt")
                     .arg(added.size()).arg(removed.size())
                     .arg(added.join(QStringLiteral("\n           ")), removed.join(QStringLiteral("\n           ")))));
        QCOMPARE(listed.size(), english.size());
        for (int i = 0; i < listed.size(); ++i)
            QVERIFY2(listed[i] == english[i], qPrintable(QStringLiteral(
                         "tests/experiment_state_keys.txt line %1 is not in the canonical order (pages in sidebar order, keys sorted) or names the wrong owner; regenerate the file\n"
                         "  file: %2  (owned by %3)\n  page: %4  (owned by %5)")
                         .arg(i + 1)
                         .arg(listed[i].line(), listed[i].owner)
                         .arg(english[i].line(), english[i].owner)));

        // The keys never depend on the interface language: not for the running window, and not for
        // a window that is created while Arabic is active.
        chooseLanguage(UiLanguage::Arabic);
        QApplication::processEvents();
        QVERIFY(LanguageManager::instance().isArabic());
        const QVector<ExperimentStateKeys::Entry> arabic = collect();
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
        QVERIFY2(arabic == english, "a page's persisted keys changed when the interface switched to Arabic");

        m_app.reset();
        m_app = std::make_unique<App>(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});
        win().resize(1280, 800);
        win().show();
        QVERIFY(QTest::qWaitForWindowExposed(&win()));
        const QVector<ExperimentStateKeys::Entry> rebuilt = collect();
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
        QVERIFY2(rebuilt == english, "a page's persisted keys changed when the window was created in Arabic");

        // What the pages really write: closing the window saves every experiment page, and the
        // preferences table then holds exactly the inventory under ui/experimentState.
        win().close();
        QApplication::processEvents();
        QSet<QString> stored;
        {
            const QString connectionName = QStringLiteral("state-keys-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
            bool readable = false;
            {
                QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
                database.setDatabaseName(databaseFile());
                if (database.open()) {
                    QSqlQuery query(database);
                    readable = query.exec(QStringLiteral("SELECT key FROM preferences WHERE key LIKE 'ui/experimentState/%'"));
                    while (readable && query.next()) stored.insert(query.value(0).toString());
                }
                database.close();
            }
            QSqlDatabase::removeDatabase(connectionName);
            QVERIFY2(readable, "the preferences of the test database cannot be read");
        }
        QSet<QString> expected;
        for (const auto& entry : english) expected.insert(entry.fullKey());
        QStringList missing, unexpected;
        for (const QString& key : expected) if (!stored.contains(key)) missing << key;
        for (const QString& key : stored) if (!expected.contains(key)) unexpected << key;
        missing.sort();
        unexpected.sort();
        QVERIFY2(missing.isEmpty() && unexpected.isEmpty(), qPrintable(QStringLiteral(
                     "the pages do not write exactly the inventory: %1 key(s) missing, %2 unexpected.\n"
                     "  missing:    %3\n  unexpected: %4")
                     .arg(missing.size()).arg(unexpected.size())
                     .arg(missing.join(QStringLiteral("\n              ")), unexpected.join(QStringLiteral("\n              ")))));
    }

    void positionalExperimentStateIsNotRestored() {
        // state written before persistentStateKey existed: positional control keys and no version
        const QString group = QStringLiteral("ui/experimentState/Wave Interference/");
        SqliteSettings legacy;
        legacy.setValue(group + QStringLiteral("control/mode/waveModeTabs/0"), 1);
        legacy.setValue(group + QStringLiteral("control/check/showEnvelopeToggle/0"), true);
        legacy.setValue(group + QStringLiteral("control/combo/Source preset/0"), 2);
        legacy.setValue(group + QStringLiteral("lambda"), 633.0);       // a bound field keeps its stable id
        QVERIFY(!legacy.value(group + QStringLiteral("stateVersion")).isValid());

        goTo(m_app->wave);
        auto* tabs = m_app->wave->findChild<ModeTabs*>(QStringLiteral("waveModeTabs"));
        auto* envelope = m_app->wave->findChild<QCheckBox*>(QStringLiteral("showEnvelopeToggle"));
        QComboBox* source = nullptr;
        for (QComboBox* combo : m_app->wave->findChildren<QComboBox*>())
            if (combo->property("persistentStateKey").toString() == QStringLiteral("Light source · λ preset"))
                source = combo;
        QVERIFY(tabs && envelope && source);
        QCOMPARE(tabs->current(), 0);                  // defaults: the positional keys are not read back
        QVERIFY(!envelope->isChecked());
        QCOMPARE(source->currentIndex(), 3);           // Green · 532 nm default
        UnitField* lambda = nullptr;
        for (UnitField* field : m_app->wave->findChildren<UnitField*>())
            if (field->property("accessibleNameSourceKey").toString() == QStringLiteral("Wavelength · λ")) lambda = field;
        QVERIFY(lambda);
        QCOMPARE(lambda->value(), 633.0);

        goTo(m_app->refraction);                       // leaving the page saves it with the current layout
        SqliteSettings saved;
        QCOMPARE(saved.value(group + QStringLiteral("stateVersion")).toInt(), ExperimentBase::kStateVersion);
        QCOMPARE(saved.value(group + QStringLiteral("control/mode/View")).toInt(), 0);
        QCOMPARE(saved.value(group + QStringLiteral("control/check/Show diffraction envelope")).toBool(), false);
        QCOMPARE(saved.value(group + QStringLiteral("control/combo/Light source · λ preset")).toInt(), 3);
    }

    void splitPolarizationPagesRestoreLegacyFieldsAndControls() {
        const QString legacyGroup = QStringLiteral("ui/experimentState/Polarization (Malus & Brewster)/");
        SqliteSettings legacy;
        legacy.setValue(legacyGroup + QStringLiteral("stateVersion"), ExperimentBase::kStateVersion);
        legacy.setValue(legacyGroup + QStringLiteral("I"), 82.0);
        legacy.setValue(legacyGroup + QStringLiteral("theta"), 37.0);
        legacy.setValue(legacyGroup + QStringLiteral("theta2Pol"), 21.0);
        legacy.setValue(legacyGroup + QStringLiteral("sigmaPolTheta"), 0.4);
        legacy.setValue(legacyGroup + QStringLiteral("control/combo/Incident beam"), 1);
        legacy.setValue(legacyGroup + QStringLiteral("control/mode/Mode"), 1); // no longer a page-local mode
        legacy.setValue(legacyGroup + QStringLiteral("n1"), 1.2);
        legacy.setValue(legacyGroup + QStringLiteral("n2"), 1.33);
        legacy.setValue(legacyGroup + QStringLiteral("thetaIPol"), 47.0);
        legacy.setValue(legacyGroup + QStringLiteral("sigmaPolN1"), 0.01);
        legacy.setValue(legacyGroup + QStringLiteral("sigmaPolN2"), 0.02);

        QCOMPARE(idx(m_app->polarization), 5);
        QCOMPARE(idx(m_app->brewster), 6);
        QCOMPARE(idx(m_app->singleSlit), 7);
        goTo(m_app->polarization);
        auto* intensity = m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::incidentIntensity));
        auto* analyzer = m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::relativeAngle));
        auto* middle = m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::polarMiddleAngle));
        auto* sigmaAngle = m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::sigmaPolarAngle));
        auto* beam = m_app->polarization->findChild<QComboBox*>();
        QVERIFY(intensity && analyzer && middle && sigmaAngle && beam);
        QCOMPARE(intensity->value(), 82.0);
        QCOMPARE(analyzer->value(), 37.0);
        QCOMPARE(middle->value(), 21.0);
        QCOMPARE(sigmaAngle->value(), 0.4);
        QCOMPARE(beam->currentIndex(), 1);

        goTo(m_app->brewster);
        auto* n1 = m_app->brewster->findChild<UnitField*>(QString::fromLatin1(FieldIds::refractiveIndex1));
        auto* n2 = m_app->brewster->findChild<UnitField*>(QString::fromLatin1(FieldIds::refractiveIndex2));
        auto* incidence = m_app->brewster->findChild<UnitField*>(QString::fromLatin1(FieldIds::polarIncidenceAngle));
        auto* sigmaN1 = m_app->brewster->findChild<UnitField*>(QString::fromLatin1(FieldIds::sigmaPolarIndex1));
        auto* sigmaN2 = m_app->brewster->findChild<UnitField*>(QString::fromLatin1(FieldIds::sigmaPolarIndex2));
        QVERIFY(n1 && n2 && incidence && sigmaN1 && sigmaN2);
        QCOMPARE(n1->value(), 1.2);
        QCOMPARE(n2->value(), 1.33);
        QCOMPARE(incidence->value(), 47.0);
        QCOMPARE(sigmaN1->value(), 0.01);
        QCOMPARE(sigmaN2->value(), 0.02);
        QVERIFY(!m_app->brewster->findChild<QComboBox*>());
        goTo(m_app->refraction); // save the restored Brewster fields into the new page group

        SqliteSettings saved;
        QCOMPARE(saved.value(QStringLiteral("ui/experimentState/Malus' law/I")).toDouble(), 82.0);
        QCOMPARE(saved.value(QStringLiteral("ui/experimentState/Brewster angle/n1")).toDouble(), 1.2);
    }

    void malusWavePlatesReachCanvasAndReport() {
        AppContext& context = m_app->context();
        goTo(m_app->polarization);
        click(findControl(m_app->polarization, "resetParameters"));
        // The plate combo is the three-item one carrying 0/1/2 data (the beam combo has two).
        QComboBox* plate = nullptr;
        for (QComboBox* combo : m_app->polarization->findChildren<QComboBox*>())
            if (combo->count() == 3 && combo->itemData(1).toDouble() == 1.0) plate = combo;
        QVERIFY(plate);
        auto* axis = m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::polarPlateAxis));
        QVERIFY(axis);
        plate->setCurrentIndex(1);   // quarter-wave plate
        axis->setValue(45, 2);
        const int before = context.log.savedCalculations();
        click(findControl(m_app->polarization, "calculate"));
        QCOMPARE(context.log.savedCalculations(), before + 1);
        click(m_app->polarization->findChild<QPushButton*>(QStringLiteral("sendToNotes")));
        const QString notes = QString::fromStdString(context.log.notes());
        QVERIFY2(notes.contains(QStringLiteral("circular polarization")),
                 qPrintable("quarter-wave plate at 45 degrees should report circular polarization: " + notes));
        QVERIFY2(notes.contains(QStringLiteral("Quarter-wave")),
                 qPrintable("the report should name the plate: " + notes));
    }

    void malusAnimationRunsWithCalculateAndStopsWithStop() {
        goTo(m_app->polarization);
        click(findControl(m_app->polarization, "resetParameters"));
        auto* canvas = m_app->polarization->findChild<PolarizationCanvas*>();
        QVERIFY(canvas);
        auto* stop = findControl(m_app->polarization, "stopSimulation");
        QVERIFY(stop);
        QVERIFY(!stop->isEnabled());
        click(findControl(m_app->polarization, "calculate"));
        QTRY_VERIFY_WITH_TIMEOUT(stop->isEnabled(), 1500);
        const double firstPhase = canvas->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->animationPhase() - firstPhase) > 0.05, 1500);
        click(stop);
        QTRY_VERIFY_WITH_TIMEOUT(!stop->isEnabled(), 1500);
        const double stoppedPhase = canvas->animationPhase();
        QTest::qWait(150);
        QCOMPARE(canvas->animationPhase(), stoppedPhase);
    }

    void experimentPagesSaveAndRestoreThroughAnyPreferencesStore() {
        // A store that is not the SQLite one. The pages know IPreferences only, so this shows
        // that they do not depend on the store that keeps the preferences.
        class MemoryPreferences : public IPreferences {
        public:
            QVariant value(const QString& key, const QVariant& defaultValue = {}) const override {
                const auto it = m_values.constFind(fullKey(key));
                return it == m_values.constEnd() ? defaultValue : it.value();
            }
            void setValue(const QString& key, const QVariant& value) const override { m_values.insert(fullKey(key), value); }
            void beginGroup(const QString& group) override { m_groups.push_back(group); }
            void endGroup() override { if (!m_groups.isEmpty()) m_groups.removeLast(); }
            std::unique_ptr<Transaction> transaction() const override {
                ++scopesStarted;
                return std::make_unique<Scope>(&scopesOpen);
            }
            bool contains(const QString& fullKey) const { return m_values.contains(fullKey); }
            mutable int scopesStarted = 0;
            mutable int scopesOpen = 0;

        private:
            class Scope : public IPreferences::Transaction {
            public:
                explicit Scope(int* open) : m_open(open) { ++*m_open; }
                ~Scope() override { --*m_open; }
                bool commit() override { return true; }
                void rollback() override {}
            private:
                int* m_open;
            };
            QString fullKey(const QString& key) const {
                QStringList parts = m_groups;
                if (!key.isEmpty()) parts.push_back(key);
                return parts.join(QLatin1Char('/'));
            }
            QStringList m_groups;
            mutable QHash<QString, QVariant> m_values;
        };

        ExperimentBase* page = m_app->refraction;
        QVERIFY(!page->stateRestored());                     // the page was not opened in this test
        UnitField* n1 = nullptr;
        for (UnitField* field : page->findChildren<UnitField*>())
            if (field->property("accessibleNameSourceKey").toString() == QStringLiteral("Refractive index · n₁")) n1 = field;
        ModeTabs* mode = page->findChild<ModeTabs*>();
        QVERIFY(n1 && mode);
        n1->setValue(1.7, n1->decimals());
        mode->setCurrent(1);

        MemoryPreferences memory;
        QVERIFY(page->saveState(memory));                    // the scope committed
        QCOMPARE(memory.scopesStarted, 1);                   // the page's writes are one transaction
        QCOMPARE(memory.scopesOpen, 0);                      // that ended with saveState()
        const QString group = QStringLiteral("ui/experimentState/Refraction & TIR/");
        for (const QString& key : page->stateKeys())
            QVERIFY2(memory.contains(group + key), qPrintable(key));
        QCOMPARE(memory.value(group + QStringLiteral("stateVersion")).toInt(), ExperimentBase::kStateVersion);
        const QVariant storedN1 = memory.value(group + QStringLiteral("n1"));
        QVERIFY(storedN1.isValid() && storedN1.metaType().id() == QMetaType::Double);
        QCOMPARE(storedN1.toDouble(), 1.7);
        const QVariant storedMode = memory.value(group + QStringLiteral("control/mode/Mode"));
        QVERIFY(storedMode.isValid() && storedMode.metaType().id() == QMetaType::Int);
        QCOMPARE(storedMode.toInt(), 1);
        const QVariant storedCombo = memory.value(group + QStringLiteral("control/combo/Incident medium"));
        QVERIFY(storedCombo.isValid() && storedCombo.metaType().id() == QMetaType::Int);
        QVERIFY(!memory.contains(group + QStringLiteral("control/tab/Visualization"))); // the tab is gone for good
        SqliteSettings applicationStore;
        QVERIFY(!applicationStore.value(group + QStringLiteral("stateVersion")).isValid());   // nothing went to the application

        n1->setValue(1.1, n1->decimals());
        mode->setCurrent(0);
        page->restoreState(memory);
        QVERIFY(page->stateRestored());
        QCOMPARE(n1->value(), 1.7);
        QCOMPARE(mode->current(), 1);
        QVERIFY(!applicationStore.value(group + QStringLiteral("stateVersion")).isValid());
    }

    void resultHierarchyLeadsWithAnswerAndCollapsesSupportingDetails() {
        win().resize(1536, 864);
        goTo(m_app->refraction);
        auto* result = m_app->refraction->findChild<QLabel*>("lcdBig");
        auto* detailsToggle = m_app->refraction->findChild<QToolButton*>("resultDetailsToggle");
        auto* details = m_app->refraction->findChild<QWidget*>("resultDetails");
        QVERIFY(result && detailsToggle && details);
        QVERIFY(!result->text().isEmpty());
        QVERIFY(result->isVisibleTo(m_app->refraction));
        QVERIFY(!detailsToggle->isChecked());
        QVERIFY(details->isHidden());
        QVERIFY(result->font().pixelSize() >= 25);
        click(detailsToggle);
        QVERIFY(details->isVisibleTo(m_app->refraction));
        QVERIFY(!details->findChildren<QLabel*>("regLine").isEmpty());
        click(detailsToggle);
        QVERIFY(details->isHidden());

        goTo(m_app->michelson);
        auto* sharedToggle = m_app->michelson->findChild<QToolButton*>("resultDetailsToggle");
        auto* sharedDetails = m_app->michelson->findChild<QWidget*>("resultDetails");
        QVERIFY(sharedToggle && sharedDetails);
        QVERIFY(!sharedToggle->isChecked() && sharedDetails->isHidden());
        click(sharedToggle);
        QVERIFY(sharedDetails->isVisibleTo(m_app->michelson));
    }

    void registerViewsReflowAfterDisplayScaleChanges() {
        const QString previousScale = ThemeManager::uiScaleMode();
        struct RestoreScale {
            QString mode;
            ~RestoreScale() {
                ThemeManager::setUiScaleMode(mode);
                ThemeManager::instance().apply(*qApp, ThemeManager::instance().isDark());
            }
        } restore{previousScale};

        goTo(m_app->michelson);
        ThemeManager::setUiScaleMode(QStringLiteral("150"));
        ThemeManager::instance().apply(*qApp, true);
        win().resize(1280, 800);

        auto* responsiveTabs = m_app->michelson->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        QVERIFY(responsiveTabs);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->isVisibleTo(&win()), 1500);
        responsiveTabs->setCurrentIndex(2);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->currentIndex() == 2, 1500);
        auto* resultsScroll = m_app->michelson->findChild<QScrollArea*>(QStringLiteral("experimentResultsScroll"));
        QVERIFY(resultsScroll && resultsScroll->widget());
        QTRY_VERIFY_WITH_TIMEOUT(resultsScroll->verticalScrollBar()->maximum() > 0, 1500);

        const QList<RegisterView*> registers = m_app->michelson->findChildren<RegisterView*>();
        QCOMPARE(registers.size(), 2);
        for (RegisterView* view : registers) {
            QTRY_VERIFY_WITH_TIMEOUT(view->isVisibleTo(&win()), 1500);
            const QList<QLabel*> headings = view->findChildren<QLabel*>(QStringLiteral("regTitle"));
            QCOMPARE(headings.size(), 2);
            QLabel* title = headings[0]->property("regMode").toBool() ? headings[1] : headings[0];
            QLabel* mode = headings[0]->property("regMode").toBool() ? headings[0] : headings[1];
            auto* caption = view->findChild<QLabel*>(QStringLiteral("regCaption"));
            auto* value = view->findChild<QLabel*>(QStringLiteral("lcdBig"));
            auto* details = view->findChild<QToolButton*>(QStringLiteral("resultDetailsToggle"));
            QVERIFY(title && mode && caption && value && details);

            const auto boundsInView = [view](QWidget* child) {
                return QRect(child->mapTo(view, QPoint(0, 0)), child->size());
            };
            const QRect titleBounds = boundsInView(title);
            const QRect modeBounds = boundsInView(mode);
            const QRect captionBounds = boundsInView(caption);
            const QRect valueBounds = boundsInView(value);
            const QRect detailsBounds = boundsInView(details);
            const auto rectText = [](const QRect& r) {
                return QStringLiteral("[%1,%2 %3x%4]").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
            };
            QVERIFY2(!titleBounds.intersects(modeBounds), "result title and mode overlap after UI-scale change");
            QVERIFY2(titleBounds.bottom() < captionBounds.top() && modeBounds.bottom() < captionBounds.top(),
                     qPrintable(QStringLiteral("result header %1/%2 and caption %3 overlap")
                                    .arg(rectText(titleBounds), rectText(modeBounds), rectText(captionBounds))));
            QVERIFY2(captionBounds.bottom() < valueBounds.top(), "result caption and value overlap after UI-scale change");
            QVERIFY2(valueBounds.bottom() < detailsBounds.top(), "result value and detail toggle overlap after UI-scale change");

            for (QLabel* label : view->findChildren<QLabel*>()) {
                if (!label->isVisibleTo(view) || !label->hasHeightForWidth()) continue;
                const int requiredHeight = label->heightForWidth(label->width());
                QVERIFY2(requiredHeight <= 0 || label->height() >= requiredHeight,
                         qPrintable(QStringLiteral("%1 has %2 px height, needs %3 px after scale change")
                                        .arg(label->objectName()).arg(label->height()).arg(requiredHeight)));
            }
        }
        chooseLanguage(UiLanguage::Arabic);
        goTo(m_app->wave);
        auto* waveTabs = m_app->wave->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        auto* waveCanvas = m_app->wave->findChild<WaveCanvas*>(QStringLiteral("doubleSlit2dCanvas"));
        auto* waveGuide = m_app->wave->findChild<QLabel*>(QStringLiteral("doubleSlitPhysicsGuide"));
        QVERIFY(waveTabs && waveCanvas && waveGuide);
        waveTabs->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(waveCanvas->isVisibleTo(&win()), 1500);
        Panel* diagramPanel = nullptr;
        for (QWidget* ancestor = waveCanvas; ancestor && !diagramPanel; ancestor = ancestor->parentWidget())
            diagramPanel = qobject_cast<Panel*>(ancestor);
        QVERIFY(diagramPanel);
        auto* diagramTitle = diagramPanel->findChild<QLabel*>(QStringLiteral("panelTitle"));
        QVERIFY(diagramTitle);
        QVERIFY2(diagramTitle->height() <= 2 * diagramTitle->fontMetrics().height(),
                 qPrintable(QStringLiteral("Arabic Wave diagram title wraps to %1 px (%2 lines) at 150% scale")
                                .arg(diagramTitle->height())
                                .arg(diagramTitle->height() / diagramTitle->fontMetrics().height())));
        const QRect canvasBounds(waveCanvas->mapTo(diagramPanel, QPoint(0, 0)), waveCanvas->size());
        const QRect guideBounds(waveGuide->mapTo(diagramPanel, QPoint(0, 0)), waveGuide->size());
        QVERIFY2(diagramPanel->rect().contains(canvasBounds) && diagramPanel->rect().contains(guideBounds),
                 "Arabic Wave diagram canvas or guide is clipped by the panel");
        QVERIFY2(!canvasBounds.intersects(guideBounds), "Arabic Wave diagram guide overlaps the canvas");
        if (waveGuide->hasHeightForWidth())
            QVERIFY2(waveGuide->height() >= waveGuide->heightForWidth(waveGuide->width()),
                     "Arabic Wave diagram guide text is clipped at 150%");

        waveTabs->setCurrentIndex(2);
        auto* waveResultsScroll = m_app->wave->findChild<QScrollArea*>(QStringLiteral("experimentResultsScroll"));
        QVERIFY(waveResultsScroll && waveResultsScroll->widget());
        QTRY_COMPARE_WITH_TIMEOUT(waveTabs->currentIndex(), 2, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(waveResultsScroll->isVisibleTo(&win()), 1500);
        QTRY_VERIFY_WITH_TIMEOUT(waveResultsScroll->verticalScrollBar()->maximum() > 0, 1500);
        const QList<RegisterView*> waveRegisters = m_app->wave->findChildren<RegisterView*>();
        QCOMPARE(waveRegisters.size(), 2);
        for (RegisterView* view : waveRegisters) {
            QTRY_VERIFY_WITH_TIMEOUT(view->isVisibleTo(&win()), 1500);
            QTRY_VERIFY_WITH_TIMEOUT(view->width() > 200, 1500);
        }
        QApplication::processEvents();
        bool waveHasVisibleAnswer = false;
        for (RegisterView* view : waveRegisters) {
            auto* caption = view->findChild<QLabel*>(QStringLiteral("regCaption"));
            auto* value = view->findChild<QLabel*>(QStringLiteral("lcdBig"));
            auto* details = view->findChild<QToolButton*>(QStringLiteral("resultDetailsToggle"));
            QVERIFY(caption && value && details);
            if (caption->isVisibleTo(view) && value->isVisibleTo(view)) {
                waveHasVisibleAnswer |= !value->text().trimmed().isEmpty();
                const QRect captionBounds(caption->mapTo(view, QPoint(0, 0)), caption->size());
                const QRect valueBounds(value->mapTo(view, QPoint(0, 0)), value->size());
                QVERIFY2(captionBounds.bottom() < valueBounds.top(), "Arabic Wave result caption and value overlap at 150%");
                if (details->isVisibleTo(view)) {
                    const QRect detailsBounds(details->mapTo(view, QPoint(0, 0)), details->size());
                    QVERIFY2(valueBounds.bottom() < detailsBounds.top(), "Arabic Wave result value and detail toggle overlap at 150%");
                }
            }
            for (QLabel* label : view->findChildren<QLabel*>()) {
                if (!label->isVisibleTo(view) || !label->hasHeightForWidth()) continue;
                const int requiredHeight = label->heightForWidth(label->width());
                QVERIFY2(requiredHeight <= 0 || label->height() >= requiredHeight,
                         qPrintable(QStringLiteral("Arabic Wave %1 has %2 px height, needs %3 px at 150%")
                                        .arg(label->objectName()).arg(label->height()).arg(requiredHeight)));
            }
        }
        QVERIFY2(waveHasVisibleAnswer, "Arabic Wave Results lost the visible answer while reflowing at 150%");
    }

    void lensAndMirrorResultsExposeDistanceMagnificationAndImageType() {
        win().resize(1280, 800);
        goTo(m_app->lenses);

        const auto registers = m_app->lenses->findChildren<RegisterView*>();
        QCOMPARE(registers.size(), 2);
        auto* distanceLabel = registers[0]->findChild<QLabel*>(QStringLiteral("regCaption"));
        auto* distanceValue = registers[0]->findChild<QLabel*>(QStringLiteral("lcdBig"));
        auto* magnificationLabel = registers[1]->findChild<QLabel*>(QStringLiteral("regCaption"));
        auto* magnificationValue = registers[1]->findChild<QLabel*>(QStringLiteral("lcdBig"));
        QVERIFY(distanceLabel && distanceValue && magnificationLabel && magnificationValue);
        QCOMPARE(distanceLabel->text(), QStringLiteral("IMAGE DISTANCE / cm"));
        QCOMPARE(distanceValue->text(), QStringLiteral("+15.0000"));
        QCOMPARE(magnificationLabel->text(), QStringLiteral("MAGNIFICATION · m = -dᵢ/dₒ"));
        QCOMPARE(magnificationValue->text(), QStringLiteral("-0.5000"));
        QVERIFY(distanceValue->isVisibleTo(m_app->lenses) && magnificationValue->isVisibleTo(m_app->lenses));

        auto* notice = m_app->lenses->findChild<NoticeCard*>();
        QVERIFY(notice);
        auto* outcome = notice->findChild<QLabel*>(QStringLiteral("noticeTitle"));
        QVERIFY(outcome);
        QCOMPARE(outcome->text(), QStringLiteral("Real · inverted"));
        QVERIFY(!notice->property("error").toBool());

        click(modeTab(m_app->lenses, QStringLiteral("Mirror")));
        QTRY_COMPARE(distanceValue->text(), QStringLiteral("+15.0000"));
        QTRY_COMPARE(magnificationValue->text(), QStringLiteral("-0.5000"));
        QCOMPARE(outcome->text(), QStringLiteral("Real · inverted"));
        QVERIFY(!notice->property("error").toBool());
    }

    void experimentResultsPanelsUseTheFullHeightSharedTemplate() {
        win().resize(1536, 864);
        const auto pages = win().findChildren<ExperimentBase*>();
        QVERIFY(!pages.isEmpty());

        for (ExperimentBase* page : pages) {
            goTo(page);
            Panel* controls = nullptr;
            Panel* results = nullptr;
            for (Panel* panel : page->findChildren<Panel*>()) {
                if (panel->property("experimentControlsPanel").toBool()) controls = panel;
                if (panel->property("experimentResultsPanel").toBool()) {
                    QVERIFY2(!results, qPrintable(QStringLiteral("multiple Results surfaces: %1").arg(page->experimentName())));
                    results = panel;
                }
            }
            QVERIFY2(results, qPrintable(QStringLiteral("missing shared Results surface: %1").arg(page->experimentName())));
            QVERIFY2(controls, qPrintable(QStringLiteral("missing shared Controls surface: %1").arg(page->experimentName())));
            QVERIFY(results->isVisibleTo(page));
            QVERIFY(controls->isVisibleTo(page));
            auto* resultTitle = results->findChild<QLabel*>(QStringLiteral("panelTitle"));
            QVERIFY(resultTitle);
            QCOMPARE(resultTitle->text(), QStringLiteral("Results"));
            QCOMPARE(results->objectName(), QStringLiteral("panel"));
            QCOMPARE(controls->objectName(), QStringLiteral("panel"));
            QCOMPARE(results->sizePolicy().verticalPolicy(), QSizePolicy::Expanding);
            QVERIFY(!results->findChildren<RegisterView*>().isEmpty());
            QVERIFY(results->findChildren<ResultCard*>().isEmpty());
            QVERIFY(!results->findChildren<NoticeCard*>().isEmpty());

            const QRect controlsRect(controls->mapTo(page, QPoint(0, 0)), controls->size());
            const QRect sharedResultsRect(results->mapTo(page, QPoint(0, 0)), results->size());
            if (QGuiApplication::layoutDirection() == Qt::RightToLeft)
                QVERIFY2(sharedResultsRect.right() < controlsRect.left(),
                         qPrintable(QStringLiteral("Results and Controls order differs in RTL: %1").arg(page->experimentName())));
            else
                QVERIFY2(controlsRect.right() < sharedResultsRect.left(),
                         qPrintable(QStringLiteral("Results and Controls order differs in LTR: %1").arg(page->experimentName())));

            QWidget* column = results->parentWidget();
            QVERIFY(column);
            auto* layout = qobject_cast<QVBoxLayout*>(column->layout());
            QVERIFY(layout);
            QCOMPARE(layout->count(), 1);
            QCOMPARE(layout->itemAt(0)->widget(), static_cast<QWidget*>(results));
            QCOMPARE(layout->stretch(0), 1);

            const QRect columnRect(column->mapTo(page, QPoint(0, 0)), column->size());
            const QRect resultsRect(results->mapTo(page, QPoint(0, 0)), results->size());
            QVERIFY2(resultsRect.top() <= columnRect.top() + 1,
                     qPrintable(QStringLiteral("Results starts below its column: %1").arg(page->experimentName())));
            QVERIFY2(resultsRect.bottom() >= columnRect.bottom() - 1,
                     qPrintable(QStringLiteral("Results stops above its column bottom: %1").arg(page->experimentName())));

            // Share spare height between visible sections, and make sure the last one reaches
            // the content edge instead of leaving a dead strip at the bottom of Results.
            QVBoxLayout* resultsBody = results->body();
            QWidget* resultsBodyWidget = resultsBody->parentWidget();
            QVERIFY(resultsBodyWidget);
            QList<QWidget*> visibleSections;
            int stretchCount = 0;
            int stretchHeight = 0;
            for (int i = 0; i < resultsBody->count(); ++i) {
                QLayoutItem* item = resultsBody->itemAt(i);
                if (QWidget* section = item->widget()) {
                    if (!section->isHidden()) visibleSections.push_back(section);
                } else if (item->spacerItem()) {
                    ++stretchCount;
                    stretchHeight += item->geometry().height();
                }
            }
            const int expectedStretches = std::max(0, static_cast<int>(visibleSections.size()) - 1);
            QCOMPARE(stretchCount, expectedStretches);
            if (visibleSections.size() > 1) {
                const int contentBottom = resultsBodyWidget->mapTo(
                    page, QPoint(0, resultsBodyWidget->height() - resultsBody->contentsMargins().bottom())).y();
                const QWidget* lastSection = visibleSections.constLast();
                const int lastSectionBottom = lastSection->mapTo(page, QPoint(0, lastSection->height())).y();
                QVERIFY2(std::abs(contentBottom - lastSectionBottom) <= 2,
                         qPrintable(QStringLiteral("Results content leaves a bottom gutter: %1").arg(page->experimentName())));
            }
            if (page == m_app->singleSlit) {
                QVERIFY(visibleSections.size() >= 3);
                QVERIFY(stretchHeight > 0);

                const auto visibleSectionCount = [resultsBody] {
                    int count = 0;
                    for (int i = 0; i < resultsBody->count(); ++i)
                        if (QWidget* section = resultsBody->itemAt(i)->widget())
                            count += !section->isHidden();
                    return count;
                };
                const auto stretchItemCount = [resultsBody] {
                    int count = 0;
                    for (int i = 0; i < resultsBody->count(); ++i)
                        count += resultsBody->itemAt(i)->spacerItem() != nullptr;
                    return count;
                };
                QWidget* lastSection = visibleSections.constLast();
                lastSection->hide();
                QTRY_COMPARE(stretchItemCount(), visibleSectionCount() - 1);
                lastSection->show();
                QTRY_COMPARE(stretchItemCount(), visibleSectionCount() - 1);
            }

            bool hasVisibleAnswer = false;
            for (QLabel* value : results->findChildren<QLabel*>(QStringLiteral("lcdBig")))
                hasVisibleAnswer |= value->isVisibleTo(results) && !value->text().trimmed().isEmpty();
            QVERIFY2(hasVisibleAnswer, qPrintable(QStringLiteral("the visible answer was lost: %1").arg(page->experimentName())));
        }
    }

    void sqlitePreferencesShareTheApplicationUserDatabase() {
        SqliteSettings settings;
        settings.setValue(QStringLiteral("test/database-probe"), QStringLiteral("same-file"));
        const QString connectionName = QStringLiteral("interaction-settings-path-") +
            QUuid::createUuid().toString(QUuid::WithoutBraces);
        const bool found = [&] {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(databaseFile());
            bool rowFound = false;
            if (database.open()) {
                {
                    QSqlQuery query(database);
                    query.prepare(QStringLiteral("SELECT 1 FROM preferences WHERE key=?"));
                    query.addBindValue(QStringLiteral("test/database-probe"));
                    rowFound = query.exec() && query.next();
                }
                database.close();
            }
            database = QSqlDatabase();
            QSqlDatabase::removeDatabase(connectionName);
            return rowFound;
        }();
        QVERIFY(found);
    }

    void experimentStateIsCommittedOncePerPageSwitchAndOnceOnClose() {
        goTo(m_app->refraction);
        SqliteSettings::resetStatistics();
        goTo(m_app->wave);                         // leaving the page saves its state
        QCOMPARE(SqliteSettings::statistics().opens, 0);     // the connection stays open
        QCOMPARE(SqliteSettings::statistics().commits, 1);
        goTo(m_app->refraction);                   // leaving the next page saves its state
        QCOMPARE(SqliteSettings::statistics().commits, 2);
        go(idx(m_app->refraction));                // staying on a page writes nothing
        QCOMPARE(SqliteSettings::statistics().commits, 2);

        SqliteSettings::resetStatistics();
        win().close();                             // the last page and every experiment page in one transaction
        QCOMPARE(SqliteSettings::statistics().commits, 1);
        SqliteSettings settings;
        QCOMPARE(settings.value(QStringLiteral("ui/lastPage")).toInt(), idx(m_app->refraction));
        QCOMPARE(settings.value(QStringLiteral("ui/lastPageSchema")).toInt(), 4);
        QVERIFY(settings.value(QStringLiteral("ui/experimentState/Wave Interference/stateVersion")).isValid());
        QVERIFY(settings.value(QStringLiteral("ui/experimentState/Refraction & TIR/stateVersion")).isValid());
    }

    /// Migrate saved navigation indices across removed pages and the inserted Brewster page.
    void lastPageIndexMigrationsSkipRemovedExperimentPages() {
        const auto restartWith = [this](int lastPage, int schema) {
            m_app.reset();
            {
                SqliteSettings settings;
                settings.setValue(QStringLiteral("ui/lastPage"), lastPage);
                settings.setValue(QStringLiteral("ui/lastPageSchema"), schema);
            }
            m_app = std::make_unique<App>(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});
            win().resize(1280, 800);
            win().show();
            QVERIFY(QTest::qWaitForWindowExposed(&win()));
            SqliteSettings settings;
            QCOMPARE(settings.value(QStringLiteral("ui/lastPageSchema")).toInt(), 4);
        };
        restartWith(14, 1);                                   // Equation Lab in the layout with Photometry
        QCOMPARE(win().currentPage(), idx(m_app->equationLab));
        restartWith(12, 1);                                   // the removed page itself
        QCOMPARE(win().currentPage(), idx(m_app->dashboard));
        restartWith(12, 0);                                   // Notes in the layout before Photometry
        QCOMPARE(win().currentPage(), idx(m_app->notes));
        restartWith(13, 2);                                   // Equation Lab before the appended experiment was removed
        QCOMPARE(win().currentPage(), idx(m_app->equationLab));
        restartWith(18, 2);                                   // removed spherical-refraction page opens the dashboard
        QCOMPARE(win().currentPage(), idx(m_app->dashboard));
        SqliteSettings legacyMode;
        legacyMode.setValue(QStringLiteral("ui/experimentState/Polarization (Malus & Brewster)/control/mode/Mode"), 0);
        restartWith(5, 3);                                    // old combined page defaults to Malus
        QCOMPARE(win().currentPage(), idx(m_app->polarization));
        legacyMode.setValue(QStringLiteral("ui/experimentState/Polarization (Malus & Brewster)/control/mode/Mode"), 1);
        restartWith(5, 3);                                    // a saved Brewster mode restores the new Brewster page
        QCOMPARE(win().currentPage(), idx(m_app->brewster));
        restartWith(6, 3);                                    // old Single-Slit index shifts to 7
        QCOMPARE(win().currentPage(), idx(m_app->singleSlit));
        restartWith(13, 3);                                   // Equation Lab shifts to 14
        QCOMPARE(win().currentPage(), idx(m_app->equationLab));
    }

    /// The window remembers its own size: closing writes ui/windowGeometry with the rest of the
    /// state, and the next window restores it before it is shown. The fixture sizes every window
    /// after construction, so the restore is checked on a window made here and given no size.
    void windowGeometrySurvivesARestart() {
        win().resize(1180, 760);
        QApplication::processEvents();
        win().close();                                       // closeEvent writes the geometry
        QApplication::processEvents();
        QVERIFY(!win().isMaximized());
        const QSize minimumSize = win().minimumSize();
        m_app.reset();
        QByteArray stored;
        {
            SqliteSettings settings;
            stored = settings.value(QStringLiteral("ui/windowGeometry")).toByteArray();
        }
        QVERIFY2(!stored.isEmpty(), "closing the window did not store ui/windowGeometry");
        // The store has to hand these bytes back unchanged: saveGeometry() is binary, and a value
        // that only survives as text no longer opens with restoreGeometry().
        QVERIFY2(stored.startsWith(QByteArray::fromHex("01d9d0cb")),
                 "ui/windowGeometry did not survive the preferences store byte for byte");
        // What Qt itself makes of those bytes on this screen is the yardstick, measured on this
        // window's own minimum size: restoreGeometry() shrinks a window that does not fit its
        // screen, and never goes below the minimum the window itself declares. (win() is m_app's
        // window, so the minimum is read before m_app is replaced below.)
        QMainWindow oracle;
        oracle.setMinimumSize(minimumSize);
        QVERIFY2(oracle.restoreGeometry(stored), "the stored bytes do not open with restoreGeometry()");
        const QSize expected = oracle.size();
        m_app = std::make_unique<App>(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});
        QApplication::processEvents();
        QVERIFY2(win().size() == expected,
                 qPrintable(QStringLiteral("the window reopened at %1x%2; the stored geometry is %3x%4")
                                .arg(win().width()).arg(win().height())
                                .arg(expected.width()).arg(expected.height())));
        // Leave the fixture a window like the one every other test starts from.
        win().resize(1280, 800);
        win().show();
        QVERIFY(QTest::qWaitForWindowExposed(&win()));
    }

    // ------------------------------------------------------------------ navigation
    void unitFieldsHaveNoClipboardPasteButton() {
        const auto fields = win().findChildren<UnitField*>();
        QVERIFY(!fields.isEmpty());
        for (UnitField* field : fields)
            QVERIFY2(field->findChild<QPushButton*>(QStringLiteral("pasteButton")) == nullptr,
                     qPrintable(QStringLiteral("field still shows a clipboard paste button: %1").arg(field->objectName())));
    }

    void experimentOutputPanelsHaveNoInternalGridDividers() {
        for (ExperimentBase* page : win().findChildren<ExperimentBase*>())
            QVERIFY2(page->findChildren<QFrame*>(QStringLiteral("regDivider")).isEmpty(),
                     qPrintable(QStringLiteral("experiment output is split by a divider: %1").arg(page->experimentName())));
    }

    void experimentActionsHaveCompactReadableLabels() {
        win().resize(1536, 864);
        goTo(m_app->refraction);
        auto* controlsColumn = m_app->refraction->findChild<QWidget*>("firstColumn");
        QVERIFY(controlsColumn);
        QTRY_VERIFY(controlsColumn->width() >= 330);
        for (QLineEdit* input : m_app->refraction->findChildren<QLineEdit*>("numberEdit"))
            QTRY_VERIFY(input->width() >= 100);
        auto* calculate = findControl(m_app->refraction, "calculate");
        auto* notes = m_app->refraction->findChild<QPushButton*>("sendToNotes");
        auto* save = m_app->refraction->findChild<QPushButton*>("saveSessionButton");
        auto* exportButton = m_app->refraction->findChild<QToolButton*>("exportMenu");
        auto* chart = m_app->refraction->findChild<LineChart*>();
        QVERIFY(calculate && notes && save && exportButton && chart);
        QVERIFY(chart->antialiased());
        QCOMPARE(calculate->text(), QString("Calculate"));
        QCOMPARE(calculate->accessibleName(), QString("Calculate and simulate experiment"));
        QCOMPARE(notes->text(), QString("Send to Notes"));
        QCOMPARE(notes->accessibleName(), QString("Send to Notes"));
        QTRY_COMPARE(save->height(), ThemeManager::scaled(36));
        QTRY_COMPARE(exportButton->height(), ThemeManager::scaled(36));
        QVERIFY(save->width() >= 130 && exportButton->width() >= 100);
        QVERIFY(qApp->styleSheet().contains(QStringLiteral("QPushButton#saveSessionButton")));
        QVERIFY(qApp->styleSheet().contains(QStringLiteral("QToolButton#exportMenu")));
        const QString saveBorder = ThemeManager::instance().theme().dark ? QStringLiteral("#504945") : QStringLiteral("#87796d");
        QVERIFY(qApp->styleSheet().contains(saveBorder));
        QVERIFY(calculate->width() > 0 && notes->width() > 0);
    }

    void experimentCalculateStartsAndStopStopsTheMovingDiagram() {
        goTo(m_app->wave);
        auto* page = m_app->wave;
        auto* canvas = page->findChild<WaveCanvas*>();
        auto* stop = findControl(page, QStringLiteral("stopSimulation"));
        QVERIFY(canvas && stop);
        QCOMPARE(stop->text(), QStringLiteral("Stop"));
        QVERIFY(!stop->isEnabled());
        QVERIFY(!page->simulationRunning());
        QCOMPARE(canvas->animationPhase(), 0.0);

        click(findControl(page, QStringLiteral("calculate")));   // Calculate starts the moving diagram
        QTRY_VERIFY_WITH_TIMEOUT(page->simulationRunning(), 2000);
        QVERIFY(stop->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(canvas->animationPhase() > 0.0, 2000);
        const double phaseWhileRunning = canvas->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(canvas->animationPhase() != phaseWhileRunning, 2000);

        click(stop);                                             // Stop halts it and restores the static diagram
        QVERIFY(!page->simulationRunning());
        QCOMPARE(canvas->animationPhase(), 0.0);
        QVERIFY(!stop->isEnabled());
    }

    void michelsonCalculateStartsBeamPulsesAndStopStopsThem() {
        goTo(m_app->michelson);
        click(findControl(m_app->michelson, QStringLiteral("resetParameters")));   // known-good defaults first
        auto* page = m_app->michelson;
        auto* canvas = page->findChild<MichelsonCanvas*>();
        auto* stop = findControl(page, QStringLiteral("stopSimulation"));
        QVERIFY(canvas && stop);
        QVERIFY(stop->isVisible());
        QVERIFY(!stop->isEnabled());
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(!page->simulationRunning());
        click(findControl(page, QStringLiteral("calculate")));   // Calculate starts the beam pulses
        QTRY_VERIFY_WITH_TIMEOUT(canvas->simulationRunning(), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(page->simulationRunning(), 2000);
        QVERIFY(stop->isEnabled());
        const double phase = canvas->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(canvas->animationPhase() != phase, 2000);
        click(stop);                                             // Stop halts them
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(!page->simulationRunning());
        QVERIFY(!stop->isEnabled());
    }
    void newtonCalculateStartsRayPulseAndStopStopsIt() {
        goTo(m_app->newton);
        click(findControl(m_app->newton, QStringLiteral("resetParameters")));   // known-good defaults first
        auto* page = m_app->newton;
        auto* canvas = page->findChild<NewtonCanvas*>();
        auto* stop = findControl(page, QStringLiteral("stopSimulation"));
        QVERIFY(canvas && stop);
        QVERIFY(stop->isVisible());
        QVERIFY(!stop->isEnabled());
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(!page->simulationRunning());
        click(findControl(page, QStringLiteral("calculate")));   // Calculate starts the ray pulse
        QTRY_VERIFY_WITH_TIMEOUT(canvas->simulationRunning(), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(page->simulationRunning(), 2000);
        QVERIFY(stop->isEnabled());
        const double phase = canvas->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(canvas->animationPhase() != phase, 2000);
        click(stop);                                             // Stop halts it
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(!page->simulationRunning());
        QVERIFY(!stop->isEnabled());
    }
    void pageSwitchThemeAndStartupAnimationsRunAndSettle() {
        win().animateStartup();
        QVERIFY(win().windowOpacity() < 1.0);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(win().windowOpacity() - 1.0) < 1e-9, 2000);

        // Page switches and theme changes fade a cover over the whole window: it is present
        // synchronously after the switch, spans the entire screen, ignores input, and is
        // removed once the fade settles.
        const auto overlay = [this] {
            return win().findChild<QWidget*>(QStringLiteral("screenTransitionOverlay"));
        };
        goTo(m_app->refraction);
        QTRY_VERIFY_WITH_TIMEOUT(overlay() == nullptr, 2000);
        const int lensIndex = idx(m_app->lenses);
        QVERIFY(lensIndex >= 0 && lensIndex != win().currentPage());
        win().setCurrentPage(lensIndex);
        QTRY_VERIFY_WITH_TIMEOUT(overlay() != nullptr, 500);
        QCOMPARE(overlay()->geometry(), QRect(QPoint(0, 0), win().size()));
        QVERIFY(overlay()->testAttribute(Qt::WA_TransparentForMouseEvents));
        QTRY_VERIFY_WITH_TIMEOUT(overlay() == nullptr, 2000);
        QCOMPARE(win().currentPage(), idx(m_app->lenses));

        ThemeManager::instance().apply(*qApp, QStringLiteral("nord-light"));
        auto* themeSweep = win().findChild<QWidget*>(QStringLiteral("themeTransitionOverlay"));
        QVERIFY(themeSweep && themeSweep->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(!themeSweep->isVisible(), 2000);
        ThemeManager::instance().apply(*qApp, QStringLiteral("gruvbox-dark"));
    }

    void presetButtonsKeepFullLabelsAvailable() {
        const QWidget* pages[] = {m_app->refraction, m_app->lenses, m_app->prisms, m_app->wave,
                                  m_app->polarization, m_app->brewster, m_app->singleSlit, m_app->grating,
                                  m_app->thinFilm, m_app->michelson, m_app->newton, m_app->thickLens};
        int checked = 0;
        for (const QWidget* page : pages) {
            const auto presets = page->findChildren<QPushButton*>("presetBtn");
            for (QPushButton* preset : presets) {
                QVERIFY2(!preset->toolTip().trimmed().isEmpty(),
                         qPrintable(QStringLiteral("preset has no full-label tooltip: ") + preset->text()));
                QVERIFY2(!preset->isVisibleTo(page),
                         qPrintable(QStringLiteral("preset is not initially collapsed: ") + preset->text()));
                ++checked;
            }
            if (!presets.isEmpty()) {
                bool hasCollapsedPresetGroup = false;
                for (QToolButton* foldout : page->findChildren<QToolButton*>("experimentFoldout"))
                    if (foldout->text() == QLatin1String("Presets") && !foldout->isChecked()) hasCollapsedPresetGroup = true;
                QVERIFY2(hasCollapsedPresetGroup, "page with presets must provide a collapsed Presets foldout");
            }
        }
        QVERIFY(checked >= 20);
    }

    void sidebarLabelsHaveNoPagePrefix() {
        // The sidebar labels are the bare page names in both languages: no "Page " prefix is
        // painted, spoken by screen readers (accessible name), or shown as a tooltip.
        const auto checkLabels = [this](bool arabic) {
            const auto buttons = win().navButtons();
            QVERIFY(buttons.size() >= 10);
            for (QPushButton* b : buttons) {
                QVERIFY2(!b->accessibleName().startsWith(QStringLiteral("Page ")),
                         qPrintable("sidebar label gained a \"Page \" prefix: " + b->accessibleName()));
                QVERIFY2(!b->toolTip().startsWith(QStringLiteral("Page ")),
                         qPrintable("sidebar tooltip gained a \"Page \" prefix: " + b->toolTip()));
                if (arabic)
                    QVERIFY2(!b->accessibleName().startsWith(QStringLiteral("الصفحة ")),
                             qPrintable("sidebar label gained an Arabic page prefix: " + b->accessibleName()));
            }
        };
        checkLabels(false);
        chooseLanguage(UiLanguage::Arabic);
        checkLabels(true);
        chooseLanguage(UiLanguage::English);   // leave the window as the fixture found it
    }

    void mainScreenBranding() {
        // The main screen calls the app by its display name everywhere it speaks for itself:
        // the window title, the sidebar wordmark and the brand mark's accessible name.
        QCOMPARE(win().windowTitle(), QStringLiteral("PhysicsOpticalAssistant"));
        auto* wordmark = win().findChild<QLabel*>(QStringLiteral("appWordmark"));
        QVERIFY(wordmark);
        QCOMPARE(wordmark->text(), QStringLiteral("PhysicsOpticalAssistant"));
        auto* brandMark = win().findChild<QLabel*>(QStringLiteral("appBrandMark"));
        QVERIFY(brandMark);
        QCOMPARE(brandMark->accessibleName(), QStringLiteral("PhysicsOpticalAssistant"));
    }

    void sidebarButtonsOpenTheirPages() {
        const auto buttons = win().navButtons();
        QVERIFY(buttons.size() >= 10);
        auto* navigation = win().findChild<QScrollArea*>("appNavScroll");
        QVERIFY(navigation);
        for (QPushButton* b : buttons) {
            if (b->isHidden()) continue; // Export is intentionally not a sidebar shortcut.
            navigation->ensureWidgetVisible(b, 4, 4);
            QApplication::processEvents();
            click(b);
            QVERIFY2(b->isChecked(), qPrintable("nav button not checked: " + b->text()));
        }
        navigation->ensureWidgetVisible(buttons[1], 4, 4);
        click(buttons[1]);
        QCOMPARE(win().currentPage(), 1);
        navigation->ensureWidgetVisible(buttons[4], 4, 4);
        click(buttons[4]);
        QCOMPARE(win().currentPage(), 4);
        navigation->ensureWidgetVisible(buttons[0], 4, 4);
        click(buttons[0]);
        QCOMPARE(win().currentPage(), 0);
    }

    void openingPageAndThemeTransitionsAreAnimated() {
        auto* startup = win().findChild<QVariantAnimation*>(QStringLiteral("startupAnimation"));
        auto* startupOverlay = win().findChild<QWidget*>(QStringLiteral("startupAnimationOverlay"));
        auto* pageTransition = win().findChild<QPropertyAnimation*>(QStringLiteral("pageTransitionAnimation"));
        auto* pageOpacity = win().findChild<QGraphicsOpacityEffect*>(QStringLiteral("pageTransitionOpacityEffect"));
        auto* themeTransition = win().findChild<QVariantAnimation*>(QStringLiteral("themeTransitionAnimation"));
        QVERIFY(startup && startupOverlay && pageTransition && pageOpacity && themeTransition);
        QCOMPARE(startup->duration(), 760);
        QCOMPARE(pageTransition->duration(), 230);
        QCOMPARE(themeTransition->duration(), 420);

        const int targetPage = win().currentPage() == idx(m_app->refraction)
            ? idx(m_app->wave) : idx(m_app->refraction);
        win().setCurrentPage(targetPage);
        QCOMPARE(win().currentPage(), targetPage); // navigation remains immediate for keyboard and assistive-technology users
        QVERIFY(pageTransition->state() == QAbstractAnimation::Running);
        QTRY_VERIFY_WITH_TIMEOUT(pageTransition->state() == QAbstractAnimation::Stopped, 1000);
        QCOMPARE(pageOpacity->opacity(), 1.0);

        const QString originalTheme = ThemeManager::themeId();
        const QString nextTheme = originalTheme == QLatin1String("gruvbox-light")
            ? QStringLiteral("gruvbox-dark") : QStringLiteral("gruvbox-light");
        ThemeManager::instance().apply(*qApp, nextTheme);
        QVERIFY(themeTransition->state() == QAbstractAnimation::Running);
        QTRY_VERIFY_WITH_TIMEOUT(themeTransition->state() == QAbstractAnimation::Stopped, 1000);
        ThemeManager::instance().apply(*qApp, originalTheme);
    }

    void sidebarCollapsesIntoAnAccessiblePersistentIconRail() {
        auto* sidebar = win().findChild<QFrame*>(QStringLiteral("appSidebar"));
        auto* toggle = win().findChild<QToolButton*>(QStringLiteral("sidebarToggle"));
        auto* brandWordmark = win().findChild<QLabel*>(QStringLiteral("appWordmark"));
        auto* brandProduct = win().findChild<QLabel*>(QStringLiteral("appProduct"));
        QVERIFY(sidebar && toggle && brandWordmark && brandProduct);
        QVERIFY(!win().sidebarCollapsed());
        const int expandedMinimumWidth = win().minimumWidth();
        const int collapsedMinimumWidth = expandedMinimumWidth - ThemeManager::scaled(224) + ThemeManager::scaled(72);
        QCOMPARE(sidebar->width(), ThemeManager::scaled(224));
        QCOMPARE(toggle->text(), QStringLiteral("‹"));
        QCOMPARE(toggle->accessibleName(), QStringLiteral("Collapse navigation"));
        QVERIFY(toggle->focusPolicy() & Qt::StrongFocus);

        const QList<QPushButton*> navigation = win().navButtons();
        QVERIFY(!navigation.isEmpty());
        const QString firstName = navigation.front()->accessibleName();
        toggle->setFocus(Qt::TabFocusReason);
        QApplication::processEvents();
        QVERIFY(toggle->hasFocus());
        QTest::keyClick(toggle, Qt::Key_Space);
        QTRY_VERIFY(win().sidebarCollapsed());
        QTRY_COMPARE(sidebar->width(), ThemeManager::scaled(72));
        QCOMPARE(win().minimumWidth(), collapsedMinimumWidth);
        win().resize(collapsedMinimumWidth, win().height());
        QTRY_COMPARE_WITH_TIMEOUT(win().width(), collapsedMinimumWidth, 1500);
        QCOMPARE(preferences().value(QStringLiteral("ui/sidebarCollapsed")).toBool(), true);
        QCOMPARE(toggle->text(), QStringLiteral("›"));
        QCOMPARE(toggle->accessibleName(), QStringLiteral("Expand navigation"));
        QVERIFY(brandWordmark->isHidden());
        QVERIFY(brandProduct->isHidden());
        QVERIFY(navigation.front()->property("collapsed").toBool());
        QVERIFY(navigation.front()->height() >= ThemeManager::scaled(44));
        QCOMPARE(navigation.front()->accessibleName(), firstName);
        QCOMPARE(win().settingsButton()->toolButtonStyle(), Qt::ToolButtonIconOnly);

        chooseLanguage(UiLanguage::Arabic);
        QTRY_COMPARE_WITH_TIMEOUT(toggle->accessibleName(), QStringLiteral("توسيع شريط التنقل"), 1500);
        QCOMPARE(toggle->text(), QStringLiteral("‹"));
        QCOMPARE(navigation.front()->accessibleName(), QStringLiteral("لوحة التحكم"));
        click(toggle);
        QTRY_VERIFY(!win().sidebarCollapsed());
        QCOMPARE(toggle->text(), QStringLiteral("›"));
        QCOMPARE(win().minimumWidth(), expandedMinimumWidth);
        QTRY_VERIFY_WITH_TIMEOUT(win().width() >= expandedMinimumWidth, 1500);
        QCOMPARE(preferences().value(QStringLiteral("ui/sidebarCollapsed")).toBool(), false);
        QCOMPARE(win().settingsButton()->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
        chooseLanguage(UiLanguage::English);

        click(toggle);
        QTRY_VERIFY(win().sidebarCollapsed());
        m_app.reset();
        m_app = std::make_unique<App>(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});
        win().resize(1280, 800);
        win().show();
        QVERIFY(QTest::qWaitForWindowExposed(&win()));
        QVERIFY(win().sidebarCollapsed());
        QCOMPARE(win().minimumWidth(), collapsedMinimumWidth);
        QCOMPARE(win().findChild<QFrame*>(QStringLiteral("appSidebar"))->width(), ThemeManager::scaled(72));
    }

    void shellUsesSingleV23SidebarAndKeepsActivityData() {
        QCOMPARE(win().windowTitle(), QStringLiteral("PhysicsOpticalAssistant"));
        auto* brandIcon = win().findChild<QLabel*>(QStringLiteral("appBrandMark"));
        QVERIFY(brandIcon);
        QCOMPARE(brandIcon->accessibleName(), QStringLiteral("PhysicsOpticalAssistant"));
        QVERIFY(!win().windowIcon().isNull());
        const QStringList labels = allLabelTexts(&win());
        for (const QString& expected : {QStringLiteral("PhysicsOpticalAssistant"),
                                        QStringLiteral("COMPUTATIONAL OPTICS / v%1").arg(QStringLiteral(PHY104_VERSION_STRING)), QStringLiteral("PAGES"),
                                        QStringLiteral("LAB SESSION")}) {
            bool found = false;
            for (const QString& label : labels) found |= label.contains(expected, Qt::CaseInsensitive);
            QVERIFY2(found, qPrintable("missing v2.3 sidebar label: " + expected));
        }
        QVERIFY(!win().findChild<QLabel*>(QStringLiteral("engineStatusIndicator")));
        for (const QString& label : labels) {
            QVERIFY2(!label.contains(QStringLiteral("ENGINE READY"), Qt::CaseInsensitive),
                     qPrintable(QStringLiteral("stale engine-ready indicator remains: ") + label));
        }
        for (const QString& label : labels) {
            QVERIFY2(!label.contains("TOOLS", Qt::CaseInsensitive), qPrintable("extra Tools group remains: " + label));
            QVERIFY2(!label.contains("RECENT ACTIVITY", Qt::CaseInsensitive), qPrintable("activity panel remains visible: " + label));
        }
        const auto nav = win().navButtons();
        QVERIFY(!nav.isEmpty());
        QCOMPARE(nav.size(), win().pageCount());
        for (QPushButton* button : nav) QCOMPARE(button->objectName(), QString("appNavItem"));
        auto* savedRunCount = win().findChild<QLabel*>("appSessionCount");
        QVERIFY(savedRunCount);
        const int countBefore = savedRunCount->text().toInt();
        auto* activity = win().activityLog();
        QVERIFY(activity && activity->objectName() == "activityLog");
        QVERIFY(activity->isHidden());                                      // kept as data, not a sidebar panel
        QVERIFY(activity->count() > 0);
        goTo(m_app->refraction);
        QTRY_VERIFY_WITH_TIMEOUT(activity->item(0)->text().contains("Refraction & TIR"), 1500);
        click(findControl(m_app->refraction, "calculate"));
        QTRY_VERIFY_WITH_TIMEOUT(activity->item(0)->text().contains("#"), 1500);
        QTRY_COMPARE_WITH_TIMEOUT(savedRunCount->text().toInt(), countBefore + 1, 1500);
    }
    void experimentPagesDoNotShowTheGuidedLabLauncher() {
        for (ExperimentBase* page : win().findChildren<ExperimentBase*>()) {
            QVERIFY2(page->findChild<QPushButton*>("guidedLabLaunch") == nullptr,
                     qPrintable(QStringLiteral("guided-lab launcher remains on %1").arg(page->experimentName())));
            QVERIFY(page->findChild<QWidget*>("guidedLabDialog") == nullptr);
        }
    }
    void dashboardOverviewStartsAtTheTopOfItsScrollableWorkspace() {
        win().resize(1536, 864);
        go(0);
        auto* dashboardScroll = m_app->dashboard->findChild<QScrollArea*>(QStringLiteral("dashboardScrollArea"));
        auto* dashboardBody = m_app->dashboard->findChild<QWidget*>(QStringLiteral("dashboardBody"));
        auto* dashboardCenter = m_app->dashboard->findChild<QWidget*>(QStringLiteral("dashboardCenter"));
        auto* experimentCount = m_app->dashboard->findChild<QLabel*>(QStringLiteral("experimentCount"));
        auto* metrics = experimentCount ? qobject_cast<QFrame*>(experimentCount->parentWidget()) : nullptr;
        QVERIFY(dashboardScroll && dashboardBody && dashboardCenter && metrics);
        QTRY_VERIFY(dashboardCenter->height() > 200);
        const int overviewTop = dashboardCenter->mapTo(dashboardBody, QPoint(0, 0)).y();
        const int metricsTop = metrics->mapTo(dashboardCenter, QPoint(0, 0)).y();
        QVERIFY2(overviewTop <= 2,
                 qPrintable(QStringLiteral("dashboard overview begins %1 px below its scroll content top").arg(overviewTop)));
        QVERIFY2(metricsTop <= 12,
                 qPrintable(QStringLiteral("dashboard metrics begin %1 px below the overview top").arg(metricsTop)));
    }

    void dashboardOnlyAllocatesHistorySpaceWhenRunsExist() {
        QCOMPARE(m_app->context().log.savedCalculations(), 0);
        auto* activityColumn = m_app->dashboard->findChild<QWidget*>(QStringLiteral("dashboardActivityColumn"));
        QVERIFY(activityColumn);
        QVERIFY(activityColumn->isHidden());

        goTo(m_app->refraction);
        click(findControl(m_app->refraction, "calculate"));
        QTRY_COMPARE_WITH_TIMEOUT(m_app->context().log.savedCalculations(), 1, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(!activityColumn->isHidden(), 1500);
        goTo(m_app->dashboard);
        QVERIFY(activityColumn->isVisibleTo(&win()));
    }

    void dashboardCategoryHeadingsWrapAtNarrowAndRtlWidths() {
        goTo(m_app->dashboard);
        const bool startedArabic = LanguageManager::instance().isArabic();
        if (!startedArabic) chooseLanguage(UiLanguage::Arabic);
        for (const auto& [logicalWidth, logicalHeight] : {QPair<int, int>{1080, 700}, {1280, 800}, {1536, 864}}) {
            const int width = ThemeManager::scaled(logicalWidth);
            win().resize(width, ThemeManager::scaled(logicalHeight));
            QApplication::processEvents();
            const auto featureCards = m_app->dashboard->findChildren<QFrame*>(QStringLiteral("cardHot"));
            QCOMPARE(featureCards.size(), 4);
            for (int i = 0; i < featureCards.size(); ++i) {
                // DashboardPage applies the shared QSS object name to each Designer kicker.
                auto* kicker = featureCards[i]->findChild<QLabel*>(QStringLiteral("cardKicker"));
                QVERIFY(kicker);
                QVERIFY(kicker->wordWrap());
                QVERIFY(kicker->hasHeightForWidth());
                QVERIFY(kicker->width() > 0);
                QCOMPARE(kicker->toolTip(), kicker->text());
                const QFontMetrics metrics(kicker->font());
                const QRect wrapped = metrics.boundingRect(
                    QRect(0, 0, kicker->contentsRect().width(), 1000), Qt::TextWordWrap, kicker->text());
                QVERIFY2(kicker->contentsRect().height() >= wrapped.height(),
                         qPrintable(QStringLiteral("dashboard kicker %1 needs %2 px but has %3 px at window width %4")
                                        .arg(i).arg(wrapped.height()).arg(kicker->contentsRect().height()).arg(width)));
            }
        }
        if (!startedArabic) chooseLanguage(UiLanguage::English);
    }

    void dashboardUsesAResponsiveExperimentGridAndSessionWorkspace() {
        win().resize(1536, 864);
        go(0);
        auto* dashboardCenter = m_app->dashboard->findChild<QWidget*>(QStringLiteral("dashboardCenter"));
        auto* browse = m_app->dashboard->findChild<QToolButton*>(QStringLiteral("browseExperiments"));
        const auto featureCards = m_app->dashboard->findChildren<QFrame*>(QStringLiteral("cardHot"));
        QVERIFY(dashboardCenter && browse && featureCards.size() == 4);
        auto* dashboardCenterLayout = qobject_cast<QVBoxLayout*>(dashboardCenter->layout());
        QVERIFY(dashboardCenterLayout);
        QCOMPARE(dashboardCenterLayout->stretch(1), 0);
        auto* featuredGrid = dashboardCenter->findChild<QGridLayout*>(QStringLiteral("featuredGridLayout"));
        QVERIFY(featuredGrid);
        QCOMPARE(featuredGrid->rowStretch(0), 0);

        const auto lastFeaturedColumn = [featuredGrid] {
            int lastColumn = -1;
            for (int i = 0; i < featuredGrid->count(); ++i) {
                int row = 0, column = 0, rowSpan = 0, columnSpan = 0;
                featuredGrid->getItemPosition(i, &row, &column, &rowSpan, &columnSpan);
                lastColumn = std::max(lastColumn, column + columnSpan - 1);
            }
            return lastColumn;
        };
        QTRY_COMPARE(lastFeaturedColumn(), 3);  // four generous cards across the full desktop workspace
        for (const char* name : {"experimentCount", "savedValue", "seriesValue"}) {
            auto* value = m_app->dashboard->findChild<QLabel*>(QString::fromLatin1(name));
            auto* card = value ? qobject_cast<QFrame*>(value->parentWidget()) : nullptr;
            QVERIFY(card);
            QTRY_VERIFY(card->height() >= ThemeManager::scaled(72));
            QVERIFY(value->property("dashboardMetricValue").toBool());
        }
        for (const char* name : {"metricTitle", "metricText", "cardKicker"}) {
            const auto labels = m_app->dashboard->findChildren<QLabel*>(QString::fromLatin1(name));
            QVERIFY(!labels.isEmpty());
            for (const QLabel* label : labels) {
                QVERIFY(label->wordWrap());
                QVERIFY(!label->toolTip().isEmpty());
            }
        }
        QTRY_VERIFY(featureCards.front()->height() >= ThemeManager::scaled(182));
        int featuredTop = std::numeric_limits<int>::max();
        for (QFrame* card : featureCards)
            featuredTop = std::min(featuredTop, card->mapTo(dashboardCenter, QPoint(0, 0)).y());
        QVERIFY(browse->mapTo(dashboardCenter, QPoint(0, 0)).y() < featuredTop);

        auto* sessionWorkspace = m_app->dashboard->findChild<QWidget*>(QStringLiteral("dashboardSessionWorkspace"));
        QVERIFY(sessionWorkspace);
        auto* sessionLayout = qobject_cast<QBoxLayout*>(sessionWorkspace->layout());
        QVERIFY(sessionLayout);
        QTRY_COMPARE(sessionLayout->direction(), QBoxLayout::LeftToRight);

        auto* comparisonBody = m_app->dashboard->findChild<QWidget*>(QStringLiteral("comparisonBody"));
        auto* comparisonControls = m_app->dashboard->findChild<QWidget*>(QStringLiteral("comparisonControls"));
        auto* comparisonChartHost = m_app->dashboard->findChild<QWidget*>(QStringLiteral("comparisonChartHost"));
        QVERIFY(comparisonBody && comparisonControls && comparisonChartHost);
        QTRY_VERIFY(comparisonControls->width() >= ThemeManager::scaled(170));
        QTRY_VERIFY(comparisonChartHost->width() >= 220);
        QCOMPARE(comparisonControls->mapTo(comparisonBody, QPoint(0, 0)).y(),
                 comparisonChartHost->mapTo(comparisonBody, QPoint(0, 0)).y());

        win().resize(1080, 700);
        QApplication::processEvents();
        QTRY_COMPARE(lastFeaturedColumn(), 1);  // compact windows keep the copy readable in two columns
        QTRY_COMPARE(sessionLayout->direction(), QBoxLayout::TopToBottom);

        QLabel* notebookTitle = nullptr;
        const QString notebookHeading = LanguageManager::instance().text(QStringLiteral("LAB NOTEBOOK"));
        for (QLabel* label : m_app->dashboard->findChildren<QLabel*>())
            if (label->text() == notebookHeading) { notebookTitle = label; break; }
        QVERIFY(notebookTitle);
        auto* notebookPanel = qobject_cast<QFrame*>(notebookTitle->parentWidget()->parentWidget());
        QVERIFY(notebookPanel);
        QTRY_VERIFY(notebookPanel->height() >= ThemeManager::scaled(150));
        QVERIFY(notebookPanel->maximumHeight() > notebookPanel->minimumHeight());
        QCOMPARE(notebookPanel->sizePolicy().verticalPolicy(), QSizePolicy::Preferred);
        QVERIFY(qApp->styleSheet().contains(QStringLiteral("QFrame#card")));
        win().resize(1536, 864);
        QApplication::processEvents();
        QTRY_COMPARE(sessionLayout->direction(), QBoxLayout::LeftToRight);
    }

    void dashboardCardsAndButtonsNavigate() {
        go(0);
        auto* dashboardScroll = m_app->dashboard->findChild<QScrollArea*>(QStringLiteral("dashboardScrollArea"));
        QVERIFY(dashboardScroll);
        dashboardScroll->verticalScrollBar()->setValue(0);
        QApplication::processEvents();
        const auto cards = m_app->dashboard->findChildren<QFrame*>("cardHot");
        QCOMPARE(cards.size(), 4);
        for (int i = 0; i < 4; ++i) {
            go(0);
            click(cards[i]);
            QCOMPARE(win().currentPage(), i + 1);
        }
        for (int i = 0; i < 4; ++i) {
            go(0);
            QVERIFY(cards[i]->focusPolicy() & Qt::TabFocus);
            QVERIFY(!cards[i]->accessibleName().isEmpty());
            cards[i]->setFocus(Qt::TabFocusReason);
            QTRY_VERIFY(cards[i]->hasFocus());
            QTest::keyClick(cards[i], i % 2 == 0 ? Qt::Key_Return : Qt::Key_Space);
            QCOMPARE(win().currentPage(), i + 1);
        }
        go(0);
        dashboardScroll->verticalScrollBar()->setValue(dashboardScroll->verticalScrollBar()->maximum());
        QApplication::processEvents();
        click(findButton(m_app->dashboard, "Open notes"));
        QCOMPARE(win().currentPage(), idx(m_app->notes));
        go(0);
        dashboardScroll->verticalScrollBar()->setValue(dashboardScroll->verticalScrollBar()->maximum());
        QApplication::processEvents();
        click(findButton(m_app->dashboard, "Export data"));
        QCOMPARE(win().currentPage(), idx(m_app->exportPage));
        auto* exportModes = m_app->exportPage->findChild<ModeTabs*>("exportModeTabs");
        QVERIFY(exportModes);
        QCOMPARE(exportModes->current(), 0);
    }
    void dashboardBrowseListsAllTwelveExperiments() {
        go(0);
        auto* browse = m_app->dashboard->findChild<QToolButton*>("browseExperiments");
        QVERIFY2(browse && browse->menu(), "the dashboard has no Browse all menu");
        QCOMPARE(browse->text(), QStringLiteral("Browse all 12"));
        QCOMPARE(browse->toolTip(), QStringLiteral("Open any of the 12 experiment screens"));
        const auto actions = browse->menu()->actions();
        QCOMPARE(actions.size(), 12);
        QVERIFY(actions[4]->text().contains("Malus' law"));
        QVERIFY(actions[5]->text().contains("Brewster angle"));
        QVERIFY(actions.back()->text().contains("Thick Lens & Aberration"));
        QCOMPARE(idx(m_app->polarization), 5);
        QCOMPARE(idx(m_app->brewster), 6);
        QCOMPARE(idx(m_app->singleSlit), 7);
        auto* count = m_app->dashboard->findChild<QLabel*>("experimentCount");
        QVERIFY(count);
        QCOMPARE(count->text(), QString("12"));
        QVERIFY(allLabelTexts(m_app->dashboard).contains("EXPERIMENTS"));
        actions[4]->trigger();
        QCOMPARE(win().currentPage(), idx(m_app->polarization));
        actions[5]->trigger();
        QCOMPARE(win().currentPage(), idx(m_app->brewster));
        actions.back()->trigger();
        QCOMPARE(win().currentPage(), idx(m_app->thickLens));
    }

    void dashboardRunNamesNavigateToSplitPolarizationPages() {
        AppContext& context = m_app->context();
        const std::pair<QString, QWidget*> cases[] = {
            {QStringLiteral("Malus' law"), m_app->polarization},
            {QStringLiteral("Brewster angle"), m_app->brewster},
            {QStringLiteral("Polarization (Malus & Brewster)"), m_app->polarization},
            {QStringLiteral("Polarization"), m_app->polarization},
        };
        QList<int> runIds;
        for (const auto& [name, page] : cases) {
            context.recordRun(name, QStringLiteral("saved %1 run").arg(name), QStringLiteral("result"), true);
            runIds << context.log.runs().back().id;
            QVERIFY(page);
        }
        go(0);
        auto* dashboardScroll = m_app->dashboard->findChild<QScrollArea*>(QStringLiteral("dashboardScrollArea"));
        auto* activityScroll = m_app->dashboard->findChild<QScrollArea*>(QStringLiteral("activityLogScroll"));
        QVERIFY(dashboardScroll && activityScroll);
        dashboardScroll->verticalScrollBar()->setValue(dashboardScroll->verticalScrollBar()->maximum());
        QApplication::processEvents();

        for (int i = 0; i < runIds.size(); ++i) {
            QFrame* row = nullptr;
            for (QFrame* candidate : m_app->dashboard->findChildren<QFrame*>(QStringLiteral("logRow")))
                if (candidate->property("runId").toInt() == runIds[i]) row = candidate;
            QVERIFY(row);
            activityScroll->ensureWidgetVisible(row);
            QApplication::processEvents();
            click(row);
            QCOMPARE(win().currentPage(), idx(cases[i].second));
            go(0);
            dashboardScroll->verticalScrollBar()->setValue(dashboardScroll->verticalScrollBar()->maximum());
            QApplication::processEvents();
        }
    }

    void dashboardActivityRowsShowFullTextAndStatusColours() {
        AppContext& ctx = m_app->context();
        const QString description = QStringLiteral("A deliberately long experiment description that wraps instead of being ellipsized");
        const QString result = QStringLiteral("The full measured result is retained across the activity row instead of being shortened with an ellipsis.");
        ctx.recordRun(QStringLiteral("Refraction & TIR"), description, result, true);
        const int validId = ctx.log.runs().back().id;
        ctx.recordRun(QStringLiteral("Refraction & TIR"), description, result, false);
        const int invalidId = ctx.log.runs().back().id;
        go(0);

        const QString styleSheet = qApp->styleSheet();
        const auto ruleBlock = [&styleSheet](const QString& selector) {
            const QRegularExpression expression(QRegularExpression::escape(selector) + QStringLiteral("\\s*\\{([^}]*)\\}"));
            const auto match = expression.match(styleSheet);
            return match.hasMatch() ? match.captured(1) : QString();
        };
        const Theme& theme = ThemeManager::instance().theme();
        const QString savedRunListStyle =
            ruleBlock(QStringLiteral("QScrollArea#runListScroll, QWidget#runListContainer"));
        const QString rowStyle = ruleBlock(QStringLiteral("QFrame#logRow"));
        const QString rowInteractionStyle =
            ruleBlock(QStringLiteral("QFrame#logRow:hover, QFrame#logRow[selected=\"true\"]"));
        QVERIFY(savedRunListStyle.contains(QStringLiteral("background: %1;").arg(theme.surface.name())));
        QVERIFY(rowStyle.contains(QStringLiteral("background: %1;").arg(theme.surface.name())));
        QVERIFY(rowInteractionStyle.contains(QStringLiteral("background: %1;").arg(theme.surfaceHover.name())));
        QVERIFY(rowInteractionStyle.contains(QStringLiteral("border-color: %1;").arg(theme.accentPrimaryMark.name())));

        auto findRow = [this](int runId) -> QFrame* {
            for (QFrame* row : m_app->dashboard->findChildren<QFrame*>("logRow"))
                if (row->property("runId").toInt() == runId) return row;
            return nullptr;
        };
        for (const auto& [runId, valid, color] : {
                 std::tuple<int, bool, QColor>{validId, true, QColor("#b8bb26")},
                 std::tuple<int, bool, QColor>{invalidId, false, QColor("#ff7a66")}}) {
            auto* row = findRow(runId);
            QVERIFY(row);
            auto* experiment = row->findChild<QLabel*>("logExperiment");
            auto* rowResult = row->findChild<QLabel*>("logResult");
            auto* status = row->findChild<QLabel*>("logStatus");
            QVERIFY(experiment && rowResult && status);
            QCOMPARE(experiment->text(), description);
            QCOMPARE(rowResult->text(), result);
            QVERIFY(experiment->wordWrap() && rowResult->wordWrap());
            QCOMPARE(status->accessibleName(), valid ? QStringLiteral("Valid run") : QStringLiteral("Invalid run"));
            QCOMPARE(status->property("valid").toBool(), valid);
            QVERIFY(qApp->styleSheet().contains(color.name()));
        }
    }

    void graphingPagePlotsExperimentAndCustomData() {
        // A published experiment sweep, seeded the way experiment pages publish theirs.
        Snapshot snap;
        snap.experiment = "Prism sweep";
        snap.series.name = "Prism sweep";
        snap.series.description = "Crown glass prism";
        snap.series.headers = {"angle (degrees)", "deviation (degrees)", "σ deviation (degrees)"};
        snap.series.rows = {{40.0, 1.62, 0.02}, {50.0, 1.58, 0.03}, {60.0, 1.66, 0.02}};
        m_app->context().publish(snap);

        goTo(m_app->graphing);
        auto* chart = m_app->graphing->findChild<LineChart*>(QStringLiteral("graphChart"));
        QVERIFY(chart);

        // Start from a clean worksheet: drop the layer the page opened with.
        // (Panel::addHeaderWidget names every header button "panelHeaderAction", so the remove
        // button is found by its tooltip, which is also what a screen-reader user hears.)
        QToolButton* removeFirst = nullptr;
        for (QToolButton* candidate : m_app->graphing->findChildren<QToolButton*>())
            if (candidate->toolTip() == QStringLiteral("Remove this series")) { removeFirst = candidate; break; }
        QVERIFY(removeFirst);
        QTest::mouseClick(removeFirst, Qt::LeftButton, Qt::NoModifier, removeFirst->rect().center());
        QTRY_COMPARE(m_app->graphing->plottedSeriesCount(), 0);

        auto* add = m_app->graphing->findChild<QPushButton*>(QStringLiteral("graphAddSeries"));
        QVERIFY(add);
        QTest::mouseClick(add, Qt::LeftButton, Qt::NoModifier, add->rect().center());
        const auto datasets = m_app->graphing->findChildren<QComboBox*>(QStringLiteral("graphDataset"));
        QVERIFY(!datasets.isEmpty());
        QComboBox* dataset = datasets.last();
        const int at = dataset->findData(QStringLiteral("Prism sweep"));
        QVERIFY(at >= 0);
        chooseItem(dataset, at);

        QTRY_COMPARE(m_app->graphing->plottedSeriesCount(), 1);
        QCOMPARE(chart->xAxisLabel(), QStringLiteral("angle (degrees)"));   // units preserved verbatim
        QCOMPARE(chart->yAxisLabel(), QStringLiteral("deviation (degrees)"));
        QVERIFY(!chart->series().isEmpty());
        QCOMPARE(chart->series().first().points.size(), 3);
        QCOMPARE(chart->series().first().yUncertainties.size(), 3);          // the σ column became 1σ bars
        QVERIFY(chart->series().first().yUncertainties.first() > 0.0);

        // The same layer can switch to hand-typed points with its own axis labels.
        const int customAt = dataset->findData(QString());
        QVERIFY(customAt >= 0);
        chooseItem(dataset, customAt);
        auto* points = m_app->graphing->findChild<QPlainTextEdit*>(QStringLiteral("graphCustomPoints"));
        auto* xLabel = m_app->graphing->findChild<QLineEdit*>(QStringLiteral("graphCustomXLabel"));
        auto* yLabel = m_app->graphing->findChild<QLineEdit*>(QStringLiteral("graphCustomYLabel"));
        QVERIFY(points && xLabel && yLabel);
        xLabel->setText(QStringLiteral("stage (mm)"));
        yLabel->setText(QStringLiteral("fringe (mm)"));
        points->setPlainText(QStringLiteral("0, 0\n1, 1\n2, 4\n"));
        QTRY_COMPARE(m_app->graphing->plottedSeriesCount(), 1);
        QCOMPARE(chart->series().first().points.size(), 3);
        QCOMPARE(chart->xAxisLabel(), QStringLiteral("stage (mm)"));
        QCOMPARE(chart->yAxisLabel(), QStringLiteral("fringe (mm)"));

        // Malformed points are reported in the editor, not plotted.
        points->setPlainText(QStringLiteral("1 2\n3\n"));
        QTRY_COMPARE(m_app->graphing->plottedSeriesCount(), 0);
        auto* error = m_app->graphing->findChild<QLabel*>(QStringLiteral("graphCustomError"));
        QVERIFY(error && !error->text().isEmpty());
    }

    void newtonRingDiametersAndGraphPatternShareTheSameSamples() {
        goTo(m_app->newton);
        click(findControl(m_app->newton, QStringLiteral("resetParameters")));
        auto* canvas = m_app->newton->findChild<NewtonCanvas*>();
        auto* centralGap = m_app->newton->findChild<UnitField*>(QString::fromLatin1(FieldIds::newtonCentralGap));
        auto* viewing = comboWith(m_app->newton, QStringLiteral("Transmitted light"));
        QVERIFY(canvas && centralGap && viewing);

        centralGap->setValue(600.0, 0);
        click(findControl(m_app->newton, QStringLiteral("calculate")));
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->newton), QStringLiteral("1.0954 mm"), 1500);

        auto* graphChart = m_app->graphing->findChild<LineChart*>(QStringLiteral("graphChart"));
        auto* graphPattern = m_app->graphing->findChild<NewtonRingPatternWidget*>(QStringLiteral("graphNewtonRingPattern"));
        auto* dataset = m_app->graphing->findChild<QComboBox*>(QStringLiteral("graphDataset"));
        auto* view = m_app->graphing->findChild<QComboBox*>(QStringLiteral("graphDataView"));
        QVERIFY(graphChart && graphPattern && dataset && view);
        const int newtonAt = dataset->findData(QStringLiteral("Newton's Rings"));
        QVERIFY(newtonAt >= 0);
        chooseItem(dataset, newtonAt);
        QCOMPARE(view->currentData().toInt(), 1); // Newton defaults to its new diameter series.
        chooseItem(view, 0);
        QCOMPARE(graphChart->xAxisLabel(), QStringLiteral("m (order)"));
        QCOMPARE(graphChart->yAxisLabel(), QStringLiteral("rₘ² (mm²)")); // legacy model chart remains available.
        QVERIFY(!graphPattern->isVisibleTo(m_app->graphing));
        chooseItem(view, 1);

        auto checkSharedView = [this, canvas, graphChart, graphPattern](bool transmitted, double expectedSelectedMm) {
            QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->newton), QString::number(expectedSelectedMm, 'f', 4) + QStringLiteral(" mm"), 1500);
            const Snapshot* snapshot = m_app->context().log.snapshot("Newton's Rings");
            QVERIFY(snapshot);
            QVERIFY(snapshot->series.id == WaveExperiments::kNewtonRingDiameterSeriesId);
            const std::vector<NewtonRingSample> canvasSamples = canvas->ringSamples();
            QVERIFY(!canvasSamples.empty());
            const int selectedOrder = static_cast<int>(std::lround(canvas->input().order));
            const auto selectedSample = std::find_if(canvasSamples.begin(), canvasSamples.end(),
                [selectedOrder](const NewtonRingSample& sample) { return sample.order == selectedOrder; });
            QVERIFY(selectedSample != canvasSamples.end());
            QVERIFY(std::abs(selectedSample->radiusMm - expectedSelectedMm) < 5e-5);
            QCOMPARE(snapshot->series.rows.size(), canvasSamples.size());
            const QImage renderedNewtonCanvas = canvas->grab().toImage();
            QVERIFY(!renderedNewtonCanvas.isNull());

            goTo(m_app->graphing);
            QTRY_COMPARE(m_app->graphing->plottedSeriesCount(), 1);
            QVERIFY(graphPattern->isVisibleTo(m_app->graphing));
            QCOMPARE(graphPattern->isTransmitted(), transmitted);
            QCOMPARE(graphPattern->samples().size(), canvasSamples.size());
            QCOMPARE(graphChart->xAxisLabel(), QStringLiteral("m (dark-ring order)"));
            QCOMPARE(graphChart->yAxisLabel(), QStringLiteral("Dₘ (mm)"));
            QVERIFY(!graphChart->series().isEmpty());
            const QList<QPointF>& plottedPoints = graphChart->series().first().points;
            QCOMPARE(plottedPoints.size(), static_cast<qsizetype>(canvasSamples.size()));

            for (std::size_t i = 0; i < canvasSamples.size(); ++i) {
                const NewtonRingSample& sample = canvasSamples[i];
                const std::vector<double>& row = snapshot->series.rows[i];
                QVERIFY(row.size() >= 4);
                QCOMPARE(static_cast<int>(row[0]), sample.order);
                QVERIFY(std::abs(row[1] - sample.diameterMm) < 1e-12);
                QVERIFY(std::abs(row[2] - sample.radiusMm) < 1e-12);
                QVERIFY(std::abs(row[3] - sample.phaseOrder) < 1e-12);
                QCOMPARE(graphPattern->samples()[i].order, sample.order);
                QVERIFY(std::abs(graphPattern->samples()[i].phaseOrder - sample.phaseOrder) < 1e-12);
                QVERIFY(std::abs(graphPattern->samples()[i].radiusMm - sample.radiusMm) < 1e-12);
                QVERIFY(std::abs(graphPattern->samples()[i].diameterMm - sample.diameterMm) < 1e-12);
                QVERIFY(std::abs(plottedPoints.at(static_cast<qsizetype>(i)).x() - sample.order) < 1e-12);
                QVERIFY(std::abs(plottedPoints.at(static_cast<qsizetype>(i)).y() - sample.diameterMm) < 1e-12);
            }
            QCOMPARE(canvasSamples.front().order, 2); // t₀ removes orders 0 and 1 from the pattern.
            QVERIFY(std::abs(canvasSamples.front().radiusMm - (transmitted ? std::sqrt(0.3) : 0.0)) < 1e-12);
            const QImage renderedPattern = graphPattern->grab().toImage();
            QVERIFY(!renderedPattern.isNull());
        };

        checkSharedView(false, 1.0954);
        goTo(m_app->newton);
        chooseItem(viewing, 1);
        checkSharedView(true, 1.2247);
    }

    void dashboardComparesAndDeletesSavedRuns() {
        AppContext& ctx = m_app->context();
        const int before = ctx.log.savedCalculations();
        for (int i = 0; i < 2; ++i) {
            Snapshot snap;
            snap.experiment = "Prism sweep";
            snap.series.name = i == 0 ? "Sweep A" : "Sweep B";
            snap.series.headers = {"d_o (mm)", "d_i (mm)"};
            snap.series.rows = {{10.0, 0.0}, {20.0, 12.0 + i}, {30.0, 10.0 + i}};
            ctx.publish(snap);
            ctx.recordRun(QStringLiteral("Prism sweep"), i == 0 ? "first setting" : "second setting", "n = 1.5", true);
        }
        QCOMPARE(ctx.log.savedCalculations(), before + 2);
        const int newest = ctx.log.runs().back().id;
        QVERIFY(ctx.log.runs().back().id > 0 && ctx.log.runs().back().series.rows.size() == 3);   // the sweep travelled with the run
        go(0);
        auto* dashboardScroll = m_app->dashboard->findChild<QScrollArea*>(QStringLiteral("dashboardScrollArea"));
        QVERIFY(dashboardScroll);
        const auto scrollToDashboardBottom = [&] {
            dashboardScroll->verticalScrollBar()->setValue(dashboardScroll->verticalScrollBar()->maximum());
            QApplication::processEvents();
        };

        // The dashboard's comparison panel overlays checked saved runs without a separate tab.
        auto* comparisonFilter = m_app->dashboard->findChild<QComboBox*>("comparisonFilter");
        QVERIFY(comparisonFilter);
        chooseItem(comparisonFilter, comparisonFilter->findData(QStringLiteral("Prism sweep")));
        auto* comparisonChart = m_app->dashboard->findChild<LineChart*>("runComparisonChart");
        QVERIFY(comparisonChart);
        QCOMPARE(comparisonChart->yAxisMinimum(), 0.0);
        QList<QCheckBox*> selectedRuns;
        for (auto* check : m_app->dashboard->findChildren<QCheckBox*>())
            if (check->property("runId").isValid()) selectedRuns << check;
        QCOMPARE(selectedRuns.size(), 2);
        QVERIFY(selectedRuns[0]->isChecked() && selectedRuns[1]->isChecked());

        // Unchecking a run must survive the widget rebuild triggered by toggling,
        // and switching filters must not reset its checked state.
        const int uncheckedRunId = selectedRuns[0]->property("runId").toInt();
        selectedRuns[0]->setChecked(false);
        QApplication::processEvents();
        auto runCheck = [this](int id) -> QCheckBox* {
            for (auto* check : m_app->dashboard->findChildren<QCheckBox*>())
                if (check->property("runId").toInt() == id) return check;
            return nullptr;
        };
        QVERIFY(runCheck(uncheckedRunId));
        QVERIFY(!runCheck(uncheckedRunId)->isChecked());
        chooseItem(comparisonFilter, 0);  // All experiments
        chooseItem(comparisonFilter, comparisonFilter->findData(QStringLiteral("Prism sweep")));
        QVERIFY(runCheck(uncheckedRunId));
        QVERIFY(!runCheck(uncheckedRunId)->isChecked());

        // Selecting a row in the activity log enables deletion of that saved run.
        QFrame* newestRow = nullptr;
        for (auto* row : m_app->dashboard->findChildren<QFrame*>("logRow"))
            if (row->property("runId").toInt() == newest) newestRow = row;
        QVERIFY2(newestRow, "the newest run is listed in the activity log");
        scrollToDashboardBottom();
        click(newestRow);
        go(0);
        scrollToDashboardBottom();
        QPushButton* del = findButton(m_app->dashboard, "Delete selected");
        QVERIFY(del && del->isEnabled());
        click(del);
        QApplication::processEvents();
        scrollToDashboardBottom();
        // The run is not gone yet: deleting it cannot be undone, so the dashboard asks first, in a bar
        // inside the panel rather than a modal dialog that has to be dismissed.
        QCOMPARE(ctx.log.savedCalculations(), before + 2);
        auto* confirmBar = m_app->dashboard->findChild<QFrame*>(QStringLiteral("confirmBar"));
        auto* confirmDelete = m_app->dashboard->findChild<QPushButton*>(QStringLiteral("confirmDelete"));
        auto* confirmCancel = m_app->dashboard->findChild<QPushButton*>(QStringLiteral("confirmCancel"));
        QVERIFY(confirmBar && confirmDelete && confirmCancel);
        QVERIFY(confirmBar->isVisible());
        QCOMPARE(confirmDelete->text(), LanguageManager::instance().text("Delete selected"));
        auto* confirmMessage = confirmBar->findChild<QLabel*>(QStringLiteral("caption"));
        auto* confirmActions = confirmBar->findChild<QWidget*>(QStringLiteral("confirmActionRow"));
        QVERIFY(confirmMessage && confirmActions);
        const auto confirmControlsFit = [&] {
            QApplication::processEvents();
            const QRect bounds = confirmBar->rect();
            for (QWidget* control : {static_cast<QWidget*>(confirmMessage), confirmActions,
                                     static_cast<QWidget*>(confirmDelete), static_cast<QWidget*>(confirmCancel)}) {
                const QRect mapped(control->mapTo(confirmBar, QPoint(0, 0)), control->size());
                if (!bounds.contains(mapped)) return false;
            }
            return !confirmDelete->geometry().intersects(confirmCancel->geometry()) &&
                   confirmMessage->geometry().bottom() < confirmActions->geometry().top();
        };
        QVERIFY2(confirmControlsFit(), "confirmation text and actions should have separate rows wholly inside the pill");
        win().resize(1080, 700); // MainWindow's declared minimum size is the narrow layout target.
        QApplication::processEvents();
        scrollToDashboardBottom();
        QCOMPARE(win().size(), QSize(1080, 700));
        QVERIFY2(confirmControlsFit(), "confirmation controls should remain contained at the compact minimum window size");
        win().resize(1280, 800);
        QApplication::processEvents();
        scrollToDashboardBottom();
        click(confirmCancel);                                        // a misclick stays reversible
        QApplication::processEvents();
        QCOMPARE(ctx.log.savedCalculations(), before + 2);
        QVERIFY(!confirmBar->isVisible());

        click(del);
        QApplication::processEvents();
        scrollToDashboardBottom();
        QVERIFY(confirmBar->isVisible());
        click(confirmDelete);
        QApplication::processEvents();
        QCOMPARE(ctx.log.savedCalculations(), before + 1);
        QVERIFY(ctx.log.runs().back().id < newest);
        QVERIFY(QFile::exists(databaseFile()));                      // the deletion was committed to SQLite
        QVERIFY(!confirmBar->isVisible());

        // "Clear all" destroys every saved run, so it asks the same way and says how much is at stake.
        scrollToDashboardBottom();
        click(findButton(m_app->dashboard, "Clear all"));
        QApplication::processEvents();
        scrollToDashboardBottom();
        QVERIFY(confirmBar->isVisible());
        QVERIFY(confirmBar->findChild<QLabel*>(QStringLiteral("caption"))->text().contains("every"));
        QCOMPARE(ctx.log.savedCalculations(), before + 1);
        click(confirmCancel);
        QApplication::processEvents();
        QVERIFY(!confirmBar->isVisible());
    }
    void newSessionClearsEverythingAndResetsExperiments() {
        AppContext& ctx = m_app->context();
        const int sessionBefore = ctx.log.sessionNumber();

        // Seed a session worth discarding: two saved runs, session notes, and Equation Lab
        // equations whose debounced write is still pending when the button is pressed.
        ctx.recordRun("Refraction & TIR", "Glass → air / 30°", "θ₂ = 48.5904°", true);
        ctx.recordRun("Prisms", "Single ray", "δmin = 37.1808°", true);
        ctx.setNotes("# Session notes\n- n = 1.5");
        ctx.setEquations({std::string("x = 1")});
        QCOMPARE(ctx.log.savedCalculations(), 2);
        QVERIFY(ctx.equationsSavePending());   // the Equation Lab write waits out its typing pause

        // Move an experiment field away from its default so the reset has something to undo.
        goTo(m_app->polarization);
        auto* intensity = m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::incidentIntensity));
        QVERIFY(intensity);
        const double defaultIntensity = intensity->value();
        intensity->setValue(defaultIntensity + 777.0, intensity->decimals());
        QApplication::processEvents();
        QCOMPARE(intensity->value(), defaultIntensity + 777.0);

        go(0);
        auto* dashboardScroll = m_app->dashboard->findChild<QScrollArea*>(QStringLiteral("dashboardScrollArea"));
        QVERIFY(dashboardScroll);
        const auto scrollToDashboardBottom = [&] {
            dashboardScroll->verticalScrollBar()->setValue(dashboardScroll->verticalScrollBar()->maximum());
            QApplication::processEvents();
        };
        auto* confirmBar = m_app->dashboard->findChild<QFrame*>(QStringLiteral("confirmBar"));
        auto* confirmYes = m_app->dashboard->findChild<QPushButton*>(QStringLiteral("confirmDelete"));
        auto* confirmCancel = m_app->dashboard->findChild<QPushButton*>(QStringLiteral("confirmCancel"));
        QVERIFY(confirmBar && confirmYes && confirmCancel);
        auto* newSession = findButton(m_app->dashboard, "New session");
        QVERIFY(newSession);

        scrollToDashboardBottom();
        click(newSession);
        QApplication::processEvents();
        scrollToDashboardBottom();
        // Pending work is flushed before the question is asked; nothing is discarded yet.
        QVERIFY(!ctx.equationsSavePending());
        QVERIFY(confirmBar->isVisible());
        QCOMPARE(confirmYes->text(), LanguageManager::instance().text("Start new session"));
        QVERIFY(confirmBar->findChild<QLabel*>(QStringLiteral("caption"))->text().contains("permanently deleted"));
        QCOMPARE(ctx.log.savedCalculations(), 2);

        click(confirmCancel);   // protection: saying no keeps the whole session
        QApplication::processEvents();
        QCOMPARE(ctx.log.savedCalculations(), 2);
        QCOMPARE(ctx.log.sessionNumber(), sessionBefore);
        QVERIFY(!ctx.log.notes().empty() && !ctx.log.equations().empty());

        scrollToDashboardBottom();
        click(newSession);
        QApplication::processEvents();
        scrollToDashboardBottom();
        click(confirmYes);
        QApplication::processEvents();

        QCOMPARE(ctx.log.savedCalculations(), 0);                    // the runs are gone
        QVERIFY(ctx.log.notes().empty() && ctx.log.equations().empty());
        QCOMPARE(ctx.log.sessionNumber(), sessionBefore + 1);        // ...under the next session number
        QCOMPARE(win().currentPage(), 0);                            // still on the dashboard
        auto* sessionMeta = m_app->dashboard->findChild<QLabel*>(QStringLiteral("panelMeta"));
        QVERIFY(sessionMeta);
        QCOMPARE(sessionMeta->text().trimmed(),
                 QString::number(sessionBefore + 1).rightJustified(2, QLatin1Char('0')));
        goTo(m_app->notes);
        auto* workspace = m_app->notes->findChild<MarkdownWorkspace*>();
        QVERIFY(workspace);
        QVERIFY(workspace->markdown().trimmed().isEmpty());          // the editor was reloaded empty
        goTo(m_app->polarization);
        QCOMPARE(intensity->value(), defaultIntensity);              // the experiment is back to its default
    }

    void pagesFillTheWindowInsteadOfACentredColumn() {
        win().resize(1920, 1000);                                          // wider than the old 1500 px cap
        QApplication::processEvents();
        go(0);
        auto* inner = m_app->dashboard->findChild<QWidget*>("pageInner");
        QVERIFY2(inner, "the page container is missing");
        QVERIFY2(inner->width() >= 1500 && inner->width() >= m_app->dashboard->width() - 2,
                 qPrintable(QString("page content is %1 px wide in a %2 px page").arg(inner->width()).arg(m_app->dashboard->width())));
        win().resize(1280, 800);
        QApplication::processEvents();
    }
    void experimentColumnsBecomeAccessibleTabsOnCompactWindows() {
        auto* tabs = m_app->prisms->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        QVERIFY(tabs);
        goTo(m_app->prisms);
        win().resize(1920, 1000);
        QApplication::processEvents();
        QTRY_VERIFY_WITH_TIMEOUT(m_app->prisms->width() > ThemeManager::scaled(1048), 1500);
        QTRY_VERIFY_WITH_TIMEOUT(!tabs->isVisibleTo(&win()), 1500);

        win().resize(1080, 720);
        QApplication::processEvents();
        QVERIFY(tabs->isVisibleTo(&win()));
        QTRY_COMPARE_WITH_TIMEOUT(tabs->count(), 3, 2000);
        QCOMPARE(tabs->tabText(0), QStringLiteral("Controls"));
        QCOMPARE(tabs->tabText(1), QStringLiteral("Diagram"));
        QCOMPARE(tabs->tabText(2), QStringLiteral("Results"));
        toggleLanguage();
        // Retranslation settles once the language change has propagated through the page
        // (and any in-flight page fade has completed), not necessarily by the next event pass.
        QTRY_COMPARE_WITH_TIMEOUT(tabs->tabText(0), QStringLiteral("عناصر التحكم"), 2000);
        QTRY_COMPARE_WITH_TIMEOUT(tabs->tabText(1), QStringLiteral("المخطط"), 2000);
        QTRY_COMPARE_WITH_TIMEOUT(tabs->tabText(2), QStringLiteral("النتائج"), 2000);
        toggleLanguage();

        auto* controls = m_app->prisms->findChild<QScrollArea*>(QStringLiteral("prismControlsScroll"));
        auto* prism = m_app->prisms->findChild<PrismCanvas*>();
        QVERIFY(controls && prism);
        tabs->setCurrentIndex(0);
        QVERIFY(controls->isVisibleTo(&win()));
        tabs->setCurrentIndex(1);
        QVERIFY(prism->isVisibleTo(&win()));
        tabs->setCurrentIndex(2);
        QVERIFY(tabs->currentWidget()->isVisibleTo(&win()));

        win().resize(1920, 1000);
        QApplication::processEvents();
        QTRY_VERIFY_WITH_TIMEOUT(!tabs->isVisibleTo(&win()), 1500);
    }
    void keyboardShortcutsAreInstalled() {
        const QStringList keys = win().shortcutKeys();
        for (const char* sequence : {"Ctrl+S", "Ctrl+P", "Ctrl+Return", "Ctrl+1", "Ctrl+9", "Ctrl+Tab", "M"}) {
            const QString expected = QKeySequence(sequence).toString(QKeySequence::NativeText);
            QVERIFY2(keys.contains(expected), qPrintable("missing shortcut: " + QString(sequence)));
        }
    }
    void soundMuteShortcutUpdatesStatusAndDoesNotStealTypedM() {
        SoundManager* sounds = win().soundManager();
        QLabel* status = win().findChild<QLabel*>(QStringLiteral("soundMuteStatus"));
        QVERIFY(sounds && status);
        QVERIFY(!sounds->isMuted());
        QCOMPARE(status->text(), LanguageManager::instance().text(QStringLiteral("Sound effects: On")));

        goTo(m_app->calculator);
        QLineEdit* input = m_app->calculator->findChild<QLineEdit*>(QStringLiteral("lcdInput"));
        QVERIFY(input);
        input->clear();
        input->setFocus();
        QTest::keyClick(input, Qt::Key_M);
        QVERIFY(!sounds->isMuted());
        QCOMPARE(input->text(), QStringLiteral("m")); // the shortcut must not consume editor text
        input->clear();

        win().navButtons().front()->setFocus();
        QTest::keyClick(win().navButtons().front(), Qt::Key_M);
        QVERIFY(sounds->isMuted());
        QVERIFY(preferences().value(QStringLiteral("sound/muted"), false).toBool());
        QCOMPARE(status->text(), LanguageManager::instance().text(QStringLiteral("Sound effects: Muted")));

        toggleLanguage();
        QVERIFY(status->text().contains(QChar(0x0645))); // the status remains translated in Arabic
        QTest::keyClick(win().navButtons().front(), Qt::Key_M);
        QVERIFY(!sounds->isMuted());
        toggleLanguage();
    }
    void helpDialogRendersEquationsAsLatexWithAccessibleText() {
        if (LanguageManager::instance().isArabic()) toggleLanguage();
        goTo(m_app->newton);
        QToolButton* help = nullptr;
        for (QToolButton* button : m_app->newton->findChildren<QToolButton*>())
            if (button->toolTip().contains(QStringLiteral("How to use — Newton's Rings"))) help = button;
        QVERIFY(help);
        bool inspected = false;
        int equationCount = 0;
        bool allHaveLatexAndName = true;
        bool sawRingRadius = false;
        QTimer::singleShot(50, this, [&]() {
            auto* dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dlg) return;
            const QList<LatexWidget*> equations =
                dlg->template findChildren<LatexWidget*>(QStringLiteral("helpEquation"));
            equationCount = equations.size();
            for (const LatexWidget* equation : equations) {
                if (equation->latex().isEmpty() || equation->accessibleName().isEmpty())
                    allHaveLatexAndName = false;
                if (equation->accessibleName().contains(QStringLiteral("r² = R"))) sawRingRadius = true;
            }
            inspected = true;
            dlg->accept();
        });
        help->click();
        QVERIFY(inspected);
        QVERIFY(equationCount >= 2);
        QVERIFY(allHaveLatexAndName);
        QVERIFY(sawRingRadius);
    }

    void studentGuideFollowsLanguageSelection() {
        auto* settings = win().settingsButton();
        QVERIFY(settings && settings->menu());
        QAction* guide = settings->menu()->findChild<QAction*>(QStringLiteral("settingsStudentGuideAction"));
        QVERIFY(guide);
        const auto captureGuideText = [&]() {
            QStringList texts;
            QTimer::singleShot(50, this, [&]() {
                auto* dlg = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dlg) return;
                for (QLabel* label : dlg->template findChildren<QLabel*>()) texts += label->text();
                dlg->accept();
            });
            guide->trigger();
            return texts.join(QLatin1Char('\n'));
        };
        if (LanguageManager::instance().isArabic()) toggleLanguage();
        QVERIFY(captureGuideText().contains(QStringLiteral("How to get the most from the physics program")));
        toggleLanguage();
        QVERIFY(captureGuideText().contains(QStringLiteral("كيف تستفيد من برنامج الفيزياء")));
        toggleLanguage();
    }

    void settingsMenuCanMuteSoundEffectsAndStayInSync() {
        auto* settings = win().settingsButton();
        QVERIFY(settings && settings->menu());
        QAction* muteAction = settings->menu()->findChild<QAction*>(QStringLiteral("settingsMuteSoundAction"));
        QVERIFY(muteAction && muteAction->isCheckable());
        SoundManager* sounds = win().soundManager();
        QVERIFY(sounds);
        sounds->setMuted(false);
        QVERIFY(!sounds->isMuted());
        QVERIFY(!muteAction->isChecked());

        muteAction->trigger();
        QVERIFY(sounds->isMuted());
        QVERIFY(muteAction->isChecked());
        QVERIFY(preferences().value(QStringLiteral("sound/muted"), false).toBool());

        sounds->setMuted(false);
        QVERIFY(!muteAction->isChecked());
        QVERIFY(!preferences().value(QStringLiteral("sound/muted"), true).toBool());
    }
    void settingsMenuControlsAndPersistsSoundVolume() {
        QToolButton* settings = win().settingsButton();
        QVERIFY(settings && settings->menu());
        QMenu* volumeMenu = settings->menu()->findChild<QMenu*>(QStringLiteral("settingsSoundVolumeMenu"));
        QVERIFY(volumeMenu);
        // QWidgetAction creates its default widget when the submenu is shown.
        volumeMenu->popup(QPoint(0, 0));
        QApplication::processEvents();
        QSlider* volumeSlider = settings->menu()->findChild<QSlider*>(QStringLiteral("settingsSoundVolumeSlider"));
        QLabel* volumeValue = settings->menu()->findChild<QLabel*>(QStringLiteral("settingsSoundVolumeValue"));
        QVERIFY(volumeSlider && volumeValue);
        QCOMPARE(volumeSlider->minimum(), 0);
        QCOMPARE(volumeSlider->maximum(), 100);
        QCOMPARE(volumeSlider->value(), 65);
        QCOMPARE(volumeValue->text(), QStringLiteral("65%"));
        QCOMPARE(volumeSlider->accessibleName(), LanguageManager::instance().text(QStringLiteral("Sound volume")));

        SoundManager* sounds = win().soundManager();
        QVERIFY(sounds);
        QCOMPARE(sounds->volume(), 0.65F);
        volumeSlider->setValue(37);
        QCOMPARE(sounds->volume(), 0.37F);
        QCOMPARE(volumeValue->text(), QStringLiteral("37%"));
        QCOMPARE(preferences().value(QStringLiteral("sound/volume"), -1).toInt(), 37);

        sounds->setVolume(0.42F);
        QCOMPARE(volumeSlider->value(), 42);
        QCOMPARE(volumeValue->text(), QStringLiteral("42%"));
        QCOMPARE(preferences().value(QStringLiteral("sound/volume"), -1).toInt(), 42);

        toggleLanguage();
        QCOMPARE(volumeSlider->accessibleName(), LanguageManager::instance().text(QStringLiteral("Sound volume")));
        QVERIFY(volumeSlider->accessibleName().contains(QChar(0x0645)));
        toggleLanguage();
        volumeMenu->hide();
    }
    void soundManagerClampsVolumeAndOnlyReportsStateTransitions() {
        SoundManager sounds;
        QSignalSpy mutedSpy(&sounds, &SoundManager::mutedChanged);
        QSignalSpy volumeSpy(&sounds, &SoundManager::volumeChanged);
        QVERIFY(mutedSpy.isValid() && volumeSpy.isValid());
        QCOMPARE(sounds.volume(), 0.65F);

        sounds.setVolume(-0.25F);
        QCOMPARE(sounds.volume(), 0.0F);
        QCOMPARE(volumeSpy.count(), 1);
        QCOMPARE(volumeSpy.at(0).at(0).toFloat(), 0.0F);
        sounds.setVolume(0.0F); // a clamped no-op is not another state transition
        QCOMPARE(volumeSpy.count(), 1);
        sounds.setVolume(1.25F);
        QCOMPARE(sounds.volume(), 1.0F);
        QCOMPARE(volumeSpy.count(), 2);
        QCOMPARE(volumeSpy.at(1).at(0).toFloat(), 1.0F);
        sounds.setVolume(std::numeric_limits<float>::quiet_NaN());
        QCOMPARE(sounds.volume(), 0.0F);
        QCOMPARE(volumeSpy.count(), 3);

        sounds.setMuted(true);
        sounds.setMuted(true);
        sounds.setMuted(false);
        QCOMPARE(mutedSpy.count(), 2);
        QCOMPARE(mutedSpy.at(0).at(0).toBool(), true);
        QCOMPARE(mutedSpy.at(1).at(0).toBool(), false);
    }
    void soundManagerStaysSilentInDeterministicScreenshotRuns() {
        SoundManager sounds;
        QSignalSpy requestSpy(&sounds, &SoundManager::effectRequested);
        QVERIFY(requestSpy.isValid());

        // Restore the caller's environment however this test ends, mirroring the TMPDIR
        // save/restore idiom in the data tests.
        const QByteArray previous = qgetenv("PHY104_NO_ANIMATIONS");
        struct EnvironmentRestore {
            QByteArray previous;
            ~EnvironmentRestore() {
                if (previous.isEmpty()) qunsetenv("PHY104_NO_ANIMATIONS");
                else qputenv("PHY104_NO_ANIMATIONS", previous);
            }
        } restore{previous};

        // The --screenshots helper sets PHY104_NO_ANIMATIONS=1 (see main.cpp): while it is
        // set, no effect request is routed, so capture runs cannot trigger audio at all.
        qputenv("PHY104_NO_ANIMATIONS", "1");
        sounds.play(SoundManager::SoundId::PageNavigate);
        sounds.play(SoundManager::SoundId::ButtonClick);
        QCOMPARE(requestSpy.count(), 0);

        // Clearing the deterministic signal restores normal request routing.
        qunsetenv("PHY104_NO_ANIMATIONS");
        sounds.play(SoundManager::SoundId::PageNavigate);
        QCOMPARE(requestSpy.count(), 1);
        QCOMPARE(requestSpy.at(0).at(0).toInt(),
                 static_cast<int>(SoundManager::SoundId::PageNavigate));
    }
    void soundManagerRoutesPhysicsEventsToTheMatchingEffects() {
        SoundManager sounds;
        PhysicsEventSource source;
        QSignalSpy requestSpy(&sounds, &SoundManager::effectRequested);
        QVERIFY(requestSpy.isValid());
        sounds.connectPhysicsEvents(&source);

        const std::vector<SoundManager::SoundId> expected{
            SoundManager::SoundId::Collision,
            SoundManager::SoundId::Bounce,
            SoundManager::SoundId::GravityOn,
            SoundManager::SoundId::GravityOff,
            SoundManager::SoundId::Launch,
            SoundManager::SoundId::Reset,
        };
        emit source.collisionOccurred();
        emit source.bounceOccurred();
        emit source.gravityChanged(true);
        emit source.gravityChanged(false);
        emit source.bodySpawned();
        emit source.simulationReset();
        QCOMPARE(requestSpy.count(), static_cast<qsizetype>(expected.size()));
        for (qsizetype i = 0; i < requestSpy.count(); ++i)
            QCOMPARE(requestSpy.at(i).at(0).toInt(), static_cast<int>(expected[static_cast<std::size_t>(i)]));

        sounds.connectPhysicsEvents(&source); // connecting the same source again must not duplicate routes
        emit source.collisionOccurred();
        QCOMPARE(requestSpy.count(), static_cast<qsizetype>(expected.size() + 1));
        QCOMPARE(requestSpy.last().at(0).toInt(), static_cast<int>(SoundManager::SoundId::Collision));

        PhysicsEventSource replacement;
        sounds.connectPhysicsEvents(&replacement);
        emit source.bounceOccurred(); // the replaced source is disconnected
        QCOMPARE(requestSpy.count(), static_cast<qsizetype>(expected.size() + 1));
        emit replacement.bounceOccurred();
        QCOMPARE(requestSpy.last().at(0).toInt(), static_cast<int>(SoundManager::SoundId::Bounce));

        sounds.setMuted(true);
        const qsizetype requestsBeforeMute = requestSpy.count();
        emit replacement.gravityChanged(true);
        QCOMPARE(requestSpy.count(), requestsBeforeMute); // mute gates event-driven requests too
        sounds.connectPhysicsEvents(nullptr);
        sounds.setMuted(false);
        emit replacement.collisionOccurred();
        QCOMPARE(requestSpy.count(), requestsBeforeMute);
    }
    void uiActionsRequestTheirMatchingEffects() {
        SoundManager* sounds = win().soundManager();
        QVERIFY(sounds);
        QSignalSpy requestSpy(sounds, &SoundManager::effectRequested);
        QVERIFY(requestSpy.isValid());

        QToolButton* settings = win().settingsButton();
        QVERIFY(settings && settings->menu());
        // The offscreen QPA plugin cannot raise/grab an InstantPopup menu; opening it here can
        // stall QtTest's event loop. Keep the real button and its event filter, but use delayed
        // popup semantics just for this click-sound assertion. Menu interaction is covered below.
        const QToolButton::ToolButtonPopupMode popupMode = settings->popupMode();
        settings->setPopupMode(QToolButton::DelayedPopup);
        QTest::mouseClick(settings, Qt::LeftButton, Qt::NoModifier, settings->rect().center());
        settings->setPopupMode(popupMode);
        QTRY_VERIFY(soundRequestPresent(requestSpy, SoundManager::SoundId::ButtonClick));
        requestSpy.clear();

        const QList<QPushButton*> navigation = win().navButtons();
        QVERIFY(navigation.size() > 1);
        QTest::mouseClick(navigation[1], Qt::LeftButton, Qt::NoModifier, navigation[1]->rect().center());
        QCOMPARE(win().currentPage(), 1);
        QTRY_VERIFY(soundRequestPresent(requestSpy, SoundManager::SoundId::PageNavigate));
        QApplication::processEvents();
        QVERIFY(!soundRequestPresent(requestSpy, SoundManager::SoundId::ButtonClick));
    }
    void totalInternalReflectionCalculationPublishesBounceEvents() {
        QSignalSpy bounceSpy(&m_app->context(), &PhysicsEventSource::bounceOccurred);
        QSignalSpy effectRequests(win().soundManager(), &SoundManager::effectRequested);
        QVERIFY(bounceSpy.isValid() && effectRequests.isValid());
        goTo(m_app->refraction);
        QPushButton* calculate = findControl(m_app->refraction, "calculate");
        QPushButton* refractionTab = modeTab(m_app->refraction, QStringLiteral("Refraction"));
        QPushButton* tirTab = modeTab(m_app->refraction, QStringLiteral("TIR"));
        UnitField* angle = nullptr;
        const QString angleName = LanguageManager::instance().text(QStringLiteral("Incidence angle · θ₁"));
        for (UnitField* field : m_app->refraction->findChildren<UnitField*>())
            if (field->property("accessibleNameSourceKey").toString() == angleName) angle = field;
        QVERIFY(calculate && refractionTab && tirTab && angle);

        click(calculate); // ordinary refraction below critical is not a bounce
        QCOMPARE(bounceSpy.count(), 0);
        click(tirTab); // choosing a mode or restoring its values is not a simulated ray
        QCOMPARE(bounceSpy.count(), 0);
        click(calculate); // 1.50 -> 1.00 at 50 degrees is above the critical angle
        QCOMPARE(bounceSpy.count(), 1);
        QCOMPARE(soundRequestCount(effectRequests, SoundManager::SoundId::Bounce), 1);

        click(refractionTab);
        angle->setValue(50.0, 2);
        click(calculate); // the same physical TIR event is independent of which result tab is selected
        QCOMPARE(bounceSpy.count(), 2);
        QCOMPARE(soundRequestCount(effectRequests, SoundManager::SoundId::Bounce), 2);
        angle->setValue(30.0, 2);
        click(calculate);
        QCOMPARE(bounceSpy.count(), 2); // subcritical incidence transmits rather than reflecting internally
    }
    void experimentLaunchAndResetArePublishedAsQtSignals() {
        QSignalSpy launchSpy(&m_app->context(), &PhysicsEventSource::bodySpawned);
        QSignalSpy resetSpy(&m_app->context(), &PhysicsEventSource::simulationReset);
        QSignalSpy effectRequests(win().soundManager(), &SoundManager::effectRequested);
        QVERIFY(launchSpy.isValid() && resetSpy.isValid() && effectRequests.isValid());

        goTo(m_app->wave);
        click(findControl(m_app->wave, "calculate"));
        QCOMPARE(launchSpy.count(), 1);
        QCOMPARE(soundRequestCount(effectRequests, SoundManager::SoundId::Launch), 1);
        click(findControl(m_app->wave, "calculate"));
        QCOMPARE(launchSpy.count(), 1); // recalculating an already-running animation is not another launch
        QCOMPARE(soundRequestCount(effectRequests, SoundManager::SoundId::Launch), 1);
        click(findControl(m_app->wave, "resetParameters"));
        QCOMPARE(resetSpy.count(), 1);
        QCOMPARE(soundRequestCount(effectRequests, SoundManager::SoundId::Reset), 1);
    }
    void keyboardNavigationAndScreenReaderNamesAreAvailable() {
        go(0);
        QSignalSpy navigationSoundRequests(win().soundManager(), &SoundManager::effectRequested);
        QVERIFY(navigationSoundRequests.isValid());
        const QList<QPushButton*> navigation = win().navButtons();
        QVERIFY(navigation.size() > 1);
        QCOMPARE(navigation[0]->focusPolicy(), Qt::StrongFocus);
        QCOMPARE(win().settingsButton()->focusPolicy(), Qt::StrongFocus);
        QVERIFY(win().diagnosticsButton()->isHidden());

        const QList<QWidget*> namedControls{navigation[0], win().settingsButton()};
        for (QWidget* control : namedControls) {
            QAccessibleInterface* accessible = QAccessible::queryAccessibleInterface(control);
            QVERIFY2(accessible, qPrintable(QStringLiteral("no accessibility interface for %1").arg(control->objectName())));
            QVERIFY2(!accessible->text(QAccessible::Name).trimmed().isEmpty(),
                     qPrintable(QStringLiteral("missing screen-reader name for %1").arg(control->objectName())));
        }

        navigation[0]->setFocus();
        QVERIFY(navigation[0]->hasFocus());
        QTest::keyClick(navigation[0], Qt::Key_Tab);
        QTRY_VERIFY(navigation[1]->hasFocus());
        QTest::keyClick(navigation[1], Qt::Key_Tab, Qt::ShiftModifier);
        QTRY_VERIFY(navigation[0]->hasFocus());
        QTest::keyClick(navigation[0], Qt::Key_Tab);
        QTRY_VERIFY(navigation[1]->hasFocus());
        QTest::keyClick(navigation[1], Qt::Key_Space);
        QCOMPARE(win().currentPage(), 1);
        QTRY_COMPARE(soundRequestCount(navigationSoundRequests, SoundManager::SoundId::PageNavigate), 1);
        QCOMPARE(soundRequestCount(navigationSoundRequests, SoundManager::SoundId::ButtonClick), 0);
        QPushButton* calculate = nullptr;
        for (QPushButton* button : m_app->refraction->findChildren<QPushButton*>())
            if (button->property("controlId").toString() == QLatin1String("calculate")) calculate = button;
        QVERIFY(calculate);
        QAccessibleInterface* actionAccessible = QAccessible::queryAccessibleInterface(calculate);
        QVERIFY(actionAccessible);
        QVERIFY2(!actionAccessible->text(QAccessible::Name).trimmed().isEmpty(), "the calculation action needs a screen-reader name");
        const auto fields = m_app->refraction->findChildren<UnitField*>();
        QVERIFY(!fields.isEmpty());
        QVERIFY2(!fields.front()->edit()->accessibleName().trimmed().isEmpty(),
                 "experiment inputs need names associated with their visible labels");
    }

    void calculatorExpressionInputHasLocalizedGuidance() {
        goTo(m_app->calculator);
        auto* input = m_app->calculator->findChild<QLineEdit*>(QStringLiteral("lcdInput"));
        QVERIFY(input);
        QCOMPARE(input->accessibleName(), QStringLiteral("Expression"));
        QCOMPARE(input->toolTip(), QStringLiteral(
            "Type an expression, then press Enter or = to calculate. Use the keypad to insert functions, constants, units, and operators."));
        auto* accessible = QAccessible::queryAccessibleInterface(input);
        QVERIFY(accessible);
        QCOMPARE(accessible->text(QAccessible::Name), QStringLiteral("Expression"));

        chooseLanguage(UiLanguage::Arabic);
        QCOMPARE(input->accessibleName(), QStringLiteral("التعبير"));
        QCOMPARE(input->placeholderText(), QStringLiteral("التعبير"));
        QCOMPARE(input->toolTip(), QStringLiteral(
            "اكتب تعبيرًا، ثم اضغط مفتاح الإدخال أو زر = لحساب الناتج. استخدم لوحة المفاتيح لإدراج الدوال والثوابت والوحدات والعمليات."));
        QCOMPARE(accessible->text(QAccessible::Name), QStringLiteral("التعبير"));
        chooseLanguage(UiLanguage::English);
    }

    void iconOnlyControlsHaveLocalizedTooltipsAndNames() {
        goTo(m_app->exportPage);
        auto* sessionSave = m_app->exportPage->findChild<QPushButton*>(QStringLiteral("saveSessionButton"));
        QVERIFY(sessionSave);
        QCOMPARE(sessionSave->accessibleName(), QStringLiteral("Save the session"));
        QCOMPARE(sessionSave->toolTip(), QStringLiteral("Save the session"));

        auto* fileName = m_app->exportPage->findChild<UnitField*>(QStringLiteral("exportFileName"));
        QVERIFY(fileName);
        QCOMPARE(fileName->edit()->accessibleName(), QStringLiteral("File name · .xls"));
        QCOMPARE(fileName->edit()->toolTip(),
                 QStringLiteral("Enter a file name; the selected format supplies its extension."));
        auto* format = m_app->exportPage->findChild<ModeTabs*>(QStringLiteral("seriesFormatTabs"));
        QVERIFY(format);
        format->setCurrent(1, true);
        QCOMPARE(fileName->edit()->accessibleName(), QStringLiteral("File name · .csv"));

        goTo(m_app->solver);
        auto* previous = m_app->solver->findChild<QPushButton*>(QStringLiteral("solverPrevButton"));
        auto* next = m_app->solver->findChild<QPushButton*>(QStringLiteral("solverNextButton"));
        QVERIFY(previous && next);
        QCOMPARE(previous->accessibleName(), QStringLiteral("Go to the previous page"));
        QCOMPARE(previous->toolTip(), QStringLiteral("Go to the previous page"));
        QCOMPARE(next->accessibleName(), QStringLiteral("Go to the next page"));
        QCOMPARE(next->toolTip(), QStringLiteral("Go to the next page"));

        auto* increase = m_app->refraction->findChild<QToolButton*>(QStringLiteral("spinUp"));
        auto* decrease = m_app->refraction->findChild<QToolButton*>(QStringLiteral("spinDown"));
        QVERIFY(increase && decrease);
        QCOMPARE(increase->accessibleName(), QStringLiteral("Increase the value"));
        QCOMPARE(increase->toolTip(), QStringLiteral("Increase the value"));
        QCOMPARE(decrease->accessibleName(), QStringLiteral("Decrease the value"));
        QCOMPARE(decrease->toolTip(), QStringLiteral("Decrease the value"));

        chooseLanguage(UiLanguage::Arabic);
        QCOMPARE(sessionSave->accessibleName(), QStringLiteral("حفظ الجلسة"));
        QCOMPARE(sessionSave->toolTip(), QStringLiteral("حفظ الجلسة"));
        QCOMPARE(fileName->edit()->accessibleName(), QStringLiteral("اسم الملف · .csv"));
        QCOMPARE(fileName->edit()->toolTip(),
                 QStringLiteral("أدخل اسم الملف؛ يضيف التنسيق المحدد امتداده."));
        QCOMPARE(previous->accessibleName(), QStringLiteral("الانتقال إلى الصفحة السابقة"));
        QCOMPARE(previous->toolTip(), QStringLiteral("الانتقال إلى الصفحة السابقة"));
        QCOMPARE(next->accessibleName(), QStringLiteral("الانتقال إلى الصفحة التالية"));
        QCOMPARE(next->toolTip(), QStringLiteral("الانتقال إلى الصفحة التالية"));
        QCOMPARE(increase->accessibleName(), QStringLiteral("زيادة القيمة"));
        QCOMPARE(increase->toolTip(), QStringLiteral("زيادة القيمة"));
        QCOMPARE(decrease->accessibleName(), QStringLiteral("تقليل القيمة"));
        QCOMPARE(decrease->toolTip(), QStringLiteral("تقليل القيمة"));
    }

    void longWritesAnnounceThemselvesWithAWaitState() {
        // Clear all is hidden until the activity log has a saved run. Create one so this test exercises
        // the real, visible action instead of passing a null pointer through the helper.
        goTo(m_app->refraction);
        click(findControl(m_app->refraction, "calculate"));
        QTRY_COMPARE_WITH_TIMEOUT(m_app->context().log.savedCalculations(), 1, 1500);
        goTo(m_app->dashboard);
        // Writing an export, rendering a diagram and saving a report all block the GUI thread. Before
        // this, the click returned later with a message and the window looked idle in between, which is
        // exactly how a student ends up clicking twice. Busy raises the wait cursor, disables the
        // control that started the work and restores both on the way out, including through the early
        // returns that make up most of an export's error paths.
        QCOMPARE(Busy::depth(), 0);
        const quint64 opened = Busy::scopes();
        QPushButton* action = findButton(m_app->dashboard, "Clear all");
        QVERIFY(action && action->isEnabled());
        {
            const Busy busy(action);
            QCOMPARE(Busy::depth(), 1);
            QVERIFY2(!action->isEnabled(), "the control that started the work must not start it twice");
            QVERIFY2(QGuiApplication::overrideCursor() && QGuiApplication::overrideCursor()->shape() == Qt::WaitCursor,
                     "the window has to say it is busy");
        }
        // Restored on every path, including the destructor running as an early return unwinds.
        QCOMPARE(Busy::depth(), 0);
        QVERIFY(action->isEnabled());
        QVERIFY(QGuiApplication::overrideCursor() == nullptr);
        QVERIFY(Busy::scopes() > opened);
    }

    void everyInteractiveControlIsNamedAndReachable() {
        // The checks above name the controls they happen to visit: the sidebar, the settings button,
        // the refraction page's calculate button and its fields. Every other page had no coverage, so a
        // control could be added tomorrow that a screen reader announces as "button". 
        // `Accessibility::nameControls` runs on each page switch and fills in the name from what the
        // interface already shows; this walks every page and asserts the result, and proves that every
        // page that has controls at all has at least one the keyboard can reach.
        QStringList problems;
        int optOuts = 0;
        int reachablePages = 0;
        for (int i = 0; i < win().pageCount(); ++i) {
            go(i);
            QWidget* page = win().page(i);
            if (!page) {
                problems << QStringLiteral("page %1 has no widget").arg(i);
                continue;
            }
            // Deliberately no second sweep here: the page switch above already ran one, and calling it
            // again would only assert that the function is idempotent.
            const QString pageId = page->objectName().isEmpty() ? QString::number(i) : page->objectName();
            int reachable = 0;
            int interactive = 0;
            int unnamed = 0;
            int named = 0;
            for (QWidget* control : page->findChildren<QWidget*>()) {
                if (!Accessibility::isInteractiveControl(control)) continue;
                ++interactive;
                if (!control->isVisible() || !control->isEnabled()) continue;   // hidden and disabled controls are not operable yet
                const QString id = QStringLiteral("page %1 / %2 [%3]")
                                       .arg(pageId, QString::fromLatin1(control->metaObject()->className()),
                                            control->objectName());
                if (control->focusPolicy() == Qt::NoFocus) {
                    // Qt's interactive widgets default to a Tab-reachable policy, so an opt-out is a
                    // deliberate input helper (a keypad or unit-field stepper that must leave the caret
                    // in the field it types into). Counted rather than failed: the guard below proves
                    // no page is keyboard-dead.
                    ++optOuts;
                    continue;   // a control that is not a tab stop is not announced either
                }
                ++reachable;
                // A control is nameable when the page gave it something to say: its own caption, a hint,
                // a buddy label, the caption beside it, or a tooltip. One with none of those is counted
                // rather than failed - naming it after its object name is worse than leaving it silent,
                // because that identifier would then be looked up as a translation key.
                if (Accessibility::suggestedName(control).isEmpty()) {
                    ++unnamed;
                    continue;
                }
                QAccessibleInterface* accessible = QAccessible::queryAccessibleInterface(control);
                if (!accessible || accessible->text(QAccessible::Name).trimmed().isEmpty())
                    problems << id + QStringLiteral(": a screen reader has no name for it, though the page gives it words");
                else
                    ++named;
            }
            if (reachable > 0) ++reachablePages;
            if (reachable > 0)
                qInfo().noquote() << QStringLiteral("  %1: %2 interactive, %3 reachable, %4 named, %5 unnamed")
                                         .arg(pageId).arg(interactive).arg(reachable).arg(named).arg(unnamed);
            else if (interactive > 0)
                problems << QStringLiteral("page %1 has controls but none the keyboard can reach").arg(pageId);
        }
        QVERIFY2(problems.isEmpty(),
                 qPrintable(QStringLiteral("controls a keyboard or screen reader cannot use: ") +
                            problems.join(QStringLiteral(" | "))));
        // The controls that opt out of the tab chain are counted so a growing number of them shows up in
        // the test output rather than being silently accepted.
        qInfo() << "accessibility sweep:" << reachablePages << "pages reachable," << optOuts
                << "controls opt out of the tab chain by design";

        // The sweep has to be safe to run on every page switch: a name a page chose itself must survive.
        go(0);
        QWidget* settings = win().settingsButton();   // a QToolButton; only its name matters here
        QVERIFY(settings && !settings->accessibleName().isEmpty());
        const QString chosen = settings->accessibleName();
        Accessibility::nameControls(&win());
        QCOMPARE(settings->accessibleName(), chosen);
    }

    // Tab must not trap keyboard focus inside the sidebar: the nav buttons hand
    // focus to the next nav button until the end of the sequence, then the
    // normal tab chain takes over. The policy sweep above cannot see a trap
    // (every control is individually reachable), so walk the real chain with
    // Tab key presses, which is the path the override intercepts.
    void keyboardTraversalLeavesSidebarAndReachesPageControls() {
        // The widget the walk stopped at (the repeat that closed the cycle, or null when focus was lost).
        QWidget* walkBreaker = nullptr;
        const auto walkChain = [this, &walkBreaker](Qt::Key key, int bound) {
            QList<QWidget*> visited;
            walkBreaker = nullptr;
            for (int step = 0; step < bound; ++step) {
                QWidget* focused = win().focusWidget();
                if (!focused) break;
                QTest::keyClick(focused, key);
                QApplication::processEvents();
                QWidget* next = win().focusWidget();
                if (!next || visited.contains(next)) { walkBreaker = next; break; }   // completed the cycle
                visited << next;
            }
            return visited;
        };
        const auto describe = [](QWidget* w) {
            if (!w) return QStringLiteral("null");
            QString label = w->objectName().isEmpty() ? QStringLiteral("-") : w->objectName();
            if (auto* button = qobject_cast<QPushButton*>(w); button && !button->accessibleName().isEmpty())
                label += QLatin1Char('[')
                         + button->accessibleName().trimmed().replace(QLatin1Char('\n'), QLatin1Char(' '))
                         + QLatin1Char(']');
            return QStringLiteral("%1#%2").arg(QString::fromLatin1(w->metaObject()->className()), label);
        };

        const QList<QPushButton*> nav = win().navButtons();
        QVERIFY(nav.size() >= 2);

        go(0);
        nav.front()->setFocus(Qt::TabFocusReason);
        QApplication::processEvents();
        const QList<QWidget*> forward = walkChain(Qt::Key_Tab, 2000);
        QVERIFY2(!forward.isEmpty(), "Tab traversal never moved focus");
        // On failure, dump the whole walk and where it stopped: the chain order is what tells a
        // broken wrap-around from a widget that swallows Tab without moving focus.
        QStringList chain;
        for (QWidget* w : forward) chain << describe(w);
        const QString breaker = describe(walkBreaker)
            + (walkBreaker ? QStringLiteral(" (visited index %1)").arg(forward.indexOf(walkBreaker)) : QString());
        for (int i = 0; i < nav.size(); ++i) {
            if (nav.at(i)->isHidden()) continue;   // Export has no sidebar shortcut (hideNavEntry); Tab cannot reach it
            QVERIFY2(forward.contains(nav.at(i)),
                     qPrintable(QStringLiteral("Tab never reached nav button %1 of %2 (next: %3; visited %4 widgets: %5)")
                                    .arg(i).arg(nav.size()).arg(breaker).arg(forward.size()).arg(chain.join(QStringLiteral(", ")))));
        }
        const auto exportButtons = win().findChildren<QToolButton*>(QStringLiteral("exportMenu"));
        bool reachedExport = false;
        for (QToolButton* button : exportButtons) reachedExport |= forward.contains(button);
        QVERIFY2(reachedExport, "Tab never left the sidebar for the header Export button");
        int outsideSidebar = 0;
        for (QWidget* widget : forward)
            if (!nav.contains(widget)) ++outsideSidebar;
        QVERIFY2(outsideSidebar >= 5,
                 qPrintable(QStringLiteral("Tab reached only %1 widgets outside the sidebar").arg(outsideSidebar)));

        // The first nav button is reached backward from the second (the navigator roves
        // backward within the sidebar sequence).
        nav.at(1)->setFocus(Qt::TabFocusReason);
        QApplication::processEvents();
        const QList<QWidget*> backwardToFirst = walkChain(Qt::Key_Backtab, 8);
        QVERIFY2(backwardToFirst.contains(nav.front()), "Shift+Tab from the second nav button never reached the first");

        // Backward from the first nav button must leave the sidebar too.
        nav.front()->setFocus(Qt::TabFocusReason);
        QApplication::processEvents();
        const QList<QWidget*> backward = walkChain(Qt::Key_Backtab, 64);
        bool escaped = false;
        for (QWidget* widget : backward) escaped |= !nav.contains(widget);
        QVERIFY2(escaped, "Shift+Tab never left the sidebar");
    }

    // The graph chart carries a minimum size; at standard window widths the
    // centre column is narrower than the old 420px minimum, so the widget
    // overflowed its panel and the legend ran off the right edge. The chart
    // must stay inside the panel and fill most of it at desktop sizes.
    void graphingChartStaysInsidePanelAtStandardSizes() {
        goTo(m_app->graphing);
        auto* chart = m_app->graphing->findChild<LineChart*>(QStringLiteral("graphChart"));
        QVERIFY(chart);
        Panel* panel = nullptr;
        for (QWidget* ancestor = chart; ancestor && !panel; ancestor = ancestor->parentWidget())
            panel = qobject_cast<Panel*>(ancestor);
        QVERIFY(panel);

        const QSize originalSize = win().size();
        QString failure;
        for (const QSize& size : {QSize(1280, 800), QSize(1440, 900)}) {
            win().resize(size);
            QTRY_COMPARE_WITH_TIMEOUT(win().width(), size.width(), 1500);
            QTRY_VERIFY_WITH_TIMEOUT(chart->isVisibleTo(&win()), 1500);
            // Layout after a resize can trail a zero-timer pass behind it, so poll
            // containment briefly instead of trusting the first settled geometry.
            bool contained = false;
            bool wideEnough = false;
            QRect chartBounds;
            for (int attempt = 0; attempt < 100 && !(contained && wideEnough); ++attempt) {
                QApplication::processEvents();
                chartBounds = QRect(chart->mapTo(panel, QPoint(0, 0)), chart->size());
                contained = panel->rect().contains(chartBounds);
                wideEnough = chart->width() >= panel->width() / 2;
                if (!contained || !wideEnough)
                    QTest::qWait(10);
            }
            if (!contained) {
                failure = QStringLiteral("graph chart (%1x%2 at %3,%4) escapes its panel at %5x%6")
                              .arg(chart->width()).arg(chart->height())
                              .arg(chartBounds.x()).arg(chartBounds.y())
                              .arg(size.width()).arg(size.height());
                break;
            }
            if (!wideEnough) {
                failure = QStringLiteral("graph chart is only %1px wide in a %2px panel at %3x%4")
                              .arg(chart->width()).arg(panel->width())
                              .arg(size.width()).arg(size.height());
                break;
            }
        }
        win().resize(originalSize);
        QApplication::processEvents();
        QVERIFY2(failure.isEmpty(), qPrintable(failure));
    }

    void scaledCompactSidebarsRemainScrollableAndAccessibleInArabic() {
        goTo(m_app->wave);
        auto* scroll = m_app->wave->findChild<QScrollArea*>(QStringLiteral("controlsScroll"));
        auto* footer = m_app->wave->findChild<QFrame*>(QStringLiteral("experimentActionFooter"));
        auto* modeTabs = m_app->wave->findChild<ModeTabs*>(QStringLiteral("waveModeTabs"));
        auto* calculate = findControl(m_app->wave, "calculate");
        QVERIFY(scroll && footer && modeTabs && calculate);

        for (const QString& scale : {QStringLiteral("125"), QStringLiteral("150")}) {
            ThemeManager::setUiScaleMode(scale);
            ThemeManager::instance().apply(*qApp, ThemeManager::instance().isDark());
            for (const QSize& size : {QSize(1366, 768), QSize(1280, 720)}) {
                win().resize(size);
                QApplication::processEvents();
                QVERIFY2(scroll->isVisibleTo(&win()), qPrintable(QStringLiteral("controls scroll hidden at %1% on %2x%3")
                    .arg(scale).arg(size.width()).arg(size.height())));
                QVERIFY(footer->isVisibleTo(&win()));
                QVERIFY(calculate->isVisibleTo(&win()));
                QVERIFY(scroll->verticalScrollBar()->maximum() > 0);
                QTRY_VERIFY_WITH_TIMEOUT([&] {
                    auto* bar = scroll->verticalScrollBar();
                    bar->setValue(bar->maximum());
                    return bar->maximum() > 0 && bar->value() == bar->maximum();
                }(), 1000);
            }
        }
        ThemeManager::setUiScaleMode(QStringLiteral("auto"));
        ThemeManager::instance().apply(*qApp, ThemeManager::instance().isDark());

        chooseLanguage(UiLanguage::Arabic);
        QTRY_COMPARE_WITH_TIMEOUT(QGuiApplication::layoutDirection(), Qt::RightToLeft, 1500);
        const auto modeButtons = modeTabs->findChildren<QPushButton*>(QStringLiteral("modeTab"));
        QVERIFY(!modeButtons.isEmpty());
        for (QPushButton* button : modeButtons) {
            QVERIFY(button->focusPolicy() != Qt::NoFocus);
            QVERIFY(!button->accessibleName().trimmed().isEmpty());
            QAccessibleInterface* accessible = QAccessible::queryAccessibleInterface(button);
            QVERIFY(accessible);
            QVERIFY(!accessible->text(QAccessible::Name).trimmed().isEmpty());
        }
        auto* source = m_app->wave->findChild<QComboBox*>();
        QVERIFY(source && !source->accessibleName().trimmed().isEmpty());
        QAccessibleInterface* sourceAccessible = QAccessible::queryAccessibleInterface(source);
        QVERIFY(sourceAccessible);
        QVERIFY(!sourceAccessible->text(QAccessible::Name).trimmed().isEmpty());
        QVERIFY(source->focusPolicy() != Qt::NoFocus);
        chooseLanguage(UiLanguage::English);
    }

    /// A refused input has to be refused *audibly*. The red border and the caption under the field
    /// are the sighted signal, and neither exists for a screen reader; a colour-blind reader gets
    /// nothing from the border either. The reason now travels in the box's accessible name, which is
    /// the only thing announced about it, and the caption raises an Announcement event when it
    /// changes.
    void aRefusedInputSaysWhyToAScreenReader() {
        goTo(m_app->refraction);
        const auto fields = m_app->refraction->findChildren<UnitField*>();
        QVERIFY(!fields.isEmpty());
        UnitField* field = nullptr;
        for (UnitField* candidate : fields)
            if (!candidate->property("accessibleNameSourceKey").toString().isEmpty()) { field = candidate; break; }
        QVERIFY2(field != nullptr, "a labeled experiment input to test with");
        const QString caption = field->property("accessibleNameSourceKey").toString();
        const QString reason = QStringLiteral("Enter a number or expression.");
        // The name is the caption plus the unit. A sighted reader takes the unit from the label beside
        // the box; a screen reader has only the name, and "σ(λ)" does not say nm or µm on its own.
        const QString unit = field->property("accessibleUnitText").toString();
        const QString named = unit.isEmpty() ? caption : caption + QStringLiteral(" · ") + unit;

        QAccessibleInterface* editAccessible = QAccessible::queryAccessibleInterface(field->edit());
        QVERIFY(editAccessible);
        QCOMPARE(editAccessible->text(QAccessible::Name), named);        // no error: caption and unit

        field->setError(true, reason);
        QCOMPARE(editAccessible->text(QAccessible::Name), named + QStringLiteral(" · ") + reason);

        // A second, different error replaces the first rather than piling onto the name.
        field->setError(true, QStringLiteral("Must be greater than zero."));
        QCOMPARE(editAccessible->text(QAccessible::Name),
                 named + QStringLiteral(" · Must be greater than zero."));

        // Clearing it goes back to exactly caption and unit, so a valid field does not keep saying why
        // it was once refused.
        field->setError(false);
        QCOMPARE(editAccessible->text(QAccessible::Name), named);
    }

    /// Every uncertainty field reads as "σ(λ)" alone, which says nothing about whether the number is
    /// nanometres or micrometres - and those rows are exactly where a wrong unit is least visible,
    /// because the value starts at 0 and the label is a symbol. The unit beside the box is now spoken
    /// with the caption: a screen reader hears the same thing a sighted reader sees.
    void anUncertaintyFieldIsSpokenWithItsUnit() {
        goTo(m_app->brewster);
        // A dimensionless field says only its caption - there is no unit to add, and inventing one
        // would be worse than leaving it out.
        auto* sigmaIndex = m_app->brewster->findChild<UnitField*>("sigmaPolN1");
        QVERIFY2(sigmaIndex, "the polarization index uncertainty field");
        QAccessibleInterface* indexBox = QAccessible::queryAccessibleInterface(sigmaIndex->edit());
        QVERIFY(indexBox);
        QCOMPARE(indexBox->text(QAccessible::Name), QStringLiteral("σ(n₁)"));

        // A field that measures in degrees says so, and the unit survives an error being set and cleared.
        goTo(m_app->polarization);
        auto* sigmaAngle = m_app->polarization->findChild<UnitField*>("sigmaPolTheta");
        QVERIFY(sigmaAngle);
        QAccessibleInterface* angleBox = QAccessible::queryAccessibleInterface(sigmaAngle->edit());
        QVERIFY(angleBox);
        const QString plain = angleBox->text(QAccessible::Name);
        QVERIFY2(plain.contains(QStringLiteral("°")), qPrintable(plain));
        sigmaAngle->setError(true, QStringLiteral("Enter σ(θ) ≥ 0°."));
        QVERIFY2(angleBox->text(QAccessible::Name).contains(QStringLiteral("°")),
                 qPrintable(angleBox->text(QAccessible::Name)));
        sigmaAngle->setError(false);
        QCOMPARE(angleBox->text(QAccessible::Name), plain);
    }

    /// The notes editors had captions drawn above them and no association of any kind, so a screen
    /// reader reached three anonymous controls - "combo box", "text", "text". Each caption is now a
    /// buddy and the accessible name of its control.
    void theNotesEditorsAreNamedByTheirCaptions() {
        // The chapter box and both editors are built and populated in the constructor, so they can be
        // checked without depending on which section happens to be showing.
        goTo(m_app->studyHub);
        auto* chapter = m_app->studyHub->findChild<QComboBox*>(QStringLiteral("hubPersonalChapterCombo"));
        auto* notes = m_app->studyHub->findChild<QPlainTextEdit*>(QStringLiteral("hubNoteEditor"));
        auto* summary = m_app->studyHub->findChild<QPlainTextEdit*>(QStringLiteral("hubSummaryEditor"));
        QVERIFY(chapter && notes && summary);

        // The editors above are read by the names set from their captions.
        QCOMPARE(QAccessible::queryAccessibleInterface(notes)->text(QAccessible::Name), QStringLiteral("Notes"));
        QCOMPARE(QAccessible::queryAccessibleInterface(summary)->text(QAccessible::Name), QStringLiteral("Summary"));

        // The chapter box is why the buddy matters, and also why its Name is not worth asserting:
        // Qt answers a combo box's Name differently per platform. Linux reports the current item (the
        // topic title) and Windows reports the name set on the widget - both were observed in CI on
        // the same commit. A test that pins either value is a test about Qt, not about this
        // application, and it fails on the other platform. What holds everywhere, and is what
        // actually makes the box identifiable, is the caption being bound to it.
        QAccessibleInterface* chapterAccessible = QAccessible::queryAccessibleInterface(chapter);
        QVERIFY(chapterAccessible);
        QVERIFY(!chapterAccessible->text(QAccessible::Name).isEmpty());

        const auto captions = m_app->studyHub->findChildren<QLabel*>(QStringLiteral("fieldLabel"));
        const auto buddyOf = [&captions](const QString& text) -> QWidget* {
            for (QLabel* label : captions)
                if (label->text() == text) return label->buddy();
            return nullptr;
        };
        QCOMPARE(buddyOf(QStringLiteral("Chapter")), static_cast<QWidget*>(chapter));
        QCOMPARE(buddyOf(QStringLiteral("Notes")), static_cast<QWidget*>(notes));
        QCOMPARE(buddyOf(QStringLiteral("Summary")), static_cast<QWidget*>(summary));
    }

    /// The export preview is the whole dataset the file will contain, and it was shown but not
    /// reachable: NoSelection and NoFocus meant no keyboard traversal, no copying and no current
    /// cell for a screen reader to read. Editing is still off - reading is the point.
    void theExportPreviewCanBeReadWithAKeyboard() {
        goTo(m_app->exportPage);
        auto* table = m_app->exportPage->findChild<QTableWidget*>(QStringLiteral("previewTable"));
        QVERIFY(table);
        QVERIFY(table->focusPolicy() != Qt::NoFocus);
        QVERIFY(table->selectionMode() != QAbstractItemView::NoSelection);
        QVERIFY(!table->accessibleName().trimmed().isEmpty());
        QVERIFY(table->editTriggers() == QAbstractItemView::NoEditTriggers);
        // The arrows stay inside the table and Tab leaves it, so it is one stop rather than one per cell.
        QVERIFY(!table->tabKeyNavigation());
    }

    void diagnosticReportCanBeSavedWithoutIncludingUserContent() {
        auto* diagnostics = win().diagnosticsButton();
        goTo(m_app->dashboard);
        QVERIFY(diagnostics->isHidden());
        const QString privateMarker = QStringLiteral("DO_NOT_INCLUDE_PRIVATE_NOTE_TEXT");
        m_app->context().setNotes(privateMarker);
        const QString reportPath = m_tmp->path() + QStringLiteral("/diagnostic.txt");
        QVERIFY(win().writeDiagnosticReport(reportPath));
        QFile report(reportPath);
        QVERIFY(report.open(QIODevice::ReadOnly));
        const QString contents = QString::fromUtf8(report.readAll());
        QVERIFY(contents.contains(QStringLiteral("PhysicsOpticalAssistant diagnostic report")));
        QVERIFY(contents.contains(QStringLiteral("Qt version:")));
        QVERIFY(contents.contains(QStringLiteral("Build commit: ")));      // from the generated version.h
        QVERIFY(contents.contains(QStringLiteral("Build date: ")));
        QVERIFY(contents.contains(QStringLiteral("SQLite database schema: 3; session payload schema: 7")));
        QVERIFY(!contents.contains(privateMarker));
        QVERIFY(!contents.contains(sessionFile()));
        QVERIFY(diagnostics->accessibleName().contains(QStringLiteral("Save diagnostic report")));
        goTo(m_app->exportPage);
        QVERIFY(diagnostics->isVisibleTo(&win()));
        auto* diagnosticAccessible = QAccessible::queryAccessibleInterface(diagnostics);
        QVERIFY(diagnosticAccessible);
        QCOMPARE(diagnosticAccessible->text(QAccessible::Name), QStringLiteral("Save diagnostic report"));
        goTo(m_app->dashboard);
        QVERIFY(diagnostics->isHidden());
    }

    void ctrlEnterCalculatesAndCtrlPOpensTheReport() {
        go(1);                                                             // Refraction & TIR
        const int runs = m_app->context().log.savedCalculations();
        win().triggerPrimaryAction();                                      // what Ctrl+Enter does
        QCOMPARE(m_app->context().log.savedCalculations(), runs + 1);
        win().openReportPage();                                            // what Ctrl+P does
        QCOMPARE(win().currentPage(), idx(m_app->exportPage));
        QVERIFY(m_app->reportPage->isVisibleTo(&win()));
    }
    void formulaSolverIsInSidebarAndExportKeepsItsFormatMenu() {
        int exportEntries = 0, solverEntries = 0, pdfEntries = 0;
        for (QPushButton* button : win().navButtons()) {
            exportEntries += button->accessibleName() == "Export" && !button->isHidden();
            solverEntries += button->accessibleName() == "Formula Solver" && !button->isHidden();
            pdfEntries += button->accessibleName() == "PDF Report" && !button->isHidden();
        }
        QCOMPARE(exportEntries, 0);
        QCOMPARE(solverEntries, 1);
        QCOMPARE(pdfEntries, 0);
        goTo(m_app->exportPage);
        auto* button = m_app->exportPage->findChild<QToolButton*>("exportMenu");
        QVERIFY2(button && button->menu() && button->isVisibleTo(&win()), "the unified Export page has no visible format menu");
        QVERIFY(m_app->reportPage->findChild<QToolButton*>("exportMenu") == nullptr);
        goTo(m_app->prisms);                                     // experiment screens share the same menu
        button = m_app->prisms->findChild<QToolButton*>("exportMenu");
        QVERIFY(button && button->isVisibleTo(&win()));
    }
    void theChosenThemeIsRemembered() {
        ThemeManager::instance().apply(*qApp, false);
        QCOMPARE(ThemeManager::storedDarkTheme(), false);
        ThemeManager::instance().apply(*qApp, true);
        QCOMPARE(ThemeManager::storedDarkTheme(), true);
    }
    void equationLabUnlockPhraseRevealsNouElanThemesWithoutApplyingOne() {
        auto* settings = win().settingsButton();
        QVERIFY(settings && settings->menu());
        auto* themeMenu = settings->menu()->findChild<QMenu*>(QStringLiteral("settingsThemeMenu"));
        QVERIFY(themeMenu);
        QCOMPARE(ThemeManager::availableThemes().size(), 14);
        const auto actionWithData = [](QMenu* root, const QString& data) -> QAction* {
            QList<QMenu*> pending{root};
            while (!pending.isEmpty()) {
                QMenu* current = pending.takeFirst();
                for (QAction* action : current->actions()) {
                    if (action->data().toString() == data) return action;
                    if (action->menu()) pending.push_back(action->menu());
                }
            }
            return nullptr;
        };
        QVERIFY(!actionWithData(themeMenu, QStringLiteral("nord-dark")));
        QVERIFY(!actionWithData(themeMenu, QStringLiteral("nord-light")));
        QVERIFY(!actionWithData(themeMenu, QStringLiteral("nour-el-ain-light")));
        const QString activeBeforeUnlock = ThemeManager::themeId();
        QSignalSpy themesChanged(&ThemeManager::instance(), &ThemeManager::availableThemesChanged);

        m_app->equationLab->source()->setPlainText(QStringLiteral("Nou Elan"));
        QTRY_VERIFY_WITH_TIMEOUT(ThemeManager::isNourElAinUnlocked(), 2000);
        QCOMPARE(themesChanged.count(), 1);
        QCOMPARE(ThemeManager::themeId(), activeBeforeUnlock); // entering the alias only unlocks; it does not apply
        QTRY_COMPARE_WITH_TIMEOUT(ThemeManager::availableThemes().size(), 16, 1000);
        QAction* light = actionWithData(themeMenu, QStringLiteral("nour-el-ain-light"));
        QAction* darkOcean = actionWithData(themeMenu, QStringLiteral("nour-el-ain-dark-ocean"));
        QVERIFY(light && darkOcean);

        light->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("nour-el-ain-light"));
        QVERIFY(!ThemeManager::storedDarkTheme());
        QCOMPARE(ThemeManager::instance().theme().bg, QColor(QStringLiteral("#eceff4")));
        darkOcean->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("nour-el-ain-dark-ocean"));
        QVERIFY(ThemeManager::storedDarkTheme());
        QCOMPARE(ThemeManager::instance().theme().bg, QColor(QStringLiteral("#2e3440")));
        ThemeManager::instance().apply(*qApp, false);
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("nour-el-ain-light"));

        // The unlock and selected hidden theme survive a restart in this test's isolated preferences DB.
        m_app.reset();
        m_app = std::make_unique<App>(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});
        win().resize(1280, 800);
        win().show();
        QVERIFY(QTest::qWaitForWindowExposed(&win()));
        QVERIFY(ThemeManager::isNourElAinUnlocked());
        QCOMPARE(ThemeManager::availableThemes().size(), 16);
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("nour-el-ain-light"));
        settings = win().settingsButton();
        QVERIFY(settings && settings->menu());
        themeMenu = settings->menu()->findChild<QMenu*>(QStringLiteral("settingsThemeMenu"));
        QVERIFY(themeMenu);
        QVERIFY(actionWithData(themeMenu, QStringLiteral("nour-el-ain-light")));
        QVERIFY(actionWithData(themeMenu, QStringLiteral("nour-el-ain-dark-ocean")));
    }

    void equationLabNourAliasAppliesPaletteWhenRepeated() {
        if (!ThemeManager::isNourElAinUnlocked())
            QVERIFY(ThemeManager::instance().revealNourElAin());
        const QString previousId = ThemeManager::themeId();
        const bool dark = ThemeManager::instance().isDark();
        const QString plainId = dark ? QStringLiteral("gruvbox-dark") : QStringLiteral("gruvbox-light");
        const QString expectedId = dark ? QStringLiteral("nour-el-ain-dark-ocean")
                                        : QStringLiteral("nour-el-ain-light");
        ThemeManager::instance().apply(*qApp, plainId);
        QCOMPARE(ThemeManager::themeId(), plainId);

        m_app->equationLab->source()->setPlainText(QStringLiteral("nour"));
        QTRY_COMPARE_WITH_TIMEOUT(ThemeManager::themeId(), expectedId, 2000);

        ThemeManager::instance().apply(*qApp, previousId);
        m_app->equationLab->source()->setPlainText(QStringLiteral());
    }

    void sidebarSettingsMenuChangesLanguageScaleAndPalette() {
        auto* settings = win().settingsButton();
        QVERIFY(settings && settings->isVisibleTo(&win()));
        QVERIFY(settings->accessibleName().contains(QStringLiteral("Settings")));
        auto* footer = win().findChild<QWidget*>(QStringLiteral("sidebarFooter"));
        QVERIFY(footer && footer->isAncestorOf(settings));
        auto* menu = settings->menu();
        QVERIFY(menu);
        auto* languageMenu = menu->findChild<QMenu*>(QStringLiteral("settingsLanguageMenu"));
        auto* scaleMenu = menu->findChild<QMenu*>(QStringLiteral("settingsScaleMenu"));
        auto* themeMenu = menu->findChild<QMenu*>(QStringLiteral("settingsThemeMenu"));
        QVERIFY(languageMenu && scaleMenu && themeMenu);
        auto actionWithData = [](QMenu* root, const QString& data) -> QAction* {
            QList<QMenu*> pending{root};
            while (!pending.isEmpty()) {
                QMenu* current = pending.takeFirst();
                for (QAction* action : current->actions()) {
                    if (action->data().toString() == data) return action;
                    if (action->menu()) pending.push_back(action->menu());
                }
            }
            return nullptr;
        };

        // init() gives every test a fresh preferences DB, so the secret family starts locked
        // here; reveal it directly (the Equation Lab alias is covered by its own test).
        if (!ThemeManager::isNourElAinUnlocked())
            QVERIFY(ThemeManager::instance().revealNourElAin());
        QAction* arabic = actionWithData(languageMenu, QStringLiteral("ar"));
        QAction* english = actionWithData(languageMenu, QStringLiteral("en"));
        QAction* scale125 = actionWithData(scaleMenu, QStringLiteral("125"));
        QAction* gruvboxLight = actionWithData(themeMenu, QStringLiteral("gruvbox-light"));
        QAction* catppuccinLatte = actionWithData(themeMenu, QStringLiteral("catppuccin-latte"));
        QAction* catppuccinMocha = actionWithData(themeMenu, QStringLiteral("catppuccin-mocha"));
        QAction* draculaDark = actionWithData(themeMenu, QStringLiteral("dracula-dark"));
        QAction* tokyoDark = actionWithData(themeMenu, QStringLiteral("tokyo-night-dark"));
        QAction* solarizedDark = actionWithData(themeMenu, QStringLiteral("solarized-dark"));
        QAction* solarizedLight = actionWithData(themeMenu, QStringLiteral("solarized-light"));
        QAction* nourLight = actionWithData(themeMenu, QStringLiteral("nour-el-ain-light"));
        QAction* nourOcean = actionWithData(themeMenu, QStringLiteral("nour-el-ain-dark-ocean"));
        QAction* neonCyber = actionWithData(themeMenu, QStringLiteral("neon-cyber-dark"));
        QAction* neonMagenta = actionWithData(themeMenu, QStringLiteral("neon-cyber-magenta"));
        QVERIFY(arabic && english && scale125 && gruvboxLight && catppuccinLatte && catppuccinMocha &&
                draculaDark && tokyoDark && solarizedDark && solarizedLight && neonCyber && neonMagenta);
        QVERIFY(!actionWithData(themeMenu, QStringLiteral("nord-dark")));
        QVERIFY(!actionWithData(themeMenu, QStringLiteral("nord-light")));
        QCOMPARE(themeMenu->actions().size(), 7);
        QSet<QString> menuThemeIds;
        QList<QMenu*> pendingMenus{themeMenu};
        while (!pendingMenus.isEmpty()) {
            QMenu* current = pendingMenus.takeFirst();
            for (QAction* action : current->actions()) {
                if (action->menu()) pendingMenus.push_back(action->menu());
                else menuThemeIds.insert(action->data().toString());
            }
        }
        QSet<QString> definitionIds;
        for (const ThemeDefinition& definition : ThemeManager::availableThemes())
            definitionIds.insert(definition.id);
        QVERIFY(menuThemeIds == definitionIds);
        QCOMPARE(menuThemeIds.size(), 16);

        gruvboxLight->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("gruvbox-light"));
        QVERIFY(!ThemeManager::storedDarkTheme());
        QVERIFY(!ThemeManager::instance().isDark());
        scale125->trigger();
        QCOMPARE(ThemeManager::uiScaleMode(), QStringLiteral("125"));
        arabic->trigger();
        QVERIFY(LanguageManager::instance().isArabic());

        nourLight->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("nour-el-ain-light"));
        QCOMPARE(ThemeManager::instance().theme().bg, QColor(QStringLiteral("#eceff4")));
        nourOcean->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("nour-el-ain-dark-ocean"));
        QCOMPARE(ThemeManager::instance().theme().bg, QColor(QStringLiteral("#2e3440")));
        catppuccinLatte->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("catppuccin-latte"));
        QVERIFY(!ThemeManager::storedDarkTheme());
        catppuccinMocha->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("catppuccin-mocha"));
        QVERIFY(ThemeManager::storedDarkTheme());
        draculaDark->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("dracula-dark"));
        tokyoDark->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("tokyo-night-dark"));

        neonCyber->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("neon-cyber-dark"));
        QVERIFY(ThemeManager::storedDarkTheme());
        QCOMPARE(ThemeManager::instance().theme().bg, QColor(QStringLiteral("#071423")));
        QCOMPARE(ThemeManager::instance().theme().accentPrimary, QColor(QStringLiteral("#00e5ff")));

        neonMagenta->trigger();
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("neon-cyber-magenta"));
        QVERIFY(ThemeManager::storedDarkTheme());
        QCOMPARE(ThemeManager::instance().theme().bg, QColor(QStringLiteral("#0c0510")));
        QCOMPARE(ThemeManager::instance().theme().accentPrimary, QColor(QStringLiteral("#ff2dcc")));

        english->trigger();
        QVERIFY(!LanguageManager::instance().isArabic());
        QAction* scaleAuto = actionWithData(scaleMenu, QStringLiteral("auto"));
        QVERIFY(scaleAuto);
        scaleAuto->trigger();
        QCOMPARE(ThemeManager::uiScaleMode(), QStringLiteral("auto"));
        ThemeManager::instance().apply(*qApp, QStringLiteral("gruvbox-dark"));
        QCOMPARE(ThemeManager::themeId(), QStringLiteral("gruvbox-dark"));
    }
    void activeThemeReachesMarkdownAndApplicationSemanticStates() {
        const QString originalTheme = ThemeManager::themeId();
        struct RestoreTheme {
            QString id;
            ~RestoreTheme() { if (qApp) ThemeManager::instance().apply(*qApp, id); }
        } restoreTheme{originalTheme};
        // Include the code-defined palettes in the same sweep as the catalog themes. They are
        // intentionally absent from the appearance menu until unlocked, so unlock them here.
        ThemeManager::instance().revealNourElAin();
        QVERIFY(ThemeManager::isNourElAinUnlocked());
        MarkdownWorkspace workspace;
        workspace.setMarkdown(QStringLiteral("# Theme heading\n$E=mc^2$"));
        QApplication::processEvents();
        QPlainTextEdit* editor = workspace.editor();
        QVERIFY(editor);
        auto foregroundAt = [editor](int blockNumber, int position) {
            const QTextBlock block = editor->document()->findBlockByNumber(blockNumber);
            if (!block.isValid() || !block.layout()) return QColor();
            for (const QTextLayout::FormatRange& range : block.layout()->formats())
                if (position >= range.start && position < range.start + range.length)
                    return range.format.foreground().color();
            return QColor();
        };
        const auto styleRule = [](const QString& sheet, const QString& selector) {
            const QRegularExpression re(QRegularExpression::escape(selector) + QStringLiteral("\\s*\\{([^}]*)\\}"));
            const auto match = re.match(sheet);
            return match.hasMatch() ? match.captured(1) : QString();
        };
        const QStringList expectedThemes = [&] {
            QStringList ids;
            for (const ThemeDefinition& definition : ThemeManager::availableThemes()) ids.push_back(definition.id);
            for (const BundledTheme& hidden : NourElAin::palettes())
                if (!ids.contains(hidden.id)) ids.push_back(hidden.id);
            return ids;
        }();
        QVERIFY(!expectedThemes.isEmpty());
        QSignalSpy themeChanges(&ThemeManager::instance(), &ThemeManager::themeChanged);
        int appliedThemes = 0;
        for (const QString& id : expectedThemes) {
            ThemeManager::instance().apply(*qApp, id);
            ++appliedThemes;
            QCOMPARE(themeChanges.count(), appliedThemes);
            const Theme& theme = ThemeManager::instance().theme();
            QApplication::processEvents();
            QCOMPARE(ThemeManager::themeId(), id);
            QCOMPARE(qApp->palette().color(QPalette::Window), theme.bg);
            QCOMPARE(qApp->palette().color(QPalette::Text), theme.text);
            QCOMPARE(foregroundAt(0, 0), theme.primaryText);
            QCOMPARE(foregroundAt(1, 1), theme.aquaText);

            const QString sheet = qApp->styleSheet();
            QVERIFY2(!sheet.contains(QLatin1Char('@')), qPrintable(id + QStringLiteral(": unresolved theme token")));
            QVERIFY(styleRule(sheet, QStringLiteral("QPushButton#primary")).contains(theme.accentPrimaryMark.name()));
            QVERIFY(styleRule(sheet, QStringLiteral("QPushButton#primary:hover")).contains(theme.accentPrimaryHoverMark.name()));
            QVERIFY(styleRule(sheet, QStringLiteral("QPushButton#primary:pressed")).contains(theme.accentPrimaryPressedMark.name()));
            QVERIFY(styleRule(sheet, QStringLiteral("QLabel#fieldError")).contains(theme.errorText.name()));
            QVERIFY(styleRule(sheet, QStringLiteral("QPushButton#modeTab:checked")).contains(theme.primaryText.name()));
        }
    }

    void saveSessionButtonWritesToTheDatabase() {
        go(1);
        m_app->context().log.setNotes("toolbar-save-marker");
        click(findButton(m_app->refraction, "Save"));
        QVERIFY(QFile::exists(databaseFile()));
        App reopened(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});
        QCOMPARE(QString::fromStdString(reopened.context().log.notes()), QStringLiteral("toolbar-save-marker"));
    }

    // ------------------------------------------------------------------ experiments
    void refractionUpdatesWhileTyping() {
        go(1);
        auto fields = m_app->refraction->findChildren<UnitField*>();
        QVERIFY(fields.size() >= 3);
        const QString before = bigValue(m_app->refraction);
        typeInto(fields[2], "40");                                       // θ₁ = 40°, NO Enter / focus change
        QTest::qWait(700);
        const QString after = bigValue(m_app->refraction);
        QVERIFY2(after != before, qPrintable("register did not update while typing: " + before + " -> " + after));
        QVERIFY2(after.startsWith("74."), qPrintable(after));
    }
    void calculateButtonSavesARun() {
        go(1);
        const int runs = m_app->context().log.savedCalculations();
        click(findControl(m_app->refraction, "calculate"));
        QCOMPARE(m_app->context().log.savedCalculations(), runs + 1);
    }
    void refractionPresetsSynchronizeMediaNamesIndicesAndModeDefaults() {
        goTo(m_app->refraction);
        click(findControl(m_app->refraction, QStringLiteral("resetParameters")));
        auto* controlsScroll = m_app->refraction->findChild<QScrollArea*>(QStringLiteral("refractionControlsScroll"));
        auto* presetFoldout = m_app->refraction->findChild<QToolButton*>(QStringLiteral("experimentFoldout"));
        auto* n1 = m_app->refraction->findChild<UnitField*>(QString::fromLatin1(FieldIds::refractiveIndex1));
        auto* n2 = m_app->refraction->findChild<UnitField*>(QString::fromLatin1(FieldIds::refractiveIndex2));
        auto* angle = m_app->refraction->findChild<UnitField*>(QString::fromLatin1(FieldIds::incidentAngle));
        auto* incidentMedium = m_app->refraction->findChild<QComboBox*>(QStringLiteral("refractionIncidentMedium"));
        auto* transmittedMedium = m_app->refraction->findChild<QComboBox*>(QStringLiteral("refractionTransmittedMedium"));
        auto* mode = m_app->refraction->findChild<ModeTabs*>();
        auto* canvas = m_app->refraction->findChild<RefractionCanvas*>();
        QVERIFY(controlsScroll && presetFoldout && n1 && n2 && angle && incidentMedium && transmittedMedium && mode && canvas);
        controlsScroll->ensureWidgetVisible(presetFoldout);
        QApplication::processEvents();
        if (!presetFoldout->isChecked()) click(presetFoldout);
        const auto clickPreset = [this, controlsScroll](const QString& label) {
            QPushButton* button = findButton(m_app->refraction, label);
            if (!button) return false;
            controlsScroll->ensureWidgetVisible(button);
            QApplication::processEvents();
            click(button);
            return true;
        };

        QVERIFY(clickPreset(QStringLiteral("Air→Glass · 30°")));
        QCOMPARE(incidentMedium->currentData().toString(), QStringLiteral("air"));
        QCOMPARE(transmittedMedium->currentData().toString(), QStringLiteral("crown"));
        QCOMPARE(n1->value(), 1.0);
        QCOMPARE(n2->value(), 1.5);
        QCOMPARE(QString::fromStdString(canvas->input().name1), QStringLiteral("Air"));
        QCOMPARE(QString::fromStdString(canvas->input().name2), QStringLiteral("Crown glass"));

        QVERIFY(clickPreset(QStringLiteral("TIR · 50°")));
        QCOMPARE(mode->current(), 1);
        QCOMPARE(angle->value(), 50.0);
        QCOMPARE(incidentMedium->currentData().toString(), QStringLiteral("crown"));
        QCOMPARE(transmittedMedium->currentData().toString(), QStringLiteral("air"));
        click(findButton(m_app->refraction, QStringLiteral("Refraction")));
        QCOMPARE(mode->current(), 0);
        QCOMPARE(angle->value(), 30.0); // preset mode changes update the same default-angle tracker as manual mode changes

        QVERIFY(clickPreset(QStringLiteral("Water→Air · 45°")));
        QCOMPARE(incidentMedium->currentData().toString(), QStringLiteral("water"));
        QCOMPARE(transmittedMedium->currentData().toString(), QStringLiteral("air"));
        QCOMPARE(n1->value(), 1.333);
        QCOMPARE(n2->value(), 1.0);
        QCOMPARE(angle->value(), 45.0);
        QCOMPARE(QString::fromStdString(canvas->input().name1), QStringLiteral("Water"));
        QCOMPARE(QString::fromStdString(canvas->input().name2), QStringLiteral("Air"));
        const Snapshot* snapshot = m_app->context().log.snapshot("Refraction & TIR");
        QVERIFY(snapshot);
        QVERIFY(QString::fromStdString(snapshot->series.description).contains(QStringLiteral("Water → Air")));
    }
    void refractionOutOfRangeAngleRetainsLastValidDiagramAndChart() {
        goTo(m_app->refraction);
        click(findControl(m_app->refraction, QStringLiteral("resetParameters")));
        auto* canvas = m_app->refraction->findChild<RefractionCanvas*>();
        auto* chart = m_app->refraction->findChild<LineChart*>();
        auto* angle = m_app->refraction->findChild<UnitField*>(QString::fromLatin1(FieldIds::incidentAngle));
        QVERIFY(canvas && chart && angle);
        const double lastValidAngle = canvas->input().theta1;
        const QList<ChartSeries> lastValidSeries = chart->series();
        const Snapshot* lastValidSnapshot = m_app->context().log.snapshot("Refraction & TIR");
        QVERIFY(lastValidSnapshot);
        const std::string lastValidHeadline = lastValidSnapshot->headline;
        QSignalSpy snapshotSpy(&m_app->context(), &AppContext::snapshotChanged);
        QVERIFY(snapshotSpy.isValid());

        typeInto(angle, QStringLiteral("90"));
        QTRY_VERIFY_WITH_TIMEOUT(m_app->refraction->isPaused(), 1500);
        QVERIFY(angle->hasError());
        QCOMPARE(angle->value(), 90.0);
        QCOMPARE(canvas->input().theta1, lastValidAngle);
        QCOMPARE(chart->series().size(), lastValidSeries.size());
        for (qsizetype i = 0; i < lastValidSeries.size(); ++i) {
            const ChartSeries& actual = chart->series()[i];
            const ChartSeries& expected = lastValidSeries[i];
            QCOMPARE(actual.line, expected.line);
            QCOMPARE(actual.markers, expected.markers);
            QCOMPARE(actual.points.size(), expected.points.size());
            for (qsizetype point = 0; point < expected.points.size(); ++point)
                QCOMPARE(actual.points[point], expected.points[point]);
            QCOMPARE(actual.xUncertainties, expected.xUncertainties);
            QCOMPARE(actual.yUncertainties, expected.yUncertainties);
        }
        QCOMPARE(snapshotSpy.count(), 0); // a paused edit is not a new published experiment snapshot
        const Snapshot* retainedSnapshot = m_app->context().log.snapshot("Refraction & TIR");
        QVERIFY(retainedSnapshot);
        QCOMPARE(QString::fromStdString(retainedSnapshot->headline), QString::fromStdString(lastValidHeadline));

        click(findControl(m_app->refraction, QStringLiteral("restoreInput")));
        QTRY_VERIFY_WITH_TIMEOUT(!m_app->refraction->isPaused(), 1500);
        QCOMPARE(angle->value(), lastValidAngle);
        QCOMPARE(canvas->input().theta1, lastValidAngle);
    }
    void resetButtonRestoresDefaults() {
        go(1);
        click(findControl(m_app->refraction, "resetParameters"));
        auto fields = m_app->refraction->findChildren<UnitField*>();
        QCOMPARE(fields[2]->text(), QString("30.00"));
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->refraction), QString("48.5904°"), 1500);
    }
    void refractionDiagramFillsCenterAndSendsChartToGraphing() {
        const QSize originalSize = win().size();
        win().resize(1536, 864);
        go(1);
        auto* responsiveTabs = m_app->refraction->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        auto* canvas = m_app->refraction->findChild<RefractionCanvas*>();
        auto* chart = m_app->refraction->findChild<LineChart*>();
        auto* angle = m_app->refraction->findChild<UnitField*>(QString::fromLatin1(FieldIds::incidentAngle));
        QVERIFY(responsiveTabs && canvas && chart && angle);
        // The Analysis tab is gone: the chart now lives in Graphing Tools ("Send to graph"),
        // so the diagram owns the center column and the chart panel stays hidden.
        QVERIFY(!m_app->refraction->findChild<QTabWidget*>(QStringLiteral("refractionVisualizationTabs")));
        QVERIFY(canvas->isVisibleTo(&win()));
        QVERIFY(!chart->isVisibleTo(&win()));
        QVERIFY(!responsiveTabs->isVisibleTo(&win()));

        // The hidden chart panel still tracks the mode through its title.
        Panel* chartPanel = nullptr;
        for (Panel* panel : m_app->refraction->findChildren<Panel*>())
            if (panel->findChild<LineChart*>()) chartPanel = panel;
        QVERIFY(chartPanel);
        auto* chartTitle = chartPanel->findChild<QLabel*>(QStringLiteral("panelTitle"));
        QVERIFY(chartTitle);
        QCOMPARE(chartTitle->text(), QStringLiteral("Regression analysis"));
        click(findButton(m_app->refraction, QStringLiteral("TIR")));
        QCOMPARE(chartTitle->text(), QStringLiteral("Critical-angle sweep"));
        click(findButton(m_app->refraction, QStringLiteral("Refraction")));
        QCOMPARE(chartTitle->text(), QStringLiteral("Regression analysis"));

        QCOMPARE(angle->toolTip(), QStringLiteral("Angle of incidence measured from the surface normal, in degrees (0° ≤ θ₁ < 90°)."));
        chooseLanguage(UiLanguage::Arabic);
        QCOMPARE(angle->toolTip(), QStringLiteral("زاوية السقوط مقيسة من العمود المقام، بالدرجات (0° ≤ θ₁ < 90°)."));
        chooseLanguage(UiLanguage::English);
        QCOMPARE(angle->toolTip(), QStringLiteral("Angle of incidence measured from the surface normal, in degrees (0° ≤ θ₁ < 90°)."));

        // "Send to graph" publishes the on-page chart and opens Graphing Tools with it plotted.
        auto* sendGraph = m_app->refraction->findChild<QPushButton*>(QStringLiteral("sendToGraph"));
        QVERIFY(sendGraph);
        click(sendGraph);
        QCOMPARE(win().currentPage(), idx(m_app->graphing));
        QVERIFY(m_app->graphing->plottedSeriesCount() >= 1);
        const Snapshot* snapshot = m_app->context().log.snapshot("Refraction & TIR");
        QVERIFY(snapshot);
        QVERIFY(!snapshot->chart.curve.empty());

        go(1);
        win().resize(1080, 720);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->isVisibleTo(&win()) && responsiveTabs->count() == 3, 1500);
        responsiveTabs->setCurrentIndex(1); // Reveal the central visualization workspace.
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisibleTo(&win()), 1000);
        QVERIFY(!chart->isVisibleTo(&win()));
        win().resize(originalSize);
    }
    void unitSuffixAndSpinnersShareTheInputShell() {
        goTo(m_app->michelson);
        UnitField* field = nullptr;
        for (UnitField* candidate : m_app->michelson->findChildren<UnitField*>()) {
            auto* spinner = candidate->findChild<QWidget*>("spinnerControls");
            if (candidate->unit() == QStringLiteral("µm") && spinner && spinner->isVisible()) {
                field = candidate;
                break;
            }
        }
        QVERIFY(field);
        auto* shell = field->findChild<QFrame*>("inputShell");
        auto* unit = field->findChild<QLabel*>("unit");
        auto* spinner = field->findChild<QWidget*>("spinnerControls");
        QVERIFY(shell && unit && spinner);
        QCOMPARE(unit->parentWidget(), shell);
        QCOMPARE(spinner->parentWidget(), shell);
        QVERIFY(shell->rect().contains(unit->geometry()));
        QVERIFY(shell->rect().contains(spinner->geometry()));
        QVERIFY(field->findChild<QPushButton*>("pasteButton") == nullptr);

        field->setError(true, QStringLiteral("Enter a valid value."));
        QVERIFY(shell->property("error").toBool());
        field->setError(false);
        field->edit()->setFocus(Qt::OtherFocusReason);
        QTRY_VERIFY(shell->property("focused").toBool());
    }

    void spinnerArrowsStepTheValue() {
        go(1);
        auto fields = m_app->refraction->findChildren<UnitField*>();
        const double before = fields[0]->value();
        QTest::mouseClick(fields[0]->edit(), Qt::LeftButton);
        QTest::keyClick(fields[0]->edit(), Qt::Key_Up);
        QVERIFY(fields[0]->value() > before);
        auto* up = fields[0]->findChild<QWidget*>("spinUp");             // the clickable ▲ of the ↕ control
        QVERIFY2(up, "spinner has no clickable arrows");
        const double mid = fields[0]->value();
        click(up);
        QVERIFY(fields[0]->value() > mid);
    }
    void unitFieldArrowsStepOneUnitWithSliderWithoutSpinner() {
        // A field whose step comes from its slider bar (no spinner arrows): every arrow key moves
        // the value — and with it the bar handle — by exactly one tick of the bar's step.
        UnitField field(QStringLiteral("nm"));
        field.setSlider(0.0, 100.0, 0.5, 1);
        field.setValue(10.0, 1);
        field.show();
        QApplication::processEvents();
        auto* slider = field.slider();
        QVERIFY(slider);
        QCOMPARE(slider->value(), 20);                 // 10.0 nm in 0.5 nm ticks
        field.edit()->setFocus(Qt::OtherFocusReason);
        QTest::keyClick(field.edit(), Qt::Key_Up);
        QCOMPARE(field.value(), 10.5);
        QCOMPARE(slider->value(), 21);                 // the bar moved exactly one tick
        QTest::keyClick(field.edit(), Qt::Key_Right);
        QCOMPARE(field.value(), 11.0);
        QCOMPARE(slider->value(), 22);
        QTest::keyClick(field.edit(), Qt::Key_Left);
        QCOMPARE(field.value(), 10.5);
        QCOMPARE(slider->value(), 21);
        QTest::keyClick(field.edit(), Qt::Key_Down);
        QCOMPARE(field.value(), 10.0);
        QCOMPARE(slider->value(), 20);
    }
    void unitFieldWithoutAnyStepKeepsTextArrowBehaviour() {
        // No spinner and no slider means no step unit exists: the arrows keep their text-editing
        // job (moving the caret) instead of inventing a step the field never declared.
        UnitField field(QStringLiteral("nm"));
        field.setValue(12.5, 1);
        field.show();
        QApplication::processEvents();
        field.edit()->setFocus(Qt::OtherFocusReason);
        field.edit()->setCursorPosition(0);
        QTest::keyClick(field.edit(), Qt::Key_Right);
        QCOMPARE(field.value(), 12.5);
        QCOMPARE(field.edit()->cursorPosition(), 1);
    }
    void michelsonBarsStepOneUnitPerArrowPress() {
        goTo(m_app->michelson);
        auto* coarse = m_app->michelson->findChild<QSlider*>(QStringLiteral("michelsonCoarseMirrorSlider"));
        auto* lambdaSlider = m_app->michelson->findChild<QSlider*>(QStringLiteral("michelsonWavelengthSlider"));
        auto* tilt = m_app->michelson->findChild<QSlider*>(QStringLiteral("michelsonTiltSlider"));
        QVERIFY(coarse && lambdaSlider && tilt);
        const int coarseStart = coarse->value();
        coarse->setFocus(Qt::OtherFocusReason);
        QTest::keyClick(coarse, Qt::Key_Right);
        QCOMPARE(coarse->value(), coarseStart + 1);    // one press, one nanometre
        QTest::keyClick(coarse, Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(coarse->value(), coarseStart + 11);   // Shift is the fast step: ten units
        QTest::keyClick(coarse, Qt::Key_Left);
        QCOMPARE(coarse->value(), coarseStart + 10);
        const int lambdaStart = lambdaSlider->value();
        lambdaSlider->setFocus(Qt::OtherFocusReason);
        QTest::keyClick(lambdaSlider, Qt::Key_Right);
        QCOMPARE(lambdaSlider->value(), lambdaStart + 1);
        // The tilt bar lives in the Advanced settings foldout: open it so the bar can take focus.
        QToolButton* advanced = nullptr;
        for (QToolButton* foldout : m_app->michelson->findChildren<QToolButton*>(QStringLiteral("experimentFoldout")))
            if (foldout->text() == QStringLiteral("Advanced settings")) advanced = foldout;
        QVERIFY(advanced);
        if (!advanced->isChecked()) click(advanced);
        QApplication::processEvents();
        const int tiltStart = tilt->value();
        tilt->setFocus(Qt::OtherFocusReason);
        QTest::keyClick(tilt, Qt::Key_Right);
        QCOMPARE(tilt->value(), tiltStart + 1);
        QTest::keyClick(tilt, Qt::Key_Down);
        QCOMPARE(tilt->value(), tiltStart);
        click(advanced);                               // leave the panel as it was found
    }
    void modeTabsSwitchTheExperimentView() {
        go(1);
        click(findButton(m_app->refraction, "TIR"));
        QTest::qWait(50);
        QVERIFY2(allLabelTexts(m_app->refraction).join("|").contains("TIR", Qt::CaseSensitive), "TIR tab shows nothing");
        click(findButton(m_app->refraction, "Refraction"));
        go(2);
        click(findButton(m_app->lenses, "Mirror"));
        QTest::qWait(50);
        click(findButton(m_app->lenses, "Thin lens"));
    }
    void refractionAndTirAnnotationsStayInsideNarrowCanvases() {
        RefractionInput input;
        input.n1 = 1.5;
        input.n2 = 1.0;
        input.theta1 = 50.0;
        const bool startedArabic = LanguageManager::instance().isArabic();
        const auto hasClearSideMargins = [](GridCanvas* canvas) {
            canvas->setBackgroundGrid(false);
            QApplication::processEvents();
            QImage shot(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            shot.fill(Qt::transparent);
            canvas->render(&shot);
            const QColor background = ThemeManager::instance().theme().canvas;
            for (int y = 0; y < shot.height(); ++y) {
                for (int x : {0, 1, 2, 3, shot.width() - 4, shot.width() - 3, shot.width() - 2, shot.width() - 1})
                    if (shot.pixelColor(x, y) != background) return false;
            }
            return true;
        };
        for (UiLanguage language : {UiLanguage::English, UiLanguage::Arabic}) {
            chooseLanguage(language);
            RefractionCanvas refraction;
            refraction.resize(220, 300);
            refraction.setInput(input, QStringLiteral("Crown glass"), QStringLiteral("Air"));
            refraction.show();
            QApplication::processEvents();
            QCOMPARE(refraction.width(), 220);
            QVERIFY2(hasClearSideMargins(&refraction), "Refraction text or legend touched the narrow canvas edge");

            TirCanvas tir;
            tir.resize(220, 300);
            tir.setInput(input);
            tir.show();
            QApplication::processEvents();
            QCOMPARE(tir.width(), 220);
            QVERIFY2(hasClearSideMargins(&tir), "TIR annotation or adaptive legend touched the narrow canvas edge");
        }
        chooseLanguage(startedArabic ? UiLanguage::Arabic : UiLanguage::English);
    }
    void experimentActionsStayPinnedOutsideControlScrollAreas() {
        win().resize(1280, 720);
        goTo(m_app->wave);
        auto* waveScroll = m_app->wave->findChild<QScrollArea*>("controlsScroll");
        auto* waveFooter = m_app->wave->findChild<QFrame*>("experimentActionFooter");
        auto* waveTabs = m_app->wave->findChild<ModeTabs*>("waveModeTabs");
        auto* waveCalculate = findControl(m_app->wave, "calculate");
        auto* waveNotes = m_app->wave->findChild<QPushButton*>("sendToNotes");
        auto* waveReset = findControl(m_app->wave, "resetParameters");
        QVERIFY(waveScroll && waveFooter && waveTabs && waveCalculate && waveNotes && waveReset);
        QVERIFY(!waveScroll->widget()->isAncestorOf(waveCalculate));
        QVERIFY(!waveScroll->widget()->isAncestorOf(waveNotes));
        QVERIFY(!waveScroll->widget()->isAncestorOf(waveReset));
        // Mode tabs live beside the scroll area, so changing views never requires scrolling to them.
        QVERIFY(!waveScroll->widget()->isAncestorOf(waveTabs));
        QVERIFY(waveFooter->isAncestorOf(waveCalculate) && waveFooter->isAncestorOf(waveNotes));
        QVERIFY(waveFooter->isAncestorOf(waveReset));
        waveScroll->verticalScrollBar()->setValue(waveScroll->verticalScrollBar()->maximum());
        QApplication::processEvents();
        QVERIFY(waveCalculate->isVisibleTo(&win()) && waveNotes->isVisibleTo(&win()) && waveReset->isVisibleTo(&win()));
        QVERIFY(waveTabs->isVisibleTo(&win()));

        goTo(m_app->michelson);
        auto* michelsonScroll = m_app->michelson->findChild<QScrollArea*>("controlsScroll");
        auto* michelsonFooter = m_app->michelson->findChild<QFrame*>("experimentActionFooter");
        auto* michelsonCalculate = findControl(m_app->michelson, "calculate");
        QToolButton* presets = nullptr;
        for (QToolButton* foldout : m_app->michelson->findChildren<QToolButton*>("experimentFoldout"))
            if (foldout->text() == QStringLiteral("Presets")) { presets = foldout; break; }
        QVERIFY(michelsonScroll && michelsonFooter && michelsonCalculate && presets);
        QVERIFY(michelsonScroll->widget()->isAncestorOf(presets));
        QVERIFY(!michelsonScroll->widget()->isAncestorOf(michelsonCalculate));
        QVERIFY(michelsonFooter->isAncestorOf(michelsonCalculate));
        michelsonScroll->ensureWidgetVisible(presets);
        QApplication::processEvents();
        if (!presets->isChecked()) click(presets);
        QPushButton* preset = findButton(m_app->michelson, "He-Ne · 632.8 nm");
        QVERIFY(preset);
        michelsonScroll->ensureWidgetVisible(preset);
        QApplication::processEvents();
        QVERIFY(preset->isVisibleTo(&win()));
        QVERIFY(michelsonCalculate->isVisibleTo(&win()));
    }

    void secondaryActionsWrapInsteadOfClippingWhenNarrow() {
        goTo(m_app->wave);
        const bool startedArabic = LanguageManager::instance().isArabic();
        auto* secondary = m_app->wave->findChild<QWidget*>(QStringLiteral("secondaryActions"));
        auto* reset = findControl(m_app->wave, QStringLiteral("resetParameters"));
        auto* notes = m_app->wave->findChild<QPushButton*>(QStringLiteral("sendToNotes"));
        auto* graph = m_app->wave->findChild<QPushButton*>(QStringLiteral("sendToGraph"));
        QVERIFY(secondary && reset && notes && graph);
        const QList<QPushButton*> buttons{reset, notes, graph};
        const auto labelsFit = [&buttons] {
            for (QPushButton* button : buttons)
                QVERIFY2(button->width() >= button->fontMetrics().horizontalAdvance(button->text()) + 16,
                         qPrintable(QStringLiteral("clipped secondary action label: ") + button->text()));
        };
        const auto noOverlap = [&buttons] {
            for (int i = 0; i < buttons.size(); ++i)
                for (int j = i + 1; j < buttons.size(); ++j)
                    QVERIFY2(!buttons[i]->geometry().intersects(buttons[j]->geometry()),
                             "secondary actions overlap");
        };
        const auto exerciseNarrowRow = [&] {
            labelsFit();
            noOverlap();
            // Force the row narrower than the three labels together: it must wrap to a second
            // line (Reset stays on the first), never squeeze a label or overlap a neighbour.
            const int firstLineY = reset->y();
            secondary->setFixedWidth(170);
            QApplication::processEvents();
            QTRY_VERIFY_WITH_TIMEOUT(notes->y() > firstLineY || graph->y() > firstLineY, 1000);
            QCOMPARE(reset->y(), firstLineY);
            labelsFit();
            noOverlap();
            secondary->setMinimumWidth(0);              // hand the width back to the layout
            secondary->setMaximumWidth(QWIDGETSIZE_MAX);
            QApplication::processEvents();
            QTRY_VERIFY_WITH_TIMEOUT(secondary->width() > 200, 1000);
            labelsFit();
            noOverlap();
        };
        exerciseNarrowRow();
        chooseLanguage(UiLanguage::Arabic);       // the long-label language is the real stress case
        QTRY_VERIFY_WITH_TIMEOUT([&] { return notes->width() > 0 && graph->width() > 0; }(), 1000);
        exerciseNarrowRow();
        chooseLanguage(startedArabic ? UiLanguage::Arabic : UiLanguage::English);
    }
    void michelsonModeTabsFitTheirLabels() {
        win().resize(1280, 720);
        goTo(m_app->michelson);
        const auto tabs = m_app->michelson->findChildren<QPushButton*>("modeTab");
        QCOMPARE(tabs.size(), 3);
        const QStringList labels{QStringLiteral("Shift"), QStringLiteral("Fringes"), QStringLiteral("Laser λ")};
        for (int i = 0; i < tabs.size(); ++i) {
            QCOMPARE(tabs[i]->text(), labels[i]);
            QVERIFY(tabs[i]->isVisibleTo(&win()));
            QVERIFY2(tabs[i]->width() >= tabs[i]->fontMetrics().horizontalAdvance(tabs[i]->text()) + 16,
                     qPrintable(QStringLiteral("Michelson tab label is clipped: %1, width %2")
                                    .arg(tabs[i]->text()).arg(tabs[i]->width())));
            QVERIFY(!tabs[i]->toolTip().isEmpty());
        }
        QCOMPARE(tabs[0]->accessibleName(), QStringLiteral("Displacement mode"));
        QCOMPARE(tabs[2]->accessibleName(), QStringLiteral("Laser wavelength mode"));
    }

    void invalidInputPausesAndRestoreButtonWorks() {
        go(4);
        auto fields = m_app->wave->findChildren<UnitField*>();             // λ, d, L, m
        typeInto(fields[1], "0");
        QTest::qWait(700);
        auto* calc = findControl(m_app->wave, "calculate");
        QVERIFY(calc);
        QVERIFY2(!calc->isEnabled(), "Calculate must be disabled while the input is invalid");
        auto* restore = findControl(m_app->wave, "restoreInput");
        QVERIFY2(restore, "no Restore button in the invalid state");
        click(restore);
        QTest::qWait(100);
        QCOMPARE(fields[1]->text(), QString("0.250"));
        QVERIFY(findControl(m_app->wave, "calculate")->isEnabled());
    }

    void slitVisualizationsTrackTheirEnvelopeModesAndExactOrders() {
        goTo(m_app->wave);
        auto* doubleSlitCanvas = m_app->wave->findChild<WaveCanvas*>();
        auto* envelopeToggle = m_app->wave->findChild<QCheckBox*>("showEnvelopeToggle");
        auto* exactToggle = m_app->wave->findChild<QCheckBox*>("exactFormulaToggle");
        QVERIFY(doubleSlitCanvas && envelopeToggle && exactToggle);
        auto* waveDiagramOptions = m_app->wave->findChild<QWidget*>("waveDiagramOptions");
        auto* waveControlsScroll = m_app->wave->findChild<QScrollArea*>("controlsScroll");
        QVERIFY(waveDiagramOptions && waveControlsScroll);
        QVERIFY(waveControlsScroll->widget()->isAncestorOf(waveDiagramOptions));
        QVERIFY(waveDiagramOptions->findChild<QCheckBox*>("showEnvelopeToggle") == envelopeToggle);
        auto* presets = m_app->wave->findChild<QToolButton*>("experimentFoldout");
        QVERIFY(presets && waveControlsScroll);
        waveControlsScroll->ensureWidgetVisible(presets);
        QApplication::processEvents();
        if (!presets->isChecked()) click(presets);
        auto* doubleSlitEnvelopePreset = findButton(m_app->wave, "Envelope");
        QVERIFY(doubleSlitEnvelopePreset);
        click(doubleSlitEnvelopePreset);
        QTRY_VERIFY(doubleSlitCanvas->input().showEnvelope && envelopeToggle->isChecked());
        click(envelopeToggle);
        QTRY_VERIFY(!doubleSlitCanvas->input().showEnvelope);
        click(envelopeToggle);
        QTRY_VERIFY(doubleSlitCanvas->input().showEnvelope);

        UnitField* order = nullptr;
        for (UnitField* field : m_app->wave->findChildren<UnitField*>())
            if (field->property("fieldId").toString() == QLatin1String("m")) order = field;
        QVERIFY(order);
        typeInto(order, "500");
        click(exactToggle);
        QTRY_VERIFY_WITH_TIMEOUT(!findControl(m_app->wave, "calculate")->isEnabled(), 1500);
        click(exactToggle);                                                               // an impossible order is invalid under either geometry
        QTRY_VERIFY_WITH_TIMEOUT(!findControl(m_app->wave, "calculate")->isEnabled(), 1500);
        click(findControl(m_app->wave, "restoreInput"));

        goTo(m_app->singleSlit);
        auto* singleSlitCanvas = m_app->singleSlit->findChild<SingleSlitCanvas*>();
        QVERIFY(singleSlitCanvas);
        click(modeTab(m_app->singleSlit, "Envelope"));
        auto* envelopeOnly = m_app->singleSlit->findChild<QCheckBox*>("showEnvelopeOnly");
        auto* singleSlitSeparation = m_app->singleSlit->findChild<UnitField*>(QString::fromLatin1(FieldIds::slitSeparation));
        auto* singleSlitOptions = m_app->singleSlit->findChild<QWidget*>("singleSlitDiagramOptions");
        auto* singleSlitControls = m_app->singleSlit->findChild<QScrollArea*>("controlsScroll");
        QVERIFY(envelopeOnly && singleSlitSeparation && singleSlitOptions && singleSlitControls);
        QVERIFY(singleSlitControls->widget()->isAncestorOf(singleSlitOptions));
        QVERIFY(singleSlitOptions->findChild<QCheckBox*>("showEnvelopeOnly") == envelopeOnly);
        QTRY_VERIFY(singleSlitCanvas->input().envelope && !envelopeOnly->isHidden());
        click(envelopeOnly);
        QTRY_VERIFY(singleSlitCanvas->input().envelopeOnly);
        QTRY_VERIFY(singleSlitCanvas->secondApertureRect().isEmpty());
        QTRY_VERIFY(singleSlitSeparation->parentWidget()->isHidden());
        auto* controlsScroll = m_app->singleSlit->findChild<QScrollArea*>("controlsScroll");
        auto* presetFoldout = m_app->singleSlit->findChild<QToolButton*>("experimentFoldout");
        QVERIFY(controlsScroll && presetFoldout);
        controlsScroll->ensureWidgetVisible(presetFoldout);
        QApplication::processEvents();
        if (!presetFoldout->isChecked()) click(presetFoldout);
        QPushButton* envelopePreset = nullptr;
        for (QPushButton* button : m_app->singleSlit->findChildren<QPushButton*>("presetBtn"))
            if (button->text() == QLatin1String("Envelope")) envelopePreset = button;
        QVERIFY(envelopePreset);
        controlsScroll->ensureWidgetVisible(envelopePreset);
        QApplication::processEvents();
        click(envelopePreset);
        QTRY_VERIFY(singleSlitCanvas->input().envelope && !singleSlitCanvas->input().envelopeOnly && !envelopeOnly->isChecked());
        QTRY_VERIFY(!singleSlitCanvas->secondApertureRect().isEmpty());
        QTRY_VERIFY(!singleSlitSeparation->parentWidget()->isHidden());
        auto* reset = findControl(m_app->singleSlit, "resetParameters");
        QVERIFY(reset && reset->isEnabled());
        reset->click();
        QTRY_VERIFY(!singleSlitCanvas->input().envelope && envelopeOnly->isHidden());
        QVERIFY(singleSlitSeparation->parentWidget()->isHidden());
    }

    void doubleSlitMeasurementModeInfersParametersAndExportsObservation() {
        goTo(m_app->wave);
        auto* labMode = m_app->wave->findChild<QComboBox*>("doubleSlitLabMode");
        auto* target = m_app->wave->findChild<QComboBox*>("doubleSlitInferenceTarget");
        auto* measurementFields = m_app->wave->findChild<QWidget*>("doubleSlitMeasurementFields");
        auto* measuredY = m_app->wave->findChild<UnitField*>("measuredY");
        auto* wavelength = m_app->wave->findChild<UnitField*>("lambda");
        auto* chart = m_app->wave->findChild<LineChart*>();
        auto* readout = m_app->wave->findChild<QLabel*>("doubleSlitChartReadout");
        QVERIFY(labMode && target && measurementFields && measuredY && wavelength && chart && readout);
        QVERIFY(chart->readoutEnabled());
        QCOMPARE(readout->contentsMargins().bottom(), ThemeManager::space(UiSpace::Compact));

        labMode->setCurrentIndex(1);
        QTRY_VERIFY(measurementFields->isVisible());
        QVERIFY(!wavelength->isEnabled());
        const Snapshot* snapshot = m_app->context().log.snapshot("Wave Interference");
        QVERIFY(snapshot);
        QCOMPARE(QString::fromStdString(snapshot->series.id), QStringLiteral("double_slit_measurement"));
        QCOMPARE(snapshot->series.rows.size(), std::size_t(1));
        QVERIFY(std::fabs(snapshot->series.rows[0][6]) < 1e-8);

        target->setCurrentIndex(1); // infer d; λ and L are the known inputs
        QTRY_VERIFY(wavelength->isEnabled());
        const Snapshot* separationSnapshot = m_app->context().log.snapshot("Wave Interference");
        QVERIFY(separationSnapshot);
        QVERIFY(std::fabs(separationSnapshot->series.rows[0][3] - 0.25) < 1e-8);

        // The on-page chart is hidden now (it lives in Graphing Tools), so drive its
        // readout signal directly: the page-side wiring is what is under test here.
        emit chart->readoutChanged(1.25, 0.5, true);
        QTRY_VERIFY_WITH_TIMEOUT(readout->text().contains(QStringLiteral("1.250")), 1500);
        QVERIFY(!readout->text().contains(QStringLiteral("Hover")));

        const double beforeClick = measuredY->value();
        emit chart->pointClicked(beforeClick + 1.25, 0.0);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(measuredY->value() - (beforeClick + 1.25)) < 1e-6, 1500);
        const Snapshot* clickedSnapshot = m_app->context().log.snapshot("Wave Interference");
        QVERIFY(clickedSnapshot);
        QVERIFY(std::fabs(clickedSnapshot->series.rows[0][1] - measuredY->value()) < 1e-4);

        auto* canvas = m_app->wave->findChild<WaveCanvas*>("doubleSlit2dCanvas");
        auto* displayModes = m_app->wave->findChild<ModeTabs*>("waveModeTabs");
        QVERIFY(canvas && displayModes);
        QVERIFY(canvas->accessibleName().contains(QStringLiteral("2D")));
        QVERIFY(canvas->accessibleDescription().contains(QStringLiteral("two-dimensional")));
        QVERIFY(displayModes->toolTip().contains(QStringLiteral("two-dimensional")));
        QTRY_VERIFY(!canvas->screenProbeRect().isEmpty());
        QSignalSpy probeSpy(canvas, &WaveCanvas::measuredPositionSelected);
        QSignalSpy itemMoveSpy(canvas, &GridCanvas::interactiveItemMoved);
        QSignalSpy itemSoundRequests(win().soundManager(), &SoundManager::effectRequested);
        QVERIFY(itemSoundRequests.isValid());
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(8, 8));
        QTest::mouseMove(canvas, QPoint(24, 24), 20);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(24, 24));
        QCOMPARE(itemMoveSpy.count(), 0); // dragging empty canvas is not an item move
        QCOMPARE(itemSoundRequests.count(), 0);
        const QRectF screen = canvas->screenProbeRect();
        const QPoint pressPoint(qRound(screen.center().x()), qRound(screen.top() + screen.height() * 0.18));
        const QPoint dragPoint(qRound(screen.center().x()), qRound(screen.top() + screen.height() * 0.32));
        const double beforeDrag = measuredY->value();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, pressPoint);
        QTest::mouseMove(canvas, dragPoint, 30);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, dragPoint);
        QCOMPARE(itemMoveSpy.count(), 1);
        QTRY_COMPARE(soundRequestCount(itemSoundRequests, SoundManager::SoundId::ItemMove), 1);
        QTRY_VERIFY(probeSpy.count() >= 2);
        QTRY_VERIFY(std::fabs(measuredY->value() - beforeDrag) > 0.01);
        const Snapshot* draggedSnapshot = m_app->context().log.snapshot("Wave Interference");
        QVERIFY(draggedSnapshot);
        QVERIFY(std::fabs(draggedSnapshot->series.rows[0][1] - measuredY->value()) < 1e-4);

        auto* microscopeTable = m_app->wave->findChild<QTableWidget*>("doubleSlitMicroscopeTable");
        auto* recordReading = m_app->wave->findChild<QPushButton*>("doubleSlitRecordReading");
        auto* microscopeFit = m_app->wave->findChild<QLabel*>("doubleSlitMicroscopeFit");
        auto* controlsScroll = m_app->wave->findChild<QScrollArea*>("controlsScroll");
        QVERIFY(microscopeTable && recordReading && microscopeFit && controlsScroll);
        controlsScroll->ensureWidgetVisible(recordReading);
        QApplication::processEvents();
        click(recordReading);
        QTRY_COMPARE(microscopeTable->rowCount(), 1);
        const Snapshot* firstReadingSnapshot = m_app->context().log.snapshot("Wave Interference");
        QVERIFY(firstReadingSnapshot);
        QCOMPARE(QString::fromStdString(firstReadingSnapshot->series.id), QStringLiteral("double_slit_microscope"));

        UnitField* orderField = nullptr;
        for (UnitField* field : m_app->wave->findChildren<UnitField*>())
            if (field->property("fieldId").toString() == QLatin1String("m")) orderField = field;
        QVERIFY(orderField);
        controlsScroll->ensureWidgetVisible(orderField);
        QApplication::processEvents();
        typeInto(orderField, "3");
        emit chart->pointClicked(std::fabs(measuredY->value()) + 1.0, 0.0);
        controlsScroll->ensureWidgetVisible(recordReading);
        QApplication::processEvents();
        click(recordReading);
        QTRY_COMPARE(microscopeTable->rowCount(), 2);
        QTRY_VERIFY(microscopeFit->text().contains(QStringLiteral("Fit β")));
        const Snapshot* fittedSnapshot = m_app->context().log.snapshot("Wave Interference");
        QVERIFY(fittedSnapshot && fittedSnapshot->series.rows.size() == 2);
        QCOMPARE(QString::fromStdString(fittedSnapshot->series.id), QStringLiteral("double_slit_microscope"));

        auto* clearReadings = m_app->wave->findChild<QPushButton*>("doubleSlitClearReadings");
        QVERIFY(clearReadings);
        controlsScroll->ensureWidgetVisible(clearReadings);
        QApplication::processEvents();
        click(clearReadings);
        QTRY_COMPARE(microscopeTable->rowCount(), 0);
        const Snapshot* clearedSnapshot = m_app->context().log.snapshot("Wave Interference");
        QVERIFY(clearedSnapshot);
        QCOMPARE(QString::fromStdString(clearedSnapshot->series.id), QStringLiteral("double_slit_measurement"));
    }

    void doubleSlitBenchMovesWithDAndLAndBuildsSingleParticleDetections() {
        goTo(m_app->wave);
        click(findControl(m_app->wave, "resetParameters"));
        auto* canvas = m_app->wave->findChild<WaveCanvas*>("doubleSlit2dCanvas");
        auto* separation = m_app->wave->findChild<UnitField*>(QString::fromLatin1(FieldIds::slitSeparation));
        auto* screenDistance = m_app->wave->findChild<UnitField*>(QString::fromLatin1(FieldIds::screenDistance));
        auto* wavelength = m_app->wave->findChild<UnitField*>(QString::fromLatin1(FieldIds::wavelength));
        auto* particleMode = m_app->wave->findChild<QComboBox*>("doubleSlitParticleMode");
        auto* inferenceTarget = m_app->wave->findChild<QComboBox*>("doubleSlitInferenceTarget");
        auto* particleRate = m_app->wave->findChild<QSlider*>("doubleSlitParticleRate");
        auto* particleRateValue = m_app->wave->findChild<QLabel*>("doubleSlitParticleRateValue");
        auto* clearDetections = m_app->wave->findChild<QPushButton*>("doubleSlitClearDetections");
        auto* detectionCount = m_app->wave->findChild<QLabel*>("doubleSlitDetectionCount");
        QVERIFY(canvas && separation && screenDistance && wavelength && particleMode && inferenceTarget);
        QVERIFY(particleRate && particleRateValue && clearDetections && detectionCount);
        auto* calculate = findControl(m_app->wave, "calculate");
        auto* stop = findControl(m_app->wave, "stopSimulation");
        auto* waveAnimation = canvas->findChild<QVariantAnimation*>();
        QVERIFY(calculate && stop && waveAnimation);
        QVERIFY(!canvas->simulationRunning()); // opening the page does not silently launch the experiment
        QVERIFY(waveAnimation->state() == QAbstractAnimation::Stopped);
        QVERIFY(!stop->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(canvas->apparatusScreenRect().isValid(), 1500);
        const double initialGap = canvas->displayedSlitSeparationPx();
        const double initialScreenX = canvas->apparatusScreenRect().left();

        typeInto(separation, "4.0");
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().separationMm - 4.0) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitSeparationPx() > initialGap + 12.0, 1500);
        typeInto(screenDistance, "0.10");
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().screenM - 0.10) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->apparatusScreenRect().left() < initialScreenX - 12.0, 1500);

        auto* controlsScroll = m_app->wave->findChild<QScrollArea*>("controlsScroll");
        auto* presets = m_app->wave->findChild<QToolButton*>("experimentFoldout");
        QVERIFY(controlsScroll && presets);
        controlsScroll->ensureWidgetVisible(presets);
        QApplication::processEvents();
        if (!presets->isChecked()) click(presets);
        auto* electronPreset = findButton(m_app->wave, "Electrons");
        QVERIFY(electronPreset);
        click(electronPreset);
        QVERIFY(canvas->particleMode() == WaveParticleMode::Electron);
        QVERIFY(!wavelength->isEnabled());
        QVERIFY(wavelength->slider() && wavelength->slider()->isHidden());
        QVERIFY(std::fabs(wavelength->value() - 1.2264) < 1e-4);
        QCOMPARE(inferenceTarget->currentData().toInt(), static_cast<int>(SlitInferenceTarget::Separation));
        QVERIFY(!inferenceTarget->model()->flags(inferenceTarget->model()->index(0, 0)).testFlag(Qt::ItemIsEnabled));
        inferenceTarget->setCurrentIndex(static_cast<int>(SlitInferenceTarget::Wavelength));
        QCOMPARE(inferenceTarget->currentData().toInt(), static_cast<int>(SlitInferenceTarget::Separation));
        QVERIFY(std::fabs(separation->value() - 0.01) < 1e-9);
        QVERIFY(std::fabs(screenDistance->value() - 10.0) < 1e-9);

        auto* photonPreset = findButton(m_app->wave, "Single photon");
        QVERIFY(photonPreset);
        click(photonPreset);
        QVERIFY(canvas->particleMode() == WaveParticleMode::SinglePhoton);
        QVERIFY(wavelength->isEnabled());
        QVERIFY(wavelength->slider() && !wavelength->slider()->isHidden());
        QVERIFY(std::fabs(wavelength->value() - 532.0) < 1e-9);
        QVERIFY(std::fabs(separation->value() - 0.20) < 1e-9);
        QVERIFY(std::fabs(screenDistance->value() - 1.0) < 1e-9);
        QCOMPARE(particleRate->value(), 10);
        QCOMPARE(canvas->particleRate(), 10);
        particleRate->setValue(50);
        QCOMPARE(canvas->particleRate(), 50);
        QCOMPARE(particleRateValue->text(), QStringLiteral("50/s"));
        QSignalSpy collisionSpy(&m_app->context(), &PhysicsEventSource::collisionOccurred);
        QSignalSpy collisionEffectSpy(win().soundManager(), &SoundManager::effectRequested);
        QVERIFY(collisionSpy.isValid() && collisionEffectSpy.isValid());
        click(calculate);
        QVERIFY(canvas->simulationRunning());
        QVERIFY(waveAnimation->state() == QAbstractAnimation::Running);
        QVERIFY(stop->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(canvas->detectionCount() > 0, 3000);
        const int firstDetectionCount = canvas->detectionCount();
        QCOMPARE(collisionSpy.count(), firstDetectionCount);
        QCOMPARE(soundRequestCount(collisionEffectSpy, SoundManager::SoundId::Collision), firstDetectionCount);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->detectionCount() > firstDetectionCount, 1600);
        QCOMPARE(collisionSpy.count(), canvas->detectionCount());
        QCOMPARE(soundRequestCount(collisionEffectSpy, SoundManager::SoundId::Collision), canvas->detectionCount());
        click(stop);
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(waveAnimation->state() == QAbstractAnimation::Stopped);
        QVERIFY(!stop->isEnabled());
        const int stoppedDetectionCount = canvas->detectionCount();
        const int stoppedCollisionCount = collisionSpy.count();
        QTest::qWait(220);
        QCOMPARE(canvas->detectionCount(), stoppedDetectionCount);
        QCOMPARE(collisionSpy.count(), stoppedCollisionCount);
        click(calculate);
        QVERIFY(canvas->simulationRunning());
        QVERIFY(waveAnimation->state() == QAbstractAnimation::Running);
        controlsScroll->ensureWidgetVisible(clearDetections);
        QApplication::processEvents();
        const int collisionsBeforeClear = collisionSpy.count();
        const int collisionRequestsBeforeClear = soundRequestCount(collisionEffectSpy, SoundManager::SoundId::Collision);
        click(clearDetections);
        QCOMPARE(canvas->detectionCount(), 0);
        QCOMPARE(detectionCount->text(), QStringLiteral("Detected: 0"));
        QCOMPARE(collisionSpy.count(), collisionsBeforeClear); // clearing recorded hits is not another collision
        QCOMPARE(soundRequestCount(collisionEffectSpy, SoundManager::SoundId::Collision), collisionRequestsBeforeClear);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->detectionCount() > 0, 1800);
        QCOMPARE(collisionSpy.count() - collisionsBeforeClear, canvas->detectionCount());
        QCOMPARE(soundRequestCount(collisionEffectSpy, SoundManager::SoundId::Collision) - collisionRequestsBeforeClear,
                 canvas->detectionCount());
    }

    void singleSlitBenchTracksControlsAndAllDrags() {
        goTo(m_app->singleSlit);
        click(findControl(m_app->singleSlit, "resetParameters"));
        auto* canvas = m_app->singleSlit->findChild<SingleSlitCanvas*>();
        auto* width = m_app->singleSlit->findChild<UnitField*>(QString::fromLatin1(FieldIds::slitWidth));
        auto* wavelength = m_app->singleSlit->findChild<UnitField*>(QString::fromLatin1(FieldIds::wavelength));
        auto* screenDistance = m_app->singleSlit->findChild<UnitField*>(QString::fromLatin1(FieldIds::screenDistance));
        auto* separation = m_app->singleSlit->findChild<UnitField*>(QString::fromLatin1(FieldIds::slitSeparation));
        auto* animateLight = m_app->singleSlit->findChild<QCheckBox*>(QStringLiteral("singleSlitAnimateLight"));
        QVERIFY(canvas && width && wavelength && screenDistance && separation && animateLight);
        auto* animation = canvas->findChild<QVariantAnimation*>();
        QVERIFY(animation);
        QCOMPARE(animation->duration(), 1320);
        QVERIFY(animation->state() == QAbstractAnimation::Stopped);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->screenRect().isValid(), 1500);
        QVERIFY(animateLight->isChecked());
        QVERIFY(canvas->animationEnabled());
        QVERIFY(!canvas->simulationRunning());
        auto* calculate = findControl(m_app->singleSlit, "calculate");
        auto* stop = findControl(m_app->singleSlit, "stopSimulation");
        QVERIFY(calculate && stop && !stop->isEnabled());
        click(calculate);
        QVERIFY(canvas->simulationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Running);
        QVERIFY(stop->isEnabled());
        const auto renderBench = [canvas] {
            QImage image(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            canvas->render(&image);
            return image;
        };
        const QImage firstAnimationFrame = renderBench();
        const double firstPhase = canvas->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->animationPhase() - firstPhase) > 0.15, 1500);
        const QImage secondAnimationFrame = renderBench();
        int animatedPixels = 0;
        for (int y = 0; y < firstAnimationFrame.height(); ++y)
            for (int x = 0; x < firstAnimationFrame.width(); ++x)
                if (firstAnimationFrame.pixelColor(x, y) != secondAnimationFrame.pixelColor(x, y)) ++animatedPixels;
        QVERIFY(animatedPixels > 10);

        animateLight->click();
        QVERIFY(!animateLight->isChecked());
        QVERIFY(!canvas->animationEnabled());
        const double pausedPhase = canvas->animationPhase();
        QTest::qWait(110);
        QCOMPARE(canvas->animationPhase(), pausedPhase);
        animateLight->click();
        QVERIFY(animateLight->isChecked());
        QVERIFY(canvas->animationEnabled());
        const double resumedPhase = canvas->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->animationPhase() - resumedPhase) > 0.03, 600);
        click(stop);
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Stopped);
        const double stoppedPhase = canvas->animationPhase();
        QTest::qWait(110);
        QCOMPARE(canvas->animationPhase(), stoppedPhase);
        const double initialScreenX = canvas->screenRect().left();
        const double initialLobeSpan = canvas->displayedFirstMinimumSpanPx();

        typeInto(screenDistance, "2.0");
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().screenM - 2.0) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->screenRect().left() > initialScreenX + 10.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedFirstMinimumSpanPx() > initialLobeSpan * 1.9, 1500);

        // Both ends of L's slider move the screen across the bench, not just the diffraction marks.
        QVERIFY(screenDistance->hasSlider());
        QSlider* screenSlider = screenDistance->slider();
        QVERIFY(screenSlider);
        const double screenAtTwoMetres = canvas->screenRect().left();
        screenSlider->setValue(screenSlider->maximum());
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().screenM - 10.0) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->screenRect().left() > screenAtTwoMetres + 20.0, 1500);
        screenSlider->setValue(screenSlider->minimum());
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().screenM - 0.05) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->screenRect().left() < screenAtTwoMetres - 20.0, 1500);
        screenSlider->setValue(qRound(2.0 / 0.01));
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().screenM - 2.0) < 1e-6, 1500);

        click(modeTab(m_app->singleSlit, "Geometry"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit) == QStringLiteral("10.0001 mm"), 1500);

        // The screen itself is a drag handle; moving it updates L, the displayed pattern and the result.
        const double lBeforeDrag = screenDistance->value();
        const QRectF screenBeforeDrag = canvas->screenRect();
        const QPoint screenStart(qRound(screenBeforeDrag.center().x()), qRound(screenBeforeDrag.center().y()));
        const QPoint screenEnd = screenStart + QPoint(20, 0);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, screenStart);
        QTest::mouseMove(canvas, screenEnd, 20);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, screenEnd);
        QTRY_VERIFY_WITH_TIMEOUT(screenDistance->value() > lBeforeDrag + 0.05, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().screenM - screenDistance->value()) < 1e-4, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit) != QStringLiteral("10.0001 mm"), 1500);

        click(modeTab(m_app->singleSlit, "Envelope"));
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitSeparationPx() > 0.0, 1500);
        const double initialGap = canvas->displayedSlitSeparationPx();
        typeInto(separation, "2.0");
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().separationMm - 2.0) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit, 1) == QStringLiteral("39 bright"), 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitSeparationPx() > initialGap + 8.0, 1500);
        QVERIFY(!canvas->secondApertureRect().isEmpty());
        QVERIFY(std::fabs((canvas->secondApertureRect().center().y() - canvas->apertureRect().center().y()) -
                          canvas->displayedSlitSeparationPx()) < 1.0);
        typeInto(separation, "0.2");
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().separationMm - 0.2) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitSeparationPx() < 40.0, 1500);

        // Drag the d dimension handle: both openings move symmetrically and the UnitField follows.
        const double dBeforeDrag = separation->value();
        const double gapBeforeDrag = canvas->displayedSlitSeparationPx();
        const QPoint dStart(qRound(canvas->apertureRect().center().x() - 12.0),
                            qRound(canvas->screenRect().center().y()));
        const QPoint dEnd = dStart + QPoint(0, -10);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, dStart);
        QTest::mouseMove(canvas, dEnd, 20);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, dEnd);
        QTRY_VERIFY_WITH_TIMEOUT(separation->value() > dBeforeDrag, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitSeparationPx() > gapBeforeDrag + 8.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().separationMm - separation->value()) < 1e-4, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit, 1) != QStringLiteral("39 bright"), 1500);

        // A slit face is also a d handle: moving that one slit outward shifts the pair symmetrically.
        const double dBeforeFaceDrag = separation->value();
        const double gapBeforeFaceDrag = canvas->displayedSlitSeparationPx();
        const QPoint dFaceStart(qRound(canvas->apertureRect().center().x()),
                                qRound(canvas->apertureRect().center().y()));
        const QPoint dFaceEnd = dFaceStart + QPoint(0, -2);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, dFaceStart);
        QTest::mouseMove(canvas, dFaceEnd, 20);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, dFaceEnd);
        QTRY_VERIFY_WITH_TIMEOUT(separation->value() > dBeforeFaceDrag, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitSeparationPx() > gapBeforeFaceDrag + 1.0, 1500);

        // Dragging the opening changes a as well as the visible aperture height.
        const double aBeforeDrag = width->value();
        const double apertureBeforeDrag = canvas->displayedSlitWidthPx();
        const QPoint aStart(qRound(canvas->apertureRect().center().x() + 12.0),
                            qRound(canvas->apertureRect().center().y() + apertureBeforeDrag * 0.25));
        const QPoint aEnd = aStart + QPoint(0, 8);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, aStart);
        QTest::mouseMove(canvas, aEnd, 20);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, aEnd);
        QTRY_VERIFY_WITH_TIMEOUT(width->value() > aBeforeDrag, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitWidthPx() > apertureBeforeDrag + 3.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().widthMm - width->value()) < 1e-4, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit) == QStringLiteral("0.0573°"), 1500);

        // The a control follows the same path in the other direction: the opening narrows from its dragged width and the lobe widens.
        const double apertureBeforeWidthControl = canvas->displayedSlitWidthPx();
        const double lobeBeforeWidthControl = canvas->displayedFirstMinimumSpanPx();
        typeInto(width, "0.2");
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().widthMm - 0.2) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitWidthPx() < apertureBeforeWidthControl, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedFirstMinimumSpanPx() > lobeBeforeWidthControl, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit) == QStringLiteral("0.1432°"), 1500);

        const double lobeBeforeWavelengthChange = canvas->displayedFirstMinimumSpanPx();
        typeInto(wavelength, "700");
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().lambdaNm - 700.0) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedFirstMinimumSpanPx() > lobeBeforeWavelengthChange * 1.3, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit) == QStringLiteral("0.2005°"), 1500);

        // At the right end of the a slider, d can be smaller than a on the Envelope tab. Keep
        // the slit geometry draggable in that paused state so a or d can be adjusted back in range.
        QVERIFY(width->hasSlider());
        QSlider* widthSlider = width->slider();
        QVERIFY(widthSlider);
        widthSlider->setValue(widthSlider->maximum());
        typeInto(separation, "0.2");
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().widthMm - 0.5) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().separationMm - 0.2) < 1e-6, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitWidthPx() > 35.0, 1500);
        QVERIFY(!canvas->apertureRect().isEmpty());
        QVERIFY(!canvas->secondApertureRect().isEmpty());

        const double highWidthMm = width->value();
        const double highOpeningPx = canvas->displayedSlitWidthPx();
        const auto dragWidthEdge = [canvas](int dy) {
            const QRectF opening = canvas->apertureRect();
            const QPoint start(qRound(opening.center().x() + 12.0), qRound(opening.top() + 1.0));
            const QPoint end = start + QPoint(0, dy);
            QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
            QTest::mouseMove(canvas, end, 20);
            QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, end);
        };
        dragWidthEdge(+4); // Pull the upper edge inward: a must move down from its maximum.
        QTRY_VERIFY_WITH_TIMEOUT(width->value() < highWidthMm - 0.05, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitWidthPx() < highOpeningPx - 3.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().widthMm - width->value()) < 1e-4, 1500);

        const double narrowedWidthMm = width->value();
        const double narrowedOpeningPx = canvas->displayedSlitWidthPx();
        dragWidthEdge(-4); // Expand it again to the high-a/invalid-d boundary; the handle stays live.
        QTRY_VERIFY_WITH_TIMEOUT(width->value() > narrowedWidthMm + 0.05, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->displayedSlitWidthPx() > narrowedOpeningPx + 3.0, 1500);
    }

    void singleSlitWhiteLightDispersesAndSelectorDrivesWavelength() {
        goTo(m_app->singleSlit);
        click(findControl(m_app->singleSlit, "resetParameters"));
        auto* canvas = m_app->singleSlit->findChild<SingleSlitCanvas*>();
        auto* wavelength = m_app->singleSlit->findChild<UnitField*>(QString::fromLatin1(FieldIds::wavelength));
        auto* source = m_app->singleSlit->findChild<QComboBox*>(QStringLiteral("lightSourceSelector"));
        QVERIFY(canvas && wavelength && source);
        // 500 nm has no named preset, so the selector rests on Custom λ (-1)
        // while the wavelength field itself drives the monochromatic beam.
        QCOMPARE(source->currentData().toDouble(), -1.0);
        QCOMPARE(wavelength->value(), 500.0);
        QVERIFY(!canvas->isWhiteLight());
        QTRY_VERIFY_WITH_TIMEOUT(canvas->screenRect().isValid(), 1500);

        const auto sampleScreen = [canvas](double u, double v) {
            QImage shot(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            shot.fill(Qt::transparent);
            canvas->render(&shot);
            const QRectF rect = canvas->screenRect();
            const int x = std::clamp(qRound(rect.left() + u * rect.width()), 0, shot.width() - 1);
            const int y = std::clamp(qRound(rect.top() + v * rect.height()), 0, shot.height() - 1);
            return shot.pixelColor(x, y);
        };

        // Monochromatic 500 nm: the centre is green-dominant and the shoulder at
        // y = +4 mm (v = 0.42 on the fixed ±25 mm screen) carries almost no red.
        const QColor monoCentre = sampleScreen(0.5, 0.5);
        QVERIFY(monoCentre.green() > monoCentre.red() + 40);
        const QColor monoShoulder = sampleScreen(0.5, 0.42);
        QVERIFY(!(monoShoulder.red() > monoShoulder.blue() + 25));

        // White light: the bands add incoherently, the centre goes near-white and
        // the shoulder turns red-dominant as the long-wave bands spread wider.
        chooseItem(source, source->findData(0.0));
        QApplication::processEvents();
        QVERIFY(canvas->isWhiteLight());
        const QColor whiteCentre = sampleScreen(0.5, 0.5);
        QVERIFY(whiteCentre.red() > 110 && whiteCentre.green() > 110 && whiteCentre.blue() > 110);
        const QColor whiteShoulder = sampleScreen(0.5, 0.42);
        QVERIFY2(whiteShoulder.red() > whiteShoulder.blue() + 25,
                 qPrintable(QStringLiteral("white-light shoulder is not red dominant: %1")
                                .arg(whiteShoulder.name())));

        // A named source drives λ; a hand-typed non-preset value selects Custom λ.
        chooseItem(source, source->findData(650.0));
        QApplication::processEvents();
        QVERIFY(!canvas->isWhiteLight());
        QVERIFY(qAbs(wavelength->value() - 650.0) < 1e-9);
        // 610 nm is not a preset (600 nm is Orange), so typing it selects Custom λ
        // once the field's 350 ms live-edit debounce emits `edited`.
        typeInto(wavelength, "610");
        QTRY_VERIFY_WITH_TIMEOUT(source->currentData().toDouble() == -1.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(wavelength->value() - 610.0) < 1e-9, 1500);
    }

    void newtonRingsLayoutKeepsControlsAndDiagramReadable() {
        goTo(m_app->newton);
        auto* canvas = m_app->newton->findChild<NewtonCanvas*>();
        QVERIFY(canvas);
        QVERIFY(canvas->backgroundGrid());
        QVERIFY(canvas->antialiased());
        QVERIFY(canvas->minimumWidth() >= 220);
        QVERIFY(canvas->minimumHeight() >= 260);
        QTRY_VERIFY(canvas->height() >= canvas->minimumHeight());
        QToolButton* help = nullptr;
        for (QToolButton* button : m_app->newton->findChildren<QToolButton*>())
            if (button->toolTip().contains(QStringLiteral("How to use — Newton's Rings"))) help = button;
        QVERIFY(help);
        const int helpBottom = help->mapTo(m_app->newton, QPoint(0, help->height())).y();
        const int canvasTop = canvas->mapTo(m_app->newton, QPoint(0, 0)).y();
        QVERIFY(helpBottom < canvasTop);
    }

    void newtonRingsShineAnimatesOnlyWhileVisible() {
        goTo(m_app->newton);
        auto* pattern = m_app->newton->findChild<NewtonRingsPanelWidget*>(QStringLiteral("newtonRingsPanel"));
        QVERIFY2(pattern, "Newton ring-pattern display was not created");
        QTRY_VERIFY_WITH_TIMEOUT(pattern->glintAnimationRunning(), 1500);
        const auto renderPattern = [pattern] {
            QImage image(pattern->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            pattern->render(&image);
            return image;
        };
        const QImage firstFrame = renderPattern();
        const double firstPhase = pattern->glintPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(pattern->glintPhase() - firstPhase) > 0.08, 1000);
        const QImage nextFrame = renderPattern();
        int changedPixels = 0;
        for (int y = 0; y < firstFrame.height(); ++y)
            for (int x = 0; x < firstFrame.width(); ++x)
                if (firstFrame.pixelColor(x, y) != nextFrame.pixelColor(x, y)) ++changedPixels;
        QVERIFY(changedPixels > 10);

        goTo(m_app->michelson);
        QTRY_VERIFY_WITH_TIMEOUT(!pattern->glintAnimationRunning(), 1000);
        const double pausedPhase = pattern->glintPhase();
        QTest::qWait(120);
        QCOMPARE(pattern->glintPhase(), pausedPhase);

        pattern->setGlintAnimationEnabled(false);
        goTo(m_app->newton);
        QVERIFY(!pattern->glintAnimationRunning());
        const double disabledPhase = pattern->glintPhase();
        QTest::qWait(120);
        QCOMPARE(pattern->glintPhase(), disabledPhase);
        pattern->setGlintAnimationEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(pattern->glintAnimationRunning(), 1000);
        goTo(m_app->michelson);
    }

    void michelsonFringeGlintAnimatesOnlyWhileVisible() {
        goTo(m_app->michelson);
        auto* pattern = m_app->michelson->findChild<MichelsonFringePatternWidget*>(QStringLiteral("michelsonFringePattern"));
        QVERIFY2(pattern, "Michelson fringe-pattern display was not created");
        QTRY_VERIFY_WITH_TIMEOUT(pattern->glintAnimationRunning(), 1500);
        const double firstPhase = pattern->glintPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(pattern->glintPhase() - firstPhase) > 0.08, 1000);
        goTo(m_app->newton);
        QTRY_VERIFY_WITH_TIMEOUT(!pattern->glintAnimationRunning(), 1000);
        const double pausedPhase = pattern->glintPhase();
        QTest::qWait(120);
        QCOMPARE(pattern->glintPhase(), pausedPhase);
        goTo(m_app->michelson);
        pattern->setGlintAnimationEnabled(false);
        QVERIFY(!pattern->glintAnimationRunning());
        pattern->setGlintAnimationEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(pattern->glintAnimationRunning(), 1500);
    }
    void newtonRingPatternReplacesTheVisibleRadiusSquaredPlot() {
        goTo(m_app->newton);
        click(findControl(m_app->newton, "resetParameters"));
        auto* pattern = m_app->newton->findChild<NewtonRingsPanelWidget*>(QStringLiteral("newtonRingsPanel"));
        QVERIFY2(pattern, "Newton ring-pattern display was not created");
        QTRY_VERIFY_WITH_TIMEOUT(pattern->isVisibleTo(&win()) && pattern->width() > 260 && pattern->height() > 180, 1500);
        QVERIFY(allLabelTexts(m_app->newton).contains(QStringLiteral("Ring pattern")));

        // The lens diagram no longer carries the ring field; it lives only in the lower panel.
        auto* canvas = m_app->newton->findChild<NewtonCanvas*>();
        QVERIFY(canvas);
        QVERIFY(!canvas->findChild<NewtonRingsPanelWidget*>());

        // The radius-squared curve stays computed for export/reporting/Graphing Tools, but its
        // visible plot gives way to the large ring field, as on Michelson.
        auto* chart = m_app->newton->findChild<LineChart*>();
        QVERIFY(chart);
        QVERIFY(!chart->isVisibleTo(&win()));
        QVERIFY(!chart->series().isEmpty());

        const QRectF field = pattern->ringFieldRect();
        QVERIFY2(field.width() > 120.0 && field.height() > 120.0,
                 qPrintable(QStringLiteral("ring field is too small: %1 x %2 px").arg(field.width()).arg(field.height())));
        QVERIFY(pattern->rect().contains(field.toAlignedRect()));
        struct RingRowSample { int contrast = 0; int strongestRed = 0; int strongestGreen = 0; };
        const auto sampleRingRow = [pattern, field] {
            QImage shot(pattern->size(), QImage::Format_ARGB32_Premultiplied);
            shot.fill(Qt::transparent);
            pattern->render(&shot);
            int darkest = 255, brightest = 0, strongestRed = 0, strongestGreen = 0;
            const int sampleY = std::clamp(qRound(field.center().y()), 0, shot.height() - 1);
            for (int x = qRound(field.left()) + 4; x < qRound(field.right()) - 4; ++x) {
                const QColor pixel = shot.pixelColor(x, sampleY);
                darkest = std::min(darkest, qGray(pixel.rgb()));
                brightest = std::max(brightest, qGray(pixel.rgb()));
                strongestRed = std::max(strongestRed, pixel.red());
                strongestGreen = std::max(strongestGreen, pixel.green());
            }
            return RingRowSample{brightest - darkest, strongestRed, strongestGreen};
        };
        const RingRowSample initial = sampleRingRow();
        QVERIFY2(initial.contrast > 25, "ring field did not render distinct bright and dark rings");
        QVERIFY2(initial.strongestRed > initial.strongestGreen + 15, "600 nm ring field is not orange-red dominant");

        UnitField* wavelength = m_app->newton->findChild<UnitField*>(QStringLiteral("lambda"));
        QVERIFY(wavelength);
        typeInto(wavelength, "550");
        QTRY_VERIFY_WITH_TIMEOUT(([&] {
            const RingRowSample updated = sampleRingRow();
            return updated.strongestGreen > updated.strongestRed + 15;
        })(), 1500);
    }
    void newtonCentralGapLiftsLensAndRecomputesSelectedRing() {
        goTo(m_app->newton);
        auto* canvas = m_app->newton->findChild<NewtonCanvas*>();
        auto* gap = m_app->newton->findChild<UnitField*>(QString::fromLatin1(FieldIds::newtonCentralGap));
        QVERIFY(canvas && gap);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->newton) == QStringLiteral("1.5492 mm"), 1500);
        QVERIFY(gap->hasSlider());
        const QPointF contactApex = canvas->lensApexPosition();
        QCOMPARE(canvas->input().centralGapNm, 0.0);
        const auto renderCanvas = [canvas] {
            QImage image(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            canvas->render(&image);
            return image;
        };
        const QImage contactRender = renderCanvas();

        gap->slider()->setValue(600);
        QTRY_VERIFY_WITH_TIMEOUT(gap->value() == 600.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->input().centralGapNm == 600.0, 1500);
        // The painted lens uses this same apex position: a 600 nm central gap shifts it 6 px up
        // in the schematic while the plate stays fixed.
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->lensApexPosition().y() - (contactApex.y() - 6.0)) < 0.1, 1500);
        const QImage liftedRender = renderCanvas();
        int changedLensPixels = 0;
        const QRect apexRegion(qRound(contactApex.x()) - 12, qRound(contactApex.y()) - 10, 25, 22);
        for (int y = apexRegion.top(); y <= apexRegion.bottom(); ++y)
            for (int x = apexRegion.left(); x <= apexRegion.right(); ++x)
                if (contactRender.pixelColor(x, y) != liftedRender.pixelColor(x, y)) ++changedLensPixels;
        QVERIFY(changedLensPixels > 0);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->newton) == QStringLiteral("1.0954 mm"), 1500);
    }

    // The flat glass plate under the lens is a filled slab on the canvas: sampling its
    // interior must find the plate fill (theme blue at 85 alpha over the canvas), at
    // contact and with the lens lifted, never bare canvas. The grid is off so gridlines
    // cannot stand in for the fill.
    void newtonGlassPlateIsDrawnBeneathTheLens() {
        NewtonCanvas canvas;
        canvas.setBackgroundGrid(false);
        canvas.resize(560, 420);
        canvas.show();
        QApplication::processEvents();

        const Theme& theme = ThemeManager::instance().theme();
        const int plateY = qRound(canvas.height() * 0.40) + 7;
        const auto blendOverCanvas = [&theme](const QColor& fill) {
            const int alpha = fill.alpha();
            const auto mix = [alpha](int over, int under) { return (over * alpha + under * (255 - alpha)) / 255; };
            return QColor(mix(fill.red(), theme.canvas.red()),
                          mix(fill.green(), theme.canvas.green()),
                          mix(fill.blue(), theme.canvas.blue()));
        };
        QColor plateFill = theme.blue;
        plateFill.setAlpha(85);
        const QColor expected = blendOverCanvas(plateFill);
        const auto nearExpected = [&expected](const QColor& pixel) {
            return std::abs(pixel.red() - expected.red()) <= 3
                && std::abs(pixel.green() - expected.green()) <= 3
                && std::abs(pixel.blue() - expected.blue()) <= 3;
        };
        const auto plateFillFraction = [&canvas, &nearExpected, plateY] {
            QImage image(canvas.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            canvas.render(&image);
            int filled = 0, sampled = 0;
            for (int x = 180; x <= 330; x += 3) {
                ++sampled;
                if (nearExpected(image.pixelColor(x, plateY))) ++filled;
            }
            return qMakePair(filled, sampled);
        };

        const auto atContact = plateFillFraction();
        QVERIFY2(atContact.first * 2 > atContact.second,
                 qPrintable(QStringLiteral("glass plate interior is bare canvas at contact (%1 of %2 samples filled)")
                                .arg(atContact.first).arg(atContact.second)));

        NewtonInput lifted = canvas.input();
        lifted.centralGapNm = 600.0;
        canvas.setInput(lifted);
        QApplication::processEvents();
        const auto liftedPlate = plateFillFraction();
        QVERIFY2(liftedPlate.first * 2 > liftedPlate.second,
                 qPrintable(QStringLiteral("glass plate interior vanished when the lens lifted (%1 of %2 samples filled)")
                                .arg(liftedPlate.first).arg(liftedPlate.second)));
    }

    // The film index is a free numeric field: water (n = 1.333) shrinks the m = 4 ring
    // from its air-film 1.5492 mm to sqrt(R·m·λ/n) = 1.3418 mm, and n = 0 pauses the
    // calculation on the retained result instead of dividing by zero.
    void newtonFilmIndexFieldChangesRingRadius() {
        goTo(m_app->newton);
        click(findControl(m_app->newton, QStringLiteral("resetParameters")));
        auto* index = m_app->newton->findChild<UnitField*>(QString::fromLatin1(FieldIds::refractiveIndex));
        auto* canvas = m_app->newton->findChild<NewtonCanvas*>();
        QVERIFY(index && canvas);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->newton), QStringLiteral("1.5492 mm"), 1500);

        typeInto(index, QStringLiteral("1.333"));
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().n - 1.333) < 1e-9, 1500);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->newton), QStringLiteral("1.3418 mm"), 1500);

        typeInto(index, QStringLiteral("0"));
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().n) < 1e-12, 1500);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->newton), QStringLiteral("E_INPUT_RANGE"), 1500); // paused card leads
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->newton, 1), QStringLiteral("1.3418 mm"), 1500);  // retained last-valid card
    }

    void newtonCurvatureRadiusChangesGlassShapeAndRingRadius() {
        goTo(m_app->newton);
        click(findControl(m_app->newton, QStringLiteral("resetParameters")));
        auto* canvas = m_app->newton->findChild<NewtonCanvas*>();
        auto* radius = m_app->newton->findChild<UnitField*>(QString::fromLatin1(FieldIds::radiusOfCurvature));
        QVERIFY(canvas && radius);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().radiusM - 1.0) < 1e-9, 1500);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->newton), QStringLiteral("1.5492 mm"), 1500);
        const double initialSagitta = canvas->lensSagittaPx();
        QVERIFY(initialSagitta > 0.0);

        typeInto(radius, QStringLiteral("2"));
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().radiusM - 2.0) < 1e-9, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->lensSagittaPx() - initialSagitta * 0.5) < 0.1, 1500);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->newton), QStringLiteral("2.1909 mm"), 1500);

        // Invalid orders pause the calculation, but the canvas still paints the last input state.
        // Keep its display-side rounding safe even for values much larger than the model limit.
        const NewtonInput validInput = canvas->input();
        NewtonInput extremeOrder = validInput;
        extremeOrder.order = std::numeric_limits<double>::max();
        canvas->setInput(extremeOrder);
        QImage safeRender(canvas->size(), QImage::Format_ARGB32_Premultiplied);
        safeRender.fill(Qt::transparent);
        canvas->render(&safeRender);
        QVERIFY(!safeRender.isNull());
        canvas->setInput(validInput);
    }

    void newtonLensApexDragUpdatesCentralGapField() {
        goTo(m_app->newton);
        click(findControl(m_app->newton, QStringLiteral("resetParameters")));
        auto* canvas = m_app->newton->findChild<NewtonCanvas*>();
        auto* gap = m_app->newton->findChild<UnitField*>(QString::fromLatin1(FieldIds::newtonCentralGap));
        QVERIFY(canvas && gap);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible() && canvas->width() > 0 && canvas->height() > 0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().centralGapNm) < 1e-9, 1500);
        const QPoint start = canvas->lensApexPosition().toPoint();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(canvas, start + QPoint(0, -6), 30);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, start + QPoint(0, -6));
        QTRY_VERIFY_WITH_TIMEOUT(gap->value() >= 500.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().centralGapNm - gap->value()) < 1e-9, 1500);
        QVERIFY(canvas->lensApexPosition().y() < start.y());
    }

    void thinFilmLowerInterfaceDragUpdatesThicknessField() {
        goTo(m_app->thinFilm);
        click(findControl(m_app->thinFilm, QStringLiteral("resetParameters")));
        auto* canvas = m_app->thinFilm->findChild<ThinFilmCanvas*>();
        auto* thickness = m_app->thinFilm->findChild<UnitField*>(QString::fromLatin1(FieldIds::thickness));
        QVERIFY(canvas && thickness);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible() && canvas->width() > 0 && canvas->height() > 0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().thicknessNm - thickness->value()) < 1e-9, 1500);
        const QImage renderBeforeDrag = canvas->grab().toImage();
        const double before = thickness->value();
        const QPoint start = canvas->thicknessHandlePosition().toPoint();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(canvas, start + QPoint(0, 14), 30);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, start + QPoint(0, 14));
        QTRY_VERIFY_WITH_TIMEOUT(thickness->value() > before + 20.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().thicknessNm - thickness->value()) < 0.1, 1500);
        QVERIFY(canvas->thicknessHandlePosition().y() > start.y() + 3.0);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() != renderBeforeDrag, 1500);

        const QPointF beforeNumericEdit = canvas->thicknessHandlePosition();
        const double typedThickness = thickness->value() + 100.0;
        typeInto(thickness, QString::number(typedThickness, 'f', 2));
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().thicknessNm - typedThickness) < 0.1, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->thicknessHandlePosition().y() > beforeNumericEdit.y() + 1.0, 1500);
    }

    void refractionRayPulsesStartOnCalculateStopAndTrackLiveInputs() {
        goTo(m_app->refraction);
        click(findControl(m_app->refraction, QStringLiteral("resetParameters")));
        auto* canvas = m_app->refraction->findChild<RefractionCanvas*>();
        auto* tirCanvas = m_app->refraction->findChild<TirCanvas*>();
        auto* angle = m_app->refraction->findChild<UnitField*>(QString::fromLatin1(FieldIds::incidentAngle));
        auto* calculate = findControl(m_app->refraction, QStringLiteral("calculate"));
        auto* stop = findControl(m_app->refraction, QStringLiteral("stopSimulation"));
        QVERIFY(canvas && tirCanvas && angle && calculate && stop);
        auto* animation = canvas->findChild<QVariantAnimation*>();
        auto* tirAnimation = tirCanvas->findChild<QVariantAnimation*>();
        QVERIFY(animation && tirAnimation);
        QCOMPARE(animation->duration(), 1200);
        QCOMPARE(tirAnimation->duration(), 1200);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible() && canvas->width() > 0 && canvas->height() > 0, 1500);
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(!tirCanvas->simulationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Stopped);
        QVERIFY(tirAnimation->state() == QAbstractAnimation::Stopped);
        QVERIFY(stop->isVisibleTo(m_app->refraction));
        QVERIFY(!stop->isEnabled()); // entering the page never launches ray motion

        const auto renderCanvas = [canvas] {
            QImage image(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            canvas->render(&image);
            return image;
        };
        const QImage idleFrame = renderCanvas();
        QSignalSpy snapshotSpy(&m_app->context(), &AppContext::snapshotChanged);
        QVERIFY(snapshotSpy.isValid());
        click(calculate);
        QVERIFY(canvas->simulationRunning());
        QVERIFY(tirCanvas->simulationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Running);
        QVERIFY(tirAnimation->state() == QAbstractAnimation::Running);
        QVERIFY(stop->isEnabled());
        const QString resultBeforeMotion = bigValue(m_app->refraction);
        QVERIFY(!resultBeforeMotion.isEmpty());
        const int snapshotsAfterCalculation = snapshotSpy.count();
        const std::size_t runsAfterCalculation = m_app->context().log.runs().size();
        const double firstPhase = canvas->animationPhase();
        const double firstTirPhase = tirCanvas->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->animationPhase() - firstPhase) > 0.08 &&
                                 std::fabs(tirCanvas->animationPhase() - firstTirPhase) > 0.08, 1000);
        QVERIFY(renderCanvas() != idleFrame);
        QCOMPARE(bigValue(m_app->refraction), resultBeforeMotion); // pulse phase does not alter Snell's-law results
        QCOMPARE(snapshotSpy.count(), snapshotsAfterCalculation);
        QCOMPARE(m_app->context().log.runs().size(), runsAfterCalculation);

        typeInto(angle, QStringLiteral("35"));
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().theta1 - 35.0) < 1e-9 &&
                                 std::fabs(tirCanvas->input().theta1 - 35.0) < 1e-9, 1500);
        const QString resultAfterEdit = bigValue(m_app->refraction);
        QVERIFY(!resultAfterEdit.isEmpty());
        const int snapshotsAfterInputEdit = snapshotSpy.count();
        const std::size_t runsAfterInputEdit = m_app->context().log.runs().size();
        const double phaseAfterEdit = canvas->animationPhase();
        QTest::qWait(140);
        QVERIFY(canvas->simulationRunning());
        QVERIFY(std::fabs(canvas->animationPhase() - phaseAfterEdit) > 0.02);
        QVERIFY(renderCanvas() != idleFrame); // current pulses are drawn on paths from the live input
        QCOMPARE(bigValue(m_app->refraction), resultAfterEdit);
        QCOMPARE(snapshotSpy.count(), snapshotsAfterInputEdit);
        QCOMPARE(m_app->context().log.runs().size(), runsAfterInputEdit);

        click(stop);
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(!tirCanvas->simulationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Stopped);
        QVERIFY(tirAnimation->state() == QAbstractAnimation::Stopped);
        QVERIFY(!stop->isEnabled());
        const double stoppedPhase = canvas->animationPhase();
        const double stoppedTirPhase = tirCanvas->animationPhase();
        const QImage frozenFrame = renderCanvas();
        QVERIFY(frozenFrame != idleFrame); // Stop holds the current light pulse on the ray.
        QTest::qWait(140);
        QCOMPARE(canvas->animationPhase(), stoppedPhase);
        QCOMPARE(tirCanvas->animationPhase(), stoppedTirPhase);
        QVERIFY(renderCanvas() == frozenFrame);

        click(calculate);
        QVERIFY(canvas->simulationRunning());
        QVERIFY(tirCanvas->simulationRunning());
        QVERIFY(stop->isEnabled());
        click(stop);
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(!tirCanvas->simulationRunning());
        click(findControl(m_app->refraction, QStringLiteral("resetParameters")));
    }

    void lensAndMirrorRayPulsesStartOnCalculateStopAndTrackInputs() {
        goTo(m_app->lenses);
        click(findControl(m_app->lenses, QStringLiteral("resetParameters")));
        auto* lens = m_app->lenses->findChild<LensCanvas*>();
        auto* objectDistance = m_app->lenses->findChild<UnitField*>(QString::fromLatin1(FieldIds::objectDistance));
        auto* calculate = findControl(m_app->lenses, QStringLiteral("calculate"));
        auto* stop = findControl(m_app->lenses, QStringLiteral("stopSimulation"));
        QVERIFY(lens && objectDistance && calculate && stop);
        auto* lensAnimation = lens->findChild<QVariantAnimation*>();
        QVERIFY(lensAnimation);
        QCOMPARE(lensAnimation->duration(), 1400);
        QTRY_VERIFY_WITH_TIMEOUT(lens->isVisibleTo(m_app->lenses) && lens->width() > 0 && lens->height() > 0, 1500);
        auto* centerStack = m_app->lenses->findChild<QStackedWidget*>(QStringLiteral("lensMirrorStack"));
        QVERIFY(centerStack);
        QVERIFY(stop->isVisibleTo(m_app->lenses));
        QVERIFY(!stop->isEnabled());
        const QImage idleStopControl = stop->grab().toImage();
        QVERIFY(!lens->simulationRunning()); // page entry does not start the visual motion

        const auto renderCanvas = [](QWidget* canvas) {
            QImage image(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            canvas->render(&image);
            return image;
        };
        const auto imagingCsv = [this] {
            const Snapshot* snapshot = m_app->context().log.snapshot("Lenses & Mirrors");
            return snapshot ? DataExport::toCsv(snapshot->series) : std::string{};
        };
        const QSize idleLensSize = lens->size();
        const QImage idleLensFrame = renderCanvas(lens);
        QSignalSpy snapshotSpy(&m_app->context(), &AppContext::snapshotChanged);
        QVERIFY(snapshotSpy.isValid());
        click(calculate);
        QVERIFY(lens->simulationRunning());
        QVERIFY(lensAnimation->state() == QAbstractAnimation::Running);
        QVERIFY(stop->isEnabled());
        QVERIFY(stop->grab().toImage() != idleStopControl); // Enabled/disabled control feedback must be visible, not only logical.
        const QString lensResultBeforeMotion = bigValue(m_app->lenses);
        QVERIFY(!lensResultBeforeMotion.isEmpty());
        const Snapshot* lensSnapshotAfterCalculation = m_app->context().log.snapshot("Lenses & Mirrors");
        QVERIFY(lensSnapshotAfterCalculation && !lensSnapshotAfterCalculation->series.rows.empty());
        const std::string lensCsvAfterCalculation = imagingCsv();
        QVERIFY(!lensCsvAfterCalculation.empty());
        const int lensSnapshotsAfterCalculation = snapshotSpy.count();
        const std::size_t lensRunsAfterCalculation = m_app->context().log.runs().size();
        const double lensStartPhase = lens->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(lens->animationPhase() - lensStartPhase) > 0.08, 1200);
        QVERIFY(renderCanvas(lens) != idleLensFrame);
        QCOMPARE(bigValue(m_app->lenses), lensResultBeforeMotion);
        QVERIFY(imagingCsv() == lensCsvAfterCalculation);
        QCOMPARE(snapshotSpy.count(), lensSnapshotsAfterCalculation);
        QCOMPARE(m_app->context().log.runs().size(), lensRunsAfterCalculation);

        typeInto(objectDistance, QStringLiteral("24"));
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(lens->input().s - 24.0) < 1e-9, 1500);
        const QString lensResultAfterEdit = bigValue(m_app->lenses);
        QVERIFY(!lensResultAfterEdit.isEmpty());
        QVERIFY(lensResultAfterEdit != lensResultBeforeMotion); // dₒ edits flow through to the image calculation.
        const std::string lensCsvAfterEdit = imagingCsv();
        QVERIFY(!lensCsvAfterEdit.empty());
        QVERIFY(lensCsvAfterEdit != lensCsvAfterCalculation); // The live field update is reflected in export metadata.
        const int lensSnapshotsAfterEdit = snapshotSpy.count();
        const std::size_t lensRunsAfterEdit = m_app->context().log.runs().size();
        const double lensPhaseAfterEdit = lens->animationPhase();
        QTest::qWait(140);
        QVERIFY(lens->simulationRunning());
        QVERIFY(std::fabs(lens->animationPhase() - lensPhaseAfterEdit) > 0.02);
        QCOMPARE(bigValue(m_app->lenses), lensResultAfterEdit);
        QVERIFY(imagingCsv() == lensCsvAfterEdit);
        QCOMPARE(snapshotSpy.count(), lensSnapshotsAfterEdit);
        QCOMPARE(m_app->context().log.runs().size(), lensRunsAfterEdit);

        click(modeTab(m_app->lenses, QStringLiteral("Mirror")));
        QTRY_VERIFY_WITH_TIMEOUT(centerStack->currentIndex() == 1, 1500);
        MirrorCanvas* mirror = nullptr;
        for (MirrorCanvas* candidate : m_app->lenses->findChildren<MirrorCanvas*>())
            if (candidate->isVisibleTo(m_app->lenses)) mirror = candidate;
        QVERIFY(mirror && mirror->input().mirrorMode);
        QVERIFY(std::fabs(mirror->input().s - 24.0) < 1e-9);
        auto* mirrorAnimation = mirror->findChild<QVariantAnimation*>();
        QVERIFY(mirrorAnimation);
        QVERIFY(!lens->simulationRunning());
        QVERIFY(mirror->simulationRunning()); // a running Calculate follows the selected diagram
        QVERIFY(stop->isEnabled());
        const double firstMirrorPhase = mirror->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(mirror->animationPhase() - firstMirrorPhase) > 0.04, 900);
        const QString mirrorResultDuringRun = bigValue(m_app->lenses);
        const std::string mirrorCsvDuringRun = imagingCsv();
        QVERIFY(!mirrorCsvDuringRun.empty());
        const int mirrorSnapshotsDuringRun = snapshotSpy.count();
        const std::size_t mirrorRunsDuringRun = m_app->context().log.runs().size();
        const double mirrorPhaseDuringRun = mirror->animationPhase();
        QTest::qWait(140);
        QVERIFY(mirror->simulationRunning());
        QVERIFY(std::fabs(mirror->animationPhase() - mirrorPhaseDuringRun) > 0.02);
        QCOMPARE(bigValue(m_app->lenses), mirrorResultDuringRun);
        QVERIFY(imagingCsv() == mirrorCsvDuringRun);
        QCOMPARE(snapshotSpy.count(), mirrorSnapshotsDuringRun);
        QCOMPARE(m_app->context().log.runs().size(), mirrorRunsDuringRun);

        click(modeTab(m_app->lenses, QStringLiteral("Thin lens")));
        QTRY_VERIFY_WITH_TIMEOUT(centerStack->currentIndex() == 0, 1500);
        QVERIFY(lens->input().mirrorMode == false);
        QVERIFY(lens->simulationRunning());
        QVERIFY(!mirror->simulationRunning());
        QVERIFY(stop->isEnabled());

        click(stop);
        QVERIFY(!lens->simulationRunning());
        QVERIFY(!mirror->simulationRunning());
        QVERIFY(lensAnimation->state() == QAbstractAnimation::Stopped);
        QVERIFY(!stop->isEnabled());
        const double stoppedLensPhase = lens->animationPhase();
        const QImage frozenLensFrame = renderCanvas(lens);
        QTest::qWait(140);
        QCOMPARE(lens->animationPhase(), stoppedLensPhase);
        QVERIFY(renderCanvas(lens) == frozenLensFrame);

        click(modeTab(m_app->lenses, QStringLiteral("Mirror")));
        QTRY_VERIFY_WITH_TIMEOUT(centerStack->currentIndex() == 1, 1500);
        QVERIFY(mirror && mirror->input().mirrorMode);
        QCOMPARE(mirrorAnimation->duration(), 1400);
        QVERIFY(!mirror->simulationRunning()); // changing modes while stopped does not auto-start it

        click(calculate);
        QVERIFY(mirror->simulationRunning());
        QVERIFY(mirrorAnimation->state() == QAbstractAnimation::Running);
        QVERIFY(stop->isEnabled());
        const QImage mirrorStartedFrame = renderCanvas(mirror);
        const QString mirrorResultBeforeMotion = bigValue(m_app->lenses);
        QVERIFY(!mirrorResultBeforeMotion.isEmpty());
        const std::string mirrorCsvAfterCalculation = imagingCsv();
        QVERIFY(!mirrorCsvAfterCalculation.empty());
        const int mirrorSnapshotsAfterCalculation = snapshotSpy.count();
        const std::size_t mirrorRunsAfterCalculation = m_app->context().log.runs().size();
        const double mirrorStartPhase = mirror->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(mirror->animationPhase() - mirrorStartPhase) > 0.08, 1200);
        QVERIFY(renderCanvas(mirror) != mirrorStartedFrame);
        QCOMPARE(bigValue(m_app->lenses), mirrorResultBeforeMotion);
        QVERIFY(imagingCsv() == mirrorCsvAfterCalculation);
        QCOMPARE(snapshotSpy.count(), mirrorSnapshotsAfterCalculation);
        QCOMPARE(m_app->context().log.runs().size(), mirrorRunsAfterCalculation);

        click(stop);
        QVERIFY(!mirror->simulationRunning());
        QVERIFY(mirrorAnimation->state() == QAbstractAnimation::Stopped);
        QVERIFY(!stop->isEnabled());
        const double stoppedMirrorPhase = mirror->animationPhase();
        const QImage frozenMirrorFrame = renderCanvas(mirror);
        QTest::qWait(140);
        QCOMPARE(mirror->animationPhase(), stoppedMirrorPhase);
        QVERIFY(renderCanvas(mirror) == frozenMirrorFrame);
        click(findControl(m_app->lenses, QStringLiteral("resetParameters")));
        QVERIFY(!lens->simulationRunning());
        QVERIFY(!mirror->simulationRunning());
        QVERIFY(!stop->isEnabled());
        QCOMPARE(centerStack->currentIndex(), 0);
        QCOMPARE(lens->animationPhase(), 0.0);
        QCOMPARE(mirror->animationPhase(), 0.0);
        QTRY_VERIFY_WITH_TIMEOUT(lens->size() == idleLensSize, 1500);
        QVERIFY(renderCanvas(lens) == idleLensFrame);
    }

    void lensAndMirrorPulsesContinueAcrossCompactResponsiveTabs() {
        const QSize originalSize = win().size();
        win().resize(QSize(1080, 720));
        QApplication::processEvents();
        goTo(m_app->lenses);
        auto* responsiveTabs = m_app->lenses->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        auto* lens = m_app->lenses->findChild<LensCanvas*>();
        auto* centerStack = m_app->lenses->findChild<QStackedWidget*>(QStringLiteral("lensMirrorStack"));
        QVERIFY(responsiveTabs && lens && centerStack);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->isVisibleTo(&win()) && responsiveTabs->count() == 3, 1500);
        responsiveTabs->setCurrentIndex(0); // Controls
        auto* calculate = findControl(m_app->lenses, QStringLiteral("calculate"));
        auto* stop = findControl(m_app->lenses, QStringLiteral("stopSimulation"));
        QVERIFY(calculate && stop);
        click(findControl(m_app->lenses, QStringLiteral("resetParameters")));

        const auto renderCanvas = [](QWidget* canvas) {
            QImage image(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            canvas->render(&image);
            return image;
        };
        responsiveTabs->setCurrentIndex(1); // Diagram
        QTRY_VERIFY_WITH_TIMEOUT(lens->isVisibleTo(&win()) && lens->width() > 0 && lens->height() > 0, 1500);
        const QImage idleLensFrame = renderCanvas(lens);
        responsiveTabs->setCurrentIndex(0);
        click(calculate);
        QTRY_VERIFY_WITH_TIMEOUT(lens->simulationRunning() && stop->isEnabled(), 1500);
        responsiveTabs->setCurrentIndex(2); // Results
        QVERIFY(!lens->isVisibleTo(&win())); // Motion must not depend on the Diagram tab being selected.
        const double hiddenLensPhase = lens->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(lens->animationPhase() - hiddenLensPhase) > 0.06, 1000);
        responsiveTabs->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(lens->isVisibleTo(&win()), 1500);
        const double visibleLensPhase = lens->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(lens->animationPhase() - visibleLensPhase) > 0.03, 800);
        QVERIFY(renderCanvas(lens) != idleLensFrame);

        const double lensPhaseBeforeWideResize = lens->animationPhase();
        win().resize(QSize(1440, 900));
        QTRY_VERIFY_WITH_TIMEOUT(!responsiveTabs->isVisibleTo(&win()) && lens->isVisibleTo(&win()) &&
                                 stop->isVisibleTo(&win()) && stop->isEnabled(), 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(lens->animationPhase() - lensPhaseBeforeWideResize) > 0.03, 800);
        win().resize(QSize(1080, 720));
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->isVisibleTo(&win()) && responsiveTabs->count() == 3, 1500);
        responsiveTabs->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(lens->isVisibleTo(&win()), 1500);

        responsiveTabs->setCurrentIndex(0);
        click(stop);
        QVERIFY(!lens->simulationRunning());
        const double stoppedLensPhase = lens->animationPhase();
        responsiveTabs->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(lens->isVisibleTo(&win()), 1500);
        const QImage frozenLensFrame = renderCanvas(lens);
        QTest::qWait(140);
        QCOMPARE(lens->animationPhase(), stoppedLensPhase);
        QVERIFY(renderCanvas(lens) == frozenLensFrame);

        responsiveTabs->setCurrentIndex(0);
        click(findControl(m_app->lenses, QStringLiteral("resetParameters")));
        click(modeTab(m_app->lenses, QStringLiteral("Mirror")));
        QTRY_VERIFY_WITH_TIMEOUT(centerStack->currentIndex() == 1, 1500);
        responsiveTabs->setCurrentIndex(1);
        MirrorCanvas* mirror = nullptr;
        for (MirrorCanvas* candidate : m_app->lenses->findChildren<MirrorCanvas*>())
            if (candidate->isVisibleTo(&win())) mirror = candidate;
        QVERIFY(mirror && mirror->input().mirrorMode);
        QTRY_VERIFY_WITH_TIMEOUT(mirror->width() > 0 && mirror->height() > 0, 1500);
        const QImage idleMirrorFrame = renderCanvas(mirror);
        responsiveTabs->setCurrentIndex(0);
        click(calculate);
        QTRY_VERIFY_WITH_TIMEOUT(mirror->simulationRunning() && stop->isEnabled(), 1500);
        responsiveTabs->setCurrentIndex(2); // Results
        QVERIFY(!mirror->isVisibleTo(&win()));
        const double hiddenMirrorPhase = mirror->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(mirror->animationPhase() - hiddenMirrorPhase) > 0.06, 1000);
        responsiveTabs->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(mirror->isVisibleTo(&win()), 1500);
        const double visibleMirrorPhase = mirror->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(mirror->animationPhase() - visibleMirrorPhase) > 0.03, 800);
        QVERIFY(renderCanvas(mirror) != idleMirrorFrame);
        responsiveTabs->setCurrentIndex(0);
        click(stop);
        QVERIFY(!mirror->simulationRunning());
        const double stoppedMirrorPhase = mirror->animationPhase();
        responsiveTabs->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(mirror->isVisibleTo(&win()), 1500);
        const QImage frozenMirrorFrame = renderCanvas(mirror);
        QTest::qWait(140);
        QCOMPARE(mirror->animationPhase(), stoppedMirrorPhase);
        QVERIFY(renderCanvas(mirror) == frozenMirrorFrame);

        responsiveTabs->setCurrentIndex(0);
        click(findControl(m_app->lenses, QStringLiteral("resetParameters")));
        QVERIFY(!lens->simulationRunning());
        QVERIFY(!mirror->simulationRunning());
        QVERIFY(!stop->isEnabled());
        win().resize(originalSize);
        QTRY_VERIFY_WITH_TIMEOUT(!responsiveTabs->isVisibleTo(&win()), 1500);
        QTRY_VERIFY_WITH_TIMEOUT(lens->isVisibleTo(&win()), 1500);
    }

    void lensAndMirrorObjectDragsMoveTheirPrincipalRays() {
        win().resize(QSize(1440, 900));
        QApplication::processEvents();
        goTo(m_app->lenses);
        click(findControl(m_app->lenses, QStringLiteral("resetParameters")));
        auto* lens = m_app->lenses->findChild<LensCanvas*>();
        auto* distance = m_app->lenses->findChild<UnitField*>(QString::fromLatin1(FieldIds::objectDistance));
        auto* centerStack = m_app->lenses->findChild<QStackedWidget*>(QStringLiteral("lensMirrorStack"));
        QVERIFY(lens && distance && centerStack);
        QTRY_VERIFY_WITH_TIMEOUT(lens->isVisibleTo(m_app->lenses) && lens->width() > 0 && lens->height() > 0, 1500);
        typeInto(distance, QStringLiteral("15")); // Keep the object inside 2f so its drawn position visibly shifts.
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(lens->input().s - 15.0) < 1e-9, 1500);
        const auto renderCanvas = [](QWidget* canvas) {
            QImage image(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            canvas->render(&image);
            return image;
        };
        QTest::mouseMove(lens, QPoint(5, 5), 30);
        QApplication::processEvents();
        const double lensDistanceBefore = distance->value();
        const QPointF lensHandleBefore = lens->objectDistanceHandlePosition();
        const QImage lensFrameBefore = renderCanvas(lens);
        const QPoint lensStart = lensHandleBefore.toPoint();
        const QPoint lensTarget = lensStart - QPoint(20, 0);
        QTest::mousePress(lens, Qt::LeftButton, Qt::NoModifier, lensStart);
        QTest::mouseMove(lens, lensTarget, 30);
        QTest::mouseRelease(lens, Qt::LeftButton, Qt::NoModifier, lensTarget);
        QTRY_VERIFY_WITH_TIMEOUT(distance->value() > lensDistanceBefore + 0.5, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(lens->input().s - distance->value()) < 1e-9, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(lens->objectDistanceHandlePosition().x() < lensHandleBefore.x() - 1.0, 1500);
        QTest::mouseMove(lens, QPoint(5, 5), 30);
        QApplication::processEvents();
        QVERIFY(renderCanvas(lens) != lensFrameBefore); // Principal rays and image geometry follow dₒ.

        click(modeTab(m_app->lenses, QStringLiteral("Mirror")));
        QTRY_VERIFY_WITH_TIMEOUT(centerStack->currentIndex() == 1, 1500);
        MirrorCanvas* mirror = nullptr;
        for (MirrorCanvas* candidate : m_app->lenses->findChildren<MirrorCanvas*>())
            if (candidate->isVisibleTo(m_app->lenses)) mirror = candidate;
        QVERIFY(mirror && mirror->input().mirrorMode);
        QTRY_VERIFY_WITH_TIMEOUT(mirror->width() > 0 && mirror->height() > 0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(mirror->input().s - distance->value()) < 1e-9, 1500);
        QTest::mouseMove(mirror, QPoint(5, 5), 30);
        QApplication::processEvents();
        const double mirrorDistanceBefore = distance->value();
        const QPointF mirrorHandleBefore = mirror->objectDistanceHandlePosition();
        const QImage mirrorFrameBefore = renderCanvas(mirror);
        const QPoint mirrorStart = mirrorHandleBefore.toPoint();
        const QPoint mirrorTarget = mirrorStart - QPoint(20, 0);
        QTest::mousePress(mirror, Qt::LeftButton, Qt::NoModifier, mirrorStart);
        QTest::mouseMove(mirror, mirrorTarget, 30);
        QTest::mouseRelease(mirror, Qt::LeftButton, Qt::NoModifier, mirrorTarget);
        QTRY_VERIFY_WITH_TIMEOUT(distance->value() > mirrorDistanceBefore + 0.5, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(mirror->input().s - distance->value()) < 1e-9, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(mirror->objectDistanceHandlePosition().x() < mirrorHandleBefore.x() - 1.0, 1500);
        QTest::mouseMove(mirror, QPoint(5, 5), 30);
        QApplication::processEvents();
        QVERIFY(renderCanvas(mirror) != mirrorFrameBefore); // Reflected rays and image geometry follow dₒ.
        click(findControl(m_app->lenses, QStringLiteral("resetParameters")));
    }

    void gratingAnimationStartsOnCalculateStopsAndTracksLiveInputs() {
        goTo(m_app->grating);
        click(findControl(m_app->grating, QStringLiteral("resetParameters")));
        auto* canvas = m_app->grating->findChild<GratingCanvas*>();
        auto* density = m_app->grating->findChild<UnitField*>(QString::fromLatin1(FieldIds::gratingDensity));
        auto* wavelength = m_app->grating->findChild<UnitField*>(QString::fromLatin1(FieldIds::wavelength));
        auto* order = m_app->grating->findChild<UnitField*>(QString::fromLatin1(FieldIds::order));
        auto* incidence = m_app->grating->findChild<QComboBox*>(QString::fromLatin1(FieldIds::gratingIncidence));
        auto* calculate = findControl(m_app->grating, QStringLiteral("calculate"));
        auto* stop = findControl(m_app->grating, QStringLiteral("stopSimulation"));
        QVERIFY(canvas && density && wavelength && order && incidence && calculate && stop);
        QSignalSpy snapshotSpy(&m_app->context(), &AppContext::snapshotChanged);
        QVERIFY(snapshotSpy.isValid());
        auto* animation = canvas->findChild<QVariantAnimation*>();
        QVERIFY(animation);
        QCOMPARE(animation->duration(), 1800);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible() && canvas->width() > 0 && canvas->height() > 0, 1500);
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Stopped);
        QVERIFY(!stop->isEnabled());
        QVERIFY(std::abs(canvas->selectedOrderAngleDegrees() - 17.4576) < 0.001);

        const auto renderCanvas = [canvas] {
            QImage image(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            canvas->render(&image);
            return image;
        };
        const QImage idleFrame = renderCanvas();
        click(calculate);
        QVERIFY(canvas->simulationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Running);
        QVERIFY(stop->isEnabled());
        const double startPhase = canvas->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->animationPhase() - startPhase) > 0.08, 1200);
        QVERIFY(renderCanvas() != idleFrame);

        typeInto(density, QStringLiteral("6000"));
        typeInto(wavelength, QStringLiteral("532"));
        typeInto(order, QStringLiteral("2"));
        incidence->setFocus();
        QTest::keyClick(incidence, Qt::Key_Down);
        QTRY_VERIFY_WITH_TIMEOUT(incidence->currentData().toDouble() == 15.0 &&
                                 std::abs(canvas->input().linesPerCm - 6000.0) < 1e-9 &&
                                 std::abs(canvas->input().lambdaNm - 532.0) < 1e-9 &&
                                 std::abs(canvas->input().order - 2.0) < 1e-9 &&
                                 std::abs(canvas->input().incidenceDeg - 15.0) < 1e-9, 1500);
        const double expectedAngle = std::asin(2.0 * 532e-9 / (0.01 / 6000.0) - std::sin(15.0 * std::numbers::pi / 180.0)) *
                                     180.0 / std::numbers::pi;
        QVERIFY(std::isfinite(canvas->selectedOrderAngleDegrees()));
        QVERIFY(std::abs(canvas->selectedOrderAngleDegrees() - expectedAngle) < 1e-9);
        const QString calculatedValue = bigValue(m_app->grating);
        const int publishedSnapshots = snapshotSpy.count();
        const std::size_t savedRuns = m_app->context().log.runs().size();
        QTest::qWait(150);
        QCOMPARE(bigValue(m_app->grating), calculatedValue); // animation ticks are visual only
        QCOMPARE(snapshotSpy.count(), publishedSnapshots); // animation ticks do not republish exported model data
        QCOMPARE(m_app->context().log.runs().size(), savedRuns);

        click(stop);
        QVERIFY(!canvas->simulationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Stopped);
        QVERIFY(!stop->isEnabled());
        const double stoppedPhase = canvas->animationPhase();
        const QImage frozenFrame = renderCanvas();
        QVERIFY(frozenFrame != idleFrame); // Stop holds the last pulse in place.
        QTest::qWait(150);
        QCOMPARE(canvas->animationPhase(), stoppedPhase);
        QVERIFY(renderCanvas() == frozenFrame);

        // Hidden-page diagram capture (as used by the report) stays independent of the live pulse.
        goTo(m_app->dashboard);
        QVERIFY(!canvas->isVisible());
        const QImage inactiveCapture = renderCanvas();
        QVERIFY(inactiveCapture != frozenFrame);
        goTo(m_app->grating);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible(), 1500);
        QVERIFY(renderCanvas() == frozenFrame);
    }

    void gratingSpacingDragAndSlitCountUpdateTheDiagram() {
        goTo(m_app->grating);
        click(findControl(m_app->grating, QStringLiteral("resetParameters")));
        auto* canvas = m_app->grating->findChild<GratingCanvas*>();
        auto* density = m_app->grating->findChild<UnitField*>(QString::fromLatin1(FieldIds::gratingDensity));
        auto* slitCount = m_app->grating->findChild<UnitField*>(QString::fromLatin1(FieldIds::illuminatedSlits));
        auto* secondEnabled = m_app->grating->findChild<QCheckBox*>(QStringLiteral("gratingLambda2On"));
        auto* secondLambda = m_app->grating->findChild<UnitField*>(QString::fromLatin1(FieldIds::gratingLambda2));
        auto* wavelength1 = m_app->grating->findChild<UnitField*>(QString::fromLatin1(FieldIds::wavelength));
        auto* selectedOrder = m_app->grating->findChild<UnitField*>(QString::fromLatin1(FieldIds::order));
        QVERIFY(canvas && density && slitCount && secondEnabled && secondLambda && wavelength1 && selectedOrder);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible() && canvas->width() > 0 && canvas->height() > 0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().linesPerCm - density->value()) < 1e-9, 1500);

        const double initialDensity = density->value();
        const QImage renderBeforeDensityDrag = canvas->grab().toImage();
        const QPoint start = canvas->densityHandlePosition().toPoint();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(canvas, start - QPoint(0, 4), 30);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, start - QPoint(0, 4));
        QTRY_VERIFY_WITH_TIMEOUT(density->value() > initialDensity + 100.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().linesPerCm - density->value()) < 1e-9, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() != renderBeforeDensityDrag, 1500);

        const double handleBeforeNumericEdit = canvas->densityHandlePosition().y();
        typeInto(density, QStringLiteral("5000"));
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().linesPerCm - 5000.0) < 1e-9, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->densityHandlePosition().y() > handleBeforeNumericEdit + 1.0, 1500);

        const double widePeak = canvas->angularPeakWidthPx();
        QVERIFY(slitCount->slider());
        slitCount->slider()->setValue(80);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().slits - 80.0) < 1e-9, 1500);
        QVERIFY(canvas->angularPeakWidthPx() < widePeak);

        secondEnabled->setChecked(true);
        QVERIFY(secondLambda->isEnabled() && secondLambda->slider());
        secondLambda->slider()->setValue(600);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().lambda2Nm - 600.0) < 1e-9, 1500);
        const QImage sameColourFan = canvas->grab().toImage();
        secondLambda->slider()->setValue(450);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().lambda2Nm - 450.0) < 1e-9, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() != sameColourFan, 1500);
        const auto containsInk = [](const QImage& image, const QColor& expected) {
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x) {
                    const QColor actual = image.pixelColor(x, y);
                    if (std::abs(actual.red() - expected.red()) <= 28 &&
                        std::abs(actual.green() - expected.green()) <= 28 &&
                        std::abs(actual.blue() - expected.blue()) <= 28) return true;
                }
            return false;
        };
        const QImage twoWavelengths = canvas->grab().toImage();
        QVERIFY(containsInk(twoWavelengths, spectralInk(600.0)));
        QVERIFY(containsInk(twoWavelengths, spectralInk(450.0)));

        // Refuse a λ₂ that would exceed the bounded order enumeration, then recover through the same field.
        secondLambda->slider()->setValue(1); // N = 5000 lines/cm gives d/λ₂ = 2000
        QTRY_VERIFY_WITH_TIMEOUT(secondLambda->hasError(), 1500);
        QVERIFY(!wavelength1->hasError() && !selectedOrder->hasError());
        secondLambda->slider()->setValue(450);
        QTRY_VERIFY_WITH_TIMEOUT(!secondLambda->hasError(), 1500);

        // The same independently colored order fans stay available on the order-list tab.
        click(modeTab(m_app->grating, QStringLiteral("Orders")));
        QTRY_VERIFY_WITH_TIMEOUT(canvas->input().orderList, 1500);
        const QImage coloredOrderList = canvas->grab().toImage();
        QVERIFY(containsInk(coloredOrderList, spectralInk(600.0)));
        QVERIFY(containsInk(coloredOrderList, spectralInk(450.0)));
        click(modeTab(m_app->grating, QStringLiteral("Transmission")));
        QTRY_VERIFY_WITH_TIMEOUT(!canvas->input().orderList, 1500);

        // λ₁'s selected order may propagate while the same order for λ₂ does not. Keep the
        // primary result valid and still show λ₂'s other allowed orders in the colored overlay.
        typeInto(density, QStringLiteral("5200"));
        typeInto(wavelength1, QStringLiteral("400"));
        typeInto(selectedOrder, QStringLiteral("4"));
        secondLambda->slider()->setValue(600);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().lambdaNm - 400.0) < 1e-9 &&
                                 std::abs(canvas->input().lambda2Nm - 600.0) < 1e-9 &&
                                 std::abs(canvas->input().order - 4.0) < 1e-9, 1500);
        QVERIFY(!wavelength1->hasError() && !selectedOrder->hasError());
        QVERIFY(!bigValue(m_app->grating).trimmed().isEmpty());

        click(modeTab(m_app->grating, QStringLiteral("Resolution")));
        QTRY_VERIFY_WITH_TIMEOUT(canvas->input().resolutionMode, 1500);
        QVERIFY(!secondEnabled->isVisibleTo(m_app->grating->window()));
        QVERIFY(!secondLambda->parentWidget()->isVisibleTo(m_app->grating->window()));
    }

    void waveDistanceHandleDragsTheScreenAndUpdatesL() {
        goTo(m_app->wave);
        click(findControl(m_app->wave, QStringLiteral("resetParameters")));
        auto* canvas = m_app->wave->findChild<WaveCanvas*>(QStringLiteral("doubleSlit2dCanvas"));
        auto* distance = m_app->wave->findChild<UnitField*>(QString::fromLatin1(FieldIds::screenDistance));
        QVERIFY(canvas && distance);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible() && canvas->width() > 0 && canvas->height() > 0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(distance->isEnabled() && !canvas->apparatusScreenRect().isEmpty(), 1500);
        // Layout can resize the canvas after its first paint. Force a render so the cached screen/handle
        // geometry matches the final size the pointer is interacting with before synthesizing a drag.
        (void)canvas->grab();
        const double before = distance->value();
        const double screenBefore = canvas->apparatusScreenRect().left();
        const QPoint start = canvas->screenDistanceHandlePosition().toPoint();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(canvas, start + QPoint(8, 0), 30);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, start + QPoint(8, 0));
        QTRY_VERIFY_WITH_TIMEOUT(distance->value() > before, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().screenM - distance->value()) < 0.01, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->apparatusScreenRect().left() > screenBefore, 1500);

        // The dimension grip must remain draggable in measurement mode when a different parameter is inferred.
        auto* labMode = m_app->wave->findChild<QComboBox*>(QStringLiteral("doubleSlitLabMode"));
        QVERIFY(labMode);
        labMode->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(labMode->currentIndex() == 1 && distance->isEnabled() &&
                                 std::abs(canvas->input().screenM - distance->value()) < 0.01, 1500);
        const QPoint measureModeStart = canvas->screenDistanceHandlePosition().toPoint();
        const double beforeMeasureModeDrag = distance->value();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, measureModeStart);
        QTest::mouseMove(canvas, measureModeStart + QPoint(8, 0), 30);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, measureModeStart + QPoint(8, 0));
        QTRY_VERIFY_WITH_TIMEOUT(distance->value() > beforeMeasureModeDrag, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().screenM - distance->value()) < 0.01, 1500);

        const double beforeNumericEdit = distance->value();
        const double screenBeforeNumericEdit = canvas->apparatusScreenRect().left();
        const double typedDistance = beforeNumericEdit >= 9.5 ? beforeNumericEdit - 0.5 : beforeNumericEdit + 0.5;
        typeInto(distance, QString::number(typedDistance, 'f', 2));
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().screenM - typedDistance) < 0.01, 1500);
        if (typedDistance > beforeNumericEdit)
            QTRY_VERIFY_WITH_TIMEOUT(canvas->apparatusScreenRect().left() > screenBeforeNumericEdit, 1500);
        else
            QTRY_VERIFY_WITH_TIMEOUT(canvas->apparatusScreenRect().left() < screenBeforeNumericEdit, 1500);
    }

    void doubleSlitScreenUsesTheAvailableCanvasWidthAtLongDistance() {
        goTo(m_app->wave);
        click(findControl(m_app->wave, QStringLiteral("resetParameters")));
        auto* canvas = m_app->wave->findChild<WaveCanvas*>(QStringLiteral("doubleSlit2dCanvas"));
        auto* distance = m_app->wave->findChild<UnitField*>(QString::fromLatin1(FieldIds::screenDistance));
        QVERIFY(canvas && distance);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible() && canvas->width() > 0, 1500);

        typeInto(distance, QStringLiteral("10.00"));
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().screenM - 10.0) < 1e-9 &&
                                 !canvas->apparatusScreenRect().isEmpty(), 1500);
        // apparatusScreenRect is published during paint; under sanitizers the scheduled
        // repaint can lag far behind the input change, so measure a stale rect. Force a
        // synchronous paint at the new distance, then poll for the settled gutter. Each
        // poll iteration repaints at the current width, so a resize still in flight
        // during the poll cannot leave the rect describing the previous width.
        canvas->repaint();
        const auto gutterSettled = [&canvas] {
            canvas->grab();
            const QRectF current = canvas->apparatusScreenRect();
            if (current.isEmpty()) return false;
            const double gutter = canvas->width() - current.right();
            return gutter >= 20.0 && gutter <= 36.0 && current.left() > canvas->width() * 0.80;
        };
        QTRY_VERIFY_WITH_TIMEOUT(gutterSettled(), 15000);
        const QRectF screen = canvas->apparatusScreenRect();
        const double rightGutter = canvas->width() - screen.right();
        QVERIFY2(rightGutter >= 20.0 && rightGutter <= 36.0,
                 qPrintable(QStringLiteral("screen right gutter is %1 px at canvas width %2 px")
                                .arg(rightGutter, 0, 'f', 1).arg(canvas->width())));
        QVERIFY(screen.left() > canvas->width() * 0.80);
    }

    void thickLensObjectArrowDragUpdatesObjectDistance() {
        goTo(m_app->thickLens);
        click(findControl(m_app->thickLens, QStringLiteral("resetParameters")));
        auto* canvas = m_app->thickLens->findChild<ThickLensCanvas*>();
        auto* distance = m_app->thickLens->findChild<UnitField*>(QStringLiteral("do"));
        QVERIFY(canvas && distance);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible() && canvas->width() > 0 && canvas->height() > 0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().objectDistance - distance->value()) < 1e-9, 1500);
        const double before = distance->value();
        const QPointF handle = canvas->objectDistanceHandlePosition();
        QVERIFY(handle.x() > 0.0 && handle.y() > 0.0);
        const QPoint start = handle.toPoint();
        const QImage beforeDrag = canvas->grab().toImage();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(canvas, start - QPoint(24, 0), 30);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, start - QPoint(24, 0));
        QTRY_VERIFY_WITH_TIMEOUT(distance->value() > before + 1.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().objectDistance - distance->value()) < 0.01, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->objectDistanceHandlePosition().x() < handle.x() - 1.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() != beforeDrag, 1500);

        const QPointF beforeNumericEdit = canvas->objectDistanceHandlePosition();
        const double typedDistance = distance->value() + 10.0;
        typeInto(distance, QString::number(typedDistance, 'f', 2));
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(canvas->input().objectDistance - typedDistance) < 0.01, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->objectDistanceHandlePosition().x() < beforeNumericEdit.x() - 1.0, 1500);
    }

    void prismAndImagingDiagramsUseSmoothGridAndResponsiveSizing() {
        goTo(m_app->prisms);
        auto* prism = m_app->prisms->findChild<PrismCanvas*>();
        QVERIFY(prism);
        QVERIFY(prism->backgroundGrid());
        QVERIFY(prism->antialiased());
        QVERIFY(prism->minimumWidth() >= 280);
        QTRY_VERIFY(prism->height() >= prism->minimumHeight());
        auto* prismOptions = m_app->prisms->findChild<QWidget*>(QStringLiteral("prismDiagramOptions"));
        auto* prismControlsScroll = m_app->prisms->findChild<QScrollArea*>(QStringLiteral("prismControlsScroll"));
        QVERIFY(prismOptions && prismControlsScroll && prismControlsScroll->widget()->isAncestorOf(prismOptions));
        prismControlsScroll->ensureWidgetVisible(prismOptions);
        QApplication::processEvents();
        const auto overlayChecks = prismOptions->findChildren<QCheckBox*>(QStringLiteral("rayToggle"));
        QCOMPARE(overlayChecks.size(), 2);
        for (QCheckBox* check : overlayChecks) QVERIFY(check->isVisibleTo(m_app->prisms));
        QCheckBox* normalsToggle = nullptr;
        for (QCheckBox* check : overlayChecks)
            if (check->property("overlayKind").toString() == QLatin1String("normals")) normalsToggle = check;
        QVERIFY(normalsToggle && prism->showNormals());
        prismControlsScroll->ensureWidgetVisible(normalsToggle);
        QApplication::processEvents();
        normalsToggle->click();
        QVERIFY(!normalsToggle->isChecked());
        QVERIFY(!prism->showNormals());
        normalsToggle->click();
        QVERIFY(prism->showNormals());
        QCOMPARE(prism->sizePolicy().horizontalPolicy(), QSizePolicy::Expanding);
        QCOMPARE(prism->sizePolicy().verticalPolicy(), QSizePolicy::Expanding);

        goTo(m_app->lenses);
        QList<QToolButton*> lensMirrorHelpButtons;
        for (QToolButton* button : m_app->lenses->findChildren<QToolButton*>())
            if (button->toolTip() == QStringLiteral("How to use — Lenses & Mirrors"))
                lensMirrorHelpButtons.append(button);
        QCOMPARE(lensMirrorHelpButtons.size(), 2);
        QToolButton* lensModeHelp = nullptr;
        QToolButton* mirrorModeHelp = nullptr;
        for (QToolButton* button : lensMirrorHelpButtons) {
            if (button->isVisibleTo(m_app->lenses)) lensModeHelp = button;
            else mirrorModeHelp = button;
        }
        QVERIFY(lensModeHelp && mirrorModeHelp);
        auto* lens = m_app->lenses->findChild<LensCanvas*>();
        const auto mirrors = m_app->lenses->findChildren<MirrorCanvas*>();
        QVERIFY(lens);
        QVERIFY(!mirrors.isEmpty());
        QVERIFY(lens->backgroundGrid() && lens->antialiased());
        QVERIFY(lens->minimumWidth() >= 280);
        QTRY_VERIFY(lens->height() > lens->minimumHeight());
        auto* rayControls = m_app->lenses->findChild<QWidget*>(QStringLiteral("lensDiagramOptions"));
        auto* controlsScroll = m_app->lenses->findChild<QScrollArea*>(QStringLiteral("lensesControlsScroll"));
        QVERIFY(rayControls && controlsScroll && controlsScroll->widget()->isAncestorOf(rayControls));
        const auto lensRayChecks = rayControls->findChildren<QCheckBox*>(QStringLiteral("rayToggle"));
        QCOMPARE(lensRayChecks.size(), 3);
        for (QCheckBox* check : lensRayChecks) QVERIFY(check->isVisibleTo(m_app->lenses));
        auto controlForRayKind = [](QWidget* root, const QString& kind) -> QCheckBox* {
            for (QCheckBox* check : root->findChildren<QCheckBox*>(QStringLiteral("rayToggle")))
                if (check->property("rayKind").toString() == kind) return check;
            return nullptr;
        };
        auto* parallelRay = controlForRayKind(rayControls, QStringLiteral("parallel"));
        QVERIFY(parallelRay && lens->showParallelRay());
        controlsScroll->ensureWidgetVisible(parallelRay);
        QApplication::processEvents();
        parallelRay->click();
        QVERIFY(!parallelRay->isChecked());
        QVERIFY(!lens->showParallelRay());
        parallelRay->click();
        QVERIFY(lens->showParallelRay());
        QVERIFY(!lens->isAncestorOf(rayControls));
        auto* mirrorRayControls = m_app->lenses->findChild<QWidget*>(QStringLiteral("mirrorDiagramOptions"));
        auto* lensesControlsScroll = m_app->lenses->findChild<QScrollArea*>(QStringLiteral("lensesControlsScroll"));
        QVERIFY(mirrorRayControls && lensesControlsScroll);
        QVERIFY(lensesControlsScroll->widget()->isAncestorOf(mirrorRayControls));
        QVERIFY(mirrorRayControls->findChildren<QCheckBox*>(QStringLiteral("rayToggle")).size() == 2);
        for (MirrorCanvas* mirror : mirrors) {
            QVERIFY(mirror->backgroundGrid());
            QVERIFY(mirror->antialiased());
            QVERIFY(mirror->minimumWidth() >= 280);
        }
        click(modeTab(m_app->lenses, "Mirror"));
        QApplication::processEvents();
        QVERIFY(!lensModeHelp->isVisibleTo(m_app->lenses));
        QVERIFY(mirrorModeHelp->isVisibleTo(m_app->lenses));
        // Mirror mode now gives the diagram the whole center workspace; the old distance chart is gone.
        auto* lensMirrorStack = m_app->lenses->findChild<QStackedWidget*>(QStringLiteral("lensMirrorStack"));
        QVERIFY(lensMirrorStack);
        QCOMPARE(lensMirrorStack->currentIndex(), 1);
        QVERIFY(!m_app->lenses->chartWidget());
        QVERIFY(m_app->lenses->findChildren<LineChart*>().isEmpty());
        auto* mirrorModeLayout = qobject_cast<QVBoxLayout*>(lensMirrorStack->currentWidget()->layout());
        QVERIFY(mirrorModeLayout);
        QCOMPARE(mirrorModeLayout->count(), 1);
        QCOMPARE(mirrorModeLayout->stretch(0), 1);
        auto* mirrorPanelLayout = lensMirrorStack->currentWidget()->findChild<QVBoxLayout*>(QStringLiteral("mirrorPanelLayout"));
        QVERIFY(mirrorPanelLayout);
        QCOMPARE(mirrorPanelLayout->count(), 1);
        QCOMPARE(mirrorPanelLayout->stretch(0), 1);
        QVERIFY(mirrorRayControls->isVisibleTo(m_app->lenses));
        bool testedDetailedMirrorToggle = false;
        for (MirrorCanvas* mirror : mirrors) {
            if (!mirror->isVisibleTo(m_app->lenses)) continue;
            auto* mirrorParallel = controlForRayKind(mirrorRayControls, QStringLiteral("parallel"));
            QVERIFY(mirrorParallel && mirror->showParallelRay());
            lensesControlsScroll->ensureWidgetVisible(mirrorParallel);
            QApplication::processEvents();
            mirrorParallel->click();
            QVERIFY(!mirrorParallel->isChecked());
            QVERIFY(!mirror->showParallelRay());
            mirrorParallel->click();
            QVERIFY(mirror->showParallelRay());
            testedDetailedMirrorToggle = true;
            break;
        }
        QVERIFY(testedDetailedMirrorToggle);
    }

    void refractionAndLensUncertaintiesRemainReachableWhenExpanded() {
        win().resize(1280, 720);
        struct Case { ExperimentBase* page; const char* scrollName; const char* fieldName; };
        const Case cases[] = {
            {m_app->refraction, "refractionControlsScroll", "sigmaTheta1"},
            {m_app->lenses, "lensesControlsScroll", "sigmaH"},
            {m_app->newton, "controlsScroll", "sigmaNewtonIndex"},
            {m_app->thinFilm, "controlsScroll", "sigmaThetaFilm"},
        };
        for (const Case& test : cases) {
            goTo(test.page);
            auto* scroll = test.page->findChild<QScrollArea*>(test.scrollName);
            auto* toggle = test.page->findChild<QToolButton*>("uncertaintyToggle");
            auto* lastUncertainty = test.page->findChild<UnitField*>(test.fieldName);
            QVERIFY(scroll && toggle && lastUncertainty);
            click(toggle);
            QTRY_VERIFY(scroll->verticalScrollBar()->maximum() > 0);
            scroll->ensureWidgetVisible(lastUncertainty);
            QTRY_VERIFY(lastUncertainty->isVisibleTo(scroll));
            QTRY_VERIFY(scroll->viewport()->rect().contains(
                QRect(lastUncertainty->mapTo(scroll->viewport(), QPoint(0, 0)), lastUncertainty->size())));
        }
    }

    void prismControlsScrollWhenMeasurementUncertaintiesExpand() {
        win().resize(1280, 720);
        goTo(m_app->prisms);
        auto* scroll = m_app->prisms->findChild<QScrollArea*>("prismControlsScroll");
        auto* uncertaintyToggle = m_app->prisms->findChild<QToolButton*>("uncertaintyToggle");
        QVERIFY(scroll && uncertaintyToggle);
        QVERIFY(scroll->widgetResizable());
        click(uncertaintyToggle);
        QTRY_VERIFY(scroll->verticalScrollBar()->maximum() > 0);

        auto* lastUncertainty = m_app->prisms->findChild<UnitField*>("sigmaLambda");
        QVERIFY(lastUncertainty);
        scroll->ensureWidgetVisible(lastUncertainty);
        QTRY_VERIFY(lastUncertainty->isVisibleTo(scroll));
        QTRY_VERIFY(scroll->viewport()->rect().contains(
            QRect(lastUncertainty->mapTo(scroll->viewport(), QPoint(0, 0)), lastUncertainty->size())));
    }

    void prismCalculationOpensTheResultsTabOnCompactWindows() {
        const QSize originalSize = win().size();
        win().resize(QSize(1080, 720));
        goTo(m_app->prisms);
        auto* responsiveTabs = m_app->prisms->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        QVERIFY(responsiveTabs);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->isVisibleTo(&win()), 1500);
        QCOMPARE(responsiveTabs->count(), 3);
        responsiveTabs->setCurrentIndex(0);                       // Controls
        click(findControl(m_app->prisms, QStringLiteral("resetParameters")));
        QApplication::processEvents();

        Panel* results = nullptr;
        for (Panel* panel : m_app->prisms->findChildren<Panel*>())
            if (panel->property("experimentResultsPanel").toBool()) results = panel;
        QVERIFY(results);
        QVERIFY(!results->isVisibleTo(&win()));
        click(findControl(m_app->prisms, QStringLiteral("calculate")));
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->currentIndex() == 2, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(results->isVisibleTo(&win()), 1500);
        const QString result = bigValue(m_app->prisms);
        QVERIFY2(!result.trimmed().isEmpty(), "the prism calculation completed without showing its result");
        QVERIFY2(result.endsWith(QChar(0x00b0)), qPrintable(QStringLiteral("unexpected prism result: ") + result));

        win().resize(originalSize);
        QApplication::processEvents();
    }

    void prismPulsesContinueAcrossCompactResponsiveTabs() {
        const QSize originalSize = win().size();
        win().resize(QSize(1080, 720));
        QApplication::processEvents();
        goTo(m_app->prisms);
        auto* responsiveTabs = m_app->prisms->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        auto* canvas = m_app->prisms->findChild<PrismCanvas*>();
        QVERIFY(responsiveTabs && canvas);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->isVisibleTo(&win()) && responsiveTabs->count() == 3, 1500);
        responsiveTabs->setCurrentIndex(0); // Controls
        click(findControl(m_app->prisms, QStringLiteral("resetParameters")));
        auto* calculate = findControl(m_app->prisms, QStringLiteral("calculate"));
        auto* stop = findControl(m_app->prisms, QStringLiteral("stopSimulation"));
        QVERIFY(calculate && stop);

        const auto renderCanvas = [canvas] {
            QImage image(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            canvas->render(&image);
            return image;
        };
        responsiveTabs->setCurrentIndex(1); // Diagram
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisibleTo(&win()) && canvas->width() > 0 && canvas->height() > 0, 1500);
        QTest::mouseMove(canvas, QPoint(5, 5), 30);
        QApplication::processEvents();
        QCOMPARE(canvas->cursor().shape(), Qt::ArrowCursor);
        const QImage idleFrame = renderCanvas();
        responsiveTabs->setCurrentIndex(0); // Return to Controls before Calculate.
        click(calculate);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->currentIndex() == 2, 1500); // Prism results open after Calculate.
        QVERIFY(!canvas->isVisibleTo(&win()));
        QVERIFY(canvas->rayAnimationRunning());
        QVERIFY(stop->isEnabled());
        const double hiddenStartPhase = canvas->rayAnimationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->rayAnimationPhase() - hiddenStartPhase) > 0.08, 1000);

        responsiveTabs->setCurrentIndex(1); // The hidden diagram should reveal the still-moving pulse.
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisibleTo(&win()), 1500);
        const double visibleStartPhase = canvas->rayAnimationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->rayAnimationPhase() - visibleStartPhase) > 0.04, 800);
        QVERIFY(canvas->rayAnimationRunning());
        QVERIFY(renderCanvas() != idleFrame);

        responsiveTabs->setCurrentIndex(0); // Stop remains reachable from Controls.
        click(stop);
        QVERIFY(!canvas->rayAnimationRunning());
        const double stoppedPhase = canvas->rayAnimationPhase();
        responsiveTabs->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisibleTo(&win()), 1500);
        const QImage frozenFrame = renderCanvas();
        QTest::qWait(140);
        QCOMPARE(canvas->rayAnimationPhase(), stoppedPhase);
        QVERIFY(renderCanvas() == frozenFrame);

        responsiveTabs->setCurrentIndex(0);
        click(findControl(m_app->prisms, QStringLiteral("resetParameters")));
        win().resize(originalSize);
        QApplication::processEvents();
    }

    void prismDispersionShowsSevenWavelengthDependentColours() {
        goTo(m_app->prisms);
        click(findControl(m_app->prisms, "resetParameters"));
        auto* canvas = m_app->prisms->findChild<PrismCanvas*>();
        QVERIFY(canvas);
        QCOMPARE(canvas->spectrumPaths().size(), qsizetype(0));

        QComboBox* surrounding = nullptr;
        for (QComboBox* combo : m_app->prisms->findChildren<QComboBox*>())
            if (combo->findData(QStringLiteral("air")) >= 0) { surrounding = combo; break; }
        QVERIFY(surrounding);
        const int water = surrounding->findData(QStringLiteral("water"));
        QVERIFY(water >= 0);
        chooseItem(surrounding, water);                          // test dispersion in both media
        const QString singleRayResult = bigValue(m_app->prisms);
        QVERIFY(!singleRayResult.isEmpty());

        auto* whiteLightTab = modeTab(m_app->prisms, QStringLiteral("White light"));
        QCOMPARE(whiteLightTab->text(), QStringLiteral("White light"));
        click(whiteLightTab);
        const auto& paths = canvas->spectrumPaths();
        QCOMPARE(paths.size(), qsizetype(7));
        QCOMPARE(canvas->sourceCaption(), QStringLiteral("White light"));
        const double wavelengths[] = {700.0, 620.0, 580.0, 540.0, 490.0, 450.0, 400.0};
        // The fan is drawn in the observer fit, so the expected swatch is that fit and not a stored palette: this
        // still fails if the canvas stops deriving its colour from the wavelength.
        QColor colours[7];
        for (int i = 0; i < 7; ++i) colours[i] = spectralInk(wavelengths[i]);
        double previousPrismIndex = 0.0;
        double previousMediumIndex = 0.0;
        for (int i = 0; i < 7; ++i) {
            QCOMPARE(paths[i].wavelengthNm, wavelengths[i]);
            QCOMPARE(paths[i].color, colours[i]);
            QVERIFY(paths[i].nPrism > previousPrismIndex);
            QVERIFY(paths[i].nMedium > previousMediumIndex);
            previousPrismIndex = paths[i].nPrism;
            previousMediumIndex = paths[i].nMedium;
        }
        QApplication::processEvents();
        QImage rendered(canvas->size(), QImage::Format_ARGB32_Premultiplied);
        rendered.fill(Qt::transparent);
        canvas->render(&rendered);
        for (const QColor& expected : colours) {
            bool visible = false;
            for (int y = 0; y < rendered.height() && !visible; ++y) {
                for (int x = 0; x < rendered.width(); ++x) {
                    const QColor actual = rendered.pixelColor(x, y);
                    if (std::abs(actual.red() - expected.red()) <= 24 &&
                        std::abs(actual.green() - expected.green()) <= 24 &&
                        std::abs(actual.blue() - expected.blue()) <= 24) {
                        visible = true;
                        break;
                    }
                }
            }
            QVERIFY2(visible, qPrintable(QString("spectrum colour %1 is not painted").arg(expected.name())));
        }

        click(modeTab(m_app->prisms, "Single ray"));
        QCOMPARE(canvas->spectrumPaths().size(), qsizetype(0));
        QCOMPARE(canvas->sourceCaption(), QStringLiteral("Incident ray"));
        QCOMPARE(bigValue(m_app->prisms), singleRayResult);      // dispersion does not alter the single-ray calculation
        click(findControl(m_app->prisms, "resetParameters"));
    }

    void prismRayPulsesStartOnCalculateStopAndTrackLiveInputs() {
        win().resize(QSize(1440, 900)); // Keep all three experiment columns visible during this lifecycle test.
        QApplication::processEvents();
        goTo(m_app->prisms);
        click(findControl(m_app->prisms, QStringLiteral("resetParameters")));
        auto* canvas = m_app->prisms->findChild<PrismCanvas*>();
        auto* incidence = m_app->prisms->findChild<UnitField*>(QString::fromLatin1(FieldIds::incidenceAngle));
        auto* apexField = m_app->prisms->findChild<UnitField*>(QString::fromLatin1(FieldIds::prismApex));
        auto* calculate = findControl(m_app->prisms, QStringLiteral("calculate"));
        auto* stop = findControl(m_app->prisms, QStringLiteral("stopSimulation"));
        QVERIFY(canvas && incidence && apexField && calculate && stop && incidence->slider());
        auto* animation = canvas->findChild<QVariantAnimation*>();
        QVERIFY(animation);
        QCOMPARE(animation->duration(), 960);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible() && canvas->width() > 0 && canvas->height() > 0, 1500);
        QVERIFY(stop->isVisibleTo(m_app->prisms));
        QVERIFY(!stop->isEnabled());
        QVERIFY(!canvas->rayAnimationRunning()); // entering the page does not launch ray motion
        QVERIFY(animation->state() == QAbstractAnimation::Stopped);

        const auto renderCanvas = [canvas] {
            QImage image(canvas->size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            canvas->render(&image);
            return image;
        };
        const auto prismCsv = [this] {
            const Snapshot* snapshot = m_app->context().log.snapshot("Prisms");
            return snapshot ? DataExport::toCsv(snapshot->series) : std::string{};
        };
        QTest::mouseMove(canvas, QPoint(5, 5), 30);
        QApplication::processEvents();
        QCOMPARE(canvas->cursor().shape(), Qt::ArrowCursor);
        const QSize idleCanvasSize = canvas->size();
        const QImage idleFrame = renderCanvas();
        QSignalSpy snapshotSpy(&m_app->context(), &AppContext::snapshotChanged);
        QVERIFY(snapshotSpy.isValid());
        click(calculate);
        QVERIFY(canvas->rayAnimationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Running);
        QVERIFY(stop->isEnabled());
        const QString resultBeforeMotion = bigValue(m_app->prisms);
        QVERIFY(!resultBeforeMotion.isEmpty());
        const Snapshot* calculatedSnapshot = m_app->context().log.snapshot("Prisms");
        QVERIFY(calculatedSnapshot && !calculatedSnapshot->series.rows.empty());
        const std::string exportAfterCalculation = prismCsv();
        QVERIFY(!exportAfterCalculation.empty());
        const int snapshotsAfterCalculation = snapshotSpy.count();
        const std::size_t runsAfterCalculation = m_app->context().log.runs().size();
        const double firstPhase = canvas->rayAnimationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->rayAnimationPhase() - firstPhase) > 0.08, 1000);
        QVERIFY(renderCanvas() != idleFrame);
        QCOMPARE(bigValue(m_app->prisms), resultBeforeMotion);
        QVERIFY(prismCsv() == exportAfterCalculation);
        QCOMPARE(snapshotSpy.count(), snapshotsAfterCalculation);
        QCOMPARE(m_app->context().log.runs().size(), runsAfterCalculation);

        typeInto(incidence, QStringLiteral("35"));
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().incidence - 35.0) < 1e-9, 1500);
        const QString resultAfterEdit = bigValue(m_app->prisms);
        QVERIFY(!resultAfterEdit.isEmpty());
        const std::string exportAfterEdit = prismCsv();
        QVERIFY(!exportAfterEdit.empty());
        const int snapshotsAfterEdit = snapshotSpy.count();
        const std::size_t runsAfterEdit = m_app->context().log.runs().size();
        const double phaseAfterEdit = canvas->rayAnimationPhase();
        QTest::qWait(140);
        QVERIFY(canvas->rayAnimationRunning());
        QVERIFY(std::fabs(canvas->rayAnimationPhase() - phaseAfterEdit) > 0.02);
        QCOMPARE(bigValue(m_app->prisms), resultAfterEdit);
        QVERIFY(prismCsv() == exportAfterEdit);
        QCOMPARE(snapshotSpy.count(), snapshotsAfterEdit);
        QCOMPARE(m_app->context().log.runs().size(), runsAfterEdit);

        const double halfApexRad = apexField->value() * std::numbers::pi / 360.0;
        const QPointF apex(canvas->width() / 2.0, 40.0);
        const double height = std::min(canvas->height() * 0.60,
            canvas->width() * 0.40 / std::max(0.2, std::tan(halfApexRad)));
        const QPointF left(apex.x() - height * std::tan(halfApexRad), apex.y() + height);
        const QPointF entry = apex + (left - apex) * 0.55;
        const auto pointOnIncidentRay = [&](double angleDegrees) {
            const double rayAngle = halfApexRad - angleDegrees * std::numbers::pi / 180.0;
            const QPointF direction(std::cos(rayAngle), std::sin(rayAngle));
            const double length = (entry.x() - 22.0) / std::max(0.05, direction.x());
            return (entry - direction * length * 0.55).toPoint();
        };
        const QPoint runningDragStart = pointOnIncidentRay(incidence->value());
        const QPoint runningDragTarget = pointOnIncidentRay(32.0);
        QTest::mouseMove(canvas, runningDragStart, 30);
        QApplication::processEvents();
        QCOMPARE(canvas->cursor().shape(), Qt::OpenHandCursor);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, runningDragStart);
        QVERIFY(canvas->rayAnimationRunning());
        QTest::mouseMove(canvas, runningDragTarget, 30);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(incidence->value() - 32.0) < 0.7, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().incidence - incidence->value()) < 1e-9, 1500);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, runningDragTarget);
        QVERIFY(canvas->rayAnimationRunning()); // Releasing the ray does not stop Calculate motion.
        const double phaseBeforeRunningDragWait = canvas->rayAnimationPhase();
        const QString resultAfterRunningDrag = bigValue(m_app->prisms);
        QVERIFY(!resultAfterRunningDrag.isEmpty());
        QVERIFY(resultAfterRunningDrag != resultAfterEdit); // The live incidence change updates the prism calculation.
        const std::string exportAfterRunningDrag = prismCsv();
        QVERIFY(!exportAfterRunningDrag.empty());
        const int snapshotsAfterRunningDrag = snapshotSpy.count();
        const std::size_t runsAfterRunningDrag = m_app->context().log.runs().size();
        QTest::qWait(140);
        QVERIFY(canvas->rayAnimationRunning());
        QVERIFY(std::fabs(canvas->rayAnimationPhase() - phaseBeforeRunningDragWait) > 0.02);
        QCOMPARE(bigValue(m_app->prisms), resultAfterRunningDrag);
        QVERIFY(prismCsv() == exportAfterRunningDrag);
        QCOMPARE(snapshotSpy.count(), snapshotsAfterRunningDrag);
        QCOMPARE(m_app->context().log.runs().size(), runsAfterRunningDrag);

        click(stop);
        QVERIFY(!canvas->rayAnimationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Stopped);
        QVERIFY(!stop->isEnabled());
        const double stoppedPhase = canvas->rayAnimationPhase();
        QTest::mouseMove(canvas, QPoint(5, 5), 30);
        QApplication::processEvents();
        QCOMPARE(canvas->cursor().shape(), Qt::ArrowCursor);
        const QImage frozenFrame = renderCanvas();
        QTest::qWait(140);
        QCOMPARE(canvas->rayAnimationPhase(), stoppedPhase);
        QVERIFY(renderCanvas() == frozenFrame);

        const QPoint dragStart = pointOnIncidentRay(incidence->value());
        const QPoint dragTarget = pointOnIncidentRay(29.0);
        QTest::mouseMove(canvas, dragStart, 30);
        QApplication::processEvents();
        QCOMPARE(canvas->cursor().shape(), Qt::OpenHandCursor);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, dragStart);
        QVERIFY(!canvas->rayAnimationRunning()); // Stop leaves the ray handle interactive.
        QTest::mouseMove(canvas, dragTarget, 30);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(incidence->value() - 29.0) < 0.7, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().incidence - incidence->value()) < 1e-9, 1500);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, dragTarget);
        QVERIFY(!canvas->rayAnimationRunning());
        QCOMPARE(canvas->rayAnimationPhase(), stoppedPhase);
        QCOMPARE(incidence->slider()->value(), qRound(incidence->value() * 10.0));
        const QString resultAfterDrag = bigValue(m_app->prisms);
        QVERIFY(!resultAfterDrag.isEmpty());
        QVERIFY(resultAfterDrag != resultAfterRunningDrag); // Stopped dragging still changes incidence and ray geometry.
        const std::string exportAfterDrag = prismCsv();
        QVERIFY(!exportAfterDrag.empty());
        const int snapshotsAfterDrag = snapshotSpy.count();
        const std::size_t runsAfterDrag = m_app->context().log.runs().size();
        QTest::mouseMove(canvas, QPoint(5, 5), 30);
        QApplication::processEvents();
        QCOMPARE(canvas->cursor().shape(), Qt::ArrowCursor);
        const QImage frozenAfterDrag = renderCanvas();
        QVERIFY(frozenAfterDrag != frozenFrame); // The rays and frozen pulse follow the changed incidence angle.
        QTest::qWait(140);
        QCOMPARE(canvas->rayAnimationPhase(), stoppedPhase);
        QVERIFY(renderCanvas() == frozenAfterDrag);
        QCOMPARE(bigValue(m_app->prisms), resultAfterDrag);
        QVERIFY(prismCsv() == exportAfterDrag);
        QCOMPARE(snapshotSpy.count(), snapshotsAfterDrag);
        QCOMPARE(m_app->context().log.runs().size(), runsAfterDrag);

        const QString resultBeforeApexEdit = bigValue(m_app->prisms);
        const QImage frameBeforeApexEdit = renderCanvas();
        typeInto(apexField, QStringLiteral("55"));
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(apexField->value() - 55.0) < 1e-9 &&
                                 std::fabs(canvas->input().apex - 55.0) < 1e-9, 1500);
        const QString resultAfterApexEdit = bigValue(m_app->prisms);
        QVERIFY(resultAfterApexEdit != resultBeforeApexEdit);
        const std::string exportAfterApexEdit = prismCsv();
        QVERIFY(!exportAfterApexEdit.empty());
        const int snapshotsAfterApexEdit = snapshotSpy.count();
        const std::size_t runsAfterApexEdit = m_app->context().log.runs().size();
        const QImage frozenAfterApexEdit = renderCanvas();
        QVERIFY(frozenAfterApexEdit != frameBeforeApexEdit); // Apex input moves the prism and attached ray construction.
        QTest::qWait(140);
        QCOMPARE(canvas->rayAnimationPhase(), stoppedPhase);
        QVERIFY(renderCanvas() == frozenAfterApexEdit);
        QCOMPARE(bigValue(m_app->prisms), resultAfterApexEdit);
        QVERIFY(prismCsv() == exportAfterApexEdit);
        QCOMPARE(snapshotSpy.count(), snapshotsAfterApexEdit);
        QCOMPARE(m_app->context().log.runs().size(), runsAfterApexEdit);

        canvas->resetSimulation();
        QCOMPARE(canvas->rayAnimationPhase(), 0.0);
        QVERIFY(renderCanvas() != frozenAfterDrag); // Reset clears the frozen pulse without changing the ray geometry.
        click(calculate);
        QVERIFY(canvas->rayAnimationRunning());
        click(findControl(m_app->prisms, QStringLiteral("resetParameters")));
        QVERIFY(!canvas->rayAnimationRunning());
        QVERIFY(animation->state() == QAbstractAnimation::Stopped);
        QVERIFY(!stop->isEnabled());
        QCOMPARE(canvas->rayAnimationPhase(), 0.0);
        QVERIFY(std::fabs(canvas->input().incidence - 48.5904) < 1e-9);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->size() == idleCanvasSize, 1500);
        QTest::mouseMove(canvas, QPoint(5, 5), 30);
        QApplication::processEvents();
        QCOMPARE(canvas->cursor().shape(), Qt::ArrowCursor);
        QVERIFY(renderCanvas() == idleFrame);
    }

    void prismIncidentRayDragRemainsAvailableWhenMotionIsStopped() {
        goTo(m_app->prisms);
        click(findControl(m_app->prisms, "resetParameters"));
        auto* canvas = m_app->prisms->findChild<PrismCanvas*>();
        auto* incidence = m_app->prisms->findChild<UnitField*>(QString::fromLatin1(FieldIds::incidenceAngle));
        auto* apexField = m_app->prisms->findChild<UnitField*>(QString::fromLatin1(FieldIds::prismApex));
        QVERIFY(canvas && incidence && apexField && incidence->slider());
        QVERIFY(canvas->hasMouseTracking());

        const double halfApexRad = canvas->input().apex * std::numbers::pi / 360.0;
        // Drags rotate about the canvas's own entry point. Read it from the canvas once the
        // (taller, post-chart-strip) layout has settled instead of replicating paint geometry:
        // a replica taken mid-resize aims the probe points at where the ray used to be.
        QPointF entry = canvas->incidentEntryPoint();
        for (int attempt = 0; attempt < 50; ++attempt) {
            QTest::qWait(10);
            const QPointF settledEntry = canvas->incidentEntryPoint();
            if (settledEntry == entry) break;
            entry = settledEntry;
        }
        const auto pointOnIncidentRay = [&](double angleDegrees) {
            const double rayAngle = halfApexRad - angleDegrees * std::numbers::pi / 180.0;
            const QPointF direction(std::cos(rayAngle), std::sin(rayAngle));
            const double length = (entry.x() - 22.0) / std::max(0.05, direction.x());
            return (entry - direction * length * 0.55).toPoint();
        };
        const auto pointJustInsidePrism = [&](double angleDegrees) {
            const double rayAngle = halfApexRad - angleDegrees * std::numbers::pi / 180.0;
            // Deep enough inside the face that the integer mouse coordinates cannot skew the
            // recovered angle (at 24 px out, half a pixel of rounding is already ~1 degree).
            return (entry + QPointF(std::cos(rayAngle), std::sin(rayAngle)) * 90.0).toPoint();
        };
        const QPoint start = pointOnIncidentRay(canvas->input().incidence);
        const QPoint target = pointOnIncidentRay(34.0);
        const QPoint justInside = pointJustInsidePrism(34.0);
        QTest::mouseMove(canvas, start, 30);
        QApplication::processEvents();
        QCOMPARE(canvas->cursor().shape(), Qt::OpenHandCursor);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
        const int cursorAfterPress = static_cast<int>(canvas->cursor().shape());
        QVERIFY2(canvas->cursor().shape() == Qt::ClosedHandCursor,
                 qPrintable(QStringLiteral("press on the incident ray did not engage the drag (cursor %1)").arg(cursorAfterPress)));
        QVERIFY(!canvas->rayAnimationRunning()); // dragging the ray is independent of Calculate/Stop
        const double rayPhaseBefore = canvas->rayAnimationPhase();
        QTest::qWait(120);
        QCOMPARE(canvas->rayAnimationPhase(), rayPhaseBefore);
        const auto incidenceReached = [incidence](double expected, double tolerance) {
            for (int attempt = 0; attempt < 150; ++attempt) {
                if (std::fabs(incidence->value() - expected) < tolerance) return true;
                QTest::qWait(10);
                QApplication::processEvents();
            }
            return std::fabs(incidence->value() - expected) < tolerance;
        };
        const auto dragDiagnostics = [&] {
            return QStringLiteral("field=%1 canvas=%2 apexCanvas=%3 apexField=%4 size=%5x%6 entry=%7,%8 start=%9,%10 target=%11,%12 justInside=%13,%14 cursorAfterPress=%15")
                .arg(incidence->value())
                .arg(canvas->input().incidence)
                .arg(canvas->input().apex)
                .arg(apexField->value())
                .arg(canvas->width())
                .arg(canvas->height())
                .arg(entry.x(), 0, 'f', 1)
                .arg(entry.y(), 0, 'f', 1)
                .arg(start.x()).arg(start.y())
                .arg(target.x()).arg(target.y())
                .arg(justInside.x()).arg(justInside.y())
                .arg(cursorAfterPress);
        };
        QTest::mouseMove(canvas, justInside, 30); // Crossing the face must not flip the incidence angle.
        QVERIFY2(incidenceReached(34.0, 2.0), qPrintable(dragDiagnostics()));
        QTest::mouseMove(canvas, target, 30);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, target);
        QVERIFY2(incidenceReached(34.0, 0.7), qPrintable(dragDiagnostics()));
        QCOMPARE(incidence->slider()->value(), qRound(incidence->value() * 10.0));
        QVERIFY(!canvas->rayAnimationRunning());
        QCOMPARE(canvas->cursor().shape(), Qt::OpenHandCursor);
    }

    // ------------------------------------------------------------------ calculator
    void calculatorEnterEqualsAndKeypad() {
        goTo(m_app->calculator);
        auto* input = m_app->calculator->findChild<QLineEdit*>("lcdInput");
        QVERIFY(input);
        click(input);
        input->clear();
        QTest::keyClicks(input, "2+3*4");
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(m_app->calculator->findChild<QLabel*>("calcResultValue")->text(), QString("14"));

        input->clear();
        // on-screen keypad (same theme): 7 + 8 = 15
        for (const char* key : {"7", "+", "8"}) click(findButton(m_app->calculator, key));
        QCOMPARE(input->text(), QString("7+8"));
        click(findButton(m_app->calculator, "="));
        QCOMPARE(m_app->calculator->findChild<QLabel*>("calcResultValue")->text(), QString("15"));
        click(findButton(m_app->calculator, "AC"));
        QVERIFY(input->text().isEmpty());
        click(findButton(m_app->calculator, "sin"));
        QVERIFY(input->text().startsWith("sin("));
        click(findButton(m_app->calculator, "DEL"));
        QVERIFY(!input->text().endsWith("("));
    }

    void calculatorUsesNormalGruvboxTypography() {
        goTo(m_app->calculator);
        auto* input = m_app->calculator->findChild<QLineEdit*>("lcdInput");
        auto* result = m_app->calculator->findChild<QLabel*>("calcResultValue");
        QVERIFY(input && result);
        QCOMPARE(input->font().families(), qApp->font().families());
        QCOMPARE(result->font().families(), qApp->font().families());
        QVERIFY(input->font().families().contains("Inter"));

        goTo(m_app->solver);
        auto* solverInput = m_app->solver->findChild<QLineEdit*>("lcdInput");
        QVERIFY(solverInput);
        QCOMPARE(solverInput->font().families(), qApp->font().families());
    }

    // ------------------------------------------------------------------ formula solver, constants
    void formulaSolverUsesBrowserSpaceForTheFormulaList() {
        goTo(m_app->solver);
        auto* browser = m_app->solver->findChild<QFrame*>("solverBrowserPanel");
        auto* list = m_app->solver->findChild<QListWidget*>("solverList");
        QVERIFY(browser && list);
        QVERIFY(list->count() > 0);
        QVERIFY2(!m_app->solver->findChild<QWidget*>("recentFormulasPanel") &&
                     !m_app->solver->findChild<QListWidget*>("recentFormulaList"),
                 "the browser should not reserve space for recently opened formulas");
    }

    void formulaSolverUsesPrimarySolveAndSecondaryClearActions() {
        goTo(m_app->solver);
        m_app->solver->selectFormula(QStringLiteral("thin_film_destructive"));
        auto* solve = m_app->solver->findChild<QPushButton*>(QStringLiteral("primary"));
        auto* clear = m_app->solver->findChild<QPushButton*>(QStringLiteral("secondary"));
        auto* list = m_app->solver->findChild<QListWidget*>(QStringLiteral("solverList"));
        QVERIFY(solve && clear && list);
        QVERIFY(!solve->isEnabled());
        QVERIFY(clear->isEnabled());
        QCOMPARE(list->selectedItems().size(), 1);
    }

    void formulaSolverEnablesSolveOnlyForOneValidUnknown() {
        goTo(m_app->solver);
        m_app->solver->selectFormula("snell_law");
        auto edits = m_app->solver->findChildren<QLineEdit*>("lcdInput");
        auto* solveButton = m_app->solver->findChild<QPushButton*>("primary");
        QVERIFY(edits.size() >= 4 && solveButton);
        QVERIFY(!solveButton->isEnabled());

        edits[0]->setText("1.0");
        QVERIFY(!solveButton->isEnabled());
        edits[1]->setText("30");
        QVERIFY(!solveButton->isEnabled());
        edits[2]->setText("1.5");
        QVERIFY(solveButton->isEnabled());                    // exactly one empty field remains

        edits[0]->setText("not a number");
        QVERIFY(!solveButton->isEnabled());
        edits[0]->setText("1+0");             // the solver accepts expressions, not just decimal literals
        QVERIFY(solveButton->isEnabled());
        edits[3]->setText("20");
        QVERIFY(!solveButton->isEnabled());                   // no unknown remains
    }

    void formulaSolverUsesConsistentNumberPlaceholders() {
        chooseLanguage(UiLanguage::Arabic);
        goTo(m_app->solver);
        m_app->solver->selectFormula("fringe_spacing");
        const auto edits = m_app->solver->findChildren<QLineEdit*>(QStringLiteral("lcdInput"));
        const auto units = m_app->solver->findChildren<QComboBox*>(QStringLiteral("solverFieldUnitSelector"));
        QCOMPARE(edits.size(), 4);
        QCOMPARE(units.size(), edits.size());
        QCOMPARE(LanguageManager::instance().text(QStringLiteral("number")), QStringLiteral("عدد"));
        for (QLineEdit* edit : edits) {
            QCOMPARE(edit->placeholderText(), LanguageManager::instance().text(QStringLiteral("number")));
            bool hasUnitSelector = false;
            for (QComboBox* unit : units)
                hasUnitSelector |= unit->property("variableId").toString() ==
                                   edit->property("variableId").toString();
            QVERIFY(hasUnitSelector);
        }
    }

    void formulaSolverUnitFieldsFitAtCompactAndWideSizes() {
        const QList<QSize> windowSizes{QSize(1280, 800), QSize(1568, 880)};
        for (const QSize& windowSize : windowSizes) {
            win().resize(windowSize);
            goTo(m_app->solver);
            m_app->solver->selectFormula("wave_intensity");
            QApplication::processEvents();

            auto* controls = m_app->solver->findChild<QFrame*>(QStringLiteral("solverControlsPanel"));
            auto* controlsScroll = m_app->solver->findChild<QScrollArea*>(QStringLiteral("solverControlsScrollArea"));
            const auto edits = m_app->solver->findChildren<QLineEdit*>(QStringLiteral("lcdInput"));
            const auto units = m_app->solver->findChildren<QComboBox*>(QStringLiteral("solverFieldUnitSelector"));
            QVERIFY(controls && controlsScroll);
            QCOMPARE(edits.size(), 4);
            QCOMPARE(units.size(), edits.size());
            QTRY_VERIFY_WITH_TIMEOUT(controlsScroll->viewport()->width() > 0 && controls->width() > 0, 1500);
            const int commonInputMinimum = edits.front()->minimumWidth();
            const int commonSelectorWidth = units.front()->width();
            QVERIFY(commonInputMinimum >= 200);
            QVERIFY(commonSelectorWidth >= 100);

            for (QLineEdit* edit : edits) {
                QCOMPARE(edit->minimumWidth(), commonInputMinimum);
                QVERIFY(edit->width() >= commonInputMinimum);
                QWidget* valueRow = edit->parentWidget();
                QWidget* field = valueRow ? valueRow->parentWidget() : nullptr;
                QVERIFY(valueRow && field);
                QVERIFY2(controls->rect().contains(field->geometry()),
                         qPrintable(QStringLiteral("field %1 escapes solver controls at %2x%3")
                                        .arg(edit->property("variableId").toString())
                                        .arg(windowSize.width()).arg(windowSize.height())));
                QComboBox* selector = nullptr;
                for (QComboBox* unit : units)
                    if (unit->property("variableId").toString() == edit->property("variableId").toString())
                        selector = unit;
                QVERIFY(selector);
                QCOMPARE(selector->width(), commonSelectorWidth);
                QCOMPARE(selector->minimumWidth(), selector->maximumWidth());
                const QRect editRect(edit->mapTo(field, QPoint(0, 0)), edit->size());
                const QRect unitRect(selector->mapTo(field, QPoint(0, 0)), selector->size());
                QVERIFY(field->rect().contains(editRect));
                QVERIFY(field->rect().contains(unitRect));
                QVERIFY2(!editRect.intersects(unitRect),
                         qPrintable(QStringLiteral("unit selector overlaps field %1")
                                        .arg(edit->property("variableId").toString())));
            }
        }
    }

    void formulaSolverExplainsInvalidValuesInline() {
        chooseLanguage(UiLanguage::English);
        goTo(m_app->solver);
        m_app->solver->selectFormula("snell_law");
        const auto edits = m_app->solver->findChildren<QLineEdit*>(QStringLiteral("lcdInput"));
        QVERIFY(!edits.isEmpty());
        QLineEdit* input = edits.front();
        QLabel* error = nullptr;
        for (QLabel* label : m_app->solver->findChildren<QLabel*>(QStringLiteral("fieldError")))
            if (label->property("variableId").toString() == input->property("variableId").toString()) error = label;
        QVERIFY(error);
        auto* solveButton = m_app->solver->findChild<QPushButton*>(QStringLiteral("primary"));
        QVERIFY(solveButton);

        input->setFocus();
        input->clear();
        QTest::keyClicks(input, QStringLiteral("not-a-number"));
        QVERIFY(error->isHidden());
        QVERIFY(!input->property("error").toBool());
        QTest::keyClick(input, Qt::Key_Tab);
        QTRY_VERIFY(error->isVisibleTo(&win()));
        QCOMPARE(error->text(), LanguageManager::instance().text(QStringLiteral("Enter a valid value.")));
        QCOMPARE(input->accessibleDescription(), error->text());
        QVERIFY(input->property("error").toBool());
        QVERIFY(!solveButton->isEnabled());

        chooseLanguage(UiLanguage::Arabic);
        QTRY_COMPARE(error->text(), QStringLiteral("أدخل قيمة صالحة."));
        QCOMPARE(input->accessibleDescription(), error->text());
        QVERIFY(input->property("error").toBool());

        input->setFocus();
        input->selectAll();
        QTest::keyClicks(input, QStringLiteral("1.25"));
        QTRY_VERIFY(error->isHidden());
        QVERIFY(!input->property("error").toBool());
        QVERIFY(input->accessibleDescription().isEmpty());
    }

    void formulaSolverShowsLocalizedDescriptionsAndNewtonRingsUsesCurvatureRadius() {
        chooseLanguage(UiLanguage::English);
        goTo(m_app->solver);
        m_app->solver->selectFormula(QStringLiteral("newton_rings"));
        QLabel* description = nullptr;
        for (QLabel* label : m_app->solver->findChildren<QLabel*>())
            if (label->property("solverRole").toString() == QLatin1String("solverDescription")) description = label;
        QVERIFY(description);
        const QString source = QStringLiteral("For a plano-convex lens on a flat plate, this small-curvature approximation gives the radius of the m-th Newton ring from the lens curvature radius.");
        QCOMPARE(description->text(), source);
        QVERIFY(description->wordWrap());

        const auto field = [this](const QString& id) -> QLineEdit* {
            for (QLineEdit* edit : m_app->solver->findChildren<QLineEdit*>(QStringLiteral("lcdInput")))
                if (edit->property("variableId").toString() == id) return edit;
            return nullptr;
        };
        QLineEdit* curvatureRadius = field(QStringLiteral("R"));
        QVERIFY(curvatureRadius);
        QVERIFY(!field(QStringLiteral("L")));
        QVERIFY(curvatureRadius->toolTip().contains(QStringLiteral("Radius of curvature")));
        QLabel* radiusLabel = nullptr;
        for (QLabel* label : m_app->solver->findChildren<QLabel*>())
            if (label->buddy() == curvatureRadius) radiusLabel = label;
        QVERIFY(radiusLabel);
        QVERIFY(radiusLabel->text().contains(QStringLiteral("Radius of curvature")));
        QVERIFY(radiusLabel->text().contains(QStringLiteral("<bdi dir='ltr'>R</bdi>")));

        chooseLanguage(UiLanguage::Arabic);
        const QString arabic = translationCatalog().arabic().value(source);
        QVERIFY(!arabic.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(description->text(), arabic, 1500);
        chooseLanguage(UiLanguage::English);
    }

    void formulaSolverKeepsRelatedControlsTightlySpaced() {
        win().resize(1536, 864);
        goTo(m_app->solver);
        m_app->solver->selectFormula("snell_law");
        QApplication::processEvents();
        auto* controls = m_app->solver->findChild<QFrame*>("solverControlsPanel");
        auto* formula = m_app->solver->findChild<LatexWidget*>("solverFormulaCard");
        auto* form = m_app->solver->findChild<QFormLayout*>("solverFieldsLayout");
        QLabel *title = nullptr, *category = nullptr, *description = nullptr, *hint = nullptr;
        for (QLabel* label : m_app->solver->findChildren<QLabel*>()) {
            const QString role = label->property("solverRole").toString();
            if (role == QLatin1String("solverName")) title = label;
            else if (role == QLatin1String("formulaCategory")) category = label;
            else if (role == QLatin1String("solverDescription")) description = label;
            else if (role == QLatin1String("solverFieldsHint")) hint = label;
        }
        QVERIFY(controls && title && category && description && formula && hint && form);
        const auto gap = [controls](QWidget* upper, QWidget* lower) {
            const int lowerTop = lower->mapTo(controls, QPoint(0, 0)).y();
            const int upperBottom = upper->mapTo(controls, QPoint(0, upper->height())).y();
            return lowerTop - upperBottom;
        };
        for (const auto& [upper, lower] : {std::pair<QWidget*, QWidget*>{title, category}, {category, description},
                                          {description, formula}, {formula, hint}}) {
            QTRY_VERIFY_WITH_TIMEOUT(gap(upper, lower) >= 12 && gap(upper, lower) <= 16, 1500);
        }
        const int formGap = form->geometry().top() -
                            (hint->mapTo(controls, QPoint(0, hint->height())).y());
        QVERIFY2(formGap >= 12 && formGap <= 16,
                 qPrintable(QStringLiteral("hint-to-fields gap is %1 px").arg(formGap)));
    }

    void formulaSolverSolvesFromTheUi() {
        goTo(m_app->solver);
        m_app->solver->selectFormula("snell_law");
        auto edits = m_app->solver->findChildren<QLineEdit*>("lcdInput");
        QVERIFY(edits.size() >= 4);
        edits[0]->setText("1"); edits[1]->setText("30"); edits[2]->setText("1.5"); edits[3]->clear();
        click(findButton(m_app->solver, "Solve"));
        const QString all = allLabelTexts(m_app->solver).join("|");
        QVERIFY2(all.contains("Solved"), "Solve showed no success status");
        auto* steps = m_app->solver->findChild<QPlainTextEdit*>("solverStepsDetails");
        auto* stepsToggle = m_app->solver->findChild<QToolButton*>("solverStepsFoldout");
        QVERIFY(steps && stepsToggle);
        QVERIFY(steps->toPlainText().contains("Substitute:"));
        QVERIFY(steps->toPlainText().contains("Answer:"));
        QVERIFY(!steps->isVisibleTo(&win()));
        click(stepsToggle);
        QVERIFY(steps->isVisibleTo(&win()));
    }

    void solverPlotAndExpandedStepsUseAnUnclippedViewport() {
        win().resize(1568, 880);
        goTo(m_app->solver);
        chooseLanguage(UiLanguage::Arabic);
        m_app->solver->selectFormula(QStringLiteral("thin_film_destructive"));
        const auto field = [this](const QString& id) -> QLineEdit* {
            for (QLineEdit* edit : m_app->solver->findChildren<QLineEdit*>(QStringLiteral("lcdInput")))
                if (edit->property("variableId").toString() == id) return edit;
            return nullptr;
        };
        QLineEdit* thickness = field(QStringLiteral("t"));
        QLineEdit* order = field(QStringLiteral("m"));
        QLineEdit* wavelength = field(QStringLiteral("lambda0"));
        QLineEdit* refractiveIndex = field(QStringLiteral("n"));
        QVERIFY(thickness && order && wavelength && refractiveIndex);
        thickness->setText(QStringLiteral("2"));
        order->setText(QStringLiteral("4"));
        wavelength->setText(QStringLiteral("3"));
        refractiveIndex->clear();
        click(m_app->solver->findChild<QPushButton*>(QStringLiteral("primary")));
        auto* chart = m_app->solver->findChild<LineChart*>(QStringLiteral("solverChart"));
        auto* steps = m_app->solver->findChild<QPlainTextEdit*>(QStringLiteral("solverStepsDetails"));
        auto* stepsToggle = m_app->solver->findChild<QToolButton*>(QStringLiteral("solverStepsFoldout"));
        auto* controls = m_app->solver->findChild<QFrame*>(QStringLiteral("solverControlsPanel"));
        auto* graphHost = m_app->solver->findChild<QFrame*>(QStringLiteral("solverGraphPanel"));
        auto* controlsScroll = m_app->solver->findChild<QScrollArea*>(QStringLiteral("solverControlsScrollArea"));
        QVERIFY(chart && steps && stepsToggle && controls && graphHost && controlsScroll);
        click(stepsToggle);
        QTRY_VERIFY_WITH_TIMEOUT(chart->series().size() >= 2 && steps->isVisibleTo(&win()), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(controlsScroll->verticalScrollBar()->maximum() > 0, 1500);
        QApplication::processEvents();
        const QRect chartRect(chart->mapTo(controls, QPoint(0, 0)), chart->size());
        const QRect graphRect(graphHost->mapTo(controls, QPoint(0, 0)), graphHost->size());
        QWidget* stepsContainer = stepsToggle->parentWidget();
        QVERIFY(stepsContainer);
        const QRect stepsRect(stepsContainer->mapTo(controls, QPoint(0, 0)), stepsContainer->size());
        QVERIFY2(controls->rect().contains(chartRect) && controls->rect().contains(graphRect),
                 "solver graph extends beyond its scrollable content");
        QVERIFY2(!graphRect.intersects(stepsRect), "solver graph overlaps the expanded steps section");
        QVERIFY2(graphRect.bottom() < stepsRect.top(), "expanded steps should follow the equation graph");
        controlsScroll->ensureWidgetVisible(chart, 0, 0);
        QTRY_VERIFY_WITH_TIMEOUT(controlsScroll->viewport()->rect().contains(
                                     QRect(chart->mapTo(controlsScroll->viewport(), QPoint(0, 0)), chart->size())), 1500);
        controlsScroll->ensureWidgetVisible(stepsContainer, 0, 0);
        QTRY_VERIFY_WITH_TIMEOUT(controlsScroll->viewport()->rect().contains(
                                     QRect(stepsContainer->mapTo(controlsScroll->viewport(), QPoint(0, 0)),
                                           stepsContainer->size())), 1500);
    }

    void formulaSolverPlotsBothEquationSidesAgainstTheUnknown() {
        chooseLanguage(UiLanguage::English);
        goTo(m_app->solver);
        m_app->solver->selectFormula("snell_law");
        auto* chart = m_app->solver->findChild<LineChart*>("solverChart");
        QVERIFY(chart);
        QVERIFY(chart->isVisibleTo(&win()));

        const auto field = [this](const QString& id) -> QLineEdit* {
            for (QLineEdit* edit : m_app->solver->findChildren<QLineEdit*>("lcdInput"))
                if (edit->property("variableId").toString() == id) return edit;
            return nullptr;
        };
        QLineEdit* nA = field("na");
        QLineEdit* thetaA = field("thetaa");
        QLineEdit* nB = field("nb");
        QLineEdit* thetaB = field("thetab");
        QVERIFY(nA && thetaA && nB && thetaB);
        nA->setText("1");
        thetaA->setText("30");
        nB->setText("1.5");
        thetaB->clear();

        QTRY_VERIFY_WITH_TIMEOUT(chart->series().size() >= 2, 1500);
        QCOMPARE(chart->xAxisMinimum(), 0.0);
        QCOMPARE(chart->xAxisMaximum(), 90.0);
        QVERIFY(chart->xAxisLabel().contains("deg"));
        QCOMPARE(chart->yAxisLabel(), QStringLiteral("Equation value (SI)"));
        const QStringList expectedLegend{QStringLiteral("Left side"), QStringLiteral("Right side")};
        QCOMPARE(chart->legendItems(), expectedLegend);
        const QList<QColor> expectedLegendColors{ThemeManager::instance().theme().amber,
                                                  ThemeManager::instance().theme().accentTeal};
        QCOMPARE(chart->legendItemColors(), expectedLegendColors);
        QVERIFY(chart->legendUsesLineSwatches());
        QCOMPARE(chart->series().at(0).color, ThemeManager::instance().theme().amber);
        QCOMPARE(chart->series().at(1).color, ThemeManager::instance().theme().accentTeal);
        const double firstLeftValue = chart->series().at(0).points.first().y();
        QVERIFY(std::abs(firstLeftValue - 0.5) < 1e-8);
        const double rootDeg = std::asin(0.5 / 1.5) * 180.0 / std::numbers::pi;
        const auto valueAt = [](const ChartSeries& series, double x) {
            const auto nearest = std::min_element(series.points.cbegin(), series.points.cend(), [x](
                const QPointF& a, const QPointF& b) { return std::abs(a.x() - x) < std::abs(b.x() - x); });
            return nearest == series.points.cend() ? std::numeric_limits<double>::quiet_NaN() : nearest->y();
        };
        QVERIFY(std::abs(valueAt(chart->series().at(0), rootDeg) - valueAt(chart->series().at(1), rootDeg)) < 1e-8);
        QVERIFY(!chart->annotationPoints().isEmpty());
        QVERIFY(std::abs(chart->annotationPoints().first().x - rootDeg) < 1e-10);
        QCOMPARE(chart->annotationPoints().first().label, QStringLiteral("Solution"));
        QCOMPARE(chart->annotationPoints().first().color, ThemeManager::instance().theme().lime);
        QVERIFY(chart->annotationPoints().first().crosshair);

        QComboBox* thetaBUnit = nullptr;
        for (QComboBox* combo : m_app->solver->findChildren<QComboBox*>("solverFieldUnitSelector"))
            if (combo->property("variableId").toString() == QLatin1String("thetab")) thetaBUnit = combo;
        QVERIFY(thetaBUnit);
        const int radIndex = thetaBUnit->findData(QStringLiteral("rad"));
        QVERIFY(radIndex >= 0);
        thetaBUnit->setCurrentIndex(radIndex);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(chart->xAxisMaximum() - std::numbers::pi / 2.0) < 1e-10, 1500);
        QVERIFY(chart->xAxisLabel().contains("rad"));
        const double rootRad = std::asin(0.5 / 1.5);
        QVERIFY(std::abs(valueAt(chart->series().at(0), rootRad) - valueAt(chart->series().at(1), rootRad)) < 1e-8);

        thetaA->setText("60");
        const double expectedLeft = std::sin(std::numbers::pi / 3.0);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(chart->series().at(0).points.first().y() - expectedLeft) < 1e-8, 1500);
        const double updatedRootRad = std::asin(expectedLeft / 1.5);
        QVERIFY(std::abs(valueAt(chart->series().at(0), updatedRootRad) -
                         valueAt(chart->series().at(1), updatedRootRad)) < 1e-8);
        QVERIFY(std::abs(chart->annotationPoints().first().x - updatedRootRad) < 1e-10);

        thetaB->setText("0.6");
        QVERIFY(chart->series().isEmpty());                  // no unknown remains, so stale curves disappear
    }

    void formulaSolverGraphExplainsTotalInternalReflectionWithoutAnIntersection() {
        chooseLanguage(UiLanguage::English);
        goTo(m_app->solver);
        m_app->solver->selectFormula(QStringLiteral("snell_law"));
        const auto field = [this](const QString& id) -> QLineEdit* {
            for (QLineEdit* edit : m_app->solver->findChildren<QLineEdit*>(QStringLiteral("lcdInput")))
                if (edit->property("variableId").toString() == id) return edit;
            return nullptr;
        };
        QLineEdit* incidentIndex = field(QStringLiteral("na"));
        QLineEdit* incidentAngle = field(QStringLiteral("thetaa"));
        QLineEdit* transmittedIndex = field(QStringLiteral("nb"));
        QLineEdit* transmittedAngle = field(QStringLiteral("thetab"));
        QVERIFY(incidentIndex && incidentAngle && transmittedIndex && transmittedAngle);
        incidentIndex->setText(QStringLiteral("1.5"));
        incidentAngle->setText(QStringLiteral("60"));
        transmittedIndex->setText(QStringLiteral("1"));
        transmittedAngle->clear();

        auto* chart = m_app->solver->findChild<LineChart*>(QStringLiteral("solverChart"));
        auto* graphHint = m_app->solver->findChild<QLabel*>(QStringLiteral("solverGraphPanelHint"));
        auto* status = m_app->solver->findChild<QLabel*>(QStringLiteral("solverStatusLabel"));
        auto* solveButton = m_app->solver->findChild<QPushButton*>(QStringLiteral("primary"));
        QVERIFY(chart && graphHint && status && solveButton);
        click(solveButton);
        QTRY_VERIFY_WITH_TIMEOUT(chart->series().size() >= 2, 1500);
        QVERIFY(chart->annotationPoints().isEmpty());
        QCOMPARE(graphHint->text(), QStringLiteral(
                     "Total internal reflection: sin(θ_b) would be greater than 1, so no light is refracted - all of it is reflected."));
        QCOMPARE(status->objectName(), QStringLiteral("sWarn"));
        QVERIFY(!status->text().isEmpty());
    }

    void formulaSolverDoesNotShowAOneSidedUnsupportedGraph() {
        chooseLanguage(UiLanguage::English);
        goTo(m_app->solver);
        m_app->solver->selectFormula(QStringLiteral("numerical_aperture"));
        const auto field = [this](const QString& id) -> QLineEdit* {
            for (QLineEdit* edit : m_app->solver->findChildren<QLineEdit*>(QStringLiteral("lcdInput")))
                if (edit->property("variableId").toString() == id) return edit;
            return nullptr;
        };
        QLineEdit* n1 = field(QStringLiteral("n1"));
        QLineEdit* n2 = field(QStringLiteral("n2"));
        QLineEdit* aperture = field(QStringLiteral("NA"));
        QVERIFY(n1 && n2 && aperture);
        n1->setText(QStringLiteral("1.4"));
        n2->setText(QStringLiteral("1.5"));
        aperture->clear();

        auto* chart = m_app->solver->findChild<LineChart*>(QStringLiteral("solverChart"));
        auto* graphHint = m_app->solver->findChild<QLabel*>(QStringLiteral("solverGraphPanelHint"));
        auto* status = m_app->solver->findChild<QLabel*>(QStringLiteral("solverStatusLabel"));
        auto* solveButton = m_app->solver->findChild<QPushButton*>(QStringLiteral("primary"));
        QVERIFY(chart && graphHint && status && solveButton);
        click(solveButton);
        QTRY_VERIFY_WITH_TIMEOUT(status->objectName() == QStringLiteral("sWarn"), 1500);
        QVERIFY(chart->series().isEmpty());
        QVERIFY(chart->annotationPoints().isEmpty());
        QCOMPARE(graphHint->text(), QStringLiteral("n₁ must be larger than n₂ (core index above cladding index)."));
    }

    void formulaSolverLocalizesAndSolvesAnAddedLensmakerCase() {
        chooseLanguage(UiLanguage::Arabic);
        goTo(m_app->solver);
        m_app->solver->selectFormula("lensmaker_medium");
        QApplication::processEvents();

        QLabel* title = nullptr;
        for (QLabel* label : m_app->solver->findChildren<QLabel*>())
            if (label->property("solverRole").toString() == QLatin1String("solverName")) title = label;
        QVERIFY(title);
        const QHash<QString, QString>& arabic = translationCatalog().arabic();
        const QString sourceTitle = QStringLiteral("Lensmaker Equation in a Medium");
        QVERIFY(!arabic.value(sourceTitle).isEmpty());
        QCOMPARE(title->text(), arabic.value(sourceTitle));

        const auto field = [this](const QString& id) -> QLineEdit* {
            for (QLineEdit* edit : m_app->solver->findChildren<QLineEdit*>("lcdInput"))
                if (edit->property("variableId").toString() == id) return edit;
            return nullptr;
        };
        QLineEdit* focalLength = field("f_lens");
        QLineEdit* elementIndex = field("n_element");
        QLineEdit* mediumIndex = field("n_medium");
        QLineEdit* radius1 = field("R1");
        QLineEdit* radius2 = field("R2");
        QVERIFY(focalLength && elementIndex && mediumIndex && radius1 && radius2);
        QVERIFY(elementIndex->toolTip().contains(arabic.value("Refractive index of the lens or prism")));
        QVERIFY(elementIndex->toolTip().contains(arabic.value("Index of the optical element at the wavelength being used.")));

        auto* formula = m_app->solver->findChild<LatexWidget*>("solverFormulaCard");
        QVERIFY(formula);
        QString renderError;
        QVERIFY2(LatexRenderer::validate(formula->latex(), &renderError), qPrintable(renderError));
        focalLength->clear();
        elementIndex->setText("1.50");
        mediumIndex->setText("1.33");
        radius1->setText("0.10");
        radius2->setText("-0.10");
        QPushButton* solveButton = m_app->solver->findChild<QPushButton*>("primary");
        QVERIFY(solveButton);
        click(solveButton);
        QApplication::processEvents();
        auto* answer = m_app->solver->findChild<LatexWidget*>("solverAnswerLabel");
        QVERIFY(answer && answer->isVisibleTo(&win()));
        QVERIFY2(answer->latex().contains("0.391176"), qPrintable(answer->latex()));
        chooseLanguage(UiLanguage::English);
    }

    void formulaSolverUsesTheConventionalNearPointDefault() {
        chooseLanguage(UiLanguage::English);
        goTo(m_app->solver);
        m_app->solver->selectFormula("magnifier_near_point");
        QApplication::processEvents();

        const auto field = [this](const QString& id) -> QLineEdit* {
            for (QLineEdit* edit : m_app->solver->findChildren<QLineEdit*>("lcdInput"))
                if (edit->property("variableId").toString() == id) return edit;
            return nullptr;
        };
        QLineEdit* nearPoint = field("Dnear");
        QLineEdit* focalLength = field("f_lens");
        QVERIFY(nearPoint && focalLength);
        QCOMPARE(nearPoint->text(), QStringLiteral("0.25"));
        focalLength->setText(QStringLiteral("0.05"));

        QPushButton* solveButton = m_app->solver->findChild<QPushButton*>("primary");
        auto* answer = m_app->solver->findChild<LatexWidget*>("solverAnswerLabel");
        QVERIFY(solveButton && answer);
        click(solveButton);
        QTRY_VERIFY(answer->isVisibleTo(&win()));
        QVERIFY2(answer->latex().contains(QStringLiteral("=6")), qPrintable(answer->latex()));
    }

    void formulaSolverConvertsSelectedUnitsAndInvalidatesStaleAnswers() {
        goTo(m_app->solver);
        m_app->solver->selectFormula("fringe_spacing");
        const auto field = [this](const QString& id) -> QLineEdit* {
            for (QLineEdit* edit : m_app->solver->findChildren<QLineEdit*>("lcdInput"))
                if (edit->property("variableId").toString() == id) return edit;
            return nullptr;
        };
        const auto unit = [this](const QString& id) -> QComboBox* {
            for (QComboBox* combo : m_app->solver->findChildren<QComboBox*>("solverFieldUnitSelector"))
                if (combo->property("variableId").toString() == id) return combo;
            return nullptr;
        };
        const auto choose = [](QComboBox* combo, const QString& symbol) {
            const int index = combo ? combo->findData(symbol) : -1;
            QVERIFY2(index >= 0, qPrintable(QStringLiteral("unit %1 is not offered").arg(symbol)));
            combo->setCurrentIndex(index);
        };
        QLineEdit* output = field("deltaY");
        QLineEdit* wavelength = field("lambda");
        QLineEdit* distance = field("L");
        QLineEdit* separation = field("d");
        QVERIFY(output && wavelength && distance && separation);
        output->clear();
        wavelength->setText("550");
        distance->setText("200");
        separation->setText("0.5");
        choose(unit("deltaY"), "mm");
        choose(unit("lambda"), "nm");
        choose(unit("L"), "cm");
        choose(unit("d"), "mm");

        auto* answer = m_app->solver->findChild<LatexWidget*>("solverAnswerLabel");
        QVERIFY(answer);
        click(findButton(m_app->solver, "Solve"));
        QApplication::processEvents();
        QVERIFY(answer->isVisibleTo(&win()));
        QVERIFY2(answer->latex().contains("2.2") && answer->latex().contains("mm"),
                 qPrintable("selected units did not reach the answer: " + answer->latex()));

        // A unit change alters the meaning of every number on screen; leaving the old green answer
        // visible would attribute 2.2 mm to inputs that now mean something else.
        choose(unit("lambda"), "µm");
        QVERIFY(answer->isHidden());
        QVERIFY(wavelength->accessibleName().contains("µm"));
        wavelength->setText("0.55");                                  // the same 550 nm
        click(findButton(m_app->solver, "Solve"));
        QApplication::processEvents();
        QVERIFY(answer->isVisibleTo(&win()) && answer->latex().contains("2.2"));
        distance->setText("201");                                     // editing a value invalidates it too
        QVERIFY(answer->isHidden());
        distance->setText("200");
        click(findButton(m_app->solver, "Solve"));
        QApplication::processEvents();
        QVERIFY(answer->isVisibleTo(&win()));

        // Unit symbols are verbatim LTR content, while the caption bound to each combo translates.
        const auto selectors = m_app->solver->findChildren<QComboBox*>("solverFieldUnitSelector");
        const auto labels = m_app->solver->findChildren<QLabel*>("solverFieldUnitLabel");
        QVERIFY(selectors.size() >= 4);
        toggleLanguage();
        const auto hasArabic = [](const QString& text) {
            return std::any_of(text.cbegin(), text.cend(), [](QChar ch) {
                return ch.unicode() >= 0x0600 && ch.unicode() <= 0x06ff;
            });
        };
        QVERIFY(hasArabic(wavelength->accessibleName()) && wavelength->accessibleName().contains("µm"));
        for (QComboBox* combo : selectors) {
            QCOMPARE(combo->layoutDirection(), Qt::LeftToRight);
            QCOMPARE(combo->currentText(), combo->currentData().toString());
            const auto label = std::find_if(labels.cbegin(), labels.cend(), [combo](QLabel* candidate) {
                return candidate->buddy() == combo;
            });
            QVERIFY2(label != labels.cend(), "unit selector has no caption buddy");
            QVERIFY(hasArabic((*label)->text()));
            QVERIFY((*label)->property("i18nSource_text").toString().startsWith("Unit for "));
        }
        toggleLanguage();
    }
    // ------------------------------------------------------------------ bottom-bar status and keyboard
    void statusBarKeepsPageStatusAndThemeWithoutExtraControls() {
        goTo(m_app->solver);
        auto* status = win().statusBar();
        QVERIFY(status);
        QCOMPARE(status->minimumHeight(), ThemeManager::scaled(40));
        const auto labels = status->findChildren<QLabel*>(QStringLiteral("statusText"));
        QCOMPARE(labels.size(), qsizetype(3));
        QCOMPARE(labels[0]->text(), QStringLiteral("Ready"));
        QCOMPARE(labels[1]->text(), QStringLiteral("Double precision"));
        QCOMPARE(labels[2]->text(), QStringLiteral("Angles measured from normal"));
        auto* soundStatus = status->findChild<QLabel*>(QStringLiteral("soundMuteStatus"));
        QVERIFY(soundStatus && soundStatus->isVisibleTo(&win()));
        QCOMPARE(soundStatus->text(), LanguageManager::instance().text(QStringLiteral("Sound effects: On")));
        QVERIFY2(!findButton(status, "⌨ Keyboard"), "the bottom-bar keyboard control is still present");
        for (QPushButton* button : status->findChildren<QPushButton*>())
            QVERIFY2(!button->text().contains("Keyboard", Qt::CaseInsensitive),
                     qPrintable(QStringLiteral("unexpected keyboard control in the status bar: ") + button->text()));
        QVERIFY2(win().findChildren<VirtualKeyboard*>().isEmpty(), "the global keyboard panel is still attached to the window");

        QVERIFY(!status->findChild<QLabel*>(QStringLiteral("uiScaleLabel")));
        QVERIFY(!status->findChild<QComboBox*>(QStringLiteral("uiScaleSelector")));
        QVERIFY(!status->findChild<QPushButton*>(QStringLiteral("languageButton")));
        QVERIFY(!status->findChild<QPushButton*>(QStringLiteral("themeButton")));
    }

    // ------------------------------------------------------------------ study workspace (Markdown notes)
    void notesEditorUsesAutomaticParagraphDirection() {
        goTo(m_app->notes);
        auto* editor = m_app->notes->findChild<MarkdownEditor*>();
        auto* preview = m_app->notes->findChild<QTextBrowser*>(QStringLiteral("mdPreview"));
        QVERIFY(editor && preview);
        QCOMPARE(editor->document()->defaultTextOption().textDirection(), Qt::LayoutDirectionAuto);
        QCOMPARE(preview->document()->defaultTextOption().textDirection(), Qt::LayoutDirectionAuto);
    }
    void prismHelpButtonDoesNotCoverMetaLabel() {
        goTo(m_app->prisms);
        click(modeTab(m_app->prisms, "White light"));
        Panel* diagramPanel = nullptr;
        for (Panel* panel : m_app->prisms->findChildren<Panel*>()) {
            auto* title = panel->findChild<QLabel*>(QStringLiteral("panelTitle"));
            if (title && title->text() == QStringLiteral("Prism ray path · spectrum")) {
                diagramPanel = panel;
                break;
            }
        }
        QVERIFY(diagramPanel);
        auto* meta = diagramPanel->findChild<QLabel*>(QStringLiteral("panelMeta"));
        auto* help = diagramPanel->findChild<QToolButton*>(QStringLiteral("panelHeaderAction"));
        QVERIFY(meta && help);
        QCOMPARE(meta->text(), QStringLiteral("7 COLOURS · 400–700 NM"));
        QVERIFY(!meta->wordWrap());
        QApplication::processEvents();
        QVERIFY(!meta->geometry().intersects(help->geometry()));
    }
    MarkdownWorkspace* workspace() { goTo(m_app->notes); return m_app->notes->findChild<MarkdownWorkspace*>(); }
    QAction* toolbarAction(MarkdownWorkspace* w, const QString& text) {
        for (QMenu* menu : w->findChildren<QMenu*>())
            for (QAction* action : menu->actions())
                if (action->text() == text) return action;
        return nullptr;
    }
    QToolButton* tool(MarkdownWorkspace* w, const QString& text) {
        for (QToolButton* button : w->findChildren<QToolButton*>()) {
            if (!button->isVisibleTo(w->window())) continue;
            if (button->text() == text) return button;
            if (button->menu())
                for (QAction* action : button->menu()->actions())
                    if (action->text() == text) return button;
        }
        return nullptr;
    }
    void clickTool(MarkdownWorkspace* w, const QString& text) {
        for (QToolButton* button : w->findChildren<QToolButton*>())
            if (button->text() == text && button->isVisibleTo(w->window())) { click(button); return; }
        QAction* action = toolbarAction(w, text);
        QVERIFY2(action, qPrintable("toolbar action not found: " + text));
        action->trigger();
    }
    void builtinStarterNotesTranslateButUserContentStaysUntouched() {
        auto* w = workspace();
        const QString english = MarkdownWorkspace::starterNotes();
        QVERIFY2(w->markdown() == english,
                 qPrintable(QStringLiteral("initial starter mismatch: ") + w->markdown()));
        QVERIFY2(w->editor()->property("i18nBuiltinContent").toBool(), "the starter note lost its built-in marker");
        toggleLanguage();
        const QString arabic = QString::fromUtf8(
            "# ملاحظات المختبر\n\n## الانكسار والانعكاس الكلي الداخلي\n\n### قانون سنيل\n"
            "- $n₁ sin θ₁ = n₂ sin θ₂$\n- قارن معامل الانكسار المستخرج بالقيمة المرجعية\n\n"
            "#### تنبيه للاختبار\nتُقاس الزوايا من العمود المقام، لا من السطح.\n");
        QVERIFY2(LanguageManager::instance().text(english) == arabic,
                 qPrintable(QStringLiteral("starter catalog text mismatch: ") + LanguageManager::instance().text(english)));
        QVERIFY2(w->markdown() == arabic,
                 qPrintable(QStringLiteral("Arabic starter mismatch (isArabic=%1, marker=%2, source=%3): %4")
                                .arg(LanguageManager::instance().isArabic())
                                .arg(w->editor()->property("i18nBuiltinContent").toBool())
                                .arg(w->editor()->property("i18nBuiltinSource").toString(), w->markdown())));
        toggleLanguage();
        QVERIFY2(w->markdown() == english,
                 qPrintable(QStringLiteral("starter did not return to English: ") + w->markdown()));

        const QString authored = "# My notes\n- n₁ sin θ₁ = n₂ sin θ₂\n";
        w->setMarkdown(authored); // loading student text clears the built-in-content marker
        toggleLanguage();
        QVERIFY2(w->markdown() == authored,
                 qPrintable(QStringLiteral("user notes changed on Arabic switch: ") + w->markdown()));
        toggleLanguage();
        QVERIFY2(w->markdown() == authored,
                 qPrintable(QStringLiteral("user notes changed on English switch: ") + w->markdown()));
    }

    /// The fallback catalog is applied longest-first, not left-to-right. "All chapters" starts
    /// later than "Clear all" and wins their overlap, while the still-uncovered "Clear" prefix
    /// must remain available just as it did in the original sequential replacement pass.
    void embeddedFallbackKeepsLongestOverlappingMatchFirst() {
        auto& language = LanguageManager::instance();
        if (!language.isArabic()) toggleLanguage();
        QCOMPARE(language.language(), UiLanguage::Arabic);
        const QString shortPrefix = language.text("Clear");
        const QString longMatch = language.text("All chapters");
        QVERIFY(shortPrefix != QStringLiteral("Clear"));
        QVERIFY(longMatch != QStringLiteral("All chapters"));
        QCOMPARE(language.text("Clear all chapters"), shortPrefix + QLatin1Char(' ') + longMatch);
        QCOMPARE(language.text("CLEAR ALL CHAPTERS"), shortPrefix + QLatin1Char(' ') + longMatch);

        // Higher-priority replacement can leave a Latin symbol that a later catalog key matches.
        // Keep that cascade too: "f not defined" leaves its leading f for the "Red F" entry.
        const QString redF = language.text("Red F");
        const QString fNotDefined = language.text("f not defined");
        QVERIFY(redF != QStringLiteral("Red F"));
        QVERIFY(fNotDefined != QStringLiteral("f not defined"));
        QCOMPARE(language.text("Red F not defined"), redF + fNotDefined.mid(1));
        toggleLanguage();
    }

    void workspaceHasCompactAccessibleSnippetGroups() {
        auto* w = workspace();
        QVERIFY(w);
        w->setMode(MarkdownWorkspace::Split);
        for (const char* label : {"θ", "λ", "δ", "n₁", "n₂", "sin", "arcsin", "$ $", "H1", "H2", "H3", "H4 ⚠", "•", "Problem template", "Formulas"})
            QVERIFY2(tool(w, label), label);
        auto* symbols = w->findChild<QToolButton*>(QStringLiteral("markdownSymbolsButton"));
        auto* functions = w->findChild<QToolButton*>(QStringLiteral("markdownFunctionsButton"));
        auto* headings = w->findChild<QToolButton*>(QStringLiteral("markdownHeadingsButton"));
        auto* toolbar = w->findChild<QScrollArea*>(QStringLiteral("markdownToolbarScroll"));
        QVERIFY(symbols && functions && headings && toolbar);
        QVERIFY(symbols->menu() && toolbarAction(w, QStringLiteral("δ")));
        QVERIFY(functions->menu() && toolbarAction(w, QStringLiteral("arcsin")));
        QCOMPARE(headings->menu()->actions().size(), 4);
        QCOMPARE(toolbar->horizontalScrollBarPolicy(), Qt::ScrollBarAsNeeded);
        QCOMPARE(toolbar->verticalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
        QCOMPARE(toolbar->height(), ThemeManager::scaled(48));
        QVERIFY(symbols->focusPolicy() & Qt::StrongFocus);
        QCOMPARE(symbols->accessibleName(), QStringLiteral("Symbols"));
        auto* inlineFormula = w->findChild<QToolButton*>(QStringLiteral("markdownInlineFormulaButton"));
        auto* bullet = w->findChild<QToolButton*>(QStringLiteral("markdownBulletButton"));
        QVERIFY(inlineFormula && bullet);
        const bool startedArabic = LanguageManager::instance().isArabic();
        if (!startedArabic) chooseLanguage(UiLanguage::Arabic);
        QCOMPARE(symbols->accessibleName(), QString::fromUtf8("الرموز"));
        QCOMPARE(headings->accessibleName(), QString::fromUtf8("مستويات العناوين"));
        QCOMPARE(inlineFormula->accessibleName(), QString::fromUtf8("معادلة ضمن السطر"));
        QCOMPARE(bullet->accessibleName(), QString::fromUtf8("قائمة نقطية"));
        if (!startedArabic) chooseLanguage(UiLanguage::English);
    }
    void notesWorkspaceUsesAvailableVerticalSpace() {
        auto* w = workspace();
        QVERIFY(w);
        auto* splitter = w->findChild<QSplitter*>(QStringLiteral("markdownSplitter"));
        auto* tabs = w->findChild<ModeTabs*>();
        QVERIFY(splitter && tabs);
        w->setMode(MarkdownWorkspace::Split);
        QApplication::processEvents();

        // Keep mode controls compact and give most of the available height to the editor/preview.
        const int compactTabHeight = ThemeManager::scaled(64);
        QVERIFY2(tabs->height() <= compactTabHeight,
                 qPrintable(QStringLiteral("mode selector is consuming %1 px of vertical space")
                                .arg(tabs->height())));
        QVERIFY2(splitter->height() * 2 >= w->height(),
                 qPrintable(QStringLiteral("split editor/preview gets only %1 px of the %2 px workspace")
                                .arg(splitter->height()).arg(w->height())));
        QCOMPARE(splitter->orientation(), Qt::Horizontal);

        win().resize(1080, 700);
        QApplication::processEvents();
        QVERIFY2(tabs->height() <= compactTabHeight,
                 qPrintable(QStringLiteral("compact mode selector is %1 px tall").arg(tabs->height())));
        QVERIFY2(splitter->height() * 2 >= w->height(),
                 qPrintable(QStringLiteral("compact split editor/preview gets only %1 px of the %2 px workspace")
                                .arg(splitter->height()).arg(w->height())));
        QCOMPARE(splitter->orientation(), Qt::Vertical);
        QVERIFY(w->editor()->isVisible() && w->preview()->isVisible());
    }
    void notesSplitReflowsVerticallyWhenNarrow() {
        MarkdownWorkspace workspace;
        workspace.resize(ThemeManager::scaled(760), ThemeManager::scaled(520));
        workspace.show();
        QApplication::processEvents();
        auto* splitter = workspace.findChild<QSplitter*>(QStringLiteral("markdownSplitter"));
        QVERIFY(splitter);
        QCOMPARE(splitter->orientation(), Qt::Vertical);
        QVERIFY(workspace.editor()->isVisible() && workspace.preview()->isVisible());

        workspace.resize(ThemeManager::scaled(1040), ThemeManager::scaled(520));
        QApplication::processEvents();
        QCOMPARE(splitter->orientation(), Qt::Horizontal);
        QVERIFY(workspace.editor()->isVisible() && workspace.preview()->isVisible());
        workspace.close();
    }
    void notesFormulasUseLatexSharedWithEquationLab() {
        MarkdownWorkspace w;
        w.setMode(MarkdownWorkspace::Edit);
        w.setMarkdown(QStringLiteral("body text"));
        const QString expression = QStringLiteral("n_1 \\sin\\theta_1 = n_2 \\sin\\theta_2");
        w.insertFormula(QStringLiteral("Snell's law"), expression, true);
        QVERIFY2(w.markdown().contains(QStringLiteral("$n_1 \\sin\\theta_1 = n_2 \\sin\\theta_2$")),
                 qPrintable("the Notes formula must insert the same LaTeX Equation Lab shows: " + w.markdown()));
    }

    void notesToolbarActionsCanBeUsedFromTheKeyboard() {
        auto* w = workspace();
        QVERIFY(w);
        w->setMarkdown("");
        auto* theta = tool(w, "θ");
        QVERIFY(theta);
        theta->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(theta->hasFocus());
        QTest::keyClick(theta, Qt::Key_Space);
        QTRY_COMPARE(w->markdown(), QStringLiteral("θ"));
        QTRY_VERIFY(w->editor()->hasFocus());
    }

    void snippetButtonsInsertAtTheCursor() {
        auto* w = workspace();
        w->setMarkdown("");
        w->editor()->setFocus();
        clickTool(w, "θ");
        clickTool(w, "n₁");
        QCOMPARE(w->markdown(), QString("θn₁"));
        w->setMarkdown("");
        clickTool(w, "sin");
        QCOMPARE(w->markdown(), QString("sin()"));
        QCOMPARE(w->editor()->textCursor().position(), 4);                  // cursor between the brackets
        typeText(w->editor(), QString::fromUtf8("θ"));
        QCOMPARE(w->markdown(), QString("sin(θ)"));
        w->setMarkdown("n1 sin t1");
        QTextCursor c = w->editor()->textCursor();
        c.select(QTextCursor::Document);
        w->editor()->setTextCursor(c);
        clickTool(w, "$ $");
        QCOMPARE(w->markdown(), QString("$n1 sin t1$"));                    // wraps the selection
        clickTool(w, "arcsin");
        QVERIFY(w->markdown().contains("arcsin("));
    }
    void headingButtonsSetAndToggleTheLevel() {
        auto* w = workspace();
        w->setMarkdown("Snell's law");
        w->editor()->setFocus();
        clickTool(w, "H3");
        QCOMPARE(w->markdown(), QString("### Snell's law"));
        clickTool(w, "H1");
        QCOMPARE(w->markdown(), QString("# Snell's law"));
        clickTool(w, "H1");
        QCOMPARE(w->markdown(), QString("Snell's law"));                    // same level again removes it
        clickTool(w, "H4 ⚠");
        QCOMPARE(w->markdown(), QString("#### Snell's law"));
        clickTool(w, "•");
        clickTool(w, "•");
    }
    void problemTemplateInsertsTheThreeSections() {
        auto* w = workspace();
        w->setMarkdown("");
        w->editor()->setFocus();
        clickTool(w, "Problem template");
        const QString text = w->markdown();
        QVERIFY(text.contains("### Given:") && text.contains("### Formula:") && text.contains("### Substitution & Solution:"));
        QVERIFY(text.contains("- [Enter formula]"));
        QVERIFY(!text.contains("$ $"));
        QVERIFY(text.indexOf("### Given:") < text.indexOf("### Formula:") && text.indexOf("### Formula:") < text.indexOf("### Substitution & Solution:"));
        QCOMPARE(w->editor()->textCursor().block().text(), QString("- "));        // ready to type the first given value
        typeText(w->editor(), QString::fromUtf8("n₁ = 1.5"));
        QVERIFY(w->markdown().contains("- n₁ = 1.5"));
        click(tool(w, "Problem template"));                                       // a second one starts on its own line
        QCOMPARE(w->markdown().count("### Given:"), 2);
    }
    void enterContinuesAndEndsBulletLists() {
        auto* w = workspace();
        w->setMarkdown("");
        w->editor()->setFocus();
        typeText(w->editor(), QString::fromUtf8("- first"));
        QTest::keyClick(w->editor(), Qt::Key_Return);
        QCOMPARE(w->markdown(), QString("- first\n- "));
        typeText(w->editor(), QString::fromUtf8("second"));
        QTest::keyClick(w->editor(), Qt::Key_Return);
        QTest::keyClick(w->editor(), Qt::Key_Return);                             // empty item ends the list
        QCOMPARE(w->markdown(), QString("- first\n- second\n"));
    }
    void editorIsColourCoded() {
        // The highlighter paints semantic roles, not raw palette hexes; these derived inks follow
        // the theme's contrast adjustments.
        ThemeManager::instance().apply(*qApp, QStringLiteral("gruvbox-dark"));
        const Theme theme = ThemeManager::instance().theme();
        auto* w = workspace();
        w->setMarkdown("# Title\n## Chapter\n### Section\n#### Warning\n- item with $x$\n");
        QApplication::processEvents();
        auto* doc = w->editor()->document();
        auto colorOf = [&](int block, int column = 0) {
            const auto formats = doc->findBlockByNumber(block).layout()->formats();
            for (const auto& r : formats) if (r.start <= column && column < r.start + r.length) return r.format.foreground().color();
            return QColor();
        };
        QCOMPARE(colorOf(0), theme.primaryText);                                     // H1
        QCOMPARE(colorOf(1), theme.amberText);                                       // H2
        QCOMPARE(colorOf(2), theme.limeText);                                        // H3
        QCOMPARE(colorOf(3), theme.errorText);                                       // H4
        QCOMPARE(colorOf(4, 2), theme.text);                                         // bullet text
        QCOMPARE(colorOf(4, 14), theme.aquaText);                                    // the formula inside the bullet
    }
    void previewShowsHeadingsAndFormulas() {
        auto* w = workspace();
        w->setMarkdown("# Optics notes\n\n- see $n₁ sin θ₁ = n₂ sin θ₂$\n");
        click(findButton(w, "Preview"));
        QVERIFY(w->preview()->isVisible() && !w->editor()->isVisible());
        QTextBlock heading = w->preview()->document()->begin();
        QCOMPARE(heading.blockFormat().headingLevel(), 1);
        // H1 uses the theme's primary-text role, which may be contrast-adjusted rather than the
        // raw accent colour.
        const QTextCharFormat h1 = heading.begin().fragment().charFormat();
        const QColor expectedH1 = ThemeManager::instance().theme().primaryText;
        QVERIFY2(h1.foreground().color() == expectedH1 && h1.fontPointSize() == 18.0,
                 qPrintable(QStringLiteral("H1 actual colour=%1 size=%2, expected %3 at 18pt")
                                .arg(h1.foreground().color().name())
                                .arg(h1.fontPointSize())
                                .arg(expectedH1.name())));
        bool formulaImage = false;                                                   // the formula is a LaTeX image, not code text
        for (QTextBlock b = w->preview()->document()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().charFormat().isImageFormat()) {
                    const QString name = it.fragment().charFormat().toImageFormat().name();
                    const QVariant res = w->preview()->document()->resource(QTextDocument::ImageResource, QUrl(name));
                    formulaImage = formulaImage || (res.isValid() && !res.value<QPixmap>().isNull());
                }
        QVERIFY2(formulaImage, "formula in the preview is not rendered as a LaTeX image");
        click(findButton(w, "Split"));
        QVERIFY(w->preview()->isVisible() && w->editor()->isVisible());
        click(findButton(w, "Edit"));
        QVERIFY(w->editor()->isVisible() && !w->preview()->isVisible());
        click(findButton(w, "Split"));
    }
    void previewKeepsImagesWithoutAltText() {
        auto* w = workspace();
        w->setMode(MarkdownWorkspace::Preview);
        w->setMarkdown("![](file:///tmp/phy104-diagram.png)");
        int images = 0;                                                       // Qt drops ![](...), so the preview must rescue it
        for (QTextBlock b = w->preview()->document()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().charFormat().isImageFormat()) ++images;
        QCOMPARE(images, 1);
        w->setMarkdown("```\n![](not-an-image-in-a-fence.png)\n```");
        int fenced = 0;                                                       // code blocks keep their text untouched
        for (QTextBlock b = w->preview()->document()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().charFormat().isImageFormat()) ++fenced;
        QCOMPARE(fenced, 0);
        QVERIFY(w->preview()->toPlainText().contains("![](not-an-image-in-a-fence.png)"));
        w->setMarkdown("");
        w->setMode(MarkdownWorkspace::Split);
    }
    void notesModesKeepIndependentScrollPositions() {
        auto* w = workspace();
        QStringList paragraphs;
        for (int i = 1; i <= 100; ++i) {
            paragraphs << QStringLiteral("### Section %1").arg(i)
                       << QStringLiteral("Observation %1 remains readable.").arg(i);
        }
        w->setMarkdown(paragraphs.join(QStringLiteral("\n\n")));
        QApplication::processEvents();
        auto* editorScroll = w->editor()->verticalScrollBar();
        auto* previewScroll = w->preview()->verticalScrollBar();
        QVERIFY(editorScroll->maximum() > 0 && previewScroll->maximum() > 0);
        const int editorPosition = editorScroll->maximum() / 2;
        const int previewPosition = previewScroll->maximum() / 2;
        editorScroll->setValue(editorPosition);
        previewScroll->setValue(previewPosition);
        // Scroll *fractions* are the preserved quantity: a pane's maximum changes when
        // mode switches change its width (wrapping), so absolute values legitimately move.
        const double editorFraction = editorScroll->maximum() > 0
            ? static_cast<double>(editorScroll->value()) / editorScroll->maximum() : 0.0;
        const double previewFraction = previewScroll->maximum() > 0
            ? static_cast<double>(previewScroll->value()) / previewScroll->maximum() : 0.0;
        const auto fractionKept = [](QScrollBar* bar, double fraction) {
            return bar->maximum() > 0
                && std::abs(bar->value() - qRound(fraction * bar->maximum())) <= 1;
        };

        w->setMode(MarkdownWorkspace::Edit);
        QApplication::processEvents();
        QVERIFY2(fractionKept(editorScroll, editorFraction),
                 qPrintable(QStringLiteral("editor fraction lost in Edit mode: %1/%2")
                                .arg(editorScroll->value()).arg(editorScroll->maximum())));
        w->setMode(MarkdownWorkspace::Split);
        QApplication::processEvents();
        QVERIFY2(fractionKept(editorScroll, editorFraction),
                 qPrintable(QStringLiteral("editor fraction lost back in Split: %1/%2")
                                .arg(editorScroll->value()).arg(editorScroll->maximum())));
        QVERIFY2(fractionKept(previewScroll, previewFraction),
                 qPrintable(QStringLiteral("preview fraction lost back in Split: %1/%2")
                                .arg(previewScroll->value()).arg(previewScroll->maximum())));
        w->setMode(MarkdownWorkspace::Preview);
        QApplication::processEvents();
        QVERIFY2(fractionKept(previewScroll, previewFraction),
                 qPrintable(QStringLiteral("preview fraction lost in Preview mode: %1/%2")
                                .arg(previewScroll->value()).arg(previewScroll->maximum())));
        w->setMode(MarkdownWorkspace::Split);
        QApplication::processEvents();
        QVERIFY2(fractionKept(editorScroll, editorFraction),
                 qPrintable(QStringLiteral("editor fraction lost in final Split: %1/%2")
                                .arg(editorScroll->value()).arg(editorScroll->maximum())));
        QVERIFY2(fractionKept(previewScroll, previewFraction),
                 qPrintable(QStringLiteral("preview fraction lost in final Split: %1/%2")
                                .arg(previewScroll->value()).arg(previewScroll->maximum())));
    }
    void notesStatsAndEmptyPromptStayAccurate() {
        auto* w = workspace();
        QLabel* stats = nullptr;
        for (auto* label : w->findChildren<QLabel*>())
            if (label->text().contains(QStringLiteral("words"))) { stats = label; break; }
        QVERIFY(stats);
        w->setMarkdown(QStringLiteral("n₁ = λ\nSnell's law"));
        QCOMPARE(stats->text(), QStringLiteral("4 words · 18 characters · 2 lines"));
        w->setMarkdown(QString());
        QCOMPARE(w->markdown(), QString());
        QVERIFY(!w->editor()->placeholderText().trimmed().isEmpty());
        QVERIFY(w->editor()->placeholderText().contains(QStringLiteral("$ n₁ sin θ₁ = n₂ sin θ₂ $")));
        QCOMPARE(stats->text(), QStringLiteral("0 words · 0 characters · 0 lines"));
    }
    void toolbarFromPreviewModeSwitchesToSplit() {
        auto* w = workspace();
        w->setMode(MarkdownWorkspace::Preview);
        clickTool(w, "θ");
        QCOMPARE(w->mode(), MarkdownWorkspace::Split);
        QVERIFY(w->markdown().contains("θ"));
        w->setMarkdown("");
    }

    // ------------------------------------------------------------------ notes <-> session snapshot <-> SQLite
    void typingAutosavesIntoTheSessionAndEverySnapshot() {
        auto* w = workspace();
        w->setMarkdown("");
        w->editor()->setFocus();
        QSignalSpy spy(w, &MarkdownWorkspace::contentChanged);
        typeText(w->editor(), QString::fromUtf8("# Study notes"));
        const QString typedNotes = w->markdown();
        QVERIFY2(typedNotes == "# Study notes", qPrintable(QString("editor text mismatch after typing: '%1'").arg(typedNotes)));
        QVERIFY2(spy.count() == 0, qPrintable(QString("autosave fired before debounce: %1 signal(s)").arg(spy.count())));
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() == 1, 2500);
        const QString savedNotes = QString::fromStdString(m_app->context().log.notes());
        QVERIFY2(savedNotes == "# Study notes", qPrintable(QString("saved notes mismatch: '%1'").arg(savedNotes)));
        for (const char* name : {"Refraction & TIR", "Lenses & Mirrors", "Prisms", "Wave Interference"}) {
            const Snapshot* snap = m_app->context().log.snapshot(name);
            QVERIFY2(snap, name);
            const QString snapshotNotes = QString::fromStdString(snap->notesContent);
            QVERIFY2(snapshotNotes == "# Study notes",
                     qPrintable(QString("snapshot '%1' notes mismatch: '%2'").arg(QString::fromUtf8(name), snapshotNotes)));
        }
    }
    void loadingTextDoesNotTriggerAnAutosave() {
        auto* w = workspace();
        QSignalSpy spy(w, &MarkdownWorkspace::contentChanged);
        w->setMarkdown("## loaded, not typed");
        QTest::qWait(900);
        QCOMPARE(spy.count(), 0);
    }
    void flushSavesImmediately() {
        auto* w = workspace();
        w->setMarkdown("");
        w->editor()->setFocus();
        typeText(w->editor(), QString::fromUtf8("last edit before quitting"));
        w->flush();                                                                 // what aboutToQuit does
        QCOMPARE(QString::fromStdString(m_app->context().log.notes()), QString("last edit before quitting"));
    }
    void notesSurviveARestartTogetherWithTheSnapshots() {
        auto* w = workspace();
        w->setMarkdown("");
        w->editor()->setFocus();
        typeText(w->editor(), QString::fromUtf8("### Snell's law"));
        QTest::keyClick(w->editor(), Qt::Key_Return);
        typeText(w->editor(), QString::fromUtf8("- $n₁ sin θ₁ = n₂ sin θ₂$"));
        w->flush();
        click(findButton(m_app->notes, "Save"));                                   // the button of the page that is showing
        QVERIFY(QFile::exists(databaseFile()));

        App second(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});                           // a fresh start reading the same SQLite database
        auto* w2 = second.notes->findChild<MarkdownWorkspace*>();
        QCOMPARE(w2->markdown(), QString("### Snell's law\n- $n₁ sin θ₁ = n₂ sin θ₂$"));
        const Snapshot* snap = second.context().log.snapshot("Refraction & TIR");
        QVERIFY(snap && !snap->registers.empty() && !snap->parameters.empty());      // parameters + calculator registers are in the snapshot
        QCOMPARE(QString::fromStdString(snap->notesContent), w2->markdown());
        QVERIFY(!snap->headline.empty());
    }

    void notesLayoutExpandsEditorAndKeepsLongNotesReadable() {
        const QSize originalSize = win().size();
        auto* w = workspace();
        auto* splitter = w->findChild<QSplitter*>(QStringLiteral("markdownSplitter"));
        QVERIFY(w && splitter);

        QStringList sections;
        sections << QStringLiteral("# PHY104 Optics Lab Notebook");
        for (int i = 1; i <= 25; ++i) {
            sections << QStringLiteral("\n## Experiment %1 · Interference & Diffraction").arg(i)
                     << QStringLiteral("### Formula %1").arg(i)
                     << QStringLiteral("- Inline formula: $n_1 \\sin\\theta_1 = n_2 \\sin\\theta_2$ and symbols θ, λ, δ, ω, σ")
                     << QStringLiteral("1. Ordered step %1 with `monospace` note").arg(i)
                     << QStringLiteral("> Measurement note %1: measure from the normal.").arg(i)
                     << QStringLiteral("$$\n\\Delta y = \\frac{\\lambda L}{d}\n$$");
        }
        w->setMarkdown(sections.join(QLatin1Char('\n')));
        w->setMode(MarkdownWorkspace::Split);

        for (const QSize& target : {QSize(ThemeManager::scaled(1280), ThemeManager::scaled(800)),
                                    QSize(ThemeManager::scaled(1024), ThemeManager::scaled(720)),
                                    QSize(ThemeManager::scaled(860), ThemeManager::scaled(680))}) {
            win().resize(target);
            QApplication::processEvents();
            QTRY_VERIFY(w->height() > 260);
            // The editor/preview splitter must claim the workspace's vertical stretch rather than compressing into a short band.
            QVERIFY2(splitter->height() >= (w->height() * 60) / 100,
                     qPrintable(QStringLiteral("splitter height %1 too small for workspace height %2 at %3x%4")
                                    .arg(splitter->height()).arg(w->height()).arg(target.width()).arg(target.height())));
            QVERIFY(w->editor()->isVisible() && w->preview()->isVisible());
            QVERIFY(w->editor()->width() >= ThemeManager::scaled(150));
            QVERIFY(w->preview()->width() >= ThemeManager::scaled(150));
            QVERIFY(w->editor()->height() >= ThemeManager::scaled(95));
            QVERIFY(w->preview()->height() >= ThemeManager::scaled(95));
        }

        // Verify logical 1x sizing of 2x high-DPI LaTeX formula images in preview (prevents formula clipping).
        int checkedImages = 0;
        for (QTextBlock b = w->preview()->document()->begin(); b.isValid(); b = b.next()) {
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                if (!it.fragment().charFormat().isImageFormat()) continue;
                const QTextImageFormat imgFmt = it.fragment().charFormat().toImageFormat();
                if (!imgFmt.name().startsWith(QStringLiteral("latex://"))) continue;
                const QPixmap pix = w->preview()->document()->resource(QTextDocument::ImageResource, QUrl(imgFmt.name())).value<QPixmap>();
                QVERIFY(!pix.isNull());
                const QSizeF logical = pix.deviceIndependentSize();
                QVERIFY(std::fabs(imgFmt.width() - logical.width()) < 0.5);
                QVERIFY(std::fabs(imgFmt.height() - logical.height()) < 0.5);
                ++checkedImages;
            }
        }
        QVERIFY2(checkedImages >= 50, qPrintable(QStringLiteral("expected >= 50 rendered inline + multiline formulas, got %1").arg(checkedImages)));

        win().resize(originalSize);
        QApplication::processEvents();
    }

    void notesModesPreserveScrollAndSplitNeverClips() {
        const QSize originalSize = win().size();
        win().resize(ThemeManager::scaled(1280), ThemeManager::scaled(800));
        auto* w = workspace();
        QVERIFY(w);

        QStringList longLines;
        for (int i = 1; i <= 140; ++i)
            longLines << QStringLiteral("### Section %1\n- Fringe position $y_%1 = \\frac{%1 \\lambda L}{d}$ recorded in run %1.\n").arg(i);
        w->setMarkdown(longLines.join(QLatin1Char('\n')));
        w->setMode(MarkdownWorkspace::Edit);
        QApplication::processEvents();

        QScrollBar* edBar = w->editor()->verticalScrollBar();
        QScrollBar* prBar = w->preview()->verticalScrollBar();
        QTRY_VERIFY(edBar->maximum() > 50);
        edBar->setValue((edBar->maximum() * 65) / 100);
        QApplication::processEvents();
        const double targetRatio = w->scrollRatio();
        QVERIFY2(targetRatio > 0.55 && targetRatio < 0.75, qPrintable(QString::number(targetRatio)));

        // Edit -> Split -> Preview -> Edit preserves scroll progress.
        w->setMode(MarkdownWorkspace::Split);
        QApplication::processEvents();
        QVERIFY(w->editor()->isVisible() && w->preview()->isVisible());
        QTRY_VERIFY(prBar->maximum() > 50);
        QVERIFY(std::fabs(w->scrollRatio() - targetRatio) < 0.12);
        QVERIFY(prBar->value() > (prBar->maximum() * 45) / 100);

        w->setMode(MarkdownWorkspace::Preview);
        QApplication::processEvents();
        QVERIFY(!w->editor()->isVisible() && w->preview()->isVisible());
        QVERIFY(prBar->value() > (prBar->maximum() * 45) / 100);

        w->setMode(MarkdownWorkspace::Edit);
        QApplication::processEvents();
        QVERIFY(w->editor()->isVisible() && !w->preview()->isVisible());
        QVERIFY(edBar->value() > (edBar->maximum() * 45) / 100);

        w->setMode(MarkdownWorkspace::Split);
        win().resize(originalSize);
        QApplication::processEvents();
    }

    void notesKeyboardOpenCloseKeepsLayoutAndAvoidsNestedDelimiters() {
        const QSize originalSize = win().size();
        win().resize(ThemeManager::scaled(1280), ThemeManager::scaled(800));
        auto* w = workspace();
        auto* toggle = m_app->notes->findChild<QToolButton*>(QStringLiteral("notesKeyboard"));
        auto* keyboard = m_app->notes->findChild<ScientificKeyboard*>();
        QVERIFY(w && toggle && keyboard);
        if (toggle->isChecked()) click(toggle);
        w->setMode(MarkdownWorkspace::Split);
        w->setMarkdown(QStringLiteral("# Optics note\n\nWrite formula here: "));
        w->editor()->moveCursor(QTextCursor::End);
        QApplication::processEvents();

        const QRect workspaceBefore = w->geometry();
        const QRect editorBefore = w->editor()->geometry();

        // Open keyboard: inserts $…$ once, keeps editor usable, localizes toggle text.
        click(toggle);
        QApplication::processEvents();
        QVERIFY(keyboard->isVisibleTo(&win()));
        QCOMPARE(toggle->text(), QStringLiteral("⌨ Keyboard · open"));
        QVERIFY(w->editor()->height() >= ThemeManager::scaled(100));
        QCOMPARE(w->markdown(), QStringLiteral("# Optics note\n\nWrite formula here: $$"));
        QVERIFY(w->editor()->isCursorInsideInlineMath());

        // Close via toggle button: restores exact workspace & editor geometry without leftover shift.
        click(toggle);
        QApplication::processEvents();
        QVERIFY(!keyboard->isVisibleTo(&win()));
        QCOMPARE(toggle->text(), QStringLiteral("⌨ Keyboard"));
        // The restored geometry settles with the layout polish after the keyboard hides.
        QTRY_COMPARE_WITH_TIMEOUT(w->geometry(), workspaceBefore, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(w->editor()->geometry(), editorBefore, 2000);
        QVERIFY(w->editor()->hasFocus());

        // Re-open while caret is still inside $…$: must NOT inject duplicate nested $$ delimiters.
        click(toggle);
        QApplication::processEvents();
        QCOMPARE(w->markdown(), QStringLiteral("# Optics note\n\nWrite formula here: $$"));
        click(toggle);
        QApplication::processEvents();
        QTRY_COMPARE_WITH_TIMEOUT(w->geometry(), workspaceBefore, 2000);

        win().resize(originalSize);
        QApplication::processEvents();
    }

    void notesEditableTitleSaveStatusCountsAndAllFormulas() {
        auto* w = workspace();
        QVERIFY(w);
        auto* statsLabel = w->findChild<QLabel*>(QStringLiteral("workspaceStats"));
        auto* savedLabel = w->findChild<QLabel*>(QStringLiteral("workspaceSaved"));
        auto* titleEdit = w->titleEdit();
        auto* panelTitle = m_app->notes->findChild<QLabel*>(QStringLiteral("panelTitle"));
        auto* panelMeta = m_app->notes->findChild<QLabel*>(QStringLiteral("panelMeta"));
        auto* formulaBtn = w->findChild<QToolButton*>(QStringLiteral("markdownFormulaMenu"));
        QVERIFY(statsLabel && savedLabel && titleEdit && panelTitle && panelMeta && formulaBtn && formulaBtn->menu());

        // 1. Empty-note prompt & 0-line / 0-word / 0-char count accuracy.
        w->setMarkdown(QString());
        w->setMode(MarkdownWorkspace::Preview);
        QApplication::processEvents();
        QVERIFY(!w->preview()->placeholderText().isEmpty());
        QVERIFY(w->preview()->toPlainText().isEmpty());
        QCOMPARE(statsLabel->text(), QStringLiteral("0 words · 0 characters · 0 lines"));

        // 2. Accurate word/character/line counts + clear Unsaved -> Saved status transition.
        w->setMode(MarkdownWorkspace::Split);
        w->editor()->setFocus();
        typeText(w->editor(), QStringLiteral("# Snell\n- law"));
        QApplication::processEvents();
        QVERIFY(w->hasUnsavedChanges());
        QCOMPARE(savedLabel->text(), QStringLiteral("Unsaved changes"));
        QCOMPARE(panelMeta->text(), QStringLiteral("UNSAVED CHANGES"));
        QTRY_COMPARE_WITH_TIMEOUT(statsLabel->text(), QStringLiteral("2 words · 13 characters · 2 lines"), 1000);
        w->flush();
        QVERIFY(!w->hasUnsavedChanges());
        QVERIFY(savedLabel->text().startsWith(QStringLiteral("Saved ")));

        // 3. Editable note title updates panel header, persists across restart, and resets cleanly when cleared.
        titleEdit->setFocus();
        titleEdit->setText(QStringLiteral("Prism Lab Run 4"));
        emit titleEdit->textEdited(titleEdit->text());
        QVERIFY(w->hasUnsavedChanges());
        w->flush();
        QCOMPARE(panelTitle->text(), QStringLiteral("Prism Lab Run 4"));
        {
            App reopened(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});
            auto* w2 = reopened.notes->findChild<MarkdownWorkspace*>();
            QVERIFY(w2);
            QCOMPARE(w2->noteTitle(), QStringLiteral("Prism Lab Run 4"));
            QCOMPARE(reopened.notes->findChild<QLabel*>(QStringLiteral("panelTitle"))->text(),
                     QStringLiteral("Prism Lab Run 4"));
        }
        titleEdit->clear();
        emit titleEdit->textEdited(QString());
        w->flush();
        QCOMPARE(panelTitle->text(), QStringLiteral("Session notes"));

        // 4. All quick formula templates + all 62 shipped course formulas across 7 chapters, inserted at cursor.
        int directFormulaCount = 0;
        int chapterSubmenuCount = 0;
        int chapterFormulaCount = 0;
        QAction* singleSlitQuick = nullptr;
        QAction* courseFormulaAction = nullptr;
        for (QAction* act : formulaBtn->menu()->actions()) {
            if (QMenu* sub = act->menu()) {
                ++chapterSubmenuCount;
                chapterFormulaCount += sub->actions().size();
                if (!courseFormulaAction && !sub->actions().isEmpty()) courseFormulaAction = sub->actions().front();
            } else {
                ++directFormulaCount;
                if (act->text() == QStringLiteral("Single slit")) singleSlitQuick = act;
            }
        }
        QVERIFY2(directFormulaCount >= 12, qPrintable(QString::number(directFormulaCount)));
        QCOMPARE(chapterSubmenuCount, 7);
        QCOMPARE(chapterFormulaCount, 62);
        QVERIFY(singleSlitQuick && courseFormulaAction);

        // Cursor-aware insertion: inline on non-empty bullet line vs section block on empty line.
        w->setMarkdown(QStringLiteral("- Given: "));
        w->editor()->moveCursor(QTextCursor::End);
        singleSlitQuick->trigger();
        QCOMPARE(w->markdown(), QStringLiteral("- Given: $a \\sin\\theta = m\\lambda$"));

        w->setMarkdown(QString());
        courseFormulaAction->trigger();
        QVERIFY(w->markdown().startsWith(QStringLiteral("### ")));
        QVERIFY(w->markdown().contains(QLatin1Char('$')));
        w->flush();
    }


    // ------------------------------------------------------------------ the six screens of the second Figma batch
    void newScreensShowTheNumbersOfTheDesign() {
        goTo(m_app->grating);
        click(findControl(m_app->grating, "resetParameters"));
        struct Case { QWidget* page; const char* big; };
        const Case cases[] = {{m_app->newton, "1.5492 mm"}, {m_app->thinFilm, "1.0000"}, {m_app->grating, "+17.4576°"},
                              {m_app->singleSlit, "0.2865°"}, {m_app->polarization, "12.5000 W/m²"},
                              {m_app->brewster, "56.3099°"}, {m_app->michelson, "+2.3704"}};
        for (const Case& c : cases) {
            goTo(c.page);
            QTRY_COMPARE_WITH_TIMEOUT(bigValue(c.page, 0), QString::fromUtf8(c.big), 1500);
        }
        goTo(m_app->grating);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->grating, 1), QString("7 orders"), 1500);
        goTo(m_app->singleSlit);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->singleSlit, 1), QString("10.0001 mm"), 1500);
        goTo(m_app->newton);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->newton, 1), QString("3.0984 mm"), 1500);
    }
    void refractionRayDragKeepsArabicRtlControlsInSync() {
        chooseLanguage(UiLanguage::Arabic);
        goTo(m_app->refraction);
        auto* page = m_app->refraction;
        click(findControl(page, "resetParameters"));

        auto thetaControls = [page]() {
            UnitField* field = nullptr;
            QSlider* slider = nullptr;
            for (UnitField* candidate : page->findChildren<UnitField*>()) {
                QSlider* candidateSlider = candidate->slider();
                if (candidateSlider && candidateSlider->maximum() == 8990) {
                    field = candidate;
                    slider = candidateSlider;
                    break;
                }
            }
            return std::pair{field, slider};
        };
        const auto dragIncidentRay = [](QWidget* canvas, QPointF pivot, double rayLength, double startAngle, double targetAngle) {
            const auto pointAt = [pivot, rayLength](double angleDegrees) {
                const double radians = angleDegrees * std::numbers::pi / 180.0;
                return (pivot + QPointF(-std::sin(radians), -std::cos(radians)) * rayLength).toPoint();
            };
            const QPoint press = pointAt(startAngle);
            const QPoint target = pointAt(targetAngle);
            QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, press);
            QTest::mouseMove(canvas, target);
            QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, target);
            QApplication::processEvents();
        };

        auto* refractionCanvas = page->findChild<RefractionCanvas*>();
        QVERIFY(refractionCanvas);
        QCOMPARE(refractionCanvas->layoutDirection(), Qt::RightToLeft);
        const auto [thetaField, thetaSlider] = thetaControls();
        QVERIFY(thetaField && thetaSlider);
        QCOMPARE(thetaField->value(), 30.0);
        const QPointF refractionPivot(refractionCanvas->width() / 2.0 + 10.0,
                                      refractionCanvas->height() * 0.47 * 0.52);
        const double refractionLength = std::min(82.0, refractionCanvas->height() * 0.47 * 0.46);
        dragIncidentRay(refractionCanvas, refractionPivot, refractionLength * 0.85, 30.0, 40.0);
        QVERIFY2(std::fabs(thetaField->value() - 40.0) < 1.0,
                 qPrintable(QStringLiteral("Arabic Refraction drag did not update θ₁: ") + thetaField->text()));
        QCOMPARE(thetaSlider->value(), qRound(thetaField->value() * 100.0));

        auto* modes = page->findChild<ModeTabs*>();
        QVERIFY(modes);
        modes->setCurrent(1, true);
        QApplication::processEvents();
        auto* tirCanvas = page->findChild<TirCanvas*>();
        QVERIFY(tirCanvas);
        QCOMPARE(tirCanvas->layoutDirection(), Qt::RightToLeft);
        QTRY_COMPARE_WITH_TIMEOUT(thetaField->value(), 50.0, 1000);
        const QPointF tirPivot(tirCanvas->width() / 2.0 - 6.0, tirCanvas->height() * 0.58);
        const double tirLength = std::min(tirCanvas->height() * 0.50, tirCanvas->width() * 0.34);
        dragIncidentRay(tirCanvas, tirPivot, tirLength * 0.85, 50.0, 35.0);
        QVERIFY2(std::fabs(thetaField->value() - 35.0) < 1.0,
                 qPrintable(QStringLiteral("Arabic TIR drag did not update θ₁: ") + thetaField->text()));
        QCOMPARE(thetaSlider->value(), qRound(thetaField->value() * 100.0));
        chooseLanguage(UiLanguage::English);
    }

    void malusDiagramUsesItsCompactViewportWithoutClipping() {
        win().resize(1080, 720);
        goTo(m_app->polarization);

        auto* responsiveTabs = m_app->polarization->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        auto* canvas = m_app->polarization->findChild<PolarizationCanvas*>();
        QVERIFY(responsiveTabs && canvas);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->isVisibleTo(&win()), 1500);
        QCOMPARE(responsiveTabs->tabText(1), QStringLiteral("Diagram"));
        responsiveTabs->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisibleTo(&win()) && canvas->width() > 300 && canvas->height() > 300, 1500);

        QWidget* centerColumn = responsiveTabs->widget(1);
        Panel* diagramPanel = nullptr;
        Panel* chartPanel = nullptr;
        for (Panel* panel : m_app->polarization->findChildren<Panel*>()) {
            if (panel->findChild<PolarizationCanvas*>()) diagramPanel = panel;
            if (panel->findChild<LineChart*>()) chartPanel = panel;
        }
        QVERIFY(centerColumn && diagramPanel && chartPanel);
        // The chart strip moved to Graphing Tools ("Send to graph"): hidden here so the
        // diagram owns the whole compact center column instead of sharing it.
        QVERIFY(!chartPanel->isVisibleTo(&win()));
        const QRect diagramBounds(diagramPanel->mapTo(centerColumn, QPoint(0, 0)), diagramPanel->size());
        QVERIFY(centerColumn->rect().contains(diagramBounds));
        QVERIFY(diagramPanel->width() > 300 && diagramPanel->height() > 300);

        QImage rendered(canvas->size(), QImage::Format_ARGB32_Premultiplied);
        rendered.fill(Qt::transparent);
        canvas->render(&rendered);
        const QColor sage = ThemeManager::instance().theme().sage;
        int top = rendered.height();
        int bottom = -1;
        int sagePixels = 0;
        for (int y = 0; y < rendered.height(); ++y) {
            for (int x = 0; x < rendered.width(); ++x) {
                const QColor pixel = rendered.pixelColor(x, y);
                if (std::abs(pixel.red() - sage.red()) > 24 ||
                    std::abs(pixel.green() - sage.green()) > 24 ||
                    std::abs(pixel.blue() - sage.blue()) > 24)
                    continue;
                top = std::min(top, y);
                bottom = std::max(bottom, y);
                ++sagePixels;
            }
        }
        QVERIFY(sagePixels > 100);
        const int verticalArtwork = bottom - top + 1;
        QVERIFY2(top > 20 && bottom < rendered.height() - 20,
                 qPrintable(QStringLiteral("the enlarged polarizer artwork must retain clear space at both canvas edges "
                                           "(top=%1 bottom=%2 height=%3 sagePixels=%4 canvas=%5x%6)")
                                .arg(top).arg(bottom).arg(rendered.height()).arg(sagePixels)
                                .arg(canvas->width()).arg(canvas->height())));
        QVERIFY2(verticalArtwork >= rendered.height() * 0.32,
                 qPrintable(QStringLiteral("the Malus axes use only %1 px of a %2 px canvas")
                                .arg(verticalArtwork).arg(rendered.height())));
    }

    void malusPagePolarizerAxesCanBeDragged() {
        goTo(m_app->polarization);
        click(findControl(m_app->polarization, "resetParameters"));
        auto* canvas = m_app->polarization->findChild<PolarizationCanvas*>();
        auto* middle = m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::polarMiddleAngle));
        auto* analyzer = m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::relativeAngle));
        QVERIFY(canvas && middle && analyzer);

        const double halfLength = std::clamp(std::min(canvas->height() * 0.27, canvas->width() * 0.16), 32.0, 100.0);
        const auto axisPoint = [canvas, halfLength](double centerFraction, double angleDegrees) {
            const QPointF center(canvas->width() * centerFraction, canvas->height() * 0.50);
            const double radians = angleDegrees * std::numbers::pi / 180.0;
            const QPointF axis(std::sin(radians), std::cos(radians));
            return (center + axis * halfLength * 0.75).toPoint();
        };
        const QImage renderBeforeMiddleDrag = canvas->grab().toImage();
        const QPoint middlePress = axisPoint(0.50, middle->value());
        const QPoint middleTarget = axisPoint(0.50, 25.0);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, middlePress);
        QTest::mouseMove(canvas, middleTarget);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, middleTarget);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(middle->value() - 25.0) < 0.6, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() != renderBeforeMiddleDrag, 1500);

        const QImage renderBeforeAnalyzerDrag = canvas->grab().toImage();
        const QPoint analyzerPress = axisPoint(0.78, analyzer->value());
        const QPoint analyzerTarget = axisPoint(0.78, 40.0);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, analyzerPress);
        QTest::mouseMove(canvas, analyzerTarget);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, analyzerTarget);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(analyzer->value() - 40.0) < 0.6, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() != renderBeforeAnalyzerDrag, 1500);
        QVERIFY(!m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::polarIncidenceAngle)));
    }

    void brewsterPageRayCanBeDraggedWithTheMouse() {
        goTo(m_app->brewster);
        auto* canvas = m_app->brewster->findChild<PolarizationCanvas*>();
        auto* incidence = m_app->brewster->findChild<UnitField*>(QString::fromLatin1(FieldIds::polarIncidenceAngle));
        QVERIFY(canvas && incidence);
        QVERIFY(incidence->isVisibleTo(&win()));
        QVERIFY(canvas->accessibleDescription().contains(QStringLiteral("Drag the incident or reflected ray")));
        QVERIFY(!m_app->brewster->findChild<UnitField*>(QString::fromLatin1(FieldIds::incidentIntensity)));
        QVERIFY(!m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::polarIncidenceAngle)));
        const double beforeReflectance = bigValue(m_app->brewster, 1).toDouble();
        QVERIFY(std::fabs(incidence->value() - 56.31) < 0.02);

        const QPointF pivot(canvas->width() / 2.0, canvas->height() * 0.42);
        const double rayLength = std::min(canvas->height() * 0.30, 110.0) * 0.75;
        const auto incidentPoint = [&](double angleDegrees) {
            const double radians = angleDegrees * std::numbers::pi / 180.0;
            return (pivot + QPointF(-std::sin(radians), -std::cos(radians)) * rayLength).toPoint();
        };
        const QPoint press = incidentPoint(incidence->value());
        const QPoint target = incidentPoint(35.0);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, press);
        QTest::mouseMove(canvas, target);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, target);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(incidence->value() - 35.0) < 0.6, 1000);
        QVERIFY(std::fabs(bigValue(m_app->brewster, 1).toDouble() - beforeReflectance) > 1e-4);
        QCOMPARE(bigValue(m_app->brewster), QStringLiteral("56.3099°"));
        const int runs = m_app->context().log.savedCalculations();
        click(findControl(m_app->brewster, "calculate"));
        QCOMPARE(m_app->context().log.savedCalculations(), runs + 1);
        const QString description = QString::fromStdString(m_app->context().log.runs().back().description);
        QVERIFY(description.contains(QStringLiteral("θᵢ")) && description.contains(QStringLiteral("n₁")));
        QVERIFY(!description.contains(QStringLiteral("Iᵢₙ")));
    }

    void brewsterPageMatchedIndicesHaveNoUniqueAngle() {
        goTo(m_app->brewster);
        click(findControl(m_app->brewster, "resetParameters"));
        auto* n2 = m_app->brewster->findChild<UnitField*>(QString::fromLatin1(FieldIds::refractiveIndex2));
        auto* canvas = m_app->brewster->findChild<PolarizationCanvas*>();
        QVERIFY(n2 && canvas);
        typeInto(n2, "1.0");
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->brewster), QStringLiteral("not unique"), 1500);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->brewster, 1), QStringLiteral("0.0000"), 1500);
        QVERIFY(allLabelTexts(m_app->brewster).contains(QStringLiteral("MATCHED MEDIA / NO INTERFACE")));
        QVERIFY(canvas->toolTip().contains(QStringLiteral("Matched indices give zero reflection")));
        click(findControl(m_app->brewster, "resetParameters"));
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->brewster), QStringLiteral("56.3099°"), 1500);
    }

    void secondTabsAndDropdownsDriveTheDiagram() {
        const auto waitForBigValue = [](QWidget* page, const QString& expected, int timeoutMs = 1500) {
            QElapsedTimer timer;
            timer.start();
            do {
                QApplication::processEvents();
                if (bigValue(page) == expected) return true;
                QTest::qWait(10);
            } while (timer.elapsed() < timeoutMs);
            return bigValue(page) == expected;
        };
        // --- thin film: the Transmission tab flips to the complementary intensity and re-captions both panels
        goTo(m_app->thinFilm);
        QVERIFY2(bigValue(m_app->thinFilm) == QString("1.0000"),
                 qPrintable(QStringLiteral("thin-film reflection result: ") + bigValue(m_app->thinFilm)));
        click(modeTab(m_app->thinFilm, "Transmission"));
        QVERIFY2(bigValue(m_app->thinFilm) == QString("0.0000"),
                 qPrintable(QStringLiteral("thin-film transmission result: ") + bigValue(m_app->thinFilm)));
        QVERIFY2(allLabelTexts(m_app->thinFilm).contains("Film layers / transmitted beam"), "diagram title did not follow the tab");
        // The chart panel is hidden now (its chart lives in Graphing Tools), so its title is
        // read straight from the panel instead of the visible-labels sweep.
        Panel* thinFilmChartPanel = nullptr;
        for (Panel* panel : m_app->thinFilm->findChildren<Panel*>())
            if (panel->findChild<LineChart*>()) thinFilmChartPanel = panel;
        QVERIFY(thinFilmChartPanel);
        auto* thinFilmChartTitle = thinFilmChartPanel->findChild<QLabel*>(QStringLiteral("panelTitle"));
        QVERIFY(thinFilmChartTitle);
        QCOMPARE(thinFilmChartTitle->text(), QStringLiteral("Transmitted intensity vs thickness"));
        click(modeTab(m_app->thinFilm, "Reflection"));
        QVERIFY2(bigValue(m_app->thinFilm) == QString("1.0000"),
                 qPrintable(QStringLiteral("thin-film reflection after switching back: ") + bigValue(m_app->thinFilm)));
        QVERIFY(allLabelTexts(m_app->thinFilm).contains("Film layers / two reflected rays"));

        // --- Michelson uses the same Controls / Diagram / Results order as every experiment.
        win().resize(1280, 720);
        goTo(m_app->michelson);
        Panel* controlsPanel = nullptr;
        Panel* resultPanel = nullptr;
        for (Panel* panel : m_app->michelson->findChildren<Panel*>()) {
            if (panel->property("experimentControlsPanel").toBool()) controlsPanel = panel;
            if (panel->property("experimentResultsPanel").toBool()) resultPanel = panel;
        }
        QVERIFY(controlsPanel && resultPanel);
        QTRY_VERIFY_WITH_TIMEOUT(controlsPanel->isVisibleTo(&win()) && resultPanel->isVisibleTo(&win()), 1000);
        QVERIFY(controlsPanel->mapTo(m_app->michelson, QPoint(0, 0)).x()
                < resultPanel->mapTo(m_app->michelson, QPoint(0, 0)).x());
        auto* responsiveTabs = m_app->michelson->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        QVERIFY(responsiveTabs);
        QVERIFY(!responsiveTabs->isVisibleTo(&win()));  // 1280 px window retains the three-column layout
        win().resize(900, 720);  // MainWindow may clamp to its configured minimum; assert the page crosses the breakpoint.
        QTRY_VERIFY_WITH_TIMEOUT(m_app->michelson->width() < ThemeManager::scaled(1000), 1000);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->isVisibleTo(&win()), 1000);
        QCOMPARE(responsiveTabs->tabText(0), QStringLiteral("Controls"));
        QCOMPARE(responsiveTabs->tabText(1), QStringLiteral("Diagram"));
        QCOMPARE(responsiveTabs->tabText(2), QStringLiteral("Results"));
        QVERIFY(responsiveTabs->widget(0)->isAncestorOf(controlsPanel));
        QVERIFY(responsiveTabs->widget(1)->isAncestorOf(m_app->michelson->findChild<MichelsonCanvas*>(QStringLiteral("michelsonCanvas"))));
        QVERIFY(responsiveTabs->widget(2)->isAncestorOf(resultPanel));
        win().resize(1280, 720);
        QTRY_VERIFY_WITH_TIMEOUT(!responsiveTabs->isVisibleTo(&win()), 1000);
        QTRY_VERIFY_WITH_TIMEOUT(controlsPanel->isVisibleTo(&win()) && resultPanel->isVisibleTo(&win()), 1000);

        // --- Michelson: wavelength/count controls, coarse scan, splitter brightness and travel solving
        goTo(m_app->michelson);
        click(findControl(m_app->michelson, "resetParameters"));
        UnitField* michelsonLambda = m_app->michelson->findChild<UnitField*>(QStringLiteral("lambda"));
        auto* wavelengthSlider = m_app->michelson->findChild<QSlider*>(QStringLiteral("michelsonWavelengthSlider"));
        QVERIFY(michelsonLambda && wavelengthSlider);
        QVERIFY(!michelsonLambda->hasSlider()); // this page uses a separate 0.1 nm slider
        QCOMPARE(wavelengthSlider->minimum(), 4000);
        QCOMPARE(wavelengthSlider->maximum(), 7000);
        QCOMPARE(wavelengthSlider->singleStep(), 1);
        QVERIFY2(bigValue(m_app->michelson) == QString("+2.3704"),
                 qPrintable(QStringLiteral("Michelson displacement result: ") + bigValue(m_app->michelson)));

        click(modeTab(m_app->michelson, "Fringes"));
        QVERIFY2(bigValue(m_app->michelson) == QString("316.4000 nm"),
                 qPrintable(QStringLiteral("Michelson fringe spacing: ") + bigValue(m_app->michelson)));
        QVERIFY2(bigValue(m_app->michelson, 1) == QString("31.6056 fringes"),
                 qPrintable(QStringLiteral("Michelson fringe count: ") + bigValue(m_app->michelson, 1)));
        QVERIFY2(allLabelTexts(m_app->michelson).contains("Optical bench / fringe pattern"), "bench title did not follow the tab");
        auto* chart = m_app->michelson->findChild<LineChart*>();
        QVERIFY(chart);
        QCOMPARE(chart->xAxisMinimum(), -5.0);
        QCOMPARE(chart->xAxisMaximum(), 5.0);
        QVERIFY(!chart->series().isEmpty());
        const QList<QPointF> balancedCurve = chart->series().front().points;

        // The splitter's reflected fraction controls peak brightness, not the normalized curve.
        auto* splitter = m_app->michelson->findChild<QSlider*>(QStringLiteral("michelsonSplitterSlider"));
        QVERIFY(splitter);
        QCOMPARE(splitter->value(), 50);
        splitter->setValue(60);
        QTRY_VERIFY_WITH_TIMEOUT(allLabelTexts(m_app->michelson).join(QStringLiteral(" ")).contains("peak brightness 0.9600 I₀"), 1500);
        QCOMPARE(bigValue(m_app->michelson), QString("316.4000 nm"));
        QCOMPARE(bigValue(m_app->michelson, 1), QString("31.6056 fringes"));
        QVERIFY(!chart->series().isEmpty());
        const QList<QPointF> unbalancedCurve = chart->series().front().points;
        QCOMPARE(unbalancedCurve.size(), balancedCurve.size());
        for (qsizetype i = 0; i < balancedCurve.size(); ++i) {
            QVERIFY(std::fabs(unbalancedCurve[i].x() - balancedCurve[i].x()) < 1e-12);
            QVERIFY(std::fabs(unbalancedCurve[i].y() - balancedCurve[i].y()) < 1e-12);
        }

        // M2 drive dropdown still selects the piezo view.
        chooseItem(comboWith(m_app->michelson, "Piezo actuator"), 1);
        QTRY_VERIFY_WITH_TIMEOUT(allLabelTexts(m_app->michelson).contains("Optical bench / piezo scan of M2"), 1500);
        click(modeTab(m_app->michelson, "Shift"));
        QVERIFY2(bigValue(m_app->michelson) == QString("+2.3704"),
                 qPrintable(QStringLiteral("Michelson displacement after switching tabs: ") + bigValue(m_app->michelson)));
        QCOMPARE(chart->xAxisMinimum(), -5.1);
        QCOMPARE(chart->xAxisMaximum(), 5.1);

        // Coarse position and fine trim combine to the ±5.1 µm allowed stage.
        auto* coarseSlider = m_app->michelson->findChild<QSlider*>(QStringLiteral("michelsonCoarseMirrorSlider"));
        auto* fineSlider = m_app->michelson->findChild<QSlider*>(QStringLiteral("michelsonFineMirrorSlider"));
        QVERIFY(coarseSlider && fineSlider);
        QCOMPARE(coarseSlider->minimum(), -5000);
        QCOMPARE(coarseSlider->maximum(), 5000);
        QCOMPARE(fineSlider->minimum(), -1000);
        QCOMPARE(fineSlider->maximum(), 1000);
        coarseSlider->setValue(5000);
        fineSlider->setValue(1000);
        QTRY_VERIFY_WITH_TIMEOUT(m_app->michelson->findChild<UnitField*>(QStringLiteral("dx"))->value() == 5.1, 1500);
        QCOMPARE(chart->xAxisMinimum(), -5.1);
        QCOMPARE(chart->xAxisMaximum(), 5.1);

        // Reset retains the original default display. At d = 0.75 µm, Δ = 1.50 µm; setting Lc to
        // that exact boundary must flatten both the displayed intensity and every chart sample to 50%.
        click(findControl(m_app->michelson, "resetParameters"));
        QVERIFY2(bigValue(m_app->michelson) == QString("+2.3704"),
                 qPrintable(QStringLiteral("Michelson displacement after reset: ") + bigValue(m_app->michelson)));
        QToolButton* advanced = nullptr;
        for (QToolButton* foldout : m_app->michelson->findChildren<QToolButton*>("experimentFoldout"))
            if (foldout->text() == QStringLiteral("Advanced settings")) { advanced = foldout; break; }
        QVERIFY(advanced);
        if (!advanced->isChecked()) click(advanced);
        UnitField* coherence = m_app->michelson->findChild<UnitField*>(QStringLiteral("cohLengthMichelson"));
        QVERIFY(coherence);
        typeInto(coherence, "1.5");
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->michelson, 1), QString("0.5000"), 1500);
        // The status line lives in the window status bar (BasePage::setStatusInfo feeds
        // MainWindow::refreshStatus), not on the page itself, so search the whole window.
        QVERIFY(allLabelTexts(&m_app->window()).join(QStringLiteral(" ")).contains("Low coherence"));
        const auto cutoffCurve = chart->series().front().points;
        for (const QPointF& point : cutoffCurve)
            if (std::fabs(point.x()) >= 0.75 - 1e-12)
                QVERIFY(std::fabs(point.y() - 0.5) < 1e-12);

        // Restore the no-cutoff (Lc = 0) default before starting a wavelength run.
        click(findControl(m_app->michelson, "resetParameters"));

        // A wavelength run starts from the zero-reference preset; N is entered from the observed cycles.
        auto* measureWavelength = m_app->michelson->findChild<QPushButton*>(QStringLiteral("measureMichelsonWavelength"));
        QVERIFY(measureWavelength && measureWavelength->isVisibleTo(&win()));
        click(measureWavelength);
        QCOMPARE(m_app->michelson->findChild<ModeTabs*>()->current(), 2);
        auto* solveFor = comboWith(m_app->michelson, "Laser wavelength λ");
        auto* fringeCount = m_app->michelson->findChild<UnitField*>(QStringLiteral("michelsonFringeCount"));
        QVERIFY(solveFor && fringeCount);
        typeInto(fringeCount, "5");
        coarseSlider->setValue(1250); // s = 1.25 µm from the zero reference
        QVERIFY2(waitForBigValue(m_app->michelson, QString("500.0000 nm")),
                 qPrintable(QStringLiteral("Michelson wavelength solve actual=%1, travel=%2")
                                .arg(bigValue(m_app->michelson),
                                     m_app->michelson->findChild<QLabel*>(QStringLiteral("michelsonCounterReadout"))->text())));
        auto* counterReadout = m_app->michelson->findChild<QLabel*>(QStringLiteral("michelsonCounterReadout"));
        QVERIFY2(allLabelTexts(m_app->michelson).join(QStringLiteral(" ")).contains("Accumulated travel s = 1.2500 µm"),
                 qPrintable(QStringLiteral("counter readout visible=%1 text=%2")
                                .arg(counterReadout ? counterReadout->isVisibleTo(&win()) : false)
                                .arg(counterReadout ? counterReadout->text() : QStringLiteral("<missing>"))));

        // Reversal still adds travel but makes λ recovery invalid; N and travel solves use the full accumulated path.
        coarseSlider->setValue(1000); // reverse 0.25 µm; accumulated s = 1.50 µm
        QTRY_VERIFY_WITH_TIMEOUT(fringeCount->hasError(), 1500);
        chooseItem(solveFor, 1);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->michelson), QString("6.0000 fringes"), 1500);
        chooseItem(solveFor, 2);
        typeInto(fringeCount, "5");
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->michelson), QString("1.2500 µm"), 1500);

        // --- Michelson: dragging the M1 mirror in wavelength mode updates the position controls ---
        click(findControl(m_app->michelson, "resetParameters"));
        auto* canvas = m_app->michelson->findChild<MichelsonCanvas*>(QStringLiteral("michelsonCanvas"));
        QVERIFY2(canvas, "Michelson canvas not found");
        click(measureWavelength);   // the page-owned button carries an objectName, not a controlId
        auto* mirrorSlider = m_app->michelson->findChild<QSlider*>(QStringLiteral("michelsonCoarseMirrorSlider"));
        QVERIFY(mirrorSlider);
        const QPointF m1CenterBeforeDrag = canvas->movableMirrorCenter();
        const QImage benchBeforeDrag = canvas->grab().toImage();
        const QPoint m1Press = m1CenterBeforeDrag.toPoint();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, m1Press);
        QTest::mouseMove(canvas, m1Press + QPoint(0, -10));
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, m1Press + QPoint(0, -10));
        QTRY_VERIFY_WITH_TIMEOUT(mirrorSlider->value() == 1000, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->movableMirrorCenter().y() < m1CenterBeforeDrag.y() - 1.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() != benchBeforeDrag, 1500); // M1, its arm rays and guide follow the moved mirror.
        QVERIFY2(allLabelTexts(m_app->michelson).contains("Michelson setup / virtual images M1′ and M2"),
                 "wavelength-mode setup title was not shown");

        // --- Newton's rings: the viewing-mode dropdown now reaches the physics and the diagram
        goTo(m_app->newton);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->newton) == QString("1.5492 mm"), 1500);
        chooseItem(comboWith(m_app->newton, "Transmitted light"), 1);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->newton) == QString("1.6432 mm"), 1500);
        QVERIFY(allLabelTexts(m_app->newton).contains("Lens on plate / transmitted rings"));
        chooseItem(comboWith(m_app->newton, "Reflected light"), 0);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->newton) == QString("1.5492 mm"), 1500);

        // --- the ring pattern is drawn in the selected wavelength, and follows the field
        {
            auto* pattern = m_app->newton->findChild<NewtonRingsPanelWidget*>(QStringLiteral("newtonRingsPanel"));
            QVERIFY(pattern);
            // Only the ring field inside the lower panel is sampled: the rest of the panel carries
            // the amber selected-ring ellipse and labels, and amber is red-heavy, so including it
            // would let the test pass whatever colour the rings were. The amber ellipse also crosses
            // the field, and in a dark theme its red channel beats even the green ink's, so compare
            // counts of pixels whose dominant channel leads by a wide margin with the other channels
            // low (the ink's shape) rather than raw channel maxima: a green line leaves
            // green-dominant pixels, a red one red-dominant, and amber never qualifies either way.
            // That still proves the wavelength reaches the paint code.
            const auto dominantCount = [pattern](int channel) {
                QImage shot(pattern->size(), QImage::Format_ARGB32_Premultiplied);
                shot.fill(Qt::transparent);
                pattern->render(&shot);
                const QRectF field = pattern->ringFieldRect();
                const QPointF center = field.center();
                const double radius = field.width() / 2.0 - 2.0;
                int count = 0;
                for (int y = qRound(field.top()); y <= qRound(field.bottom()) && y < shot.height(); ++y)
                    for (int x = qRound(field.left()); x <= qRound(field.right()) && x < shot.width(); ++x) {
                        const double dx = x + 0.5 - center.x(), dy = y + 0.5 - center.y();
                        if (dx * dx + dy * dy > radius * radius) continue;
                        const QColor c = shot.pixelColor(x, y);
                        const int v[3] = {c.red(), c.green(), c.blue()};
                        const int other1 = v[(channel + 1) % 3], other2 = v[(channel + 2) % 3];
                        if (v[channel] >= 80 && v[channel] > other1 + 30 && v[channel] > other2 + 30
                            && other1 < 90 && other2 < 90)
                            ++count;
                    }
                return count;
            };
            UnitField* lambda = nullptr;                       // the page's first field is the wavelength
            for (UnitField* field : m_app->newton->findChildren<UnitField*>())
                if (field->text().toDouble() == 600.0) { lambda = field; break; }
            QVERIFY(lambda);
            typeInto(lambda, "550");
            QTRY_VERIFY_WITH_TIMEOUT(dominantCount(1) > 0, 1500);   // green
            typeInto(lambda, "650");
            QTRY_VERIFY_WITH_TIMEOUT(dominantCount(0) > 0, 1500);   // red
            // 750 nm is the case the raw observer fit gets wrong: it collapses to green there. The canvas must
            // keep the hue red all the way to the end of the slider.
            typeInto(lambda, "750");
            QTRY_VERIFY_WITH_TIMEOUT(dominantCount(0) > 0, 1500);
        }
    }
    void michelsonDiagramDrawsLaserSourceBox() {
        goTo(m_app->michelson);
        click(findControl(m_app->michelson, "resetParameters"));
        auto* canvas = m_app->michelson->findChild<MichelsonCanvas*>();
        QVERIFY(canvas);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisibleTo(m_app->michelson) && canvas->width() > 260 && canvas->height() > 180, 1500);

        QImage shot(canvas->size(), QImage::Format_ARGB32_Premultiplied);
        shot.fill(Qt::transparent);
        canvas->render(&shot);

        // The splitter sits at 38% of the bench height; the laser box (44x26) is centred
        // on that axis at the left edge, filled with the card colour like the Double-Slit
        // and Single-Slit source boxes. Count card-coloured pixels inside the box rect:
        // the border, diode dot and LASER caption leave most of the interior card-filled,
        // while the same rect without the box would show the canvas background instead.
        const int splitterY = qRound(shot.height() * 0.38);
        const QRect boxRect(8, splitterY - 13, 44, 26);
        const QColor card = ThemeManager::instance().theme().card;
        int cardPixels = 0;
        for (int y = boxRect.top(); y < boxRect.bottom(); ++y) {
            for (int x = boxRect.left(); x < boxRect.right(); ++x) {
                if (shot.pixelColor(x, y) == card) ++cardPixels;
            }
        }
        QVERIFY2(cardPixels > 400,
                 qPrintable(QStringLiteral("laser box interior is not card-filled (%1 card pixels)").arg(cardPixels)));
    }

    void michelsonCircularFringePatternScalesAndFollowsWavelength() {
        goTo(m_app->michelson);
        click(findControl(m_app->michelson, "resetParameters"));
        auto* pattern = m_app->michelson->findChild<MichelsonFringePatternWidget*>(QStringLiteral("michelsonFringePattern"));
        QVERIFY2(pattern, "Michelson fringe-pattern display was not created");
        QTRY_VERIFY_WITH_TIMEOUT(pattern->isVisibleTo(&win()) && pattern->width() > 260 && pattern->height() > 180, 1500);
        const QRectF fieldRect = pattern->fringeFieldRect();
        QVERIFY(fieldRect.width() > 120.0 && fieldRect.height() > 120.0);
        QVERIFY(fieldRect.height() <= pattern->height());
        QVERIFY(pattern->rect().contains(fieldRect.toAlignedRect()));

        const auto fields = m_app->michelson->findChildren<UnitField*>();
        QVERIFY(!fields.isEmpty());
        UnitField* wavelength = fields.front();
        QCOMPARE(wavelength->value(), 632.8);

        struct FringeSample {
            int strongestRed = 0;
            int strongestGreen = 0;
            int strongestBlue = 0;
            QRect chromaticBounds;
            int chromaticPixels = 0;
        };
        const auto renderFringeField = [pattern](int targetChannel) {
            FringeSample sample;
            QImage shot(pattern->size(), QImage::Format_ARGB32_Premultiplied);
            shot.fill(Qt::transparent);
            pattern->render(&shot);
            const QRectF field = pattern->fringeFieldRect();
            const QRect pixels = field.toAlignedRect().intersected(shot.rect());
            const QPointF center = field.center();
            const double radius = field.width() / 2.0 - 2.0;   // ignore the neutral outline
            int left = shot.width(), top = shot.height(), right = -1, bottom = -1;
            for (int y = pixels.top(); y <= pixels.bottom(); ++y) {
                for (int x = pixels.left(); x <= pixels.right(); ++x) {
                    const double dx = x + 0.5 - center.x(), dy = y + 0.5 - center.y();
                    if (dx * dx + dy * dy > radius * radius) continue;
                    const QColor color = shot.pixelColor(x, y);
                    sample.strongestRed = std::max(sample.strongestRed, color.red());
                    sample.strongestGreen = std::max(sample.strongestGreen, color.green());
                    sample.strongestBlue = std::max(sample.strongestBlue, color.blue());
                    const int target = targetChannel == 0 ? color.red() : color.green();
                    const int other = targetChannel == 0 ? std::max(color.green(), color.blue())
                                                         : std::max(color.red(), color.blue());
                    if (target < 80 || target - other < 18) continue;
                    ++sample.chromaticPixels;
                    left = std::min(left, x);
                    top = std::min(top, y);
                    right = std::max(right, x);
                    bottom = std::max(bottom, y);
                }
            }
            if (right >= left && bottom >= top)
                sample.chromaticBounds = QRect(QPoint(left, top), QPoint(right, bottom));
            return sample;
        };

        typeInto(wavelength, "550");
        FringeSample green;
        QTRY_VERIFY_WITH_TIMEOUT(([&] {
            green = renderFringeField(1);
            return green.strongestGreen > green.strongestRed + 15;
        })(), 1500);
        QVERIFY2(green.chromaticPixels > 4000,
                 qPrintable(QStringLiteral("the enlarged fringe field has only %1 colored pixels").arg(green.chromaticPixels)));
        QVERIFY2(green.chromaticBounds.height() >= fieldRect.height() * 0.75,
                 qPrintable(QStringLiteral("fringe field spans only %1 px of the %2 px pattern field")
                                .arg(green.chromaticBounds.height()).arg(fieldRect.height())));

        typeInto(wavelength, "650");
        FringeSample red;
        QTRY_VERIFY_WITH_TIMEOUT(([&] {
            red = renderFringeField(0);
            return red.strongestRed > red.strongestGreen + 15;
        })(), 1500);
    }
    void responsiveDiagramAndChartShareTheCompactViewportWithoutClipping() {
        win().resize(1080, 720);
        goTo(m_app->michelson);

        auto* responsiveTabs = m_app->michelson->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        auto* centerLayout = m_app->michelson->findChild<QVBoxLayout*>(QStringLiteral("centerColumnLayout"));
        auto* canvas = m_app->michelson->findChild<MichelsonCanvas*>(QStringLiteral("michelsonCanvas"));
        auto* pattern = m_app->michelson->findChild<MichelsonFringePatternWidget*>(QStringLiteral("michelsonFringePattern"));
        QVERIFY(responsiveTabs && centerLayout && canvas && pattern);

        Panel* diagramPanel = nullptr;
        Panel* patternPanel = nullptr;
        for (Panel* panel : m_app->michelson->findChildren<Panel*>()) {
            if (panel->findChild<MichelsonCanvas*>()) diagramPanel = panel;
            if (panel->findChild<MichelsonFringePatternWidget*>()) patternPanel = panel;
        }
        QVERIFY(diagramPanel && patternPanel);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->isVisibleTo(&win()), 1500);
        QCOMPARE(responsiveTabs->tabText(0), QStringLiteral("Controls"));
        QCOMPARE(responsiveTabs->tabText(1), QStringLiteral("Diagram"));
        QCOMPARE(responsiveTabs->tabText(2), QStringLiteral("Results"));
        QCOMPARE(centerLayout->direction(), QBoxLayout::LeftToRight);

        responsiveTabs->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisibleTo(&win()) && pattern->isVisibleTo(&win()) &&
                                 canvas->width() > 250 && canvas->height() > 240 && pattern->height() > 180, 1500);
        QWidget* centerColumn = responsiveTabs->widget(1);
        QVERIFY(centerColumn);
        const QRect diagramBounds(diagramPanel->mapTo(centerColumn, QPoint(0, 0)), diagramPanel->size());
        const QRect patternBounds(patternPanel->mapTo(centerColumn, QPoint(0, 0)), patternPanel->size());
        QVERIFY(centerColumn->rect().contains(diagramBounds));
        QVERIFY(centerColumn->rect().contains(patternBounds));
        QVERIFY(!diagramBounds.intersects(patternBounds));

        QWidget* diagramBody = diagramPanel->body()->parentWidget();
        QWidget* patternBody = patternPanel->body()->parentWidget();
        QVERIFY(diagramBody && patternBody);
        const QRect canvasBounds(canvas->mapTo(diagramBody, QPoint(0, 0)), canvas->size());
        const QRect fieldBounds(pattern->mapTo(patternBody, QPoint(0, 0)), pattern->size());
        QVERIFY(diagramBody->rect().contains(canvasBounds));
        QVERIFY(patternBody->rect().contains(fieldBounds));
        QVERIFY(pattern->rect().contains(pattern->fringeFieldRect().toAlignedRect()));

        win().resize(1280, 800);
        QTRY_VERIFY_WITH_TIMEOUT(!responsiveTabs->isVisibleTo(&win()), 1500);
        QTRY_COMPARE_WITH_TIMEOUT(centerLayout->direction(), QBoxLayout::TopToBottom, 1500);
    }

    void youngDoubleSlitDiagramFillsCompactCenter() {
        win().resize(1080, 720);
        goTo(m_app->wave);

        auto* responsiveTabs = m_app->wave->findChild<QTabWidget*>(QStringLiteral("responsiveExperimentTabs"));
        auto* centerLayout = m_app->wave->findChild<QVBoxLayout*>(QStringLiteral("centerColumnLayout"));
        auto* canvas = m_app->wave->findChild<WaveCanvas*>(QStringLiteral("doubleSlit2dCanvas"));
        auto* chart = m_app->wave->findChild<LineChart*>();
        QVERIFY(responsiveTabs && centerLayout && canvas && chart);

        Panel* diagramPanel = nullptr;
        Panel* chartPanel = nullptr;
        for (Panel* panel : m_app->wave->findChildren<Panel*>()) {
            if (panel->findChild<WaveCanvas*>()) diagramPanel = panel;
            if (panel->findChild<LineChart*>()) chartPanel = panel;
        }
        QVERIFY(diagramPanel && chartPanel);
        QTRY_VERIFY_WITH_TIMEOUT(responsiveTabs->isVisibleTo(&win()), 1500);
        QCOMPARE(centerLayout->direction(), QBoxLayout::LeftToRight);
        responsiveTabs->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisibleTo(&win()), 1500);
        // The chart strip moved to Graphing Tools ("Send to graph"): it stays hidden here
        // and the diagram owns the whole compact center column.
        QVERIFY(!chartPanel->isVisibleTo(&win()));
        QVERIFY(!chart->isVisibleTo(&win()));

        QWidget* centerColumn = responsiveTabs->widget(1);
        QVERIFY(centerColumn);
        const QRect diagramBounds(diagramPanel->mapTo(centerColumn, QPoint(0, 0)), diagramPanel->size());
        QVERIFY(centerColumn->rect().contains(diagramBounds));
        QVERIFY(diagramPanel->width() > 300 && diagramPanel->height() > 300);

        win().resize(1280, 800);
        QTRY_VERIFY_WITH_TIMEOUT(!responsiveTabs->isVisibleTo(&win()), 1500);
        QTRY_COMPARE_WITH_TIMEOUT(centerLayout->direction(), QBoxLayout::TopToBottom, 1500);
    }
    void sendToGraphOpensTheExperimentChartInGraphingTools() {
        goTo(m_app->prisms);
        // The bottom chart strip is gone from the experiment page...
        auto* chart = m_app->prisms->findChild<LineChart*>();
        QVERIFY(chart);
        QVERIFY(!chart->isVisibleTo(&win()));
        // ...and "Send to graph" publishes the on-page chart and opens Graphing Tools with it plotted.
        auto* sendGraph = m_app->prisms->findChild<QPushButton*>(QStringLiteral("sendToGraph"));
        QVERIFY(sendGraph);
        QCOMPARE(sendGraph->text(), QStringLiteral("Graph"));
        click(sendGraph);
        QCOMPARE(win().currentPage(), idx(m_app->graphing));
        QVERIFY(m_app->graphing->plottedSeriesCount() >= 1);
        const Snapshot* snapshot = m_app->context().log.snapshot("Prisms");
        QVERIFY(snapshot);
        QVERIFY(!snapshot->chart.curve.empty());
        QVERIFY(snapshot->chart.xMax > snapshot->chart.xMin);
        // Returning to the experiment page keeps the strip hidden.
        goTo(m_app->prisms);
        QVERIFY(!chart->isVisibleTo(&win()));
    }

    void michelsonFringePatternReplacesTheVisibleSweepPlot() {
        goTo(m_app->michelson);
        click(findControl(m_app->michelson, "resetParameters"));
        auto* pattern = m_app->michelson->findChild<MichelsonFringePatternWidget*>(QStringLiteral("michelsonFringePattern"));
        QVERIFY2(pattern, "Michelson fringe-pattern display was not created");
        QTRY_VERIFY_WITH_TIMEOUT(pattern->isVisibleTo(&win()) && pattern->width() > 260 && pattern->height() > 180, 1500);
        QVERIFY(allLabelTexts(m_app->michelson).contains(QStringLiteral("Fringe Pattern")));
        QVERIFY(pattern->accessibleDescription().contains(QStringLiteral("constructive maxima"), Qt::CaseInsensitive));

        // Keep the computed sweep for export and reporting, but replace its visible plot with a large circular field.
        auto* sweepChart = m_app->michelson->findChild<LineChart*>();
        QVERIFY(sweepChart);
        QVERIFY(!sweepChart->isVisibleTo(&win()));
        QVERIFY(!sweepChart->series().isEmpty());

        const QRectF field = pattern->fringeFieldRect();
        QVERIFY2(field.width() > 120.0 && field.height() > 120.0,
                 qPrintable(QStringLiteral("circular fringe field is too small: %1 × %2 px")
                                .arg(field.width()).arg(field.height())));
        QImage rendered(pattern->size(), QImage::Format_ARGB32_Premultiplied);
        rendered.fill(Qt::transparent);
        pattern->render(&rendered);
        int darkest = 255;
        int brightest = 0;
        const int sampleY = std::clamp(qRound(field.center().y()), 0, rendered.height() - 1);
        for (int x = qRound(field.left()) + 4; x < qRound(field.right()) - 4; ++x) {
            const QColor pixel = rendered.pixelColor(x, sampleY);
            if (qGray(pixel.rgb()) < darkest) darkest = qGray(pixel.rgb());
            if (qGray(pixel.rgb()) > brightest) brightest = qGray(pixel.rgb());
        }
        QVERIFY2(brightest - darkest > 25, "circular field did not render distinct bright and dark rings");
        const QColor initialCenter = rendered.pixelColor(qRound(field.center().x()), sampleY);

        UnitField* wavelength = m_app->michelson->findChild<UnitField*>(QStringLiteral("lambda"));
        QVERIFY(wavelength);
        typeInto(wavelength, "550");
        QTRY_VERIFY_WITH_TIMEOUT(pattern->accessibleDescription().contains(QStringLiteral("Wavelength λ = 550.0 nm")), 1500);
        QImage updated(pattern->size(), QImage::Format_ARGB32_Premultiplied);
        updated.fill(Qt::transparent);
        pattern->render(&updated);
        const QColor updatedCenter = updated.pixelColor(qRound(field.center().x()), sampleY);
        const int colorChange = std::abs(initialCenter.red() - updatedCenter.red()) +
                                std::abs(initialCenter.green() - updatedCenter.green()) +
                                std::abs(initialCenter.blue() - updatedCenter.blue());
        QVERIFY2(colorChange > 10, "fringe field did not respond to the changed wavelength");
    }

    // ------------------------------------------------------------------ v2.8 experiment extras
    void thickLensTypeSelectorTracksSignedRadiiAndActualConvergence() {
        goTo(m_app->thickLens);
        click(findControl(m_app->thickLens, QStringLiteral("resetParameters")));
        auto* type = m_app->thickLens->findChild<QComboBox*>();
        auto* r1 = m_app->thickLens->findChild<UnitField*>(QStringLiteral("r1"));
        auto* r2 = m_app->thickLens->findChild<UnitField*>(QStringLiteral("r2"));
        auto* medium = m_app->thickLens->findChild<UnitField*>(QStringLiteral("nMedium"));
        auto* canvas = m_app->thickLens->findChild<ThickLensCanvas*>();
        QVERIFY(type && r1 && r2 && medium && canvas);
        QCOMPARE(type->count(), 5);
        QCOMPARE(type->currentIndex(), 0);

        const auto selectType = [type](int index) {
            type->setCurrentIndex(index);
            return QMetaObject::invokeMethod(type, "activated", Qt::DirectConnection, Q_ARG(int, index));
        };
        QVERIFY(selectType(1)); // biconcave
        QCOMPARE(type->currentIndex(), 1);
        QCOMPARE(r1->value(), -10.0);
        QCOMPARE(r2->value(), +10.0);
        QTRY_COMPARE_WITH_TIMEOUT(m_app->thickLens->elementName(), QStringLiteral("Biconcave (diverging)"), 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().r1 + 10.0) < 1e-9 &&
                                 std::fabs(canvas->input().r2 - 10.0) < 1e-9, 1500);
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->thickLens), QStringLiteral("-9.6774 cm"), 1500);

        QVERIFY(selectType(2)); // plano-convex uses the documented large-radius sentinel
        QCOMPARE(type->currentIndex(), 2);
        QCOMPARE(r1->value(), +10.0);
        QCOMPARE(r2->value(), +1.0e6);
        QVERIFY(m_app->thickLens->elementName().startsWith(QStringLiteral("Plano-convex")));
        QVERIFY(selectType(3)); // the curved radius magnitude survives changing plano orientation
        QCOMPARE(type->currentIndex(), 3);
        QCOMPARE(r1->value(), -10.0);
        QCOMPARE(r2->value(), -1.0e6);
        QVERIFY(m_app->thickLens->elementName().startsWith(QStringLiteral("Plano-concave")));
        QVERIFY(selectType(4)); // return from plano to a curved meniscus without retaining the flat sentinel
        QCOMPARE(type->currentIndex(), 4);
        QCOMPARE(r1->value(), +10.0);
        QCOMPARE(r2->value(), +10.0);
        QVERIFY(m_app->thickLens->elementName().startsWith(QStringLiteral("Meniscus")));

        // A small but valid radius must not be silently replaced with the old 10 cm fallback.
        QVERIFY(selectType(0));
        typeInto(r1, QStringLiteral("0.25"));
        QTRY_COMPARE_WITH_TIMEOUT(type->currentIndex(), 0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(r1->value() - 0.25) < 1e-12, 1500);
        QVERIFY(selectType(1));
        QCOMPARE(r1->value(), -0.25);
        QCOMPARE(r2->value(), +10.0);
        QVERIFY(m_app->thickLens->elementName().contains(QStringLiteral("(diverging)")));

        // The UI reports the correct field when a zero radius is entered, rather than flagging t.
        typeInto(r1, QStringLiteral("0"));
        QTRY_VERIFY_WITH_TIMEOUT(r1->hasError(), 1500);
        QVERIFY(!m_app->thickLens->findChild<UnitField*>(QStringLiteral("t"))->hasError());
        typeInto(r1, QStringLiteral("10"));
        QTRY_VERIFY_WITH_TIMEOUT(!r1->hasError(), 1500);
        QVERIFY(selectType(1));

        // Convergence follows the calculated power, not the shape's usual in-air shortcut label.
        typeInto(medium, QStringLiteral("2"));
        QTRY_VERIFY_WITH_TIMEOUT(m_app->thickLens->elementName() == QStringLiteral("Biconcave (converging)"), 1500);
        QCOMPARE(type->currentIndex(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->input().nMedium > 1.99, 1500);
        typeInto(medium, QStringLiteral("1"));
        QTRY_VERIFY_WITH_TIMEOUT(m_app->thickLens->elementName() == QStringLiteral("Biconcave (diverging)"), 1500);
    }

    void thickLensGraphControlsAndCurrentPointStayLive() {
        goTo(m_app->thickLens);
        click(findControl(m_app->thickLens, QStringLiteral("resetParameters")));
        auto* chart = m_app->thickLens->findChild<LineChart*>();
        auto* canvas = m_app->thickLens->findChild<ThickLensCanvas*>();
        auto* object = m_app->thickLens->findChild<UnitField*>(QStringLiteral("do"));
        auto* thickness = m_app->thickLens->findChild<UnitField*>(QStringLiteral("t"));
        auto* r1 = m_app->thickLens->findChild<UnitField*>(QStringLiteral("r1"));
        QVERIFY(chart && canvas && object && thickness && r1);

        auto* controlsScroll = m_app->thickLens->findChild<QScrollArea*>(QStringLiteral("thickLensControlsScroll"));
        auto* actionFooter = m_app->thickLens->findChild<QFrame*>(QStringLiteral("experimentActionFooter"));
        auto* fieldLayout = m_app->thickLens->findChild<QVBoxLayout*>(QStringLiteral("experimentFieldsLayout"));
        auto* controlsLayout = m_app->thickLens->findChild<QVBoxLayout*>(QStringLiteral("experimentControlsPanelLayout"));
        auto* centerLayout = m_app->thickLens->findChild<QVBoxLayout*>(QStringLiteral("centerColumnLayout"));
        QVERIFY(controlsScroll && actionFooter && fieldLayout && controlsLayout && centerLayout);
        QCOMPARE(fieldLayout->spacing(), ThemeManager::space(UiSpace::Compact));
        QCOMPARE(controlsLayout->spacing(), ThemeManager::space(UiSpace::Tight));
        QCOMPARE(centerLayout->spacing(), ThemeManager::space(UiSpace::Tight));
        QVERIFY(!controlsScroll->widget()->isAncestorOf(actionFooter));
        QVERIFY(controlsScroll->verticalScrollBar()->maximum() > 0);
        controlsScroll->verticalScrollBar()->setValue(controlsScroll->verticalScrollBar()->maximum());
        QApplication::processEvents();
        QVERIFY(actionFooter->isVisibleTo(&win())); // actions stay available while the long form scrolls
        controlsScroll->verticalScrollBar()->setValue(0);

        QVERIFY(!r1->slider()); // signed radii include the large plane sentinel; keep them numeric
        QVERIFY(r1->toolTip().contains(QStringLiteral("1e−9")));
        QVERIFY(r1->toolTip().contains(QStringLiteral("100,000")));
        QVERIFY(thickness->slider());
        thickness->slider()->setValue(50); // the page-owned t slider is 0.05 cm per tick, not the film's nm range
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(thickness->value() - 2.5) < 1e-9, 1500);
        typeInto(thickness, QStringLiteral("3.25"));
        QTRY_COMPARE_WITH_TIMEOUT(thickness->slider()->value(), 65, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().thickness - 3.25) < 1e-9, 1500);

        QTRY_VERIFY_WITH_TIMEOUT(chart->annotationPoints().size() == 1, 1500);
        const ChartPoint initial = chart->annotationPoints().first();
        QVERIFY(initial.crosshair);
        QVERIFY(std::fabs(initial.x - object->value()) < 1e-9);
        QVERIFY(chart->xAxisMaximum() > initial.x);
        QVERIFY(chart->yAxisMinimum() <= initial.y && chart->yAxisMaximum() > initial.y);
        QVERIFY(initial.label.startsWith(QStringLiteral("Now")));

        typeInto(object, QStringLiteral("180"));
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->input().objectDistance - 180.0) < 1e-9, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(chart->annotationPoints().size() == 1 &&
                                 std::fabs(chart->annotationPoints().first().x - 180.0) < 1e-9, 1500);
        QVERIFY(chart->xAxisMaximum() > 180.0);
        const auto farImage = ThickLens::analyse(canvas->input());
        QVERIFY(farImage.valid && chart->yAxisMinimum() <= farImage.imageFromH2 &&
                chart->yAxisMaximum() > farImage.imageFromH2);

        // A finite image close to focus stays off-scale rather than stretching the useful curve's y-axis.
        // Its live object-plane annotation names the finite image distance as off scale.
        const auto currentLensResult = ThickLens::analyse(canvas->input());
        const double frontFocusObjectDistance = currentLensResult.focalLength - currentLensResult.h1;
        const double curveYAxisMaximum = chart->yAxisMaximum();
        typeInto(object, QString::number(frontFocusObjectDistance + 0.1, 'g', 17));
        QTRY_VERIFY_WITH_TIMEOUT(([&] {
            const auto nearFocus = ThickLens::analyse(canvas->input());
            return nearFocus.valid && !nearFocus.atInfinity && nearFocus.imageFromH2 > curveYAxisMaximum;
        }()), 1500);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(chart->yAxisMaximum() - curveYAxisMaximum) < 1e-9, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(chart->annotationPoints().isEmpty() &&
                                 !chart->verticalAnnotations().isEmpty() &&
                                 chart->verticalAnnotations().first().label.startsWith(QStringLiteral("Now")), 1500);

        // At the exact front focal plane the chart marks the live asymptote, and the finite object
        // arrow remains on-canvas and can still be dragged to update the numeric field.
        typeInto(object, QString::number(frontFocusObjectDistance, 'g', 17));
        QTRY_VERIFY_WITH_TIMEOUT(ThickLens::analyse(canvas->input()).atInfinity, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(chart->annotationPoints().isEmpty() &&
                                 !chart->verticalAnnotations().isEmpty() &&
                                 chart->verticalAnnotations().first().label.startsWith(QStringLiteral("Current")), 1500);
        const QPoint handle = canvas->objectDistanceHandlePosition().toPoint();
        QVERIFY(handle.x() > 0 && handle.y() > 0 &&
                handle.x() < canvas->width() && handle.y() < canvas->height());
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, handle);
        QTest::mouseMove(canvas, handle - QPoint(18, 0), 30);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, handle - QPoint(18, 0));
        QTRY_VERIFY_WITH_TIMEOUT(object->value() > frontFocusObjectDistance + 1.0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(!ThickLens::analyse(canvas->input()).atInfinity, 1500);
    }

    void thickLensCanvasRendersAtCompactAndWideSizes() {
        ThickLensCanvas canvas;
        canvas.setInput({});
        canvas.show();
        for (const QSize size : {QSize(220, 230), QSize(360, 260), QSize(640, 420)}) {
            canvas.resize(size);
            QApplication::processEvents();
            QImage rendered = canvas.grab().toImage();
            QVERIFY(!rendered.isNull());
            const QPointF handle = canvas.objectDistanceHandlePosition();
            QVERIFY(handle.x() >= 0.0 && handle.x() < canvas.width());
            QVERIFY(handle.y() >= 0.0 && handle.y() < canvas.height());
        }
    }

    void thickLensScreenShowsThePrincipalPlanesAndTheAberration() {
        goTo(m_app->thickLens);
        auto* typeLabel = m_app->thickLens->findChild<QLabel*>(QStringLiteral("thickLensTypeLabel"));
        QVERIFY(typeLabel);
        QVERIFY(!typeLabel->text().trimmed().isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->thickLens) == QString("+10.3448 cm"), 1500);   // the focal length register
        // the magnification register (the second LCD card of the page, the first invisible one is skipped)
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->thickLens, 1) == QString("-0.5085"), 1500);    // the magnification register
        QVERIFY2(allLabelTexts(m_app->thickLens).contains("Thick element / principal planes"), "the diagram title is missing");
        QVERIFY2(m_app->thickLens->elementName() == "Biconvex (converging)", "the element type is wrong");
        auto* thickLensChart = m_app->thickLens->findChild<LineChart*>();
        QVERIFY(thickLensChart);
        QVERIFY2(thickLensChart->xAxisLabel() == QString("dₒ from V₁ (cm)"),
                 qPrintable(QStringLiteral("thick-lens chart x label: actual=[%1]").arg(thickLensChart->xAxisLabel())));
        QVERIFY(!thickLensChart->series().isEmpty() && thickLensChart->series().first().line);
        auto* thickLensCanvas = m_app->thickLens->findChild<ThickLensCanvas*>();
        QVERIFY(thickLensCanvas);
        QVERIFY(thickLensCanvas->accessibleDescription().contains("not to scale"));

        // The clear-aperture slider and numeric input stay in sync in both directions.
        UnitField* aperture = nullptr;
        for (UnitField* field : m_app->thickLens->findChildren<UnitField*>()) {
            if (field->slider() && field->accessibleName().contains("Clear aperture")) {
                aperture = field;
                break;
            }
        }
        QVERIFY2(aperture, "the clear-aperture slider is missing");
        aperture->slider()->setValue(100);                                       // 10.0 cm
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(aperture->value() - 10.0) < 1e-9, 1500);
        typeInto(aperture, "5");                                                // numeric edit returns slider to 5.0 cm
        QTRY_COMPARE_WITH_TIMEOUT(aperture->slider()->value(), 50, 1500);

        // Selecting the meniscus preset applies its opposite-signed surface radii; return to biconvex.
        auto* elementType = m_app->thickLens->findChild<QComboBox*>();
        QVERIFY(elementType);
        UnitField* secondRadius = nullptr;
        for (UnitField* field : m_app->thickLens->findChildren<UnitField*>())
            if (field->accessibleName().contains("Second radius")) { secondRadius = field; break; }
        QVERIFY(secondRadius);
        elementType->setCurrentIndex(4);
        QVERIFY(QMetaObject::invokeMethod(elementType, "activated", Qt::DirectConnection, Q_ARG(int, 4)));
        QVERIFY(secondRadius->value() > 0.0);
        QVERIFY(m_app->thickLens->elementName().startsWith("Meniscus"));
        elementType->setCurrentIndex(0);
        QVERIFY(QMetaObject::invokeMethod(elementType, "activated", Qt::DirectConnection, Q_ARG(int, 0)));
        QVERIFY(secondRadius->value() < 0.0);
        QVERIFY(m_app->thickLens->elementName() == "Biconvex (converging)");

        // a bigger aperture makes the spherical aberration grow (△SA ∝ D²) and the notice says so
        auto fields = m_app->thickLens->findChildren<UnitField*>();                            // R₁, R₂, n, n₀, t, D, dₒ
        QVERIFY2(fields.size() >= 7, "the thick-lens fields are missing");
        const QString smallSa = allLabelTexts(m_app->thickLens).join(" ");                      // carries the D = 5 cm aberration
        typeInto(fields[5], "10");                                                             // D: 5 cm -> 10 cm
        QTest::qWait(700);
        const QString bigSa = allLabelTexts(m_app->thickLens).join(" ");
        QVERIFY(bigSa.contains("1.0417"));
        QVERIFY2(bigSa != smallSa, qPrintable(bigSa));                                          // four times the D = 5 cm value
        typeInto(fields[5], "5");
        QTest::qWait(700);

        // the Spectrum tab: one element, three colours
        click(modeTab(m_app->thickLens, "Spectrum"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->thickLens) == QString("0.1510 cm"), 1500);     // red-to-blue focal spread
        QVERIFY(expandVisibleResultDetails(m_app->thickLens) > 0);
        QVERIFY(allLabelTexts(m_app->thickLens).join(" ").contains("+10.0628"));              // red focus at 656 nm
        QVERIFY2(allLabelTexts(m_app->thickLens).contains("Thick element / three colours"), "the spectrum title is missing");
        QVERIFY2(thickLensChart->xAxisLabel() == QString("Wavelength λ (nm)"),
                 qPrintable(QStringLiteral("spectrum chart x label: actual=[%1]").arg(thickLensChart->xAxisLabel())));
        QVERIFY2(thickLensChart->series().size() == 1, qPrintable(QStringLiteral("spectrum series count: actual=%1").arg(thickLensChart->series().size())));
        QVERIFY(thickLensChart->series().first().line && thickLensChart->series().first().points.size() == 61);
        click(modeTab(m_app->thickLens, "Thick lens"));
        click(findControl(m_app->thickLens, "resetParameters"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->thickLens) == QString("+10.3448 cm"), 1500);
    }

    void thickLensCanvasZoomsPansAndResets() {
        goTo(m_app->thickLens);
        auto* canvas = m_app->thickLens->findChild<ThickLensCanvas*>();
        QVERIFY(canvas);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->isVisible() && canvas->width() > 220 && canvas->height() > 180, 1500);
        const QImage original = canvas->grab().toImage();
        QVERIFY(!original.isNull());

        const QPoint center = canvas->rect().center();
        QWheelEvent zoomEvent(QPointF(center), QPointF(canvas->mapToGlobal(center)), QPoint(), QPoint(0, 120),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(canvas, &zoomEvent);
        QVERIFY(zoomEvent.isAccepted());
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() != original, 1500);
        const QImage zoomed = canvas->grab().toImage();

        const QPoint panEnd = center + QPoint(32, 18);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, center);
        QTest::mouseMove(canvas, panEnd);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, panEnd);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() != zoomed, 1500);

        QTest::mouseDClick(canvas, Qt::LeftButton, Qt::NoModifier, center);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() == original, 1500);

        // Keyboard zoom: '+' zooms in and '-' zooms back out while the canvas has focus.
        QCOMPARE(canvas->zoomLevel(), 1.0);
        canvas->setFocus();
        QVERIFY(canvas->hasFocus());
        QTest::keyClick(canvas, Qt::Key_Plus);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->zoomLevel() > 1.1, 1500);
        QTest::keyClick(canvas, Qt::Key_Minus);
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(canvas->zoomLevel() - 1.0) < 0.01, 1500);
        QTest::mouseDClick(canvas, Qt::LeftButton, Qt::NoModifier, center);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->grab().toImage() == original, 1500);
    }

    void thickLensAndThinFilmRayAnimationsFollowCalculateAndStop() {
        // Thick Lens & Aberration: light pulses travel along the rays while running.
        goTo(m_app->thickLens);
        auto* thickCanvas = m_app->thickLens->findChild<ThickLensCanvas*>();
        auto* thickCalculate = findControl(m_app->thickLens, QStringLiteral("calculate"));
        auto* thickStop = findControl(m_app->thickLens, QStringLiteral("stopSimulation"));
        QVERIFY(thickCanvas && thickCalculate && thickStop);
        QVERIFY(!thickCanvas->simulationRunning()); // page entry does not start the motion
        click(thickCalculate);
        QTRY_VERIFY_WITH_TIMEOUT(thickCanvas->simulationRunning(), 1500);
        const double thickPhase = thickCanvas->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(thickCanvas->animationPhase() - thickPhase) > 0.02, 1200);
        click(thickStop);
        QVERIFY(!thickCanvas->simulationRunning());
        const double thickFrozenPhase = thickCanvas->animationPhase();
        QTest::qWait(150);
        QCOMPARE(thickCanvas->animationPhase(), thickFrozenPhase);
        click(findControl(m_app->thickLens, QStringLiteral("resetParameters")));

        // Thin-Film Interference: the same travelling pulses on the incident/reflected rays.
        goTo(m_app->thinFilm);
        auto* filmCanvas = m_app->thinFilm->findChild<ThinFilmCanvas*>();
        auto* filmCalculate = findControl(m_app->thinFilm, QStringLiteral("calculate"));
        auto* filmStop = findControl(m_app->thinFilm, QStringLiteral("stopSimulation"));
        QVERIFY(filmCanvas && filmCalculate && filmStop);
        QVERIFY(!filmCanvas->simulationRunning());
        click(filmCalculate);
        QTRY_VERIFY_WITH_TIMEOUT(filmCanvas->simulationRunning(), 1500);
        const double filmPhase = filmCanvas->animationPhase();
        QTRY_VERIFY_WITH_TIMEOUT(std::fabs(filmCanvas->animationPhase() - filmPhase) > 0.02, 1200);
        click(filmStop);
        QVERIFY(!filmCanvas->simulationRunning());
        const double filmFrozenPhase = filmCanvas->animationPhase();
        QTest::qWait(150);
        QCOMPARE(filmCanvas->animationPhase(), filmFrozenPhase);
    }

    void patternPanelToggleHidesAndRestoresThePatternPanel() {
        const auto findToggle = [](QWidget* page) {
            for (QToolButton* button : page->findChildren<QToolButton*>(QStringLiteral("panelHeaderAction")))
                if (button->property("patternPanelToggle").toBool()) return button;
            return static_cast<QToolButton*>(nullptr);
        };
        // Michelson: the header toggle hides the Fringe Pattern panel so the bench fills the centre.
        goTo(m_app->michelson);
        auto* michelsonToggle = findToggle(m_app->michelson);
        Panel* michelsonPattern = nullptr;
        for (Panel* panel : m_app->michelson->findChildren<Panel*>())
            if (panel->findChild<MichelsonFringePatternWidget*>()) michelsonPattern = panel;
        QVERIFY(michelsonToggle && michelsonPattern);
        QVERIFY(michelsonToggle->isChecked());
        QVERIFY(michelsonPattern->isVisibleTo(m_app->michelson));
        click(michelsonToggle);
        QTRY_VERIFY_WITH_TIMEOUT(!michelsonPattern->isVisibleTo(m_app->michelson) && !michelsonToggle->isChecked(), 1500);
        click(michelsonToggle);
        QTRY_VERIFY_WITH_TIMEOUT(michelsonPattern->isVisibleTo(m_app->michelson) && michelsonToggle->isChecked(), 1500);

        // Newton's Rings: the same toggle guards the Ring pattern panel.
        goTo(m_app->newton);
        auto* newtonToggle = findToggle(m_app->newton);
        Panel* newtonPattern = nullptr;
        for (Panel* panel : m_app->newton->findChildren<Panel*>())
            if (panel->findChild<NewtonRingsPanelWidget*>()) newtonPattern = panel;
        QVERIFY(newtonToggle && newtonPattern);
        QVERIFY(newtonToggle->isChecked());
        QVERIFY(newtonPattern->isVisibleTo(m_app->newton));
        click(newtonToggle);
        QTRY_VERIFY_WITH_TIMEOUT(!newtonPattern->isVisibleTo(m_app->newton) && !newtonToggle->isChecked(), 1500);
        click(newtonToggle);
        QTRY_VERIFY_WITH_TIMEOUT(newtonPattern->isVisibleTo(m_app->newton) && newtonToggle->isChecked(), 1500);
    }

    void filmColoursTabPaintsTheSwatchOfThePhysics() {
        goTo(m_app->thinFilm);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->thinFilm) == QString("1.0000"), 1500);
        click(modeTab(m_app->thinFilm, "Colours"));
        QTRY_VERIFY_WITH_TIMEOUT(allLabelTexts(m_app->thinFilm).contains("Film layers / colour by thickness"), 1500);
        QString swatch = m_app->thinFilm->colourSwatch();
        QVERIFY2(swatch.startsWith('#') && swatch.size() == 7, "no swatch colour for the film");
        QTRY_VERIFY_WITH_TIMEOUT(allLabelTexts(m_app->thinFilm).join(" ").contains("600 nm dominant"), 1500);
        click(findControl(m_app->thinFilm, "resetParameters"));                              // back to the reflection tab
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->thinFilm) == QString("1.0000"), 1500);
        QVERIFY(m_app->thinFilm->colourSwatch().isEmpty());
    }
    void envelopeAndResolutionTabsCompleteTheWaveScreens() {
        // single slit: two slits of finite width put fringes inside the envelope
        goTo(m_app->singleSlit);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit) == QString("0.2865°"), 1500);
        click(modeTab(m_app->singleSlit, "Envelope"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit, 1) == QString("7 bright"), 1500);     // second register: fringe count
        QVERIFY2(allLabelTexts(m_app->singleSlit).contains("Two slits / fringes inside the envelope"), "envelope title missing");
        click(findControl(m_app->singleSlit, "resetParameters"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit) == QString("0.2865°"), 1500);

        // grating: begin from known defaults so persisted user settings cannot invalidate the order
        goTo(m_app->grating);
        click(findControl(m_app->grating, "resetParameters"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->grating) == QString("+17.4576°"), 1500);
        click(modeTab(m_app->grating, "Resolution"));
        const bool resolutionReady = waitForBigValue(m_app->grating, QString("30 nm"));
        QVERIFY2(resolutionReady,
                 qPrintable(QStringLiteral("grating resolution actual=%1; %2")
                                .arg(bigValue(m_app->grating), modelPageState(m_app->grating))));
        QVERIFY2(allLabelTexts(m_app->grating).contains("Grating / two lines one Rayleigh step apart"), "resolution title missing");
        click(findControl(m_app->grating, "resetParameters"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->grating) == QString("+17.4576°"), 1500);
    }

    void remainingSecondTabsShowTheirOwnNumbers() {
        // grating: the Orders tab lists every peak instead of one selected order
        goTo(m_app->grating);
        click(findControl(m_app->grating, "resetParameters"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->grating) == QString("+17.4576°"), 1500);
        click(modeTab(m_app->grating, "Orders"));
        const bool ordersReady = waitForBigValue(m_app->grating, QString("7 orders"));
        QVERIFY2(ordersReady,
                 qPrintable(QStringLiteral("grating orders actual=%1; %2")
                                .arg(bigValue(m_app->grating), modelPageState(m_app->grating))));
        QVERIFY2(allLabelTexts(m_app->grating).contains("Grating / every propagating order"), "orders title missing");
        click(modeTab(m_app->grating, "Transmission"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->grating) == QString("+17.4576°"), 1500);

        // single slit: Geometry puts the minima on the screen
        goTo(m_app->singleSlit);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit) == QString("0.2865°"), 1500);
        click(modeTab(m_app->singleSlit, "Geometry"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit) == QString("5.0001 mm"), 1500);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit, 1) == QString("7.1517 mm"), 1500);
        QVERIFY(allLabelTexts(m_app->singleSlit).contains("Slit / where the minima land"));
        click(modeTab(m_app->singleSlit, "Intensity"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->singleSlit) == QString("0.2865°"), 1500);

        // Malus' law and Brewster angle are independent pages backed by the same physics model.
        goTo(m_app->polarization);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->polarization) == QString("12.5000 W/m²"), 1500);
        auto* analyzerAngle = m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::relativeAngle));
        auto* middleAngle = m_app->polarization->findChild<UnitField*>(QString::fromLatin1(FieldIds::polarMiddleAngle));
        QVERIFY(analyzerAngle && middleAngle);
        typeInto(analyzerAngle, "60");
        typeInto(middleAngle, "30");
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->polarization) == QString("28.1250 W/m²"), 1500);
        click(findControl(m_app->polarization, "resetParameters"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->polarization) == QString("12.5000 W/m²"), 1500);
        const auto malusRegisters = m_app->polarization->findChildren<RegisterView*>();
        QCOMPARE(malusRegisters.size(), 2);
        QVERIFY(malusRegisters[0]->isVisibleTo(&win()));
        QVERIFY(malusRegisters[1]->isHidden());
        const Snapshot* malusSnapshot = m_app->context().log.snapshot("Malus' law");
        QVERIFY(malusSnapshot);
        for (const auto& [name, value] : malusSnapshot->parameters) {
            Q_UNUSED(value);
            QVERIFY(name != "n₁" && name != "n₂");
        }

        goTo(m_app->brewster);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->brewster) == QString("56.3099°"), 1500);
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->brewster, 1) == QString("0.1479"), 1500);
        QVERIFY(allLabelTexts(m_app->brewster).contains("Fresnel interface / Brewster reference"));
        auto* index2 = m_app->brewster->findChild<UnitField*>(QString::fromLatin1(FieldIds::refractiveIndex2));
        QVERIFY(index2);
        typeInto(index2, "1.333");                                                        // water instead of glass
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->brewster) == QString("53.1232°"), 1500);
        click(findControl(m_app->brewster, "resetParameters"));
        QTRY_VERIFY_WITH_TIMEOUT(bigValue(m_app->brewster) == QString("56.3099°"), 1500);
    }
    void newScreensHaveTheSaveExportHeader() {
        for (QWidget* page : QList<QWidget*>{m_app->newton, m_app->michelson, m_app->thinFilm, m_app->grating,
                                                  m_app->singleSlit, m_app->polarization, m_app->brewster}) {
            goTo(page);
            QVERIFY2(findButton(page, "Save"), "missing Save");
            QVERIFY2(!findButton(page, "Save session"), "old header still shown");
            auto* exportButton = page->findChild<QToolButton*>("exportMenu");
            QVERIFY2(exportButton && exportButton->menu() && exportButton->menu()->actions().size() == 3,
                     "missing the export icon with PDF / Excel / CSV");
            QCOMPARE(exportButton->text(), QString("Export"));                 // the icon is labelled
        }
    }
    void mainPagesShareSaveExportHeaderWithoutUnitsTag() {
        const QList<QWidget*> pages = {m_app->dashboard, m_app->refraction, m_app->lenses, m_app->prisms, m_app->wave,
                                       m_app->polarization, m_app->brewster, m_app->singleSlit, m_app->grating, m_app->thinFilm, m_app->michelson,
                                       m_app->newton, m_app->thickLens, m_app->notes, m_app->equationLab, m_app->studyHub,
                                       m_app->solver, m_app->calculator, m_app->exportPage};
        for (QWidget* page : pages) {
            goTo(page);
            QVERIFY2(findButton(page, "Save"), "a main page is missing the shared Save action");
            QVERIFY2(!findButton(page, "Save session"), "the old Save session label remains");
            QVERIFY2(!page->findChild<QLabel*>("unitsTag"), "the shared header still shows a units tag");
            auto* pageTitle = page->findChild<QLabel*>("pageTitle");
            auto* pageSubtitle = page->findChild<QLabel*>("pageSubtitle");
            QVERIFY(pageTitle && pageTitle->wordWrap());
            QVERIFY(pageSubtitle && pageSubtitle->wordWrap());
            auto* exportButton = page->findChild<QToolButton*>("exportMenu");
            QVERIFY2(exportButton && exportButton->menu() && exportButton->menu()->actions().size() == 3,
                     "a main page is missing the single PDF / Excel / CSV export menu");
        }
    }
    void pageAndPanelTitlesUseBundledInterSemibold() {
        QVERIFY(QFile::exists(QStringLiteral(":/fonts/Inter-SemiBold.otf")));
        auto* pageTitle = m_app->dashboard->findChild<QLabel*>(QStringLiteral("pageTitle"));
        QVERIFY(pageTitle);
        QCOMPARE(pageTitle->font().family(), QStringLiteral("Inter"));
        QCOMPARE(pageTitle->font().weight(), QFont::DemiBold);

        goTo(m_app->refraction);
        QLabel* panelTitle = nullptr;
        for (QLabel* label : m_app->refraction->findChildren<QLabel*>(QStringLiteral("panelTitle"))) {
            if (label->text() == QStringLiteral("Experiment controls")) {
                panelTitle = label;
                break;
            }
        }
        QVERIFY(panelTitle);
        QCOMPARE(panelTitle->font().family(), QStringLiteral("Inter"));
        QCOMPARE(panelTitle->font().weight(), QFont::DemiBold);
    }
    void arabicLayoutMirrorsShellAndBundledFontCoversArabic() {
        QVERIFY(QFile::exists(QStringLiteral(":/fonts/NotoSansArabic.ttf")));
        QVERIFY(QFile::exists(QStringLiteral(":/licenses/NotoSansArabic-OFL.txt")));
        QVERIFY2(QFontDatabase::families().contains(QStringLiteral("Noto Sans Arabic")),
                 "the bundled Noto Sans Arabic font was not registered with Qt");
        const QRawFont arabicFont = QRawFont::fromFont(QFont(QStringLiteral("Noto Sans Arabic")));
        QVERIFY(arabicFont.isValid());
        QVERIFY(qApp->font().families().contains(QStringLiteral("Noto Sans Arabic")));
        QVERIFY(arabicFont.supportsCharacter(0x0627)); // alef
        QVERIFY(arabicFont.supportsCharacter(0x064A)); // yeh

        auto* sidebar = win().findChild<QFrame*>(QStringLiteral("appSidebar"));
        auto* content = win().findChild<QStackedWidget*>(QStringLiteral("appPageStack"));
        QVERIFY(sidebar && content);
        auto boundsInWindow = [this](QWidget* widget) {
            return QRect(widget->mapTo(&win(), QPoint(0, 0)), widget->size());
        };
        QApplication::processEvents();
        QCOMPARE(sidebar->property("separatorEdge").toString(), QStringLiteral("right"));
        const QRect ltrSidebar = boundsInWindow(sidebar);
        const QRect ltrContent = boundsInWindow(content);
        QVERIFY2(ltrSidebar.right() < ltrContent.left(), "English layout should place the sidebar to the left of the page");
        auto* dashboardActivity = m_app->dashboard->findChild<QWidget*>(QStringLiteral("dashboardActivityColumn"));
        auto* dashboardTools = m_app->dashboard->findChild<QWidget*>(QStringLiteral("dashboardTools"));
        QVERIFY(dashboardActivity && dashboardTools);
        const bool activityWasHidden = dashboardActivity->isHidden();
        goTo(m_app->dashboard);
        dashboardActivity->show();  // expose both layout items even in the empty-history state
        QApplication::processEvents();
        QVERIFY2(boundsInWindow(dashboardActivity).left() < boundsInWindow(dashboardTools).left(),
                 "English dashboard should place activity before tools from left to right");
        if (activityWasHidden) dashboardActivity->hide();

        auto panelWithTitle = [](QWidget* root, const QString& title) -> Panel* {
            for (Panel* panel : root->findChildren<Panel*>()) {
                auto* label = panel->findChild<QLabel*>("panelTitle");
                if (label && label->text() == title) return panel;
            }
            return nullptr;
        };
        goTo(m_app->refraction);
        auto* controls = panelWithTitle(m_app->refraction, QStringLiteral("Experiment controls"));
        auto* results = panelWithTitle(m_app->refraction, QStringLiteral("Results"));
        QVERIFY(controls && results);
        QVERIFY2(boundsInWindow(controls).right() < boundsInWindow(results).left(),
                 "English experiment columns should place controls before results");

        toggleLanguage();
        QTRY_COMPARE_WITH_TIMEOUT(QGuiApplication::layoutDirection(), Qt::RightToLeft, 1500);
        QTRY_COMPARE_WITH_TIMEOUT(sidebar->property("separatorEdge").toString(), QStringLiteral("left"), 1500);
        QCOMPARE(win().layoutDirection(), Qt::RightToLeft);
        const QRect rtlSidebar = boundsInWindow(sidebar);
        const QRect rtlContent = boundsInWindow(content);
        QVERIFY2(rtlContent.right() < rtlSidebar.left(), "Arabic layout should mirror the sidebar to the right of the page");
        QVERIFY2(boundsInWindow(results).right() < boundsInWindow(controls).left(),
                 "Arabic experiment columns should mirror results and controls");
        auto* dashboardTitle = m_app->dashboard->findChild<QLabel*>("pageTitle");
        QVERIFY(dashboardTitle);
        QCOMPARE(dashboardTitle->text(), QString("لوحة التحكم"));
        goTo(m_app->dashboard);
        dashboardActivity->show();
        QApplication::processEvents();
        QVERIFY2(boundsInWindow(dashboardTools).right() < boundsInWindow(dashboardActivity).left(),
                 "Arabic dashboard should mirror activity and tools into right-to-left reading order");
        if (activityWasHidden) dashboardActivity->hide();
        chooseLanguage(UiLanguage::English);
        QTRY_COMPARE_WITH_TIMEOUT(QGuiApplication::layoutDirection(), Qt::LeftToRight, 1500);
        QTRY_COMPARE_WITH_TIMEOUT(sidebar->property("separatorEdge").toString(), QStringLiteral("right"), 1500);
    }

    /// Section 6 asks for the layout to be checked at the common window sizes in both directions.
    /// The mirror is a property of the layout rather than of one size, so it is checked at every
    /// size the application is expected to be usable at, in each language.
    void layoutMirrorsAtEveryCommonWindowSize() {
        auto* sidebar = win().findChild<QFrame*>(QStringLiteral("appSidebar"));
        auto* content = win().findChild<QStackedWidget*>(QStringLiteral("appPageStack"));
        QVERIFY(sidebar && content);
        const auto boundsInWindow = [this](QWidget* widget) {
            return QRect(widget->mapTo(&win(), QPoint(0, 0)), widget->size());
        };
        // 1280x800 is the window the fixture uses, 1536x864 the laptop default it was designed
        // against, and 1080x720 the smallest frame the window itself allows.
        const QList<QSize> sizes{QSize(1080, 720), QSize(1280, 800), QSize(1536, 864)};
        for (const UiLanguage language : {UiLanguage::English, UiLanguage::Arabic}) {
            chooseLanguage(language);
            QTRY_VERIFY_WITH_TIMEOUT(LanguageManager::instance().language() == language, 2000);
            const bool mirrored = language == UiLanguage::Arabic;
            QTRY_COMPARE_WITH_TIMEOUT(QGuiApplication::layoutDirection(),
                                      mirrored ? Qt::RightToLeft : Qt::LeftToRight, 2000);
            for (const QSize& size : sizes) {
                win().resize(size);
                QApplication::processEvents();
                const QRect side = boundsInWindow(sidebar);
                const QRect page = boundsInWindow(content);
                const QString where = QStringLiteral("%1x%2 in %3")
                                          .arg(size.width()).arg(size.height())
                                          .arg(mirrored ? QStringLiteral("Arabic") : QStringLiteral("English"));
                QVERIFY2(side.width() > 0 && page.width() > 0, qPrintable(QStringLiteral("a column collapsed at ") + where));
                QVERIFY2(side.top() < page.bottom() && page.top() < side.bottom(),
                         qPrintable(QStringLiteral("the sidebar and the page stopped sharing rows at ") + where));
                if (mirrored)
                    QVERIFY2(page.right() < side.left(),
                             qPrintable(QStringLiteral("the page was not mirrored to the left of the sidebar at ") + where));
                else
                    QVERIFY2(side.right() < page.left(),
                             qPrintable(QStringLiteral("the sidebar was not left of the page at ") + where));
                QVERIFY2(side.left() >= -1 && side.right() <= win().width(),
                         qPrintable(QStringLiteral("the sidebar left the window at ") + where));
            }
        }
        chooseLanguage(UiLanguage::English);
        QTRY_VERIFY_WITH_TIMEOUT(LanguageManager::instance().language() == UiLanguage::English, 2000);
        win().resize(1280, 800);
        QApplication::processEvents();
    }

    void languageSwitchTranslatesTheShellAndUsesRtl() {
        go(0);
        QMenu* languageMenu = win().settingsButton()->menu()->findChild<QMenu*>(QStringLiteral("settingsLanguageMenu"));
        QVERIFY(languageMenu);
        QCOMPARE(languageMenu->actions().size(), 2);
        const QStringList englishUiFontStack = qApp->font().families();
        auto* calculatorInput = m_app->calculator->findChild<QLineEdit*>("lcdInput");
        QVERIFY(calculatorInput);
        const QStringList calculatorFontStack = calculatorInput->font().families();
        QVERIFY(englishUiFontStack.contains("Inter"));
        auto* notesWorkspace = m_app->notes->findChild<MarkdownWorkspace*>();
        QVERIFY(notesWorkspace);
        auto* notesEditor = notesWorkspace->editor();
        QCOMPARE(notesEditor->font().families(), englishUiFontStack);

        toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::Arabic);
        QCOMPARE(QGuiApplication::layoutDirection(), Qt::RightToLeft);
        QCOMPARE(qApp->font().families(), englishUiFontStack);
        QCOMPARE(calculatorInput->font().families(), calculatorFontStack);
        auto* formulaInput = m_app->solver->findChild<QLineEdit*>("lcdInput");
        auto* unitField = m_app->refraction->findChild<UnitField*>();
        QVERIFY(calculatorInput && formulaInput && unitField);
        QCOMPARE(calculatorInput->layoutDirection(), Qt::LeftToRight);
        QCOMPARE(formulaInput->layoutDirection(), Qt::LeftToRight);
        QCOMPARE(unitField->edit()->layoutDirection(), Qt::LeftToRight);
        QCOMPARE(m_app->dashboard->findChild<QLabel*>("pageTitle")->text(), QString("لوحة التحكم"));
        QVERIFY(findButton(m_app->dashboard, "حفظ"));
        auto* exportButton = m_app->dashboard->findChild<QToolButton*>("exportMenu");
        QVERIFY(exportButton);
        QCOMPARE(exportButton->text(), QString("تصدير"));
        QVERIFY2(win().windowTitle() == QStringLiteral("PhysicsOpticalAssistant"),
                 "the window title stays the untranslated brand name in Arabic");

        // First return to English, then select TIR and switch languages while that screen is open.
        go(0);
        toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::English);
        QCOMPARE(QGuiApplication::layoutDirection(), Qt::LeftToRight);
        goTo(m_app->refraction);
        click(findButton(m_app->refraction, "TIR"));
        toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::Arabic);
        QCOMPARE(QGuiApplication::layoutDirection(), Qt::RightToLeft);
        QApplication::processEvents();
        QVERIFY(win().activityLog()->item(0)->text().contains("فُتحت صفحة"));
        QVERIFY(expandVisibleResultDetails(m_app->refraction) > 0);
        QToolButton* arabicDetailsToggle = nullptr;
        for (QToolButton* toggle : m_app->refraction->findChildren<QToolButton*>("resultDetailsToggle"))
            if (toggle->isVisibleTo(m_app->refraction)) { arabicDetailsToggle = toggle; break; }
        QVERIFY(arabicDetailsToggle);
        QCOMPARE(arabicDetailsToggle->text(), QString("تفاصيل الحساب والملاحظات"));

        bool hasArabicTirResult = false;
        int checkedRegisterLabels = 0;
        for (QLabel* label : m_app->refraction->findChildren<QLabel*>()) {
            const QString objectName = label->objectName();
            if (!(objectName == "regTitle" || objectName == "regLine" || objectName == "regExtra" ||
                  objectName == "regCaption" || objectName == "regBig" || objectName == "regFoot") ||
                !label->isVisibleTo(m_app->refraction)) continue;
            ++checkedRegisterLabels;
            QVERIFY2(label->wordWrap(), qPrintable("Register label does not wrap: " + label->text()));
            if (objectName == "regTitle")
                QCOMPARE(label->font().families(), englishUiFontStack);
            else
                QVERIFY(label->font().families().contains("JetBrains Mono"));
            if (objectName != "regTitle") QVERIFY(label->alignment().testFlag(Qt::AlignRight));
            if (label->text().contains("الانعكاس الكلي الداخلي")) hasArabicTirResult = true;
            if (label->hasHeightForWidth()) {
                const int requiredHeight = label->heightForWidth(label->width());
                QVERIFY2(label->height() >= requiredHeight,
                         qPrintable(QStringLiteral("clipped register label %1: %2x%3, needs %4; parent %5 %6x%7; text=%8")
                                        .arg(objectName).arg(label->width()).arg(label->height()).arg(requiredHeight)
                                        .arg(label->parentWidget() ? label->parentWidget()->objectName() : QString())
                                        .arg(label->parentWidget() ? label->parentWidget()->width() : -1)
                                        .arg(label->parentWidget() ? label->parentWidget()->height() : -1)
                                        .arg(label->text())));
            }
        }
        QVERIFY(checkedRegisterLabels > 0);
        QVERIFY2(hasArabicTirResult, "the Arabic TIR result is missing from the calculation registers");

        go(0);
        toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::English);
        QCOMPARE(QGuiApplication::layoutDirection(), Qt::LeftToRight);
        QVERIFY(win().activityLog()->item(0)->text().contains("Opened"));
        QCOMPARE(m_app->dashboard->findChild<QLabel*>("pageTitle")->text(), QString("Dashboard"));
        QVERIFY(findButton(m_app->dashboard, "Save"));
        QVERIFY2(win().windowTitle() == QStringLiteral("PhysicsOpticalAssistant"),
                 "the window title stays the brand name back in English");
    }
    void calculatorExportMenuRoutesAllFormats() {
        goTo(m_app->calculator);
        auto* exportButton = m_app->calculator->findChild<QToolButton*>("exportMenu");
        QVERIFY(exportButton && exportButton->menu());
        const auto actions = exportButton->menu()->actions();
        QCOMPARE(actions.size(), 3);

        actions[0]->trigger();
        QCOMPARE(win().currentPage(), idx(m_app->exportPage));
        QVERIFY(m_app->reportPage->isVisibleTo(&win()));             // PDF report pane of the same page
        actions[1]->trigger();
        QCOMPARE(win().currentPage(), idx(m_app->exportPage));
        auto* formatTabs = m_app->exportPage->findChild<ModeTabs*>("seriesFormatTabs");
        auto* paneTabs = m_app->exportPage->findChild<ModeTabs*>("exportModeTabs");
        QVERIFY(formatTabs && paneTabs);
        QCOMPARE(paneTabs->current(), 0);
        QCOMPARE(formatTabs->current(), 0);                         // Excel selected before the destination opens
        actions[2]->trigger();
        QCOMPARE(win().currentPage(), idx(m_app->exportPage));
        QCOMPARE(paneTabs->current(), 0);
        QCOMPARE(formatTabs->current(), 1);                         // CSV selected before the destination opens
    }

    void newScreensCalculateAndSendToNotes() {
        goTo(m_app->newton);
        const int runs = m_app->context().log.savedCalculations();
        click(findControl(m_app->newton, "calculate"));
        QCOMPARE(m_app->context().log.savedCalculations(), runs + 1);
        QCOMPARE(QString::fromStdString(m_app->context().log.runs().back().experiment), QString("Newton's Rings"));
        auto* w = workspace();
        w->setMarkdown("");
        m_app->context().setNotes("");
        goTo(m_app->newton);
        click(findButton(m_app->newton, "Send to Notes"));
        const QString notes = QString::fromStdString(m_app->context().log.notes());
        QVERIFY2(notes.contains("### Newton's Rings"), qPrintable(notes));
        QVERIFY(notes.contains("1.5492 mm") && notes.contains("λ = 600 nm"));
        QCOMPARE(workspace()->markdown(), notes);                                  // the notes page reloaded the appended text
    }

    void allTwelveExperimentsShareLayoutAndSendToNotes() {
        const std::vector<std::pair<QWidget*, QString>> experiments{
            {m_app->refraction, "Refraction & TIR"}, {m_app->lenses, "Lenses & Mirrors"},
            {m_app->prisms, "Prisms"}, {m_app->wave, "Wave Interference"},
            {m_app->polarization, "Malus' law"}, {m_app->brewster, "Brewster angle"},
            {m_app->singleSlit, "Single-Slit Diffraction"}, {m_app->grating, "Diffraction Grating"},
            {m_app->thinFilm, "Thin-Film Interference"}, {m_app->michelson, "Michelson Interferometry"},
            {m_app->newton, "Newton's Rings"}, {m_app->thickLens, "Thick Lens & Aberration"}
        };
        AppContext& context = m_app->context();
        const QString previousNotes = QString::fromStdString(context.log.notes());
        context.setNotes("");
        for (const auto& [page, name] : experiments) {
            goTo(page);
            auto* title = page->findChild<QLabel*>("pageTitle");
            auto* subtitle = page->findChild<QLabel*>("pageSubtitle");
            QVERIFY(title && subtitle);
            QVERIFY2(title->text() == name,
                     qPrintable(QStringLiteral("%1 page title was '%2'").arg(name, title->text())));
            QVERIFY2(!subtitle->text().contains("EXPERIMENT", Qt::CaseInsensitive), qPrintable(subtitle->text()));
            const auto canvases = page->findChildren<GridCanvas*>();
            QVERIFY2(!canvases.isEmpty(), qPrintable(QStringLiteral("%1 has no optical visualization canvas").arg(name)));
            for (GridCanvas* canvas : canvases)
                QVERIFY2(canvas->backgroundGrid(), qPrintable(QStringLiteral("%1 diagram is missing its background grid").arg(name)));
            // A chart is optional per page: Lenses & Mirrors deliberately has none since the
            // responsive redesign gave mirror mode the whole center workspace (pinned by
            // prismAndImagingDiagramsUseSmoothGridAndResponsiveSizing). Any chart a page does
            // carry must keep its background grid.
            auto* chart = page->findChild<LineChart*>();
            QVERIFY2(!chart || chart->backgroundGrid(), qPrintable(QStringLiteral("%1 chart is missing its background grid").arg(name)));

            auto* calculate = findControl(page, "calculate");
            auto* stop = findControl(page, "stopSimulation");
            auto* send = page->findChild<QPushButton*>("sendToNotes");
            auto* reset = findControl(page, "resetParameters");
            QVERIFY2(calculate && stop && send && reset && send->isVisibleTo(&win()),
                     qPrintable(QStringLiteral("%1 footer controls: calc=%2 stop=%3 send=%4 reset=%5 sendVisible=%6 sendVisibleToWin=%7 sendGeo=%8x%9@%10,%11")
                                    .arg(name).arg(bool(calculate)).arg(bool(stop)).arg(bool(send)).arg(bool(reset))
                                    .arg(send ? bool(send->isVisible()) : false)
                                    .arg(send ? bool(send->isVisibleTo(&win())) : false)
                                    .arg(send ? send->width() : 0).arg(send ? send->height() : 0)
                                    .arg(send ? send->x() : 0).arg(send ? send->y() : 0)));
            // The footer pairs the simulation controls on the primary row (Calculate · Stop) and
            // the secondary actions on the row below (Reset parameters · Send to Notes), identically
            // on every experiment page.
            QVERIFY2(calculate->geometry().top() == stop->geometry().top(),
                     qPrintable(QStringLiteral("%1 primary action row geometry: calculate y=%2, stop y=%3")
                                    .arg(name).arg(calculate->geometry().top()).arg(stop->geometry().top())));
            QVERIFY2(reset->geometry().top() == send->geometry().top(),
                     qPrintable(QStringLiteral("%1 secondary action row geometry: reset y=%2, notes y=%3")
                                    .arg(name).arg(reset->geometry().top()).arg(send->geometry().top())));
            QVERIFY2(send->geometry().top() > calculate->geometry().top(),
                     qPrintable(QStringLiteral("%1 action rows out of order: calculate y=%2, notes y=%3")
                                    .arg(name).arg(calculate->geometry().top()).arg(send->geometry().top())));
            click(reset);
            const int before = context.log.savedCalculations();
            click(calculate);
            QVERIFY2(context.log.savedCalculations() == before + 1,
                     qPrintable(QStringLiteral("%1 saved-count delta: before=%2 after=%3")
                                    .arg(name).arg(before).arg(context.log.savedCalculations())));
            click(send);
            const QString notes = QString::fromStdString(context.log.notes());
            QVERIFY2(notes.contains("### " + name), qPrintable("notes missing for " + name + ": " + notes));
        }
        context.setNotes(previousNotes);
        workspace()->setMarkdown(previousNotes);
    }

    void newScreensPauseOnInvalidInputAndRestore() {
        goTo(m_app->newton);
        auto fields = m_app->newton->findChildren<UnitField*>();                    // λ, R, m
        auto* calculate = findControl(m_app->newton, "calculate");
        QVERIFY(calculate);
        typeInto(fields[2], "2.5");                                                  // order must be an integer
        QTRY_VERIFY_WITH_TIMEOUT(!calculate->isEnabled(), 1500);
        auto* restore = findControl(m_app->newton, "restoreInput");
        QVERIFY2(restore, "no Restore button");
        QVERIFY(m_app->newton->isPaused());
        QVERIFY(!win().findChild<QLabel*>("engineStatusIndicator"));
        auto* pausedStatus = win().statusBar()->findChild<QLabel*>(QStringLiteral("statusText"));
        QVERIFY(pausedStatus);
        QCOMPARE(pausedStatus->text(), QStringLiteral("Paused"));
        QVERIFY(pausedStatus->property("error").toBool());
        click(restore);
        QTRY_VERIFY_WITH_TIMEOUT(calculate->isEnabled(), 1500);
        QCOMPARE(fields[2]->text(), QString("4"));
        QVERIFY(!win().findChild<QLabel*>("engineStatusIndicator"));

        goTo(m_app->grating);
        click(findControl(m_app->grating, "resetParameters"));
        UnitField* gratingOrder = nullptr;
        for (auto* field : m_app->grating->findChildren<UnitField*>())
            if (field->property("fieldId").toString() == QLatin1String("m")) gratingOrder = field;
        QVERIFY(gratingOrder);
        typeInto(gratingOrder, "4");                                                // order 4 has no real angle
        QTRY_VERIFY_WITH_TIMEOUT(m_app->grating->isPaused(), 1500);
        click(findControl(m_app->grating, "restoreInput"));
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->grating, 0), QString("+17.4576°"), 1500);
    }
    void gratingSpinnerSteps() {
        goTo(m_app->grating);
        click(findControl(m_app->grating, "resetParameters"));
        UnitField* gratingOrder = nullptr;
        for (auto* field : m_app->grating->findChildren<UnitField*>())
            if (field->property("fieldId").toString() == QLatin1String("m")) gratingOrder = field;
        QVERIFY(gratingOrder);
        click(gratingOrder->findChild<QWidget*>("spinUp"));
        QCOMPARE(gratingOrder->text(), QString("+2"));
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->grating, 0), QString("+36.8699°"), 1500);
        click(gratingOrder->findChild<QWidget*>("spinDown"));
        click(m_app->grating->findChild<QPushButton*>());                            // harmless: any button
    }

    // ------------------------------------------------------------------ scientific keyboard + Equation Lab
    QPushButton* sciKey(ScientificKeyboard* k, const QString& legend) {
        for (auto* b : k->findChildren<QPushButton*>()) {
            if (b->property("legend").toString() != legend || !b->isVisibleTo(k->window())) continue;
            for (QWidget* ancestor = b->parentWidget(); ancestor && ancestor != k; ancestor = ancestor->parentWidget()) {
                if (auto* scroll = qobject_cast<QScrollArea*>(ancestor)) {
                    scroll->ensureWidgetVisible(b, 0, ThemeManager::scaled(4));
                    QApplication::processEvents();
                    break;
                }
            }
            return b;
        }
        return nullptr;
    }
    void equationLabEmptyStateAndDiagnosticsAreReadable() {
        goTo(m_app->equationLab);
        auto* source = m_app->equationLab->source();
        auto* position = m_app->equationLab->findChild<QLabel*>(QStringLiteral("eqSourcePosition"));
        QLabel* diagnostic = nullptr;
        for (QLabel* label : m_app->equationLab->findChildren<QLabel*>(QStringLiteral("eqParseDiagnostic")))
            if (label->property("hasDiagnosticError").isValid()) diagnostic = label;
        QVERIFY(source && position && diagnostic);
        QVERIFY(source->isVisibleTo(m_app->equationLab));
        QVERIFY(source->toPlainText().isEmpty());
        QCOMPARE(source->placeholderText(), LanguageManager::instance().text(QStringLiteral(
            "Type a LaTeX equation here. Example: r_m = \\sqrt{\\frac{m\\lambda R}{n}}")));
        QCOMPARE(position->text(), QStringLiteral("Line 1 · Column 1"));

        source->setPlainText(QStringLiteral("\n  \\frac{1}"));
        QTextCursor end = source->textCursor();
        end.movePosition(QTextCursor::End);
        source->setTextCursor(end);
        QTRY_COMPARE_WITH_TIMEOUT(diagnostic->property("diagnosticLine").toInt(), 2, 2000);
        QCOMPARE(diagnostic->property("diagnosticColumn").toInt(), 11);
        QVERIFY(diagnostic->text().contains(QStringLiteral("line 2, column 11"), Qt::CaseInsensitive));
        QCOMPARE(position->text(), QStringLiteral("Line 2 · Column 11"));
        const auto decorations = source->extraSelections();
        QVERIFY(!decorations.isEmpty());
        QCOMPARE(decorations.back().format.underlineStyle(), QTextCharFormat::WaveUnderline);

        chooseLanguage(UiLanguage::Arabic);
        QVERIFY(LanguageManager::instance().isArabic());
        QVERIFY(source->placeholderText().contains(QStringLiteral("اكتب معادلة")));
        QVERIFY(position->text().contains(QStringLiteral("السطر 2 · العمود 11")));
        QVERIFY(diagnostic->text().contains(QStringLiteral("غير صالحة")));
        chooseLanguage(UiLanguage::English);
        QCOMPARE(position->text(), QStringLiteral("Line 2 · Column 11"));

        source->setPlainText(QStringLiteral("1 + 1\n2 + 3"));
        QTextCursor activeLine = source->textCursor();
        activeLine.movePosition(QTextCursor::End);
        source->setTextCursor(activeLine);
        QTRY_COMPARE_WITH_TIMEOUT(m_app->equationLab->resultText(), QStringLiteral("5.0000"), 2000);
        QCOMPARE(position->text(), QStringLiteral("Line 2 · Column 6"));
    }

    void equationLabKeyboardPreservesSelectionAcrossCategoriesAndVisibility() {
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        auto* source = lab->source();
        auto* keyboard = lab->keyboard();
        auto* toggle = lab->findChild<QToolButton*>(QStringLiteral("fmtAccent"));
        QVERIFY(source && keyboard && toggle);
        QCOMPARE(keyboard->currentCategory(), 0);
        QVERIFY(!keyboard->isVisible());
        QVERIFY(!toggle->isChecked());
        QCOMPARE(toggle->text(), LanguageManager::instance().text(QStringLiteral("Keyboard · closed")));

        source->setPlainText(QStringLiteral("abcd"));
        QTextCursor endCaret(source->document());
        endCaret.setPosition(3);
        source->setTextCursor(endCaret);
        QTextCursor selection = source->textCursor();
        selection.setPosition(1);
        selection.setPosition(3, QTextCursor::KeepAnchor); // keep the caret at 3, but select "bc"
        source->setTextCursor(selection);
        QCOMPARE(source->textCursor().selectedText(), QStringLiteral("bc"));
        auto* keyboardCaption = keyboard->findChild<QLabel*>(QStringLiteral("lcdCaption"));
        QVERIFY(keyboardCaption);
        QCOMPARE(keyboardCaption->text().trimmed(), QStringLiteral("Line 1 · Column 4"));

        click(toggle);
        QVERIFY(keyboard->isVisible());
        QVERIFY(toggle->isChecked());
        QCOMPARE(toggle->text(), LanguageManager::instance().text(QStringLiteral("Keyboard · open")));
        click(findButton(keyboard, QStringLiteral("Math operators")));
        QCOMPARE(keyboard->currentCategory(), 1);
        QCOMPARE(source->textCursor().selectedText(), QStringLiteral("bc"));
        click(sciKey(keyboard, QStringLiteral("/")));
        QCOMPARE(keyboard->pending(), QStringLiteral("\\frac{}{}"));
        click(findButton(keyboard, QStringLiteral("Functions")));
        QCOMPARE(keyboard->currentCategory(), 2);
        QCOMPARE(source->textCursor().selectedText(), QStringLiteral("bc"));

        click(toggle); // closing the dock must not discard the selection, category, or pending key
        QVERIFY(!keyboard->isVisible());
        QVERIFY(!toggle->isChecked());
        QCOMPARE(toggle->text(), LanguageManager::instance().text(QStringLiteral("Keyboard · closed")));
        QCOMPARE(keyboard->currentCategory(), 2);
        QCOMPARE(keyboard->pending(), QStringLiteral("\\frac{}{}"));
        QCOMPARE(source->textCursor().selectedText(), QStringLiteral("bc"));

        click(toggle);
        QVERIFY(keyboard->isVisible());
        QCOMPARE(keyboard->currentCategory(), 2);
        QCOMPARE(keyboard->pending(), QStringLiteral("\\frac{}{}"));
        QCOMPARE(source->textCursor().selectedText(), QStringLiteral("bc"));
        click(findButton(keyboard, QStringLiteral("INSERT / ENTER  ↵")));
        QCOMPARE(source->toPlainText(), QStringLiteral("a\\frac{}{}d"));
        QCOMPARE(source->textCursor().position(), source->toPlainText().indexOf(QStringLiteral("{}")) + 1);
        QVERIFY(source->hasFocus());
        QVERIFY(keyboard->pending().isEmpty());
        QCOMPARE(keyboard->currentCategory(), 2);
    }

    void equationLabTemplatesAppendOnTheirOwnLine() {
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        auto* source = lab->source();
        auto* templates = lab->findChild<QToolButton*>(QStringLiteral("eqFormulasButton"));
        QVERIFY(source && templates && templates->menu());
        source->setPlainText(QStringLiteral("existing = 1"));
        source->moveCursor(QTextCursor::Start);
        QAction* newtonRings = nullptr;
        for (QAction* action : templates->menu()->actions())
            if (action->text() == QStringLiteral("Newton's rings")) newtonRings = action;
        QVERIFY(newtonRings);
        newtonRings->trigger();
        QCOMPARE(source->toPlainText(), QStringLiteral("existing = 1\nr_m = \\sqrt{\\frac{m\\lambda R}{n}}"));
        QCOMPARE(source->textCursor().position(), source->toPlainText().size());
        QVERIFY(source->hasFocus());
    }

    void equationLabEvaluatesTheDesignExample() {
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        lab->source()->setPlainText("r_m = \\sqrt{\\frac{m\\lambda R}{n}}");
        QTRY_COMPARE_WITH_TIMEOUT(lab->resultText(), QString("r_m = 1.5492 mm"), 2000);
        QCOMPARE(lab->variablesTable()->rowCount(), 5);                              // r_m, m, lambda, R, n
        auto* variables = lab->variablesTable();
        auto* outputValue = variables->item(0, 1);
        auto* knownValue = variables->item(1, 1);
        auto* renderedSymbol = qobject_cast<LatexWidget*>(variables->cellWidget(0, 0));
        QVERIFY(outputValue && knownValue && renderedSymbol);
        QCOMPARE(variables->item(0, 0)->data(Qt::UserRole).toString(), QStringLiteral("r_m"));
        QCOMPARE(renderedSymbol->latex(), QStringLiteral("r_{m}"));
        QVERIFY(!(outputValue->flags() & Qt::ItemIsEditable));
        QCOMPARE(outputValue->text(), QStringLiteral("1.5492"));
        QVERIFY(variables->item(0, 2)->flags() & Qt::ItemIsEditable); // even outputs accept a display unit
        QVERIFY(knownValue->flags() & Qt::ItemIsEditable);
        QVERIFY(variables->item(1, 2)->flags() & Qt::ItemIsEditable);
        auto* resultUnits = lab->findChild<QLabel*>(QStringLiteral("eqResultUnits"));
        QVERIFY(resultUnits);
        QCOMPARE(resultUnits->text(), QStringLiteral("Result unit: mm"));
        QStringList equationSections;
        for (QLabel* label : lab->findChildren<QLabel*>())
            if (label->property("equationSectionLabel").toBool()) equationSections << label->text();
        QVERIFY(equationSections.contains(QStringLiteral("Rendered equation")));
        QVERIFY(equationSections.contains(QStringLiteral("Substituted values")));
        QVERIFY(equationSections.contains(QStringLiteral("Computed result")));
        auto* substitutionLabel = lab->findChild<QLabel*>(QStringLiteral("eqSubstitution"));
        QVERIFY(substitutionLabel && substitutionLabel->isVisibleTo(lab));
        QCOMPARE(lab->variablesTable()->item(1, 0)->text(), QString("m"));
        knownValue->setText(QStringLiteral("not-a-number"));
        QTRY_VERIFY_WITH_TIMEOUT(!lab->parsed(), 2000);
        QVERIFY(lab->resultText().isEmpty());
        QVERIFY(resultUnits->text().isEmpty());
        QCOMPARE(variables->item(1, 3)->text(), QStringLiteral("Invalid value"));
        auto* m = variables->item(1, 1); // the table is rebuilt after validation, so reacquire its cell
        QVERIFY(m);
        variables->editItem(m); // exercise the real table delegate, not only itemChanged plumbing
        QTRY_VERIFY_WITH_TIMEOUT(variables->findChild<QLineEdit*>() != nullptr, 1000);
        auto* valueEditor = variables->findChild<QLineEdit*>();
        QVERIFY(valueEditor);
        valueEditor->selectAll();
        QTest::keyClicks(valueEditor, "9");
        QTest::keyClick(valueEditor, Qt::Key_Return);
        QTRY_COMPARE_WITH_TIMEOUT(lab->resultText(), QString("r_m = 2.3238 mm"), 2000);
        lab->source()->setPlainText("\\frac{1}{s} + \\frac{1}{s'} = \\frac{1}{f}");
        QTRY_VERIFY_WITH_TIMEOUT(lab->parsed(), 2000);
        lab->source()->setPlainText("\\frac{1}");
        QTRY_VERIFY_WITH_TIMEOUT(!lab->parsed(), 2000);                              // syntax error is reported, not a crash
    }
    /// A unit the table cannot read stops the evaluation instead of converting as 1. That fallback is
    /// correct for a bare SI spelling, which is why it hid a real error for so long: `0.025 1/cm` used
    /// to be multiplied by 1 and reported as a 40 m focal length. The refusal has to reach the screen,
    /// name the field, and leave the result empty rather than showing a number from a made-up factor.
    void equationLabRefusesAUnitItCannotConvert() {
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        auto* units = lab->variablesTable();
        const auto setColumn = [&](const QString& symbol, int column, const QString& text) {
            for (int row = 0; row < units->rowCount(); ++row)
                if (units->item(row, 0) && units->item(row, 0)->text() == symbol) {
                    units->item(row, column)->setText(text);
                    return true;
                }
            return false;
        };
        const auto setUnit = [&](const QString& symbol, const QString& unit) {
            return setColumn(symbol, 2, unit);
        };
        const auto statusFor = [&](const QString& symbol) {
            for (int row = 0; row < units->rowCount(); ++row)
                if (units->item(row, 0) && units->item(row, 0)->text() == symbol && units->item(row, 3))
                    return units->item(row, 3)->text();
            return QString();
        };

        // The left-hand side is empty, so `d_i` is the output and the other two are known values: an
        // equation with every field filled has no output to solve for and shows no result at all. The
        // rows are awaited rather than `parsed()`, which may already be true from earlier state, and
        // then the table would still hold the previous equation's symbols.
        lab->source()->setPlainText("d_i = \\frac{f \\cdot s}{s - f}");
        QTRY_VERIFY_WITH_TIMEOUT(units->rowCount() == 3, 2000);         // d_i, f, s
        // f = 10 cm and s = 30 cm: a real image at 15 cm, so "still evaluates" checks a value rather
        // than a degenerate one. Equal values would divide by zero and say nothing about the units.
        QVERIFY(setColumn("f", 1, "10"));
        QVERIFY(setColumn("s", 1, "30"));
        QVERIFY(setUnit("f", "cm"));
        QVERIFY(setUnit("s", "cm"));                                   // a length the table does know
        lab->evaluate();
        QVERIFY(lab->parsed());                                        // ... still evaluates
        // The page shows SI, not the unit the student typed: 10 cm and 30 cm become 0.1 m and 0.3 m,
        // and d_i = 0.15 m. Compared as a number rather than as "d_i = 0.1500", so a change to the
        // display precision does not fail a test about units.
        const QString result = lab->resultText();
        QVERIFY2(result.startsWith("d_i = "), qPrintable(result));
        QVERIFY2(std::fabs(result.mid(6).toDouble() - 0.15) < 1e-6, qPrintable(result));

        QVERIFY(setUnit("s", "furlong"));                              // a length it does not
        lab->evaluate();
        QVERIFY(!lab->parsed());                                       // refused, not converted as 1
        QCOMPARE(statusFor(QStringLiteral("s")), QStringLiteral("Invalid unit"));
        QVERIFY(lab->resultText().isEmpty());                          // and no number reaches the screen

        QVERIFY(setUnit("s", "1/1/cm"));                              // nested reciprocals are not supported
        lab->evaluate();
        QVERIFY(!lab->parsed());
        QVERIFY(lab->resultText().isEmpty());

        QVERIFY(setUnit("s", ""));                                     // an empty unit is still fine
        lab->evaluate();
        QVERIFY(lab->parsed());

        QVERIFY(setUnit("s", "cm"));
        QVERIFY(setUnit("d_i", "furlong"));                           // output units are validated too
        lab->evaluate();
        QVERIFY(!lab->parsed());
        QVERIFY(lab->resultText().isEmpty());
        QVERIFY(setUnit("d_i", "mm"));
        lab->evaluate();
        QVERIFY(lab->parsed());
        QVERIFY2(lab->resultText().startsWith("d_i = 150.0000 mm"), qPrintable(lab->resultText()));

        lab->source()->setPlainText("x + 1");                          // bare-expression path
        QTRY_VERIFY_WITH_TIMEOUT(units->rowCount() == 1 && units->item(0, 0)->text() == "x", 2000);
        QVERIFY(setColumn("x", 1, "2"));
        QVERIFY(setUnit("x", "cm"));
        lab->evaluate();
        QVERIFY(lab->parsed());
        QVERIFY2(std::fabs(lab->resultText().trimmed().toDouble() - 1.02) < 1e-6, qPrintable(lab->resultText()));
        QVERIFY(setUnit("x", "furlong"));
        lab->evaluate();
        QVERIFY(!lab->parsed());
        QVERIFY(lab->resultText().isEmpty());
    }
    void equationLabConvertsCustomDensityAndMolarityUnits() {
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        auto* units = lab->variablesTable();
        const auto setColumn = [&](const QString& symbol, int column, const QString& text) {
            for (int row = 0; row < units->rowCount(); ++row)
                if (units->item(row, 0) && units->item(row, 0)->text() == symbol) {
                    units->item(row, column)->setText(text);
                    return true;
                }
            return false;
        };
        const auto setValue = [&](const QString& symbol, const QString& value) {
            return setColumn(symbol, 1, value);
        };
        const auto setUnit = [&](const QString& symbol, const QString& unit) {
            return setColumn(symbol, 2, unit);
        };

        lab->source()->setPlainText("d = \\frac{1}{N}");
        QTRY_VERIFY_WITH_TIMEOUT(units->rowCount() == 2 && units->item(0, 0)->text() == "d" &&
                                 units->item(1, 0)->text() == "N", 2000);
        QVERIFY(setValue("N", "5000"));
        QVERIFY(setUnit("N", "lines/cm"));
        QVERIFY(setUnit("d", "mm"));
        lab->evaluate();
        QVERIFY(lab->parsed());
        QCOMPARE(lab->resultText(), QString("d = 0.0020 mm"));                // 5000 lines/cm = 500000 m⁻¹

        lab->source()->setPlainText("c = q");
        QTRY_VERIFY_WITH_TIMEOUT(units->rowCount() == 2 && units->item(0, 0)->text() == "c" &&
                                 units->item(1, 0)->text() == "q", 2000);
        QVERIFY(setValue("q", "1"));
        QVERIFY(setUnit("q", "mol/L"));
        QVERIFY(setUnit("c", "mol/m³"));
        lab->evaluate();
        QVERIFY(lab->parsed());
        QCOMPARE(lab->resultText(), QString("c = 1000.0000 mol/m³"));        // 1 mol/L = 1000 mol/m³
    }
    /// Equation Lab converts scale factors to SI but does not track physical dimensions. This pins
    /// the documented contract: recognized, incompatible units are still evaluated numerically, so
    /// the user remains responsible for ensuring every equation is dimensionally consistent.
    void equationLabDoesNotValidatePhysicalDimensions() {
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        auto* units = lab->variablesTable();
        const auto setColumn = [&](const QString& symbol, int column, const QString& text) {
            for (int row = 0; row < units->rowCount(); ++row)
                if (units->item(row, 0) && units->item(row, 0)->text() == symbol) {
                    units->item(row, column)->setText(text);
                    return true;
                }
            return false;
        };

        lab->source()->setPlainText("x + y");
        QTRY_VERIFY_WITH_TIMEOUT(units->rowCount() == 2 && units->item(0, 0)->text() == "x" &&
                                 units->item(1, 0)->text() == "y", 2000);
        QVERIFY(setColumn("x", 1, "2"));
        QVERIFY(setColumn("x", 2, "cm"));
        QVERIFY(setColumn("y", 1, "3"));
        QVERIFY(setColumn("y", 2, "s"));
        lab->evaluate();
        QVERIFY(lab->parsed());
        QVERIFY2(std::fabs(lab->resultText().trimmed().toDouble() - 3.02) < 1e-6,
                 qPrintable(lab->resultText()));                           // 0.02 m + 3 s is not physically valid
    }
    void equationLabPlotUsesSelectedAngleUnit() {
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        auto* units = lab->variablesTable();
        lab->source()->setPlainText("\\sin(\\theta)");   // LaTeX source: bare "sin(theta)" reads as s*i*n*(t*h*e*t*a)
        QTRY_VERIFY_WITH_TIMEOUT(units->rowCount() == 1 && units->item(0, 0)->text() == "theta", 2000);
        auto* chart = lab->findChild<LineChart*>();
        QVERIFY(chart);

        units->item(0, 2)->setText("deg");
        lab->evaluate();
        QVERIFY(lab->parsed());
        QCOMPARE(chart->xAxisMinimum(), 0.0);
        QCOMPARE(chart->xAxisMaximum(), 360.0);
        QCOMPARE(chart->xAxisLabel(), QString("theta (°)"));
        QVERIFY(chart->series().size() == 1 && chart->series().first().points.size() == 401);
        QVERIFY(std::fabs(chart->series().first().points.at(100).y() - 1.0) < 1e-12); // x = 90° → π/2 rad

        units->item(0, 2)->setText("rad");
        lab->evaluate();
        QVERIFY(lab->parsed());
        QCOMPARE(chart->xAxisMinimum(), 0.0);
        QVERIFY(std::fabs(chart->xAxisMaximum() - 2.0 * std::numbers::pi) < 1e-12);
        QCOMPARE(chart->xAxisLabel(), QString("theta (rad)"));
        QVERIFY(chart->series().size() == 1 && chart->series().first().points.size() == 401);
        QVERIFY(std::fabs(chart->series().first().points.at(100).y() - 1.0) < 1e-12); // x = π/2 rad
    }
    void equationLabSavesTypedEquationsAfterAPause() {
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        const QString first = "r_m = \\sqrt{\\frac{m\\lambda R}{n}}";
        const QString second = "\\frac{1}{f} = \\frac{1}{d_o} + \\frac{1}{d_i}";
        lab->source()->setPlainText(first + "\n" + second);
        QCOMPARE(m_app->context().log.equations().size(), std::size_t{2});      // in memory at once
        QVERIFY(m_app->context().equationsSavePending());                       // ... and written after a pause, not per keystroke
        QVERIFY(m_app->context().saveSession());                                // Ctrl+S, a run or the notes write them now and cancel the pending write
        QVERIFY(!m_app->context().equationsSavePending());
        lab->source()->setPlainText(second + "\n" + first);                     // a later edit is debounced again
        QVERIFY(m_app->context().equationsSavePending());
        QTRY_VERIFY_WITH_TIMEOUT(!m_app->context().equationsSavePending(), 10000);
        App restarted(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});                     // nothing else saved the session in between
        const std::vector<std::string> stored = restarted.context().log.equations();
        QCOMPARE(stored.size(), std::size_t{2});
        QCOMPARE(QString::fromStdString(stored[0]), second);
        QCOMPARE(QString::fromStdString(stored[1]), first);
        QCOMPARE(restarted.equationLab->source()->toPlainText(), second + "\n" + first);   // the restored page shows them again
    }
    /// Settings ▸ "Back up user data…": the snapshot carries what is still on screen (Equation Lab
    /// text waiting for its pause, the field values of the page that is showing), is one
    /// self-contained file, is never overwritten, and the restore procedure of docs/USER_DATA.md
    /// starts the application from it.
    void backupUserDataWritesARestorableSnapshot() {
        const QString equation = "E = h\\nu";
        const QString note = "A note that only the backup has written so far.";
        goTo(m_app->studyHub);
        m_app->studyHub->selectSection(1);
        auto* hubNotes = m_app->studyHub->notesEditor();
        QVERIFY(hubNotes);
        hubNotes->setPlainText(note);                                   // written 650 ms later, or when the page is flushed

        goTo(m_app->refraction);
        const auto fields = m_app->refraction->findChildren<UnitField*>();
        QVERIFY(fields.size() >= 3);
        typeInto(fields[0], "1.77");                                    // n₁: the page saves its fields on a page switch or on close
        m_app->equationLab->source()->setPlainText(equation);           // written 1.5 s after the last keystroke
        QVERIFY(m_app->context().equationsSavePending());

        const QString backupPath = m_tmp->filePath("user-data-backup.sqlite3");
        QVERIFY2(win().backupUserData(backupPath), qPrintable(win().statusLeftText()));
        QCOMPARE(win().statusLeftText(), QString(" ") + backupPath);
        QVERIFY(!m_app->context().equationsSavePending());               // the flush wrote the pending equations
        QVERIFY(QFileInfo::exists(backupPath));
        QVERIFY2(!QFileInfo::exists(backupPath + "-wal") && !QFileInfo::exists(backupPath + "-shm"),
                 "the backup is one self-contained file");
        QFile backupFile(backupPath);
        QVERIFY(backupFile.open(QIODevice::ReadOnly));
        const QByteArray snapshot = backupFile.readAll();
        backupFile.close();
        QVERIFY(!win().backupUserData(backupPath));                      // an existing file is never overwritten
        QCOMPARE(win().statusLeftText(), QString(" The backup destination already exists; it will not be overwritten."));
        QFile again(backupPath);
        QVERIFY(again.open(QIODevice::ReadOnly));
        QCOMPARE(again.readAll(), snapshot);

        // Restore as docs/USER_DATA.md describes it: close the application, copy the snapshot over
        // user_data.sqlite3 of an empty data directory, start again.
        m_app.reset();
        const QString restoreDir = m_tmp->filePath("restored");
        QVERIFY(QDir().mkpath(restoreDir));
        QVERIFY(QFile::copy(backupPath, restoreDir + "/user_data.sqlite3"));
        {
            App restored(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", restoreDir + "/optics_lab.phy"});
            QCOMPARE(restored.equationLab->source()->toPlainText(), equation);
            restored.studyHub->selectSection(1);
            QCOMPARE(restored.studyHub->notesEditor()->toPlainText(), note);
            restored.window().setCurrentPage(restored.window().indexOf(restored.refraction));   // a page restores its fields when it is first opened
            QApplication::processEvents();
            const auto restoredFields = restored.refraction->findChildren<UnitField*>();
            QVERIFY(restoredFields.size() >= 3);
            QCOMPARE(restoredFields[0]->text().toDouble(), 1.77);
        }
    }
    /// Destroying the window while a field is being edited must not call back into the window.
    /// QWidget::~QWidget() closes a visible window; the field that had focus emits `edited` when
    /// it loses focus, its page recalculates and emits `stateChanged`, and a page reports through
    /// the context. The left status label is moved out of the window first, so that a status
    /// refresh arriving after ~MainWindow would change its text here (and be a use-after-free).
    void destroyingTheWindowWhileAFieldIsBeingEditedDoesNotRefreshTheStatusBar() {
        goTo(m_app->refraction);
        QLabel* statusLeft = nullptr;
        for (auto* label : win().findChildren<QLabel*>())
            if (label->property("statusRole").toString() == "left") statusLeft = label;
        QVERIFY(statusLeft);
        statusLeft->setParent(nullptr);                        // outlives the window
        const QString before = statusLeft->text();
        const auto fields = m_app->refraction->findChildren<UnitField*>();
        QVERIFY(fields.size() >= 3);
        typeInto(fields[0], "x");                              // not a number: the 350 ms live-update timer of the field is running
        m_app.reset();                                         // ... and the window is destroyed before it fires
        QCOMPARE(statusLeft->text(), before);                  // nothing wrote to the status bar after ~MainWindow
        delete statusLeft;
    }
    /// The same teardown with an edit that is a number. The page then pauses, rebuilds its
    /// result rows and re-parents the new labels into the window. Qt 6.4 closes a visible window
    /// in QWidget::~QWidget() only after taking it out of the focus chain, and re-parenting a
    /// label into such a window reads its null focus_prev (QWidgetPrivate::reparentFocusWidgets,
    /// SIGSEGV at address 0x8), so the window must be hidden before the base class starts.
    void destroyingTheWindowWhileAValidEditIsPendingDoesNotRebuildIntoADeadWindow() {
        goTo(m_app->refraction);
        QLabel* statusLeft = nullptr;
        for (auto* label : win().findChildren<QLabel*>())
            if (label->property("statusRole").toString() == "left") statusLeft = label;
        QVERIFY(statusLeft);
        statusLeft->setParent(nullptr);                        // outlives the window
        QCOMPARE(statusLeft->text(), QString("Ready"));
        const auto fields = m_app->refraction->findChildren<UnitField*>();
        QVERIFY(fields.size() >= 3);
        typeInto(fields[0], "0");                              // a number, but out of range: the page pauses and rebuilds its result rows
        m_app.reset();                                         // the window is destroyed before the 350 ms live-update timer fires
        QCOMPARE(statusLeft->text(), QString("Ready"));        // the late edit was delivered while the window was still whole
        delete statusLeft;
    }
    void scientificKeyboardWorksLikeTheDesign() {
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        // The keyboard test clears the source below; seed the design equation explicitly and
        // verify its variables before exercising the editing keys.
        lab->source()->setPlainText("r_m = \\sqrt{\\frac{m\\lambda R}{n}}");
        QTRY_COMPARE_WITH_TIMEOUT(lab->variablesTable()->rowCount(), 5, 2000);
        auto* kb = lab->keyboard();
        QToolButton* toggle = nullptr;
        for (auto* b : lab->findChildren<QToolButton*>("fmtAccent")) toggle = b;
        QVERIFY(toggle);
        click(toggle);
        QVERIFY(kb->isVisible());
        auto* shiftButton = findButton(kb, "SHIFT");
        auto* closeButton = kb->findChild<QToolButton*>(QStringLiteral("keyClose"));
        QVERIFY(shiftButton && closeButton);
        QVERIFY(shiftButton->isCheckable());
        QVERIFY(!shiftButton->isChecked());
        QAccessibleInterface* closeAccessible = QAccessible::queryAccessibleInterface(closeButton);
        QVERIFY(closeAccessible);
        QVERIFY2(closeAccessible->text(QAccessible::Name) == LanguageManager::instance().text(QStringLiteral("Close (Esc)")),
                 qPrintable(QStringLiteral("close accessible name: actual=[%1]").arg(closeAccessible->text(QAccessible::Name))));
        lab->source()->setPlainText("");
        QApplication::processEvents();
        click(sciKey(kb, "λ"));                                                       // Greek page is first
        QVERIFY2(kb->pending() == QString("\\lambda"), qPrintable(QStringLiteral("pending after lambda key: actual=[%1]").arg(kb->pending())));
        QVERIFY2(lab->source()->toPlainText().isEmpty(), qPrintable(QStringLiteral("source before INSERT: actual=[%1]").arg(lab->source()->toPlainText())));                            // nothing is inserted until INSERT
        click(findButton(kb, "INSERT / ENTER  ↵"));
        QVERIFY2(lab->source()->toPlainText() == QString("\\lambda"), qPrintable(QStringLiteral("source after INSERT: actual=[%1]").arg(lab->source()->toPlainText())));
        QVERIFY(kb->pending().isEmpty());
        QVERIFY2(lab->source()->hasFocus(), "focus must stay in the source editor");

        click(findButton(kb, "Math operators"));                                      // braces place the caret inside
        auto* numeralKey = sciKey(kb, "1");
        auto* fractionKey = sciKey(kb, "/");
        QVERIFY(numeralKey && fractionKey);
        QVERIFY2(fractionKey->width() > numeralKey->width() * 2,
                 "a sparse operator row should use its width for larger, easier-to-hit keys");
        QVERIFY(fractionKey->minimumHeight() >= ThemeManager::scaled(30));
        click(sciKey(kb, "√"));
        click(findButton(kb, "INSERT / ENTER  ↵"));
        QVERIFY2(lab->source()->toPlainText() == QString("\\lambda\\sqrt{}"), qPrintable(QStringLiteral("source after sqrt INSERT: actual=[%1]").arg(lab->source()->toPlainText())));
        QVERIFY2(lab->source()->textCursor().position() == lab->source()->toPlainText().size() - 1,
                 qPrintable(QStringLiteral("caret after sqrt INSERT: pos=%1 size=%2").arg(lab->source()->textCursor().position()).arg(lab->source()->toPlainText().size())));
        QTest::keyClick(lab->source(), 'x');
        QVERIFY2(lab->source()->toPlainText() == QString("\\lambda\\sqrt{x}"), qPrintable(QStringLiteral("source after typing x: actual=[%1]").arg(lab->source()->toPlainText())));
        click(sciKey(kb, "/"));                                                       // fraction: caret in the numerator
        QVERIFY2(kb->pending() == QString("\\frac{}{}"), qPrintable(QStringLiteral("pending after fraction key: actual=[%1]").arg(kb->pending())));
        click(findButton(kb, "AC"));
        QVERIFY2(kb->pending().isEmpty() && lab->source()->toPlainText() == "\\lambda\\sqrt{x}", "AC clears the buffer, not the equation");

        click(sciKey(kb, "2"));
        click(sciKey(kb, "xʸ"));
        QVERIFY2(kb->pending() == QString("2^{}"), qPrintable(QStringLiteral("pending after 2 and superscript key: actual=[%1]").arg(kb->pending())));
        click(findButton(kb, "⌫"));                                                   // removes the last pending token
        QVERIFY2(kb->pending() == QString("2"), qPrintable(QStringLiteral("pending after first backspace: actual=[%1]").arg(kb->pending())));
        click(findButton(kb, "⌫"));
        QVERIFY(kb->pending().isEmpty());
        const int before = lab->source()->toPlainText().size();
        click(findButton(kb, "⌫"));                                                   // empty buffer: deletes in the source
        QVERIFY2(lab->source()->toPlainText().size() == before - 1,
                 qPrintable(QStringLiteral("source size after backspace with empty pending: actual=%1 before=%2").arg(lab->source()->toPlainText().size()).arg(before)));

        const int pos = lab->source()->textCursor().position();
        click(findButton(kb, "←"));
        QVERIFY2(lab->source()->textCursor().position() == pos - 1,
                 qPrintable(QStringLiteral("caret after left arrow: actual=%1 expected=%2").arg(lab->source()->textCursor().position()).arg(pos - 1)));
        click(findButton(kb, "→"));
        QVERIFY2(lab->source()->textCursor().position() == pos,
                 qPrintable(QStringLiteral("caret after right arrow: actual=%1 expected=%2").arg(lab->source()->textCursor().position()).arg(pos)));

        click(findButton(kb, "Greek symbols"));                                       // SHIFT latches capital Greek
        click(shiftButton);
        QVERIFY(kb->shiftLatched());
        QVERIFY(shiftButton->isChecked());
        QPushButton* deltaKey = sciKey(kb, "δ");
        QVERIFY2(deltaKey && deltaKey->text() == "Δ", "SHIFT shows capital legends");
        QVERIFY2(deltaKey->accessibleName() == QString::fromUtf8("Δ"), qPrintable(QStringLiteral("shifted delta accessible name: actual=[%1]").arg(deltaKey->accessibleName())));
        click(deltaKey);
        QVERIFY2(kb->pending() == QString::fromUtf8("Δ"), qPrintable(QStringLiteral("pending after shifted delta: actual=[%1]").arg(kb->pending())));
        click(shiftButton);
        QVERIFY(!shiftButton->isChecked());
        QVERIFY2(sciKey(kb, "δ")->accessibleName() == QString::fromUtf8("δ"), qPrintable(QStringLiteral("unshifted delta accessible name: actual=[%1]").arg(sciKey(kb, "δ")->accessibleName())));
        click(findButton(kb, "AC"));

        click(findButton(kb, "Functions"));
        QPushButton* sineKey = sciKey(kb, "sin");
        QPushButton* hyperbolicSineKey = sciKey(kb, "sinh");
        QVERIFY(sineKey && hyperbolicSineKey);
        QVERIFY2(hyperbolicSineKey->width() > sineKey->width() * 2,
                 "the short final function row should not leave most of the keypad empty");
        click(sciKey(kb, "sin"));
        QVERIFY2(kb->pending() == QString("\\sin()"), qPrintable(QStringLiteral("pending after sin key: actual=[%1]").arg(kb->pending())));
        click(findButton(kb, "AC"));
        click(findButton(kb, "Variables"));
        auto* variableScroll = kb->findChild<QScrollArea*>(QStringLiteral("scientificKeyboardKeysScroll_variables"));
        QVERIFY(variableScroll);
        QVERIFY2(variableScroll->accessibleName() == QStringLiteral("Variables"), qPrintable(QStringLiteral("variables scroll accessible name: actual=[%1]").arg(variableScroll->accessibleName())));
        QPushButton* thetaOneKey = sciKey(kb, "θ₁");
        QVERIFY2(thetaOneKey && sciKey(kb, "λ₀") && sciKey(kb, "ΔOPD"),
                 "the curated PHY104 variable keys are missing common optics symbols");
        QVERIFY2(thetaOneKey->accessibleName() == QString::fromUtf8("θ₁"), qPrintable(QStringLiteral("theta1 accessible name: actual=[%1]").arg(thetaOneKey->accessibleName())));
        QVERIFY2(thetaOneKey->toolTip() == QString::fromUtf8("θ₁"), qPrintable(QStringLiteral("theta1 tooltip: actual=[%1]").arg(thetaOneKey->toolTip())));
        QAccessibleInterface* variableKeyAccessible = QAccessible::queryAccessibleInterface(thetaOneKey);
        QVERIFY(variableKeyAccessible);
        QVERIFY2(variableKeyAccessible->text(QAccessible::Name) == QString::fromUtf8("θ₁"), qPrintable(QStringLiteral("theta1 accessible interface name: actual=[%1]").arg(variableKeyAccessible->text(QAccessible::Name))));
        bool hasIrrelevantLegacyKey = false;
        for (auto* key : kb->findChildren<QPushButton*>("rkey"))
            hasIrrelevantLegacyKey |= key->property("legend").toString() == "ε₀" ||
                                      key->property("legend").toString() == "E_max";
        QVERIFY2(!hasIrrelevantLegacyKey, "the variable keypad still includes unrelated legacy keys");
        // The keypad source above ("\lambda\sqrt{}") has no variables to extract, and whether
        // the debounced evaluate() has cleared the table by now is timing, not behaviour. Assert
        // extraction using a real equation instead.
        lab->source()->setPlainText("r_m = \\sqrt{\\frac{m\\lambda R}{n}}");
        QTRY_COMPARE_WITH_TIMEOUT(lab->variablesTable()->rowCount(), 5, 2000);    // variables remain dynamically extracted in Equation Lab

        kb->setFocus();
        QTest::keyClick(kb, Qt::Key_Escape);                                           // Esc closes without inserting
        QVERIFY(!kb->isVisible() && !toggle->isChecked());
        QVERIFY2(lab->source()->hasFocus(), "Esc returns focus to the active equation editor");
        chooseLanguage(UiLanguage::Arabic);
        for (int attempt = 0; attempt < 150 && closeAccessible->text(QAccessible::Name) != QString::fromUtf8("إغلاق (Esc)"); ++attempt) {
            QApplication::processEvents();
            QTest::qWait(10);
        }
        QVERIFY2(closeAccessible->text(QAccessible::Name) == QString::fromUtf8("إغلاق (Esc)"),
                 qPrintable(QStringLiteral("close accessible name in Arabic: actual=[%1]").arg(closeAccessible->text(QAccessible::Name))));
        chooseLanguage(UiLanguage::English);
        for (int attempt = 0; attempt < 150 && closeAccessible->text(QAccessible::Name) != QStringLiteral("Close (Esc)"); ++attempt) {
            QApplication::processEvents();
            QTest::qWait(10);
        }
        QVERIFY2(closeAccessible->text(QAccessible::Name) == QStringLiteral("Close (Esc)"),
                 qPrintable(QStringLiteral("close accessible name back in English: actual=[%1]").arg(closeAccessible->text(QAccessible::Name))));
    }

    void equationLabKeyboardStaysDockedBesideVariablesAtNarrowWidths() {
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        auto* keyboard = lab->keyboard();
        auto* toggle = lab->findChild<QToolButton*>("fmtAccent");
        auto* source = lab->source();
        auto* variables = lab->variablesTable();
        QVERIFY(keyboard && toggle && source && variables);

        QString dockedReport;
        const auto dockedLayoutIsUsable = [&] {
            QApplication::processEvents();
            const QRect keyboardRect(keyboard->mapTo(lab, QPoint(0, 0)), keyboard->size());
            const QRect sourceRect(source->mapTo(lab, QPoint(0, 0)), source->size());
            const QRect variablesRect(variables->mapTo(lab, QPoint(0, 0)), variables->size());
            dockedReport = QStringLiteral("keyboard x=%1 y=%2 %3x%4 visible=%5; source h=%6 visible=%7; variables h=%8 visible=%9; lab=%10x%11")
                               .arg(keyboardRect.x()).arg(keyboardRect.y())
                               .arg(keyboardRect.width()).arg(keyboardRect.height())
                               .arg(keyboard->isVisibleTo(lab))
                               .arg(sourceRect.height()).arg(source->isVisibleTo(lab))
                               .arg(variablesRect.height()).arg(variables->isVisibleTo(lab))
                               .arg(lab->width()).arg(lab->height());
            return keyboard->isVisibleTo(lab) && source->isVisibleTo(lab) && variables->isVisibleTo(lab) &&
                   source->height() >= ThemeManager::scaled(100) && variables->height() >= ThemeManager::scaled(100) &&
                   !keyboardRect.intersects(sourceRect) && !keyboardRect.intersects(variablesRect) &&
                   keyboardRect.left() >= 0 && keyboardRect.top() >= 0 &&
                   keyboardRect.right() < lab->width() && keyboardRect.bottom() < lab->height();
        };

        win().resize(ThemeManager::scaled(1280), ThemeManager::scaled(800));
        click(toggle);
        QVERIFY2(dockedLayoutIsUsable(), qPrintable(QStringLiteral("the open keyboard obscures Equation Lab's source or variable table at standard size: ") + dockedReport));
        QVERIFY(keyboard->hasFocus());
        QTest::keyClick(keyboard, Qt::Key_Escape);
        QTRY_VERIFY(!keyboard->isVisible());
        QVERIFY(!toggle->isChecked());
        QVERIFY(source->hasFocus());

        auto* sidebarToggle = win().findChild<QToolButton*>(QStringLiteral("sidebarToggle"));
        QVERIFY(sidebarToggle);
        if (!win().sidebarCollapsed()) click(sidebarToggle);
        win().resize(win().minimumWidth(), win().minimumHeight());
        QTRY_COMPARE_WITH_TIMEOUT(win().width(), win().minimumWidth(), 1500);
        click(toggle);
        QVERIFY2(dockedLayoutIsUsable(), qPrintable(QStringLiteral("the docked keyboard obscures the active work area at the narrow window minimum: ") + dockedReport));
        click(findButton(keyboard, QStringLiteral("Math operators")));
        auto* keyScroll = keyboard->findChild<QScrollArea*>(QStringLiteral("scientificKeyboardKeysScroll_math_operators"));
        QVERIFY(keyScroll && keyScroll->isVisibleTo(lab));
        QPushButton* lastOperatorKey = sciKey(keyboard, QStringLiteral("."));
        QVERIFY(lastOperatorKey);
        QTRY_VERIFY(keyScroll->verticalScrollBar()->maximum() > 0);
        QTRY_VERIFY(keyScroll->verticalScrollBar()->value() > 0);
        const QPoint visibleKeyCenter = lastOperatorKey->mapTo(keyScroll->viewport(), lastOperatorKey->rect().center());
        QVERIFY2(keyScroll->viewport()->rect().contains(visibleKeyCenter),
                 "the final operator remains reachable by scrolling the compact key area");
    }

    // ------------------------------------------------------------------ the export icon of the header (PDF / Excel / CSV)
    void exportIconOpensTheChosenFormat() {
        goTo(m_app->prisms);
        auto* button = m_app->prisms->findChild<QToolButton*>("exportMenu");
        QVERIFY2(button && button->menu(), "the header has no export icon");
        auto actions = button->menu()->actions();
        QCOMPARE(actions.size(), 3);
        QCOMPARE(actions[0]->text(), QString("PDF report…"));
        QCOMPARE(actions[1]->text(), QString("Excel (.xls)…"));
        QCOMPARE(actions[2]->text(), QString("CSV (.csv)…"));

        actions[1]->trigger();                                              // Excel
        QCOMPARE(win().currentPage(), idx(m_app->exportPage));
        QVERIFY(findButton(m_app->exportPage, "Export workbook"));
        goTo(m_app->prisms);
        actions[2]->trigger();                                              // CSV
        QCOMPARE(win().currentPage(), idx(m_app->exportPage));
        QVERIFY(findButton(m_app->exportPage, "Export CSV"));               // the format was preselected
        goTo(m_app->prisms);
        actions[0]->trigger();                                              // PDF report pane of the same Export page
        QCOMPARE(win().currentPage(), idx(m_app->exportPage));
        auto* panes = m_app->exportPage->findChild<ModeTabs*>("exportModeTabs");
        QVERIFY(panes);
        QCOMPARE(panes->current(), 1);
        QVERIFY(m_app->reportPage->isVisibleTo(&win()));
    }
    void exportPageCanPrintTheTable() {
        goTo(m_app->exportPage);
        m_app->exportPage->showDataExport();
        QVERIFY2(findButton(m_app->exportPage, "Print…"), "no Print button on the series-export pane");
    }
    // The Export page carries a Markdown notes export beside the series export: it writes
    // the session notes to the chosen folder as UTF-8 .md and records the export.
    void exportPageExportsSessionNotesAsMarkdown() {
        const QString notes = QStringLiteral("# Ring notes\n- $m\\lambda = 2nt$\n- العربية θ₂ = 48.59°\n");
        m_app->context().setNotes(notes);

        goTo(m_app->exportPage);
        m_app->exportPage->showDataExport();
        auto* button = findButton(m_app->exportPage, "Export notes (.md)");
        QVERIFY2(button, "no Markdown notes button on the series-export pane");
        QTRY_VERIFY(button->isVisibleTo(&win()));
        button->click();

        const ExportRecord record = m_app->context().log.lastExport();
        QCOMPARE(QString::fromStdString(record.format), QStringLiteral("Markdown (.md)"));
        const QString path = QString::fromStdString(record.path);
        QVERIFY2(path.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive), qPrintable(path));
        QFile file(path);
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(file.errorString() + QStringLiteral(" at ") + path));
        QCOMPARE(QString::fromUtf8(file.readAll()), notes);
    }

    // The Notes page header carries the same .md export, and the shared writer round-trips
    // UTF-8 (Arabic prose and math symbols included) byte for byte.
    void notesPageExportsMarkdownAndWriterRoundTripsUtf8() {
        goTo(m_app->notes);
        auto* button = m_app->notes->findChild<QToolButton*>(QStringLiteral("notesExportMd"));
        QVERIFY2(button, "no Export .md button in the Notes header");
        QCOMPARE(button->text(), QStringLiteral("Export .md"));
        QTRY_VERIFY(button->isVisibleTo(&win()));

        const QString markdown = QStringLiteral("# T\n\n- العربية و λ و θ\n");
        const QString path = QDir(m_tmp->path()).filePath(QStringLiteral("sub/notes.md"));
        QString error;
        QVERIFY2(ExportService::writeMarkdownFile(path, markdown, &error), qPrintable(error));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(file.readAll()), markdown);

        // A path whose parent cannot be created (a regular file stands there) fails cleanly.
        const QString blocker = QDir(m_tmp->path()).filePath(QStringLiteral("blocker"));
        QVERIFY(QFile(blocker).open(QIODevice::WriteOnly));
        QVERIFY(!ExportService::writeMarkdownFile(QDir(blocker).filePath(QStringLiteral("notes.md")), markdown, &error));
        QVERIFY(!error.isEmpty());
    }

    void printTableBuildsWellFormedHtml() {
        DataSeries series;
        series.name = "Snell <sweep> & fit";
        series.description = "Glass → air · n₁ = 1.5000";
        series.note = "sin θ is dimensionless";
        series.headers = {"θ₁ (°)", "θ₂ (°)"};
        series.rows = {{30.0, 19.4712}, {kNaN, 0.0}};
        series.analysis = {{"slope", "0.5000"}, {"χ²", "1.2"}};
        const QString html = printableTableHtml(series);

        // every element is opened before it is closed, and nothing is left open
        const QRegularExpression tag(R"((</?)([a-z][a-z0-9]*))", QRegularExpression::CaseInsensitiveOption);
        QStringList open;
        auto tags = tag.globalMatch(html);
        while (tags.hasNext()) {
            const QRegularExpressionMatch match = tags.next();
            const QString name = match.captured(2).toLower();
            if (match.captured(1) != QStringLiteral("</")) { open.push_back(name); continue; }   // "<" opens, "</" closes
            QVERIFY2(!open.isEmpty() && open.last() == name, qPrintable("unmatched </" + name + "> in " + html));
            open.removeLast();
        }
        QVERIFY2(open.isEmpty(), qPrintable("unclosed <" + open.join(">, <") + "> in " + html));

        // the title, the note and every header cell are real elements, and the text is escaped
        QVERIFY2(html.startsWith("<h2>Snell &lt;sweep&gt; &amp; fit</h2><p>"), qPrintable(html));
        QVERIFY(html.contains("<p>Glass → air · n₁ = 1.5000</p>") && html.contains("<p>sin θ is dimensionless</p>"));
        QVERIFY(html.contains("<h3>Analysis and uncertainty</h3>"));
        QVERIFY(html.contains("<tr><th>slope</th><td>0.5000</td></tr>") && html.contains("<tr><th>χ²</th><td>1.2</td></tr>"));
        QVERIFY(html.contains("<tr><th>θ₁ (°)</th><th>θ₂ (°)</th></tr>"));
        QVERIFY(html.contains("<tr><td>30</td><td>19.4712</td></tr>") && html.contains("<tr><td>—</td><td>0</td></tr>"));
        QCOMPARE(static_cast<int>(html.count("<th>")), 4);                // 2 analysis names + 2 column headers
        QCOMPARE(static_cast<int>(html.count("<td>")), 6);                // 2 analysis values + 2 × 2 data cells
        QCOMPARE(static_cast<int>(html.count("<table")), 2);

        // what the rich text engine prints keeps the title, the note and the headers
        QTextDocument doc;
        doc.setHtml(html);
        const QString plain = doc.toPlainText();
        QVERIFY2(plain.startsWith(QString::fromStdString(series.name)), qPrintable("printed document starts with: " + plain.left(40)));
        for (const QString& expected : {QString::fromStdString(series.description), QString::fromStdString(series.note),
                                        QString::fromStdString(series.headers[0]), QString::fromStdString(series.headers[1]),
                                        QStringLiteral("Analysis and uncertainty"), QStringLiteral("0.5000"), QStringLiteral("19.4712")})
            QVERIFY2(plain.contains(expected), qPrintable("missing from the printed document: " + expected));

        // a series without a note or analysis prints only the title, the description and the table
        DataSeries bare;
        bare.name = "Bare"; bare.description = "d"; bare.headers = {"x"}; bare.rows = {{1.0}};
        const QString bareHtml = printableTableHtml(bare);
        QCOMPARE(static_cast<int>(bareHtml.count("<p>")), 1);
        QVERIFY(!bareHtml.contains("<h3>") && bareHtml.contains("<tr><th>x</th></tr><tr><td>1</td></tr>"));
    }
    // ------------------------------------------------------------------ Study Hub (JSON array -> page)
    void studyHubBrewsterConstantsDoNotDoublePaintTheirValues() {
        goTo(m_app->studyHub);
        m_app->studyHub->selectSection(0);
        auto* topics = m_app->studyHub->topicList();
        QVERIFY(topics);
        // Topic rows read "<chapter>\n<title>", so match the accessible name, which joins
        // the two parts with an em dash.
        QListWidgetItem* polarizationRow = nullptr;
        for (int i = 0; i < topics->count(); ++i) {
            auto* item = topics->item(i);
            if (item->data(Qt::AccessibleTextRole).toString().endsWith(QStringLiteral("— Polarization")))
                polarizationRow = item;
        }
        QVERIFY2(polarizationRow, "the Polarization topic row is missing from its accessible list");
        topics->setCurrentItem(polarizationRow);

        auto* constants = m_app->studyHub->constantTable();
        QVERIFY(constants);
        QApplication::processEvents();
        QVERIFY2(constants->rowCount() == 2,
                 qPrintable(QStringLiteral("expected two Brewster-angle constants, found %1").arg(constants->rowCount())));
        for (int row = 0; row < constants->rowCount(); ++row) {
            auto* valueItem = constants->item(row, 1);
            auto* formula = qobject_cast<LatexWidget*>(constants->cellWidget(row, 1));
            QVERIFY(valueItem);
            QVERIFY2(formula, "Brewster angles should use the math renderer");
            const QString valueText = valueItem->text();
            const QString accessibleValue = formula->accessibleName();
            QVERIFY2(valueText == accessibleValue,
                     qPrintable(QStringLiteral("constant value '%1' differs from its spoken math value '%2'")
                                    .arg(valueText, accessibleValue)));
            const int textAlpha = valueItem->foreground().color().alpha();
            QVERIFY2(textAlpha == 0,
                     qPrintable(QStringLiteral("the overlaid table value must be transparent, alpha=%1")
                                    .arg(textAlpha)));
        }
    }

    // Long topic titles wrap onto a third text line in the fixed-width chapter
    // column; the row must grow a line instead of eliding the rest of the title.
    void studyHubLongTopicTitlesFitTheirRows() {
        goTo(m_app->studyHub);
        m_app->studyHub->selectSection(0);
        auto* topics = m_app->studyHub->topicList();
        QVERIFY(topics);
        bool foundLong = false;
        for (int i = 0; i < topics->count(); ++i) {
            auto* item = topics->item(i);
            if (item->data(Qt::AccessibleTextRole).toString()
                    .contains(QStringLiteral("Refraction & total internal reflection"))) {
                foundLong = true;
                QVERIFY2(item->sizeHint().height() > ThemeManager::scaled(68),
                         qPrintable(QStringLiteral("long topic row is only %1px tall; its wrapped title elides")
                                        .arg(item->sizeHint().height())));
            }
        }
        QVERIFY2(foundLong, "the long Refraction topic row is missing");
    }

    void studyHubKeepsChapterConstantsAndRemovesGlobalConstantsTab() {
        bool hasHub = false, hasNotes = false, hasConstants = false, hasSetups = false;
        for (auto* b : win().navButtons()) {
            const QString name = b->accessibleName();
            hasHub |= name == "Study Hub";
            hasNotes |= name == "Notes";
            hasConstants |= name == "Constants";
            hasSetups |= name == "Optical Setups";
        }
        QVERIFY2(hasHub && hasNotes, "Study Hub or the Notes shortcut is missing from the sidebar");
        QVERIFY2(!hasConstants && !hasSetups, "Constants and Optical Setups should be accessed through Study Hub");

        goTo(m_app->studyHub);
        auto* sectionTabs = m_app->studyHub->findChild<QWidget*>("hubSectionTabs");
        QVERIFY(sectionTabs);
        const auto tabs = sectionTabs->findChildren<QPushButton*>("modeTab");
        QCOMPARE(tabs.size(), 3);
        QCOMPARE(tabs[0]->text(), QString("Chapters"));
        QCOMPARE(tabs[1]->text(), QString("Notes"));
        QCOMPARE(tabs[2]->text(), QString("Optical Setups"));

        m_app->studyHub->selectSection(0);
        auto* list = m_app->studyHub->topicList();
        QCOMPARE(list->count(), m_app->studyHub->topicCount());
        QVERIFY2(list->count() >= 8, "the Study Hub chapter list is empty");
        QVERIFY(!m_app->studyHub->summaryLabel()->text().isEmpty());
        QVERIFY2(m_app->studyHub->constantTable()->rowCount() > 0, "no constants for the first chapter");
        auto* chapterEyebrow = m_app->studyHub->findChild<QLabel*>("studyChapterEyebrow");
        QVERIFY(chapterEyebrow);
        // Study Hub applies the shared `panelHeader`/`panelMeta` object names for styling, so do
        // not couple this data check to the Designer object's original `constantsHeader` name.
        QLabel* constantsMeta = nullptr;
        for (QLabel* meta : m_app->studyHub->findChildren<QLabel*>("panelMeta"))
            if (meta->text() == chapterEyebrow->text()) { constantsMeta = meta; break; }
        QVERIFY(constantsMeta);
        QCOMPARE(constantsMeta->text(), chapterEyebrow->text());
        QVERIFY(constantsMeta->text() != QStringLiteral("this chapter"));
        auto* constants = m_app->studyHub->constantTable();
        QCOMPARE(constants->horizontalHeaderItem(0)->text(), QStringLiteral("Name"));
        QCOMPARE(constants->horizontalHeaderItem(1)->text(), QStringLiteral("Value"));
        QCOMPARE(constants->textElideMode(), Qt::ElideNone);
        QCOMPARE(constants->verticalHeader()->sectionResizeMode(0), QHeaderView::ResizeToContents);
        QCOMPARE(constants->item(0, 0)->toolTip(), constants->item(0, 0)->text());
        auto* numericConstant = qobject_cast<LatexWidget*>(constants->cellWidget(1, 1));
        QVERIFY2(numericConstant, "numeric constants should use the formula renderer");
        QCOMPARE(numericConstant->property("themeSurfaceRole").toString(), QStringLiteral("surface"));
        QVERIFY(numericConstant->testAttribute(Qt::WA_StyledBackground));
        QVERIFY(numericConstant->accessibleDescription().contains(constants->item(1, 0)->text()));
        QCOMPARE(numericConstant->accessibleName(), constants->item(1, 1)->text());
        auto* speedOfLight = qobject_cast<LatexWidget*>(constants->cellWidget(0, 1));
        QVERIFY2(speedOfLight, "scientific notation should use the formula renderer");
        QVERIFY(speedOfLight->latex().contains(QStringLiteral("\\times 10^{8}")));
        QCOMPARE(speedOfLight->accessibleName(), constants->item(0, 1)->text());
        auto* ruleContent = m_app->studyHub->findChild<QWidget*>("hubRulesContent");
        QVERIFY2(ruleContent && !ruleContent->findChildren<LatexWidget*>().isEmpty(),
                 "the chapter Rules panel has no formulas");
        bool hasChapterConstants = false;
        for (auto* label : m_app->studyHub->findChildren<QLabel*>())
            hasChapterConstants |= label->text() == "Constants";
        QVERIFY2(hasChapterConstants, "the chapter Constants panel is missing");

        list->setCurrentRow(1);
        QCOMPARE(list->currentRow(), 1);
        QVERIFY2(!m_app->studyHub->summaryLabel()->text().isEmpty(), "the second chapter has no summary on screen");

        m_app->studyHub->selectSection(1);
        auto* noteViews = m_app->studyHub->findChild<QStackedWidget*>("hubNoteViews");
        auto* materialList = m_app->studyHub->findChild<QListWidget*>("hubCatalogList");
        QVERIFY(noteViews && materialList);
        if (noteViews->currentIndex() != 0) click(modeTab(m_app->studyHub, "Study material"));
        QCOMPARE(materialList->count(), 24);
        QVERIFY2(materialList->isVisibleTo(&win()), "the structured study-material catalog is not visible");
        click(modeTab(m_app->studyHub, "My notes"));
        QVERIFY2(m_app->studyHub->notesEditor() && m_app->studyHub->notesEditor()->isVisibleTo(&win()), "the chapter JSON notes editor is missing");
        m_app->studyHub->selectSection(2);
        auto* diagrams = m_app->diagrams->findChild<QListWidget*>("diagramList");
        QVERIFY2(diagrams, "the Optical Setups gallery is missing from Study Hub");
        QCOMPARE(diagrams->count(), 12);
        const QStringList expectedSetups = {
            "Refraction & TIR", "Lenses & Mirrors", "Prisms", "Wave Interference (Double-Slit)",
            "Malus' law", "Brewster angle", "Single-Slit Diffraction", "Diffraction Grating",
            "Thin-Film Interference", "Michelson Interferometry", "Newton's Rings", "Thick Lens & Aberration"
        };
        for (int i = 0; i < expectedSetups.size(); ++i)
            QCOMPARE(diagrams->item(i)->text(), expectedSetups[i]);
        auto* variants = m_app->diagrams->findChild<QComboBox*>("diagramVariantSelector");
        QVERIFY(variants);
        diagrams->setCurrentRow(0);
        QCOMPARE(variants->count(), 2);                                   // Refraction and TIR grouped as one experiment
        diagrams->setCurrentRow(2);
        QCOMPARE(variants->count(), 1);
        m_app->studyHub->selectSection(3);                                  // removed global Constants tab is ignored
        QCOMPARE(m_app->studyHub->currentSection(), 2);
        m_app->studyHub->selectSection(0);
    }

    void studyHubRechecksItsChapterLayoutWheneverItBecomesVisible() {
        const QSize originalSize = win().size();
        win().resize(QSize(1920, 1000));
        goTo(m_app->studyHub);
        auto* chaptersLayout = m_app->studyHub->findChild<QBoxLayout*>("hubChaptersColumns");
        QVERIFY(chaptersLayout);
        QTRY_COMPARE_WITH_TIMEOUT(chaptersLayout->direction(), QBoxLayout::LeftToRight, 1500);

        // Simulate a compact direction cached by the hidden-page startup geometry. Returning to
        // Study Hub at the same window size must refresh the layout without requiring a resize.
        go(0);
        chaptersLayout->setDirection(QBoxLayout::TopToBottom);
        goTo(m_app->studyHub);
        QTRY_COMPARE_WITH_TIMEOUT(chaptersLayout->direction(), QBoxLayout::LeftToRight, 1500);

        win().resize(originalSize);
        QApplication::processEvents();
    }

    void studyHubResponsiveLayoutsKeepTabsAndContentWithinTheViewport() {
        goTo(m_app->studyHub);
        const QSize originalSize = win().size();
        const QList<QSize> windowSizes = {QSize(1440, 900), QSize(1100, 760), QSize(850, 700), QSize(680, 560)};
        auto* mainTabs = m_app->studyHub->findChild<QWidget*>("hubSectionTabs");
        auto* sectionStack = m_app->studyHub->findChild<QStackedWidget*>("hubSections");
        auto* chaptersLayout = m_app->studyHub->findChild<QBoxLayout*>("hubChaptersColumns");
        auto* catalogLayout = m_app->studyHub->findChild<QBoxLayout*>("hubCatalogColumns");
        auto* filterLayout = m_app->studyHub->findChild<QBoxLayout*>("hubFilterLayout");
        auto* chapterScroll = m_app->studyHub->findChild<QScrollArea*>("hubChaptersScroll");
        auto* materialScroll = m_app->studyHub->findChild<QScrollArea*>("hubMaterialsScroll");
        auto* setupScroll = m_app->studyHub->findChild<QScrollArea*>("hubSetupsScroll");
        QVERIFY(mainTabs && sectionStack && chaptersLayout && catalogLayout && filterLayout);
        QVERIFY(chapterScroll && materialScroll && setupScroll);

        const auto mainButtons = mainTabs->findChildren<QPushButton*>("modeTab");
        QCOMPARE(mainButtons.size(), 3);
        bool verifiedGalleryEquations = false;
        for (const QSize& size : windowSizes) {
            win().resize(size);
            QApplication::processEvents();
            const bool compact = m_app->studyHub->width() < ThemeManager::scaled(980);
            QCOMPARE(chaptersLayout->direction(), compact ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
            QCOMPARE(catalogLayout->direction(), m_app->studyHub->width() < ThemeManager::scaled(900)
                                                      ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
            QCOMPARE(filterLayout->direction(), m_app->studyHub->width() < ThemeManager::scaled(620)
                                                      ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
            for (int i = 1; i < mainButtons.size(); ++i)
                QVERIFY2(std::abs(mainButtons[i]->width() - mainButtons[0]->width()) <= 1,
                         "Study Hub section tabs should have equal widths at every window size");
            for (int section = 0; section < 3; ++section) {
                m_app->studyHub->selectSection(section);
                QCOMPARE(sectionStack->currentIndex(), section);
                QCOMPARE(mainButtons[section]->isChecked(), true);
            }
            QCOMPARE(chapterScroll->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
            QCOMPARE(materialScroll->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
            QCOMPARE(setupScroll->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
            QCOMPARE(m_app->studyHub->topicList()->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
            QCOMPARE(m_app->studyHub->constantTable()->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);

            m_app->studyHub->selectSection(0);
            QApplication::processEvents();
            QVERIFY(chapterScroll->widget()->width() <= chapterScroll->viewport()->width() + 1);
            for (int row = 0; row < m_app->studyHub->topicList()->count(); ++row) {
                m_app->studyHub->topicList()->setCurrentRow(row);
                QApplication::processEvents();
                QVERIFY(m_app->studyHub->summaryLabel()->wordWrap());
                QVERIFY(m_app->studyHub->constantTable()->rowCount() == 0 ||
                        m_app->studyHub->constantTable()->horizontalScrollBarPolicy() == Qt::ScrollBarAlwaysOff);
            }

            m_app->studyHub->selectSection(1);
            QApplication::processEvents();
            QVERIFY(materialScroll->widget()->width() <= materialScroll->viewport()->width() + 1);
            auto* noteViews = m_app->studyHub->findChild<QStackedWidget*>("hubNoteViews");
            auto* noteEditors = m_app->studyHub->findChild<QSplitter*>("hubPersonalSplit");
            auto* noteTabs = m_app->studyHub->findChild<QWidget*>("hubNoteTabs");
            auto* materialList = m_app->studyHub->findChild<QListWidget*>("hubCatalogList");
            auto* detailScroll = m_app->studyHub->findChild<QScrollArea*>("hubNoteDetailScroll");
            auto* rulesScroll = m_app->studyHub->findChild<QScrollArea*>("hubRulesScroll");
            auto* search = m_app->studyHub->findChild<QLineEdit*>("hubCatalogSearch");
            QVERIFY(noteViews && noteEditors && noteTabs && materialList && search && detailScroll && rulesScroll);
            QCOMPARE(noteEditors->orientation(), m_app->studyHub->width() < ThemeManager::scaled(900)
                                                     ? Qt::Vertical : Qt::Horizontal);
            const auto noteButtons = noteTabs->findChildren<QPushButton*>("modeTab");
            QCOMPARE(noteButtons.size(), 2);
            QVERIFY(std::abs(noteButtons[0]->width() - noteButtons[1]->width()) <= 1);
            for (int noteTab = 0; noteTab < noteButtons.size(); ++noteTab) {
                click(noteButtons[noteTab]);
                QCOMPARE(noteViews->currentIndex(), noteTab);
                QVERIFY(noteButtons[noteTab]->isChecked());
            }
            click(noteButtons[0]);
            QCOMPARE(materialList->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
            QCOMPARE(detailScroll->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
            QCOMPARE(rulesScroll->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
            const int filterTop = search->mapTo(m_app->studyHub, QPoint(0, 0)).y();
            const int listTop = materialList->mapTo(m_app->studyHub, QPoint(0, 0)).y();
            QVERIFY(filterTop < listTop);
            QVERIFY(search->isVisibleTo(m_app->studyHub));
            if (materialList->count() > 0) {
                materialList->setCurrentRow(materialList->count() - 1);
                QApplication::processEvents();
                QVERIFY(materialList->wordWrap());
                auto* selectedTitle = m_app->studyHub->findChild<QLabel*>("hubNoteTitle");
                auto* selectedMeta = m_app->studyHub->findChild<QLabel*>("hubNoteMeta");
                QVERIFY(selectedTitle && selectedMeta);
                QVERIFY(selectedTitle->wordWrap() && selectedMeta->wordWrap());
            }
            m_app->studyHub->selectSection(2);
            QApplication::processEvents();
            QVERIFY(setupScroll->widget()->width() <= setupScroll->viewport()->width() + 1);
            auto* diagramPage = m_app->studyHub->findChild<DiagramsPage*>();
            QVERIFY(diagramPage);
            auto* diagramList = diagramPage->findChild<QListWidget*>("diagramList");
            auto* diagramLayout = diagramPage->findChild<QBoxLayout*>("bodyLayout");
            auto* exportButton = diagramPage->findChild<QPushButton*>("exportDiagramButton");
            auto* diagramView = diagramPage->findChild<SvgDiagramView*>();
            QVERIFY(diagramList && diagramLayout && exportButton && diagramView);
            QCOMPARE(diagramList->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
            QVERIFY(exportButton->isVisibleTo(diagramPage));
            const int exportTop = exportButton->mapTo(diagramPage, QPoint(0, 0)).y();
            const int diagramTop = diagramView->mapTo(diagramPage, QPoint(0, 0)).y();
            QVERIFY(exportTop < diagramTop);
            QCOMPARE(diagramLayout->direction(), diagramPage->width() < ThemeManager::scaled(900)
                                                      ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
            auto* variants = diagramPage->findChild<QComboBox*>("diagramVariantSelector");
            auto* diagramTitle = diagramPage->findChild<QLabel*>("sectionTitle");
            auto* caption = diagramPage->findChild<QLabel*>("diagramCaption");
            QVERIFY(variants && diagramTitle && caption);
            if (!verifiedGalleryEquations) {
                for (int setup = 0; setup < diagramList->count(); ++setup) {
                    diagramList->setCurrentRow(setup);
                    QApplication::processEvents();
                    QVERIFY(!diagramTitle->text().isEmpty() && !caption->text().isEmpty());
                    QVERIFY(variants->count() > 0);
                    for (int variant = 0; variant < variants->count(); ++variant) {
                        variants->setCurrentIndex(variant);
                        QApplication::processEvents();
                        const auto equations = diagramPage->findChildren<LatexWidget*>("diagramEquation");
                        QVERIFY(!equations.isEmpty());
                        for (LatexWidget* equation : equations) {
                            QVERIFY(equation->sizeHint().width() > 0 && equation->sizeHint().height() > 0);
                            QVERIFY(LatexRenderer::validate(equation->latex()));
                            const QPixmap rendered = LatexRenderer::render(equation->latex(), diagramPage->font(),
                                                                            ThemeManager::instance().theme().text, 1.0);
                            QVERIFY(!rendered.isNull() && rendered.width() > 10);
                        }
                    }
                }
                verifiedGalleryEquations = true;
            } else {
                diagramList->setCurrentRow(diagramList->count() - 1);
                QApplication::processEvents();
                QVERIFY(!diagramTitle->text().isEmpty() && !caption->text().isEmpty());
            }
        }
        win().resize(originalSize);
        m_app->studyHub->selectSection(0);
        QApplication::processEvents();
    }

    void studyHubShowsAllStructuredNotesAndRetainsThePersonalEditor() {
        goTo(m_app->studyHub);
        m_app->studyHub->selectSection(1);
        auto* noteViews = m_app->studyHub->findChild<QStackedWidget*>("hubNoteViews");
        auto* materialList = m_app->studyHub->findChild<QListWidget*>("hubCatalogList");
        auto* search = m_app->studyHub->findChild<QLineEdit*>("hubCatalogSearch");
        auto* chapterFilter = m_app->studyHub->findChild<QComboBox*>("hubCatalogChapterFilter");
        auto* detailBody = m_app->studyHub->findChild<QWidget*>("hubNoteDetailBody");
        auto* noteTitle = m_app->studyHub->findChild<QLabel*>("hubNoteTitle");
        auto* noteMeta = m_app->studyHub->findChild<QLabel*>("hubNoteMeta");
        QVERIFY(noteViews && materialList && search && chapterFilter && detailBody && noteTitle && noteMeta);
        QCOMPARE(search->accessibleName(), QStringLiteral("Search study materials"));
        QCOMPARE(chapterFilter->accessibleName(), QStringLiteral("Filter study materials by chapter"));
        QVERIFY(search->isClearButtonEnabled());
        if (noteViews->currentIndex() != 0) click(modeTab(m_app->studyHub, "Study material"));

        SqliteContentDatabase interactionContent(QStringLiteral(DATA_DIR) + "/content.sqlite3");
        QVERIFY(interactionContent.isReady());
        const auto catalog = SqliteStudyNotesRepository(interactionContent).loadAll();
        QCOMPARE(static_cast<int>(catalog.size()), 24);
        QCOMPARE(materialList->count(), 24);
        QCOMPARE(chapterFilter->count(), 6);             // all chapters plus the five supplied chapter labels
        const std::vector<int> expectedNotesPerChapter{5, 4, 6, 5, 4};
        for (int chapterIndex = 1; chapterIndex < chapterFilter->count(); ++chapterIndex) {
            chapterFilter->setCurrentIndex(chapterIndex);
            QCOMPARE(materialList->count(), expectedNotesPerChapter[static_cast<std::size_t>(chapterIndex - 1)]);
        }
        chapterFilter->setCurrentIndex(0);
        search->setText("Brewster");
        QVERIFY(materialList->count() > 0 && materialList->count() < 24); // search includes note body text
        search->clear();
        QCOMPARE(materialList->count(), 24);

        auto* bodyLayout = qobject_cast<QVBoxLayout*>(detailBody->layout());
        QVERIFY(bodyLayout);
        const QSet<QString> addedNoteIds{"ch1_plane_mirrors_ray_limits", "ch3_thin_prisms_lens_dispersion",
                                         "ch3_lens_systems_instruments", "ch4_double_slit_medium_air_wedge"};
        for (int row = 0; row < static_cast<int>(catalog.size()); ++row) {
            materialList->setCurrentRow(row);
            QApplication::processEvents();
            const StudyNote& expected = catalog[static_cast<std::size_t>(row)];
            QCOMPARE(noteTitle->text(), QString::fromStdString(expected.title));
            QCOMPARE(noteMeta->text(), QString::fromStdString(expected.chapter) + "  ·  " +
                                         QString::fromStdString(expected.type).toUpper() + "  ·  " +
                                         QString::fromStdString(expected.id));

            QStringList content;
            QStringList equations;
            QStringList semanticSections;
            for (int i = 0; i < bodyLayout->count(); ++i) {
                QWidget* item = bodyLayout->itemAt(i)->widget();
                if (auto* heading = qobject_cast<QLabel*>(item);
                    heading && heading->objectName() == "studyMaterialSectionHeading")
                    semanticSections.push_back(heading->property("studyMaterialSection").toString());
                if (auto* point = qobject_cast<QLabel*>(item); point && point->objectName() == "hubNotePoint")
                    content.push_back(point->property("studyNoteContent").toString());
                if (auto* scroll = qobject_cast<QScrollArea*>(item); scroll && scroll->objectName() == "hubNoteEquationScroll") {
                    auto* formula = qobject_cast<LatexWidget*>(scroll->widget());
                    QVERIFY(formula);
                    equations.push_back(formula->property("rawEquation").toString());
                }
            }
            QStringList expectedContent;
            for (const std::string& line : expected.content) expectedContent.push_back(QString::fromStdString(line));
            QStringList expectedEquations;
            for (const std::string& equation : expected.equations) {
                const QString rawEquation = QString::fromStdString(equation);
                if (addedNoteIds.contains(QString::fromStdString(expected.id))) {
                    QString renderError;
                    QVERIFY2(LatexRenderer::validate(rawEquation, &renderError),
                             qPrintable(QStringLiteral("invalid added Study Hub equation: %1 (%2)")
                                            .arg(rawEquation, renderError)));
                }
                expectedEquations.push_back(rawEquation);
            }
            QCOMPARE(content, expectedContent);
            QCOMPARE(equations, expectedEquations);
            QVERIFY(semanticSections.contains(QStringLiteral("keyPoints")));
            QCOMPARE(semanticSections.contains(QStringLiteral("equations")), !expected.equations.empty());
        }

        click(modeTab(m_app->studyHub, "My notes"));
        QVERIFY(m_app->studyHub->notesEditor()->isVisibleTo(&win()));
        QVERIFY(m_app->studyHub->noteSummaryEditor()->isVisibleTo(&win()));
    }

    void studyHubShowsNoCitationMarkers() {
        // the key points must reach the student without the raw "[cite: n]" markers of the source data
        goTo(m_app->studyHub);
        m_app->studyHub->selectSection(1);
        auto* materialList = m_app->studyHub->findChild<QListWidget*>("hubCatalogList");
        auto* detailBody = m_app->studyHub->findChild<QWidget*>("hubNoteDetailBody");
        auto* search = m_app->studyHub->findChild<QLineEdit*>("hubCatalogSearch");
        QVERIFY(materialList && detailBody && search && materialList->count() > 0);
        auto* bodyLayout = qobject_cast<QVBoxLayout*>(detailBody->layout());
        QVERIFY(bodyLayout);
        int points = 0;
        for (int row = 0; row < materialList->count(); ++row) {
            materialList->setCurrentRow(row);
            QApplication::processEvents();
            for (int i = 0; i < bodyLayout->count(); ++i) {
                QWidget* item = bodyLayout->itemAt(i)->widget();
                if (auto* point = qobject_cast<QLabel*>(item); point && point->objectName() == "hubNotePoint") {
                    ++points;
                    QVERIFY2(!point->text().contains(QStringLiteral("[cite:")), qPrintable(point->text()));
                    QVERIFY2(!point->property("studyNoteContent").toString().contains(QStringLiteral("[cite:")), qPrintable(point->text()));
                }
            }
        }
        QVERIFY(points > 0);
        search->setText(QStringLiteral("cite:"));                         // the markers are not in the search index either
        QCOMPARE(materialList->count(), 0);
        search->clear();
        QCOMPARE(materialList->count(), 24);

        // neither the English catalog nor the Arabic one keeps a marker
        const QHash<QString, QString>& arabicCatalog = translationCatalog().arabic();
        QVERIFY(!arabicCatalog.isEmpty());
        for (auto it = arabicCatalog.constBegin(); it != arabicCatalog.constEnd(); ++it) {
            QVERIFY2(!it.key().contains(QStringLiteral("[cite:")), qPrintable(it.key()));
            QVERIFY2(!it.value().contains(QStringLiteral("[cite:")), qPrintable(it.value()));
        }
        SqliteContentDatabase interactionContent(QStringLiteral(DATA_DIR) + "/content.sqlite3");
        QVERIFY(interactionContent.isReady());
        const auto catalog = SqliteStudyNotesRepository(interactionContent).loadAll();
        QCOMPARE(static_cast<int>(catalog.size()), 24);
        for (const StudyNote& note : catalog)
            for (const std::string& line : note.content)
                QVERIFY2(line.find("[cite:") == std::string::npos, qPrintable(QString::fromStdString(line)));
    }

    void arabicLocaleLocalizesAllExperimentsAndStudyNotes() {
        go(0);
        if (!LanguageManager::instance().isArabic()) toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::Arabic);

        const QStringList arabicExperimentTitles{
            "الانكسار والانعكاس الكلي الداخلي", "العدسات والمرايا", "المنشورات",
            "تداخل الموجات (الشق المزدوج)", "قانون مالوس", "زاوية بروستر", "حيود الشق الواحد",
            "محزوز الحيود", "تداخل الأغشية الرقيقة", "تداخل ميكلسون", "حلقات نيوتن",
            "العدسة السميكة والزيغ"};
        const QList<QWidget*> experimentPages{m_app->refraction, m_app->lenses, m_app->prisms, m_app->wave,
            m_app->polarization, m_app->brewster, m_app->singleSlit, m_app->grating, m_app->thinFilm, m_app->michelson,
            m_app->newton, m_app->thickLens};
        const auto navigation = win().navButtons();
        QVERIFY(navigation.size() >= arabicExperimentTitles.size() + 1);
        for (int i = 0; i < arabicExperimentTitles.size(); ++i) {
            QVERIFY2(navigation[i + 1]->accessibleName() == arabicExperimentTitles[i],
                     qPrintable(QStringLiteral("Arabic navigation title %1: %2")
                                    .arg(i).arg(navigation[i + 1]->accessibleName())));
            auto* title = experimentPages[i]->findChild<QLabel*>("pageTitle");
            QVERIFY(title);
            const QString expectedPageTitle = i == 3 ? QStringLiteral("تداخل الموجات") : arabicExperimentTitles[i];
            QVERIFY2(title->text() == expectedPageTitle,
                     qPrintable(QStringLiteral("Arabic page title %1: %2")
                                    .arg(i).arg(title->text())));
        }

        auto* experimentMenu = m_app->dashboard->findChild<QMenu*>("allExperimentsMenu");
        QVERIFY(experimentMenu);
        const auto actions = experimentMenu->actions();
        QCOMPARE(actions.size(), 12);
        const auto hasArabicText = [](const QString& text) {
            for (const QChar ch : text)
                if (ch.unicode() >= 0x0600 && ch.unicode() <= 0x06ff) return true;
            return false;
        };
        for (int i = 0; i < actions.size(); ++i) {
            const QString name = arabicExperimentTitles[i];
            const QString expected = QString("%1 · %2").arg(i + 1, 2, 10, QChar('0')).arg(name);
            QVERIFY2(actions[i]->text() == expected,
                     qPrintable(QStringLiteral("Arabic menu item %1: %2").arg(i).arg(actions[i]->text())));
            QVERIFY2(hasArabicText(actions[i]->toolTip()), qPrintable("Arabic experiment description missing: " + actions[i]->toolTip()));
            if (i == 4)
                QVERIFY(actions[i]->toolTip().contains(QStringLiteral("ثلاثة مستقطِبات")));
            else if (i == 5)
                QVERIFY(actions[i]->toolTip().contains(QStringLiteral("انعكاس فرينل")));
        }

        goTo(m_app->polarization);
        const auto malusNotices = m_app->polarization->findChildren<NoticeCard*>();
        QCOMPARE(malusNotices.size(), 2);
        auto* malusInterpretation = malusNotices[0]->findChild<QLabel*>(QStringLiteral("noticeBody"));
        auto* malusGuard = malusNotices[1]->findChild<QLabel*>(QStringLiteral("noticeBody"));
        QVERIFY(malusInterpretation && malusGuard);
        QVERIFY(malusInterpretation->text().contains(QStringLiteral("يمرّر المستقطِب الأوسط")));
        QVERIFY(!malusInterpretation->text().contains(QStringLiteral("Brewster")));
        QVERIFY(malusGuard->text().contains(QStringLiteral("غير مغناطيسيين")));

        goTo(m_app->brewster);
        const auto brewsterNotices = m_app->brewster->findChildren<NoticeCard*>();
        QCOMPARE(brewsterNotices.size(), 2);
        auto* brewsterInterpretation = brewsterNotices[0]->findChild<QLabel*>(QStringLiteral("noticeBody"));
        QVERIFY(brewsterInterpretation);
        QVERIFY(brewsterInterpretation->text().contains(QStringLiteral("زاوية السقوط المختارة")));

        goTo(m_app->notes);
        QCOMPARE(m_app->notes->findChild<QLabel*>("pageTitle")->text(), QString("الملاحظات"));
        QCOMPARE(m_app->notes->findChild<QLabel*>("pageSubtitle")->text(),
                 QString("مساحة ملاحظات دراسية بتنسيق Markdown / اكتب ملاحظات المختبر وحرّرها واعرضها"));
        QCOMPARE(m_app->notes->findChild<QLabel*>("panelTitle")->text(), QString("ملاحظات الجلسة"));
        auto* notesKeyboard = m_app->notes->findChild<QToolButton*>("notesKeyboard");
        QVERIFY(notesKeyboard);
        QCOMPARE(notesKeyboard->text(), QString("⌨ لوحة المفاتيح"));
        QVERIFY(hasArabicText(notesKeyboard->toolTip()));
        MarkdownWorkspace localizedWorkspace;
        LanguageManager::instance().apply(&localizedWorkspace);
        const auto workspaceLabels = localizedWorkspace.findChildren<QLabel*>();
        bool localizedWorkspaceTitle = false;
        int localizedCaptionCount = 0;
        for (QLabel* label : workspaceLabels) {
            if (label->objectName() != "caption" && label->objectName() != "workspaceStats"
                && label->objectName() != "workspaceSaved") continue;
            ++localizedCaptionCount;
            QVERIFY2(hasArabicText(label->text()), qPrintable("untranslated Notes status label: " + label->text()));
            if (label->text() == LanguageManager::instance().text("MARKDOWN · FORMULA JOTTER"))
                localizedWorkspaceTitle = true;
        }
        QVERIFY(localizedWorkspaceTitle);
        QVERIFY(localizedCaptionCount >= 3);
        int localizedModeCount = 0;
        for (QPushButton* mode : localizedWorkspace.findChildren<QPushButton*>("modeTab")) {
            QVERIFY2(hasArabicText(mode->text()), qPrintable("untranslated Notes mode: " + mode->text()));
            ++localizedModeCount;
        }
        QCOMPARE(localizedModeCount, 3);
        QVERIFY(hasArabicText(localizedWorkspace.editor()->placeholderText()));
        for (QToolButton* button : localizedWorkspace.findChildren<QToolButton*>())
            if (!button->toolTip().isEmpty())
                QVERIFY2(hasArabicText(button->toolTip()), qPrintable("untranslated Notes toolbar help: " + button->toolTip()));
        QToolButton* formulaMenuButton = localizedWorkspace.findChild<QToolButton*>(QStringLiteral("markdownFormulaMenu"));
        QVERIFY(formulaMenuButton && formulaMenuButton->menu());
        for (QAction* action : formulaMenuButton->menu()->actions())
            QVERIFY2(hasArabicText(action->text()), qPrintable("untranslated Notes formula label: " + action->text()));
        formulaMenuButton->menu()->actions().first()->trigger();
        QVERIFY(localizedWorkspace.markdown().contains("### قانون سنيل"));

        const QHash<QString, QString>& arabicCatalog = translationCatalog().arabic();
        QVERIFY(!arabicCatalog.isEmpty());
        const auto translated = [&arabicCatalog](const QString& source) {
            return arabicCatalog.value(source);
        };
        SqliteContentDatabase interactionContent(QStringLiteral(DATA_DIR) + "/content.sqlite3");
        QVERIFY(interactionContent.isReady());
        const auto catalog = SqliteStudyNotesRepository(interactionContent).loadAll();
        QCOMPARE(static_cast<int>(catalog.size()), 24);

        goTo(m_app->studyHub);
        m_app->studyHub->selectSection(1);
        auto* materialList = m_app->studyHub->findChild<QListWidget*>("hubCatalogList");
        auto* search = m_app->studyHub->findChild<QLineEdit*>("hubCatalogSearch");
        auto* detailBody = m_app->studyHub->findChild<QWidget*>("hubNoteDetailBody");
        auto* noteTitle = m_app->studyHub->findChild<QLabel*>("hubNoteTitle");
        auto* noteMeta = m_app->studyHub->findChild<QLabel*>("hubNoteMeta");
        QVERIFY(materialList && search && detailBody && noteTitle && noteMeta);
        QCOMPARE(materialList->count(), 24);
        auto* bodyLayout = qobject_cast<QVBoxLayout*>(detailBody->layout());
        QVERIFY(bodyLayout);

        for (int row = 0; row < static_cast<int>(catalog.size()); ++row) {
            materialList->setCurrentRow(row);
            QApplication::processEvents();
            const StudyNote& expected = catalog[static_cast<std::size_t>(row)];
            const QString title = QString::fromStdString(expected.title);
            const QString localizedTitle = translated(title);
            QVERIFY2(!localizedTitle.isEmpty(), qPrintable("missing Arabic study-note title: " + title));
            QCOMPARE(materialList->item(row)->text(), localizedTitle);
            QCOMPARE(noteTitle->text(), localizedTitle);
            {   // the fixed-height row must still fit the (longer) Arabic title at this width
                const int textWidth = materialList->viewport()->width() - ThemeManager::scaled(32);
                QFont itemFont = materialList->font();
                itemFont.setBold(true);   // selected rows draw bold; use its wider metrics
                const int needed = QFontMetrics(itemFont).boundingRect(
                                       QRect(0, 0, textWidth, 1 << 20), Qt::TextWordWrap, localizedTitle).height()
                                   + ThemeManager::scaled(16);   // item top+bottom padding
                QVERIFY2(needed <= materialList->item(row)->sizeHint().height(),
                         qPrintable(QStringLiteral("Arabic material title clips: '%1' needs %2px, row is %3px")
                                        .arg(localizedTitle, QString::number(needed),
                                             QString::number(materialList->item(row)->sizeHint().height()))));
            }

            const QString chapter = QString::fromStdString(expected.chapter);
            const QString type = QString::fromStdString(expected.type);
            const QString localizedChapter = translated(chapter);
            const QString localizedType = translated(type);
            QVERIFY(!localizedChapter.isEmpty() && !localizedType.isEmpty());
            const QString expectedMeta = localizedChapter + "  ·  " + localizedType.toUpper() + "  ·  " +
                                         QString::fromStdString(expected.id);
            QVERIFY2(noteMeta->text() == expectedMeta,
                     qPrintable(QStringLiteral("Arabic note metadata: ") + noteMeta->text()));

            QStringList shownPoints;
            QStringList rawPoints;
            QStringList shownEquations;
            for (int i = 0; i < bodyLayout->count(); ++i) {
                QWidget* item = bodyLayout->itemAt(i)->widget();
                if (auto* point = qobject_cast<QLabel*>(item); point && point->objectName() == "hubNotePoint") {
                    shownPoints.push_back(point->text());
                    rawPoints.push_back(point->property("studyNoteContent").toString());
                }
                if (auto* scroll = qobject_cast<QScrollArea*>(item); scroll && scroll->objectName() == "hubNoteEquationScroll") {
                    auto* formula = qobject_cast<LatexWidget*>(scroll->widget());
                    QVERIFY(formula);
                    shownEquations.push_back(formula->property("rawEquation").toString());
                }
            }
            QStringList expectedArabicPoints;
            QStringList expectedRawPoints;
            for (const std::string& line : expected.content) {
                const QString raw = QString::fromStdString(line);
                const QString localizedLine = translated(raw);
                QVERIFY2(!localizedLine.isEmpty(), qPrintable("missing Arabic study-note paragraph: " + raw));
                expectedArabicPoints.push_back(QStringLiteral("•  ") + localizedLine);
                expectedRawPoints.push_back(raw);
            }
            QStringList expectedEquations;
            for (const std::string& equation : expected.equations)
                expectedEquations.push_back(QString::fromStdString(equation));
            QCOMPARE(shownPoints, expectedArabicPoints);
            QCOMPARE(rawPoints, expectedRawPoints);                // display localization never mutates source data
            QCOMPARE(shownEquations, expectedEquations);           // equations remain unchanged
        }

        const QString arabicSearch = translated(QString::fromStdString(catalog.front().title));
        QVERIFY(!arabicSearch.isEmpty());
        search->setText(arabicSearch);
        QCOMPARE(materialList->count(), 1);                         // Arabic text is searchable too
        search->clear();
        QCOMPARE(materialList->count(), 24);

        toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::English);
    }

    /// Switching the language while an experiment page is open must rewrite the text the page built
    /// itself — register lines, the footnote, the legend, the hint — and the diagram gallery must
    /// keep selecting by row while its items and heading are in Arabic.
    void experimentPageAndDiagramGallerySurviveALanguageSwitch() {
        if (LanguageManager::instance().isArabic()) toggleLanguage();
        goTo(m_app->lenses);
        // The mirror mode is the one that carries a footnote (P, F and C); the lens mode has none,
        // so the caption is empty there and shows nothing to translate.
        click(modeTab(m_app->lenses, "Mirror"));
        auto* caption = m_app->lenses->findChild<QLabel*>(QStringLiteral("caption"));
        QVERIFY(caption);
        const int saved = m_app->context().log.savedCalculations();
        const QString englishCaption = caption->text();
        QVERIFY2(!englishCaption.isEmpty(), qPrintable(QStringLiteral("the mirror footnote is empty")));
        if (!LanguageManager::instance().isArabic()) toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::Arabic);
        QVERIFY2(caption->text() != englishCaption,
                 qPrintable(QStringLiteral("the footnote stayed in English: ") + caption->text()));
        // The footnote is a full sentence, so it must be Arabic, not a mixed line of English words.
        bool arabic = false;
        for (const QChar ch : caption->text())
            if (ch.unicode() >= 0x0600 && ch.unicode() <= 0x06ff) arabic = true;
        QVERIFY2(arabic, qPrintable(QStringLiteral("the footnote has no Arabic: ") + caption->text()));
        toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::English);
        QCOMPARE(caption->text(), englishCaption);            // and back again, without another run
        // The run record was not duplicated by the two language changes.
        QCOMPARE(m_app->context().log.savedCalculations(), saved);
    }

    /// The panel titles and the status line of an experiment page are set by the page itself; a
    /// language change rebuilds them through apply(false), which adds no run and keeps the values.
    void languageSwitchRebuildsPanelTitlesAndStatus() {
        if (LanguageManager::instance().isArabic()) toggleLanguage();
        goTo(m_app->refraction);
        const int saved = m_app->context().log.savedCalculations();
        auto titles = [this] {
            QStringList out;
            for (QLabel* label : m_app->refraction->findChildren<QLabel*>())
                if (label->objectName() == QStringLiteral("panelTitle")) out << label->text();
            return out;
        };
        const QStringList english = titles();
        QVERIFY(!english.isEmpty());
        QVERIFY2(english.contains(QStringLiteral("Ray diagram / two incidence cases")), qPrintable(english.join(QStringLiteral(" | "))));
        toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::Arabic);
        const QStringList arabic = titles();
        QCOMPARE(arabic.size(), english.size());
        int changed = 0;
        for (int i = 0; i < arabic.size(); ++i)
            if (arabic[i] != english[i]) ++changed;
        QVERIFY2(changed > 0, qPrintable(QStringLiteral("no panel title changed: ") + arabic.join(QStringLiteral(" | "))));
        // The hint line under the inputs is rebuilt by the page too, not only by the generic walk.
        auto* hintLabel = m_app->refraction->findChild<QLabel*>(QStringLiteral("hint"));
        QVERIFY(hintLabel);
        bool hintArabic = false;
        for (const QChar ch : hintLabel->text())
            if (ch.unicode() >= 0x0600 && ch.unicode() <= 0x06ff) hintArabic = true;
        QVERIFY2(hintArabic, qPrintable(QStringLiteral("the hint stayed in English: ") + hintLabel->text()));
        QCOMPARE(m_app->context().log.savedCalculations(), saved);
        toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::English);
        QCOMPARE(titles(), english);
    }

    /// The gallery rebuilds itself from the diagram table: a language change must not shift the
    /// row-to-diagram mapping, and the heading and the caption must be in Arabic.
    void diagramGalleryShowsArabicTitlesAndCaptions() {
        if (LanguageManager::instance().isArabic()) toggleLanguage();
        goTo(m_app->diagrams);
        auto* list = m_app->diagrams->findChild<QListWidget*>(QStringLiteral("diagramList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 12);
        if (!LanguageManager::instance().isArabic()) toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::Arabic);
        list->setCurrentRow(0);
        QApplication::processEvents();
        auto* title = m_app->diagrams->findChild<QLabel*>(QStringLiteral("sectionTitle"));
        auto* caption = m_app->diagrams->findChild<QLabel*>(QStringLiteral("diagramCaption"));
        QVERIFY(title && caption);
        QCOMPARE(title->text(), QStringLiteral("الانكسار"));
        list->setCurrentRow(7);
        QApplication::processEvents();
        QCOMPARE(list->currentRow(), 7);                       // the row still means the grating
        QCOMPARE(title->text(), QStringLiteral("رتب المحزوز"));
        QVERIFY(!caption->text().isEmpty());
        toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::English);
    }

    void studyHubNotesArePerChapterSqliteAndSeparateFromMarkdownNotes() {
        goTo(m_app->studyHub);
        m_app->studyHub->selectSection(1);
        auto* noteViews = m_app->studyHub->findChild<QStackedWidget*>("hubNoteViews");
        QVERIFY(noteViews);
        if (noteViews->currentIndex() != 1) click(modeTab(m_app->studyHub, "My notes"));
        const QString sessionNotes = QString::fromStdString(m_app->context().log.notes());
        auto* hubNotes = m_app->studyHub->notesEditor();
        auto* hubSummary = m_app->studyHub->noteSummaryEditor();
        auto* summarizeButton = m_app->studyHub->summarizeNoteButton();
        auto* chapter = m_app->studyHub->findChild<QComboBox*>("hubPersonalChapterCombo");
        auto* sidebarNotes = m_app->notes->findChild<MarkdownWorkspace*>();
        QVERIFY(hubNotes && hubSummary && summarizeButton && chapter && sidebarNotes);
        const QString sidebarText = sidebarNotes->markdown();

        const QString firstKey = chapter->currentData().toString();
        const QString originalNote = "Snell's law relates angles to refractive indices. Angles are measured from the normal. A higher refractive index bends light toward the normal.";
        hubNotes->setPlainText(originalNote);
        summarizeButton->click();                     // creates a local extractive draft; the user can edit it
        QVERIFY(!hubSummary->toPlainText().isEmpty());
        const QString firstSummary = "Snell's law links angles and refractive indices.";
        hubSummary->setPlainText(firstSummary);
        m_app->studyHub->flushStudyNotes();
        QVERIFY(QFile::exists(m_app->studyHub->notesFilePath()));
        QCOMPARE(QString::fromStdString(m_app->context().log.notes()), sessionNotes);
        QCOMPARE(sidebarNotes->markdown(), sidebarText);

        auto readNote = [this](const QString& key) {
            std::pair<QString, QString> result;
            const QString connection = QStringLiteral("study-hub-test-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
            database.setDatabaseName(m_app->studyHub->notesFilePath());
            if (database.open()) {
                {
                    QSqlQuery query(database);
                    query.prepare(QStringLiteral("SELECT text, summary FROM study_hub_notes WHERE chapter_key=?"));
                    query.addBindValue(key);
                    if (query.exec() && query.next())
                        result = {query.value(0).toString(), query.value(1).toString()};
                }
                database.close();
            }
            database = QSqlDatabase();
            QSqlDatabase::removeDatabase(connection);
            return result;
        };
        const auto firstRecord = readNote(firstKey);
        QCOMPARE(firstRecord.first, originalNote);
        QCOMPARE(firstRecord.second, firstSummary);

        QVERIFY(chapter->count() > 1);
        chapter->setCurrentIndex(1);
        QCOMPARE(hubNotes->toPlainText(), QString());       // switching chapters must not copy the prior editor text
        QCOMPARE(hubSummary->toPlainText(), QString());
        QVERIFY(!summarizeButton->isEnabled());             // a blank note cannot produce a draft
        const QString secondKey = chapter->currentData().toString();
        hubNotes->setPlainText("Second chapter notes");
        QVERIFY(summarizeButton->isEnabled());
        hubSummary->setPlainText("A separate recap for chapter two.");
        m_app->studyHub->flushStudyNotes();
        const auto firstRecordAgain = readNote(firstKey);
        const auto secondRecord = readNote(secondKey);
        QCOMPARE(firstRecordAgain.first, originalNote);
        QCOMPARE(firstRecordAgain.second, firstSummary);
        QCOMPARE(secondRecord.first, QString("Second chapter notes"));
        QCOMPARE(secondRecord.second, QString("A separate recap for chapter two."));
        chapter->setCurrentIndex(0);
        QCOMPARE(hubNotes->toPlainText(), originalNote);
        QCOMPARE(hubSummary->toPlainText(), firstSummary);

        {
            const QString connection = QStringLiteral("study-hub-cleanup-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
            database.setDatabaseName(m_app->studyHub->notesFilePath());
            QVERIFY(database.open());
            {
                QSqlQuery query(database);
                QVERIFY(query.exec(QStringLiteral("DELETE FROM study_hub_notes")));
            }
            database.close();
            database = QSqlDatabase();
            QSqlDatabase::removeDatabase(connection);
        }
    }

    void calculatorHasACompactScientificKeypadAndHistory() {
        goTo(m_app->calculator);
        auto* input = m_app->calculator->findChild<QLineEdit*>("lcdInput");
        QVERIFY(input);
        auto* result = m_app->calculator->findChild<QLabel*>("calcResultValue");
        QVERIFY(result);
        const QColor expectedPlaceholder = ThemeManager::instance().theme().placeholderText;
        QVERIFY2(input->palette().color(QPalette::PlaceholderText) == expectedPlaceholder,
                 qPrintable(QStringLiteral("placeholder actual=%1 expected=%2")
                                .arg(input->palette().color(QPalette::PlaceholderText).name(),
                                     expectedPlaceholder.name())));
        auto* angle = findButton(m_app->calculator, "DEG");
        QVERIFY(angle);
        click(angle);
        QVERIFY2(angle->text() == QString("RAD"), qPrintable(QStringLiteral("angle button after first toggle: ") + angle->text()));
        click(angle);
        QVERIFY2(angle->text() == QString("DEG"), qPrintable(QStringLiteral("angle button after second toggle: ") + angle->text()));
        QVERIFY2(!m_app->calculator->findChild<QComboBox*>("keysCombo"), "the extra physics-symbol browser is still on Calculator");
        QVERIFY2(findButton(m_app->calculator, "sin") && findButton(m_app->calculator, "sec") &&
                 findButton(m_app->calculator, "abs") && findButton(m_app->calculator, "exp") &&
                 findButton(m_app->calculator, "x²") && findButton(m_app->calculator, "1/x") &&
                 findButton(m_app->calculator, "nm") && findButton(m_app->calculator, "cm") &&
                 findButton(m_app->calculator, "mm") && findButton(m_app->calculator, "µm") &&
                 findButton(m_app->calculator, "Ans") &&
                 findButton(m_app->calculator, "=") && findButton(m_app->calculator, "AC") &&
                 findButton(m_app->calculator, "DEL"), "an advanced math key is missing");
        auto* keypad = m_app->calculator->findChild<CalculatorKeypad*>("calcKeypad");
        auto* splitter = m_app->calculator->findChild<QSplitter*>("calcSplitter");
        QVERIFY(keypad && splitter);
        QVERIFY2(splitter->orientation() == Qt::Vertical,
                 qPrintable(QStringLiteral("calculator splitter orientation: %1").arg(splitter->orientation())));
        QVERIFY2(splitter->count() == 2,
                 qPrintable(QStringLiteral("calculator splitter panes: %1").arg(splitter->count())));
        QVERIFY(!splitter->childrenCollapsible());
        auto* divider = splitter->handle(1);
        QVERIFY(divider && divider->isVisibleTo(&win()));
        QVERIFY(!splitter->toolTip().isEmpty());
        auto* inputPane = splitter->widget(0);
        auto* keypadPane = splitter->widget(1);
        QVERIFY(inputPane->findChild<QLineEdit*>("lcdInput") == input);
        QVERIFY(keypadPane->isAncestorOf(keypad));
        QTRY_VERIFY(splitter->sizes().size() == 2 && splitter->sizes()[0] > 0 && splitter->sizes()[1] > 0);
        const int gap = keypad->mapTo(splitter, QPoint(0, 0)).y() - inputPane->geometry().bottom() - 1;
        QVERIFY2(gap <= ThemeManager::scaled(16), qPrintable(QStringLiteral("keypad gap above is %1 px").arg(gap)));
        QVERIFY2(keypad->findChildren<QPushButton*>().size() == 52,
                 qPrintable(QStringLiteral("calculator key count: %1").arg(keypad->findChildren<QPushButton*>().size())));
        const int keypadKeyHeight = std::min(ThemeManager::scaled(36), 45);
        for (QPushButton* key : keypad->findChildren<QPushButton*>()) {
            // The rendered height is the contract: minimumHeight() reports the stylesheet's
            // min-height for QPushButton (34 px), not the fixed height the keypad sets.
            QVERIFY2(key->height() == keypadKeyHeight && key->maximumHeight() == keypadKeyHeight,
                     qPrintable(QStringLiteral("key '%1' rendered height %2 (max %3), expected %4")
                                    .arg(key->text()).arg(key->height()).arg(key->maximumHeight()).arg(keypadKeyHeight)));
        }

        // The inverse-function keys read sin⁻¹ / cos⁻¹, the notation the course uses, while still
        // typing asin( / acos( for the parser. They come from the keypad's own label table: the
        // Designer file used to carry the text as well, the two drifted, and the keys kept showing
        // asin / acos long after the table had been changed.
        QVERIFY2(findButton(m_app->calculator, "sin⁻¹") && findButton(m_app->calculator, "cos⁻¹"),
                 "the inverse-function keys do not show sin⁻¹ / cos⁻¹");
        QVERIFY2(!findButton(m_app->calculator, "asin") && !findButton(m_app->calculator, "acos"),
                 "the inverse-function keys still show plain asin / acos");
        input->clear();
        click(findButton(m_app->calculator, "sin⁻¹"));
        QVERIFY2(input->text() == QString("asin("),
                 qPrintable("the sin⁻¹ key must type asin( for the parser, got: " + input->text()));
        input->clear();
        click(findButton(m_app->calculator, "cos⁻¹"));
        QVERIFY2(input->text() == QString("acos("),
                 qPrintable("the cos⁻¹ key must type acos( for the parser, got: " + input->text()));
        input->clear();

        auto* history = m_app->calculator->findChild<QListWidget*>("calcHistoryList");
        auto* historyEmpty = m_app->calculator->findChild<QLabel*>("calcHistoryEmpty");
        QVERIFY(history && historyEmpty && historyEmpty->isVisibleTo(&win()));
        input->setText("5");
        input->selectAll();
        click(findButton(m_app->calculator, "x²"));
        QVERIFY2(input->text() == QString("(5)^2"), qPrintable(QStringLiteral("square key inserted: ") + input->text()));
        input->setText("4");
        click(findButton(m_app->calculator, "1/x"));
        QVERIFY2(input->text() == QString("1/(4)"), qPrintable(QStringLiteral("reciprocal key inserted: ") + input->text()));
        input->clear();
        click(findButton(m_app->calculator, "sin"));
        QVERIFY2(input->text().startsWith("sin("), "the math key did not insert a plain-text function");
        QVERIFY2(input->text().indexOf('$') < 0 && !input->text().contains('\\'), "the calculator must insert plain text, not LaTeX");
        input->setText("632");
        click(findButton(m_app->calculator, "nm"));
        QVERIFY2(input->text() == QString("632*nm"),
                 qPrintable(QStringLiteral("nm key appended: ") + input->text()));

        input->setText("2+3");
        QTest::keyClick(input, Qt::Key_Return);
        QVERIFY2(result->text() == QString("5"), qPrintable(QStringLiteral("2+3 result: ") + result->text()));
        QVERIFY2(history->count() == 1, qPrintable(QStringLiteral("history item count: %1").arg(history->count())));
        QVERIFY2(history->item(0)->data(Qt::UserRole).toString() == QString("2+3"),
                 qPrintable(QStringLiteral("history expression: ") + history->item(0)->data(Qt::UserRole).toString()));
        const QRect firstEntry = history->visualItemRect(history->item(0));
        QTest::mouseClick(history->viewport(), Qt::LeftButton, Qt::NoModifier, firstEntry.center());
        QVERIFY2(input->text() == QString("2+3"),
                 qPrintable(QStringLiteral("history click restored: ") + input->text()));

        auto* clearHistory = m_app->calculator->findChild<QPushButton*>("calcHistoryClearButton");
        QVERIFY(clearHistory);
        click(clearHistory);
        QVERIFY2(history->count() == 0,
                 qPrintable(QStringLiteral("history count after clear: %1").arg(history->count())));
        QVERIFY(historyEmpty->isVisibleTo(&win()));
        input->setText("Ans+1");
        QTest::keyClick(input, Qt::Key_Return);
        QVERIFY2(result->text() == QString("6"),                         // clearing history preserves Ans = 5
                 qPrintable(QStringLiteral("Ans+1 result after clear: ") + result->text()));
    }

    void notesPageHasTheScientificKeyboard() {
        goTo(m_app->notes);
        auto* toggle = m_app->notes->findChild<QToolButton*>("notesKeyboard");
        QVERIFY2(toggle, "no keyboard toggle on the notes page");
        auto* keyboard = m_app->notes->findChild<ScientificKeyboard*>();
        QVERIFY2(keyboard && !keyboard->isVisibleTo(&win()), "the keyboard starts closed");
        auto* workspace = m_app->notes->findChild<MarkdownWorkspace*>();
        auto* notesPanel = m_app->notes->findChild<Panel*>();
        QVERIFY(workspace && notesPanel);
        const QRect panelGeometry = notesPanel->geometry();
        const int closedWorkspaceHeight = workspace->height();
        workspace->editor()->moveCursor(QTextCursor::End);                 // no selection: the snippet only inserts
        const int before = workspace->markdown().size();
        click(toggle);
        QApplication::processEvents();
        QVERIFY2(keyboard->isVisibleTo(&win()), "the keyboard did not open");
        // Opening docks the keyboard below the workspace rather than covering it or shifting the panel.
        const int openWorkspaceHeight = workspace->height();
        QVERIFY(openWorkspaceHeight < closedWorkspaceHeight);
        QVERIFY(keyboard->height() >= keyboard->minimumHeight());
        QCOMPARE(notesPanel->geometry(), panelGeometry);
        const int workspaceBottom = workspace->mapTo(m_app->notes, QPoint(0, workspace->height())).y();
        const int keyboardTop = keyboard->mapTo(m_app->notes, QPoint(0, 0)).y();
        QVERIFY(keyboardTop >= workspaceBottom);
        // opening the keyboard puts the caret inside a formula:  $…$
        QCOMPARE(workspace->markdown().size(), before + 2);
        QVERIFY(keyboard->hasFocus());
        QTest::keyClick(keyboard, Qt::Key_Escape);
        QTRY_VERIFY(!keyboard->isVisibleTo(&win()));
        QVERIFY(!toggle->isChecked());
        QCOMPARE(notesPanel->geometry(), panelGeometry);
        QTRY_VERIFY_WITH_TIMEOUT(workspace->height() > openWorkspaceHeight, 1000);
        QVERIFY2(workspace->editor()->hasFocus(), "Esc should return focus to the note editor");
    }
    void notesScientificKeyboardPreservesSelectionInsideFormula() {
        goTo(m_app->notes);
        auto* workspace = m_app->notes->findChild<MarkdownWorkspace*>();
        auto* keyboard = m_app->notes->findChild<ScientificKeyboard*>();
        auto* toggle = m_app->notes->findChild<QToolButton*>(QStringLiteral("notesKeyboard"));
        QVERIFY(workspace && keyboard && toggle);
        auto* editor = workspace->editor();
        const QString original = QStringLiteral("left selected right");
        const QString selectedText = QStringLiteral("selected");
        workspace->setMarkdown(original);

        QTextCursor selection(editor->document());
        const int selectedStart = original.indexOf(selectedText);
        selection.setPosition(selectedStart);
        selection.setPosition(selectedStart + static_cast<int>(selectedText.size()), QTextCursor::KeepAnchor);
        editor->setTextCursor(selection);
        QCOMPARE(editor->textCursor().selectedText(), selectedText);

        click(toggle);
        QVERIFY(keyboard->isVisibleTo(&win()));
        QVERIFY(keyboard->hasFocus());
        QCOMPARE(editor->toPlainText(), QStringLiteral("left $selected$ right"));
        QPushButton* lambdaKey = sciKey(keyboard, QStringLiteral("λ"));
        QVERIFY(lambdaKey);
        click(lambdaKey);
        QCOMPARE(keyboard->pending(), QStringLiteral("\\lambda"));
        click(findButton(keyboard, QStringLiteral("INSERT / ENTER  ↵")));

        const QString expected = QStringLiteral("left $selected\\lambda$ right");
        QCOMPARE(editor->toPlainText(), expected);
        const int closingDelimiter = expected.indexOf(QLatin1Char('$'), expected.indexOf(QLatin1Char('$')) + 1);
        QCOMPARE(editor->textCursor().position(), closingDelimiter);
        QVERIFY(editor->hasFocus());
        QVERIFY(keyboard->pending().isEmpty());

        keyboard->setFocus();
        QTest::keyClick(keyboard, Qt::Key_Escape);
        QTRY_VERIFY(!keyboard->isVisibleTo(&win()));
        QVERIFY(!toggle->isChecked());
        QVERIFY(editor->hasFocus());
    }

    void scientificKeyboardSharesItsControlsAndTrimsDuplicateKeys() {
        goTo(m_app->notes);
        auto* keyboard = m_app->notes->findChild<ScientificKeyboard*>();
        auto* toggle = m_app->notes->findChild<QToolButton*>("notesKeyboard");
        QVERIFY(keyboard && toggle);
        QCOMPARE(keyboard->findChildren<QPushButton*>("rkey").size(), 94);
        QCOMPARE(keyboard->findChildren<QPushButton*>("rkeyCtl").size(), 5);
        const auto categoryTabs = keyboard->findChildren<QPushButton*>("modeTab");
        QCOMPARE(categoryTabs.size(), 4);
        QCOMPARE(categoryTabs.at(0)->text(), QString("Greek symbols"));
        QCOMPARE(categoryTabs.at(1)->text(), QString("Math operators"));
        QCOMPARE(categoryTabs.at(2)->text(), QString("Functions"));
        QCOMPARE(categoryTabs.at(3)->text(), QString("Variables"));

        click(toggle);
        click(findButton(keyboard, "SHIFT"));
        click(findButton(keyboard, QString::fromUtf8("Α")));
        QCOMPARE(keyboard->pending(), QString::fromUtf8("Α"));
        click(findButton(keyboard, "AC"));
        QVERIFY(keyboard->pending().isEmpty());
        click(findButton(keyboard, "SHIFT"));
        click(toggle);
    }

    void notesPageIsOnlyTheMarkdownWorkspace() {
        win().resize(ThemeManager::scaled(1280), ThemeManager::scaled(800));
        goTo(m_app->notes);
        auto* workspace = m_app->notes->findChild<MarkdownWorkspace*>();
        QVERIFY(workspace);
        auto* notesExport = m_app->notes->findChild<QToolButton*>("exportMenu");
        QVERIFY2(notesExport && notesExport->isHidden(), "Notes must keep the shared export action hidden");
        auto* splitter = workspace->findChild<QSplitter*>();
        QVERIFY(splitter);
        QCOMPARE(splitter->orientation(), Qt::Horizontal);
        QVERIFY2(!findButton(m_app->notes, "Export workbook"), "the export GUI is still on the notes page");
        QStringList texts;
        for (auto* l : m_app->notes->findChildren<QLabel*>()) texts << l->text();
        QVERIFY2(!texts.contains("Formula reference"), "the formula reference is still on the notes page");
        QVERIFY2(!texts.contains("Export preview"), "the export preview is still on the notes page");
        QVERIFY2(m_app->notes->findChildren<RecentExportPanel*>().isEmpty(), "an export-history panel is still on the notes page");
        QVERIFY2(m_app->notes->findChildren<QTableWidget*>().isEmpty(), "an export table is still on the notes page");
    }

    void unifiedExportKeepsRecentHistoryInBothModes() {
        // The data and report panes each present the same session-backed latest export record.
        QCOMPARE(m_app->exportPage->findChildren<RecentExportPanel*>().size(), 2);
        QCOMPARE(m_app->reportPage->findChildren<RecentExportPanel*>().size(), 1);
        QCOMPARE(ExportService::fileStem("PHY104_refraction.CSV", "fallback"), QString("PHY104_refraction"));
        QCOMPARE(ExportService::outputPath("exports", "report.pdf", "fallback", ".pdf"),
                 QDir("exports").filePath("report.pdf"));
    }

    // ------------------------------------------------------------------ unified Export page: series data and report panes
    const Snapshot* selectedSeries() {
        auto* list = m_app->exportPage->seriesList();
        if (!list || !list->currentItem()) return nullptr;
        return m_app->context().log.snapshot(list->currentItem()->data(Qt::UserRole).toString().toStdString());
    }
    void exportPageListsEverySeriesAndDescribesIt() {
        goTo(m_app->exportPage);
        m_app->exportPage->showDataExport();
        auto* list = m_app->exportPage->seriesList();
        QVERIFY(list && list->count() > 0);
        int withRows = 0;                                                       // every published series that has rows
        for (const auto& entry : m_app->context().log.snapshots()) if (!entry.second.series.rows.empty()) ++withRows;
        QCOMPARE(list->count(), withRows);
        for (int i = 0; i < list->count(); ++i) {
            list->setCurrentRow(i);
            QApplication::processEvents();
            const Snapshot* snap = selectedSeries();
            QVERIFY2(snap && !snap->series.rows.empty(), "series without data in the list");
            const QStringList texts = allLabelTexts(m_app->exportPage);
            QVERIFY2(texts.contains(QString::fromStdString(snap->series.name)), "series name not described");
            QVERIFY2(texts.contains(QString::fromStdString(snap->series.description)), "series description missing");
        }
    }
    void exportPageShowsEveryRowOfTheChosenSeries() {
        goTo(m_app->exportPage);
        m_app->exportPage->showDataExport();
        auto* list = m_app->exportPage->seriesList();
        QVERIFY(list && list->count() > 0);
        int mostRows = 0;
        for (int i = 0; i < list->count(); ++i) {
            list->setCurrentRow(i);
            QApplication::processEvents();
            const Snapshot* snap = selectedSeries();
            QVERIFY(snap);
            QCOMPARE(m_app->exportPage->previewTable()->rowCount(), static_cast<int>(snap->series.rows.size()));
            QCOMPARE(m_app->exportPage->previewTable()->columnCount(), static_cast<int>(snap->series.headers.size()));
            mostRows = std::max(mostRows, m_app->exportPage->previewTable()->rowCount());
        }
        QVERIFY2(mostRows > 7, "the dedicated page must show every row, not the 7-row sample of the Notes page");
    }
    void exportPageWritesBothFormatsAndRemembersTheFile() {
        goTo(m_app->exportPage);
        m_app->exportPage->setFormat(true);                        // explicitly select Excel for this test
        const Snapshot* snap = selectedSeries();
        QVERIFY(snap);
        const QString base = "PHY104_" + QString::fromStdString(snap->series.id).section('_', 0, 0);
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/PHY104";
        QDir(dir).removeRecursively();

        click(findButton(m_app->exportPage, "Export workbook"));
        const QString workbookPath = dir + "/" + base + ".xls";
        QVERIFY2(QFile::exists(workbookPath), qPrintable("no workbook in " + dir));
        QCOMPARE(QString::fromStdString(m_app->context().log.lastExport().path), workbookPath);
        QCOMPARE(QString::fromStdString(m_app->context().log.lastExport().format), QString("Excel (.xls)"));
        QVERIFY(allLabelTexts(m_app->exportPage).contains(base + ".xls"));       // the recent-export card
        QFile workbook(workbookPath);
        QVERIFY(workbook.open(QIODevice::ReadOnly));
        const QByteArray workbookBytes = workbook.readAll();
        QVERIFY(workbookBytes.startsWith("<?xml version=\"1.0\""));             // Excel 2003 SpreadsheetML, not renamed OOXML
        QVERIFY(workbookBytes.contains("<?mso-application progid=\"Excel.Sheet\"?>"));
        QVERIFY(workbookBytes.contains("<Worksheet ss:Name=\"Measurements\">"));
        QVERIFY(!workbookBytes.startsWith("PK"));

        click(findButton(m_app->exportPage, "Export as CSV instead"));
        QVERIFY2(QFile::exists(dir + "/" + base + ".csv"), qPrintable("no CSV in " + dir));
        QCOMPARE(QString::fromStdString(m_app->context().log.lastExport().format), QString("CSV (.csv)"));
        QVERIFY(allLabelTexts(m_app->exportPage).contains(base + ".csv"));
    }
    void recentExportSurvivesARestart() {
        goTo(m_app->exportPage);
        m_app->exportPage->setFormat(true);
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/PHY104";
        QDir(dir).removeRecursively();
        click(findButton(m_app->exportPage, "Export workbook"));
        QVERIFY(m_app->context().log.hasExport());
        const QString path = QString::fromStdString(m_app->context().log.lastExport().path);
        QVERIFY(QFile::exists(path));
        App second(App::Paths{QStringLiteral(DATA_DIR) + "/content.sqlite3", sessionFile()});
        QVERIFY(second.context().log.hasExport());
        QCOMPARE(QString::fromStdString(second.context().log.lastExport().path), path);
        QStringList texts;
        for (auto* l : second.exportPage->findChildren<QLabel*>()) texts << l->text();
        QVERIFY2(texts.contains(QFileInfo(path).fileName()), "the recent-export card forgot the file");
    }

    // ------------------------------------------------------------------ the PDF report pane of the unified Export page
    void reportIncludesHistoricalCombinedPolarizationSnapshot() {
        Snapshot legacy;
        legacy.experiment = "Polarization (Malus & Brewster)";
        legacy.headline = "Historical combined polarization result";
        legacy.parameters = {{"n₁", "1.0000"}, {"n₂", "1.5000"}};
        LcdRegister result;
        result.title = "LEGACY BREWSTER RESULT";
        result.resultLabel = "BREWSTER ANGLE";
        result.resultValue = "56.3099°";
        legacy.registers = {result};
        ReportPage* page = m_app->reportPage;
        page->refreshPreview();
        const int currentPageSections = page->sectionCount();
        const bool hadLegacySnapshot = m_app->context().log.snapshot(legacy.experiment) != nullptr;
        m_app->context().log.setSnapshot(legacy);
        page->refreshPreview();
        QCOMPARE(page->sectionCount(), currentPageSections + (hadLegacySnapshot ? 0 : 1));
        QVERIFY(page->html().contains(QStringLiteral("Historical combined polarization result")));
        QVERIFY(page->html().contains(QStringLiteral("56.3099°")));
        QVERIFY(page->html().contains(QStringLiteral("1.0000")));
    }

    void reportPageCapturesEveryScreenAndWritesAPdf() {
        goTo(m_app->refraction); // give the experiment pages real layout geometry before capture
        QVERIFY(!m_app->refraction->findChild<QTabWidget*>(QStringLiteral("refractionVisualizationTabs")));
        goTo(m_app->exportPage);
        m_app->exportPage->showPdfReport();
        QApplication::processEvents();
        auto* page = m_app->reportPage;
        QTRY_VERIFY_WITH_TIMEOUT(page->sectionCount() >= 6, 2000);
        QVERIFY(page->html().contains("PHY104 Laboratory Report"));
        QVERIFY2(page->html().contains("img://diagram-"), "the diagrams were not captured");
        QVERIFY(page->html().contains("img://chart-"));
        // The Refraction analysis chart panel is hidden on the page now (the chart lives in
        // Graphing Tools), but the report still captures both the diagram and the chart.
        QVERIFY2(page->html().contains(QStringLiteral("img://diagram-refraction-tir")),
                 "the Refraction ray diagram was not captured for the report");
        QVERIFY2(page->html().contains(QStringLiteral("img://chart-refraction-tir")),
                 "the hidden Refraction analysis chart was not captured for the report");
        QVERIFY(page->html().contains("Thin-Film Interference"));

        // a section that is unticked leaves the document immediately
        QCheckBox* diagrams = nullptr;
        for (auto* c : page->findChildren<QCheckBox*>())
            if (c->text().startsWith("Diagrams")) diagrams = c;
        QVERIFY2(diagrams, "no diagrams checkbox");
        click(diagrams);
        QVERIFY(!page->html().contains("img://diagram-"));
        click(diagrams);
        QVERIFY(page->html().contains("img://diagram-"));

        // the file really is a PDF, and the recent-export card remembers it
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/PHY104";
        QDir(dir).removeRecursively();
        click(page->saveButton());
        const QString path = dir + "/PHY104_report_" + QDate::currentDate().toString("yyyy-MM-dd") + ".pdf";
        QVERIFY2(QFile::exists(path), qPrintable("no PDF at " + path));
        QVERIFY(QFileInfo(path).size() > 2000);
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.read(5), QByteArray("%PDF-"));
        file.close();
        QCOMPARE(QString::fromStdString(m_app->context().log.lastExport().format), QString("PDF report"));
        QVERIFY(allLabelTexts(page).contains(QFileInfo(path).fileName()));
    }
    void reportPrintsTheFormulasAndPicturesOfTheNotes() {
        const QString picture = m_tmp->path() + "/note-diagram.png";
        QImage wide(760, 100, QImage::Format_ARGB32);
        wide.fill(Qt::red);
        QVERIFY(wide.save(picture));
        m_app->context().setNotes(QStringLiteral(
            "# Optics\n\n1. Snell: $n₁ sin θ₁ = n₂ sin θ₂$\n2. second step\n\n$$E = mc^2$$\n\n"
            "![diagram](%1)\n\n![missing-diagram](no-such-file.png)\n\n$x = \\notacommand{y}$\n\n```\n$x$ stays code\n```\n").arg(picture));

        goTo(m_app->exportPage);
        m_app->exportPage->showPdfReport();
        QApplication::processEvents();
        auto* page = m_app->reportPage;
        page->refreshPreview();
        const QString html = page->html();
        QVERIFY2(html.contains("img://latex-0\" width=\""), "the inline formula is not a sized picture");
        QVERIFY2(html.contains("img://latex-1\" width=\""), "the display formula is not a sized picture");
        QVERIFY2(html.contains("img://note-0\" width=\"380\" height=\"50\""), "the note picture was not fitted to the preview column");
        QVERIFY2(!html.contains("img://note-1"), "a missing picture must not leave a broken image behind");
        QVERIFY2(!html.contains("img://latex-2"), "a formula the renderer rejects must not leave a broken image behind");
        QVERIFY(html.contains("<ol>") && html.contains("<pre style=\"font-family:monospace\">"));

        QTextDocument* doc = page->preview()->document();
        int images = 0, numbered = 0;
        bool formulaInListItem = false;
        for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
            if (b.textList() && b.textList()->format().style() == QTextListFormat::ListDecimal) ++numbered;
            const bool firstStep = b.text().contains("Snell:");               // "1. Snell: $n₁ sin θ₁ = n₂ sin θ₂$"
            for (auto it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().charFormat().isImageFormat()) {
                    const QTextImageFormat format = it.fragment().charFormat().toImageFormat();
                    if (!format.name().startsWith("img://latex-") && !format.name().startsWith("img://note-")) continue;   // not from the notes
                    const QVariant res = doc->resource(QTextDocument::ImageResource, QUrl(format.name()));
                    QVERIFY2(!res.value<QImage>().isNull(), qPrintable("no image behind " + format.name()));
                    QVERIFY(format.width() > 0 && format.height() > 0);
                    if (firstStep && format.name() == "img://latex-0") formulaInListItem = true;
                    ++images;
                }
        }
        QCOMPARE(images, 3);                                                 // two formulas and one picture
        QCOMPARE(numbered, 2);                                               // "1." and "2." stayed a numbered list
        QVERIFY2(formulaInListItem, "the formula of the first list item is still printed as raw Markdown");
        const QString plain = page->preview()->toPlainText();
        QVERIFY(plain.contains("missing-diagram") && plain.contains("x = \\notacommand{y}") && plain.contains("$x$ stays code"));
        m_app->context().setNotes("");
    }
    // ------------------------------------------------------------------ translation catalog drift
    void dumpCatalogWalk() {
        const QString dir = qEnvironmentVariable("PHY104_I18N_DUMP");
        if (dir.isEmpty()) QSKIP("set PHY104_I18N_DUMP to a directory to dump the catalog walk");
        const CatalogWalk walk = walkInterfaceInArabic();
        const auto write = [&dir](const char* name, const QSet<QString>& values) {
            QStringList sorted(values.begin(), values.end());
            sorted.sort();
            QFile file(dir + "/" + name);
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
            for (const QString& value : sorted) file.write(value.toUtf8().replace("\n", "\\n") + "\n");
        };
        write("used_keys.txt", walk.usedKeys);
        write("fallback_only.txt", walk.fallbackOnly);
        write("untranslated.txt", walk.untranslated);
        qInfo() << "used" << walk.usedKeys.size() << "fallbackOnly" << walk.fallbackOnly.size()
                << "untranslated" << walk.untranslated.size();
    }

    /// Localization drift: a static label the interface looks up in Arabic must be in the catalog
    /// or be one of the strings listed in tests/arabic_gaps.txt. The walk visits every page and
    /// every mode, so a new English label without a translation fails here instead of reaching an
    /// Arabic user. Measured values, numbers and formulas change from run to run and are left out:
    /// a string is checked when it has no digit and a Latin word of four letters or more.
    void arabicInterfaceHasNoUnlistedUntranslatedLabels() {
        const CatalogWalk walk = walkInterfaceInArabic();
        const QRegularExpression word(QStringLiteral("[A-Za-z]{4,}"));
        const QRegularExpression digit(QStringLiteral("[0-9]"));
        QSet<QString> missing;
        for (const QSet<QString>& strings : {walk.untranslated, walk.fallbackOnly})
            for (const QString& text : strings)
                if (text.contains(word) && !text.contains(digit)) missing.insert(text);

        QFile file(QStringLiteral(SOURCE_DIR) + QStringLiteral("/tests/arabic_gaps.txt"));
        QVERIFY2(file.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable("cannot read " + file.fileName()));
        QTextStream in(&file);
        in.setEncoding(QStringConverter::Utf8);
        QSet<QString> listed;
        int lineNumber = 0;
        while (!in.atEnd()) {
            const QString line = in.readLine();
            ++lineNumber;
            if (line.isEmpty() || line.startsWith('#')) continue;
            QString text;
            for (int i = 0; i < line.size(); ++i) {
                if (line.at(i) == '\\' && i + 1 < line.size()) {
                    const QChar next = line.at(++i);
                    text += next == 'n' ? QLatin1Char('\n') : next;          // \n is a line break, \\ a backslash
                } else {
                    text += line.at(i);
                }
            }
            QVERIFY2(!listed.contains(text), qPrintable(QStringLiteral("tests/arabic_gaps.txt lists the same string twice (line %1)").arg(lineNumber)));
            listed.insert(text);
        }

        QStringList added, removed;
        for (const QString& text : missing) if (!listed.contains(text)) added << text;
        for (const QString& text : listed) if (!missing.contains(text)) removed << text;
        added.sort();
        removed.sort();
        for (int first = 0; first < added.size(); first += 16) {
            QStringList escaped;
            for (const QString& text : added.mid(first, 16)) {
                QString oneLine = text;
                oneLine.replace(QStringLiteral("\\"), QStringLiteral("\\\\"));
                oneLine.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
                escaped << oneLine;
            }
            qInfo().noquote() << "ARABIC-CATALOG-GAP-GROUP:" << escaped.join(QStringLiteral(" ; "));
        }
        qInfo() << "Arabic interface:" << walk.usedKeys.size() << "catalog keys used,"
                << missing.size() << "static labels without a translation,"
                << added.size() << "new," << removed.size() << "translated since the list was written";
        // One short failure per string: build.yml annotates each of these lines separately, so the
        // whole list reaches the PR page instead of being truncated inside one combined annotation.
        // QVERIFY2 returns from the enclosing function on failure, so the check runs inside a
        // lambda: the return leaves the lambda and the loop still reports every label.
        const auto reportLabel = [](const QString& text) {
            // Keep the label on one log line: the workflow annotates whole lines only.
            const QString oneLine = QString(text).replace(QLatin1Char('\n'), QStringLiteral("\\n"))
                                                 .replace(QLatin1Char('\r'), QStringLiteral("\\r"));
            QVERIFY2(false, qPrintable(oneLine));
        };
        for (const QString& text : added) reportLabel(text);
        QVERIFY2(added.isEmpty(), qPrintable(QStringLiteral(
                     "%1 label(s) shown in English or in mixed Arabic are not in the catalog and not listed in "
                     "tests/arabic_gaps.txt (see the per-label failures above)")
                     .arg(added.size())));
        QVERIFY2(removed.isEmpty(), qPrintable(QStringLiteral(
                     "%1 string(s) listed in tests/arabic_gaps.txt are translated now or no longer shown; "
                     "delete them from the file: %2")
                     .arg(removed.size()).arg(removed.join(" ; "))));
    }

    /// Every catalog key with a placeholder must keep its arguments verbatim: a variable name or a
    /// path that happens to be a catalog word ("light", "Notes") must never be rewritten.
    void catalogPatternsKeepTheirArgumentsVerbatim() {
        const QHash<QString, QString>& arabicCatalog = translationCatalog().arabic();
        QVERIFY(!arabicCatalog.isEmpty());
        auto& language = LanguageManager::instance();
        if (!language.isArabic()) toggleLanguage();
        QCOMPARE(language.language(), UiLanguage::Arabic);

        // The sentinels are catalog words on purpose: the word-level fallback rewrites each of them.
        const QStringList sentinels = {"Notes", "Result", "Mirror", "Screen", "Angle",
                                      "Source", "Value", "Beam", "Summary", "Chapter"};
        for (const QString& sentinel : sentinels)
            QVERIFY2(language.text("zzz " + sentinel + " zzz") != "zzz " + sentinel + " zzz",
                     qPrintable("sentinel " + sentinel + " is not one of the words the fallback rewrites"));

        const QRegularExpression placeholder(QStringLiteral("%([1-9])"));
        int checked = 0, skipped = 0;
        for (auto it = arabicCatalog.constBegin(); it != arabicCatalog.constEnd(); ++it) {
            const QString key = it.key();
            const QString value = it.value();
            if (!key.contains(placeholder)) continue;
            QString sample;                                        // the string the sources produce
            QHash<int, QString> arguments;
            qsizetype copied = 0;
            auto matches = placeholder.globalMatch(key);
            while (matches.hasNext()) {
                const QRegularExpressionMatch match = matches.next();
                sample += key.mid(copied, match.capturedStart() - copied);
                const int index = match.captured(1).toInt();
                if (!arguments.contains(index)) arguments.insert(index, sentinels.at((index - 1) % sentinels.size()));
                sample += arguments.value(index);
                copied = match.capturedEnd();
            }
            sample += key.mid(copied);

            QString used;
            language.setLookupObserver([&used](Lookup kind, const QString& looked) {
                if (kind != Lookup::Fallback) used = looked;
            });
            const QString translated = language.text(sample);
            language.setLookupObserver(nullptr);
            if (used != key) {
                // A sample that is itself a catalog string in another case ("SAVED" + "Notes" is
                // "Saved notes") is answered by the case-insensitive lookup before any pattern runs.
                const bool shadowedByCase = !used.isEmpty() && used.toCaseFolded() == sample.toCaseFolded();
                QVERIFY2(shadowedByCase, qPrintable(QStringLiteral("pattern %1 was resolved by %2").arg(key, used)));
                ++skipped;
                continue;
            }

            QString expected = value;
            for (auto arg = arguments.cbegin(); arg != arguments.cend(); ++arg)
                expected.replace(QLatin1Char('%') + QString::number(arg.key()), arg.value());
            QCOMPARE(translated, expected);
            ++checked;
        }
        QVERIFY2(checked > 100, qPrintable(QStringLiteral("only %1 pattern keys were checked").arg(checked)));
        QVERIFY2(skipped <= 5, qPrintable(QStringLiteral("%1 pattern keys could not be exercised").arg(skipped)));
        toggleLanguage();
    }

    /// The chapter filter is rebuilt on every search: its items must be shown in the language of
    /// the moment and switch back with the rest of the interface.
    void chapterFilterIsLocalized() {
        goTo(m_app->solver);
        QComboBox* chapter = nullptr;
        for (QComboBox* combo : m_app->solver->findChildren<QComboBox*>())
            if (combo->count() > 0 && combo->itemText(0).startsWith(QStringLiteral("All chapters"))) chapter = combo;
        QVERIFY2(chapter, "the chapter filter was not found");
        QCOMPARE(chapter->accessibleName(), QStringLiteral("Filter formulas by chapter"));
        QCOMPARE(chapter->toolTip(), QStringLiteral("Filter formulas by chapter"));
        if (!LanguageManager::instance().isArabic()) toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::Arabic);
        QCOMPARE(chapter->accessibleName(), QStringLiteral("تصفية المعادلات حسب الفصل"));
        QCOMPARE(chapter->toolTip(), QStringLiteral("تصفية المعادلات حسب الفصل"));
        bool arabic = false;
        for (int i = 0; i < chapter->count(); ++i)
            if (chapter->itemText(i).startsWith(QStringLiteral("الحيود"))) arabic = true;   // "Diffraction (n)"
        QVERIFY2(arabic, qPrintable("the chapter filter is not localized: " + chapter->itemText(chapter->count() - 1)));
        toggleLanguage();
        QCOMPARE(LanguageManager::instance().language(), UiLanguage::English);
        bool english = false;
        for (int i = 0; i < chapter->count(); ++i)
            if (chapter->itemText(i).startsWith(QStringLiteral("Diffraction ("))) english = true;
        QVERIFY2(english, "the chapter filter did not switch back to English");
    }

    /// Text the student wrote (variable names, values, paths, file names) is never passed through
    /// the word-level fallback, whatever language the interface is in.
    void userAuthoredTextIsNeverTranslated() {
        auto& language = LanguageManager::instance();
        if (!language.isArabic()) toggleLanguage();
        QCOMPARE(language.language(), UiLanguage::Arabic);
        QVERIFY(language.text("zzz Notes zzz") != "zzz Notes zzz");   // the fallback does rewrite this word

        // ---- Equation Lab: what the student typed into the value and unit cells is theirs, even
        //      when it is a word the catalog knows; the status column is the app's own text
        goTo(m_app->equationLab);
        auto* lab = m_app->equationLab;
        auto* source = lab->findChild<QPlainTextEdit*>(QStringLiteral("mdEditor"));
        auto* table = lab->findChild<QTableWidget*>();
        QVERIFY(source && table);
        source->setPlainText("y = 2 * x");
        QTest::qWait(400);
        QApplication::processEvents();
        QCOMPARE(table->rowCount(), 2);
        const auto rowOf = [table](const QString& symbol) {
            for (int r = 0; r < table->rowCount(); ++r) if (table->item(r, 0)->text() == symbol) return r;
            return -1;
        };
        const int yRow = rowOf("y"), xRow = rowOf("x");
        QVERIFY2(yRow >= 0 && xRow >= 0, "the parsed variables are not listed as typed");
        table->item(xRow, 1)->setText("Notes");                       // a known value the student typed
        table->item(xRow, 2)->setText("Notes");                       // a unit the student typed
        QTest::qWait(400);                                            // the page re-reads the table
        QApplication::processEvents();
        toggleLanguage();                                           // English ...
        toggleLanguage();                                           // ... and Arabic again: the walk runs twice
        QCOMPARE(language.language(), UiLanguage::Arabic);
        QCOMPARE(table->item(yRow, 0)->text(), QStringLiteral("y"));
        QCOMPARE(table->item(xRow, 0)->text(), QStringLiteral("x"));
        QCOMPARE(table->item(xRow, 1)->text(), QStringLiteral("Notes"));
        QCOMPARE(table->item(xRow, 2)->text(), QStringLiteral("Notes"));
        QVERIFY2(table->item(yRow, 3)->text() != QStringLiteral("Computed"), "the status column is no longer translated");
        QVERIFY2(table->item(xRow, 3)->text() != QStringLiteral("Known"), "the status column is no longer translated");

        // ---- Equation Lab: a parse error that quotes what was typed
        source->setPlainText("\\Notes");
        QTest::qWait(400);
        QApplication::processEvents();
        QString parseError;
        for (auto* label : lab->findChildren<QLabel*>(QStringLiteral("eqParseDiagnostic")))
            if (label->text().contains("Notes")) parseError = label->text();
        QVERIFY2(parseError.contains("\\Notes"), qPrintable("the error lost the typed command: " + parseError));
        QVERIFY2(parseError != QStringLiteral(" Unsupported LaTeX command \\Notes"),
                 "the error message itself is not translated");

        // ---- Calculator: the error line and the history row keep the expression
        goTo(m_app->calculator);
        auto* calculator = m_app->calculator;
        auto* input = calculator->findChild<QLineEdit*>(QStringLiteral("lcdInput"));
        auto* status = calculator->findChild<QLabel*>(QStringLiteral("calcStatus"));
        auto* history = calculator->findChild<QListWidget*>(QStringLiteral("calcHistoryList"));
        QVERIFY(input && status && history);
        input->setText("Notes + 1");
        QTest::keyClick(input, Qt::Key_Return);
        QApplication::processEvents();
        QVERIFY2(status->text().contains("Notes"), qPrintable("the calculator error lost the expression: " + status->text()));
        // The status is "Math error · Unknown variable 'Notes'": comparing the whole string against
        // the bare evaluator message passes whatever the prefix says, which is how this assertion
        // stood here while the message was entirely in English. What has to hold is that the
        // explanation contains Arabic - and that the typed name survives the translation.
        const auto spelledInArabic = [](const QString& text) {
            for (const QChar ch : text)
                if (ch.unicode() >= 0x0600 && ch.unicode() <= 0x06ff) return true;
            return false;
        };
        QVERIFY2(spelledInArabic(status->text()),
                 qPrintable("the calculator error is not translated: " + status->text()));
        QCOMPARE(history->count(), 1);
        QVERIFY2(history->item(0)->text().contains("Notes + 1"), qPrintable("history row: " + history->item(0)->text()));
        toggleLanguage();
        toggleLanguage();
        QVERIFY(history->item(0)->text().contains("Notes + 1"));

        // ---- Status bar: a path goes through untouched, an interface sentence is translated
        const QString path = QStringLiteral(" /tmp/Notes/light.txt");
        QMetaObject::invokeMethod(&m_app->context(), "userMessage", Qt::DirectConnection, Q_ARG(QString, path));
        QApplication::processEvents();
        QCOMPARE(win().statusLeftText(), path);
        QMetaObject::invokeMethod(&m_app->context(), "message", Qt::DirectConnection,
                                  Q_ARG(QString, QStringLiteral("Nothing to export yet")));
        QApplication::processEvents();
        QVERIFY2(win().statusLeftText() != QStringLiteral("Nothing to export yet"), "the status bar stopped translating sentences");
        QVERIFY2(win().statusLeftText().contains("Nothing") == false, "the status bar shows English");

        // ---- Labels that end with a path or a file name are kept out of the walk
        goTo(m_app->dashboard);
        int pathLabels = 0;
        for (auto* label : m_app->dashboard->findChildren<QLabel*>())
            if (label->text().contains(m_app->context().sessionFile)) {
                ++pathLabels;
                QVERIFY2(label->property("i18nSkip").toBool(), "a label with the session path is not marked as user content");
            }
        QVERIFY(pathLabels > 0);
        goTo(m_app->studyHub);
        int fileLabels = 0;
        for (auto* label : m_app->studyHub->findChildren<QLabel*>())
            if (label->text().contains(QStringLiteral("user_data.sqlite3"))) {
                ++fileLabels;
                QVERIFY2(label->property("i18nSkip").toBool(), "the notes caption with the database name is not marked");
            }
        QVERIFY(fileLabels > 0);

        // ---- The marking itself: marked items stay, unmarked items are translated
        QWidget host;
        auto* list = new QListWidget(&host);
        auto* own = new QListWidgetItem("Notes", list);
        auto* app = new QListWidgetItem("Notes", list);
        LanguageManager::setUserContent(own);
        auto* combo = new QComboBox(&host);
        combo->addItem("Notes");
        combo->addItem("Notes");
        LanguageManager::setUserContent(combo, 0);
        auto* tree = new QTreeWidget(&host);
        tree->setColumnCount(2);
        auto* node = new QTreeWidgetItem(tree);
        node->setText(0, "Notes");
        node->setText(1, "Notes");
        LanguageManager::setUserContent(node, 0);
        auto* cells = new QTableWidget(1, 2, &host);
        cells->setItem(0, 0, new QTableWidgetItem("Notes"));
        cells->setItem(0, 1, new QTableWidgetItem("Notes"));
        LanguageManager::setUserContent(cells->item(0, 0));
        auto* label = new QLabel("Notes", &host);
        LanguageManager::setUserContent(label);
        language.apply(&host);
        QCOMPARE(own->text(), QStringLiteral("Notes"));
        QVERIFY(app->text() != QStringLiteral("Notes"));
        QCOMPARE(combo->itemText(0), QStringLiteral("Notes"));
        QVERIFY(combo->itemText(1) != QStringLiteral("Notes"));
        QCOMPARE(node->text(0), QStringLiteral("Notes"));
        QVERIFY(node->text(1) != QStringLiteral("Notes"));
        QCOMPARE(cells->item(0, 0)->text(), QStringLiteral("Notes"));
        QVERIFY(cells->item(0, 1)->text() != QStringLiteral("Notes"));
        QCOMPARE(label->text(), QStringLiteral("Notes"));

        toggleLanguage();
        QCOMPARE(language.language(), UiLanguage::English);
    }

    void modeTabsMaintainUniformFortyPixelHeight() {
        const QList<QWidget*> pages = {
            m_app->refraction, m_app->lenses, m_app->prisms, m_app->wave,
            m_app->polarization, m_app->singleSlit, m_app->grating, m_app->thinFilm,
            m_app->michelson, m_app->newton, m_app->thickLens, m_app->studyHub, m_app->exportPage
        };
        const int expectedStripH = ThemeManager::scaled(40);
        int stripsChecked = 0;
        for (QWidget* page : pages) {
            goTo(page);
            QApplication::processEvents();
            for (ModeTabs* strip : page->findChildren<ModeTabs*>()) {
                if (!strip->isVisibleTo(page)) continue;
                QVERIFY2(std::abs(strip->height() - expectedStripH) <= 1,
                         qPrintable(QStringLiteral("ModeTabs height %1 != %2 on %3")
                                        .arg(strip->height()).arg(expectedStripH).arg(page->objectName())));
                const auto buttons = strip->findChildren<QPushButton*>(QStringLiteral("modeTab"));
                QVERIFY(buttons.size() >= 2);
                const int refH = buttons.front()->height();
                QVERIFY(refH >= ThemeManager::scaled(30));
                for (QPushButton* btn : buttons) {
                    QCOMPARE(btn->height(), refH);
                }
                ++stripsChecked;
            }
        }
        QVERIFY(stripsChecked >= 12);
    }

    void experimentDiagramsAndChartsFillTheirPanels() {
        const QSize originalSize = win().size();
        const QList<ExperimentBase*> pages = {
            m_app->refraction, m_app->lenses, m_app->prisms, m_app->wave,
            m_app->polarization, m_app->singleSlit, m_app->grating, m_app->thinFilm,
            m_app->michelson, m_app->newton, m_app->thickLens
        };
        const auto fillsPanelBody = [](QWidget* widget) {
            QWidget* host = widget ? widget->parentWidget() : nullptr;
            if (!host || !host->layout()) return false;
            const QLayout* lay = host->layout();
            const QMargins m = lay->contentsMargins();
            const int index = lay->indexOf(widget);
            if (index < 0) return false;
            // Some bodies legitimately stack rows above/below the canvas or chart
            // (Thick Lens help bar, Wave's physics guide and chart readout); the
            // widget fills the content rect minus those siblings and their spacing.
            int otherHeight = 0;
            int beforeHeight = 0;
            int visibleItems = 0;
            for (int i = 0; i < lay->count(); ++i) {
                const int h = lay->itemAt(i)->geometry().height();
                if (i == index || h > 0) ++visibleItems;
                if (i == index) continue;
                otherHeight += h;
                if (i < index) beforeHeight += h;
            }
            if (visibleItems > 1) otherHeight += lay->spacing() * (visibleItems - 1);
            if (index > 0) beforeHeight += lay->spacing() * index;
            return widget->x() == m.left() && widget->width() == host->width() - m.left() - m.right() &&
                   widget->y() == m.top() + beforeHeight &&
                   widget->height() == host->height() - m.top() - m.bottom() - otherHeight;
        };
        for (const QSize& targetSize : {QSize(1920, 1080), QSize(1440, 900)}) {
            win().resize(targetSize);
            QApplication::processEvents();
            for (ExperimentBase* page : pages) {
                goTo(page);
                QApplication::processEvents();
                QWidget* diagram = page->diagramCanvas();
                QVERIFY2(diagram != nullptr, qPrintable(page->experimentName() + QStringLiteral(": missing diagram widget")));
                QVERIFY(diagram->width() > 200 && diagram->height() > 110);
                QVERIFY2(fillsPanelBody(diagram),
                         qPrintable(QStringLiteral("%1 diagram (%2x%3 at %4,%5) does not fill its panel body at %6x%7")
                                        .arg(page->experimentName()).arg(diagram->width()).arg(diagram->height())
                                        .arg(diagram->x()).arg(diagram->y())
                                        .arg(targetSize.width()).arg(targetSize.height())));
                if (QWidget* chart = page->chartWidget(); chart && chart->isVisible()) {
                    QVERIFY(chart->width() > 200 && chart->height() > 65);
                    QVERIFY2(fillsPanelBody(chart),
                             qPrintable(QStringLiteral("%1 chart (%2x%3 at %4,%5) does not fill its panel body at %6x%7")
                                            .arg(page->experimentName()).arg(chart->width()).arg(chart->height())
                                            .arg(chart->x()).arg(chart->y())
                                            .arg(targetSize.width()).arg(targetSize.height())));
                }
            }
        }
        win().resize(originalSize);
        QApplication::processEvents();
    }

    void experimentUiCarriesNoScaleOrSchematicDisclaimers() {
        const QList<QWidget*> pages = {
            m_app->refraction, m_app->lenses, m_app->prisms, m_app->wave,
            m_app->polarization, m_app->singleSlit, m_app->grating, m_app->thinFilm,
            m_app->michelson, m_app->newton, m_app->thickLens, m_app->reportPage
        };
        const QStringList forbidden = {
            QStringLiteral("SCALE:"),
            QStringLiteral("SCHEMATIC"),
            QStringLiteral("not to scale"),
            QStringLiteral("Ray fan schematic"),
            QStringLiteral("vertical scale"),
            QStringLiteral("LIVE · 1:1")
        };
        for (QWidget* page : pages) {
            for (QLabel* label : page->findChildren<QLabel*>()) {
                const QString text = label->text();
                for (const QString& token : forbidden) {
                    QVERIFY2(!text.contains(token, Qt::CaseInsensitive),
                             qPrintable(QStringLiteral("Forbidden disclaimer '%1' in label '%2'").arg(token, text)));
                }
            }
        }
        auto* reportMeta = m_app->reportPage->findChild<QLabel*>(QStringLiteral("optionsMeta"));
        QVERIFY(!reportMeta || reportMeta->text().trimmed().isEmpty());
    }

    void newtonRingsViewMatchesSharedOrderRadii() {
        goTo(m_app->newton);
        click(findControl(m_app->newton, QStringLiteral("resetParameters")));
        auto* canvas = m_app->newton->findChild<NewtonCanvas*>();
        QVERIFY(canvas);
        // Reset state: lambda = 600 nm, R = 1 m, n = 1, m = 4, so r4 = sqrt(m * lambda * R / n).
        QTRY_COMPARE_WITH_TIMEOUT(bigValue(m_app->newton), QStringLiteral("1.5492 mm"), 1500);
        QCOMPARE(canvas->input().order, 4.0);
        QVERIFY(std::abs(canvas->input().radiusM - 1.0) < 1e-9);
        const double expectedMm = std::sqrt(4.0 * 600e-9 * 1.0 / 1.0) * 1e3;
        QVERIFY2(std::abs(expectedMm - 1.5492) < 5e-5,
                 qPrintable(QStringLiteral("shared radius sqrt(m lambda R/n) = %1 mm").arg(expectedMm, 0, 'f', 4)));
    }

    void newtonRingsVectorRenderStaysSmoothAtOneXAndTwoXDpr() {
        win().resize(1440, 900);
        goTo(m_app->newton);
        click(findControl(m_app->newton, QStringLiteral("resetParameters")));
        QApplication::processEvents();
        auto* pattern = m_app->newton->findChild<NewtonRingsPanelWidget*>(QStringLiteral("newtonRingsPanel"));
        QVERIFY(pattern && pattern->width() > 260 && pattern->height() >= 260);

        auto renderAtDpr = [&](qreal dpr) {
            QImage img(pattern->size() * dpr, QImage::Format_ARGB32_Premultiplied);
            img.setDevicePixelRatio(dpr);
            img.fill(Qt::transparent);
            QPainter painter(&img);
            pattern->render(&painter);
            painter.end();
            return img;
        };
        const QImage img1x = renderAtDpr(1.0);
        const QImage img2x = renderAtDpr(2.0);
        QCOMPARE(img2x.size(), img1x.size() * 2);

        // Clear concentric rings: along a row crossing the ring field the luminance must
        // alternate bright/dark several times (one ring pair per order), at both densities.
        auto maxRingAlternations = [pattern](const QImage& img, qreal dpr) {
            const QRectF field = pattern->ringFieldRect();
            const int x0 = qRound(field.left() * dpr), x1 = std::min(img.width() - 10, qRound(field.right() * dpr));
            const int y0 = qRound(field.top() * dpr), y1 = std::min(img.height() - 10, qRound(field.bottom() * dpr));
            int best = 0;
            QVector<double> row;
            row.reserve(std::max(0, x1 - x0));
            for (int y = y0; y < y1; ++y) {
                row.clear();
                double lo = 1e9, hi = -1e9;
                for (int x = x0; x < x1; ++x) {
                    const QColor pixel = img.pixelColor(x, y);
                    const double lum = (pixel.red() + pixel.green() + pixel.blue()) / 3.0;
                    row.push_back(lum);
                    lo = std::min(lo, lum);
                    hi = std::max(hi, lum);
                }
                if (hi - lo < 30.0) continue;
                const double brightAt = lo + 0.62 * (hi - lo);
                const double darkAt = lo + 0.38 * (hi - lo);
                int state = 0, alternations = 0;
                double smooth = row.isEmpty() ? 0.0 : row.first();
                for (double lum : row) {
                    smooth += (lum - smooth) * 0.35;
                    if (state != 1 && smooth > brightAt) {
                        if (state == -1) ++alternations;
                        state = 1;
                    } else if (state != -1 && smooth < darkAt) {
                        if (state == 1) ++alternations;
                        state = -1;
                    }
                }
                best = std::max(best, alternations);
            }
            return best;
        };
        QVERIFY2(maxRingAlternations(img1x, 1.0) >= 7, "1x DPR Newton rings do not alternate as clear concentric rings");
        QVERIFY2(maxRingAlternations(img2x, 2.0) >= 7, "2x DPR Newton rings do not alternate as clear concentric rings");
        win().resize(1280, 800);
        QApplication::processEvents();
    }

    void lightSourceSelectorSyncsWavelengthAndRendersWhiteLight() {
        struct Entry { ExperimentBase* page; const char* name; };
        const Entry entries[] = {
            {m_app->prisms, "Prisms"},
            {m_app->wave, "Wave Interference"},
            {m_app->grating, "Diffraction Grating"},
            {m_app->thinFilm, "Thin-Film Interference"},
            {m_app->newton, "Newton's Rings"},
        };
        for (const Entry& entry : entries) {
            goTo(entry.page);
            click(findControl(entry.page, QStringLiteral("resetParameters")));
            QApplication::processEvents();

            auto* selector = entry.page->findChild<QComboBox*>(QStringLiteral("lightSourceSelector"));
            QVERIFY2(selector != nullptr, qPrintable(QString::fromLatin1(entry.name) + QStringLiteral(": missing lightSourceSelector")));
            QCOMPARE(selector->count(), 7);
            QCOMPARE(selector->itemText(0), QStringLiteral("White light"));
            QCOMPARE(selector->itemText(6), QStringLiteral("Custom λ"));

            UnitField* lambdaField = nullptr;
            for (UnitField* f : entry.page->findChildren<UnitField*>()) {
                if (f->objectName() == QString::fromLatin1(FieldIds::wavelength) ||
                    f->property("fieldId").toString() == QString::fromLatin1(FieldIds::wavelength)) {
                    lambdaField = f;
                    break;
                }
            }
            QVERIFY2(lambdaField != nullptr, qPrintable(QString::fromLatin1(entry.name) + QStringLiteral(": missing wavelength field")));
            if (entry.page == m_app->grating) {
                QCOMPARE(lambdaField->value(), 600.0);
                QCOMPARE(selector->currentIndex(), 2); // Orange · 600 nm reset preset
            }

            // Selecting Red · 650 nm fills wavelength = 650 nm
            chooseItem(selector, 1);
            QApplication::processEvents();
            QCOMPARE(lambdaField->value(), 650.0);

            // Editing wavelength manually switches selector to Custom λ
            typeInto(lambdaField, QStringLiteral("577"));
            QTest::keyClick(lambdaField->edit(), Qt::Key_Return);
            QTRY_COMPARE(selector->currentIndex(), 6);

            // Selecting White light activates polychromatic rendering
            chooseItem(selector, 0);
            QApplication::processEvents();
            if (entry.page == m_app->prisms) {
                auto* c = entry.page->findChild<PrismCanvas*>();
                QVERIFY(c && c->spectrumPaths().size() == 7);
            } else if (entry.page == m_app->thinFilm) {
                QVERIFY(!m_app->thinFilm->colourSwatch().isEmpty());
            } else if (entry.page == m_app->newton) {
                auto* c = entry.page->findChild<NewtonRingsPanelWidget*>(QStringLiteral("newtonRingsPanel"));
                QVERIFY(c && c->isWhiteLight());
            } else if (entry.page == m_app->grating) {
                auto* c = entry.page->findChild<GratingCanvas*>();
                QVERIFY(c && c->isWhiteLight());
            } else if (entry.page == m_app->wave) {
                auto* c = entry.page->findChild<WaveCanvas*>();
                QVERIFY(c && c->isWhiteLight());
            }

            click(findControl(entry.page, QStringLiteral("resetParameters")));
            QApplication::processEvents();
        }
    }

private:
    /// Switches to Arabic, visits every page, mode strip and menu, and records how each lookup resolved.
    CatalogWalk walkInterfaceInArabic() {
        CatalogWalk walk;
        auto& language = LanguageManager::instance();
        bool recording = true;
        language.setLookupObserver([&](Lookup kind, const QString& key) {
            if (!recording) return;
            if (kind != Lookup::Fallback) { walk.usedKeys.insert(key); return; }
            recording = false;                                    // text() below must not report itself
            const bool translated = language.text(key) != key;
            recording = true;
            (translated ? walk.fallbackOnly : walk.untranslated).insert(key);
        });
        if (!language.isArabic()) toggleLanguage();
        for (int i = 0; i < win().pageCount(); ++i) {
            go(i);
            for (QPushButton* tab : win().findChildren<QPushButton*>(QStringLiteral("modeTab")))
                if (tab->isVisibleTo(&win()) && tab->isEnabled())
                    QTest::mouseClick(tab, Qt::LeftButton, Qt::NoModifier, tab->rect().center());
            QApplication::processEvents();
            language.apply(&win());
            QApplication::processEvents();
            // The gallery shows one diagram at a time: visit every diagram and every view of it.
            if (idx(m_app->diagrams) == i) {
                auto* list = m_app->diagrams->findChild<QListWidget*>(QStringLiteral("diagramList"));
                auto* variants = m_app->diagrams->findChild<QComboBox*>(QStringLiteral("diagramVariantSelector"));
                for (int row = 0; list && row < list->count(); ++row) {
                    list->setCurrentRow(row);
                    QApplication::processEvents();
                    for (int v = 0; variants && v < variants->count(); ++v) {
                        variants->setCurrentIndex(v);
                        QApplication::processEvents();
                        language.apply(m_app->diagrams);
                        QApplication::processEvents();
                    }
                }
            }
            // A combo box can change the labels around it: try every item, then put it back.
            for (QComboBox* combo : win().page(i)->findChildren<QComboBox*>()) {
                if (!combo->isVisibleTo(&win()) || combo->count() < 2) continue;
                const int current = combo->currentIndex();
                for (int item = 0; item < combo->count(); ++item) {
                    if (item == current) continue;
                    combo->setCurrentIndex(item);
                    QApplication::processEvents();
                    language.apply(win().page(i));
                    QApplication::processEvents();
                }
                combo->setCurrentIndex(current);
                QApplication::processEvents();
            }
            language.apply(&win());
            QApplication::processEvents();
        }
        for (QMenu* menu : win().findChildren<QMenu*>()) language.apply(menu);
        language.setLookupObserver(nullptr);
        toggleLanguage();
        return walk;
    }


};

QTEST_MAIN(InteractionTest)
#include "test_interaction.moc"
