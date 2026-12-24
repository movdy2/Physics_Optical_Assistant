#include "ExperimentBase.h"
#include "SliderRanges.h"

#include "AppContext.h"
#include "Components.h"
#include "LanguageManager.h"
#include "Plots.h"
#include "ThemeManager.h"
#include "data/Preferences.h"
#include "ui_ExperimentActions.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDebug>
#include <QEvent>
#include <QHBoxLayout>
#include <QLayoutItem>
#include <QLabel>
#include <QList>
#include <QPushButton>
#include <QSet>
#include <QStyle>
#include <QSlider>
#include <QScrollArea>
#include <QSizePolicy>
#include <QSpacerItem>
#include <QStyle>
#include <QStringList>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace phy104 {

QString q(const std::string& s) { return QString::fromStdString(s); }

namespace {
enum class StatefulKind { Mode, Combo, Check, Slider, Tab };
struct StatefulControl { QWidget* widget; QString key; StatefulKind kind; };

// A control is persisted under `control/<type>/<persistentStateKey>`, and only when the page
// gave it that key (labeled() and the pages themselves set it). Object names,
// accessible names and the order of the controls are not stable: they change with the layout,
// with the interface language and whenever a control is added, so they are never used as keys.
QList<StatefulControl> statefulControls(const QWidget* root) {
    QList<StatefulControl> controls;
    QSet<QString> used;
    for (QWidget* widget : root->findChildren<QWidget*>()) {
        StatefulKind kind;
        QString type;
        if (qobject_cast<ModeTabs*>(widget)) { kind = StatefulKind::Mode; type = QStringLiteral("mode"); }
        else if (qobject_cast<QTabWidget*>(widget)) { kind = StatefulKind::Tab; type = QStringLiteral("tab"); }
        else if (qobject_cast<QComboBox*>(widget)) { kind = StatefulKind::Combo; type = QStringLiteral("combo"); }
        else if (qobject_cast<QCheckBox*>(widget)) { kind = StatefulKind::Check; type = QStringLiteral("check"); }
        else if (qobject_cast<QSlider*>(widget)) { kind = StatefulKind::Slider; type = QStringLiteral("slider"); }
        else continue;

        const QString id = widget->property("persistentStateKey").toString().trimmed();
        if (id.isEmpty()) continue;                       // no stable key: the page does not persist it
        const QString key = QStringLiteral("control/%1/%2").arg(type, id);
        if (used.contains(key)) {
            qWarning("ExperimentBase: two %s controls share the persistentStateKey \"%s\"; only the first is persisted",
                     qPrintable(type), qPrintable(id));
            continue;
        }
        used.insert(key);
        controls.push_back({widget, key, kind});
    }
    return controls;
}

/// Spread spare height between visible result sections so the Results panel does not end in an empty gutter.
/// The stretch gaps track show/hide changes, so a hidden register or notice never leaves a phantom gap.
class ResultPanelContentSpacing final : public QObject {
public:
    explicit ResultPanelContentSpacing(Panel* panel)
        : QObject(panel), m_layout(panel ? panel->body() : nullptr), m_refreshTimer(new QTimer(this)) {
        m_refreshTimer->setSingleShot(true);
        QObject::connect(m_refreshTimer, &QTimer::timeout, this, [this] { distributeAvailableHeight(); });

        if (m_layout) {
            for (int index = 0; index < m_layout->count(); ++index) {
                if (QWidget* widget = m_layout->itemAt(index)->widget()) {
                    m_widgets.push_back(widget);
                    widget->installEventFilter(this);
                }
            }
            scheduleRefresh();
        }
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        QWidget* widget = qobject_cast<QWidget*>(watched);
        if (widget && m_widgets.contains(widget) &&
            (event->type() == QEvent::Show || event->type() == QEvent::Hide)) {
            scheduleRefresh();
        }
        return QObject::eventFilter(watched, event);
    }

private:
    void scheduleRefresh() {
        if (m_refreshTimer && !m_refreshTimer->isActive()) m_refreshTimer->start(0);
    }

