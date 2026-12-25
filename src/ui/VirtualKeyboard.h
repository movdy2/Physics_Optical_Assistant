#pragma once
#include "Models.h"

#include <QPointer>
#include <QWidget>
#include <vector>

class QHBoxLayout;
class QLineEdit;
class QPushButton;

namespace phy104 {

/// Compact text keyboard built from the content database (named groups of keys).
/// Buttons never take focus, so the QLineEdit the user was typing in keeps the
/// cursor; the widget remembers the last focused line edit (via QApplication
/// focus tracking) and inserts symbol text there, emitting symbolInserted.
/// Editing keys (backspace / clear) sit at the end of the last group row.
///
/// Organization: the Designer form owns the empty groups layout; this class
/// builds one labelled row per group plus the shared editing keys.
class VirtualKeyboard : public QWidget {
    Q_OBJECT
public:
    explicit VirtualKeyboard(const std::vector<KeyboardGroup>& groups, QWidget* parent = nullptr);

signals:
    void symbolInserted(const QString& text);

private slots:
    void onFocusChanged(QWidget* old, QWidget* now);

private:
    QPushButton* makeKeyButton(const QString& text);
    void appendEditingKeys(QHBoxLayout* row);
    void insertText(const QString& text);
    void backspace();
    QLineEdit* effectiveTarget() const;

    QPointer<QLineEdit> m_target;
};

} // namespace phy104
