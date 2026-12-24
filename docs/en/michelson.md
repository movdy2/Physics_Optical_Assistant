---
layout: guide
lang: en
direction: ltr
title: "Michelson interferometry"
nav_label: "Navigation"
home_label: "Home"
other_lang: ar
other_label: "العربية"
other_url: /ar/michelson.html
eyebrow: "EXPERIMENT GUIDE"
footer: "Optics guides"
---
# Michelson Interferometer: Precision Wave Interference and Measurement

A Michelson interferometer divides coherent light into two arms, reflects the beams back, and recombines them. A tiny mirror movement changes the round-trip optical path difference (OPD), shifting the interference pattern. The same effect makes the instrument useful for precision displacement measurements and wavelength comparisons.

This guide explains the physical relations and the corresponding simulator controls. The schematic is not to scale, and the circular field is a visualization rather than a calibrated detector image.

## 1. Apparatus and optical path difference

The virtual bench contains a source (**S**), a beam splitter (**BS**), two mirrors (**M1** and **M2**), a compensating plate (**CP**) and a detector. The beam splitter sends light down both arms; the returning beams recombine at the splitter and produce an intensity that depends on their relative phase. A compensating plate is used in a real instrument to balance the glass traversed in the two arms.

Let \(d\) be the **signed physical displacement** of the moving mirror from the equal-path reference, \(\lambda\) the wavelength, and \(\theta\) the viewing angle measured from the optical axis. In the air-path measurement mode,

$$
\Delta = 2d\cos\theta,
\qquad
\Delta=2d\quad\text{on axis }(\theta=0).
$$

The factor of two appears because the beam travels to the mirror and back. The phase difference is

$$
\phi = \frac{2\pi\Delta}{\lambda}.
$$

The displayed phase is wrapped into the range \(0^\circ\) to \(360^\circ\); the underlying phase can contain many complete cycles. A positive or negative \(d\) changes the phase in opposite directions, although the ideal intensity pattern alone cannot tell which direction the mirror moved.

In the separate arm-medium view, the simulator uses the round-trip path change

$$
\Delta_{\mathrm{arm}}=2n\,\Delta x,
$$

where \(n\) is the arm's refractive index and \(\Delta x\) is the mirror displacement in that view. An optional plate adds

$$
\Delta_{\mathrm{plate}}=2(n_p-1)t,
$$

with plate index \(n_p\) and thickness \(t\). These medium and plate terms belong to the arm-medium model; the wavelength-measurement mode uses the air-path relation above.

## 2. Bright and dark fringes

The relative phase determines whether the returning fields reinforce or cancel. For ideal, fully coherent overlap, the normalized intensity is

$$
\frac{I}{I_{\max}}
=\cos^2\!\left(\frac{\phi}{2}\right)
=\cos^2\!\left(\frac{\pi\Delta}{\lambda}\right).
$$

Constructive maxima occur at \(\Delta=m\lambda\), and destructive minima at \(\Delta=(m+\tfrac12)\lambda\), where \(m\) is an integer. At normal incidence in air, one bright-to-bright cycle takes \(\lambda/2\) of mirror travel; moving from a bright fringe to the next dark fringe takes \(\lambda/4\).

For two arms with finite overlap visibility \(V\), a normalized model is

$$
\frac{I}{I_{\max}}=\frac{1+V\cos\phi}{1+V}.
$$

At \(V=1\) this reduces to the ideal expression. Lower visibility reduces contrast; the simulator's page currently uses full arm-overlap visibility.

The reflected power fraction \(r\) of an ideal symmetric beam splitter affects the peak brightness relative to incident intensity \(I_0\):

$$
\frac{I_{\mathrm{peak}}}{I_0}=4r(1-r).
$$

Changing the splitter ratio therefore changes peak brightness, not the normalized fringe shape. For example, a 60:40 split gives \(I_{\mathrm{peak}}/I_0=0.96\).

## 3. Circular fringe patterns

When the mirrors are parallel, the path difference varies with viewing angle. In the air-path geometry,

