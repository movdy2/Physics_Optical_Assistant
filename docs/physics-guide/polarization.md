# Polarization: Malus's law and Brewster angle

## Linear polarization and a polarizer

A linear polarizer transmits the electric-field component parallel to its transmission axis. If linearly polarized incident light makes angle $\theta$ with an ideal analyzer axis, the transmitted field amplitude is multiplied by $\cos\theta$. Intensity is proportional to squared field amplitude, giving Malus's law:

$$
\boxed{I=I_0\cos^2\theta}.
$$

In the two-polarizer relation, $I_0$ is the intensity arriving at the analyzer. In the three-polarizer page, that role is played by $I_1$, the intensity after the middle polarizer. For initially unpolarized light incident on an ideal first polarizer, the transmitted intensity after that first polarizer is $I_{\rm in}/2$; subsequent polarizers use each output as the next input.

## Three polarizers

The Malus page uses a first polarizer with axis $0^\circ$, a middle polarizer at $\theta_2$, and an analyzer at $\theta$. The middle polarizer transmits a factor $\cos^2\theta_2$; the analyzer sees relative angle $\theta-\theta_2$. With $I_0$ just after the first polarizer and $I_1$ just after the middle one,

$$
\boxed{I_1=I_0\cos^2\theta_2,\qquad I_{\rm out}=I_1\cos^2(\theta-\theta_2)}.
$$

For unpolarized input $I_0=I_{\rm in}/2$; for already aligned polarized input $I_0=I_{\rm in}$. When the first and final axes are crossed ($\theta=90^\circ$), a middle axis at $45^\circ$ allows transmission: each stage projects the remaining field onto a new axis.

## Brewster angle

At a dielectric boundary, s-polarized and p-polarized light reflect differently. With light incident from index $n_1$ into $n_2$, the Brewster condition for a non-magnetic transparent interface is

$$
\boxed{\tan\theta_B=\frac{n_2}{n_1}}.
$$

At $\theta_B$, the reflected p-polarized component vanishes in the ideal Fresnel model. The reflected and refracted rays are perpendicular at this condition, so $\theta_B+\theta_t=90^\circ$. The s-polarized component generally remains reflected. If $n_1=n_2$, there is no optical boundary and no unique Brewster angle.

For incidence and refraction angles $\theta_i,\theta_t$, the lossless-interface reflectances are

$$
R_s=\left[\frac{\sin(\theta_i-\theta_t)}{\sin(\theta_i+\theta_t)}\right]^2,
\qquad
R_p=\left[\frac{\tan(\theta_i-\theta_t)}{\tan(\theta_i+\theta_t)}\right]^2.
$$

The dedicated Brewster page varies the ray incidence separately from the material-pair reference angle; the chart marks $\theta_B$ while showing $R_s$ and $R_p$ at the selected incidence.

## Worked checks and limits

At $\theta=60^\circ$, an ideal analyzer transmits $I_0\cos^2 60^\circ=I_0/4$. For air to glass with $n_1=1$ and $n_2=1.5$, $\theta_B=\tan^{-1}(1.5)\approx56.31^\circ$.

The model assumes ideal polarizers and transparent, non-magnetic media. It does not model finite extinction, absorption, roughness, or wavelength-dependent indices. Angles are entered in degrees and measured from the stated axis or interface normal.

Implementation: `src/core/WaveExperiments.cpp`, `src/core/PhysicsCalculator.cpp`.
