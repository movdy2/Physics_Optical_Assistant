#include "ConstantsPage.h"
#include "LatexRenderer.h"
#include "ThemeManager.h"
#include "ui_ConstantsPage.h"

#include <QBrush>
#include <QColor>
#include <QHeaderView>
#include <QLineEdit>
#include <QRegularExpression>
#include <QStyle>
#include <QTableWidget>
#include <cmath>

namespace phy104 {
namespace {

QString unitToLatex(const QString& rawUnit) {
    const QString u = rawUnit.trimmed();
    if (u.isEmpty()) return {};
    const qsizetype slash = u.indexOf(QLatin1Char('/'));
    if (slash > 0 && slash + 1 < u.size())
        return QStringLiteral("\\mathrm{%1}\\cdot\\mathrm{%2}^{-1}").arg(u.left(slash), u.mid(slash + 1));
    const qsizetype midDot = u.indexOf(QChar(0x00B7));
    if (midDot > 0 && midDot + 1 < u.size())
        return QStringLiteral("\\mathrm{%1}\\cdot\\mathrm{%2}").arg(u.left(midDot), u.mid(midDot + 1));
    return QStringLiteral("\\mathrm{%1}").arg(u);
}

QString numericValueToLatex(double value) {
    if (!std::isfinite(value)) return QString::number(value);
    const double absVal = std::fabs(value);
    if (absVal > 0.0 && (absVal >= 1e5 || absVal < 1e-3)) {
        const QString sci = QString::number(value, 'e', 6);
        static const QRegularExpression expRe(QStringLiteral("^([+-]?\\d+(?:\\.\\d+)?)[eE]([+-]?0*(\\d+))$"));
        const auto m = expRe.match(sci);
        if (m.hasMatch()) {
            QString mantissa = m.captured(1);
            while (mantissa.contains(QLatin1Char('.')) && mantissa.endsWith(QLatin1Char('0'))) mantissa.chop(1);
            if (mantissa.endsWith(QLatin1Char('.'))) mantissa.chop(1);
            const QString sign = m.captured(2).startsWith(QLatin1Char('-')) ? QStringLiteral("-") : QString();
            return mantissa + QStringLiteral("\\times 10^{") + sign + m.captured(3) + QLatin1Char('}');
        }
    }
    return QString::number(value, 'g', 10);
}

void attachMathOverlay(QTableWidget* table, int row, int col, QTableWidgetItem* item,
                       const QString& latex, const QString& accessibleText) {
    if (!table || !item || latex.isEmpty() || !LatexRenderer::validate(latex)) return;
    item->setForeground(QBrush(QColor(0, 0, 0, 0), Qt::SolidPattern));
    auto* math = new LatexWidget(table);
    math->setObjectName(QStringLiteral("constantCellMath"));
    math->setPointSize(12);
    math->setAlignLeft(true);
    math->setAccessibleName(accessibleText);
    math->setToolTip(accessibleText);
    math->setProperty("themeSurfaceRole", QStringLiteral("surface"));
    math->setAttribute(Qt::WA_StyledBackground);
    math->setAttribute(Qt::WA_TransparentForMouseEvents);
    if (math->style()) {
        math->style()->unpolish(math);
        math->style()->polish(math);
    }
    math->setLatex(latex);
    table->setCellWidget(row, col, math);
}

} // namespace

ConstantsPage::ConstantsPage(const IConstantsRepository& repository, QWidget* parent)
    : QWidget(parent), m_constants(repository.loadAll()) {
    Ui::ConstantsPage form;
    form.setupUi(this);
    m_search = form.constantsSearch;
    m_table = form.constantsTable;
    m_description = form.constantDescription;
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setMinimumSectionSize(ThemeManager::scaled(36));
    m_table->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->setRowCount(static_cast<int>(m_constants.size()));

    for (int row = 0; row < static_cast<int>(m_constants.size()); ++row) {
        const auto& c = m_constants[std::size_t(row)];
        const QString symText = QString::fromStdString(c.symbol);
        const QString nameText = QString::fromStdString(c.name);
        const QString valText = QString::number(c.value, 'g', 12);
        const QString unitText = QString::fromStdString(c.unit);
        const QString plainCopy = unitText.isEmpty() ? valText : (valText + QLatin1Char(' ') + unitText);

        auto* symItem = new QTableWidgetItem(symText);
        auto* nameItem = new QTableWidgetItem(nameText);
        auto* valItem = new QTableWidgetItem(valText);
        auto* unitItem = new QTableWidgetItem(unitText);
        valItem->setToolTip(plainCopy);

        m_table->setItem(row, 0, symItem);
        m_table->setItem(row, 1, nameItem);
        m_table->setItem(row, 2, valItem);
        m_table->setItem(row, 3, unitItem);

        attachMathOverlay(m_table, row, 0, symItem, LatexRenderer::fromPlainMath(symText), symText);
        const QString valLatex = numericValueToLatex(c.value);
        const QString unitLatex = unitToLatex(unitText);
        attachMathOverlay(m_table, row, 2, valItem,
                          unitLatex.isEmpty() ? valLatex : (valLatex + QStringLiteral("\\,") + unitLatex),
                          plainCopy);
        if (!unitLatex.isEmpty())
            attachMathOverlay(m_table, row, 3, unitItem, unitLatex, unitText);
    }
    m_table->resizeColumnsToContents();
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);

    connect(m_search, &QLineEdit::textChanged, this, &ConstantsPage::applyFilter);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &ConstantsPage::onSelectionChanged);
}

int ConstantsPage::selectedIndex() const {
    const auto rows = m_table->selectionModel()->selectedRows();
    return rows.isEmpty() ? -1 : rows.first().row();
}

void ConstantsPage::applyFilter(const QString& text) {
    for (int row = 0; row < static_cast<int>(m_constants.size()); ++row) {
        const auto& c = m_constants[std::size_t(row)];
        const QString haystack = QString::fromStdString(c.symbol + std::string(" ") + c.name + std::string(" ") + c.description);
        m_table->setRowHidden(row, !haystack.contains(text, Qt::CaseInsensitive));
    }
}

void ConstantsPage::onSelectionChanged() {
    const int i = selectedIndex();
    if (i >= 0) m_description->setText(QString::fromStdString(m_constants[std::size_t(i)].description));
}

} // namespace phy104
