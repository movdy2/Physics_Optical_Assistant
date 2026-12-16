# Interface audit

A pass over the whole interface — navigation, forms, keyboard focus, validation, result reading,
notes and export — looking for the things that make a working program feel broken. Every finding
below was reproduced before it was written down, and every fix is pinned by a test that fails
without it. The suites are named so the claim can be checked rather than believed.

The audit is deliberately about *defects*, not taste. Where the answer is a design decision rather
than a bug, it is listed under "Deliberately left open" with the reason, instead of being changed
quietly.

## How each area was checked

| Area | How it was checked | Where the result lives |
| --- | --- | --- |
| Contrast | every colour the interface paints, computed from `data/content.sqlite3` through the loader's own derivation, for all sixteen palettes | `tests/test_ui.cpp`, `docs/THEMES.md` |
| Screen-reader names | `QAccessible::queryAccessibleInterface` — the same interface assistive technology uses, not a check that `setAccessibleName` was called | `tests/test_interaction.cpp` |
| Keyboard reachability | for every control on every page: does the focus policy let Tab reach it, and is a page ever keyboard-dead | `tests/test_interaction.cpp` |
| Destructive actions | every control that deletes or overwrites, followed through the click | `tests/test_interaction.cpp` |
| Long writes | every path that blocks the GUI thread: export, diagram render, diagnostic report, user-data backup | `tests/test_interaction.cpp` |
| Result reading, notes, export preview | read end to end at 1280×720 in both directions, with and without a mouse | `tests/test_interaction.cpp` |

The last full run of `build` on this branch — Linux Qt 6 + ctest, Linux ASan + UBSan, Windows MSVC +
ctest, and the core suite without Qt — is green for all four jobs. The Linux job also compares all
59 screenshots, including the spherical-interface page in light and dark.

## What was wrong, and what changed

### 1. Most controls were anonymous

The interface is built in C++ rather than in `.ui` files, and nothing filled in
`QAccessible::Name`. Qt synthesises a name from a *button's* text, and from nothing else: a combo
box, a field and a slider reached a screen reader with no idea what they were, and an icon-only
button reached it as "button".

**Fixed.** `src/ui/Accessibility.cpp` walks each page when it becomes visible and names any control
that has none, using the words already on screen: the button's own text, the greyed hint of an empty
field, the caption attached with `QLabel::setBuddy`, the caption in the layout beside it, then the
tooltip. It never overwrites a name a page chose itself, and the sweep is idempotent, so a control
added later is covered without anyone remembering to name it.

Two rules came out of getting this wrong twice in CI, and both are about the Arabic walk treating a
name as a catalog key:

- the name is the *source* string, not the translated one. `LanguageManager` records what it
  translated from in `i18nSource_<field>`, and a name copied from the Arabic on screen is a key no
  source writes;
- the name is copied verbatim. Tidying it — collapsing the double space in `INSERT / ENTER  ↵`, or
  unescaping the `&&` a `.ui` file writes for a literal ampersand — produces a string that is not in
  the catalog either.

Neither rule is cosmetic: each violation is reported as an untranslated label, and the report is how
these were found. A control whose page gives it no words at all is left unnamed rather than named
after its object name — an identifier is not a name a screen reader should read, and looking it up
would report it too. The audit counts those controls per page instead of failing them, so the fix for
one belongs in the page that built it.

### 2. Focus policy: the opt-outs are deliberate, and now they are counted

This one was investigated and found **not** to be a defect, which is worth writing down because the
first attempt at it was a mistake.

Every interactive Qt widget already defaults to a Tab-reachable policy — `StrongFocus` for a button,
a field or a slider, `WheelFocus` for a combo box. A control that reports `NoFocus` was therefore set
that way on purpose, and this application does that in eight places, all for the same reason: the
virtual keyboard, the scientific keypad, the calculator keypad and the notes toolbar must not steal
the caret from the field they type into. The first version of `Accessibility::nameControls` tried to
"repair" those by forcing `StrongFocus`, which would have broken typing into a field and then
clicking a key — the bug it was supposed to fix, in reverse.

**What is guarded instead:** every page that has controls at all has at least one the keyboard can
reach, and the number of controls that opt out is printed by the test so that a growing number of
them is visible rather than silently accepted.

**Pinned by** `everyInteractiveControlIsNamedAndReachable`, which walks every page of the real
window and reports the class, object name and page of anything a screen reader would announce with
no name.

### 3. Deleting a saved run was one click and irreversible

`Delete selected` and `Clear all` destroyed runs on the dashboard immediately, with no undo and no
question — the worst combination in the application. A misclick cost the student their measurements.

**Fixed.** Both ask first, in a bar inside the activity panel rather than a modal dialog: a modal
covers the row being deleted and has to be dismissed before the student can look at what they are
about to lose, and it steals focus from the panel. The bar names the action, says it cannot be
undone, focuses the answer rather than nothing, and cancels itself if the selection or the log
changes under it. `Delete selected` keeps its caption in the bar, so the second click is the same
decision the first one was.