    void distributeAvailableHeight() {
        if (!m_layout) return;

        // Remove only the stretch items this helper inserted; any content spacer owned by a page is preserved.
        for (int index = m_layout->count() - 1; index >= 0; --index) {
            QLayoutItem* item = m_layout->itemAt(index);
            if (item && item->spacerItem() && m_stretches.contains(item->spacerItem()))
                delete m_layout->takeAt(index);
        }
        m_stretches.clear();

        QList<QWidget*> visibleWidgets;
        for (QWidget* widget : m_widgets)
            if (widget && !widget->isHidden()) visibleWidgets.push_back(widget);

        // Insert one equal stretch between each pair of visible sections. There is deliberately
        // no trailing stretch: the final visible result reaches the bottom of the panel body.
        for (int index = visibleWidgets.size() - 2; index >= 0; --index) {
            const int layoutIndex = m_layout->indexOf(visibleWidgets[index]);
            if (layoutIndex < 0) continue;
            m_layout->insertStretch(layoutIndex + 1, 1);
            if (QLayoutItem* item = m_layout->itemAt(layoutIndex + 1))
                if (QSpacerItem* spacer = item->spacerItem()) m_stretches.push_back(spacer);
        }
        m_layout->invalidate();
        m_layout->activate();
    }

    QVBoxLayout* m_layout = nullptr;
    QTimer* m_refreshTimer = nullptr;
    QList<QWidget*> m_widgets;
    QList<QSpacerItem*> m_stretches;
};
}

// ============================================================================ ExperimentBase (shared)
ExperimentBase::ExperimentBase(const QString& title, const QString& subtitle, const QString& experiment,
                               AppContext* ctx, QWidget* parent)
    : BasePage(title, subtitle, ctx, parent), m_experiment(experiment) {
    // A page the student has opened keeps text that apply() assembles from several pieces (register
    // lines, chart legends side by side with their numbers). The generic language walk cannot rebuild
    // those, so such a page recalculates itself after a language change. A page that was never shown
    // holds only the constructor text, which the walk translates; recalculating it would publish
    // default values as if a run had produced them. record = false, so the saved runs do not grow,
    // and an invalid field keeps the last valid diagram, exactly as an ordinary recalculation does.
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, [this] {
        if (m_stateRestored) apply(false);
    });
}

void ExperimentBase::bind(const QString& id, UnitField* field, bool attachGenericSlider) {
    field->setPasteButtonVisible(false);
    // The physics field id is also its stable QObject name. Tests, accessibility tooling, and
    // host-page integration can then find bound inputs without depending on construction order.
    if (field->objectName().isEmpty() || field->objectName() == QStringLiteral("field"))
        field->setObjectName(id);
    // One place decides whether a numeric input gets the shared generic slider. A page with a
    // domain-specific slider keeps the field binding for validation/state but opts out of a duplicate.
    if (attachGenericSlider) {
        if (const auto spec = sliderSpecFor(id))
            field->setSlider(spec->minimum, spec->maximum, spec->step, spec->decimals);
    }
    m_bindings.push_back({id, field, 0, false});
}

ExperimentBase::Binding* ExperimentBase::find(const QString& id) {
    for (Binding& b : m_bindings) if (b.id == id) return &b;
    return nullptr;
}

bool ExperimentBase::saveState(IPreferences& settings) const {
    const QString group = QStringLiteral("ui/experimentState/%1").arg(m_experiment);
    // The version, every bound field and every control are one transaction: one commit for the
    // page instead of one per key, and a page is never left half-saved.
    const auto transaction = settings.transaction();
    settings.beginGroup(group);
    settings.setValue(QStringLiteral("stateVersion"), kStateVersion);
    for (const Binding& b : m_bindings) {
        bool ok = false;
        const double v = b.field->value(&ok);
        if (ok) settings.setValue(b.id, v);
    }
    for (const StatefulControl& control : statefulControls(this)) {
        switch (control.kind) {
        case StatefulKind::Mode:
            settings.setValue(control.key, qobject_cast<ModeTabs*>(control.widget)->current());
            break;
        case StatefulKind::Combo:
            settings.setValue(control.key, qobject_cast<QComboBox*>(control.widget)->currentIndex());
            break;
        case StatefulKind::Check:
            settings.setValue(control.key, qobject_cast<QCheckBox*>(control.widget)->isChecked());
            break;
        case StatefulKind::Slider:
            settings.setValue(control.key, qobject_cast<QSlider*>(control.widget)->value());
            break;
        case StatefulKind::Tab:
            settings.setValue(control.key, qobject_cast<QTabWidget*>(control.widget)->currentIndex());
            break;
        }
    }
    settings.endGroup();
    return transaction->commit();   // the caller decides whether a lost write is worth reporting
}

