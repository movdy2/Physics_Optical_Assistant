---
layout: guide
lang: en
direction: ltr
title: "Thin-film interference"
nav_label: "Navigation"
home_label: "Home"
other_lang: ar
other_label: "العربية"
other_url: /ar/thin-film.html
eyebrow: "EXPERIMENT GUIDE"
footer: "Optics guides"
---
# Thin-film interference

> This is a draft learning guide; independent scientific review is pending.

## Principle

Light reflected at the two sides of a thin film interferes.

## Key relation

$$
\Delta=2nt\cos\theta_t
$$

## Variables and units

n is film index, t thickness, θt the transmitted angle in the film, and Δ optical path difference.

## Using the experiment

Set wavelength, film and substrate indices, thickness and incidence; inspect reflection, transmission or colour.

## Worked check

At normal incidence, n = 1.5 and t = 100 nm give Δ = 300 nm before reflection phase shifts.

## Assumptions and limits

The model assumes coherent light at one incidence angle and equal amplitudes for the two interfering reflected rays. It omits further internal reflections, Fresnel amplitude differences and absorption. Reflection and transmission are complementary normalized intensities in this approximation, not absolute energy values. A reflected ray gains a π phase shift when it reflects toward a higher-index medium; both film boundaries determine the net shift.

## Source and review

`src/core/WaveExperiments.cpp`
