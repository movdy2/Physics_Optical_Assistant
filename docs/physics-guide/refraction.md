# Refraction and total internal reflection

## Physical picture

Light crosses a boundary between two transparent media. The refractive index is $n=c/v$, where $c$ is the vacuum speed of light and $v$ is the phase velocity in the medium; therefore the wavelength in a medium is $\lambda=\lambda_0/n$. The frequency stays fixed at the boundary, but the phase velocity changes. Since the wave number is proportional to $n$, phase matching along the boundary changes the direction of the transmitted ray.

## Symbols and units

| Symbol | Meaning |
|---|---|
| $n_1,n_2$ | Dimensionless refractive indices of incident and transmitted media |
| $\theta_1,\theta_2$ | Incident and refracted angles, measured from the surface normal |
| $\theta_c$ | Critical angle in medium 1 |
| $R_s,R_p$ | Reflected intensity fractions for s- and p-polarized light |

The experiment accepts positive indices and an incident angle from $0^\circ$ up to, but not including, $90^\circ$.

## Snell's law

The wave-vector component parallel to a flat interface is conserved:

$$
k_1\sin\theta_1=k_2\sin\theta_2.
$$

Because $k=2\pi n/\lambda_0$ for vacuum wavelength $\lambda_0$, the common factor cancels:

$$
\boxed{n_1\sin\theta_1=n_2\sin\theta_2},\qquad
\theta_2=\sin^{-1}\!\left(\frac{n_1}{n_2}\sin\theta_1\right).
$$

The reflected ray obeys $\theta_r=\theta_1$. If $n_2>n_1$, the transmitted ray bends toward the normal; if $n_2<n_1$, it bends away from it. Frequency does not change at the boundary.

## Critical angle and total internal reflection

A critical angle exists only when light travels from higher to lower index, $n_1>n_2$. At the limiting condition the refracted ray is parallel to the interface, so $\theta_2=90^\circ$:

$$
\boxed{\theta_c=\sin^{-1}\!\left(\frac{n_2}{n_1}\right)}.
$$

For $\theta_1>\theta_c$, the argument of the inverse sine for $\theta_2$ exceeds one. There is no propagating transmitted ray: the physical outcome is total internal reflection (TIR), not a complex-valued angle. At exactly $\theta_c$, the ray grazes the boundary; it is the threshold between transmission and TIR.

## Fresnel reflectance

At an ideal, lossless dielectric interface, reflection depends on polarization. For angles away from the special normal-incidence limit, the intensity reflectances are

$$
R_s=\left[\frac{\sin(\theta_1-\theta_2)}{\sin(\theta_1+\theta_2)}\right]^2,
\qquad
R_p=\left[\frac{\tan(\theta_1-\theta_2)}{\tan(\theta_1+\theta_2)}\right]^2.
$$

For unpolarized light the simulator reports their average:

$$
R=\frac{R_s+R_p}{2}.
$$

At normal incidence both polarizations have the same limit,

$$
R=\left(\frac{n_1-n_2}{n_1+n_2}\right)^2.
$$

Under TIR, all incident power is reflected in this ideal model, so $R_s=R_p=R=1$; the evanescent field at the boundary is not a transmitted far-field ray.

## Worked check

For air-to-glass, $n_1=1.00$, $n_2=1.50$, and $\theta_1=30^\circ$:

$$
\sin\theta_2=\frac{1}{1.5}\sin30^\circ=\frac13,
\qquad \theta_2\approx19.47^\circ.
$$

For glass-to-air, $\theta_c=\sin^{-1}(1/1.5)\approx41.81^\circ$. An incident angle of $50^\circ$ therefore gives TIR.

## Assumptions and implementation note

The ray model assumes a flat interface and homogeneous isotropic media. Fresnel formulas assume transparent, non-magnetic media and do not model absorption or coatings. In the application, the refraction report also presents a comparison angle for TIR; TIR itself is a valid physical outcome even though $\theta_2$ is undefined.

Implementation: `src/core/ExperimentReports.cpp`, `src/core/PhysicsCalculator.cpp`.
