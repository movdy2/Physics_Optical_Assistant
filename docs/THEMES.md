# Themes
`data/content.sqlite3` retains sixteen 41-key palette records. Appearance offers fourteen regular choices: Nord Dark and Nord Light have been removed from the menu, while their database rows remain loadable for users with an older saved Nord selection. Their exact color maps now back the hidden Nou Elan Dark Ocean and Light variants, which Equation Lab reveals without changing the active palette; the old `nour-el-ain-*` IDs remain stable. The menu therefore shows fourteen choices before unlock and sixteen after it. The stylesheet `assets/styles/phy104.qss` uses `@token@` placeholders that `ThemeManager` fills in. Each palette has a complete map; colors are not synthesized at runtime from Gruvbox or another theme. Markdown syntax uses semantic colors from the active palette and refreshes whenever the selected theme changes.

## What the loader guarantees

`Theme::forId` reads each palette's 41 semantic colours, then derives a second set for roles where the source colour would not be readable. A derivation never edits its source value: if it already clears its floor on every surface the role is painted on, it is handed back unchanged. Otherwise the loader steps it 5% at a time toward white, then toward black, and stops at the first step that clears the floor on *all* of those surfaces (`readableOn` in `ThemeManager.cpp`).

| Derived colour | Replaces | Floor | Surfaces |
| --- | --- | --- | --- |
| `text` (Solarized only) | stored `text` | 4.5:1 | page, title bar, card, sidebar, input, canvas and raised/hover surfaces |
| `amberText` | `accentAmber` | 4.5:1 | card, page, input |
| `amberTextHover` | `accentAmberHover` | 4.5:1 | card, page, input, title bar (panel metadata) |
| `limeText` | `lime` | 4.5:1 | card, page, input |
| `yellowText` | `yellow` | 4.5:1 | card, page |
| `aquaText` | `aqua` | 4.5:1 | card, page, input |
| `mutedText` | `muted` | 4.5:1 | page, title bar, card/card-hover, sidebar, raised surfaces, input |
| `primaryText` | `accentPrimary` | 4.5:1 | page, title bar, card/card-hover, sidebar, input and raised controls; also accent tints composited over each surface |
| `accentPrimaryMark` | `accentPrimary` | 3.0:1 | plain and tinted page, title-bar, card/card-hover, sidebar, input and raised-control surfaces |
| `accentPrimaryHoverMark` | `accentPrimaryHover` | 3.0:1 | the same plain and tinted surfaces, for hover fills and focus/hover strokes |
| `accentPrimaryPressedMark` | `accentPrimaryPressed` | 3.0:1 | the same plain and tinted surfaces, for pressed fills and scrollbar handles |
| `primaryOnAccent` | `bg` | 4.5:1 | derived resting accent fill (`accentPrimaryMark`) |
| `primaryOnAccentHover` | `bg` | 4.5:1 | derived hover fill (`accentPrimaryHoverMark`) |
| `primaryOnAccentPressed` | `bg` | 4.5:1 | derived pressed fill (`accentPrimaryPressedMark`) |
| `placeholderText` | `placeholder` | 4.5:1 | input, card, page |
| `okDotText / badDotText` | `okDot / badDot` | 4.5:1 | card, page |
| `errorText` | `error` | 4.5:1 | error tint over card, title bar and surface; card, page and input |
| `canvasText` | `muted` | 4.5:1 | chart canvas |
| `canvasTick` | `dim` | 4.5:1 | chart canvas |
| `pageDim` | `dim` | 3.0:1 | page, sidebar |
| `canvasAmber / canvasSage / canvasLime / canvasBlue` | `amber / sage / lime / blue` | 3.0:1 | chart canvas |
| `canvasGrid` | `grid` | 1.25:1 | chart canvas |
| `diagramRed / Green / Yellow / Orange / Blue / Aqua` | `red / green / yellow / orange / blue / aqua` | 3.0:1 | diagram card |

