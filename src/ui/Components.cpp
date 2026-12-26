#include "Components.h"
#include <QAccessible>
#include "ExpressionEvaluator.h"
#include "Icons.h"
#include "LanguageManager.h"
#include "ThemeManager.h"
#include "ui_CalculatorKeypad.h"
#include "ui_DiagramOptions.h"
#include "ui_Foldout.h"
#include "LatexRenderer.h"
#include "ui_HelpDialog.h"
#include "ui_LabeledControl.h"
#include "ui_ModeTabs.h"
#include "ui_NoticeCard.h"
#include "ui_Panel.h"
#include "ui_RegisterView.h"
#include "ui_ResultCard.h"
#include "ui_UnitField.h"
#include "ui_UncertaintyInputs.h"

#include <algorithm>
#include <cmath>

#include <QButtonGroup>
#include <QComboBox>
#include <QDialog>
#include <QEvent>
#include <QObject>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>
#include <QKeyEvent>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSlider>
#include <QLocale>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextOption>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QDebug>
#include <QApplication>
#include <QComboBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSizePolicy>
#include <QStyle>
#include <QStringList>
#include <cmath>

namespace phy104 {
namespace {
void repolishStyle(QWidget* widget) {
    if (!widget || !widget->style()) return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->updateGeometry();
    widget->update();
}
}

void clearLayout(QLayout* layout) {
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* w = item->widget()) { w->hide(); w->deleteLater(); }
        else if (QLayout* child = item->layout()) clearLayout(child);   // a layout item IS the layout: delete it once, below
        delete item;
    }
}

void configureExperimentControls(Panel* panel) {
    if (!panel) return;
    panel->setProperty("experimentControlsPanel", true);
    repolishStyle(panel);
    panel->body()->setContentsMargins(
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::Section),
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::Section));
    panel->body()->setSpacing(ThemeManager::space(UiSpace::Comfortable));
}

ExperimentControlLayouts createExperimentControls(Panel* panel, const QString& scrollObjectName) {
    if (!panel) return {};
    configureExperimentControls(panel);

    // Built in code rather than from a .ui file: one scrolling fields column with the action
    // footer pinned below it, so Calculate and friends stay reachable at every window height
    // while a long field list scrolls. The scroll area never scrolls sideways — the fields and
    // the footer actions wrap or stack instead of clipping.
    auto* content = new QWidget(panel);
    content->setObjectName(QStringLiteral("experimentControlsContent"));
    auto* panelLayout = new QVBoxLayout(content);
    panelLayout->setContentsMargins(0, 0, 0, 0);
    panelLayout->setSpacing(ThemeManager::space(UiSpace::Comfortable));

    auto* scroll = new QScrollArea(content);
    scroll->setObjectName(scrollObjectName.isEmpty() ? QStringLiteral("controlsScroll") : scrollObjectName);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setProperty("experimentControlsScroll", true);
    scroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* fieldWidget = new QWidget(scroll);
    auto* fields = new QVBoxLayout(fieldWidget);
    fields->setContentsMargins(0, 0, 0, 0);
    fields->setSpacing(ThemeManager::space(UiSpace::Comfortable));
    scroll->setWidget(fieldWidget);

    auto* footer = new QFrame(content);
    footer->setObjectName(QStringLiteral("experimentActionFooter"));
    footer->setFrameShape(QFrame::NoFrame);
    footer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto* actions = new QVBoxLayout(footer);
    actions->setContentsMargins(0, 0, 0, 0);
    actions->setSpacing(ThemeManager::space(UiSpace::Standard));

    panelLayout->addWidget(scroll, 1);
    panelLayout->addWidget(footer, 0);
    panel->body()->addWidget(content, 1);
    return {fields, actions, panelLayout};
}

QWidget* diagramOptions(const QString& objectName, const QList<QWidget*>& options, QWidget* parent) {
    auto* group = new QWidget(parent);
    Ui::DiagramOptions form;
    form.setupUi(group);
    group->setObjectName(objectName);
    group->setProperty("experimentDiagramOptions", true);
    group->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    QLabel* title = form.diagramOptionsTitle;
    title->setMinimumWidth(0);
    title->setWordWrap(true);
    for (QWidget* option : options) {
        if (!option) continue;
        option->setProperty("compactOption", true);
        option->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        option->setMinimumHeight(24);
        repolishStyle(option);
        form.diagramOptionLayout->addWidget(option);
    }
    form.diagramOptionLayout->setSpacing(ThemeManager::space(UiSpace::Micro));
    repolishStyle(group);
    return group;
}

