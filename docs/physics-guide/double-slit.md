# Young's double-slit interference

## Physical picture

Two narrow slits illuminated coherently act as two secondary wave sources. At a screen point, their fields add. The phase difference depends on the difference in distances travelled; constructive addition gives bright fringes and destructive addition gives dark fringes.

| Symbol | Meaning |
|---|---|
| $\lambda$ | Vacuum wavelength (the implementation converts the entered nanometres to metres) |
| $d$ | Centre-to-centre slit separation |
| $a$ | Slit width; $a=0$ means the ideal narrow-slit model |
| $L$ | Slit plane to screen distance |
| $m$ | Integer bright-fringe order |
| $r_1,r_2$ | Distances from the two slits to an observation point |

## Exact path condition

For slits at horizontal coordinates $x=\pm d/2$ and a screen point at height $y$, one consistent distance convention is

$$
r_1=\sqrt{L^2+(y+d/2)^2},\qquad
r_2=\sqrt{L^2+(y-d/2)^2},\qquad
\Delta=r_2-r_1.
$$

A bright fringe occurs when

$$
\boxed{\Delta=m\lambda},
$$

and a dark fringe occurs when $\Delta=(m+\tfrac12)\lambda$. The exact finite-distance position is found by solving the path-difference condition; it is not generally the same as the small-angle estimate.

## Far-field fringe spacing

When $L\gg d$ and the screen angle is small, the path difference is approximately $d\sin\theta$, and $\sin\theta\approx\tan\theta\approx y/L$. Therefore

$$
d\sin\theta_m=m\lambda,
\qquad y_m\approx\frac{m\lambda L}{d}.
$$

Adjacent bright fringes are separated by

$$
\boxed{\beta\approx\frac{\lambda L}{d}}.
$$

The exact finite-screen solution requires $|m\lambda/d|<1$ for a finite selected point. Equality corresponds to a grazing-angle limit, not a finite screen coordinate.

## Intensity and unequal slits

For equal-amplitude, coherent waves, the normalized intensity from phase difference $2\pi\Delta/\lambda$ is

$$
\frac{I}{I_{\max}}=\cos^2\!\left(\frac{\pi\Delta}{\lambda}\right).
$$

If the two slit intensities are $I_1$ and $I_2$, their field amplitudes are proportional to $\sqrt{I_1}$ and $\sqrt{I_2}$. Normalizing to the constructive maximum gives

$$
\frac{I}{I_{\max}}=
\frac{I_1+I_2+2\sqrt{I_1I_2}\cos(2\pi\Delta/\lambda)}
     {(\sqrt{I_1}+\sqrt{I_2})^2}.
$$

Unequal slit powers reduce fringe visibility; when one slit is dark, the interference modulation disappears.

## Finite slit width

A slit of width $a$ contributes a single-slit diffraction envelope. In the far field,

$$
E_{\mathrm{slit}}\propto\frac{\sin\alpha}{\alpha},
\qquad
\alpha=\frac{\pi a\sin\theta}{\lambda},
\qquad
I_{\mathrm{envelope}}\propto\left(\frac{\sin\alpha}{\alpha}\right)^2.
$$

The displayed finite-width pattern multiplies the two-slit fringes by this envelope. The central value uses the limit $\sin\alpha/\alpha\to1$ as $\alpha\to0$.

## Worked check and limits

For $\lambda=500\,\mathrm{nm}$, $L=1\,\mathrm m$, and $d=0.5\,\mathrm{mm}$,

$$
\beta\approx\frac{5\times10^{-7}\cdot1}{5\times10^{-4}}
=10^{-3}\,\mathrm m=1\,\mathrm{mm}.
$$

The spacing formula is a far-field approximation. The simulator uses exact path differences for intensity, while the selected fringe position can be set to the small-angle approximation. The model assumes coherent sources and does not include finite detector resolution or source bandwidth.

## Measurement mode, readouts and export

Choose **Measure from a fringe**, enter the positive distance $y_m$ from the central maximum to bright order $m>0$, and select the quantity to infer. In the small-angle model,

$$
\lambda\simeq\frac{y_m d}{mL},\qquad
d\simeq\frac{m\lambda L}{y_m},\qquad
L\simeq\frac{y_m d}{m\lambda}.
$$

The exact-geometry option instead uses the finite-screen path difference $\Delta(y_m,L,d)$ and solves $\Delta=m\lambda$ for the selected quantity. Enter independent 1σ uncertainties for the measured position and the known inputs; the inferred quantity's standard uncertainty is propagated from them. A large uncertainty that crosses a physical or singular boundary is not reported as a valid estimate.

The canvas is a two-dimensional optical-bench schematic: light source, slit plane, Huygens wavefronts and a screen strip colored by the calculated intensity. It is explicitly not to scale. Move the pointer over the intensity chart to read the screen coordinate and $I/I_{\max}$. In measurement mode, click a fringe on the chart or click/drag point P on the 2D screen to copy its absolute distance into $y_m$; the screen marks the observation and its vertical 1σ range, while the chart marks it with a horizontal 1σ error bar.

The travelling-microscope readout uses a 0.5 mm main-scale division and a 0.01 mm least count. **Record reading** rounds the current stage position to that least count, stores the fringe order and reading, and uses $0.01/\sqrt{12}$ mm as the position's standard uncertainty when none was entered. Readings at distinct orders are fitted to $y_m=c+\beta m$; the fit reports the experimental fringe width and $R^2$. When readings exist, the export series contains every observation, successive gap, interval $\beta$, fit statistics, and the current single-fringe inference metadata. Without microscope readings, export retains the ordinary sweep or single-measurement series.

Implementation: `src/core/ExperimentReports.cpp`, `src/core/PhysicsCalculator.cpp`, `src/ui/ExperimentPages.cpp`, `src/ui/Plots.cpp`.
