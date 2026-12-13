#include "Components.h"
#include <QAccessible>
#include "ExpressionEvaluator.h"
#include "Icons.h"
#include "LanguageManager.h"
#include "ThemeManager.h"
#include "ui_CalculatorKeypad.h"
#include "ui_ModeTabs.h"
#include "ui_NoticeCard.h"
#include "ui_Panel.h"
#include "ui_RegisterView.h"
#include "ui_ResultCard.h"
#include "ui_UnitField.h"

#include <algorithm>

#include <QButtonGroup>
#include <QDialog>
#include <QEvent>
#include <QObject>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QShowEvent>
#include <QSlider>
#include <QScrollArea>
#include <QLocale>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QDebug>
#include <QApplication>
#include <QClipboard>
#include <QPushButton>
#include <QSizePolicy>
#include <QStyle>
#include <QStringList>
#include <cmath>

namespace phy104 {

void clearLayout(QLayout* layout) {
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* w = item->widget()) { w->hide(); w->deleteLater(); }
        else if (QLayout* child = item->layout()) clearLayout(child);   // a layout item IS the layout: delete it once, below
        delete item;
    }
}

QWidget* diagramOptions(const QString& objectName, const QList<QWidget*>& options, QWidget* parent) {
    auto* group = new QWidget(parent);
    group->setObjectName(objectName);
    auto* layout = new QVBoxLayout(group);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    auto* title = new QLabel("Diagram options", group);
    title->setObjectName("fieldLabel");
    layout->addWidget(title);
    for (QWidget* option : options) {
        if (option) layout->addWidget(option);
    }
    return group;
}

QWidget* foldout(QVBoxLayout* parent, const QString& title, QLayout* contents, const QString& objectName) {
    auto* toggle = new QToolButton;
    toggle->setObjectName(objectName);
    toggle->setText(title);
    toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toggle->setArrowType(Qt::RightArrow);
    toggle->setCheckable(true);
    toggle->setCursor(Qt::PointingHandCursor);
    toggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto* body = new QWidget;
    body->setLayout(contents);
    body->hide();
    parent->addWidget(toggle);
    parent->addWidget(body);
    QObject::connect(toggle, &QToolButton::toggled, body, [toggle, body](bool expanded) {
        toggle->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
        body->setVisible(expanded);
    });
    return body;
}

QToolButton* helpButton(QWidget* owner, const QString& title, const QString& html) {
    auto* button = new QToolButton;
    button->setText("?");
    // Literal 24, matching the eleven call sites this replaced. Sizing it with
    // ThemeManager::scaled(24) would be the modern convention (44 other uses), but that is a
    // visible change at 125 %/150 % and belongs in its own commit, not inside a de-duplication
    // that is meant to be provably behaviour-preserving.
    button->setMinimumSize(24, 24);
    button->setToolTip(title);
    button->setCursor(Qt::PointingHandCursor);
    button->setAccessibleName(title);
    QObject::connect(button, &QToolButton::clicked, owner, [owner, title, html] {
        showHelpDialog(owner, title, html);
    });
    return button;
}

QPushButton* presetButton(const QString& label, const QString& tooltip, int minHeight,
                         QSizePolicy::Policy verticalPolicy, int minWidth, bool handCursor) {
    auto* b = new QPushButton(label);
    b->setObjectName("presetBtn");                  // the interaction tests find presets by this
    b->setToolTip(tooltip);
    if (handCursor) b->setCursor(Qt::PointingHandCursor);
    b->setMinimumHeight(minHeight);
    if (minWidth >= 0) b->setMinimumWidth(minWidth);
    b->setSizePolicy(QSizePolicy::Expanding, verticalPolicy);
    return b;
}

void makePanelScrollable(Panel* panel, const QString& objectName) {
    QWidget* body = panel->body()->parentWidget();
    auto* panelLayout = qobject_cast<QBoxLayout*>(panel->layout());
    Q_ASSERT(body && panelLayout);
    panelLayout->removeWidget(body);

    auto* scroll = new QScrollArea(panel);
    scroll->setObjectName(objectName);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(body);
    panelLayout->addWidget(scroll, 1);
}

QWidget* uncertaintyInputs(const QList<QPair<QString, QWidget*>>& inputs) {
    auto* root = new QWidget;
    auto* layout = new QVBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(5);

    auto* fields = new QVBoxLayout;
    fields->setContentsMargins(12, 2, 0, 0);
    fields->setSpacing(6);
    auto* hint = new QLabel("Independent standard uncertainties; enter 0 when a value is treated as exact.");
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    fields->addWidget(hint);
    for (const auto& [label, field] : inputs) {
        field->setToolTip("Standard uncertainty (1σ). Enter 0 to treat this quantity as exact.");
        fields->addWidget(labeled(label, field));
    }
    QWidget* editor = foldout(layout, "Measurement uncertainties · 1σ", fields, QStringLiteral("uncertaintyToggle"));
    editor->setObjectName("uncertaintyInputs");
    if (auto* toggle = root->findChild<QToolButton*>(QStringLiteral("uncertaintyToggle")))
        toggle->setToolTip("Expand to enter independent 1σ measurement uncertainties. Leave at 0 to treat inputs as exact.");
    return root;
}