**Pinned by** `dashboardComparesAndDeletesSavedRuns`: the first click deletes nothing, cancelling
keeps the run, confirming deletes it, and `Clear all` asks too and says how much is at stake.

### 4. Long writes showed no sign of work

Exporting a workbook, rendering a 2400 px diagram, collecting the diagnostic report and backing up
the user database all run on the GUI thread. Until this pass, the window looked idle while they
ran: no cursor, no message, no disabled control — so the natural reaction was a second click, which
started the work again.

**Fixed.** `src/ui/Busy.cpp` is a scope that raises the wait cursor, disables the control that
started the work and asks Qt to repaint once, then restores all three as it unwinds — including on
the early returns that make up most of an export's error paths. An idle interface reports
`Busy::depth() == 0`.

**Pinned by** `longWritesAnnounceThemselvesWithAWaitState`, which drives the scope directly and
asserts the cursor, the disabled control and the restoration.

### 5. Contrast: fourteen pairs below their floor, five palettes affected

Measured before the change, on the shipped palettes: `yellow`/`accentAmber` on a card at 2.49:1
(Catppuccin Latte) and 2.98:1 (Solarized Light); `aqua` on a card at 2.93:1; `lime` on the canvas
at 2.62:1; the chart grid at 1.00:1 (Solarized Light — an invisible grid); `red` on a card at
2.46:1 (Nord Dark); `error` on its own tint at 2.27:1 (Nord Dark); `accentPrimary` as text at
3.41:1 (Solarized Light); Solarized Light's sidebar secondary text at 3.64:1; every placeholder in
every palette.

**Fixed without editing a single shipped colour.** The loader derives the colour a role needs when
the published one is too dim for it, and hands the stored colour back untouched when it already
passes — so the palettes remain exactly what their authors published. See `docs/THEMES.md` for the
full table, the floors and the derivation rule.

**Pinned by** the role matrix in `tests/test_ui.cpp`: 40 role/surface pairs measured on all sixteen
palettes, plus a coverage guard that fails when a palette grows a colour key no role measures.

### 6. The contrast test could not see most of the interface

The old check measured body text and a fixed `canvasPairs` list. Charts, diagrams, status glyphs,
links, placeholders, hover labels and disabled text were unmeasured, which is how finding 5 shipped.

**Fixed** by replacing the list with the role matrix above and by accounting for all 41 palette
keys: each one is measured as an ink, used as a surface, or declared a state-only colour with a
written reason.

### 7. Refraction's angle convention was printed on every screen

`BasePage::StatusInfo` defaulted its right-hand segment to `Angles measured from normal`. Every page
that did not replace that segment therefore inherited a refraction rule: the Formula Solver, Notes,
Lenses & Mirrors and the new spherical-interface page all displayed it, although the last has no angle
input or ray construction at all. The old interaction test pinned the solver's misleading text as if
it were correct.

**Fixed.** The shared right-hand segment is now optional and empty by default. `RefractionPage`
explicitly opts into the normal-angle convention through `ExperimentBase::setStatusRightHint`, and
`MainWindow::refreshStatus` hides an empty segment together with its separator. The spherical-interface
report instead supplies its own useful middle status: real or virtual image, or image at infinity,
always qualified by the paraxial approximation. Existing catalog entries provide both Arabic halves.

**Pinned by** `statusBarKeepsPageStatusAndThemeWithoutExtraControls`, which checks the hidden and
visible segments, both languages, the formatted release version, and all three spherical-image states;
the core report tests pin the English status strings.

## Deliberately left open

- **A screen reader has never been run against the application.** Orca on Linux and Narrator on
  Windows are the only way to know whether a name reads well rather than merely existing. The
  automatic check proves that a name exists and mentions the right words; it cannot prove the
  sentence is pleasant. This needs a human with a screen reader.
- **The Arabic catalogue needs a fluent reader.** The three strings this change adds were written by
  the same pass that wrote the code, in formal MSA. They follow the existing glossary
  (`docs/ARABIC_GLOSSARY.md`) but have not been reviewed by a native speaker.
- **No spacing scale.** Paddings in `assets/styles/phy104.qss` are literal pixel values chosen one
  rule at a time. They are consistent enough at the default scale and at 125% and 150% (the UI-scale
  tests cover clipping), but a genuine four-point or eight-point scale would be a redesign with a
  visual diff on every page, and is a taste decision rather than a defect.
- **Forced-colors / high-contrast mode** is untested. Qt maps its palette into the system colours,
  so the risk is that a derived colour loses the contrast the matrix proves; verifying it needs a
  Windows or GNOME high-contrast session.
- **Solarized body text:** the published pairs measured 4.11:1 and 4.13:1 on a card. The loader
  adjusts the displayed body ink toward the 4.5:1 target without changing the stored palette, and the
  Qt role-matrix test enforces that floor in CI. A human visual review remains open.
- **Hover and pressed fills are not derived.** Several palettes give a control the same colour at
  rest and under the pointer. That is a palette choice, not a contrast failure, and forcing a
  difference would be a redesign of somebody else's palette.