QWidget* foldout(QVBoxLayout* parent, const QString& title, QLayout* contents, const QString& objectName) {
    auto* container = new QWidget;
    Ui::Foldout form;
    form.setupUi(container);
    auto* toggle = form.foldoutToggle;
    auto* body = form.foldoutBody;
    toggle->setObjectName(objectName);
    toggle->setProperty("foldoutControl", true);
    toggle->setText(title);
    toggle->setAccessibleName(title);
    toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toggle->setArrowType(Qt::RightArrow);  // native triangular caret; QSS supplies the theme colour
    toggle->setCheckable(true);
    toggle->setCursor(Qt::PointingHandCursor);
    toggle->setFocusPolicy(Qt::StrongFocus);
    toggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    body->setProperty("foldoutBody", true);
    if (auto* bodyLayout = qobject_cast<QVBoxLayout*>(body->layout()))
        bodyLayout->setContentsMargins(
            ThemeManager::space(UiSpace::Comfortable), ThemeManager::space(UiSpace::Standard),
            ThemeManager::space(UiSpace::Comfortable), ThemeManager::space(UiSpace::Comfortable));
    if (contents) {
        if (auto* bodyLayout = qobject_cast<QVBoxLayout*>(body->layout()))
            bodyLayout->addLayout(contents);
    }
    parent->addWidget(container);
    repolishStyle(toggle);
    repolishStyle(body);
    QObject::connect(toggle, &QToolButton::toggled, body, [toggle, body](bool expanded) {
        toggle->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
        body->setVisible(expanded);
    });
    return body;
}

QToolButton* helpButton(QWidget* owner, const QString& title, const QString& html) {
    auto* button = new QToolButton;
    button->setText("?");
    // Keep the literal 24 from the original call sites so this extraction preserves their size.
    // Switching to ThemeManager::scaled(24) changes the button at 125%/150%; review that visual
    // adjustment separately rather than hiding it inside a behavior-preserving helper.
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

QWidget* uncertaintyInputs(const QList<QPair<QString, QWidget*>>& inputs) {
    auto* root = new QWidget;
    Ui::UncertaintyInputs form;
    form.setupUi(root);
    form.uncertaintyFieldsLayout->setSpacing(ThemeManager::space(UiSpace::Compact));
    form.uncertaintyFieldsLayout->setContentsMargins(
        ThemeManager::space(UiSpace::Comfortable), ThemeManager::space(UiSpace::Standard),
        ThemeManager::space(UiSpace::Comfortable), ThemeManager::space(UiSpace::Standard));
    auto* toggle = form.uncertaintyToggle;
    auto* editor = form.uncertaintyInputs;
    toggle->setProperty("foldoutControl", true);
    toggle->setAccessibleName(toggle->text());
    toggle->setCursor(Qt::PointingHandCursor);
    toggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    editor->setProperty("foldoutBody", true);
    repolishStyle(toggle);
    form.uncertaintyHint->setObjectName("hint");
    for (const auto& [label, field] : inputs) {
        field->setToolTip("Standard uncertainty (1σ). Enter 0 to treat this quantity as exact.");
        form.uncertaintyFieldsLayout->addWidget(labeled(label, field));
    }
    toggle->setToolTip("Expand to enter independent 1σ measurement uncertainties. Leave at 0 to treat inputs as exact.");
    QObject::connect(toggle, &QToolButton::toggled, editor, [toggle, editor](bool expanded) {
        toggle->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
        editor->setVisible(expanded);
    });
    repolishStyle(editor);
    return root;
}

QWidget* labeled(const QString& label, QWidget* field) {
    return labeled(new QLabel(label), field);
}

QWidget* labeled(QLabel* cap, QWidget* field) {
    if (!cap || !field) return nullptr;
    const QString label = cap->text();
    auto* unitField = qobject_cast<UnitField*>(field);

    // Preserve an explicit state/accessibility key supplied by a page (for example, the mode-aware
    // lens-type selector); ordinary controls inherit the visible caption as their stable key.
    QString stateKey = field->property("persistentStateKey").toString().trimmed();
    if (stateKey.isEmpty()) {
        stateKey = label;
        field->setProperty("persistentStateKey", stateKey);
    }
    QString accessibleKey = field->property("accessibleNameSourceKey").toString().trimmed();
    if (accessibleKey.isEmpty()) {
        accessibleKey = label;
        field->setProperty("accessibleNameSourceKey", accessibleKey);
    }
    field->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto* w = new QWidget;
    Ui::LabeledControl form;
    form.setupUi(w);
    form.labeledControlLayout->setSpacing(ThemeManager::space(UiSpace::LabelGap));
    w->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    cap->setObjectName("fieldLabel");
    cap->setMinimumWidth(0);
    cap->setMinimumHeight(0);
    cap->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    cap->setAlignment(Qt::AlignLeading | Qt::AlignVCenter);
    cap->setWordWrap(true);
    if (unitField) {
        // Caption and unit together, so the name is complete before the first apply() runs; setError()
        // rebuilds it afterwards with the same composition. A field with no unit keeps the bare caption.
        // Read from the edit, which is where the constructor put it - a QFrame-ancestor lookup would
        // find nothing, because the property is set on the QLineEdit that actually receives focus.
        const QString unit = unitField->edit()->property("accessibleUnitText").toString();
        const QString spoken = unit.isEmpty() ? accessibleKey : accessibleKey + QStringLiteral(" · ") + unit;
        unitField->setAccessibleName(accessibleKey);
        unitField->edit()->setAccessibleName(spoken);
        // The caption key travels with the edit, not only with the frame around it: the language walk
        // visits the edit, and without a key there it would have to treat the composed name as a key
        // of its own ("σ(λ) · nm"), which no source writes.
        unitField->edit()->setProperty("accessibleNameSourceKey", accessibleKey);
        unitField->edit()->setProperty("accessibleUnitText", unit);
        unitField->setLabel(label);
        cap->setBuddy(unitField->edit());
    } else {
        if (field->accessibleName().trimmed().isEmpty()) field->setAccessibleName(accessibleKey);
        cap->setBuddy(field);
    }
    form.labeledControlLayout->addWidget(cap);
    form.labeledControlLayout->addWidget(field);
    if (unitField) {                                                   // inline error text under the field
        auto* err = new QLabel;
        err->setObjectName("fieldError");
        err->setWordWrap(true);
        err->setMinimumWidth(0);
        err->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        // A label that merely appears is invisible to a screen reader: nothing announces a new
        // StaticText. The message is also part of the field's accessible name (see
        // UnitField::setError), and this event is the second half - it makes the platform announce
        // the change at the moment it happens rather than only when the field is next focused.
        err->setFocusPolicy(Qt::NoFocus);
        err->hide();
        form.labeledControlLayout->addWidget(err);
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

// ---------------------------------------------------------------------------- AspectRatioBox
AspectRatioBox::AspectRatioBox(QWidget* content, double widthOverHeight, QWidget* parent)
    : QWidget(parent), m_content(content), m_ratio(std::max(0.1, widthOverHeight)) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAttribute(Qt::WA_OpaquePaintEvent);
    if (m_content) m_content->setParent(this);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { update(); });
}

QSize AspectRatioBox::sizeHint() const {
    const int w = 640;
    return {w, std::max(1, qRound(w / m_ratio))};
}

QSize AspectRatioBox::minimumSizeHint() const {
    const int minW = std::max(220, m_content ? m_content->minimumWidth() : 220);
    const int minH = m_content ? std::max(96, m_content->minimumHeight())
                               : std::max(1, qRound(minW / m_ratio));
    return {minW, minH};
}

void AspectRatioBox::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    layoutContent();
}