QWidget* labeled(const QString& label, QWidget* field) {
    if (auto* unitField = qobject_cast<UnitField*>(field)) unitField->setPasteButtonVisible(false);
    field->setProperty("persistentStateKey", label);
    field->setProperty("accessibleNameSourceKey", label);
    auto* w = new QWidget;
    auto* l = new QVBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(4);
    auto* cap = new QLabel(label);
    cap->setObjectName("fieldLabel");
    field->setAccessibleName(label);
    if (auto* unitField = qobject_cast<UnitField*>(field)) {
        // Caption and unit together, so the name is complete before the first apply() runs; setError()
        // rebuilds it afterwards with the same composition. A field with no unit keeps the bare caption.
        // Read from the edit, which is where the constructor put it - a QFrame-ancestor lookup would
        // find nothing, because the property is set on the QLineEdit that actually receives focus.
        const QString unit = unitField->edit()->property("accessibleUnitText").toString();
        const QString spoken = unit.isEmpty() ? label : label + QStringLiteral(" · ") + unit;
        unitField->edit()->setAccessibleName(spoken);
        // The caption key travels with the edit, not only with the frame around it: the language walk
        // visits the edit, and without a key there it would have to treat the composed name as a key
        // of its own ("σ(λ) · nm"), which no source writes.
        unitField->edit()->setProperty("accessibleNameSourceKey", label);
        unitField->edit()->setProperty("accessibleUnitText", unit);
        unitField->setLabel(label);
        cap->setBuddy(unitField->edit());
    } else {
        cap->setBuddy(field);
    }
    cap->setMinimumWidth(0);
    cap->setMinimumHeight(0);
    cap->setWordWrap(true);
    l->addWidget(cap);
    l->addWidget(field);
    if (auto* unitField = qobject_cast<UnitField*>(field)) {           // inline error text under the field
        auto* err = new QLabel;
        err->setObjectName("fieldError");
        err->setWordWrap(true);
        // A label that merely appears is invisible to a screen reader: nothing announces a new
        // StaticText. The message is also part of the field's accessible name (see
        // UnitField::setError), and this event is the second half - it makes the platform announce
        // the change at the moment it happens rather than only when the field is next focused.
        err->setFocusPolicy(Qt::NoFocus);
        err->hide();
        l->addWidget(err);
        QObject::connect(unitField, &UnitField::errorTextChanged, err, [err](const QString& msg) {
            err->setText(msg);
            err->setVisible(!msg.isEmpty());
            if (!msg.isEmpty()) {
                // `Alert` is the event Qt offers for a change the user should be told about at the
                // moment it happens, and it is the only one of the two that exists here: Qt 6.8 has no
                // `QAccessible::Announcement` (it arrives in a later release), so asking for it does
                // not compile against the version this project targets. The message is also part of
                // the field's accessible name, so this does not replace reading on focus - it is the
                // "it just happened" half.
                QAccessibleEvent announced(err, QAccessible::Alert);
                QAccessible::updateAccessibility(&announced);
            }
        });
    }
    return w;
}

// ---------------------------------------------------------------------------- Panel
Panel::Panel(const QString& title, const QString& meta, QWidget* parent) : QFrame(parent) {
    Ui::Panel form;
    form.setupUi(this);
    m_title = form.panelTitle;
    m_meta = form.panelMeta;
    m_body = form.bodyLayout;
    m_title->setText(title);
    m_meta->setText(meta.toUpper());
    m_meta->setWordWrap(false);
    m_meta->setMinimumWidth(0);
    m_meta->setToolTip(meta);
}
QVBoxLayout* Panel::body() const {
    if (!m_body) {
        qWarning("Panel::body(): m_body was null, reinitializing lazily");
    auto* holder = new QWidget(const_cast<Panel*>(this));
    m_body = new QVBoxLayout(holder);
    m_body->setContentsMargins(12, 12, 12, 12);
    m_body->setSpacing(12);
        if (auto* root = layout())
            root->addWidget(holder);
    }
    return m_body;
}

void Panel::addHeaderWidget(QWidget* widget) {
    if (!widget || !m_title || !m_title->parentWidget()) return;
    auto* header = qobject_cast<QHBoxLayout*>(m_title->parentWidget()->layout());
    if (!header) return;
    widget->setObjectName("panelHeaderAction");
    widget->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    header->addWidget(widget, 0, Qt::AlignVCenter);
}

void Panel::setMeta(const QString& meta, const QString& tooltip) {
    m_meta->setText(meta.toUpper());
    m_meta->setToolTip(tooltip.isEmpty() ? meta : tooltip);
}
void Panel::setTitle(const QString& title) { m_title->setText(title); m_title->setWordWrap(true); m_title->setMinimumWidth(0); }