$$
\Delta(\theta)=2d\cos\theta.
$$

Points at the same angle have the same phase, so equal-inclination fringes appear as concentric rings in a circular field. Bright and dark rings alternate as the optical path difference crosses successive constructive and destructive conditions. Tilting a mirror adds a directional phase change across the field and can make the pattern depart from perfect circles.

The simulator's lower panel now shows a larger circular field sampled from the same Michelson display data as the bench inset. In **Laser wavelength** mode, the field uses the angle-dependent air-path relation. In the other bench views it is an explanatory schematic: its pixel radius is not a calibrated aperture angle or a physical ring-spacing measurement. The colors indicate the selected wavelength; they do not represent a full white-light spectrum.

## 4. Coherence and the white-light preset

Coherence describes how reliably the phase relationship between the two returning beams is maintained. A narrow-line laser can produce clear fringes over a large path difference. Broadband white light has a much shorter coherence length, so visible fringes are confined to a region close to equal optical paths.

The simulator represents this behavior with a coherence-length input \(L_c\):

- \(L_c=0\) means infinite coherence in the model (no cutoff).
- For finite \(L_c\), when \(|\Delta|\ge L_c\), the model applies a hard cutoff: normalized intensity becomes \(0.5\) and the status reports **Low coherence**.
- This is a simplified threshold, not a gradual coherence envelope or a spectral calculation.

The **White light · 550 nm** preset uses 550 nm as a representative wavelength and sets \(L_c=1.5\,\mu\mathrm{m}\). It illustrates the short-coherence idea, but it does not combine many wavelengths into a broadband color pattern. At equal path, the beams remain within the preset coherence range; moving far enough that \(|\Delta|\) reaches the cutoff makes the simulated fringes unresolved.

## 5. Using the simulator

### Position, wavelength and travel

The coarse mirror control covers \(-5{,}000\) to \(+5{,}000\) nm. Its arrow-key step is 10 nm (Shift+arrow: 100 nm). A fine trim adds \(-100\) to \(+100\) nm in 0.1 nm steps, giving a combined stage range of \(\pm5.1\,\mu\mathrm{m}\). The wavelength slider covers 400.0–700.0 nm in 0.1 nm steps; type a value or choose a preset for wavelengths outside that range.

The **M2 drive** selector offers manual and piezo-style views. In **Laser wavelength** mode the virtual geometry instead makes M1 the movable mirror. The arm lengths in the drawing are decorative and do not set the calculated path difference.

### Counting fringes and solving for a measurement

Choose a measurement preset to establish a reference position. The travel counter adds the absolute distance moved since that reference, so motion in either direction increases the total travel \(s\). Enter the observed number \(N\) of central bright-to-bright (or dark-to-dark) cycles, then choose what to solve for:

$$
N=\frac{2s\cos\theta}{\lambda},
\qquad
\lambda=\frac{2s\cos\theta}{N},
\qquad
s=\frac{N\lambda}{2\cos\theta}.
$$

Recovering an unknown wavelength is deliberately more restrictive than the other two calculations: start from the zero-reference **Measure λ** preset, move in one direction only, and enter \(N>0\). A reversal makes wavelength recovery invalid because intensity by itself does not record direction. The fringe counter retains fractional cycles; use the number actually observed rather than rounding to a whole fringe.

### Source and measurement presets

| Preset | Wavelength and starting position | What it demonstrates |
|---|---|---|
| **He–Ne · 632.8 nm** | 632.8 nm; zero position; no coherence cutoff | A common red-laser reference with high modeled coherence. |
| **Sodium · 589.0 nm** | 589.0 nm; starts at +0.500 µm; \(L_c=300\,\mu\mathrm{m}\) | A yellow source and a finite, comparatively long coherence length. |
| **White light · 550 nm** | 550.0 nm; zero position; \(L_c=1.5\,\mu\mathrm{m}\) | A representative wavelength with a short-coherence cutoff. |
| **Measure λ · 500 nm** | 500.0 nm; zero reference; one-way wavelength solve | A ready-to-use starting point for inferring \(\lambda\) from travel and counted fringes. |
| **Measure travel · 632.8 nm** | 632.8 nm; starts at +1.550 µm | Solving for travel from a nonzero preset reference. |
| **LIGO Concept · 1064 nm** | 1064.0 nm; starts at +0.200 µm | An infrared wavelength outside the visible slider range; a conceptual laser-interferometer example. |

