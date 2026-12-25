#include "VirtualKeyboard.h"
#include "ThemeManager.h"
#include "ui_VirtualKeyboard.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace phy104 {

VirtualKeyboard::VirtualKeyboard(const std::vector<KeyboardGroup>& groups, QWidget* parent)
    : QWidget(parent) {
    Ui::VirtualKeyboard form;
    form.setupUi(this);
    auto* root = form.keyboardGroupsLayout;

    QHBoxLayout* lastRow = nullptr;
    for (const auto& group : groups) {
        auto* row = new QHBoxLayout;
        row->setSpacing(ThemeManager::space(UiSpace::Tight));
        auto* label = new QLabel(QString::fromStdString(group.name));
        label->setMinimumWidth(70);
        row->addWidget(label);
        for (const auto& key : group.keys) {
            const QString text = QString::fromStdString(key);
            auto* button = makeKeyButton(text);
            connect(button, &QPushButton::clicked, this, [this, text] { insertText(text); });
            row->addWidget(button);
        }
        row->addStretch();
        root->addLayout(row);
        lastRow = row;
    }

    if (lastRow) appendEditingKeys(lastRow);    // editing keys at the end of the last row

    connect(qApp, &QApplication::focusChanged, this, &VirtualKeyboard::onFocusChanged);
}

QPushButton* VirtualKeyboard::makeKeyButton(const QString& text) {
    auto* button = new QPushButton(text);
    button->setFocusPolicy(Qt::NoFocus);               // do not steal focus from the input field
    button->setMinimumWidth(44);
    return button;
}

void VirtualKeyboard::appendEditingKeys(QHBoxLayout* row) {
    auto* back = makeKeyButton("⌫");
    connect(back, &QPushButton::clicked, this, &VirtualKeyboard::backspace);
    auto* clear = makeKeyButton("Clear");
    connect(clear, &QPushButton::clicked, this, [this] { if (QLineEdit* target = effectiveTarget()) target->clear(); });
    row->insertWidget(row->count() - 1, back);         // before the trailing stretch
    row->insertWidget(row->count() - 1, clear);
}

void VirtualKeyboard::onFocusChanged(QWidget*, QWidget* now) {
    if (auto* edit = qobject_cast<QLineEdit*>(now)) m_target = edit;
}

QLineEdit* VirtualKeyboard::effectiveTarget() const {
    if (m_target && m_target->isVisibleTo(window()) && m_target->isEnabled() && !m_target->isReadOnly()) return m_target;
    return nullptr;
}

void VirtualKeyboard::insertText(const QString& text) {
    QLineEdit* target = effectiveTarget();
    if (!target) return;
    target->setFocus();                                   // keep typing in the same field afterwards
    target->insert(text);
    emit symbolInserted(text);
}

void VirtualKeyboard::backspace() {
    if (QLineEdit* target = effectiveTarget()) { target->setFocus(); target->backspace(); }
}

} // namespace phy104