void AspectRatioBox::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), ThemeManager::instance().theme().canvas);
}

void AspectRatioBox::layoutContent() {
    if (!m_content) return;
    const int availW = std::max(1, width());
    const int availH = std::max(1, height());
    int cw = availW;
    int ch = std::max(1, qRound(cw / m_ratio));
    if (ch > availH) {
        ch = availH;
        cw = std::max(1, qRound(ch * m_ratio));
    }
    m_content->setGeometry((availW - cw) / 2, (availH - ch) / 2, cw, ch);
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
    if (m_title->parentWidget()) {
        if (auto* header = qobject_cast<QHBoxLayout*>(m_title->parentWidget()->layout())) {
            const int horizontal = ThemeManager::space(UiSpace::PanelInset);
            header->setContentsMargins(
                horizontal, ThemeManager::space(UiSpace::Compact),
                horizontal, ThemeManager::space(UiSpace::Compact));
            header->setSpacing(ThemeManager::space(UiSpace::Standard));
        }
    }
    m_body->setContentsMargins(
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::PanelInset),
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::PanelInset));
    m_body->setSpacing(ThemeManager::space(UiSpace::CardGap));
}
QVBoxLayout* Panel::body() const {
    if (!m_body) {
        qWarning("Panel::body(): m_body was null, reinitializing lazily");
    auto* holder = new QWidget(const_cast<Panel*>(this));
    m_body = new QVBoxLayout(holder);
    m_body->setContentsMargins(
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::PanelInset),
        ThemeManager::space(UiSpace::PanelInset), ThemeManager::space(UiSpace::PanelInset));
    m_body->setSpacing(ThemeManager::space(UiSpace::CardGap));
        if (auto* root = layout())
            root->addWidget(holder);
    }
    return m_body;
}