QStringList ExperimentBase::stateKeys() const {
    QStringList keys{QStringLiteral("stateVersion")};
    for (const Binding& b : m_bindings) keys << b.id;
    for (const StatefulControl& control : statefulControls(this)) keys << control.key;
    return keys;
}

void ExperimentBase::restoreState(IPreferences& settings) {
    if (m_stateRestored) return;
    const QString group = QStringLiteral("ui/experimentState/%1").arg(m_experiment);
    const QString legacyGroup = m_legacyStateExperiment.isEmpty()
        ? QString() : QStringLiteral("ui/experimentState/%1").arg(m_legacyStateExperiment);
    settings.beginGroup(group);
    const auto storedValue = [&settings, &group, &legacyGroup](const QString& key) {
        QVariant stored = settings.value(key);
        if (stored.isValid() || legacyGroup.isEmpty()) return stored;
        settings.endGroup();
        settings.beginGroup(legacyGroup);
        stored = settings.value(key);
        settings.endGroup();
        settings.beginGroup(group);
        return stored;
    };
    bool restoredAny = false;
    for (Binding& b : m_bindings) {
        const QVariant stored = storedValue(b.id);
        if (!stored.isValid()) continue;
        b.field->setValue(stored.toDouble(), b.field->decimals());
        restoredAny = true;
    }

    // Controls are read back only from state written with the current layout. Older state keyed
    // them by name and position (`control/<type>/<name or "unnamed">/<index>`), which points at
    // whichever control sits in that position now, so it is ignored and the controls keep their
    // defaults. Bound fields have always used stable ids and are restored from every version.
    const QVariant storedVersion = storedValue(QStringLiteral("stateVersion"));
    const bool controlsRestorable = storedVersion.isValid() && storedVersion.toInt() == kStateVersion;
    const auto controls = controlsRestorable ? statefulControls(this) : QList<StatefulControl>{};
    // Restore sliders first; their value handlers may select a Custom combo entry.
    // Restore combo indices afterward so the user's explicitly saved preset is retained.
    for (const StatefulControl& control : controls) {
        if (control.kind == StatefulKind::Slider) {
            auto* slider = qobject_cast<QSlider*>(control.widget);
            const QVariant stored = storedValue(control.key);
            if (stored.isValid()) {
                slider->setValue(stored.toInt());
                restoredAny = true;
            }
        }
    }
    for (const StatefulControl& control : controls) {
        if (control.kind == StatefulKind::Combo) {
            auto* combo = qobject_cast<QComboBox*>(control.widget);
            const QVariant stored = storedValue(control.key);
            if (!stored.isValid()) continue;
            const int index = stored.toInt();
            if (index >= 0 && index < combo->count()) {
                combo->setCurrentIndex(index);
                restoredAny = true;
            }
        } else if (control.kind == StatefulKind::Check) {
            auto* check = qobject_cast<QCheckBox*>(control.widget);
            const QVariant stored = storedValue(control.key);
            if (stored.isValid()) {
                check->setChecked(stored.toBool());
                restoredAny = true;
            }
        }
    }
    for (const StatefulControl& control : controls) {
        if (control.kind != StatefulKind::Mode) continue;
        auto* tabs = qobject_cast<ModeTabs*>(control.widget);
        const QVariant stored = storedValue(control.key);
        if (!stored.isValid()) continue;
        const int index = stored.toInt();
        if (index >= 0 && index < tabs->findChildren<QPushButton*>(QStringLiteral("modeTab")).size()) {
            tabs->setCurrent(index, true);
            restoredAny = true;
        }
    }
    for (const StatefulControl& control : controls) {
        if (control.kind != StatefulKind::Tab) continue;
        auto* tabs = qobject_cast<QTabWidget*>(control.widget);
        const QVariant stored = storedValue(control.key);
        if (!stored.isValid()) continue;
        const int index = stored.toInt();
        if (index >= 0 && index < tabs->count()) {
            tabs->setCurrentIndex(index);
            restoredAny = true;
        }
    }
    settings.endGroup();
    m_stateRestored = true;
    if (restoredAny) apply(false);
}

