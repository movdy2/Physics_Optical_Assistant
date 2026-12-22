#include "MathSolverPage.h"

#include "AppContext.h"
#include "Components.h"
#include "LanguageManager.h"
#include "ThemeManager.h"
#include "ui_MathSolverPage.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QColor>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPalette>
#include <QPushButton>
#include <QShowEvent>
#include <QSize>
#include <QSizePolicy>
#include <QSplitter>

namespace phy104 {

MathSolverPage::MathSolverPage(AppContext* context, QWidget* parent)
    : BasePage("Calculator", "", context, parent), m_calc(5) {
    setObjectName("calcPage");

    auto* calculatorFormHost = new QWidget;
    Ui::MathSolverPage ui;
    ui.setupUi(calculatorFormHost);
    content()->addWidget(calculatorFormHost, 1);
    ui.calculatorPanel->setObjectName("panel");
    ui.calculatorHeader->setObjectName("panelHeader");
    ui.calculatorBody->setObjectName("panelBody");
    ui.calculatorTitle->setObjectName("panelTitle");
    ui.historyPanel->setObjectName("panel");
    ui.historyHeader->setObjectName("panelHeader");
    ui.historyBody->setObjectName("panelBody");
    ui.historyTitle->setObjectName("panelTitle");

    m_angleButton = ui.angleModeButton;
    m_angleButton->setObjectName("calcMode");
    m_input = ui.expressionInput;
    m_input->setObjectName("lcdInput");
    m_input->ensurePolished(); // resolve the QLineEdit stylesheet first, then set its distinct placeholder role
    // The stylesheet's QLineEdit text rule otherwise gives the placeholder a half-alpha copy of
    // the text ink. Keep Qt's PlaceholderText palette role explicit so the calculator uses the
    // theme's contrast-resolved placeholder ink (and follows appearance changes).
    const auto refreshInputPalette = [this] {
        QPalette palette = m_input->palette();
        palette.setColor(QPalette::PlaceholderText, ThemeManager::instance().theme().placeholderText);
        m_input->setPalette(palette);
    };
    refreshInputPalette();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshInputPalette);
    m_result = ui.resultValue;
    m_result->setObjectName("lcdResult");
    m_input->setFont(qApp->font());
    m_result->setFont(qApp->font());
    m_status = ui.calculationStatus;
    m_status->setObjectName("statusError");
    m_keypad = new CalculatorKeypad;
    m_keypad->setObjectName("calculatorKeypad");
    m_keypad->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    ui.keypadLayout->addWidget(m_keypad);
    ui.calculatorSplitter->setChildrenCollapsible(false);
    ui.calculatorSplitter->setHandleWidth(ThemeManager::scaled(8));
    ui.calculatorSplitter->setStretchFactor(0, 0);
    ui.calculatorSplitter->setStretchFactor(1, 1);
    ui.calculatorSplitter->setSizes({ThemeManager::scaled(180), ThemeManager::scaled(300)});
    ui.calculatorSplitter->setAccessibleName("Adjustable calculator keypad divider");
    ui.calculatorSplitter->setToolTip("Drag the divider to move the keypad up or down.");

