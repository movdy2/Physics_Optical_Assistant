# Graphics, motion, and direct manipulation

This guide describes the current Qt rendering path and the design rules for optical diagrams. It complements [architecture and data flow](architecture.md), [formula and numerical algorithms](algorithms.md), and the experiment-by-experiment [physics models](physics-models.md). The physics articles in [`docs/physics-guide/`](../physics-guide/README.md) derive the equations and list their assumptions; this page explains how those models become an interactive screen.

## Rendering pipeline

The physics layer owns numeric results. A page reads its fields into a core input value such as `PrismInput`, `NewtonInput`, or `GratingInput`, calls the relevant report builder, and passes the same values to its diagram. For `ModelPage`, `apply()` updates registers, issues, the canvas and chart in that order; a paused model still gets an input-driven canvas update, while the last valid chart and result remain retained. The earlier `ExperimentPage` family follows the same separation in its page-specific `apply()` functions. Keep Qt painting and widget state out of `src/core/`.

`GridCanvas` (`src/ui/Plots.cpp`) owns the optical-canvas paint lifecycle. It fills the widget with the theme's canvas color, optionally draws the low-contrast 24-pixel minor / 120-pixel major grid, enables antialiasing, clips to the widget bounds, and calls the derived `paintDiagram(QPainter&, QRectF&)`. `OpticsCanvases.cpp` contains reusable ray, arrow, arc, label, legend, and wavelength-color helpers. These use Qt's logical-pixel coordinates; canvas distances are schematic unless the diagram explicitly says otherwise. A schematic should not imply physical scale merely because a ray or component is drawn to scale with another screen-space object.

Charts are a separate rendering surface. Core report builders return `ChartData` (axes, curves, markers, and legends); `ModelPage::showChart()` converts it to `ChartSeries` and `LineChart` paints the plot. Do not recalculate a chart's physics inside its paint function. The optical diagrams may use a small geometry trace for their visual ray path, but it must follow the same sign convention and input values as the report, with regression coverage for any divergence between the two representations.

Some diagrams paint a sampled field to a `QImage` and then overlay vector annotations. Newton's rings use a radial fringe image whose pixel value is calculated from the current gap, wavelength, film index, and ring order. Michelson uses `michelsonDisplayData()`'s sampled circular intensity array. Those image buffers are presentation work; the underlying intensity and fringe equations remain in `src/core/`.

## Direct manipulation and input flow

A movable canvas item has four parts: geometry shared with the painter, a hit test, a cursor/accessible cue, and a mouse handler that emits a typed signal. A page connects that signal to its normal field, then calls `apply(false)` or schedules the usual live update. The field remains the persisted/source-of-truth value; dragging is another way to edit it, not a parallel experiment state. Where a widget accepts a drag, it grabs the mouse so motion continues outside the original hit area; `QEvent::UngrabMouse` cancels transient drag state. A real drag can also emit `GridCanvas::interactiveItemMoved()` for shared feedback.

Examples:

- **Prism:** `PrismCanvas` hit-tests the incident ray, including the amber grab handle, and uses a forgiving 18-pixel corridor. It derives the incoming direction from the fixed first-face entry point rather than the pointer's original offset, so dragging across the glass boundary does not flip the recovered direction. In screen coordinates (positive $y$ downward), the reported incidence is $i_1=A/2-\operatorname{atan2}(d_y,d_x)$, clamped to the page's supported range. `PrismsPage` writes that angle to its `UnitField` and recomputes the report and ray trace.
- **Newton's rings:** dragging the amber lens vertex changes the central film thickness $t_0$; the canvas and report use the same `NewtonInput` value. The lift is schematic, while the radius calculation follows the derivation in [Newton's rings](../physics-guide/newton-rings.md).
- **Michelson:** the amber mirror face moves along the active arm. The page maps its screen displacement back to the signed mirror-position field. A drag is not a second motion model; the displayed phase and detector field are regenerated from the model inputs.
- **Grating:** the adjacent-slit handle changes the drawn pitch, which maps back to line density $N$. The diffraction angles are then enumerated with `allowedGratingOrders()` for each enabled wavelength.
- **Single slit and lens/mirror canvases:** screen, aperture, slit separation, object distance, and principal-axis controls similarly emit values into their corresponding fields; hit geometry is kept explicit in the canvas class and interaction tests.