bool ExperimentBase::readFields() {
    bool allGood = true;
    for (Binding& b : m_bindings) {
        bool ok = false;
        b.field->value(&ok);
        b.field->setError(!ok, LanguageManager::instance().text("Enter a number or expression."));
        allGood = allGood && ok;
    }
    if (!allGood) {                                                  // no calculation is attempted from unreadable input
        m_calc->setEnabled(false);
        Binding* firstInvalid = nullptr;
        for (Binding& b : m_bindings) {
            bool ok = false;
            b.field->value(&ok);
            if (!ok) { firstInvalid = &b; break; }
        }
        const bool canRestore = firstInvalid && firstInvalid->hasValid;
        m_reset->setVisible(false);
        m_restore->setVisible(canRestore);
        if (canRestore) m_restore->setText(LanguageManager::instance().text("Restore last valid value"));
        const QString noticeTitle = LanguageManager::instance().text("Invalid input");
        const QString noticeBody = LanguageManager::instance().text(
            "Enter a number or expression, such as 1.5 or 0.5*mm. The last valid diagram and result remain visible until corrected.");
        for (NoticeCard* notice : findChildren<NoticeCard*>()) {
            notice->setNotice(noticeTitle, noticeBody, true);
            notice->show();
            break;
        }
        if (m_hint) m_hint->setText(LanguageManager::instance().text(m_haveLast
            ? "Correct the highlighted input; the last valid result is retained."
            : "Correct the highlighted input, then calculate again."));
        StatusInfo info{"Paused", LanguageManager::instance().text("Invalid input"),
                        LanguageManager::instance().text("Correct the highlighted field"), true};
        setStatusInfo(info, true);
        refreshMetas(true);
        emit m_ctx->message(LanguageManager::instance().text("Enter a number or expression, such as 1.5 or 0.5*mm."));
    }
    return allGood;
}

void ExperimentBase::captureValid() {
    for (Binding& b : m_bindings) { bool ok = false; const double v = b.field->value(&ok); if (ok) { b.lastValid = v; b.hasValid = true; } }
}

QString ExperimentBase::lastRunLabel() const {
    for (auto it = m_ctx->log.runs().rbegin(); it != m_ctx->log.runs().rend(); ++it)
        if (it->experiment == m_experiment.toStdString()) return q(SessionLog::runLabel(it->id)).replace("#", "RUN ");
    return {};
}

ReportContext ExperimentBase::reportContext() const {
    return {m_haveLast ? &m_last : nullptr, lastRunLabel().toStdString()};
}

void ExperimentBase::addResultsPanel(QVBoxLayout* column, Panel* results) {
    if (!column || !results) return;

    // Every experiment uses the same full-height result surface. Share any spare vertical room
    // between visible sections so the final result does not stop above an empty strip at the bottom.
    results->setProperty("experimentResultsPanel", true);
    results->setTitle(QStringLiteral("Results"));
    if (results->style()) {
        results->style()->unpolish(results);
        results->style()->polish(results);
    }
    results->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    QVBoxLayout* resultsBody = results->body();
    resultsBody->setContentsMargins(
        ThemeManager::space(UiSpace::Section), ThemeManager::space(UiSpace::Standard),
        ThemeManager::space(UiSpace::Section), ThemeManager::space(UiSpace::Section));
    resultsBody->setSpacing(ThemeManager::space(UiSpace::Standard));

    // Larger display scales can make the answer, captions and explanation taller than the compact
    // Results tab. Keep the panel heading fixed and scroll its content rather than compressing
    // RegisterViews below their wrapped-text minimum, which caused labels and values to collide.
    QWidget* bodyWidget = resultsBody->parentWidget();
    auto* panelLayout = qobject_cast<QVBoxLayout*>(results->layout());
    if (bodyWidget && panelLayout) {
        const int bodyIndex = panelLayout->indexOf(bodyWidget);
        if (bodyIndex >= 0) {
            panelLayout->removeWidget(bodyWidget);
            bodyWidget->setMinimumWidth(0);
            bodyWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
            auto* scroll = new QScrollArea(results);
            scroll->setObjectName(QStringLiteral("experimentResultsScroll"));
            scroll->setProperty("experimentResultsScroll", true);
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setWidgetResizable(true);
            scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
            scroll->setFocusPolicy(Qt::StrongFocus);
            scroll->setWidget(bodyWidget);
            panelLayout->insertWidget(bodyIndex, scroll, 1);
        }
    }

    new ResultPanelContentSpacing(results);
    column->addWidget(results, 1);
}

