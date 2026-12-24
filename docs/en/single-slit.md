---
layout: guide
lang: en
direction: ltr
title: "Single-slit diffraction"
nav_label: "Navigation"
home_label: "Home"
other_lang: ar
other_label: "العربية"
other_url: /ar/single-slit.html
eyebrow: "EXPERIMENT GUIDE"
footer: "Optics guides"
---
# Single-slit diffraction

> This is a draft learning guide; independent scientific review is pending.

## Principle

A finite slit produces an interference envelope with a broad central maximum.

## Key relation

$$
a\sin\theta=m\lambda\quad(m=\pm1,\pm2,\ldots)
$$

## Variables and units

a is slit width, λ wavelength, m nonzero minimum order and θ diffraction angle.

On the Envelope tab, d is the centre-to-centre separation of two slits of width a:

$$
\frac{I}{I_0}=\cos^2\!\left(\frac{\pi d\sin\theta}{\lambda}\right)
\left(\frac{\sin\beta}{\beta}\right)^2,
\qquad \beta=\frac{\pi a\sin\theta}{\lambda},\qquad d>a.
$$

The sinc² factor is the broad single-slit envelope; the cosine² factor gives the fine two-slit fringes. Orders can be missing when d/a is an integer.

## Using the experiment

Choose Intensity, Geometry, or Envelope. Adjust wavelength and slit width to change the diffraction pattern; changing the screen distance moves the screen and changes the minima's positions. The apparatus drawing is schematic (not to scale), and its screen shows a fixed ±25 mm span.

You can also drag the screen horizontally to edit L, or drag the slit-width arrow/top or bottom edge vertically to edit a. On the Envelope tab, d is the centre-to-centre spacing of two finite-width slits; drag either slit face or the d dimension handle vertically to edit d. The model requires d > a. Selecting sinc²-only hides d because the second slit is not in that view.

The laser glow, incoming wavefronts and small light responses on the screen animate to illustrate propagation. Turn off **Animate light** to freeze the schematic; the plotted fringe intensities remain the time-averaged pattern.

## Worked check

At small angles, λ = 500 nm, a = 0.1 mm and L = 1 m give a first minimum about 5 mm from centre.

## Assumptions and limits

The relation describes far-field minima. A real minimum requires |mλ/a| ≤ 1.

## Source and review

`src/core/WaveExperiments.cpp`
