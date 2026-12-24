# Single-slit diffraction

## From a continuous aperture to a diffraction pattern

In the Fraunhofer (far-field) approximation, contributions from different points across a slit add with a phase that changes linearly across the aperture. For slit width $a$, wavelength $\lambda$, and observation angle $\theta$, define

$$
\beta=\frac{\pi a\sin\theta}{\lambda}.
$$

Integrating the phase across the opening gives an amplitude proportional to $\sin\beta/\beta$. Since intensity is proportional to amplitude squared,

$$
\boxed{\frac{I(\theta)}{I_0}=\left(\frac{\sin\beta}{\beta}\right)^2}.
$$

At the centre, $\beta=0$ and the continuous limit is $I/I_0=1$; the apparent $0/0$ is not a physical singularity.

## Minima and central-lobe width

Dark minima occur when $\sin\beta=0$ but $\beta\ne0$:

$$
\beta=m\pi,\qquad \boxed{a\sin\theta_m=m\lambda},
\qquad m=\pm1,\pm2,\ldots
$$

The first minimum has $\sin\theta_1=\lambda/a$. A finite first minimum on the screen requires $\lambda/a<1$; at equality it lies at grazing incidence and has no finite screen coordinate.

At screen distance $L$, exact geometry gives

$$
y_m=L\tan\theta_m=L\tan\!\left[\sin^{-1}\!\left(\frac{m\lambda}{a}\right)\right].
$$

For small angles, $\tan\theta\approx\sin\theta\approx\theta$:

$$
y_m\approx\frac{mL\lambda}{a},
\qquad w=2L\tan\theta_1\approx\frac{2L\lambda}{a}.
$$

The factor of two in $w$ matters: $y_1$ is the distance from the centre to one first minimum, while $w$ is the full width of the central maximum.

## Side maxima

Apart from the central maximum, intensity extrema satisfy

$$
\tan\beta=\beta.
$$

The first nonzero solution is approximately $|\beta|=4.493$. Side maxima are much weaker than the central peak, so equal spacing of minima does not imply equal peak intensity.

## Worked check and limits

For $\lambda=500\,\mathrm{nm}$, $a=0.1\,\mathrm{mm}$, and $L=1\,\mathrm m$, the small-angle first minimum is

$$
y_1\approx\frac{(5\times10^{-7})(1)}{10^{-4}}=5\times10^{-3}\,\mathrm m=5\,\mathrm{mm}.
$$

The angular intensity is a far-field scalar diffraction model for an ideal uniformly illuminated slit. The application can also show an envelope formed by multiplying a two-slit cosine-squared fringe pattern by this single-slit $\mathrm{sinc}^2$ envelope; that is a separate combined model.

Implementation: `src/core/WaveExperiments.cpp`, `src/core/PhysicsCalculator.cpp`.
