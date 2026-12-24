---
layout: guide
lang: en
direction: ltr
title: "Double-slit interference"
nav_label: "Navigation"
home_label: "Home"
other_lang: ar
other_label: "العربية"
other_url: /ar/double-slit.html
eyebrow: "EXPERIMENT GUIDE"
footer: "Optics guides"
---
# Double-slit interference

> This is a draft learning guide; independent scientific review is pending.

## Principle

Coherent light from two slits creates bright and dark fringes.

## Key relation

$$
\Delta=d\sin\theta,\qquad \Delta=m\lambda\;\text{(bright)},\quad \Delta=(m+\tfrac12)\lambda\;\text{(dark)},\qquad \beta\simeq\frac{\lambda L}{d},\quad y_m\simeq m\beta
$$

## Variables and units

λ is wavelength, L screen distance, d slit separation, m integer order and θ the fringe angle.

## Using the experiment

In **Predict** mode, enter wavelength, slit separation and screen distance; compare the selected fringe and intensity curve. In **Measure from a fringe**, enter the positive distance from the central maximum to bright order $m>0$, then choose whether to infer wavelength, slit separation or screen distance. The exact-geometry option is used for the inverse calculation as well as the predicted pattern.

Enter 1σ uncertainties for the measured position and known inputs to propagate uncertainty to the inferred value. The canvas is a 2D optical-bench schematic, explicitly not to scale. Hover over the intensity chart for screen position and normalized intensity; click a fringe on the chart or click/drag point P on the 2D screen to set the measured position.

In particle mode, set the emission rate from 1 to 50 particles per second. Individual impacts accumulate on the screen, with their vertical positions sampled from the modeled intensity; **Clear detections** erases the accumulated points and restarts the buildup. This animated detector is a teaching visualization, not a which-path measurement.

The travelling-microscope readout has a 0.5 mm main-scale division and a 0.01 mm least count. Record readings at different fringe orders to fit $y_m=c+βm$ and estimate the experimental fringe width. If no position uncertainty is entered, the microscope uses the quantization standard uncertainty $0.01/\sqrt{12}$ mm. Once readings are recorded, export contains the reading table, gaps, interval fringe widths, fit statistics, and current inference metadata.

## Worked check

With λ = 532 nm, d = 0.20 mm, L = 1.0 m and $m=1$, the first bright fringe is at $y_1\simeq2.66$ mm. Its path difference is approximately $0.532\,\mu$m, equal to one wavelength, so it is bright.

## Assumptions and limits

The spacing formula uses small angles. A finite screen position requires |mλ/d| < 1.

## Source and review

`src/core/ExperimentReports.cpp`