void ExperimentBase::setPanels(Panel* d, Panel* c, Panel* r, const QString& dm, const QString& cm) {
    m_diagramPanel = d; m_chartPanel = c; m_resultsPanel = r; m_diagramMeta = dm; m_chartMeta = cm;
}

void ExperimentBase::refreshMetas(bool paused) {
    const QString run = lastRunLabel();
    const QString number = run.section(' ', 1);
    const QString isolatedNumber = number.isEmpty() ? QString() : QString(QChar(0x2066)) + number + QChar(0x2069);
    const QString isolatedRun = run.isEmpty() ? QString() : QString(QChar(0x2066)) + run + QChar(0x2069);
    if (m_diagramPanel) m_diagramPanel->setMeta(paused
        ? QString("LAST VALID") + (isolatedNumber.isEmpty() ? QString() : QString(" ") + isolatedNumber)
        : m_diagramMeta);
    if (m_chartPanel) m_chartPanel->setMeta(paused
        ? QString("STALE") + (isolatedRun.isEmpty() ? QString() : QString(" · ") + isolatedRun)
        : m_chartMeta);
    if (m_resultsPanel) {
        if (!paused) m_resultsPanel->setMeta(m_ctx->nextRunLabel());
        else if (m_haveLast) m_resultsPanel->setMeta("STALE",
            "Last valid result retained while the highlighted input is corrected.");
        else m_resultsPanel->setMeta("INPUT ERROR",
            "Correct the highlighted input before the first calculation.");
    }
}

void ExperimentBase::setNormalHint(const QString& text) {
    m_hintText = text;
    if (!m_restore->isVisible()) m_hint->setText(LanguageManager::instance().text(text));
}

QWidget* ExperimentBase::diagramCanvas() const {
    if (!m_diagramPanel) return nullptr;
    QVBoxLayout* body = m_diagramPanel->body();
    for (int i = 0; i < body->count(); ++i) {
        if (QWidget* w = body->itemAt(i)->widget()) {
            if (auto* box = qobject_cast<AspectRatioBox*>(w)) return box->contentWidget();
            return w;      // the canvas inside the panel
        }
    }
    return nullptr;
}

QWidget* ExperimentBase::chartWidget() const {
    if (!m_chartPanel) return nullptr;
    QVBoxLayout* body = m_chartPanel->body();
    for (int i = 0; i < body->count(); ++i) {
        if (QWidget* w = body->itemAt(i)->widget()) {
            if (auto* box = qobject_cast<AspectRatioBox*>(w)) return box->contentWidget();
            return w;      // the LineChart inside the panel
        }
    }
    return nullptr;
}