// ---------------------------------------------------------------------------- UnitField
UnitField::UnitField(const QString& unit, QWidget* parent) : QFrame(parent) {
    Ui::UnitField form;
    form.setupUi(this);
    m_shell = form.inputShell;
    m_shell->setObjectName("inputShell");
    m_edit = form.numberEdit;
    m_edit->setMinimumWidth(100);
    m_unit = form.unitLabel;
    m_unit->setObjectName("unit");
    LanguageManager::setVerbatim(m_unit);   // a unit is a symbol (nm, lines/cm, integer), never a sentence
    m_unit->setVisible(!unit.isEmpty());
    m_arrows = form.spinnerControls;
    m_pasteBtn = form.pasteButton;
    m_unit->setText(unit);
    // The unit is drawn beside the box but was never spoken: the accessible name is the caption alone,
    // so a screen reader read "σ(λ)" for a field measured in nm and the same words for one in µm. A
    // sighted reader takes the unit from the label to the right; the spoken name has to carry it too, or
    // the one number that matters most - the one with an uncertainty attached - is the ambiguous one.
    // The symbol is kept untranslated in the member and on the widget: `labeled()` reads the property to
    // build the name, and `setError()` rebuilds it from the member after a language walk.
    m_unitText = unit;
    m_edit->setProperty("accessibleUnitText", unit);

    m_edit->installEventFilter(this);
    installEventFilter(this);
    m_arrows->hide();
    // uic does not reliably apply a "visible" property to a child, so hide it here; setSlider()
    // shows it for the fields that have a range.
    if (QSlider* track = findChild<QSlider*>(QStringLiteral("unitSlider"))) track->hide();
    m_pasteBtn->setCursor(Qt::PointingHandCursor);
    m_pasteBtn->setEnabled(false);

    const auto connectArrow = [this](QToolButton* button, const char* icon, int direction) {
        button->setCursor(Qt::PointingHandCursor);
        button->setProperty("iconName", icon);
        connect(button, &QToolButton::clicked, this, [this, direction] { step(direction); });
    };
    connectArrow(form.spinUp, "chevron-up", +1);
    connectArrow(form.spinDown, "chevron-down", -1);

    // Paste button remains available to other UnitField users; dense screens can hide it.
    connect(m_pasteBtn, &QPushButton::clicked, this, [this] {
        QClipboard* cb = QApplication::clipboard();
        m_edit->insert(cb->text());
        m_edit->setFocus();
        emit edited();
    });
    connect(QApplication::clipboard(), &QClipboard::changed, this, [this] {
        m_pasteBtn->setEnabled(!QApplication::clipboard()->text().isEmpty());
    });
    m_pasteBtn->setEnabled(!QApplication::clipboard()->text().isEmpty());

    m_liveTimer = new QTimer(this);                  // live update while typing, after a short pause
    m_liveTimer->setSingleShot(true);
    m_liveTimer->setInterval(350);
    connect(m_liveTimer, &QTimer::timeout, this, &UnitField::edited);
    connect(m_edit, &QLineEdit::textEdited, m_liveTimer, qOverload<>(&QTimer::start));
    connect(m_edit, &QLineEdit::editingFinished, this, [this] {
        if (m_liveTimer->isActive()) { m_liveTimer->stop(); emit edited(); }
    });

    auto refreshIcons = [this] {
        const QColor c = ThemeManager::instance().theme().dim;
        const auto arrows = m_arrows->findChildren<QToolButton*>();
        for (auto* b : arrows)
            b->setIcon(Icons::get(b->property("iconName").toString(), c, ThemeManager::instance().theme().amber, 12));
    };
    refreshIcons();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshIcons);
}

double UnitField::value(bool* ok) const {
    QString t = m_edit->text().trimmed();
    t.replace(',', '.');
    bool good = false;
    double v = QLocale::c().toDouble(t, &good);                       // plain number: fast path
    if (!good && !t.isEmpty()) {                                      // expression: 0.5*mm, 1/3, sqrt(2), π ...
        try {
            const AngleUnit unit = m_unit->text() == "°" ? AngleUnit::Degrees : AngleUnit::Radians;
            v = ExpressionEvaluator::evaluate(t.toStdString(), {}, unit);
            good = std::isfinite(v);
        } catch (const std::exception&) {
            good = false;
        }
    }
    if (ok) *ok = good;
    return good ? v : 0.0;
}

void UnitField::setValue(double v, int decimals) {
    m_decimals = decimals;
    QString text = QString::number(v, 'f', decimals);
    if (m_plus && v > 0) text.prepend('+');
    m_edit->setText(text);
    syncSliderFromValue();
}
QString UnitField::text() const { return m_edit->text(); }
void UnitField::setText(const QString& t) { m_edit->setText(t); }
void UnitField::setUnit(const QString& u) {
    m_unit->setText(u);
    m_unit->setVisible(!u.isEmpty());
}
QString UnitField::unit() const { return m_unit->text(); }

