---
layout: guide
lang: en
direction: ltr
title: "Thick lens & aberration"
nav_label: "Navigation"
home_label: "Home"
other_lang: ar
other_label: "العربية"
other_url: /ar/thick-lens.html
eyebrow: "EXPERIMENT GUIDE"
footer: "Optics guides"
---
# Thick lens & aberration

> This is a draft learning guide; independent scientific review is pending.

## Principle

A thick lens has two refracting surfaces separated by a finite thickness; principal planes need not coincide with vertices.

## Key relation

$$
P=P_1+P_2-\frac{t}{n_r}P_1P_2,\quad P_1=\frac{n_r-1}{R_1},\quad P_2=\frac{1-n_r}{R_2}
$$

## Variables and units

nr is lens index relative to its surrounding medium, t thickness, R₁ and R₂ signed radii and P inverse focal length.

## Using the experiment

Enter refractive indices, signed radii, thickness, aperture and object distance; inspect principal planes and the aberration estimate.

## Worked check

For nr = 1.5, R₁ = 10 cm, R₂ = −10 cm and t = 0, P = 0.1 cm⁻¹ and f = 10 cm.

## Assumptions and limits

Power and principal planes are paraxial; the separate aberration display is an approximation, not full ray tracing.

## Source and review

`src/core/ThickLens.cpp`
