# Themes
PHY104 ships sixteen standard palettes in `data/content.sqlite3` (`themes` and `theme_colors`) and two code-defined, hidden Nour El Ain variants in `src/ui/NourElAin.cpp`. The hidden variants become selectable after a complete alias (`nour`, `NourElAin`, `nourelAin`, `Nour`, or `نور العين`) is entered in Equation Lab; that reveals them under Settings → Appearance but does not apply one automatically. The unlock is saved in preferences. Both code-defined variants use the same 41 semantic keys, shared loader and contrast derivations as the database palettes. The stylesheet `assets/styles/phy104.qss` uses `@token@` placeholders that `ThemeManager` fills in. Every theme owns its complete palette; no theme's colors are generated from Gruvbox or another theme. Markdown syntax uses semantic colors from the active palette and refreshes whenever the selected theme changes.

## What the loader guarantees

`Theme::forId` reads the palette's 41 semantic colours verbatim (from SQLite for standard themes, or from `NourElAin.cpp` for the hidden family), then derives a second set for roles where the source colour would not be readable. A derivation never edits its source value: if it already clears its floor on every surface the role is painted on, it is handed back unchanged. Otherwise the loader steps it 5% at a time toward white, then toward black, and stops at the first step that clears the floor on *all* of those surfaces (`readableOn` in `ThemeManager.cpp`).

| Derived colour | Replaces | Floor | Surfaces |
| --- | --- | --- | --- |
| `text` (Solarized only) | stored `text` | 4.5:1 | page, card, sidebar, input, canvas and raised/hover surfaces |
| `amberText` | `accentAmber` | 4.5:1 | card, page, input |
| `amberTextHover` | `accentAmberHover` | 4.5:1 | card, page, input |
| `limeText` | `lime` | 4.5:1 | card, page, input |
| `yellowText` | `yellow` | 4.5:1 | card, page |
| `aquaText` | `aqua` | 4.5:1 | card, page, input |
| `mutedText` | `muted` | 4.5:1 | page, card, sidebar, raised surfaces, input |
| `primaryText` | `accentPrimary` | 4.5:1 | page, card, input, controls and translucent accent tints |
| `primaryOnAccent` | `bg` | 4.5:1 | primary fill |
| `primaryOnAccentHover` | `bg` | 4.5:1 | primary hover fill |
| `primaryOnAccentPressed` | `bg` | 4.5:1 | primary pressed fill |
| `placeholderText` | `placeholder` | 4.5:1 | input, card, page |
| `okDotText / badDotText` | `okDot / badDot` | 4.5:1 | card, page |
| `errorText` | `error` | 4.5:1 | error tint over card, card, page, input |
| `canvasText` | `muted` | 4.5:1 | chart canvas |
| `canvasTick` | `dim` | 4.5:1 | chart canvas |
| `pageDim` | `dim` | 3.0:1 | page, sidebar |
| `canvasAmber / canvasSage / canvasLime / canvasBlue` | `amber / sage / lime / blue` | 3.0:1 | chart canvas |
| `canvasGrid` | `grid` | 1.25:1 | chart canvas |
| `diagramRed / Green / Yellow / Orange / Blue / Aqua` | `red / green / yellow / orange / blue / aqua` | 3.0:1 | diagram card |

The checked-checkbox tick is also palette-aware: dark palettes use the charcoal SVG and light palettes use its white counterpart, with the 3:1 non-text floor pinned across the database and hidden palettes. Hover, pressed and tint fills are *states*, not roles: they are stored as designed and are not derived. Some palettes use the same colour for a control's resting and hover state (Gruvbox dark's amber, both Catppuccin accents); that is a palette choice, not a contrast failure, and `tests/test_ui.cpp` measures the labels that sit on them instead.

## Measured contrast

The table records the sixteen database-backed palettes. The two hidden Nour El Ain variants run through the same contrast matrix in `tests/test_ui.cpp`; their role values are checked there rather than duplicated in this summary. Solarized body text has since been adjusted; the Qt UI contrast check passed on base commit `824654b` for the ≥4.5:1 floor on every listed surface. The exact ratio is not printed by the test, so the table records the verified lower bound rather than an estimated value. The test checks the loaded colours and fails if a palette grows a colour key that no role measures. A visual review of the adjusted ink is still open.

