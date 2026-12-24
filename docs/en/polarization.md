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

On the Malus page, P₁ is at 0°, the middle polarizer is at θ₂, and the analyzer is at θ; both angles are measured from P₁. For unpolarized light the first ideal polarizer transmits half the input, while polarized input is assumed aligned with P₁:

$$
\begin{aligned}
I_0 &= \begin{cases} I_{\rm in}/2 & \text{unpolarized input} \\ I_{\rm in} & \text{input polarized along P}_1 \end{cases},\\
I_1 &= I_0\cos^2\theta_2,\\
I_{\rm out} &= I_1\cos^2(\theta-\theta_2),\\
\tan\theta_B &= \frac{n_2}{n_1}.
\end{aligned}
$$

## Variables and units

Iᵢₙ is intensity before P₁, I₀ after P₁, and I₁ after the middle polarizer. θ₂ is the middle axis and θ the analyzer axis, both measured from P₁. θᵢ is the Brewster-page incidence angle measured from the normal; θB is the Brewster angle for indices n₁ and n₂.

## Using the experiment

Vary the analyzer angle on the Malus page, or open the separate Brewster page to compare polarization-dependent reflectance. Set θᵢ directly or drag the incident or reflected ray; the chart keeps θB marked as the zero-Rₚ reference. If n₁ = n₂, reflectance is zero at every angle and there is no unique Brewster angle.

## Worked check

At θ = 60°, an ideal analyzer transmits I₀/4.

## Assumptions and limits

Malus’s law assumes ideal linear polarization and analyzer. The Brewster expression describes a dielectric interface.

## Source and review

`src/core/WaveExperiments.cpp`