### Attached geometry audit

When a drag changes a component or one of its physical inputs, recompute every ray endpoint, construction line, dimension marker, and animated highlight that is attached to it. A guide line should stay fixed only when it represents an independent reference (for example, a surface normal, optical axis, fixed interface, or the home position of a movable mirror).

The source audit follows each drag-enabled canvas back into its painter:

| Canvas / dragged input | Geometry that follows the edit | Reference geometry that remains fixed |
| --- | --- | --- |
| Refraction, TIR, and Prism / incidence angle | Incident, reflected, and transmitted path segments; Prism entry/exit trace and pulse paths | Interface/normal, or the prism body and its face normals |
| Thin-lens, mirror, and Thick Lens / object distance | Object arrow, image, real rays, and recomputed virtual extensions | Optical axis and lens/mirror element |
| Double-slit / screen distance; Single-Slit / screen distance, slit spacing, or aperture width | Double-slit screen and predicted screen rays; Single-Slit screen, openings, minima/constructive guides, and their ray construction | Source, slit barrier where fixed, and fixed screen scale |
| Newton's rings / central gap | Lens apex, gap dimension, and gap-dependent fringe calculation | Plate and its upper interface |
| Michelson / movable-mirror displacement | The affected arm segments, mirror, displacement guide, and model-derived fringe readout | Beam splitter, other mirror, and detector |
| Thin film / film thickness | Lower interface, substrate top, handle, and reflection/transmission bounce points | Upper interface and incident source |
| Grating / line density | Adjacent-slit pitch, density handle, and wavelength/order rays and screen marks | Grating center and screen |
| Polarization / middle or analyzer axis, or Brewster incidence | Rotated polarizer axes or all incidence/reflection/refraction rays and their input-driven readouts | Interface and surface normal |

The corresponding interaction tests exercise field synchronization and representative handle, ray, or rendered-frame changes; static construction geometry is intentionally retained only for fixed references. This is a source-level mapping, not a substitute for running Qt interaction tests or reviewing the live diagram at compact and wide sizes.

Keep drag targets usable without relying on a narrow colored stroke. Use an open/closed hand cursor and a tooltip/accessibility description that says which variable changes and in which direction when practical. Sliders and number fields should remain synchronized with the canvas after both typed edits and drags.

## Animation lifecycle and visual-only effects

Animations are driven by `QVariantAnimation` and normalized phases, not by accumulating physics state in paint code. The animation's `valueChanged` handler updates a phase and schedules a repaint; the painter uses that phase to place a moving marker or highlight. This keeps the calculation reproducible: the report, chart data, and model intensity do not depend on repaint timing. The shared Calculate/Stop footer reflects the lifecycle: Stop is visibly disabled while idle or after Stop/Reset, and enabled only during a run.

- The double-slit `WaveCanvas` and `SingleSlitCanvas` have explicit Calculate/Stop lifecycle hooks. They start motion only when the run is started and pause or stop when hidden/disabled according to their page controls.
- The prism starts its ray pulses on Calculate, freezes them in place on Stop, and clears them on Reset. Dragging the incident ray remains available in every motion state and only updates the incidence angle; it neither starts nor stops the pulses. The pulse geometry follows the live ray path, while its animation phase never enters the prism calculation or exported result.
- Refraction & TIR starts its light pulses on Calculate and freezes them on Stop. The pulse reaches the interface before branching along the reflected and, when Snell's law allows, transmitted ray. Both canvases use the current inputs on every paint; the normalized animation phase never enters the calculation or exported result.
- Thin-lens and spherical-mirror canvases start principal-ray pulses on Calculate, freeze in place on Stop, and clear them on Reset. If the mode changes while motion is running, the pulse follows the newly selected diagram; switching modes while stopped does not restart it. Pulses follow only the physical incident and refracted/reflected path segments; dashed virtual-image extensions remain static. Their geometry is re-derived from the live imaging inputs, and the normalized animation phase never enters the result.
- The Newton canvas runs a slow specular glint only while visible. The glint is composited over the fringe image and does not alter its radial intensity, ring radius, report, or chart. The screenshot helper disables this optional overlay so reference captures remain deterministic.