void Panel::addHeaderWidget(QWidget* widget) {
    if (!widget || !m_title || !m_title->parentWidget()) return;
    auto* header = qobject_cast<QHBoxLayout*>(m_title->parentWidget()->layout());
    if (!header) return;
    // Keep a name the caller set (tests address header buttons by it, e.g. Graphing's
    // graphRemoveSeries); only unnamed widgets take the styled panelHeaderAction name.
    if (widget->objectName().isEmpty())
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
    m_shell->setFixedHeight(ThemeManager::scaled(34));
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this,
            [this] { m_shell->setFixedHeight(ThemeManager::scaled(34)); });
    // The caption slot stays empty (and collapsed) until labeled() puts this field's caption
    // beside the box; fields used without a caption keep the full-width box.
    if (auto* caption = findChild<QLabel*>(QStringLiteral("fieldLabel"))) caption->hide();
    m_edit = form.numberEdit;
    m_edit->setMinimumWidth(100);
    m_unit = form.unitLabel;
    m_unit->setObjectName("unit");
    LanguageManager::setVerbatim(m_unit);   // a unit is a symbol (nm, lines/cm, integer), never a sentence
    m_unit->setVisible(!unit.isEmpty());
    m_arrows = form.spinnerControls;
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

    const auto connectArrow = [this](QToolButton* button, const char* icon, int direction) {
        button->setCursor(Qt::PointingHandCursor);
        button->setProperty("iconName", icon);
        connect(button, &QToolButton::clicked, this, [this, direction] { step(direction); });
    };
    connectArrow(form.spinUp, "chevron-up", +1);
    connectArrow(form.spinDown, "chevron-down", -1);

    m_liveTimer = new QTimer(this);                  // live update while typing, after a short pause
    m_liveTimer->setSingleShot(true);
    m_liveTimer->setInterval(350);
    connect(m_liveTimer, &QTimer::timeout, this, &UnitField::edited);
    connect(m_edit, &QLineEdit::textEdited, m_liveTimer, qOverload<>(&QTimer::start));
    // Typing moves the handle too: the slider and box are two views of one value and stay in sync
    // in both directions; syncSliderFromValue leaves the handle alone for half-typed text.
    connect(m_edit, &QLineEdit::textEdited, this, [this] { syncSliderFromValue(); });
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
    // Some fields change their displayed suffix with the selected format (for example, .xls / .csv).
    // Keep the spoken name in sync too; the suffix is part of the input's meaning, not decorative text.
    m_unitText = u;
    m_edit->setProperty("accessibleUnitText", u);
    const QString source = m_edit->property("accessibleNameSourceKey").toString();
    if (!source.isEmpty()) {
        const QString caption = LanguageManager::instance().text(source);
        m_edit->setAccessibleName(u.isEmpty() ? caption : caption + QStringLiteral(" · ") + u);
    }
}
QString UnitField::unit() const { return m_unit->text(); }

void UnitField::setSpinner(bool on, double stepSize) {
    m_spinnerOn = on;
    m_step = stepSize;
    m_arrows->setVisible(on);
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
    // Exactly one step unit: the spinner's own step when the arrows are shown, otherwise the
    // slider bar's tick, so a key press moves the bar by one tick and never by a page jump.
    const double amount = m_spinnerOn ? m_step : m_sliderStep;
    m_liveTimer->stop();
    setValue((ok ? v : 0.0) + direction * amount, m_decimals);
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
    // A field with a defined step (spinner arrows or a slider bar) treats every arrow key as one
    // step of that unit, so the box, the bar and the spinner arrows always move together by the
    // same amount. A field without any step keeps the plain text-editing arrow behaviour.
    const bool stepped = m_spinnerOn || m_sliderReady;
    if (watched == m_edit) {
        if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut) {
            const bool focused = event->type() == QEvent::FocusIn;
            setProperty("focused", focused);
            m_shell->setProperty("focused", focused);
            repolish();
        } else if (stepped && event->type() == QEvent::KeyPress) {
            const int key = static_cast<QKeyEvent*>(event)->key();
            // In RTL the slider bar itself grows toward the left, so the horizontal arrows
            // follow it: Left steps up and Right steps down, exactly as on the bar.
            const bool rtl = layoutDirection() == Qt::RightToLeft;
            if (key == Qt::Key_Up || key == (rtl ? Qt::Key_Left : Qt::Key_Right)) { step(+1); return true; }
            if (key == Qt::Key_Down || key == (rtl ? Qt::Key_Right : Qt::Key_Left)) { step(-1); return true; }
        }
    }
    if (stepped && event->type() == QEvent::Wheel && (watched == m_edit || watched == this) && m_edit->hasFocus()) {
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
    setProperty("segmentedControl", true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    Ui::ModeTabs form;
    form.setupUi(this);
    auto* l = form.tabsLayout;
    const auto applyTabMetrics = [this, l] {
        const int inset = ThemeManager::scaled(4);
        l->setContentsMargins(inset, inset, inset, inset);
        l->setSpacing(ThemeManager::space(UiSpace::Micro));
        setFixedHeight(ThemeManager::scaled(40));
        const int btnH = std::max(24, ThemeManager::scaled(40) - 2 * inset);
        for (QAbstractButton* btn : m_group->buttons())
            btn->setFixedHeight(btnH);
    };
    int id = 0;
    for (const QString& label : labels) {
        auto* b = new QPushButton(QString(label).replace("&", "&&"), this);
        b->setObjectName("modeTab");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumWidth(0);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setToolTip(label);
        b->setAccessibleName(label);
        m_group->addButton(b, id++);
        l->addWidget(b, 1);
    }
    applyTabMetrics();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, applyTabMetrics);
    m_group->setExclusive(true);
    if (m_group->button(0)) m_group->button(0)->setChecked(true);
    repolishStyle(this);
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

// ---------------------------------------------------------------------------- ToggleBar
ToggleBar::ToggleBar(const QString& text, QWidget* parent)
    : QCheckBox(text, parent) {
    // ToggleBar is the shared compact toggle: experiment pages must not carry a bare checkbox
    // outside the diagram-options component, and every current use sits on one.
    setProperty("compactOption", true);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { update(); });
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, [this] {
        updateGeometry();                                                // the label may grow/shrink in the new language
        update();
    });
}

