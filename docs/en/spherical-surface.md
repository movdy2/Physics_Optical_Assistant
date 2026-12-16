---
layout: guide
lang: en
direction: ltr
title: "Spherical surface refraction"
nav_label: "Navigation"
home_label: "Home"
other_lang: ar
other_label: "العربية"
other_url: /ar/spherical-surface.html
eyebrow: "EXPERIMENT GUIDE"
footer: "Optics guides"
---
# Spherical surface refraction

> This is a draft learning guide; independent scientific review is pending.

## Principle

A single curved boundary can form an image; this model uses paraxial rays.

## Key relation

$$
\frac{n_1}{s}+\frac{n_2}{s\prime}=\frac{n_2-n_1}{R},\qquad m=-\frac{n_1s\prime}{n_2s}
$$

## Variables and units

n₁ and n₂ are the positive refractive indices on the incident and transmitted sides. R is signed radius of curvature, s object distance, s′ image distance, and m lateral magnification. Distances are in metres; the surface power (n₂ − n₁)/R is in inverse metres (dioptres).

Light travels from medium 1 to medium 2. Positive R places the centre of curvature on the outgoing side; negative R places it on the incident side. Positive s denotes a real object on the incident side; negative s denotes a virtual object. Positive s′ denotes a real image on the outgoing side; negative s′ denotes a virtual image. A positive m indicates an upright image relative to the object, and a negative m an inverted one.

## Using the experiment

1. Enter positive indices and finite, nonzero values for R and s. The default is air to glass: n₁ = 1, n₂ = 1.5, R = 0.1 m and s = 0.3 m.
2. Read the image distance in the result card. Expand its details to see magnification and surface power. The central diagram is a schematic, not a ray construction or scale drawing.
3. Move the object distance across 0.2 m. The plotted sweep separates finite branches on opposite sides of the focal pole rather than joining them through infinity. At the pole the app reports an image at infinity, not a finite image distance or magnification.
4. Use Send to Notes to save the result. Exported sweep rows include segment numbers so that the two sides of a pole remain distinguishable.

## Worked checks

For the default air-to-glass case, the power is (1.5 − 1)/0.1 = 5 D. Substitution gives s′ = 0.9 m and m = −2: a real, inverted image twice the object's height.

For the same surface, s = 0.2 m places the object at the focal distance and the image at infinity. At s = 0.18 m the image distance is −2.7 m; at s = 0.22 m it is +3.3 m. These values show why a line must not connect the two branches through the pole.

## Assumptions and limits

The equation describes paraxial rays, close to the axis and at small angles. It does not calculate a full ray trace, aberration or total internal reflection. Zero R and zero s are invalid inputs; very large or small finite values may exceed the numerical or chart range.

As a theoretical plane-interface limit, |R| tends to infinity and s′ approaches −(n₂/n₁)s. For example, a real object 1 m below a water-to-air interface (n₁ = 1.333, n₂ = 1) has an apparent depth of about 0.750 m. Infinity itself is not an input radius in this interface. Automated core, Qt interaction, export and English light/dark screenshot checks cover the page; independent scientific review and human Arabic/RTL and screen-reader review remain open.

## Source and review

`src/core/SphericalRefraction.cpp`
