#pragma once
#include "BasePage.h"
#include "ExperimentReports.h"
#include "data/Preferences.h"

#include <QStringList>
#include <vector>

class QHideEvent;
class QLabel;
class QPushButton;
class QTimer;
class QVBoxLayout;

namespace phy104 {

class AppContext;
class Panel;
class RegisterView;
class UnitField;

/// Abstract base shared by the experiment modules.
///
/// ExperimentBase is a QWidget subclass (via BasePage) and owns everything that is
/// identical across the experiment screens:
///   * the page title / "Calculate & Simulate" / "Save & Export" header (BasePage)
///   * the Calculate, Stop, Send to Notes, Reset and Restore actions
///   * bound input fields with the paused / last-valid pattern
///   * the right-side Results Panel and its two formatted result cards
///   * shared logic: send-to-notes, result-card updates, apply-issues
///   * per-module field persistence via the preferences store (saveState / restoreState)
///
/// Concrete modules (Refraction, Lenses, Prisms, Wave, Newton's Rings, Michelson,
/// Thin-Film, Grating, Single-Slit, Polarization, Thick Lens) inherit from it —
/// directly or via ExperimentPage / ModelPage — and implement apply() / reset().
class ExperimentBase : public BasePage {
    Q_OBJECT
public:
    ExperimentBase(const QString& title, const QString& subtitle, const QString& experiment,
                   AppContext* context, QWidget* parent = nullptr);

    /// Persist every bound input field's current value under
    /// `ui/experimentState/<experiment>/<fieldId>`, in one transaction.
    /// Returns whether that transaction committed: false means the values on screen were not
    /// written to disk, which is the only moment the user can still be told so.
    [[nodiscard]] bool saveState(IPreferences& settings) const;
    /// Restore every bound input field from the preferences. Only takes effect the first
    /// time it is called for a given page instance (in-session edits are never
    /// clobbered by a later restore).
    void restoreState(IPreferences& settings);
    /// True once restoreState() has been applied for this instance.
    bool stateRestored() const { return m_stateRestored; }
    /// The preference keys saveState() writes for this page, relative to its
    /// `ui/experimentState/<experiment>` group: `stateVersion`, the id of every bound input field
    /// and one `control/<type>/<key>` per keyed control. The tests compare this list with
    /// tests/experiment_state_keys.txt and with the keys the pages really write, so a key can
    /// never be added, renamed or dropped unnoticed.
    QStringList stateKeys() const;

    /// Layout version of the per-page state written by saveState(). Bump it whenever a key
    /// changes meaning: controls are only read back from state written with the current version.
    static constexpr int kStateVersion = 2;

    /// The experiment name the session uses ("Thin-Film Interference", ...).
    QString experimentName() const { return m_experiment; }
    /// The live diagram canvas and chart, captured into the printable report.
    QWidget* diagramCanvas() const;
    QWidget* chartWidget() const;

    /// Start the moving diagram (travelling pulses / expanding wavefronts). Calculate
    /// starts it after applying; Stop ends it and restores the static diagram.
    void startSimulation();
    void stopSimulation();
    bool simulationRunning() const;

protected:
    struct Binding { QString id; UnitField* field; double lastValid = 0; bool hasValid = false; };
    void setLegacyStateExperiment(const QString& experiment) { m_legacyStateExperiment = experiment; }
    void bind(const QString& id, UnitField* field, bool attachGenericSlider = true);
    bool readFields();                          // parses all bound fields; marks bad ones; false on failure
    void captureValid();                        // remembers the current field values as "last valid"
    void applyIssues(const Report& report);     // inline errors, buttons, status bar, engine light
    void showRegisters(RegisterView* first, RegisterView* second, const Report& report);
    ReportContext reportContext() const;
    QString lastRunLabel() const;               // "RUN 021" for this experiment, or ""
    /// Add the shared Results surface and distribute spare vertical room between visible result sections.
    void addResultsPanel(QVBoxLayout* column, Panel* results);
    void setPanels(Panel* diagram, Panel* chart, Panel* results,
                   const QString& diagramMeta, const QString& chartMeta);
    void refreshMetas(bool paused);
    void buildButtons(QVBoxLayout* fields, const QString& hint, QVBoxLayout* footer = nullptr);  // sticky actions when footer is supplied
    void sendToNotes();                         // appends the last valid result to session notes
    void setNormalHint(const QString& text);
    /// Motion-capable pages opt in so Calculate starts their visuals and Stop pauses them.
    virtual bool hasExperimentMotion() const { return false; }
    virtual void startExperimentMotion() {}
    virtual void stopExperimentMotion() {}

    QString m_experiment;
    QString m_legacyStateExperiment;
    std::vector<Binding> m_bindings;
    Report m_last;
    bool m_haveLast = false;
    bool m_stateRestored = false;   // restoreState() applied once per instance
    QPushButton *m_calc = nullptr, *m_stop = nullptr, *m_reset = nullptr, *m_restore = nullptr;
    QLabel* m_hint = nullptr;
    QTimer* m_simTimer = nullptr;
    bool m_motionRunning = false;
    double m_simPhase = 0.0;   // animation phase in cycles while the diagram is moving

    virtual void apply(bool record) = 0;
    virtual void reset() = 0;
    void hideEvent(QHideEvent* event) override;   // leaving the page stops its moving diagram

private:
    Binding* find(const QString& id);
    Panel *m_diagramPanel = nullptr, *m_chartPanel = nullptr, *m_resultsPanel = nullptr;
    QString m_diagramMeta, m_chartMeta, m_hintText;
};

} // namespace phy104
