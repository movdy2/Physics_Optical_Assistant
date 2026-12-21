#pragma once
#include <QColor>
#include <QList>
#include <QSyntaxHighlighter>
#include <QTextLayout>

namespace phy104 {

/// Markdown syntax roles drawn from the active theme's semantic text colours. Palette values are
/// selected from Theme rather than switching between a hard-coded dark and light colour set.
struct MarkdownPalette {
    QColor h1, h2, h3, h4;      // title, chapter, section / formula name, exam warning
    QColor math;                // inline formulas
    QColor bullet;              // list items
    QColor quote, dim, text;
    bool dark = true;

    static MarkdownPalette forCurrentTheme();
};

/// Theme-aware Markdown syntax highlighter:
///   # H1 primary text 18 pt          ## H2 amber text 14 pt
///   ### H3 success text 12 pt        #### H4 error text 11 pt
///   formulas  $x$  $$x$$  \(x\)  `x`  and (parenthesised maths)  -> aqua, JetBrains Mono
///   formulas use aqua text; bullets use body text; quotes and rules use secondary text
/// It also marks **bold**, *italic*, > quotes, --- rules and ``` code fences.
class MarkdownHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit MarkdownHighlighter(QTextDocument* document);

    void setPalette(const MarkdownPalette& palette);
    const MarkdownPalette& palette() const { return m_palette; }

    /// The highlighting of one text block, as a pure function (used by the tests).
    /// previousState / *newState: 0 = normal text, 1 = inside a ``` fence.
    static QList<QTextLayout::FormatRange> analyze(const QString& block, int previousState, int* newState,
                                                   const MarkdownPalette& palette);

    /// Heading level 1..4 of a line ("#### " and deeper count as 4), or 0.
    static int headingLevel(const QString& line);
    static bool isBulletLine(const QString& line);

protected:
    void highlightBlock(const QString& text) override;

private:
    MarkdownPalette m_palette;
};

} // namespace phy104