Each preset resets the travel counter at its stated starting position. For example, the **Measure travel** preset begins at +1.550 µm, so the counter reads zero until the mirror is moved from there.

### Other controls

- **Arm medium, \(n\):** selects a material or a custom refractive index from 1.000 to 2.500 in the arm-medium view.
- **Beam-splitter power ratio, \(r:T\):** adjusts the reflected fraction from 10% to 90%; the readout shows the corresponding ideal peak brightness.
- **Viewing angle, \(\theta\):** available in wavelength mode and used in the \(\cos\theta\) factor.
- **Mirror tilt:** in the legacy bench view, changes the illustrative field from circular toward a directional pattern.
- **Plate thickness, \(t\), and plate index, \(n_p\):** add the modeled glass-plate path term.
- **Coherence length, \(L_c\):** applies the hard cutoff described above.

## 6. Worked examples

### A. Read the phase and intensity

For \(d=0.750\,\mu\mathrm{m}\), \(\lambda=632.8\,\mathrm{nm}\), and on-axis viewing,

$$
\Delta=2d=1.500\,\mu\mathrm{m},
\qquad
N=\frac{\Delta}{\lambda}=2.3704\text{ cycles}.
$$

The wrapped phase is about \(133.35^\circ\), and the ideal normalized intensity is

$$
\frac{I}{I_{\max}}=\cos^2\!\left(\pi\frac{1500}{632.8}\right)\approx0.1568.
$$

### B. Infer wavelength from measured fringes

Suppose the mirror moves one way from zero by \(s=1.25\,\mu\mathrm{m}\) while \(N=5\) central cycles pass. At normal incidence,

$$
\lambda=\frac{2s}{N}
=\frac{2(1.25\,\mu\mathrm{m})}{5}
=0.500\,\mu\mathrm{m}=500\,\mathrm{nm}.
$$

### C. Include the viewing angle

For \(s=1.00\,\mu\mathrm{m}\), \(\theta=30^\circ\), and \(\lambda=589\,\mathrm{nm}\),

$$
N=\frac{2(1000\,\mathrm{nm})\cos30^\circ}{589\,\mathrm{nm}}\approx2.94\text{ cycles}.
$$

At an angle, each mirror travel produces a smaller path change than it does on axis.

### D. Check the coherence boundary

With \(d=0.750\,\mu\mathrm{m}\), the on-axis path difference is \(1.500\,\mu\mathrm{m}\). Setting \(L_c=1.500\,\mu\mathrm{m}\) places the model exactly at its cutoff: the normalized intensity is 0.5 and the status changes to **Low coherence**.

## 7. Applications

Michelson interferometers and related optical-path designs are used to compare wavelengths, measure small displacements, test optical surfaces, and infer changes in refractive index or path length. Their sensitivity comes from the round trip: a mirror shift \(d\) changes the on-axis optical path by \(2d\), so a fraction of a wavelength can produce a measurable phase shift.

Large laser interferometers use the same principle to measure extremely small changes in arm length. The simulator's **LIGO Concept** preset only illustrates the 1064 nm wavelength and a virtual Michelson layout; it is not a model of a gravitational-wave detector's long arms, optical cavities, suspension system, noise sources or signal processing.

## 8. Assumptions and limits