void UnitField::setSpinner(bool on, double stepSize) {
    m_spinnerOn = on;
    m_step = stepSize;
    m_arrows->setVisible(on);
}

void UnitField::setPasteButtonVisible(bool visible) {
    m_pasteBtn->setVisible(visible);
}

void UnitField::setSlider(double minimum, double maximum, double stepSize, int decimals) {
    if (m_slider || !(stepSize > 0.0) || !(maximum > minimum)) return;   // once, and only for a real range
    m_slider = findChild<QSlider*>(QStringLiteral("unitSlider"));
    if (!m_slider) return;
    m_sliderStep = stepSize;
    m_decimals = std::max(m_decimals, decimals);   // the step is a floor on the precision shown
    // The handle's number is the value divided by the step, so the slider's own range already
    // carries the offset: a 380..780 nm field remembers the handle at 380, not at 0. A whole
    // number of steps has to cover the range, or an end would be unreachable.
    const int low = static_cast<int>(std::lround(minimum / stepSize));
    const int high = static_cast<int>(std::lround(maximum / stepSize));
    m_slider->setRange(low, std::max(low, high));
    m_slider->setSingleStep(1);
    m_slider->setPageStep(std::max(1, (high - low) / 20));
    nameSlider();
    m_slider->setVisible(true);
    m_sliderReady = true;
    // The value may already be set: setValue() ran before setSlider(), which is the other order
    // pages tend to use. Adopt it rather than letting the handle snap to the middle of the range.
    bool ok = false;
    value(&ok);
    if (ok) syncSliderFromValue();
    else m_slider->setValue(0);

    m_sliderEmitTimer = new QTimer(this);
    m_sliderEmitTimer->setSingleShot(true);
    m_sliderEmitTimer->setInterval(16);
    // Trailing edge: only report if a value arrived while the window was open, so a single move
    // does not produce a second, identical edit 16 ms later.
    connect(m_sliderEmitTimer, &QTimer::timeout, this, [this] {
        if (!m_sliderEmitPending) return;
        m_sliderEmitPending = false;
        emit edited();
    });

    connect(m_slider, &QSlider::valueChanged, this, [this](int ticks) { applySliderValue(ticks); });
}

void UnitField::showEvent(QShowEvent* event) {
    QFrame::showEvent(event);
    // bind() runs before the page sets a caption, so this is the last point at which the slider
    // can be told what it controls before it is on screen.
    nameSlider();
}

void UnitField::nameSlider() {
    if (!m_slider) return;
    const QString name = accessibleName();
    m_slider->setAccessibleName(name.isEmpty() ? QStringLiteral("Value") : name);
    m_slider->setToolTip(toolTip());
}

void UnitField::syncSliderFromValue() {
    if (!m_slider || !m_sliderReady) return;
    bool ok = false;
    const double current = value(&ok);
    if (!ok) return;                       // half-typed text: leave the handle where it is
    const int ticks = static_cast<int>(std::lround(current / m_sliderStep));
    if (m_slider->value() == ticks) return;
    const QSignalBlocker blocker(m_slider);
    m_slider->setValue(std::clamp(ticks, m_slider->minimum(), m_slider->maximum()));
}

void UnitField::applySliderValue(int ticks) {
    // Dragging the handle is the same edit as typing: write the box, then tell the page. A drag
    // produces a tick per pixel and pages recompute on edited(), so the signal is coalesced: the
    // field reports immediately, then at most once per 16 ms, and a trailing timer delivers the
    // final value so letting go of the handle is never lost.
    const double v = ticks * m_sliderStep;
    setValue(v, m_decimals);
    if (m_sliderEmitTimer->isActive()) { m_sliderEmitPending = true; return; }
    emit edited();
    m_sliderEmitTimer->start();
}

void UnitField::step(int direction) {
    bool ok = false;
    const double v = value(&ok);
    m_liveTimer->stop();
    setValue((ok ? v : 0.0) + direction * m_step, m_decimals);
    emit edited();
}

void UnitField::setLabel(const QString& label) {
    // Only remembered. `labeled()` has already set the accessible name, and re-setting it here would
    // put the English key back after a language switch, because this is the untranslated caption.
    m_label = label;
}

