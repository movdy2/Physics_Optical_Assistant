---
layout: guide
lang: en
direction: ltr
title: "Diffraction grating"
nav_label: "Navigation"
home_label: "Home"
other_lang: ar
other_label: "العربية"
other_url: /ar/grating.html
eyebrow: "EXPERIMENT GUIDE"
footer: "Optics guides"
---
# Diffraction grating

> This is a draft learning guide; independent scientific review is pending.

## Principle

A periodic grating directs wavelengths into discrete diffraction orders.

## Key relation

$$
d(\sin\theta_m+\sin\theta_i)=m\lambda
$$

## Variables and units

d is groove spacing, θi incidence angle, θm diffraction angle, m integer order and λ wavelength.

## Using the experiment

Choose line density, wavelength and incidence, then inspect the allowed orders and angles.

## Worked check

At normal incidence with d = 2 µm and λ = 500 nm, the first order is about 14.48°.

## Assumptions and limits

The sign of θi follows the application convention. An order propagates only when the resulting sine lies between −1 and 1.

## Source and review

`src/core/WaveExperiments.cpp`
