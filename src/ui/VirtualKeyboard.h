#pragma once
#include "Models.h"
#include <QPointer>
#include <QWidget>
#include <vector>

class QLineEdit;

namespace phy104 {

/// Keyboard built from the content database (groups of keys). Buttons never take focus, so the
/// QLineEdit the user was typing in keeps the cursor. The widget remembers the last
/// focused QLineEdit (QApplication::focusChanged) and inserts text there.
class VirtualKeyboard : public QWidget {
    Q_OBJECT
public:
    explicit VirtualKeyboard(const std::vector<KeyboardGroup>& groups, QWidget* parent = nullptr);

signals:
    void symbolInserted(const QString& text);

private slots:
    void onFocusChanged(QWidget* old, QWidget* now);

private:
    void insertText(const QString& text);
    void backspace();
    QLineEdit* effectiveTarget() const;

    QPointer<QLineEdit> m_target;
};

} // namespace phy104
