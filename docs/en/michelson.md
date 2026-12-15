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

> This is a draft learning guide; independent scientific review is pending.

## Principle

Moving one mirror changes the round-trip path and shifts interference fringes.

## Key relation

$$
N=\frac{2d}{\lambda}
$$

## Variables and units

d is mirror displacement, λ vacuum wavelength and N the fringe count for the air, central-fringe relation.

## Using the experiment

Select the wavelength mode, enter two of displacement, wavelength and fringe count, and solve for the third.

## Worked check

A 1 µm mirror shift at λ = 500 nm corresponds to four central fringes in air.

## Assumptions and limits

The stated relation is for the central fringe in air; the app also models viewing angle and other effects.

## Source and review

`src/core/WaveExperiments.cpp`
