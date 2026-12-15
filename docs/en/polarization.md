---
layout: guide
lang: en
direction: ltr
title: "Polarization"
nav_label: "Navigation"
home_label: "Home"
other_lang: ar
other_label: "العربية"
other_url: /ar/polarization.html
eyebrow: "EXPERIMENT GUIDE"
footer: "Optics guides"
---
# Polarization

> This is a draft learning guide; independent scientific review is pending.

## Principle

An ideal analyzer transmits the component of linearly polarized light along its axis.

## Key relation

$$
I=I_0\cos^2\theta,\qquad \tan\theta_B=\frac{n_2}{n_1}
$$

## Variables and units

I₀ is incident intensity, θ the relative axis angle, and θB Brewster angle for indices n₁ and n₂.

## Using the experiment

Vary the analyzer angle or use the Brewster view to compare polarization-dependent reflectance.

## Worked check

At θ = 60°, an ideal analyzer transmits I₀/4.

## Assumptions and limits

Malus’s law assumes ideal linear polarization and analyzer. The Brewster expression describes a dielectric interface.

## Source and review

`src/core/WaveExperiments.cpp`
