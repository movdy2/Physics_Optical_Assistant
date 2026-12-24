# Thick lens, principal planes, and spherical aberration

## Sign convention and relative index

The model treats a lens with two spherical surfaces, finite centre thickness $t$, and surrounding medium index $n_0$. Light travels left to right. A surface radius is positive when its centre of curvature lies to the right (the surface is convex toward incoming light); a converging biconvex lens has $R_1>0$ and $R_2<0$.

The working index is relative to the surrounding medium:

$$
n_r=\frac{n}{n_0}.
$$

Radii, thickness, object distance, and aperture must all use one length unit. The application page uses centimetres; the power then has units of $\mathrm{cm}^{-1}$.

## Thick-lens power

The paraxial power of the first refracting surface is

$$
P_1=\frac{n_r-1}{R_1},
$$

and the second surface contributes

$$
P_2=\frac{1-n_r}{R_2}.
$$

Because the surfaces are separated by thickness $t$, their powers do not simply add. The equivalent power and focal length are

$$
\boxed{P=P_1+P_2-\frac{t}{n_r}P_1P_2},
\qquad
\boxed{f=\frac1P}.
$$

When $t=0$, this reduces to the thin-element sum $P_1+P_2$. If $P=0$, the two surface powers cancel and the model has no finite focal length.

## Principal planes and imaging

A thick lens's effective object and image distances are measured from principal planes, not directly from the vertices. Let $h_1$ be the signed shift from front vertex $V_1$ to front principal plane $H_1$, and $h_2$ the shift from rear vertex $V_2$ to rear principal plane $H_2$:

$$
h_1=-f\frac{(n_r-1)t}{n_rR_2},
\qquad
h_2=-f\frac{(n_r-1)t}{n_rR_1}.
$$

The UI's object-distance input is measured from $V_1$. The object distance used in the Gaussian equation is therefore

$$
d_o^{(H_1)}=d_o^{(V_1)}+h_1.
$$

The image distance is measured from $H_2$:

$$
\frac1f=\frac1{d_o^{(H_1)}}+\frac1{d_i^{(H_2)}},
\qquad
m=-\frac{d_i^{(H_2)}}{d_o^{(H_1)}}.
$$

The vertex-to-focus distances are $F_1=h_1-f$ and $F_2=h_2+f$; the back focal length is $F_2$. If the principal-plane object distance equals $f$, the image is at infinity.

## Third-order spherical aberration

A finite aperture admits marginal rays as well as paraxial rays. Their focal positions differ. For aperture diameter $D$, the model uses aperture radius $h=D/2$ and a third-order approximation for an object at infinity with the stop at the lens. The two surface contributions used in the code are

$$
\Delta_1=-\frac{h^2(n_r-1)}{2n_rR_1},
\qquad
\Delta_2=\frac{h^2(n_r-1)}{2R_2},
\qquad
\Delta_{\rm SA}=\Delta_1+\Delta_2.
$$

The sign indicates whether marginal rays focus in front of or behind the paraxial focus under the code's convention. The model also derives an approximate transverse blur from the longitudinal shift and the f-number. This is not a general ray trace and does not calculate coma, astigmatism, or field curvature.

## Chromatic focal shift

The spectrum view selects a catalogue Cauchy curve,

$$
n(\lambda)=A_C+\frac{B_C}{\lambda^2},
$$

and recomputes the lens power at representative wavelengths. The helper accepts nanometres and converts to micrometres for the stored coefficients. This one-element model illustrates chromatic focal shift; it is not an achromat design.

## Worked check and limits

For $n_r=1.5$, $R_1=10\,\mathrm{cm}$, $R_2=-10\,\mathrm{cm}$, and $t=0$,

$$
P_1=0.05\,\mathrm{cm}^{-1},\quad P_2=0.05\,\mathrm{cm}^{-1},\quad
P=0.10\,\mathrm{cm}^{-1},\quad f=10\,\mathrm{cm}.
$$

The power, principal-plane imaging, and aberration are paraxial/third-order models. Inputs must be finite; indices positive; thickness non-negative; aperture and object distance positive; and surface radii nonzero. A lens in a surrounding medium is handled through $n_r$, not by substituting the absolute glass index into the air-only form.

Implementation: `src/core/ThickLens.cpp`, `src/core/ExperimentReports.cpp`, `src/ui/ThickLensPage.cpp`.