QRect ToggleBar::trackRect() const {
    const int trackW = ThemeManager::scaled(52), trackH = ThemeManager::scaled(28);
    const int y = (height() - trackH) / 2;
    return layoutDirection() == Qt::RightToLeft
               ? QRect(width() - trackW, y, trackW, trackH)
               : QRect(0, y, trackW, trackH);
}

QSize ToggleBar::sizeHint() const {
    const int trackW = ThemeManager::scaled(52), trackH = ThemeManager::scaled(28);
    const QFontMetrics fm(font());
    const int textW = text().isEmpty() ? 0 : ThemeManager::scaled(10) + fm.horizontalAdvance(text());
    return {trackW + textW, std::max(trackH, fm.height()) + ThemeManager::scaled(4)};
}

QSize ToggleBar::minimumSizeHint() const {
    const QSize hint = sizeHint();
    return {ThemeManager::scaled(52), hint.height()};
}

void ToggleBar::enterEvent(QEnterEvent* event) {
    m_hovered = true;
    update();
    QCheckBox::enterEvent(event);
}
void ToggleBar::leaveEvent(QEvent* event) {
    m_hovered = false;
    update();
    QCheckBox::leaveEvent(event);
}

void ToggleBar::paintEvent(QPaintEvent*) {
    const Theme& t = ThemeManager::instance().theme();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (!isEnabled()) p.setOpacity(0.55);

    const QRect track = trackRect();
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    const bool on = isChecked();
    const bool pressed = isDown();
    const int radius = track.height() / 2;

    // Keep rest, hover and pressed states distinct in every semantic palette. Focus gets a
    // high-contrast outline instead of relying on colour alone.
    const QColor activeTrack = pressed ? t.accentPrimaryPressedMark
                                       : m_hovered ? t.accentPrimaryHoverMark : t.accentPrimaryMark;
    const QColor activeInk = pressed ? t.primaryOnAccentPressed
                                     : m_hovered ? t.primaryOnAccentHover : t.primaryOnAccent;
    const QColor inactiveTrack = (m_hovered || pressed) ? t.surfaceHover : t.input;
    const QColor inactiveOutline = pressed ? t.accentPrimaryPressedMark
                                           : m_hovered ? t.accentPrimaryHoverMark : t.border;
    const QColor focusInk = on ? activeInk : t.primaryText;
    p.setPen(QPen(hasFocus() ? focusInk : inactiveOutline, hasFocus() ? 2 : 1));
    p.setBrush(on ? activeTrack : inactiveTrack);
    p.drawRoundedRect(track, radius, radius);

    // Sliding knob travels toward the reading direction when on; its ink contrasts with the
    // palette's active/resting track and shares the pressed/hover state.
    const int knobD = track.height() - ThemeManager::scaled(4);
    const int inset = ThemeManager::scaled(2);
    const int travel = track.width() - track.height();
    int knobX = rtl ? track.right() - inset - knobD : track.left() + inset;
    if (on) knobX += rtl ? -travel : travel;
    p.setPen(QPen(on ? activeTrack : inactiveOutline, 1));
    p.setBrush(on ? activeInk : t.surface);
    p.drawEllipse(QRectF(knobX, track.center().y() - knobD / 2.0, knobD, knobD));

    if (!text().isEmpty()) {
        const int gap = ThemeManager::scaled(10);
        const QRect textRect = rtl ? QRect(0, 0, track.left() - gap, height())
                                   : QRect(track.right() + gap, 0, width() - track.right() - gap, height());
        p.setPen(QPen(isEnabled() ? t.text : t.dim));
        p.setFont(font());
        const QString shown = fontMetrics().elidedText(text(), Qt::ElideRight, std::max(0, textRect.width()));
        p.drawText(textRect, (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter, shown);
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
    m_layout = form.registerDetailsLayout;
    m_title = form.registerTitle;
    m_title->setObjectName("regTitle");
    m_mode = form.registerMode;
    m_mode->setObjectName("regTitle");
    m_mode->setProperty("regMode", true);
    m_caption = form.regCaption;
    m_value = form.lcdBig;
    m_detailsToggle = form.resultDetailsToggle;
    m_detailsBody = form.resultDetails;
    m_detailsToggle->setObjectName("resultDetailsToggle");
    m_detailsToggle->setText("Calculation details and notes");
    m_detailsToggle->setToolTip("Expand to view the supporting calculations and notes.");
    m_detailsToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_detailsToggle->setArrowType(Qt::RightArrow);
    m_detailsToggle->setCheckable(true);
    m_detailsToggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(m_detailsToggle, &QToolButton::toggled, this, [this](bool expanded) {
        m_detailsExpanded = expanded;
        m_detailsToggle->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
        m_detailsBody->setVisible(expanded);
    });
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
    if (event->type() == QEvent::LayoutDirectionChange || event->type() == QEvent::FontChange ||
        event->type() == QEvent::ApplicationFontChange || event->type() == QEvent::StyleChange)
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
    m_title->setText(language.text(displayResultTitle(reg.title)));
    m_title->setWordWrap(true);
    m_title->setMinimumWidth(0);
    m_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
    m_mode->setText(reg.isError ? "● ERR" : QString(" ") + QString::fromStdString(reg.mode));
    m_mode->setWordWrap(true);
    m_mode->setMinimumWidth(0);
    m_mode->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);

    // Lead with the answer: the calculation trail stays available, but no longer competes
    // visually with the result when the Results panel first opens.
    const bool hasCaption = !reg.resultLabel.empty();
    m_caption->setVisible(hasCaption);
    m_caption->setText(hasCaption ? language.text(QString::fromStdString(reg.resultLabel)) : QString());
    if (hasCaption) prepareText(m_caption);
    const bool hasValue = !reg.resultValue.empty();
    m_value->setVisible(hasValue);
    m_value->setText(hasValue ? QString::fromStdString(reg.resultValue) : QString());
    if (hasValue) prepareText(m_value);

    for (const std::string& line : reg.lines) {
        auto* label = new QLabel(language.text(QString::fromStdString(line)));
        label->setObjectName("regLine");
        prepareText(label);
        m_layout->addWidget(label);
    }
    for (const std::string& line : reg.extraLines) {
        auto* label = new QLabel(language.text(QString::fromStdString(line)));
        label->setObjectName("regExtra");
        prepareText(label);
        m_layout->addWidget(label);
    }
    constexpr auto defaultFooter = "MEM: 01        PREC: 4 DP";
    if (!reg.footer.empty() && reg.footer != defaultFooter) {
        auto* footer = new QLabel(language.text(QString::fromStdString(reg.footer)));
        footer->setObjectName("regFoot");
        prepareText(footer);
        m_layout->addWidget(footer);
    }

    const bool hasDetails = !reg.lines.empty() || !reg.extraLines.empty() ||
                            (!reg.footer.empty() && reg.footer != defaultFooter);
    if (!hasDetails) m_detailsExpanded = false;
    // Comparison-only cards carry no headline value; show their lines immediately
    // instead of leaving an empty card behind a collapsed toggle.
    else if (!hasValue) m_detailsExpanded = true;
    m_detailsToggle->setVisible(hasDetails && hasValue);
    m_detailsToggle->setChecked(m_detailsExpanded);
    m_detailsToggle->setArrowType(m_detailsExpanded ? Qt::DownArrow : Qt::RightArrow);
    m_detailsBody->setVisible(hasDetails && m_detailsExpanded);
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

    const auto refreshKeyGeometry = [this] {
        // Keep the 52-key grid compact enough for laptop-height windows while giving every key a
        // comfortable target. Cap the height at 45 px, matching the stylesheet's scaled minimum.
        const int keyHeight = qMin(ThemeManager::scaled(36), 45);
        for (QPushButton* key : findChildren<QPushButton*>()) key->setFixedHeight(keyHeight);
        if (auto* grid = findChild<QGridLayout*>(QStringLiteral("keypadGrid")))
            grid->setSpacing(ThemeManager::space(UiSpace::Standard));
    };
    refreshKeyGeometry();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshKeyGeometry);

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
bool containsArabicScript(const QString& text) {
    for (const QChar ch : text) {
        const ushort code = ch.unicode();
        if ((code >= 0x0600 && code <= 0x06FF) || (code >= 0x0750 && code <= 0x077F) ||
            (code >= 0x08A0 && code <= 0x08FF) || (code >= 0xFB50 && code <= 0xFDFF) ||
            (code >= 0xFE70 && code <= 0xFEFF)) {
            return true;
        }
    }
    return false;
}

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
        if (run.trimmed().isEmpty() || containsArabicScript(run))
            out += run;
        else
            out += LanguageManager::inverseNotation(language.text(run));
        if (tag < 0) break;
        const qsizetype end = html.indexOf(QLatin1Char('>'), tag);
        if (end < 0) { out += html.mid(tag); break; }
        out += html.mid(tag, end - tag + 1);
        pos = end + 1;
    }
    return out;
}

