#pragma once
// Reusable widgets of the Figma component sheet. Styling is in ThemeManager's style sheet.
#include "ExperimentReports.h"

#include <QCheckBox>
#include <QFrame>
#include <QList>
#include <QPair>
#include <QSizePolicy>
#include <QString>

class QButtonGroup;
class QComboBox;
class QEvent;
class QSlider;
class QTimer;
class QHBoxLayout;
class QLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;
class QVBoxLayout;

namespace phy104 {

/// Letterboxes a child widget at a fixed width:height ratio (e.g. 16:9 diagram, 3:1 chart) inside
/// the active theme's canvas surface without stretching or distorting optical geometry.
class AspectRatioBox : public QWidget {
    Q_OBJECT
public:
    explicit AspectRatioBox(QWidget* content, double widthOverHeight, QWidget* parent = nullptr);
    QWidget* contentWidget() const { return m_content; }
    double aspectRatio() const { return m_ratio; }
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void resizeEvent(QResizeEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    void layoutContent();
    QWidget* m_content = nullptr;
    double m_ratio = 16.0 / 9.0;
};

/// Card with a header (title left, small mono meta text right) and a body layout.
class Panel : public QFrame {
    Q_OBJECT
public:
    explicit Panel(const QString& title, const QString& meta = QString(), QWidget* parent = nullptr);
    QVBoxLayout* body() const;
    void addHeaderWidget(QWidget* widget);
    void setMeta(const QString& meta, const QString& tooltip = QString());
    void setTitle(const QString& title);
private:
    QLabel* m_title;
    QLabel* m_meta;
    mutable QVBoxLayout* m_body;  // mutable for lazy init in const body()
};

/// Numeric input with an optional unit on the right, amber focus ring and red error state.
///  * accepts numbers AND expressions: 0.5*mm, 1/3, sqrt(2), π, 30 (degrees when the unit is °)
///  * `edited()` is emitted while typing (after a short pause), on Enter and when focus leaves
///  * optional clickable ▲▼ arrows (also Up/Down keys and the mouse wheel)
///  * `setError(true, "Enter d > 0 mm.")` draws a red ring and shows the message under the field
class UnitField : public QFrame {
    Q_OBJECT
public:
    explicit UnitField(const QString& unit = QString(), QWidget* parent = nullptr);

    double value(bool* ok = nullptr) const;
    void setValue(double value, int decimals = 4);     // trailing zeros are kept: "10.00"
    QString text() const;
    void setText(const QString& text);
    void setUnit(const QString& unit);
    QString unit() const;
    void setSpinner(bool enabled, double step = 1.0);   // ▲▼ arrows
    void setPasteButtonVisible(bool visible);
    /// Give the field a slider under the box, sharing its value.
    ///
    /// The slider moves in whole steps of `step` across [minimum, maximum], in the field's own
    /// unit. Typing in the box moves the handle, dragging the handle fills the box, and both emit
    /// edited(), so a page only has to connect that one signal. Either call order works: a value
    /// set before the range is adopted, and setValue() afterwards keeps the handle in step.
    void setSlider(double minimum, double maximum, double step, int decimals);
    bool hasSlider() const { return m_sliderReady; }
    QSlider* slider() const { return m_slider; }
    void setShowPlus(bool on) { m_plus = on; }
    bool showsPlus() const { return m_plus; }          // "+30.00" for signed quantities
    void setError(bool on, const QString& message = QString());
    bool hasError() const { return m_error; }
    /// The caption the form built this field with. `setError` speaks through it, so a screen reader
    /// hears the reason a field is refused instead of only the field's name.
    void setLabel(const QString& label);
    QString label() const { return m_label; }
    int decimals() const { return m_decimals; }
    QLineEdit* edit() const { return m_edit; }

signals:
    void edited();                                      // live edit, Enter, focus out, or a spinner step
    void errorTextChanged(const QString& message);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;     // gives the slider its accessible name last

private:
    void repolish();
    void step(int direction);
    void syncSliderFromValue();
    void applySliderValue(int ticks);
    void nameSlider();