void ExperimentBase::buildButtons(QVBoxLayout* fields, const QString& hint, QVBoxLayout* footer) {
    // Clipboard paste adds visual clutter to dense experiment controls; keep it for non-experiment UnitFields.
    for (UnitField* field : findChildren<UnitField*>()) field->setPasteButtonVisible(false);

    auto* actionsWidget = new QWidget;
    Ui::ExperimentActions form;
    form.setupUi(actionsWidget);
    form.experimentActionsLayout->setSpacing(ThemeManager::space(UiSpace::Tight));
    form.primaryActionRowLayout->setSpacing(ThemeManager::space(UiSpace::Compact));
    m_calc = form.calculateButton;
    m_calc->setObjectName("primary");
    m_calc->setAccessibleName("Calculate and simulate experiment");
    m_calc->setProperty("primaryAction", true);
    m_calc->setProperty("controlId", QStringLiteral("calculate"));
    m_stop = form.stopButton;
    m_stop->setObjectName("secondary");
    m_stop->setAccessibleName("Stop experiment motion");
    m_stop->setProperty("controlId", QStringLiteral("stopSimulation"));
    m_stop->setToolTip("Stop the moving parts of the experiment. Calculate starts them again.");
    m_stop->setVisible(hasExperimentMotion());
    m_stop->setEnabled(false);
    m_reset = form.resetButton;
    m_reset->setObjectName("secondary");
    m_reset->setProperty("controlId", QStringLiteral("resetParameters"));
    m_restore = form.restoreButton;
    m_restore->setObjectName("secondary");
    m_restore->setProperty("controlId", QStringLiteral("restoreInput"));
    m_restore->setMinimumHeight(34);
    m_restore->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_restore->hide();
    m_hint = form.experimentHint;
    m_hint->setObjectName("hint");
    m_hint->setText(hint);
    m_hint->setWordWrap(true);
    m_hintText = hint;

    auto* send = form.sendToNotesButton;
    send->setObjectName("sendToNotes");
    send->setAccessibleName("Send to Notes");
    send->setCursor(Qt::PointingHandCursor);
    send->setMinimumHeight(34);
    send->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    send->setToolTip("Append the latest valid result to session Notes.");
    m_calc->setText("Calculate");
    m_calc->setToolTip("Calculate the current inputs and simulate the experiment.");
    m_calc->setMinimumHeight(34);
    m_calc->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_stop->setMinimumHeight(34);
    m_stop->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    for (auto* button : {m_calc, m_stop, m_reset, m_restore}) button->setCursor(Qt::PointingHandCursor);

    QVBoxLayout* actions = footer ? footer : fields;
    if (!footer) {
        fields->addSpacing(ThemeManager::space(UiSpace::Micro));
        form.experimentActionsLayout->setSpacing(fields->spacing());
    }
    actions->addWidget(actionsWidget);
    if (!footer) fields->addStretch();
    connect(send, &QPushButton::clicked, this, [this] { sendToNotes(); });
    connect(m_calc, &QPushButton::clicked, this, [this] {
        apply(true);
        if (hasExperimentMotion() && m_calc->isEnabled()) {
            const bool motionWasRunning = m_stop->isEnabled();
            startExperimentMotion();
            m_motionRunning = true;
            m_stop->setEnabled(true);
            // Publish a launch only on the stopped-to-running edge, through the shared Qt signal
            // boundary; audio and the page remain independent of one another.
            if (m_ctx && !motionWasRunning) emit m_ctx->bodySpawned();
        }
    });
    connect(m_stop, &QPushButton::clicked, this, [this] {
        stopExperimentMotion();
        m_motionRunning = false;
        m_stop->setEnabled(false);
    });
    connect(m_reset, &QPushButton::clicked, this, [this] {
        stopExperimentMotion();
        m_stop->setEnabled(false);
        reset();                                 // defaults for this module
        if (m_ctx) emit m_ctx->simulationReset(); // audio and other observers react via Qt signals
        if (!saveState(preferences())) {         // remember the reset state
            emit m_ctx->message(LanguageManager::instance().text(
                "The reset values could not be saved; they will be back to the previous ones next time."));
        }
    });
    connect(m_restore, &QPushButton::clicked, this, [this] {
        for (Binding& b : m_bindings)
            if (b.field->hasError() && b.hasValid) b.field->setValue(b.lastValid, b.field->decimals());
        apply(false);
    });
}

void ExperimentBase::startSimulation() {
    if (!m_simTimer || !ThemeManager::animationsEnabled()) return;
    m_simTimer->start();
    if (m_stop) m_stop->setEnabled(true);
}

void ExperimentBase::stopSimulation() {
    m_motionRunning = false;
    if (m_simTimer) m_simTimer->stop();
    m_simPhase = 0.0;
    // Each motion page owns its canvas animation (freeze-on-stop pulses included);
    // resetting the shared phase here would clobber that frozen frame when the page
    // is merely hidden, so stop through the same hook the Stop button uses.
    stopExperimentMotion();
    if (m_stop) m_stop->setEnabled(false);
}

bool ExperimentBase::simulationRunning() const {
    return m_motionRunning || (m_simTimer && m_simTimer->isActive());
}

void ExperimentBase::hideEvent(QHideEvent* event) {
    stopSimulation();   // a hidden page's diagram must not keep repainting unseen
    QWidget::hideEvent(event);
}