/// One block of help prose: a heading (listNumber -2), a paragraph (0), a bullet
/// item (-1) or a numbered list item (>0). Inline markup is kept in `html`.
struct HelpBlock {
    QString html;
    int listNumber = 0;
};

/// Split help HTML into blocks at its block-level tags. The help texts use a small,
/// known subset (<h3>, <p>, <ol>/<ul>/<li>, <div> wrappers, <br>), so a tag scanner
/// is enough and keeps inline tags (<b>, <sub>, ...) attached to their block.
QVector<HelpBlock> splitHelpBlocks(const QString& html) {
    QVector<HelpBlock> blocks;
    QString buffer;
    int kind = 0;   // 0 paragraph, 1 heading, 2 list item
    bool ordered = false;
    int listCounter = 0;
    const auto flush = [&]() {
        if (buffer.trimmed().isEmpty()) {
            buffer.clear();
            return;
        }
        HelpBlock block;
        block.html = buffer;
        block.listNumber = kind == 2 ? (ordered ? ++listCounter : -1) : (kind == 1 ? -2 : 0);
        blocks.push_back(block);
        buffer.clear();
    };
    qsizetype pos = 0;
    while (pos < html.size()) {
        const qsizetype tag = html.indexOf('<', pos);
        if (tag < 0) {
            buffer += html.mid(pos);
            break;
        }
        buffer += html.mid(pos, tag - pos);
        const qsizetype end = html.indexOf('>', tag);
        if (end < 0) {
            buffer += html.mid(tag);
            break;
        }
        const QString rawTag = html.mid(tag + 1, end - tag - 1);
        const bool closing = rawTag.startsWith('/');
        const QString name = rawTag.mid(closing ? 1 : 0)
                                 .split(QRegularExpression(QStringLiteral("[\\s/>]")))
                                 .first()
                                 .toLower();
        if (name == "div") {
            // Direction wrappers only; the block alignment follows the interface language.
        } else if (name == "br") {
            flush();
            kind = 0;
        } else if (name == "ol" || name == "ul") {
            flush();
            kind = 0;
            ordered = (name == "ol" && !closing);
            if (ordered) listCounter = 0;
        } else if (name == "h3" || name == "h4" || name == "p" || name == "li") {
            flush();
            kind = closing ? 0 : (name == "li" ? 2 : (name == "p" ? 0 : 1));
        } else {
            buffer += html.mid(tag, end - tag + 1);
        }
        pos = end + 1;
    }
    flush();
    return blocks;
}