The checked-checkbox tick is also palette-aware: dark palettes use the charcoal SVG and light palettes use its white counterpart, with the 3:1 non-text floor pinned across all supported palettes. Stored resting, hover and pressed colours remain unchanged; the displayed primary accent fills and strokes are derived only when needed to clear 3:1 on plain and tinted surfaces. Text and active outlines over the translucent accent tint use `primaryText` so the tint itself does not have to carry the contrast. Some palettes use the same stored colour for a control's resting and hover state (Gruvbox dark's amber, both Catppuccin accents); that is a palette choice, not a contrast failure, and `tests/test_ui.cpp` measures the labels that sit on them instead.

## Measured contrast

The table records the sixteen database-backed palettes. Solarized body text has since been adjusted; the Qt UI contrast check passed on base commit `824654b` for the ≥4.5:1 floor on every listed surface. The exact ratio is not printed by the test, so the table records the verified lower bound rather than an estimated value. The test checks the loaded colours and fails if a palette grows a colour key that no role measures. A visual review of the adjusted ink is still open.

| Palette | Body on card | Secondary on card | Values on card | Error on tint | Focus ring on card | Grid on canvas |
| --- | --- | --- | --- | --- | --- | --- |
| gruvbox-dark | 8.45 | 6.76 | 6.84 | 4.64 | 6.84 | 1.41 |
| gruvbox-light | 14.68 | 8.05 | 5.72 | 6.14 | 7.66 | 1.32 |
| catppuccin-latte | 7.59 | 5.94 | 5.31 | 5.20 | 5.81 | 1.27 |
| catppuccin-frappe | 6.19 | 5.19 | 5.85 | 4.51 | 4.70 | 1.46 |
| catppuccin-macchiato | 7.55 | 6.22 | 7.76 | 4.54 | 5.46 | 1.44 |
| catppuccin-mocha | 8.69 | 7.10 | 9.89 | 4.65 | 6.24 | 1.40 |
| nord-dark | 8.73 | 7.45 | 4.72 | 4.52 | 4.83 | 1.45 |
| nord-light | 11.86 | 9.55 | 5.09 | 5.40 | 6.23 | 1.38 |
| dracula-dark | 11.06 | 9.07 | 6.92 | 4.65 | 5.15 | 1.34 |
| dracula-light | 14.24 | 9.15 | 5.18 | 5.22 | 8.14 | 1.28 |
| tokyo-night-dark | 9.02 | 6.90 | 7.28 | 4.79 | 6.14 | 1.43 |
| tokyo-night-light | 10.17 | 7.43 | 6.33 | 5.64 | 8.32 | 1.29 |
| solarized-dark | ≥4.5 (Qt test on `824654b`) | 4.86 | 4.61 | 4.54 | 4.59 | 1.43 |
| solarized-light | ≥4.5 (Qt test on `824654b`) | 5.40 | 4.90 | 5.38 | 4.34 | 1.41 |
| neon-cyber-dark | 13.36 | 8.27 | 9.54 | 4.87 | 10.64 | 1.54 |
| neon-cyber-magenta | 16.40 | 10.45 | 12.61 | 5.08 | 7.60 | 1.42 |

