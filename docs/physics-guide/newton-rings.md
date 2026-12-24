# Newton's rings

## Thin-film geometry

A plano-convex lens rests on a flat plate and encloses a thin film. Near the optical axis, the curved surface is approximated by a parabola. If the lens radius of curvature is $R$ and the central film thickness is $t_0$, the film thickness at radial distance $r$ is

$$
\boxed{t(r)=t_0+\frac{r^2}{2R}}.
$$

This relation follows from the sag of a spherical surface for $r\ll R$. The app assumes normal incidence and uses vacuum wavelength $\lambda$ and film index $n$.

## Dark-ring conditions

For the reflected-light geometry there is one net phase reversal. Reflected dark rings satisfy

$$
2nt=m\lambda,
\qquad m=0,1,2,\ldots
$$

For transmitted dark rings the condition shifts by half an order:

$$
2nt=\left(m+\frac12\right)\lambda.
$$

Define an effective order

$$
m'=\begin{cases}
m,&\text{reflected dark rings},\\
m+\tfrac12,&\text{transmitted dark rings}.
\end{cases}
$$

At a selected dark ring, $t=m'\lambda/(2n)$. Substituting the thickness profile and solving for radius gives

$$
\boxed{r^2=R\left(\frac{m'\lambda}{n}-2t_0\right)}.
$$

The square-root argument must be non-negative. The ring exists only if

$$
t_0\le\frac{m'\lambda}{2n}.
$$

A nonzero central gap shifts the pattern outward and can eliminate low-order rings. At equality the selected dark ring has radius zero.

## Central contact and the order-squared relation

For contact, $t_0=0$. In reflected light, $m'=m$, so

$$
r_m^2=\frac{m\lambda R}{n}.
$$

Thus a graph of $r_m^2$ against order $m$ is linear with slope $\lambda R/n$. In transmitted light, $m'=m+\tfrac12$; it is a half-order progression rather than the same integer sequence.

## Worked check and limits

For reflected light with $m=1$, $\lambda=500\,\mathrm{nm}$, $R=1\,\mathrm m$, $n=1$, and $t_0=0$,

$$
r_1=\sqrt{(1)(500\times10^{-9})}\,\mathrm m
\approx0.707\,\mathrm{mm}.
$$

The parabolic thickness relation assumes $r\ll R$. The application pauses if its computed radius exceeds $R$; that guard is not a precision guarantee for every value between zero and $R$. It also pauses rather than clamping a physically negative radicand to zero. The central-gap control changes the calculated radii, chart orders, and lens/plate drawing together.

The canvas also paints a slow specular glint over the fringe field while the page is visible. It is a presentation-only overlay; it does not modify the calculated intensity, selected-ring radius, report, or chart.

Implementation: `src/core/WaveExperiments.cpp`, `src/ui/ModelExperimentPages.cpp`, `src/ui/OpticsCanvases.cpp`.