| Palette | Body on card | Secondary on card | Values on card | Error on tint | Focus ring on card | Grid on canvas |
| --- | --- | --- | --- | --- | --- | --- |
| gruvbox-dark | 8.45 | 6.76 | 6.84 | 4.64 | 6.84 | 1.41 |
| gruvbox-light | 14.68 | 8.05 | 5.72 | 6.14 | 7.66 | 1.32 |
| catppuccin-latte | 7.59 | 5.94 | 5.31 | 4.78 | 5.81 | 1.27 |
| catppuccin-frappe | 6.19 | 5.19 | 5.85 | 4.51 | 4.70 | 1.46 |
| catppuccin-macchiato | 7.55 | 6.22 | 7.76 | 4.54 | 5.46 | 1.44 |
| catppuccin-mocha | 8.69 | 7.10 | 9.89 | 4.65 | 6.24 | 1.40 |
| nord-dark | 8.73 | 7.45 | 6.44 | 4.52 | 4.83 | 1.45 |
| nord-light | 11.86 | 9.55 | 5.51 | 5.40 | 6.23 | 1.38 |
| dracula-dark | 11.06 | 9.07 | 6.92 | 4.65 | 5.15 | 1.34 |
| dracula-light | 14.24 | 9.15 | 5.18 | 4.81 | 8.14 | 1.28 |
| tokyo-night-dark | 9.02 | 6.90 | 7.28 | 4.79 | 6.14 | 1.43 |
| tokyo-night-light | 10.17 | 7.43 | 6.33 | 5.64 | 8.32 | 1.29 |
| solarized-dark | ≥4.5 (Qt test on `824654b`) | 4.86 | 4.61 | 4.54 | 4.59 | 1.43 |
| solarized-light | ≥4.5 (Qt test on `824654b`) | 5.40 | 4.90 | 4.91 | 4.34 | 1.41 |
| neon-cyber-dark | 13.36 | 8.27 | 9.54 | 4.62 | 10.64 | 1.54 |
| neon-cyber-magenta | 16.40 | 10.45 | 12.61 | 5.08 | 7.60 | 1.42 |

Solarized’s stored body-text colours are below 4.5:1 on a card. The loader now adjusts the displayed body ink against the listed surfaces without changing the stored palette; the UI test enforces 4.5:1 and no longer grants a Solarized exception.

## Shared PHY104 interface template

`assets/styles/phy104.qss` is the single source for widget surfaces, typography, focus, selection and control states. `ThemeManager` resolves its semantic palette tokens before the stylesheet reaches Qt. The shared `BasePage` shell applies the same page inset and header/content rhythm to every screen (including pages that intentionally omit the title row); `Panel`, the experiment controls, and `foldout()` supply the reusable card and form structure. Custom modal dialogs, message boxes, tool buttons, responsive tabs, text editors and tables use the same palette roles rather than platform defaults or per-page stylesheets. Native operating-system file pickers remain native.

Shared C++ layout gaps and insets use `UiSpace` through `ThemeManager::space()`, so the 2/4/5/6/8/9/10/12/14/16/18 px rhythm scales with the user's UI scale setting. Keep new layout spacing in that vocabulary, and give reusable controls a shared object name or semantic property so their state styling can live in the stylesheet. Component-specific QSS padding and control geometry remain CSS-pixel declarations in this single stylesheet; `ThemeManager` scales them before applying it. Inline colour is reserved for data-driven content such as the simulated thin-film colour sample; its border and surrounding control shell still come from the active theme.

Experiment pages use one reading order: a scrollable Controls card, the diagram and optional chart, then one full-height Results card. The action footer stays fixed below the control scroll area, so Calculate, Send to Notes and Reset remain available when the inputs are long. Results share the same `RegisterView`, title and semantic card style; experiment-specific notices and captions stay inside that surface. Compact windows switch the same three regions into Controls / Diagram / Results tabs, and RTL mirrors the regions without changing their roles. The sidebar uses one active-state indicator in expanded and icon-rail modes; the status bar is a low-height, theme-aware strip with a distinct primary message capsule.

## Adding or changing a palette

1. For a standard palette, add its row to `themes` and its keys to `theme_colors`. For a code-gated variant, define all 41 keys in `src/ui/NourElAin.cpp` and register the source in `src/CMakeLists.txt`.
2. `ThemeManager::validateThemeData` checks all standard and code-defined palettes for complete metadata, 41 known keys and valid colours; the UI contrast matrix measures the colours handed to widgets.
3. Keep the grid literal in `assets/styles/phy104.qss` — no hex values, only theme tokens.
4. Run `ctest` (or the `ui` job in CI). A key without a measured role, or a pair under its floor, fails there, not in a screenshot.

## Variant naming

Standard ids are `<family>-<variant>`, where `<family>` is a published palette family (gruvbox, catppuccin, nord, dracula, tokyo-night, solarized, neon-cyber) and `<variant>` is `dark` or `light` — except Catppuccin, which uses its own published flavour names (`latte`, `frappe`, `macchiato`, `mocha`). A new standard family should ship both light and dark variants; the two Neon Cyber palettes are the deliberate exception. Nour El Ain is a separate, code-defined easter egg with ids `nour-el-ain-light` and `nour-el-ain-dark-ocean`; typing a complete alias in Equation Lab persists its unlock and adds both variants to Appearance.