- The core relations assume stable, coherent beams and ideal recombination; the basic intensity relation uses equal arm amplitudes and full visibility.
- The wavelength/count/travel calculation assumes the air-path model. A separate view includes a refractive index and an optional plate contribution; the simulator is not a complete dispersive-material model.
- The coherence treatment is a hard threshold. It does not simulate a source spectrum, a gradual coherence envelope, detector noise, polarization or a time-varying phase.
- The circular field is qualitative and not spatially calibrated. The diagram's arm lengths and detector dimensions are not to scale.
- Intensity is periodic in phase and symmetric under reversing the sign of the path difference. It cannot reveal absolute fringe order or mirror-motion direction without the travel counter and a known reference.
- The wavelength slider covers the visible range, but typed values and presets may go beyond it. The 1064 nm preset is infrared and is shown as a conceptual case.

## 9. Frequently asked questions

**Why does one fringe correspond to half a wavelength of mirror travel?**  Moving a mirror by \(\lambda/2\) changes the round-trip path by \(\lambda\), which advances the phase by one full cycle.

**Can the bright and dark intensities be exactly maximum and zero?**  In the ideal equal-amplitude, fully coherent model, yes. A real imbalance, imperfect overlap or finite coherence reduces fringe contrast; the simulator's splitter control separately changes peak brightness.

**Why can't the intensity tell me whether the mirror moved forward or backward?**  The ideal intensity depends on a cosine squared and repeats with phase. Use the signed position and accumulated-travel counter to keep track of motion; wavelength recovery also requires a one-way run from zero.

**Why do white-light fringes disappear quickly away from equal path?**  A broadband source has a short coherence length. Once the OPD exceeds that length, its wavelength components no longer maintain one stable relative phase. The preset approximates this with a single representative wavelength and a hard cutoff.

**Does the circular display give a physical ring radius?**  No. It visualizes the sampled interference field, but the field's pixel coordinates are not calibrated to an aperture angle or detector distance.

## 10. Suggested activities

1. **Count one fringe.** Select He–Ne, keep the view on axis and move the mirror by approximately 316.4 nm (\(\lambda/2\) of mirror travel). Compare the expected bright-to-bright cycle with the live phase and fringe readouts.
2. **Compare incidence angles.** In wavelength mode, set \(\theta=0^\circ\) and then \(30^\circ\). For the same travel and wavelength, compare the predicted fringe count through the \(\cos\theta\) factor.
3. **Explore contrast and brightness separately.** Change the beam-splitter ratio from 50:50 to 60:40. Confirm that peak brightness changes to 0.96 while the normalized fringe shape is unchanged.
4. **Find the coherence threshold.** Use the White light preset and increase mirror displacement until \(|\Delta|\) reaches \(1.5\,\mu\mathrm{m}\). Observe the low-coherence status and the unresolved field.
5. **Try a reversal.** Begin a wavelength measurement, move the mirror, reverse direction, and note that the travel counter continues to accumulate while the wavelength solve is rejected.

## 11. Practice problems

Use the ideal air-path model unless a problem states otherwise. Try the questions first, then check the answers below.

1. At normal incidence, a mirror moves one way by \(2.00\,\mu\mathrm{m}\) at \(\lambda=500\,\mathrm{nm}\). How many bright-to-bright cycles pass?
2. At normal incidence, 12.0 fringes pass while a mirror moves \(3.00\,\mu\mathrm{m}\). What wavelength does this imply?
3. If the path difference is \(\Delta=\lambda/4\), what are the phase difference and normalized intensity?
4. For \(r=0.70\), what fraction of the incident intensity is the ideal constructive peak?
5. At \(\theta=60^\circ\), \(\lambda=600\,\mathrm{nm}\), and \(N=4\), what one-way mirror travel is required?

### Answers

1. \(N=2s/\lambda=8.00\) cycles.
2. \(\lambda=2s/N=500\,\mathrm{nm}\).
3. \(\phi=\pi/2=90^\circ\) and \(I/I_{\max}=\cos^2(\pi/4)=0.5\).
4. \(I_{\mathrm{peak}}/I_0=4(0.70)(0.30)=0.84\).
5. \(s=N\lambda/(2\cos60^\circ)=2.40\,\mu\mathrm{m}\).

## Source

Implementation: `src/core/WaveExperiments.cpp`, `src/ui/ModelExperimentPages.cpp`, and `src/ui/OpticsCanvases.cpp`.
