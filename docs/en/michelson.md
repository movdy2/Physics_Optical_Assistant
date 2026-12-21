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
# Michelson interferometry

> Draft learning guide. Independent scientific review is pending.

## Principle and sign convention

A Michelson interferometer splits one beam into two arms and recombines the returning beams. Moving one mirror by a signed amount \(d\) changes the round-trip optical path difference. In air, for a viewing angle \(\theta\) from the optical axis,

$$
\Delta = 2d\cos\theta, \qquad \phi = \frac{2\pi\Delta}{\lambda}.
$$

Here \(d\) is the mirror's physical position relative to the equal-path reference; \(\Delta\) is the optical path difference. On axis, \(\Delta=2d\). The apparatus drawing is schematic and its decorative arm lengths are not used in the calculation.

## Fringes and mirror travel

A bright fringe occurs when \(\Delta=m\lambda\); a dark fringe occurs when \(\Delta=(m+\tfrac12)\lambda\). One full bright-to-bright cycle requires \(\lambda/2\) of mirror travel in air at normal view. Bright-to-dark requires \(\lambda/4\).

For a counted number \(N\) of central-fringe cycles and accumulated mirror travel \(s\) from a preset start,

$$
N=\frac{2s\cos\theta}{\lambda}, \qquad
\lambda=\frac{2s\cos\theta}{N}, \qquad
s=\frac{N\lambda}{2\cos\theta}.
$$

The counter adds the absolute distance moved since the preset reference, so a reversal still adds travel. Wavelength recovery is intentionally stricter: it requires one-way motion from a zero-position reference and \(N>0\). Enter the observed cycle count in the \(N\) field; the app does not infer motion direction from intensity.

## Intensity and beam-splitter balance

For ideal overlap, the normalized central intensity is

$$
\frac{I}{I_{\max}}=\cos^2\!\left(\frac{\phi}{2}\right)
=\cos^2\!\left(\frac{\pi\Delta}{\lambda}\right).
$$

The reflected power fraction \(r\) of an ideal symmetric splitter changes the constructive peak brightness relative to incident intensity \(I_0\):

$$
\frac{I_{\mathrm{peak}}}{I_0}=4r(1-r).
$$

It does **not** change the normalized fringe shape. An optional arm-overlap visibility \(V\) is modeled separately:

$$
\frac{I}{I_{\max}}=\frac{1+V\cos\phi}{1+V}.
$$

## Coherence cutoff

The coherence-length input \(L_c\) uses a hard-cutoff approximation. \(L_c=0\) means infinite coherence (no cutoff). For finite \(L_c\), whenever \(|\Delta|\ge L_c\), the normalized intensity is fixed at \(0.5\) and the status reports **Low coherence**. This is a simplified cutoff, not an exponential envelope or a source-spectrum model.

## Using the simulator

1. Select a source preset. **Measure λ** starts at zero reference; **Measure travel** may start at a nonzero position.
2. Move the mirror with the coarse position slider (−5,000 to +5,000 nm) and the fine trim (−100 to +100 nm in 0.1 nm steps). Together they allow positions through ±5.1 µm. The coarse fringe scan itself spans ±5.0 µm.
3. Read the accumulated travel \(s\) from the preset start. Enter the counted central-fringe cycles \(N\), then choose whether to solve for \(\lambda\), \(N\), or travel.
4. Use the wavelength slider for 400.0–700.0 nm; type a wavelength or choose a preset outside that visible-band range.

## Worked check

At normal view, moving the mirror one way by \(s=1.25\,\mu\mathrm{m}\) while counting \(N=5\) cycles gives

$$
\lambda=\frac{2(1.25\,\mu\mathrm{m})}{5}=0.500\,\mu\mathrm{m}=500\,\mathrm{nm}.
$$

Likewise, a 1.00 µm one-way mirror travel at 500 nm corresponds to four cycles in air.

## Assumptions and limits

The wavelength/count/travel relation assumes the air path used by this measurement mode. The simulator also displays a viewing-angle factor; the legacy arm-medium mode separately models an index and an optional plate term. Intensity is even in signed mirror position, so it cannot reveal travel direction. The finite-coherence behavior is the hard-cutoff approximation described above.

## Source and review

Implementation: `src/core/WaveExperiments.cpp` and `src/ui/ModelExperimentPages.cpp`.