void UnitField::setError(bool on, const QString& message) {
    const bool changed = on != m_error;
    m_error = on;
    setProperty("error", on);
    m_shell->setProperty("error", on);
    if (changed) repolish();
    // The colour and the caption under the field are the sighted signal; this is the spoken one. A
    // screen reader announces the accessible name and nothing else about the box, so without the
    // message here an invalid field sounds exactly like a valid one - and the red border is no help
    // to a colour-blind reader either.
    //
    // The caption comes from `accessibleNameSourceKey`, which `labeled()` sets once and the language
    // walk leaves alone. Reading the current accessible name instead would work only until the first
    // error: it would then already hold "caption · message" and the next error would append to that.
    const QString source = property("accessibleNameSourceKey").toString();
    const QString caption = !m_label.isEmpty() ? m_label
                            : !source.isEmpty() ? source
                            : m_edit->accessibleName();
    // Both halves go through the language walk's memory rather than `text()` on the caption alone.
    // The caption is handed over as the key it was written as, which is what `text()` expects, and
    // the reason is already translated by the caller. Composing from a bare `text(caption)` would
    // put the English caption back under Arabic whenever an error cleared.
    // `m_edit`, not `this`: the walk visits every widget, and the properties it remembers a name by
    // live on the widget whose name it wrote, which is the QLineEdit - not the frame around it.
    const auto& language = LanguageManager::instance();
    const QString spokenCaption = language.accessibleText(m_edit, caption);
    // The unit, spoken: the caption is only half of what the box means. "σ(λ)" alone does not say
    // whether the number typed into it is nanometres or micrometres, and that caption is exactly the
    // one every experiment now shows. `accessibleUnitText` is the untranslated symbol set once by the
    // constructor; it is not a sentence key, so it is placed rather than looked up.
    const QString unit = m_unitText;
    const QString spokenCaptionWithUnit = unit.isEmpty() ? spokenCaption
                                                         : spokenCaption + QStringLiteral(" · ") + unit;
    const QString spoken = on && !message.isEmpty() ? spokenCaptionWithUnit + QStringLiteral(" · ") + message
                                                    : spokenCaptionWithUnit;
    m_edit->setAccessibleName(spoken);
    emit errorTextChanged(on ? message : QString());
}

void UnitField::repolish() {
    m_shell->style()->unpolish(m_shell);
    m_shell->style()->polish(m_shell);
    m_shell->update();
}

bool UnitField::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_edit) {
        if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut) {
            const bool focused = event->type() == QEvent::FocusIn;
            setProperty("focused", focused);
            m_shell->setProperty("focused", focused);
            repolish();
        } else if (m_spinnerOn && event->type() == QEvent::KeyPress) {
            const int key = static_cast<QKeyEvent*>(event)->key();
            if (key == Qt::Key_Up || key == Qt::Key_Down) { step(key == Qt::Key_Up ? +1 : -1); return true; }
        }
    }
    if (m_spinnerOn && event->type() == QEvent::Wheel && (watched == m_edit || watched == this) && m_edit->hasFocus()) {
        step(static_cast<QWheelEvent*>(event)->angleDelta().y() > 0 ? +1 : -1);
        return true;
    }
    return QFrame::eventFilter(watched, event);
}

// ---------------------------------------------------------------------------- ModeTabs
ModeTabs::ModeTabs(const QStringList& labels, QWidget* parent) : QWidget(parent), m_group(new QButtonGroup(this)) {
    if (objectName().isEmpty()) {
        QString stateId;
        for (const QChar ch : labels.join(QLatin1Char('_')).toLower()) {
            if (ch.isLetterOrNumber()) stateId.append(ch);
            else stateId.append(QLatin1Char('_'));
        }
        setObjectName(QStringLiteral("modeTabs_%1").arg(stateId));
    }
    setAccessibleName(labels.join(QStringLiteral(" / ")));
    setProperty("accessibleNameParts", labels);   // the language walk translates the tabs one by one
    Ui::ModeTabs form;
    form.setupUi(this);
    auto* l = form.tabsLayout;
    int id = 0;
    for (const QString& label : labels) {
        auto* b = new QPushButton(QString(label).replace("&", "&&"), this);
        b->setObjectName("modeTab");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumWidth(0);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        b->setToolTip(label);
        b->setAccessibleName(label);
        m_group->addButton(b, id++);
        l->addWidget(b, 1);
    }
    m_group->setExclusive(true);
    if (m_group->button(0)) m_group->button(0)->setChecked(true);
    connect(m_group, &QButtonGroup::idClicked, this, &ModeTabs::currentChanged);
}
int ModeTabs::current() const { return m_group->checkedId(); }
void ModeTabs::setCurrent(int index, bool notify) {
    if (auto* b = m_group->button(index)) {
        const bool changed = current() != index;
        b->setChecked(true);
        if (notify && changed) emit currentChanged(index);
    }
}

// ---------------------------------------------------------------------------- Result-card labels
namespace {
QString displayResultTitle(const std::string& source) {
    QString title = QString::fromStdString(source);
    if (title.compare(QStringLiteral("CALCULATION REGISTER"), Qt::CaseInsensitive) == 0)
        title = QStringLiteral("Calculation summary");
    // Keep the source-language string here; LanguageManager tracks this widget's original text so
    // toggling English ↔ Arabic remains reversible for dynamic result updates.
    return title;
}
}

// ---------------------------------------------------------------------------- RegisterView
RegisterView::RegisterView(QWidget* parent) : QFrame(parent) {
    Ui::RegisterView form;
    form.setupUi(this);
    m_layout = form.registerLayout;
}

