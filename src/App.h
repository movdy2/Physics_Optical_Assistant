#pragma once
// Builds the whole application: data layer -> business layer -> presentation layer.
// main() and the tests use the same class, so tests exercise the real thing.
#include <QString>
#include <QStringList>
#include <memory>

namespace phy104 {

class AppContext;
class DashboardPage;
class DiagramsPage;
class EquationLabPage;
class StudyHubPage;
class ExportPage;
class GratingPage;
class MichelsonPage;
class NewtonRingsPage;
class BrewsterPage;
class PolarizationPage;
class SingleSlitPage;
class ThickLensPage;
class ThinFilmPage;
class FormulaEngine;
class GraphingPage;
class FormulaManager;
class LensesPage;
class MainWindow;
class MathSolverPage;
class NotesPage;
class PrismsPage;
class ReportPage;
class RefractionPage;
class SolverEngine;
class SolverPage;
class WavePage;

class App {
public:
    struct Paths {
        QString contentDatabaseFile;  // data/content.sqlite3 shipped with the application; opened read-only
        QString sessionFile;          // legacy .phy import path; the user database is created beside it
    };

    /// Throws std::runtime_error when a data file is missing or invalid. Constructing one applies
    /// the saved theme, so a QApplication must already exist: the theme is resolved only against the
    /// bundled catalog this constructor registers, and the pages below read those colours as they
    /// are built. That ordering is what keeps the window from coming up unstyled.
    explicit App(const Paths& paths);
    ~App();

    MainWindow& window() { return *m_window; }
    AppContext& context() { return *m_context; }

    // pages (owned by the window)
    DashboardPage* dashboard = nullptr;
    RefractionPage* refraction = nullptr;
    LensesPage* lenses = nullptr;
    PrismsPage* prisms = nullptr;
    WavePage* wave = nullptr;
    PolarizationPage* polarization = nullptr;
    BrewsterPage* brewster = nullptr;
    SingleSlitPage* singleSlit = nullptr;
    GratingPage* grating = nullptr;
    ThinFilmPage* thinFilm = nullptr;
    ThickLensPage* thickLens = nullptr;
    MichelsonPage* michelson = nullptr;
    NewtonRingsPage* newton = nullptr;
    EquationLabPage* equationLab = nullptr;
    StudyHubPage* studyHub = nullptr;
    NotesPage* notes = nullptr;
    ExportPage* exportPage = nullptr;
    ReportPage* reportPage = nullptr; // embedded in ExportPage; no separate sidebar entry
    SolverPage* solver = nullptr;
    MathSolverPage* calculator = nullptr;
    GraphingPage* graphing = nullptr;
    DiagramsPage* diagrams = nullptr;

    /// Warnings found while loading the data files (shown once at start-up).
    QStringList dataWarnings;

    /// True when `dataWarnings` includes a formula that cannot be used at all, as opposed to content
    /// that is merely incomplete. Only this decides whether start-up stops for the student.
    bool dataErrors = false;

private:
    std::unique_ptr<AppContext> m_context;
    std::shared_ptr<FormulaEngine> m_engine;
    std::shared_ptr<FormulaManager> m_manager;
    std::shared_ptr<SolverEngine> m_solver;
    std::unique_ptr<MainWindow> m_window;
};

} // namespace phy104
