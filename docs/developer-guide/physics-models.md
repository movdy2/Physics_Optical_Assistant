# Physics models and input names

This is a source map of the experiment calculations, including the variables and model switches a contributor is likely to touch. The student-facing derivations are in the [English](../en/index.md) and [Arabic](../ar/index.md) experiment guides; those pages explain the course physics, while this page explains how the current C++ implementation expresses it.

## Shared conventions

The traditional report builders accept named input structs such as `RefractionInput` (`src/core/ExperimentReports.h:72`); the model-style screens use `NewtonInput` (`src/core/WaveExperiments.h:32`) and related plain structs. Units are part of the API: fields often carry suffixes (`lambdaNm`, `radiusM`, `displacementUm`) and the report lines show the conversion/assumption used. Do not assume every experiment function accepts SI just because the formula solver converts its own inputs to SI. For example, `PhysicsCalculator` documents degree angles and same-unit lengths for its optics functions (`src/core/PhysicsCalculator.h:13`), while the equation solver has a separate SI conversion boundary.

`Report` (`src/core/ExperimentReports.h:37`) and `ModelReport` (`src/core/WaveExperiments.h:26`) are model outputs, not UI widgets. The report owns its headline, notices, issues, parameter list, and retained result. `ChartData` (`src/core/WaveExperiments.h:14`) carries axis labels, ranges, curves, and markers. This keeps the displayed result, the chart/export series, and the code that paints the diagram separable.

A code suffix is a unit clue, not a substitute for checking the declaration. In particular:

- `sigma...` fields are independent one-standard-deviation measurement uncertainties; zero means no uncertainty entered for that input.
- `FieldIds` (`src/core/FieldIds.h:3`) contains stable UI-to-report identifiers. These ids are also used by bindings and preference state, so they are more persistent than a translated field label.
- The same letter can mean different things on different screens. Grating `N` is line density and `M` is illuminated lines; Newton `m` is ring order; Michelson `N` is fringe count. Read the owning input struct rather than copying a variable's interpretation between experiments.

## Experiment models

### 1. Refraction and total internal reflection

`refraction` (`src/core/ExperimentReports.cpp:102`) accepts `n1`, `n2`, `theta1` (degrees from the normal), their optional `sigmaN1`, `sigmaN2`, `sigmaTheta1`, medium names, and a `tirMode` switch (`RefractionInput`, `src/core/ExperimentReports.h:72`). It applies Snell's law, $n_1\sin\theta_1=n_2\sin\theta_2$, and also reports a critical-angle/TIR comparison. The scalar `refraction` model (`src/core/PhysicsCalculator.h:22`) treats an impossible refracted sine above one as total internal reflection rather than evaluating an invalid inverse sine. `criticalAngleDeg` exists only for $n_1>n_2$; in TIR the refracted angle is undefined and Fresnel reflectance is one. The unpolarized reflectance reported for an ordinary interface is the mean of $R_s$ and $R_p$ (`src/core/PhysicsCalculator.h:26`).

### 2. Lenses and mirrors

`imaging` (`src/core/ExperimentReports.cpp:462`) consumes `f`, `s`, `h` in centimetres, the three corresponding σ values, and `mirrorMode` (`ImagingInput`, `src/core/ExperimentReports.h:78`). Its sign convention is $s>0$ for a real object, $f>0$ for a converging lens/concave mirror, and $f<0$ for a diverging lens/convex mirror. It uses $1/f=1/s+1/s'$ and $m=-s'/s$; positive $s'$ is a real image, negative $s'$ is virtual, positive magnification is upright, and negative magnification is inverted. If the object is at the focal plane, the report pauses with an `E_FOCAL_PLANE` guard rather than printing infinite image distance or an undefined magnification. The classification and signed-distance behavior are also the contract of `imageFormation` (`src/core/PhysicsCalculator.h:62`).

### 3. Prism and dispersion

`prism` (`src/core/ExperimentReports.cpp:609`) accepts `nPrism`, `nMedium`, `apex`, `incidence`, and `wavelengthNm`, plus independent σ fields and Cauchy dispersion slopes (`PrismInput`, `src/core/ExperimentReports.h:83`). Snell's law is applied at entry and exit; the result distinguishes entry TIR from exit TIR and refuses an emergent-ray result when the geometry cannot reach the second face. At minimum deviation the path is symmetric and