/// One slice of a help block: prose (rich text) or an equation in readable Unicode.
struct HelpSegment {
    bool equation = false;
    QString text;
};

/// Split a block at its $...$ equation spans.
QVector<HelpSegment> splitHelpEquations(const QString& html) {
    QVector<HelpSegment> segments;
    qsizetype pos = 0;
    while (pos < html.size()) {
        const qsizetype open = html.indexOf('$', pos);
        if (open < 0) {
            segments.push_back({false, html.mid(pos)});
            break;
        }
        const qsizetype close = html.indexOf('$', open + 1);
        if (close < 0) {
            segments.push_back({false, html.mid(pos)});
            break;
        }
        if (open > pos) segments.push_back({false, html.mid(pos, open - pos)});
        segments.push_back({true, html.mid(open + 1, close - open - 1)});
        pos = close + 1;
    }
    return segments;
}

/// The plain Unicode reading of an equation span: markup becomes math notation
/// (<sub> and <sup> turn into _ and ^) and entities are unescaped. This string is
/// both the converter input and the accessible text equivalent of the formula.
QString plainEquationText(QString text) {
    text.replace(QStringLiteral("<sub>"), QStringLiteral("_"));
    text.replace(QStringLiteral("</sub>"), QString());
    text.replace(QStringLiteral("<sup>"), QStringLiteral("^"));
    text.replace(QStringLiteral("</sup>"), QString());
    text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    text.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    return text.trimmed();
}

/// Translate help HTML without losing its equations. Equations are authored as
/// $...$ Unicode spans, but the catalog keys are the unmarked paragraphs, so the
/// markers are stripped for translation and re-applied afterwards to every span
/// the translation retained verbatim (also trying the sin⁻¹ notation variant the
/// translation walk applies). Spans a translation rendered differently simply
/// stay inline text.
QString translateHelpHtml(const QString& html) {
    QStringList equations;
    QString bare;
    qsizetype pos = 0;
    while (pos < html.size()) {
        const qsizetype open = html.indexOf('$', pos);
        if (open < 0) {
            bare += html.mid(pos);
            break;
        }
        const qsizetype close = html.indexOf('$', open + 1);
        if (close < 0) {
            bare += html.mid(pos);
            break;
        }
        bare += html.mid(pos, open - pos);
        const QString equation = html.mid(open + 1, close - open - 1);
        equations += equation;
        bare += equation;
        pos = close + 1;
    }
    if (equations.isEmpty()) return translatedHtml(html);

    QString translated = translatedHtml(bare);
    // Longest first, so a short span never splits a longer one containing it.
    QStringList distinct;
    for (const QString& equation : equations)
        if (!distinct.contains(equation)) distinct += equation;
    std::sort(distinct.begin(), distinct.end(),
              [](const QString& a, const QString& b) { return a.size() > b.size(); });
    QHash<QString, QString> marked;
    for (qsizetype i = 0; i < distinct.size(); ++i) {
        const QString& equation = distinct.at(i);
        const QString sentinel = QStringLiteral("\u0001%1\u0002").arg(i);
        QString found;
        if (translated.contains(equation)) {
            found = equation;
        } else {
            const QString variant = LanguageManager::inverseNotation(equation);
            if (variant != equation && translated.contains(variant)) found = variant;
        }
        if (!found.isEmpty()) {
            translated.replace(found, sentinel);
            marked.insert(sentinel, QStringLiteral("$") + found + QStringLiteral("$"));
        }
    }
    for (auto it = marked.constBegin(); it != marked.constEnd(); ++it)
        translated.replace(it.key(), it.value());
    return translated;
}

} // namespace