These animated highlights teach direction or add a sense of reflected light; they are not timed optical propagation, a change in the source spectrum, or an additional term in an interference calculation. Keep them subtle enough that the actual ray, fringe, and labels remain legible in both palettes.

## Current experiment-specific drawing rules

- **Double slit:** slit spacing and the screen position are schematic mappings from the current canvas bounds. `L` moves the screen logarithmically toward the right edge, leaving a compact 28-pixel gutter for the ±y labels; the drag handle uses the same mapping. Slit spacing follows `d`. The vertical screen span is 40 mm in normal view and can expand in measurement mode to include the selected `yₘ ± 2σ` range, so changing `L`, `d`, or `λ` does not auto-zoom away the visible fringe-spacing change.
- **Prism ray trace:** the canvas computes a screen-space intersection of the refracted direction with the second prism face, then applies vector Snell refraction at entry and exit. The report's analytic prism equations and minimum-deviation derivation are documented in [prism.md](../physics-guide/prism.md). The mode selector is named **White light**; the seven colored outgoing rays are a sampled visible spectrum, not spectral radiometry.
- **Newton's rings:** the radial screen uses $t(r)=t_0+r^2/(2R)$ and the reflected/transmitted dark-ring conditions from [newton-rings.md](../physics-guide/newton-rings.md). The moving sheen is a separate display overlay. The lens/plate drawing is an explanatory schematic and uses its own pixel-to-gap mapping.
- **Michelson:** the bench is deliberately placed high in the canvas (`y=0.38h`) and the lower-right circular field is constrained by canvas width, height, and the clear gap below the movable mirror. The inset is smaller than the optical layout and is drawn from sampled core intensity. Both arm lengths and the inset are schematic; the numeric readout is the model output. Keep the mirror, fringe label, circle, detector trace, and readouts in separate visual zones.
- **Diffraction grating:** orders obey $d(\sin\theta+\sin\theta_i)=m\lambda$ under the application's documented incidence convention. The canvas enumerates allowed orders separately for $\lambda_1$ and optional $\lambda_2$, draws them in wavelength-derived colors, and uses a dashed stroke plus a compact legend for the second wavelength. If a selected order does not propagate for $\lambda_2$, the valid $\lambda_1$ result is retained and the other allowed $\lambda_2$ orders can still be compared. The derivation and bounds are in [grating.md](../physics-guide/grating.md).

## Design approach and verification

The preferred direction of dependency is **input → core model/report → presentation data → widgets/canvas**. Reuse a core result or a documented helper rather than introducing a second hard-coded equation in a painter. Use named input members when aggregate field order is easy to misread. Make not-to-scale geometry explicit; clip the canvas to its bounds; use `ThemeManager`'s canvas-safe inks; and keep decorative motion independent of the data that students export or interpret.

Shared binary diagram options use `ToggleBar`, a painted `QCheckBox` rather than a separate boolean-control type. Keep its native checked/toggled semantics and strong keyboard focus, provide a non-color focus outline, and derive on/off, hover, and pressed inks from the active semantic theme. Place such options through the shared diagram-options component so their spacing and screen-reader text stay consistent in LTR and RTL layouts.

For changes to these paths, extend the narrowest useful check first: core regression tests for equation/domain behavior, UI tests for the control contract, and interaction tests for drag/animation/paint behavior. Focused interaction coverage includes ToggleBar paint states; Prism Calculate/Stop across compact responsive tabs, live ray dragging, and exported-CSV invariance; Lens/Mirror pulse lifecycle across compact responsive tabs and compact-to-wide resizing, mode switching, live-input/export invariance, and object-distance drags with principal-ray repainting; Michelson mirror movement and render changes; Newton central-gap/glint lifecycle; thin-film interface dragging; grating pitch dragging and second-wavelength colors; double-/single-slit screen and aperture geometry; and Polarization Malus/Brewster drags. Build and test instructions, including the GUI-disabled route and the Qt requirement for widget/interaction coverage, are in [validation-testing.md](validation-testing.md).