$$\delta_{\min}=2\sin^{-1}\!\left(\frac{n_{\rm prism}}{n_{\rm medium}}\sin\frac{A}{2}\right)-A.$$

The prism page evaluates Cauchy-capable material presets at the selected wavelength with $n(\lambda)=A+B/\lambda^2$, using `cauchyIndex` (`src/core/PhysicsCalculator.h:50`); the helper accepts wavelength in nm. `PrismInput` receives the current indices plus `dnPrismDlambda` and `dnMediumDlambda` slopes (per nm) for uncertainty propagation. Dispersion view samples seven wavelengths from 400 to 700 nm for the white-light fan, while the report ray-traces the currently selected wavelength (`PrismsPage::apply` (`src/ui/ExperimentPages.cpp:1017`)).

### 4. Young's double slit

`doubleSlit` (`src/core/ExperimentReports.cpp:976`) accepts `wavelengthNm`, `separationMm`, `screenM`, integer `order`, optional `slitWidthMm`, `intensityRatio` ($I_2/I_1$), and switches for exact selected-fringe position and the finite-width envelope (`SlitInput`, `src/core/ExperimentReports.h:98`). The far-field spacing is $\beta\approx\lambda L/d$; with exact geometry the selected bright fringe solves $r_2-r_1=m\lambda$. The reported chart/probe intensity uses exact path lengths, even when the requested fringe position uses the small-angle approximation. Unequal slit powers reduce visibility and intensity is normalized to the constructive maximum $(\sqrt{I_1}+\sqrt{I_2})^2$. A zero slit width means ideal narrow slits/no envelope; nonzero width can multiply the fringe pattern by a sinc-squared envelope. `doubleSlitPathDifference` (`src/core/PhysicsCalculator.h:71`) and `fringePositionExact` (`src/core/PhysicsCalculator.h:77`) document the finite-screen geometry and the no-finite-point boundary.

### 5. Polarization: Malus and Brewster

`polarization` (`src/core/WaveExperiments.cpp:1539`) is the shared model; `PolarizationInput` (`src/core/WaveExperiments.h:166`) selects the mode with its `brewster` flag. The Malus page supplies incident intensity, beam state, analyzer `angleDeg`, optional `middleAngleDeg`, and angle uncertainty; its report contains only the Malus result. For unpolarized input, the first ideal polarizer leaves $I_0=I_{\rm in}/2$ (for polarized input, $I_0=I_{\rm in}$). The middle polarizer leaves $I_1=I_0\cos^2\theta_2$, then the analyzer gives $I_{\rm out}=I_1\cos^2(\theta-\theta_2)$; both axes are measured from the first polarizer. The Brewster page supplies $n_1$/$n_2$, its independent incidence angle, and index uncertainties; it uses $\tan\theta_B=n_2/n_1$ and reports the separate s- and p-polarized Fresnel curves. When $n_1=n_2$ there is no index boundary and the Brewster angle is not unique; the code reports that case explicitly instead of inventing one.

### 6. Single-slit diffraction

`singleSlit` (`src/core/WaveExperiments.cpp:1393`) accepts `widthMm` ($a$), `lambdaNm`, `screenM`, σ on width/wavelength, geometry/envelope switches, optional slit separation, and a central-zoom flag (`SingleSlitInput`, `src/core/WaveExperiments.h:142`). The angular intensity is $I/I_0=(\sin\beta/\beta)^2$ with $\beta=\pi a\sin\theta/\lambda$; the code uses the limit one at $\beta=0$. The first minimum obeys $a\sin\theta_1=\lambda$, so a finite first minimum requires $\lambda/a<1$. The geometry tab can use $y_m=L\tan(\sin^{-1}(m\lambda/a))$ or the small-angle approximation $y_m\approx mL\lambda/a$; `exactGeometry` selects between them. The envelope tab combines the finite-slit sinc-squared envelope with a double-slit cosine-squared fringe factor.

### 7. Diffraction grating and resolving power