void populateLightSourceCombo(QComboBox* combo) {
    if (!combo) return;
    combo->clear();
    combo->setObjectName(QStringLiteral("lightSourceSelector"));
    combo->addItem(QStringLiteral("White light"), 0.0);
    combo->addItem(QStringLiteral("Red · 650 nm"), 650.0);
    combo->addItem(QStringLiteral("Orange · 600 nm"), 600.0);
    combo->addItem(QStringLiteral("Green · 532 nm"), 532.0);
    combo->addItem(QStringLiteral("Blue · 450 nm"), 450.0);
    combo->addItem(QStringLiteral("Violet · 405 nm"), 405.0);
    combo->addItem(QStringLiteral("Custom λ"), -1.0);
    combo->setToolTip(QStringLiteral("Choose White light, a monochromatic laser/lamp preset, or Custom λ."));
}

void selectLightSourceForWavelength(QComboBox* combo, double wavelengthNm, bool whiteLight) {
    if (!combo || combo->count() == 0) return;
    const QSignalBlocker block(combo);
    if (whiteLight) {
        combo->setCurrentIndex(0);
        return;
    }
    for (int i = 1; i + 1 < combo->count(); ++i) {
        if (std::fabs(combo->itemData(i).toDouble() - wavelengthNm) < 0.05) {
            combo->setCurrentIndex(i);
            return;
        }
    }
    combo->setCurrentIndex(combo->count() - 1);
}

void showHelpDialog(QWidget* parent, const QString& title, const QString& html) {
    auto& language = LanguageManager::instance();
    auto* dlg = new QDialog(parent);
    Ui::HelpDialog form;
    form.setupUi(dlg);
    dlg->setWindowTitle(language.text(title));
    form.helpCloseButton->setObjectName("primary");
    form.helpCloseButton->setText(language.text("Got it"));
    form.helpCloseButton->setDefault(true);
    QObject::connect(form.helpCloseButton, &QPushButton::clicked, dlg, &QDialog::accept);

    // Prose stays rich text; each $...$ equation becomes a typeset LatexWidget row
    // whose accessible name (and tooltip) is the Unicode reading of the formula, so
    // the picture always ships with its text equivalent. Equations the converter
    // rejects fall back to that same Unicode text.
    const bool arabic = language.isArabic();
    QVBoxLayout* layout = form.helpContentLayout;
    const auto addTextLabel = [layout, arabic](const QString& text, bool heading) {
        auto* label = new QLabel;
        label->setTextFormat(Qt::RichText);
        label->setText(heading ? QStringLiteral("<h3>") + text + QStringLiteral("</h3>") : text);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setAlignment(arabic ? (Qt::AlignRight | Qt::AlignTop) : (Qt::AlignLeft | Qt::AlignTop));
        if (arabic) label->setLayoutDirection(Qt::RightToLeft);
        layout->addWidget(label);
    };

    for (const HelpBlock& block : splitHelpBlocks(translateHelpHtml(html))) {
        QString prefix;
        if (block.listNumber > 0) prefix = QStringLiteral("%1. ").arg(block.listNumber);
        else if (block.listNumber == -1) prefix = QStringLiteral("\u2022 ");
        const bool heading = block.listNumber == -2;
        bool prefixPending = !prefix.isEmpty();
        const auto addPrefix = [&]() {
            if (!prefixPending) return;
            prefixPending = false;
            addTextLabel(prefix.trimmed(), heading);
        };
        for (const HelpSegment& segment : splitHelpEquations(block.html)) {
            if (!segment.equation) {
                QString text = segment.text;
                if (prefixPending) {
                    text = prefix + text;
                    prefixPending = false;
                }
                if (text.trimmed().isEmpty()) continue;
                addTextLabel(text, heading);
                continue;
            }
            addPrefix();
            const QString unicode = plainEquationText(segment.text);
            const QString latex = LatexRenderer::fromPlainMath(unicode);
            QString error;
            if (!unicode.isEmpty() && LatexRenderer::validate(latex, &error)) {
                auto* equation = new LatexWidget;
                equation->setObjectName(QStringLiteral("helpEquation"));
                equation->setLatex(latex);
                equation->setPointSize(16);
                equation->setAccessibleName(unicode);
                equation->setToolTip(unicode);
                layout->addWidget(equation);
            } else {
                auto* label = new QLabel(unicode);
                label->setTextFormat(Qt::PlainText);
                label->setWordWrap(true);
                label->setTextInteractionFlags(Qt::TextSelectableByMouse);
                label->setAlignment(Qt::AlignCenter);
                layout->addWidget(label);
            }
        }
        addPrefix();
    }
    layout->addStretch(1);
    dlg->exec();
    dlg->deleteLater();
}

} // namespace phy104