    QLineEdit* m_edit;
    QFrame* m_shell;
    QLabel* m_unit;
    QWidget* m_arrows;
    QPushButton* m_pasteBtn;
    QTimer* m_liveTimer;
    QSlider* m_slider = nullptr;
    bool m_sliderReady = false;      // set by setSlider(): true once a range is in force
    double m_sliderStep = 0.01;
    QTimer* m_sliderEmitTimer = nullptr;     // coalesces the edits a drag produces
    bool m_sliderEmitPending = false;        // a value arrived inside the open window
    bool m_spinnerOn = false;
    bool m_plus = false;
    bool m_error = false;
    /// The caption the form gave this field, so an error can be read out with it. An accessible name
    /// is the only thing a screen reader announces for the box, and setError() used to change the
    /// border and the text under the field only - so an invalid field and a valid one sounded alike.
    QString m_label;
    /// The unit symbol this field measures in ("nm", "lines/cm"), kept untranslated. It is spoken as
    /// part of the accessible name: the caption alone does not say whether the box wants nanometres or
    /// micrometres, and every uncertainty field carries a caption like "σ(λ)".
    QString m_unitText;
    double m_step = 1.0;
    int m_decimals = 4;
};

/// Compact 52-key scientific keypad for the Calculator page, styled with the active Gruvbox theme.
class CalculatorKeypad : public QWidget {
    Q_OBJECT
public:
    explicit CalculatorKeypad(QWidget* parent = nullptr);
signals:
    void insertText(const QString& text);     // digits, operators, "sin(" ...
    void backspace();                         // DEL
    void clearAll();                          // AC
    void equals();                            // =
};

/// Two or more mutually exclusive buttons ("Thin lens | Mirror").
class ModeTabs : public QWidget {
    Q_OBJECT
public:
    explicit ModeTabs(const QStringList& labels, QWidget* parent = nullptr);
    int current() const;
    void setCurrent(int index, bool notify = false);
signals:
    void currentChanged(int index);
private:
    QButtonGroup* m_group;
};

/// Bar-style on/off toggle: a capsule track with a sliding knob instead of a small checkbox
/// square. It *is* a QCheckBox — checked state, toggled(), keyboard toggling, the screen-reader
/// role and ExperimentBase's persistentStateKey handling all stay the native checkbox behaviour,
/// so replacing a checkbox with a ToggleBar changes only the drawing, never the wiring.
class ToggleBar : public QCheckBox {
    Q_OBJECT
public:
    explicit ToggleBar(const QString& text, QWidget* parent = nullptr);
protected:
    void paintEvent(QPaintEvent* event) override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
private:
    QRect trackRect() const;                 // the capsule, on the leading edge (right in RTL)
    bool m_hovered = false;
};

/// Calculation register with a prominent answer and collapsible calculation details and notes.
class RegisterView : public QFrame {
    Q_OBJECT
public:
    explicit RegisterView(QWidget* parent = nullptr);
    void setRegister(const LcdRegister& reg);
protected:
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
private:
    void updateTextAlignment();
    void updateWrappedLabelHeights();
    QVBoxLayout* m_layout;
    QLabel* m_title = nullptr;
    QLabel* m_mode = nullptr;
    QLabel* m_caption = nullptr;
    QLabel* m_value = nullptr;
    QToolButton* m_detailsToggle = nullptr;
    QWidget* m_detailsBody = nullptr;
    bool m_detailsExpanded = false;
};

/// Native-theme result card. Result math is kept LTR while surrounding UI may be RTL.
class ResultCard : public QFrame {
    Q_OBJECT
public:
    explicit ResultCard(QWidget* parent = nullptr);
    void setRegister(const LcdRegister& result);
private:
    QLabel* m_title;
    QLabel* m_caption;
    QLabel* m_value;
    QLabel* m_details;
    QToolButton* m_detailsToggle = nullptr;
};

/// Short explanatory card (amber title) or error card (red).
class NoticeCard : public QFrame {
    Q_OBJECT
public:
    explicit NoticeCard(QWidget* parent = nullptr);
    void setNotice(const Notice& notice);
    void setNotice(const QString& title, const QString& body, bool error);
private:
    QLabel* m_title;
    QLabel* m_body;
};

/// Shared layout for an experiment controls panel.
void configureExperimentControls(Panel* panel);

/// Scrollable control fields with a separate, non-scrolling action footer inside the shared panel.
struct ExperimentControlLayouts {
    QVBoxLayout* fields = nullptr;
    QVBoxLayout* actions = nullptr;
    QVBoxLayout* panel = nullptr;   // the controls panel layout itself (scroll, then pinned footer)
};
ExperimentControlLayouts createExperimentControls(Panel* panel, const QString& scrollObjectName = QString());

/// Caption above a field: vertical widget (small muted label + field).
QWidget* labeled(const QString& label, QWidget* field);
/// Same shared caption layout for a label whose text changes with the selected mode.
QWidget* labeled(QLabel* label, QWidget* field);

/// Consistent sidebar group for controls that change what a diagram displays.
QWidget* diagramOptions(const QString& objectName, const QList<QWidget*>& options, QWidget* parent = nullptr);

/// A collapsible section of the controls column: a full-width chevron button that reveals `contents`.
/// Returns the body widget (hidden until the user expands it). Used for Presets, Advanced settings and
/// Measurement uncertainties so all three read as the same control.
QWidget* foldout(QVBoxLayout* parent, const QString& title, QLayout* contents, const QString& objectName);

/// The "?" button every experiment puts in its diagram header, wired to `showHelpDialog`.
/// `title` is the dialog title ("How to use — …") and `html` its body. Eleven pages built this by hand
/// with byte-identical geometry, cursor and tooltip, so it lives here instead.
QToolButton* helpButton(QWidget* owner, const QString& title, const QString& html);

/// The "Measurement uncertainties · 1σ" foldout: one UnitField per input, all defaulting to 0 ("exact").
/// Every experiment that propagates uncertainty builds it through here, so the control looks and
/// behaves identically from page to page.
QWidget* uncertaintyInputs(const QList<QPair<QString, QWidget*>>& inputs);

/// One button in a page's "Presets" foldout. All eleven pages built it by hand with the same
/// object name, cursor and size policy, differing only in the caption, the tooltip, the height
/// and what the click sets — so this builds the button and the caller connects the rest.
/// `tooltip` is usually the caption; the pages that need a longer explanation pass one.
///
/// `minHeight`, `verticalPolicy` and `minWidth` stay arguments because the pages genuinely
/// differ: the four ExperimentPage screens use a 30/32 px height, Qt::Preferred and a zero
/// minimum width, while the six model screens and ThickLens use Qt::Fixed and no minimum
/// width. Those differences are load-bearing, not incidental — collapsing them would resize
/// buttons in two of the three families — so each call site states its own values and this
/// helper only does what they all had in common.
/// `minWidth` is -1 for "leave the default", 0 where the page pins the minimum width to 0.
/// `handCursor` is false for the one preset that never had a pointing hand (the Michelson
/// wavelength example); passing false there keeps this a pure de-duplication rather than a
/// cursor change nobody asked for.
QPushButton* presetButton(const QString& label, const QString& tooltip, int minHeight,
                          QSizePolicy::Policy verticalPolicy, int minWidth = -1,
                          bool handCursor = true);

/// Populate a "Light source" selector with White light, standard spectral presets, and Custom λ.
void populateLightSourceCombo(QComboBox* combo);

/// Select White light (if `whiteLight`), a matching spectral preset, or "Custom λ" without emitting signals.
void selectLightSourceForWavelength(QComboBox* combo, double wavelengthNm, bool whiteLight = false);

/// Removes and deletes every child item of a layout.
void clearLayout(QLayout* layout);

/// Show a modal "How to use" help dialog with rich-text content.
void showHelpDialog(QWidget* parent, const QString& title, const QString& html);

} // namespace phy104