void ExperimentBase::applyIssues(const Report& r) {
    auto& language = LanguageManager::instance();
    const auto translate = [&language](const std::string& source) {
        return source.empty() ? QString() : language.text(QString::fromStdString(source));
    };
    for (Binding& b : m_bindings) b.field->setError(false);
    const bool paused = r.paused;
    if (paused) stopSimulation();
    Binding* firstWithValue = nullptr;
    QString restoreSource;
    for (const FieldIssue& issue : r.issues)
        if (Binding* b = find(q(issue.field))) {
            b->field->setError(true, translate(issue.message));
            if (!firstWithValue && b->hasValid) { firstWithValue = b; restoreSource = translate(issue.label); }
        }
    m_calc->setEnabled(!paused);
    m_reset->setVisible(!paused);
    m_restore->setVisible(paused && firstWithValue);
    if (paused && firstWithValue) {
        QString unit = firstWithValue->field->unit();
        if (unit == "integer" || unit == "order" || unit == "slits") unit.clear();            // labels, not units
        const double v = firstWithValue->lastValid;
        const QString value = QString(QChar(0x2066)) +
            (firstWithValue->field->showsPlus() && v > 0 ? QString("+") : QString()) +
            QString::number(v, 'f', firstWithValue->field->decimals()) +
            (unit.isEmpty() ? QString() : QString(" ") + unit) + QChar(0x2069);
        m_restore->setText(restoreSource + QString(" ") + value);
    }
    m_hint->setText(language.text(paused
        ? (firstWithValue ? "Restore the last-valid value, then calculate again." : "Edit the highlighted field to continue.")
        : m_hintText));

    StatusInfo info;
    if (paused) {
        const QString text = q(r.statusText);
        QString tail = text.section(" · ", 1);
        if (!tail.isEmpty()) tail[0] = tail[0].toUpper();
        info = {language.text("Paused"),
                language.text(text.section(" · ", 0, 0)),
                language.text(tail), true};
    } else if (!r.statusText.empty()) {
        // "Real image · positive distances" and "Converging element · UNDER-CORRECTED" are authored
        // sentences with a key of their own, so the whole line is looked up first. Only a line
        // without one is split, and then each half is looked up by itself.
        const QString text = q(r.statusText);
        const QString whole = language.text(text);
        if (whole != text) {
            info.mid = whole;
        } else {
            const QString head = text.section(" · ", 0, 0);
            const QString tail = text.section(" · ", 1);
            info.mid = tail.isEmpty() ? whole : language.text(head) + QStringLiteral(" · ") + language.text(tail);
        }
    }
    setStatusInfo(info, paused);
    refreshMetas(paused);
}

void ExperimentBase::sendToNotes() {
    auto& language = LanguageManager::instance();
    if (!m_haveLast) { emit m_ctx->message(language.text("Nothing to send yet: calculate first")); return; }
    // The note is written in the language of the moment: the student reads it, and text that was
    // translated at display time only would otherwise go into the notes in English.
    const auto translated = [&language](const std::string& source) { return language.text(q(source)); };
    QString md = QString("### ") + language.text(m_experiment) + "\n\n" + translated(m_last.headline) + "\n";
    for (const auto& [name, value] : m_last.parameters)
        md += QString("- ") + translated(name) + " = " + q(value) + "\n";
    for (const LcdRegister& r : m_last.registers) {
        md += QString("- **") + translated(r.title) + "**: ";
        QStringList parts;
        for (const auto& l : r.lines) parts << translated(l).trimmed();
        md += parts.join("; ");
        if (!r.resultValue.empty()) md += QString(" ") + translated(r.resultLabel) + QString(" ") + q(r.resultValue);
        for (const auto& line : r.extraLines) md += QString("; ") + translated(line).trimmed();
        md += "\n";
    }
    m_ctx->appendNotes(md);
}

void ExperimentBase::showRegisters(RegisterView* a, RegisterView* b, const Report& r) {
    if (!r.registers.empty()) a->setRegister(r.registers[0]);
    if (r.registers.size() > 1) { b->setRegister(r.registers[1]); b->show(); } else b->hide();
}

} // namespace phy104