void RegisterView::updateTextAlignment() {
    const bool rtl = LanguageManager::instance().isArabic();
    const auto labels = findChildren<QLabel*>();
    for (QLabel* label : labels) {
        const QString name = label->objectName();
        if (name == "regTitle") {
            const bool mode = label->property("regMode").toBool();
            const Qt::Alignment horizontal = mode
                ? (rtl ? Qt::AlignLeft : Qt::AlignRight)
                : (rtl ? Qt::AlignRight : Qt::AlignLeft);
            if (mode) label->setLayoutDirection(Qt::LeftToRight);
            label->setAlignment(horizontal | Qt::AlignVCenter);
        } else if (name == "regLine" || name == "regExtra" || name == "regCaption" || name == "regBig" || name == "lcdBig" || name == "regFoot") {
            // Keep formulas, symbols, units and numeric values in a stable LTR run in Arabic UI.
            label->setLayoutDirection(Qt::LeftToRight);
            label->setAlignment((rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignTop);
        }
    }
    QTimer::singleShot(0, this, &RegisterView::updateWrappedLabelHeights);
}

void RegisterView::updateWrappedLabelHeights() {
    for (QLabel* label : findChildren<QLabel*>()) {
        if (!label->hasHeightForWidth() || label->width() <= 0)
            continue;
        const int requiredHeight = label->heightForWidth(label->width());
        if (requiredHeight > 0 && label->minimumHeight() != requiredHeight)
            label->setMinimumHeight(requiredHeight);
    }
}

void RegisterView::resizeEvent(QResizeEvent* event) {
    QFrame::resizeEvent(event);
    QTimer::singleShot(0, this, &RegisterView::updateWrappedLabelHeights);
}

void RegisterView::changeEvent(QEvent* event) {
    QFrame::changeEvent(event);
    if (event->type() == QEvent::LayoutDirectionChange)
        updateTextAlignment();
}

void RegisterView::setRegister(const LcdRegister& reg) {
    clearLayout(m_layout);
    const auto prepareText = [](QLabel* label) {
        label->setWordWrap(true);
        label->setMinimumWidth(0);
        label->setTextFormat(Qt::PlainText);
    };

    auto& language = LanguageManager::instance();
    auto* top = new QHBoxLayout;
    auto* title = new QLabel(language.text(displayResultTitle(reg.title)));
    title->setObjectName("regTitle");
    title->setWordWrap(true);
    title->setMinimumWidth(0);
    title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
    auto* mode = new QLabel(reg.isError ? "● ERR" : QString(" ") + QString::fromStdString(reg.mode));
    mode->setObjectName("regTitle");
    mode->setProperty("regMode", true);
    mode->setWordWrap(true);
    mode->setMinimumWidth(0);
    mode->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    top->addWidget(title, 1);
    top->addWidget(mode);
    m_layout->addLayout(top);

    // Lead with the answer: the calculation trail stays available, but no longer competes
    // visually with the result when the Results panel first opens.
    if (!reg.resultLabel.empty()) {
        auto* caption = new QLabel(language.text(QString::fromStdString(reg.resultLabel)));
        caption->setObjectName("regCaption");
        prepareText(caption);
        m_layout->addWidget(caption);
    }
    if (!reg.resultValue.empty()) {
        auto* value = new QLabel(QString::fromStdString(reg.resultValue));
        value->setObjectName("lcdBig");
        value->setWordWrap(true);
        value->setMinimumWidth(0);
        value->setTextFormat(Qt::PlainText);
        m_layout->addWidget(value);
    }

    auto* detailBody = new QWidget;
    detailBody->setObjectName("resultDetails");
    auto* detailLayout = new QVBoxLayout(detailBody);
    detailLayout->setContentsMargins(0, 2, 0, 0);
    detailLayout->setSpacing(2);
    for (const std::string& line : reg.lines) {
        auto* label = new QLabel(language.text(QString::fromStdString(line)));
        label->setObjectName("regLine");
        prepareText(label);
        detailLayout->addWidget(label);
    }
    for (const std::string& line : reg.extraLines) {
        auto* label = new QLabel(language.text(QString::fromStdString(line)));
        label->setObjectName("regExtra");
        prepareText(label);
        detailLayout->addWidget(label);
    }
    constexpr auto defaultFooter = "MEM: 01        PREC: 4 DP";
    if (!reg.footer.empty() && reg.footer != defaultFooter) {
        auto* footer = new QLabel(language.text(QString::fromStdString(reg.footer)));
        footer->setObjectName("regFoot");
        prepareText(footer);
        detailLayout->addWidget(footer);
    }
    const bool hasDetails = !reg.lines.empty() || !reg.extraLines.empty() ||
                            (!reg.footer.empty() && reg.footer != defaultFooter);
    if (hasDetails) {
        auto* toggle = new QToolButton;
        toggle->setObjectName("resultDetailsToggle");
        toggle->setText("Calculation details and notes");
        toggle->setToolTip("Expand to view the supporting calculations and notes.");
        toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        toggle->setCheckable(true);
        toggle->setChecked(m_detailsExpanded);
        toggle->setArrowType(m_detailsExpanded ? Qt::DownArrow : Qt::RightArrow);
        toggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_layout->addWidget(toggle);
        m_layout->addWidget(detailBody);
        detailBody->setVisible(m_detailsExpanded);
        connect(toggle, &QToolButton::toggled, detailBody, [this, toggle, detailBody](bool expanded) {
            m_detailsExpanded = expanded;
            toggle->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
            detailBody->setVisible(expanded);
        });
    } else {
        m_detailsExpanded = false;
        detailBody->deleteLater();
    }
    updateTextAlignment();
}

// ---------------------------------------------------------------------------- ResultCard
ResultCard::ResultCard(QWidget* parent) : QFrame(parent) {
    Ui::ResultCard form;
    form.setupUi(this);
    m_title = form.resultCardTitle;
    m_caption = form.resultCardCaption;
    m_value = form.lcdBig; // retained semantic selector used by interaction tests
    m_details = form.resultCardDetails;
    m_detailsToggle = new QToolButton(this);
    m_detailsToggle->setObjectName("resultDetailsToggle");
    m_detailsToggle->setText("Calculation details and notes");
    m_detailsToggle->setToolTip("Expand to view the supporting calculations and notes.");
    m_detailsToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_detailsToggle->setArrowType(Qt::RightArrow);
    m_detailsToggle->setCheckable(true);
    m_detailsToggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto* layout = qobject_cast<QVBoxLayout*>(this->layout());
    if (layout) layout->insertWidget(layout->indexOf(m_details), m_detailsToggle);
    m_details->hide();
    connect(m_detailsToggle, &QToolButton::toggled, m_details, [this](bool expanded) {
        m_detailsToggle->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
        m_details->setVisible(expanded);
    });
}

void ResultCard::setRegister(const LcdRegister& result) {
    auto& language = LanguageManager::instance();
    m_title->setText(language.text(displayResultTitle(result.title)));
    m_caption->setText(language.text(QString::fromStdString(result.resultLabel)));
    m_value->setText(QString::fromStdString(result.resultValue));
    m_value->setVisible(!result.resultValue.empty());
    QStringList details;
    for (const auto& line : result.lines) details << language.text(QString::fromStdString(line));
    for (const auto& line : result.extraLines) details << language.text(QString::fromStdString(line));
    constexpr auto defaultFooter = "MEM: 01        PREC: 4 DP";
    if (!result.footer.empty() && result.footer != defaultFooter)
        details << language.text(QString::fromStdString(result.footer));
    m_details->setText(details.join(QLatin1Char('\n')));
    m_caption->setVisible(!result.resultLabel.empty());
    const bool hasDetails = !details.isEmpty();
    if (!hasDetails) m_detailsToggle->setChecked(false);
    m_detailsToggle->setVisible(hasDetails);
    m_details->setVisible(hasDetails && m_detailsToggle->isChecked());
}

// ---------------------------------------------------------------------------- NoticeCard
NoticeCard::NoticeCard(QWidget* parent) : QFrame(parent) {
    Ui::NoticeCard form;
    form.setupUi(this);
    m_title = form.noticeTitle;
    m_body = form.noticeBody;
}

void NoticeCard::setNotice(const QString& title, const QString& body, bool error) {
    m_title->setText(LanguageManager::instance().text(title));
    m_body->setText(LanguageManager::instance().text(body));
    setProperty("error", error);
    style()->unpolish(this);
    style()->polish(this);
}
void NoticeCard::setNotice(const Notice& n) {
    setNotice(QString::fromStdString(n.title), QString::fromStdString(n.body), n.error);
}

// ---------------------------------------------------------------------------- CalculatorKeypad
CalculatorKeypad::CalculatorKeypad(QWidget* parent) : QWidget(parent) {
    Ui::CalculatorKeypad form;
    form.setupUi(this);

    struct Key {
        const char* label;
        const char* insert;
        const char* kind;
    }; // insert: text to type, or "" for special keys
    const Key rows[7][8] = {
        {{"sin", "sin(", "calcScientific"}, {"cos", "cos(", "calcScientific"}, {"tan", "tan(", "calcScientific"},
         {"sec", "sec(", "calcScientific"}, {"csc", "csc(", "calcScientific"}, {"cot", "cot(", "calcScientific"},
         // The key reads sin⁻¹ / cos⁻¹ (the notation the course uses); it still types asin( / acos(,
         // which is what the expression parser accepts.
         {"sin⁻¹", "asin(", "calcScientific"}, {"cos⁻¹", "acos(", "calcScientific"}},
        {{"atan", "atan(", "calcScientific"}, {"√", "sqrt(", "calcScientific"}, {"abs", "abs(", "calcScientific"},
         {"ln", "ln(", "calcScientific"}, {"log", "log(", "calcScientific"}, {"sinh", "sinh(", "calcScientific"},
         {"cosh", "cosh(", "calcScientific"}, {"tanh", "tanh(", "calcScientific"}},
        {{"exp", "exp(", "calcScientific"}, {"floor", "floor(", "calcScientific"}, {"ceil", "ceil(", "calcScientific"},
         {"round", "round(", "calcScientific"}, {"sgn", "sgn(", "calcScientific"}, {"x²", "^2", "calcScientific"},
         {"x³", "^3", "calcScientific"}, {"1/x", "1/(", "calcScientific"}},
        {{"7", "7", "calcNumber"}, {"8", "8", "calcNumber"}, {"9", "9", "calcNumber"}, {"÷", "÷", "calcOperator"},
         {"(", "(", "calcOperator"}, {")", ")", "calcOperator"}, {"DEL", "", "calcAction"}, {"AC", "", "calcAction"}},
        {{"4", "4", "calcNumber"}, {"5", "5", "calcNumber"}, {"6", "6", "calcNumber"}, {"×", "×", "calcOperator"},
         {"π", "π", "calcScientific"}, {"e", "e", "calcScientific"}, {"Ans", "Ans", "calcScientific"},
         {"nm", "nm", "calcScientific"}},
        {{"1", "1", "calcNumber"}, {"2", "2", "calcNumber"}, {"3", "3", "calcNumber"}, {"−", "-", "calcOperator"},
         {"cm", "cm", "calcScientific"}, {"mm", "mm", "calcScientific"}, {"µm", "um", "calcScientific"},
         {"^", "^", "calcOperator"}},
        {{"0", "0", "calcNumber"}, {"", "", ""}, {".", ".", "calcNumber"}, {"", "", ""},
         {"+", "+", "calcOperator"}, {"", "", ""}, {"=", "", "calcEquals"}, {"", "", ""}}};

    for (int r = 0; r < 7; ++r) {
        for (int c = 0; c < 8; ++c) {
            const Key& k = rows[r][c];
            if (!*k.label) continue;
            const QString uiName = QStringLiteral("key%1%2").arg(r).arg(c);
            auto* b = findChild<QPushButton*>(uiName);
            Q_ASSERT_X(b, "CalculatorKeypad", qPrintable("Missing Designer key: " + uiName));
            if (!b) continue;
            b->setObjectName(k.kind);
            b->setMaximumHeight(36);
            b->setCursor(Qt::PointingHandCursor);
            // The label comes from this table, not from the Designer file. The .ui is hand-kept and
            // only exists so the grid geometry can be edited visually; letting it own the text let
            // the two drift, and the keypad kept reading asin/acos after the notation changed here.
            b->setText(k.label);
            LanguageManager::setVerbatim(b);   // digits, symbols and function names are typed as they are
            const QString label = k.label, text = k.insert;
            connect(b, &QPushButton::clicked, this, [this, label, text] {
                if (label == "DEL") emit backspace();
                else if (label == "AC") emit clearAll();
                else if (label == "=") emit equals();
                else emit insertText(text);
            });
        }
    }
}

namespace {
/// The help body is HTML, which the language walk never visits, so it is translated here. Only the
/// text between two tags is looked up — never a tag or an attribute value — so the markup stays as
/// written and the word-level fallback never sees a tag name. "<b>d:</b> slit separation…" splits
/// into the label "d:" and the sentence after the tag, and each is a catalog key of its own.
QString translatedHtml(const QString& html) {
    auto& language = LanguageManager::instance();
    QString out;
    qsizetype pos = 0;
    while (pos < html.size()) {
        const qsizetype tag = html.indexOf(QLatin1Char('<'), pos);
        const qsizetype textEnd = tag < 0 ? html.size() : tag;
        const QString run = html.mid(pos, textEnd - pos);
        // Only the text between tags is rewritten: a tag or an attribute may legitimately spell
        // asin( too, and rewriting it there would corrupt the markup.
        out += run.trimmed().isEmpty() ? run : LanguageManager::inverseNotation(language.text(run));
        if (tag < 0) break;
        const qsizetype end = html.indexOf(QLatin1Char('>'), tag);
        if (end < 0) { out += html.mid(tag); break; }
        out += html.mid(tag, end - tag + 1);
        pos = end + 1;
    }
    return out;
}
} // namespace

void showHelpDialog(QWidget* parent, const QString& title, const QString& html) {
    auto& language = LanguageManager::instance();
    auto* dlg = new QDialog(parent);
    dlg->setWindowTitle(language.text(title));
    dlg->setMinimumSize(520, 400);
    auto* lay = new QVBoxLayout(dlg);
    auto* browser = new QTextBrowser;
    browser->setOpenExternalLinks(false);
    browser->setHtml(translatedHtml(html));
    lay->addWidget(browser, 1);
    auto* btn = new QPushButton(language.text("Got it"));
    btn->setObjectName("primary");
    btn->setDefault(true);
    QObject::connect(btn, &QPushButton::clicked, dlg, &QDialog::accept);
    lay->addWidget(btn, 0, Qt::AlignRight);
    dlg->exec();
    dlg->deleteLater();
}

} // namespace phy104
