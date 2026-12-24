# Prisms and dispersion

## Geometry and symbols

A ray enters a prism of apex angle $A$, refracts at the first face, travels inside the prism, and exits at the second face. Angles of incidence and emergence are measured from the appropriate surface normals.

| Symbol | Meaning |
|---|---|
| $n_p,n_m$ | Prism and surrounding-medium refractive indices |
| $n_r=n_p/n_m$ | Relative index of prism to surrounding medium |
| $A$ | Prism apex angle |
| $i_1,i_2$ | External incidence and emergence angles |
| $r_1,r_2$ | Internal angles at the two faces |
| $\delta$ | Total deviation of the ray |

## Two applications of Snell's law

At the entrance face,

$$
n_m\sin i_1=n_p\sin r_1.
$$

The internal angles add to the apex angle, $r_1+r_2=A$. At the exit face,

$$
n_p\sin r_2=n_m\sin i_2.
$$

The deviation is the total turn from the incoming direction to the outgoing direction:

$$
\boxed{\delta=i_1+i_2-A}.
$$

The ray can emerge only if both Snell steps have real solutions and the refracted ray reaches the second face. An entry or exit total-internal-reflection condition means there is no emergent ray for that geometry.

## Minimum deviation

For a symmetric path at minimum deviation, $i_1=i_2=i$ and $r_1=r_2=A/2$. Snell's law then gives

$$
\sin i=n_r\sin\frac A2.
$$

Since $\delta_{\min}=2i-A$,

$$
\boxed{\delta_{\min}=2\sin^{-1}\!\left(n_r\sin\frac A2\right)-A}
\quad\left(n_r=\frac{n_p}{n_m}\right).
$$

The inverse-sine argument must be no greater than one. A requested symmetric path that violates this condition is not a real emergent ray. Conversely, a measured minimum deviation can be used to infer relative index:

$$
 n_r=\frac{\sin[(A+\delta_{\min})/2]}{\sin(A/2)}.
$$

## Dispersion

A material's refractive index depends on wavelength. For the two-term Cauchy approximation,

$$
n(\lambda)=A_C+\frac{B_C}{\lambda^2}.
$$

The coefficients must be paired with the wavelength unit used to define them. The application helper accepts wavelength in nanometres and converts internally to micrometres for its stored material coefficients. The prism screen evaluates its selected material at the current wavelength; the mode labeled **White light** samples several visible wavelengths and traces separate rays. A lower wavelength commonly has a larger index for normal dispersion, so blue light is deviated more than red light. Calculate starts moving highlights along the incoming, in-prism, and emergent paths; Stop freezes them, and Reset clears them. Dragging the incident ray continues to update its angle while stopped. This is visual motion feedback and does not change the instantaneous ray calculation or exported data.

## Worked check

In air, let $n_r=1.50$ and $A=60^\circ$. Then

$$
\delta_{\min}=2\sin^{-1}(1.5\sin30^\circ)-60^\circ
=2\sin^{-1}(0.75)-60^\circ\approx37.18^\circ.
$$

## Assumptions and limits

The minimum-deviation equation describes symmetric passage only. The ray trace uses geometrical optics and homogeneous indices; real dispersion also depends on material absorption, temperature, and wavelength range. The screen's colour fan is a visualization, not a full spectral radiometry model.

Implementation: `src/core/PhysicsCalculator.cpp`, `src/core/ExperimentReports.cpp`, `src/core/WaveExperiments.cpp`, `src/ui/ExperimentPages.cpp`.
