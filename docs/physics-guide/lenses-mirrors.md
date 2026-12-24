# Lenses and mirrors

## Physical picture and sign convention

A thin lens or spherical mirror redirects paraxial rays so that an object point and an image point are related by a focal length. The same Gaussian imaging equation applies to a thin lens and a spherical mirror when each uses a consistent sign convention.

| Quantity | Application convention |
|---|---|
| $s$ | Real object in front of the lens/mirror: positive |
| $f$ | Converging lens or concave mirror: positive; diverging lens or convex mirror: negative |
| $s'$ | Real image: positive; virtual image: negative |
| $h,h'$ | Object and image heights; the sign of $h'$ identifies orientation |

The page uses centimetres for $f$, $s$, and $h$. Ratios and equations are unit-independent if all lengths use the same unit.

## Gaussian imaging equation

For a thin lens or paraxial spherical mirror,

$$
\boxed{\frac1f=\frac1s+\frac1{s'}}.
$$

Solving for the image distance gives

$$
s'=\frac{fs}{s-f}.
$$

The denominator shows the focal-plane singularity. When $s=f$, outgoing rays are parallel and the image is at infinity; a finite image distance is not defined. The application pauses this case rather than displaying an infinite distance as an ordinary number.

For a spherical mirror in the paraxial approximation, the focal length is approximately half the signed radius of curvature, $f\approx R/2$. The experiment screen takes $f$ directly; it does not infer it from a radius field.

## Magnification and image type

Similar triangles give transverse magnification

$$
\boxed{m=\frac{h'}h=-\frac{s'}s},\qquad h'=mh.
$$

The sign communicates orientation: $m<0$ is inverted and $m>0$ is upright. The magnitude $|m|$ is the image-to-object size ratio. With the sign convention above, $s'>0$ is a real image and $s'<0$ is virtual. Image type and orientation are related but are not the same property.

## Worked check

For a converging element with $f=10\,\mathrm{cm}$ and a real object at $s=30\,\mathrm{cm}$,

$$
s'=\frac{10\cdot30}{30-10}=15\,\mathrm{cm},
\qquad m=-\frac{15}{30}=-0.5.
$$

The image is real, inverted, and half the object's height.

## Assumptions and limits

The Gaussian equation is a paraxial, thin-element approximation; it neglects lens thickness, aberrations, diffraction, and off-axis effects. The application rejects non-finite or invalid inputs and treats the focal-plane limit separately. Its uncertainty display propagates the entered independent uncertainties in $f$, $s$, and, for height, $h$.

Implementation: `src/core/ExperimentReports.cpp`, `src/core/PhysicsCalculator.cpp`.
