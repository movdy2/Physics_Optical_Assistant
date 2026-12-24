# Thin-film interference and colour

## Geometry and optical path difference

A ray reflects from the top and bottom of a film of thickness $t$ and refractive index $n$. The refracted angle in the film is found from Snell's law:

$$
n_0\sin\theta_0=n\sin\theta_t,
\qquad \theta_t=\sin^{-1}\!\left(\frac{n_0}{n}\sin\theta_0\right).
$$

The extra round-trip optical path projected along the propagation direction is

$$
\boxed{\mathrm{OPD}=2nt\cos\theta_t}.
$$

The vacuum wavelength $\lambda$ determines phase difference

$$
\phi=\frac{2\pi\,\mathrm{OPD}}{\lambda}
=\frac{4\pi nt\cos\theta_t}{\lambda}.
$$

The screen model assumes incident air ($n_0=1$), although the lower-level reflectance helper accepts a separate incident index.

## Reflection phase reversals

A reflected electric field changes phase by $\pi$ when it reflects toward a higher refractive index. Let the incident, film, and substrate indices be $n_0,n,n_2$. The top reflection reverses when $n>n_0$; the bottom reflection reverses when $n_2>n$. Only the parity of the two reversals matters: one net reversal selects the sine-squared branch, while zero or two reversals select the cosine-squared branch.

For the equal-amplitude two-reflected-ray approximation,

$$
\frac{I_r}{I_{r,\max}}=
\begin{cases}
\sin^2\!\left(\dfrac{2\pi nt\cos\theta_t}{\lambda}\right), & \text{one net }\pi\text{ reversal},\\[6pt]
\cos^2\!\left(\dfrac{2\pi nt\cos\theta_t}{\lambda}\right), & \text{zero or two reversals}.
\end{cases}
$$

Thus for one net reversal, reflected bright conditions occur at $\mathrm{OPD}=(q+\tfrac12)\lambda$ and dark conditions at $q\lambda$. With zero or two reversals, those conditions swap. Here $q=0,1,2,\ldots$; at zero thickness the film boundary itself is a limiting case.

## Transmission and film colour

In the application's equal-amplitude two-beam approximation, normalized transmission is set to the complement,

$$
\frac{I_t}{I_{t,\max}}=1-\frac{I_r}{I_{r,\max}}.
$$

This complement is a normalized model, not a complete energy balance for arbitrary interfaces. A full thin-film calculation would include Fresnel amplitude coefficients, multiple internal reflections, absorption, and possibly layer stacks.

For colour mode the code evaluates the film reflectance over wavelength and converts the sampled spectrum to an approximate CIE display colour. A broad spectrum with no clearly dominant reflected wavelength is labelled grey/neutral rather than assigned an arbitrary single wavelength.

## Worked check and limits

At normal incidence with $n=1.5$ and $t=100\,\mathrm{nm}$,

$$
\mathrm{OPD}=2nt=300\,\mathrm{nm}.
$$

For $\lambda=600\,\mathrm{nm}$, the phase argument in the sine/cosine intensity is $2\pi nt/\lambda=\pi/2$; which branch gives a bright reflection depends on the net phase reversal.

The reported reflectance is idealized: it assumes coherent light, equal beam amplitudes, a single film, and no absorption. The report uses air as the incident medium and a user-selected substrate index. Its colour swatch is a CIE-based visualization under a flat illuminant, not a measured soap-film spectrum.

Implementation: `src/core/WaveExperiments.cpp`, `src/core/Spectrum.cpp`.