Nour El Ain replaced the former Solarized slots (orders 12 and 13); its catalogued body-text colours meet 4.5:1 on every listed surface as stored. The UI test enforces 4.5:1 on the stored ink of every palette and grants no palette an exception. Nord's amber family now uses the palette's orange hues (#d08770 dark, #a85d24 light) instead of its yellow ones, so the amber roles read orange in both Nord variants.

## Shared PHY104 interface template

`assets/styles/phy104.qss` is the single source for widget surfaces, typography, focus, selection and control states. `ThemeManager` resolves its semantic palette tokens before the stylesheet reaches Qt. The shared `BasePage` shell applies the same page inset and header/content rhythm to every screen (including pages that intentionally omit the title row); `Panel`, the experiment controls, and `foldout()` supply the reusable card and form structure. Custom modal dialogs, message boxes, tool buttons, responsive tabs, text editors and tables use the same palette roles rather than platform defaults or per-page stylesheets. Native operating-system file pickers remain native.

Shared C++ layout gaps and insets use `UiSpace` through `ThemeManager::space()`, so the 2/4/5/6/8/9/10/12/14/16/18 px rhythm scales with the user's UI scale setting. Keep new layout spacing in that vocabulary, and give reusable controls a shared object name or semantic property so their state styling can live in the stylesheet. Component-specific QSS padding and control geometry remain CSS-pixel declarations in this single stylesheet; `ThemeManager` scales them before applying it. Inline colour is reserved for data-driven content such as the simulated thin-film colour sample; its border and surrounding control shell still come from the active theme.

Experiment pages use one reading order: a scrollable Controls card, the diagram and optional chart, then one full-height Results card. The action footer stays fixed below the control scroll area, so Calculate, Send to Notes and Reset remain available when the inputs are long. Results share the same `RegisterView`, title and semantic card style; experiment-specific notices and captions stay inside that surface. Compact windows switch the same three regions into Controls / Diagram / Results tabs, and RTL mirrors the regions without changing their roles. The sidebar uses one active-state indicator in expanded and icon-rail modes; the status bar is a low-height, theme-aware strip with a distinct primary message capsule.

## Shared PHY104 interface template

`assets/styles/phy104.qss` is the single source for widget surfaces, typography, focus, selection and control states. `ThemeManager` resolves its semantic palette tokens before the stylesheet reaches Qt. The shared `BasePage` shell applies the same page inset and header/content rhythm to every screen (including pages that intentionally omit the title row); `Panel`, the experiment controls, and `foldout()` supply the reusable card and form structure. Custom modal dialogs, message boxes, tool buttons, responsive tabs, text editors and tables use the same palette roles rather than platform defaults or per-page stylesheets. Native operating-system file pickers remain native.

Shared C++ layout gaps and insets use `UiSpace` through `ThemeManager::space()`, so the 2/4/5/6/8/9/10/12/14/16/18 px rhythm scales with the user's UI scale setting. Keep new layout spacing in that vocabulary, and give reusable controls a shared object name or semantic property so their state styling can live in the stylesheet. Component-specific QSS padding and control geometry remain CSS-pixel declarations in this single stylesheet; `ThemeManager` scales them before applying it. Inline colour is reserved for data-driven content such as the simulated thin-film colour sample; its border and surrounding control shell still come from the active theme.

Experiment pages use one reading order: a scrollable Controls card, the diagram and optional chart, then one full-height Results card. The action footer stays fixed below the control scroll area, so Calculate, Send to Notes and Reset remain available when the inputs are long. Results share the same `RegisterView`, title and semantic card style; experiment-specific notices and captions stay inside that surface. Compact windows switch the same three regions into Controls / Diagram / Results tabs, and RTL mirrors the regions without changing their roles. The sidebar uses one active-state indicator in expanded and icon-rail modes; the status bar is a low-height, theme-aware strip with a distinct primary message capsule.

## Adding or changing a palette

1. For a standard palette, add its row to `themes` and its keys to `theme_colors`.
2. `ThemeManager::validateThemeData` checks loaded palettes for complete metadata, 41 known keys and valid colours; the UI contrast matrix measures the colours handed to widgets.
3. Keep the grid literal in `assets/styles/phy104.qss` — no hex values, only theme tokens.
4. Run `ctest` (or the `ui` job in CI). A key without a measured role, or a pair under its floor, fails there, not in a screenshot.

## Variant naming

Database IDs remain `<family>-<variant>` (`gruvbox`, `catppuccin`, `nord`, `dracula`, `tokyo-night`, `solarized`, `neon-cyber`); Nord IDs are retained for saved-setting compatibility but are no longer offered in Appearance. Most variants are named `dark` or `light`; Catppuccin uses its published flavour names (`latte`, `frappe`, `macchiato`, `mocha`), while the two Neon Cyber palettes are the deliberate exception. The hidden Nou Elan variants keep their established `nour-el-ain-light` and `nour-el-ain-dark-ocean` IDs so existing preferences and unlock state remain intact.
