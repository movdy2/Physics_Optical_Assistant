# Diffraction grating and resolving power

## Groove geometry and symbols

A grating has equally spaced grooves. Let $d$ be the groove spacing, $N$ the line density in lines per centimetre, $\lambda$ the vacuum wavelength, $m$ the integer order, and $M$ the number of illuminated grooves. The symbols $N$ and $M$ are different physical quantities.

$$
\boxed{d=\frac{0.01}{N}\ \mathrm m}\qquad(N\text{ in lines/cm}).
$$

## Grating equation

Adjacent grooves emit waves with a path difference determined by the incident and diffracted directions. The application uses this sign convention for incidence angle $\theta_i$ and outgoing angle $\theta$:

$$
\boxed{d(\sin\theta+\sin\theta_i)=m\lambda}.
$$

At normal incidence, $\theta_i=0$ and the familiar equation is $d\sin\theta=m\lambda$. For a real outgoing order,

$$
\left|\frac{m\lambda}{d}-\sin\theta_i\right|\le1.
$$

If the quantity inside the inverse sine lies outside $[-1,1]$, that selected order does not propagate. The sign of $\theta_i$ is part of the convention; do not substitute a textbook sign convention without transforming the angles consistently.

## Comparing two wavelengths

With the optional second wavelength $\lambda_2$, the same spacing and incidence angle apply to both colors, but the allowed integer set is evaluated separately:

$$
\mathcal{M}(\lambda_j)=\left\{m\in\mathbb{Z}:\left|\frac{m\lambda_j}{d}-\sin\theta_i\right|\le1\right\},\qquad j\in\{1,2\}.
$$

The diagram draws the two allowed-order fans in wavelength-derived colors and uses a dashed stroke for the second wavelength. A selected order may propagate for $\lambda_1$ but not for $\lambda_2$; that does not erase the valid $\lambda_1$ result or the other $\lambda_2$ orders that do propagate. The transmission view also samples both multi-groove intensity curves. On the resolution tab the second-wavelength comparison is hidden because that tab models Rayleigh resolving power for one selected wavelength.

## Multi-groove interference

For adjacent grooves, the phase difference is

$$
\phi=\frac{2\pi d}{\lambda}(\sin\theta+\sin\theta_i).
$$

The normalized intensity factor for $M$ equally illuminated coherent grooves is

$$
\boxed{\frac{I}{I_{\max}}=
\left[\frac{\sin(M\phi/2)}{M\sin(\phi/2)}\right]^2}.
$$

At a principal maximum, numerator and denominator approach zero together; the limiting normalized intensity is one. Increasing $M$ narrows the principal peaks and places subsidiary minima between them. If a finite groove width $a$ is included, the single-slit envelope multiplies this factor:

$$
I_{\mathrm{total}}\propto
\left(\frac{\sin\beta}{\beta}\right)^2
\left[\frac{\sin(M\phi/2)}{M\sin(\phi/2)}\right]^2,
\qquad \beta=\frac{\pi a\sin\theta}{\lambda}.
$$

## Resolving power and spectral range

For order $m\ge1$ and $M$ illuminated grooves, the Rayleigh resolving power is

$$
\boxed{\mathcal R=mM}.
$$

The smallest wavelength separation at wavelength $\lambda$ is

$$
\boxed{\delta\lambda=\frac{\lambda}{\mathcal R}=\frac{\lambda}{mM}}.
$$

The free spectral range—the interval before an adjacent order overlaps the same wavelength—is

$$
\boxed{\mathrm{FSR}=\frac{\lambda}{m}}.
$$

The instrument calls this resolving power $R$; this article uses $\mathcal R$ in prose to avoid confusing it with the lens radius symbol used in Newton's rings.

## Worked check and limits

For $N=5000\,\mathrm{lines/cm}$, $d=2\,\mu\mathrm m$. At normal incidence with $\lambda=500\,\mathrm{nm}$, first order gives $\sin\theta=0.25$, so $\theta\approx14.48^\circ$.

The model assumes a regular grating and coherent illumination. Its order enumeration is bounded to keep the calculation finite; an allowed integer order is still not a guarantee that a real grating's groove profile, coating, or finite beam produces the ideal intensity.

Implementation: `src/core/WaveExperiments.cpp`.
