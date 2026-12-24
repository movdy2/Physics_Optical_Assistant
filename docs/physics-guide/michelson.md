# Michelson interferometer

## Optical-path model

A beam splitter sends light along two arms. On recombination, the phase difference depends on the optical path difference (OPD), the difference between the two round-trip optical paths. A mirror displacement changes the round-trip path twice as much as the physical motion.

The application's ordinary displacement/fringe model uses signed mirror displacement $d$, arm refractive index $n$, and an optional plate of index $n_p$ and thickness $t_p$:

$$
\boxed{\Delta=2nd+2(n_p-1)t_p}.
$$

In the implementation the added plate term is referenced to air. If a real plate replaces a different surrounding medium of index $n_0$, the physical insertion term is $2(n_p-n_0)t_p$ instead.

For its separate wavelength-counter mode, the modeled path is air and the view-angle relation is

$$
\boxed{\Delta=2d\cos\theta},
$$

where $\theta$ is the angle from the optical axis. The wavelength-counter mode's display phase follows signed mirror position; its counter separately accumulates absolute travel from the preset reference.

## Phase and fringe conditions

For vacuum wavelength $\lambda$,

$$
\phi=\frac{2\pi\Delta}{\lambda}.
$$

Constructive interference occurs at $\Delta=m\lambda$, and destructive interference at $\Delta=(m+\tfrac12)\lambda$. Moving a mirror by $\Delta x$ changes the round-trip optical path by $2n\Delta x$, so adjacent bright fringes are separated by

$$
\boxed{\Delta x_{\mathrm{fringe}}=\frac{\lambda}{2n}}.
$$

In air on axis this is $\lambda/2$ of mirror travel; bright-to-dark takes half that distance. The fringe-spacing view uses a 10 $\mu\mathrm m$ sweep from $-5$ to $+5\,\mu\mathrm m$, so its ideal count is $N=2n(10\,\mu\mathrm m)/\lambda$ (with consistent length units). A plate adds a fixed phase offset but does not change this displacement-per-fringe spacing.

For the separate wavelength-measurement mode, if $N$ central-fringe cycles are counted during one-way accumulated travel $s$ at view angle $\theta$,

$$
N=\frac{2s\cos\theta}{\lambda},\qquad
\lambda=\frac{2s\cos\theta}{N},\qquad
s=\frac{N\lambda}{2\cos\theta}.
$$

Wavelength recovery requires a zero-position reference, positive fringe count, and one-way motion. A reversal still contributes to accumulated absolute travel, but it makes that one-way wavelength estimate invalid.

## Intensity, visibility, and splitter balance

For two beams with mean intensity $\bar I$ and fringe visibility $V$, the standard interference law is

$$
I=\bar I\,[1+V\cos\phi].
$$

Normalized to the ideal full-contrast maximum $2\bar I$, this gives

$$
\frac{I}{I_{\max,\mathrm{ideal}}}=\frac{1+V\cos\phi}{2}.
$$

For perfect overlap, $V=1$, this reduces to $\cos^2(\phi/2)=\cos^2(\pi\Delta/\lambda)$. At zero visibility the ideal model is uniform at one-half of the full-contrast maximum.

The application rescales every **positive** effective visibility to a unit peak, using $(1+V\cos\phi)/(1+V)$; its explicit $V=0$ case instead returns $0.5$. This is a display convention, not the usual fixed-mean normalization, and it is discontinuous as $V$ approaches zero from above. The app's hard coherence cutoff sets $V=0$ at and beyond $|\Delta|=L_c$; it does not model a gradual coherence envelope.

If $r$ is the reflected power fraction of an ideal symmetric splitter, the peak brightness relative to incident intensity $I_0$ is

$$
\frac{I_{\mathrm{peak}}}{I_0}=4r(1-r).
$$

The splitter ratio changes physical peak brightness, not the app's normalized fringe shape. The arm-overlap factor is independent of that ratio.

## Mirror tilt and fringe shape

A small relative angle $\gamma$ between the recombining plane waves creates a transverse phase gradient. Along a coordinate $x$,

$$
\phi(x)=\phi_0+\frac{2\pi}{\lambda}x\sin\gamma,
\qquad p=\frac{\lambda}{\sin\gamma}\approx\frac{\lambda}{\gamma},
$$

where $p$ is the spacing between adjacent straight fringes and the small-angle approximation uses $\gamma$ in radians. A small mirror tilt changes the reflected beam direction by about twice the mechanical tilt. The application's tilt control is a qualitative sampled-field visualization, not a calibrated ray trace for measuring $p$ from the slider.

## Worked check and limits

At normal view, if $s=1.25\,\mu\mathrm m$ and $N=5$, then

$$
\lambda=\frac{2(1.25\,\mu\mathrm m)}{5}=0.50\,\mu\mathrm m=500\,\mathrm{nm}.
$$

The wavelength-counter relation is an air-path model. The legacy displacement view separately permits an arm index and plate term. Intensity is even in $d$, so the intensity signal alone cannot determine motion direction. The coherence rule is a hard threshold, not a gradual source-coherence envelope.

Implementation: `src/core/WaveExperiments.cpp`.