`grating` (`src/core/WaveExperiments.cpp:1152`) takes line density `linesPerCm` ($N$), `lambdaNm`, optional `lambda2Nm`, order `order` ($m$), number of illuminated slits `slits` ($M$), incidence angle, and σ fields (`GratingInput`, `src/core/WaveExperiments.h:134`). The spacing is $d=0.01/N$ metres when $N$ is lines/cm. The implemented same-side incidence convention is $d(\sin\theta+\sin\theta_i)=m\lambda$, so a real order requires $|m\lambda/d-\sin\theta_i|\le1$. `allowedGratingOrders` (`src/core/WaveExperiments.cpp:1130`) enumerates only propagating orders; the model bounds $d/\lambda_1$ and, when enabled, $d/\lambda_2$ to 1000 so each order enumeration stays at or below 2001 entries rather than overflowing or producing non-finite chart samples. When $\lambda_2$ is enabled, the canvas enumerates its allowed orders independently and colors both wavelength fans; if the selected $m$ does not propagate for $\lambda_2$, it does not invalidate the propagating $\lambda_1$ result or suppress the other $\lambda_2$ orders. In transmission mode the report also samples a second intensity curve. The multi-slit intensity fan is separate from the order-table tab.

The resolution tab is `gratingResolution` (`src/core/WaveExperiments.cpp:1919`). It uses $R=mM$, Rayleigh separation $\delta\lambda=\lambda/R$, and free spectral range $\mathrm{FSR}=\lambda/m$. Here $M$ is the illuminated-line count, not the line density $N$. The report exposes measurement-uncertainty inputs for $N$ and $\lambda$; it does not propagate σ for the selected order or line count.

### 8. Thin-film interference and film colour

`thinFilm` (`src/core/WaveExperiments.cpp:930`) uses `lambdaNm`, film index `n`, thickness `thicknessNm`, substrate index `n2`, incidence `thetaDeg`, corresponding σ values, and `transmission`/`colours` mode flags (`ThinFilmInput`, `src/core/WaveExperiments.h:97`). The screen assumes air incidence ($n_0=1$): the lower-level `thinFilmReflectance` (`src/core/WaveExperiments.h:125`) accepts a separate `n0`, but the report passes `1.0` to `thinFilmReflectance` (`src/core/WaveExperiments.cpp:971`). It applies Snell's law inside the film and computes $\mathrm{OPD}=2nt\cos\theta_t$. A reflection toward a higher index contributes a π phase reversal; comparing the top and bottom reversals selects the $\sin^2$ or $\cos^2$ interference branch. In the equal-amplitude two-beam model, normalized transmission is $1-R$; the report explicitly says this is not an absolute energy balance. The model neglects additional internal reflections, Fresnel amplitude differences, and absorption.

The colour tab samples the wavelength-dependent reflectance, integrates it through `reflectanceToRgb` (`src/core/Spectrum.h:27`), and reports a dominant wavelength only when a clear peak stands out. The result is a CIE-based display swatch under a flat illuminant, not a full multilayer/absorbing-film reflectance calculation. The substrate/angle-aware helper is `thinFilmReflectance` (`src/core/WaveExperiments.cpp:2047`), and the integrated film colour is `thinFilmColour` (`src/core/WaveExperiments.cpp:2076`).

### 9. Michelson interferometer

`michelson` (`src/core/WaveExperiments.cpp:515`) consumes `lambdaNm`, signed `displacementUm`, refractive index, visibility, beam-splitter power fraction, optional plate/coherence/tilt inputs, uncertainties, and the wavelength-measurement fields in `MichelsonInput` (`src/core/WaveExperiments.h:58`). In the displacement/fringe model, the axial optical path difference is $\Delta=2nd+2(n_p-1)t_p$. Its phase is $\phi=2\pi\Delta/\lambda$. The separate wavelength-counter mode uses an air path with $\Delta=2d\cos\theta$ for the display phase at view angle $\theta$. With visibility $V$, normalized detector intensity is $(1+V\cos\phi)/(1+V)$; ideal $V=1$ reduces to $\cos^2(\phi/2)$.

Wavelength measurement is a separate counter model: `solveFor` is 0 for wavelength, 1 for fringe count, and 2 for travel from the preset start. It uses accumulated absolute travel $s$, so $\lambda=2s\cos\theta/N$ for wavelength recovery; signed mirror position still drives the displayed phase. A reversal invalidates that one-way wavelength-recovery setup. Beam-splitter ratio changes peak brightness $4r(1-r)$ independently of normalized fringe contrast. A finite coherence length applies a hard cutoff: at $|\Delta|\ge L_c$, visibility is zero and normalized intensity is the unmodulated 50% level. `michelsonDisplayData` (`src/core/WaveExperiments.cpp:435`) produces plain sampled display data so the canvas and tests use the same phase/intensity model.