    m_historyEmpty = ui.historyEmpty;
    m_historyEmpty->setObjectName("calcHistoryEmpty");
    m_historyList = ui.historyList;
    m_historyList->setObjectName("calcHistory");
    // A history row starts with the expression the student typed, so the rows are built here
    // (refreshHistory) and never touched by the generic language walk.
    LanguageManager::setUserContent(m_historyList);
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, &MathSolverPage::refreshHistory);
    m_historyList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_historyClear = ui.historyClear;
    m_historyClear->setObjectName("calcHistoryClear");
    ui.historyHint->setObjectName("calcHint");

    // QLineEdit paints its placeholder from this widget's own palette, and the application
    // palette's PlaceholderText role does not reach this input once the page is polished;
    // set the theme's contrast-checked role explicitly (and again on every show/theme change).
    refreshInputPlaceholderPalette();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged,
            this, &MathSolverPage::refreshInputPlaceholderPalette);

    connect(m_input, &QLineEdit::returnPressed, this, &MathSolverPage::calculate);
    connect(m_keypad, &CalculatorKeypad::equals, this, &MathSolverPage::calculate);
    connect(m_keypad, &CalculatorKeypad::clearAll, this, &MathSolverPage::clearAll);
    connect(m_keypad, &CalculatorKeypad::backspace, this, [this] { m_input->backspace(); m_input->setFocus(); });
    connect(m_keypad, &CalculatorKeypad::insertText, this, [this](const QString& text) {
        const QString selected = m_input->selectedText();
        const bool unit = text == "nm" || text == "um" || text == "mm" || text == "cm";
        if (!selected.isEmpty() && (text == "^2" || text == "^3")) {
            m_input->insert(QString("(%1)%2").arg(selected, text));
        } else if (!selected.isEmpty() && text == "1/(") {
            m_input->insert(QString("1/(%1)").arg(selected));
        } else if (text == "1/(") {
            const QString expression = m_input->text();
            if (!expression.trimmed().isEmpty() && m_input->cursorPosition() == expression.size())
                m_input->setText(QString("1/(%1)").arg(expression));
            else
                m_input->insert(text);
        } else if (unit && !selected.isEmpty()) {
            m_input->insert(selected + QString("*") + text);
        } else if (unit) {
            const QString expression = m_input->text();
            int cursor = m_input->cursorPosition();
            while (cursor > 0 && expression.at(cursor - 1).isSpace()) --cursor;
            const bool followsOperand = cursor > 0 &&
                (expression.at(cursor - 1).isLetterOrNumber() || expression.at(cursor - 1) == ')' ||
                 expression.at(cursor - 1) == '.');
            m_input->insert(followsOperand ? QString("*") + text : text);
        } else {
            m_input->insert(text);
        }
        m_input->setFocus();
    });
    connect(m_angleButton, &QPushButton::toggled, this, &MathSolverPage::toggleAngleMode);
    connect(m_historyList, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        m_input->setText(item->data(Qt::UserRole).toString());
        m_input->setFocus();
        m_input->selectAll();
        m_status->hide();
    });
    connect(m_historyClear, &QPushButton::clicked, this, [this] {
        m_calc.clearHistoryEntries();
        refreshHistory();
        m_input->setFocus();
    });
    refreshHistory();
}

void MathSolverPage::showEvent(QShowEvent* event) {
    BasePage::showEvent(event);
    refreshInputPlaceholderPalette(); // QSS polishing can reapply the application palette on each page show
}

void MathSolverPage::refreshInputPlaceholderPalette() {
    if (!m_input) return;
    QPalette palette = m_input->palette();
    const Theme& theme = ThemeManager::instance().theme();
    palette.setColor(QPalette::PlaceholderText, theme.placeholderText);
    m_input->setPalette(palette);
}

void MathSolverPage::calculate() {
    const QString text = m_input->text().trimmed();
    if (text.isEmpty()) return;
    const CalcEntry entry = m_calc.evaluate(text.toStdString());

    if (entry.ok) {
        m_result->setText(QString::fromStdString(entry.result));
        m_status->hide();
        m_input->selectAll();                                      // next typing replaces the previous expression
    } else {
        m_result->setText("ERROR");
        // The parser's sentence is a catalog key ("Unknown variable '%1'"), so it goes through the
        // translator before it reaches the screen; the name the student typed stays verbatim.
        m_status->setText(QString(" ") + LanguageManager::instance().text(QString::fromStdString(entry.error)));
        m_status->show();
    }
    refreshHistory();
}

void MathSolverPage::clearAll() {
    m_calc.clearHistory();
    refreshHistory();
    m_input->clear();
    m_result->setText("0");
    m_status->hide();
    m_input->setFocus();
}

void MathSolverPage::refreshHistory() {
    if (!m_historyList) return;
    m_historyList->clear();
    const auto& entries = m_calc.history();
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        const QString expression = QString::fromStdString(it->expression);
        const QString result = it->ok ? LanguageManager::instance().text("= %1").arg(QString::fromStdString(it->result))
                                      : LanguageManager::instance().text("Error: %1").arg(QString::fromStdString(it->error));
        auto* item = new QListWidgetItem(expression + QString("\n") + result, m_historyList);
        item->setData(Qt::UserRole, expression);
        item->setToolTip(expression + QString("\n") + result);
        item->setSizeHint(QSize(0, 48));
    }
    const bool empty = m_historyList->count() == 0;
    m_historyEmpty->setVisible(empty);
    m_historyList->setVisible(!empty);
    m_historyClear->setEnabled(!empty);
}

QString MathSolverPage::resultText() const { return m_result->text(); }

void MathSolverPage::toggleAngleMode(bool degrees) {
    m_calc.setAngleUnit(degrees ? AngleUnit::Degrees : AngleUnit::Radians);
    m_angleButton->setText(degrees ? "DEG" : "RAD");
}

} // namespace phy104
