#include "App.h"

#include "FormulaEngine.h"
#include "FormulaManager.h"
#include "BundledContent.h"
#include "SqliteContent.h"
#include "data/SqliteSettings.h"
#include "data/SqliteUserStore.h"
#include "SolverEngine.h"
#include "ui/AppContext.h"
#include "ui/BasePage.h"
#include "ui/DashboardPage.h"
#include "ui/DiagramsPage.h"
#include "ui/EquationLabPage.h"
#include "ui/ExportPage.h"
#include "ui/ExperimentPages.h"
#include "ui/GraphingPage.h"
#include "ui/ModelExperimentPages.h"
#include "ui/MainWindow.h"
#include "ui/MathSolverPage.h"
#include "ui/LanguageManager.h"
#include "ui/NotesPage.h"
#include "ui/ReportPage.h"
#include "ui/SolverPage.h"
#include "ui/StudyHubPage.h"
#include "ui/ThemeManager.h"
#include "ui/ThickLensPage.h"

#include <QApplication>
#include <QFileInfo>
#include <stdexcept>

namespace phy104 {

App::App(const Paths& paths) {
    const QString userDataDir = QFileInfo(paths.sessionFile).absolutePath();
    const QString userDatabasePath = userDataDir + "/user_data.sqlite3";
    SqliteSettings::setDatabasePath(userDatabasePath);
    QString settingsError;
    if (!SqliteSettings::initialize(&settingsError))
        throw std::runtime_error((QStringLiteral("Could not migrate preferences: ") + settingsError).toStdString());
    const QString d = paths.contentDatabaseFile;

    // ---- data layer: the bundled course content, shipped as one read-only SQLite database
    SqliteContentDatabase content(d);
    if (!content.isReady())
        throw std::runtime_error((QStringLiteral("Could not open the content database %1: %2").arg(d, content.errorString())).toStdString());
    registerBundledContent(content.handle());   // copies the themes and the Arabic catalog out; throws when a row is invalid

    // The theme has to be applied here and nowhere earlier: apply() resolves the requested id
    // against the catalog that line above just filled, and the pages below read the resolved
    // colours while they are constructed. Applying it before this point matches nothing, so
    // ThemeManager cannot even load its Gruvbox fallback: the style sheet keeps its @tokens@, Qt
    // drops the whole sheet, and the window comes up colourless and unstyled.
    ThemeManager::loadFonts();                  // the registered families are what the style sheet names
    ThemeManager::instance().apply(*qApp, ThemeManager::storedDarkTheme());
    SqliteVariableRepository variablesRepo(content);
    SqliteConstantsRepository constantsRepo(content);
    SqliteChapterRepository chapterRepo(content);
    SqliteKeyboardRepository keyboardRepo(content);
    SqlitePresetsRepository presetsRepo(content);
    SqliteReferenceRepository referenceRepo(content);
    SqliteStudyHubRepository studyHubRepo(content);
    SqliteStudyNotesRepository studyNotesRepo(content);

    // ---- business layer
    m_engine = std::make_shared<FormulaEngine>(std::make_unique<SqliteFormulaRepository>(content),
                                               variablesRepo, constantsRepo);
    m_manager = std::make_shared<FormulaManager>(*m_engine, chapterRepo.loadAll());
    // Search indexes the English name and id. A student reading the application in Arabic sees the
    // Arabic name, so typing it has to work too: hand the manager each formula's translation.
    {
        const QHash<QString, QString>& arabic = translationCatalog().arabic();
        std::map<std::string, std::string> aliases;
        for (const auto& f : m_engine->formulas()) {
            const auto it = arabic.constFind(QString::fromStdString(f.name));
            if (it != arabic.constEnd() && !it->isEmpty())
                aliases[f.id] = it->toStdString();
        }
        m_manager->setSearchAliases(std::move(aliases));
    }
    m_solver = std::make_shared<SolverEngine>(constantsRepo.loadAll());
    for (const auto& w : m_engine->warnings()) dataWarnings << QString::fromStdString(w);
    dataErrors = m_engine->hasBrokenFormulas();

    const QString legacyStudyNotesPath = userDataDir + "/study_hub_notes.json";
    auto sqliteStore = std::make_unique<SqliteUserStore>(userDatabasePath, paths.sessionFile, legacyStudyNotesPath);
    if (!sqliteStore->isReady())
        throw std::runtime_error((QStringLiteral("Could not open the user-data database: ") + sqliteStore->errorString()).toStdString());
    IStudyHubNotesStore* studyNotesStore = sqliteStore.get();
    std::unique_ptr<ISessionStore> sessionStore = std::move(sqliteStore);
    m_context = std::make_unique<AppContext>(presetsRepo.load(), referenceRepo.loadAll(), referenceRepo.unitDiscipline(),
                                             std::move(sessionStore), "user_data.sqlite3");

    // ---- presentation layer: the order is the sidebar order of the Figma design
    m_window = std::make_unique<MainWindow>(m_context.get());
    dashboard = new DashboardPage(m_context.get());
    m_window->addPage("Dashboard", "layout-dashboard", dashboard);                          // 0
    refraction = new RefractionPage(m_context.get());
    m_window->addPage("Refraction & TIR", "split", refraction);                             // 1
    lenses = new LensesPage(m_context.get());
    m_window->addPage("Lenses & Mirrors", "focus", lenses);                                 // 2
    prisms = new PrismsPage(m_context.get());
    m_window->addPage("Prisms", "triangle", prisms);                                        // 3
    wave = new WavePage(m_context.get());
    m_window->addPage("Wave Interference (Double-Slit)", "waves", wave);                    // 4
    polarization = new PolarizationPage(m_context.get());
    m_window->addPage("Malus' law", "contrast", polarization);                              // 5
    brewster = new BrewsterPage(m_context.get());
    m_window->addPage("Brewster angle", "contrast", brewster);                               // 6
    singleSlit = new SingleSlitPage(m_context.get());
    m_window->addPage("Single-Slit Diffraction", "slit", singleSlit);                      // 7
    grating = new GratingPage(m_context.get());
    m_window->addPage("Diffraction Grating", "align-justify", grating);                     // 8
    thinFilm = new ThinFilmPage(m_context.get());
    m_window->addPage("Thin-Film Interference", "layers", thinFilm);                        // 9
    michelson = new MichelsonPage(m_context.get());
    m_window->addPage("Michelson Interferometry", "git-merge", michelson);                  // 10
    newton = new NewtonRingsPage(m_context.get());
    m_window->addPage("Newton's Rings", "circle-dot", newton);                              // 11
    thickLens = new ThickLensPage(m_context.get());
    m_window->addPage("Thick Lens & Aberration", "aperture", thickLens);                    // 12
    notes = new NotesPage(m_context.get(), keyboardRepo.scientific(), chapterRepo.loadAll(), m_engine->formulas());
    const int notesIndex = m_window->addPage("Notes", "notebook-pen", notes);             // standalone Notes shortcut
    equationLab = new EquationLabPage(m_context.get(), keyboardRepo.scientific(), chapterRepo.loadAll(), m_engine->formulas());
    m_window->addPage("Equation Lab", "square-function", equationLab);
    diagrams = new DiagramsPage;
    studyHub = new StudyHubPage(studyHubRepo.loadAll(), studyNotesRepo.loadAll(), m_context.get(), diagrams,
                                studyNotesStore, userDatabasePath);
    m_window->addPage("Study Hub", "book-open", studyHub);                                // chapters, notes, setups
    solver = new SolverPage(m_engine, m_manager, m_solver, m_context.get());
    m_window->addPage("Formula Solver", "sigma", solver);
    calculator = new MathSolverPage(m_context.get());
    m_window->addPage("Calculator", "calculator", calculator);
    exportPage = new ExportPage(m_context.get());
    const int exportIndex = m_window->addPage("Export", "download", exportPage);
    m_window->hideNavEntry("Export");  // export remains available from Dashboard and page actions, not as a sidebar shortcut
    reportPage = new ReportPage(m_context.get(), exportPage);
    exportPage->setReportPage(reportPage);
    reportPage->setSources({refraction, lenses, prisms, wave, polarization, brewster, singleSlit, grating, thinFilm, michelson, newton, thickLens});
    dashboard->setNotesPage(notesIndex);
    dashboard->setExportPage(exportIndex);
    graphing = new GraphingPage(m_context.get());
    const int graphingIndex = m_window->addPage("Graphing Tools", "chart-line", graphing);   // standalone workspace, after every experiment page

    // "Send to graph" on an experiment page: plot that experiment's chart in Graphing Tools and go there.
    // App is not a QObject, so no context object: the connection lives with the sender (m_context).
    QObject::connect(m_context.get(), &AppContext::graphRequested, [this, graphingIndex](const QString& experimentKey) {
        graphing->addExperimentLayer(experimentKey);
        m_window->navigateToPage(graphingIndex);
    });

    // Route each shared page-header Export action into the matching mode of the unified Export destination.
    for (int i = 0; i < m_window->pageCount(); ++i) {
        auto* page = qobject_cast<BasePage*>(m_window->page(i));
        if (!page) continue;
        QObject::connect(page, &BasePage::exportFormatRequested, m_window.get(), [this, exportIndex](int format) {
            if (format == 0) exportPage->showPdfReport();
            else exportPage->setFormat(format == 1);        // 1 = Excel (.xls), 2 = CSV (.csv)
            m_window->navigateToPage(exportIndex);
        });
    }

    QObject::connect(dashboard, &BasePage::openPageRequested, m_window.get(), [this, exportIndex](int index) {
        if (index == exportIndex) exportPage->showDataExport();
        m_window->navigateToPage(index);
    });

    // "New session": the window owns every editor, so it flushes pending work first and only
    // then lets the dashboard ask; the confirmation hands the reset back to the window.
    QObject::connect(dashboard, &DashboardPage::newSessionRequested, m_window.get(), [this] {
        m_window->flushPendingWork();
        dashboard->askNewSession();   // the dashboard member (captured through this)
    });
    QObject::connect(dashboard, &DashboardPage::newSessionConfirmed, m_window.get(), [this] {
        m_window->startNewSession();
    });

    // Restore the last-used experiment module after every page has been added to the stack.
    m_window->restoreLastPage();
    LanguageManager::instance().apply(m_window.get());
}

App::~App() = default;

} // namespace phy104
