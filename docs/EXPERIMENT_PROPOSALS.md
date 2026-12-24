# Experiment set: syllabus comparison and proposed additions

Item **5 (Improve and extend the experiments)** asks for the plan before the code:

1. compare the current set with the syllabus and collect feedback,
2. document learning objective, equations, assumptions, ranges, units and outputs per proposal,
3. prioritise by curriculum relevance and learning value,
4. implement one at a time, with tests, consistent with the existing pages.

This file is that record. It is updated as experiments are proposed, accepted and built.

> **A note on method.** The first version of this document proposed a separate "Fresnel reflection &
> Brewster angle" model. Checking the source showed the polarization model already computes the
> Fresnel curves and Brewster reference. The interface now exposes that model as a dedicated Brewster
> angle page alongside the separate Malus page, rather than duplicating the physics. Each proposal
> below was verified against the source before it was written down.

---

## 1. Where the syllabus lives

The repository ships **no syllabus document**, so the app's own curriculum model is the reference: the
**Study Hub chapters** (`study_topics` in `data/content.sqlite3`). They are the topics the app already
claims to teach, so "has a chapter but no page" is a verifiable gap that needs no guesswork about an
external course outline.

## 2. Current set versus the chapters

| # | Study Hub chapter | Experiment page(s) | Status |
|---|---|---|---|
| 1 | Geometrical optics | Refraction & TIR | covered |
| 2 | Imaging | Lenses & Mirrors | **partially covered** (thin lenses and spherical mirrors are included; no standalone curved-interface refraction page) |
| 3 | Dispersion | Prisms | covered |
| 4 | Interference | Wave Interference (double slit) | covered |
| 5 | Diffraction | Single-Slit Diffraction | covered |
| 6 | Gratings | Diffraction Grating | covered |
| 7 | Polarized light | Malus' law; Brewster angle | covered (two pages) |
| 8 | Interference in films | Thin-Film Interference, Newton's Rings | covered (two pages) |
| 9 | Interferometry | Michelson Interferometry | covered |
| 10 | **Light sources** | *none* | **gap — deliberately** |

The application has **ten Study Hub topics and twelve experiment pages**. The Study Hub comparison is a proxy for course coverage,
not verification against an external syllabus.

---

## 3. Proposals

### P2 — Inverse-square law for a point source *(needs a decision)*

**Priority: 2 — blocked.**

* **Learning objective.** Irradiance from an isotropic point source falls as 1/r²; a tilted detector
  additionally picks up `cos θ`.
* **Equations.** `E = P/(4πr²)`; `E₂/E₁ = (r₁/r₂)²`; Lambertian `I(θ) = I₀ cos θ`.
* **Assumptions.** Isotropic source, no absorption or scattering, detector small against r, and the
  source small against r (the departure from the law is precisely what a lab measures).
* **Inputs / outputs.** P (W), r (m), tilt θ (°) → E (W/m²), and an E-versus-r curve.
* **Why it is blocked.** This is chapter 10, whose page was **removed on request**. A physics model is not the
  same artefact as the removed UI, but that call is the maintainer's.
  **Do not build before that is answered.**

### P3 — Not proposed

* **Poynting / EM-wave intensity (chapter 2's summary note).** Already fully covered by the Formula
  Solver (`Wave Intensity`, `Poynting Vector`, `Electric Magnetic Field Ratio`, verified in the
  catalog). A page would be a calculator with no diagram to teach from.
* **Re-creating Photometry & Inverse-Square Law** — removed on request.
* **Fresnel for metals** (complex ñ, pseudo-Brewster angle, ellipticity) — a different regime, beyond
  an introductory lab.
* **Multilayer / transfer-matrix films** — duplicates the thin-film page's teaching point at a level
  the course does not reach.

---

## 4. Implementation order and checklist

One experiment at a time. For each proposal accepted for implementation, tailor this checklist to the
current architecture; it is a guide, not a requirement that every page use `ModelPage` or live in
`ModelExperimentPages.cpp`.

- [ ] Qt-free core model + input struct in `src/core/` where a numerical model is needed
- [ ] Report adapter with registers, issues and guards in the house style
- [ ] Diagram/canvas where it teaches the model; use `spectralInk` when a wavelength applies
- [ ] Page using the closest existing UI pattern, with fields bound to existing `FieldIds`
- [ ] Registration in `src/App.cpp`, including report-source wiring for export
- [ ] Unit tests for valid, invalid and limiting cases; check finite results where applicable
- [ ] Interaction test: the page opens, the register shows expected values and the chart responds
- [ ] Review screenshots, then update baselines only for intentional and reviewed changes; update the README experiment list
- [ ] Translate new user-facing strings and obtain the appropriate language/scientific review

---

## 5. Findings on the existing pages while comparing

Recorded because they were checked, not assumed:

* The Brewster angle page charts `R_p(θ)` and `R_s(θ)` across 0–90°, marks θ_B separately
  from the selected incidence, and reports Fresnel reflectance at θᵢ. Dragging either visible ray changes
  θᵢ. It shares the tested polarization physics model with the separate Malus page.
* The Fresnel evaluator reports `R_s = R_p = 1` only above the critical angle when `n₁ > n₂`; at the
  critical limit it shows a grazing transmitted ray (`θ_t = 90°`). Equal indices produce no reflection
  and no total internal reflection. These cases are regression-tested, including the critical limit.
* Every chapter except chapter 10 has at least one experiment page.

## Still open

* **Student/instructor feedback** — not obtainable from this repository. The syllabus comparison is
  complete and reproducible; the feedback half of the first bullet needs a human source.
* **P2 decision** — whether an inverse-square *model* (without the removed page's UI) is wanted.