### 10. Newton's rings

`newtonRings` (`src/core/WaveExperiments.cpp:162`) takes wavelength `lambdaNm`, lens curvature radius `radiusM`, integer-valued order `order`, film index `n`, `centralGapNm`, σ on wavelength/radius/index, and a `transmitted` mode (`NewtonInput`, `src/core/WaveExperiments.h:32`). The API's `centralGapNm` (`src/core/WaveExperiments.h:35`) is the minimum film thickness $t_0$ at the optical axis; the stable UI/persistence id is `newtonCentralGap` (`src/core/FieldIds.h:42`). Shared `newtonRingRadiusMm` (`src/core/WaveExperiments.cpp:94`) and `newtonRingPattern` (`src/core/WaveExperiments.cpp:139`) calculate physical dark-ring samples once: 13 integer orders centered on the selected order by default (up to 1,024 on request), omitting rings inside the central gap; reflected samples use integer phase orders and transmitted samples use half orders. Newton's Rings exports the samples under `newton_ring_diameters`; Graphing Tools plots $D_m$ against $m$, reads its pattern preview from those exported rows, and keeps the original $r_m^2$ model chart selectable. The Newton canvas exposes the same computed radii through `ringSamples()` while retaining the complementary bright/dark strokes needed to show the optical field. At normal incidence, the model uses, for radius $r$,

$$t(r)=t_0+\frac{r^2}{2R}.$$

For reflected dark rings $m'=m$; for transmitted dark rings $m'=m+\tfrac12$. Therefore

$$r^2=R\left(\frac{m'\lambda}{n}-2t_0\right).$$

The report validates $\lambda,R,n>0$, $t_0\ge0$, and integer $m\ge0$. The approximation assumes $r\ll R$, but the implemented geometry guard only pauses when the computed radius exceeds $R$; it does not enforce a stricter accuracy threshold. A ring whose expression under the square root is physically negative is paused rather than clamped into a fake radius. At the boundary it may have $r=0$. The same $t_0$ must be respected by the calculation, ring-order chart, and lens/plate drawing. When the selected ring does not exist, the Newton page's diagram still follows the current gap, while the last valid chart/report remain visible; that is the shared paused-result behavior, not a second ring calculation.

### 11. Thick lens, principal planes, aberration, and spectrum

`thickLens` (`src/core/ExperimentReports.cpp:1297`) passes `n`, surrounding index `nMedium`, signed surface radii `r1`/`r2`, centre thickness, aperture diameter, object distance, their supported σ values, and a spectrum-mode flag to `analyse` (`src/core/ThickLens.h:69`). The implementation works in one consistent length unit (the page uses centimetres) and a relative index $n_{rel}=n/n_0$. With surface powers $P_1=(n_{rel}-1)/R_1$ and $P_2=(1-n_{rel})/R_2$, total paraxial power is $P=P_1+P_2-tP_1P_2/n_{rel}$ and $f=1/P$. The source sign convention is light travelling left-to-right, positive radius when the surface is convex toward incoming light; a biconvex converging element has $R_1>0$ and $R_2<0$ (`src/core/ThickLens.h:1`).

The UI input `objectDistance` is measured from the front vertex $V_1$; the core converts it to $d_o$ from $H_1$ as `objectFromH1 = objectDistance + h1` (`objectFromH1`, `src/core/ThickLens.cpp:61`). The reported image distance $d_i$ is from $H_2$. The aberration readout is third-order spherical aberration for the stop at the lens and an object at infinity; it is not a general off-axis aberration model. Spectrum mode selects a catalogue Cauchy curve with $n(\lambda)=A+B/\lambda^2$ and compares representative red/green/blue lines. `cauchyIndex` (`src/core/ThickLens.h:76`) accepts wavelength in nm and converts internally to the wavelength unit used by that law.

## Domain/error contract

The lower-level `PhysicsCalculator` API documents one useful convention: plain-double functions return NaN when undefined, `std::optional` functions return empty, and result structs carry a `valid` flag (`src/core/PhysicsCalculator.h:1`). Experiment report builders add richer user-facing validation through `FieldIssue` and paused `Report`s. This is why a domain error should not be replaced by a numeric clamp or an arbitrary default: the type tells the caller what “no answer” means.
