# Experiment set: syllabus comparison and proposed additions

Item **5 (Improve and extend the experiments)** asks for the plan before the code:

1. compare the current set with the syllabus and collect feedback,
2. document learning objective, equations, assumptions, ranges, units and outputs per proposal,
3. prioritise by curriculum relevance and learning value,
4. implement one at a time, with tests, consistent with the existing pages.

This file is that record. It is updated as experiments are proposed, accepted and built.

> **A note on method.** The first version of this document proposed a "Fresnel reflection & Brewster
> angle" experiment. Checking it against the code showed the Polarization page **already** charts
> R_p(θ) and R_s(θ) over 0–90° with a Brewster marker, and that its internal-reflection behaviour is
> correct (see §5). The proposal was dropped rather than re-implemented. Each proposal below was
> verified against the source before it was written down.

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
| 2 | Imaging | Lenses & Mirrors; Thick Lens & Aberration; Spherical Surface Refraction | **covered** (P1 shipped; independent scientific and human Arabic/RTL/accessibility reviews remain) |
| 3 | Dispersion | Prisms | covered |
| 4 | Interference | Wave Interference (double slit) | covered |
| 5 | Diffraction | Single-Slit Diffraction | covered |
| 6 | Gratings | Diffraction Grating | covered |
| 7 | Polarized light | Polarization (Malus & Brewster) | covered |
| 8 | Interference in films | Thin-Film Interference, Newton's Rings | covered (two pages) |
| 9 | Interferometry | Michelson Interferometry | covered |
| 10 | **Light sources** | *none* | **gap — deliberately** |

The application has **ten Study Hub topics and twelve experiment pages**, including the
spherical-interface page added in v5.0.0. Its automated core, Qt interaction, export and English
light/dark screenshot checks pass; the independent reviews listed under P1 remain open. The Study Hub
comparison is a proxy for course coverage, not verification against an external syllabus.

---

## 3. Proposals

### P1 — Refraction at a single spherical surface

**Priority: 1 (implemented in v5.0.0).**

**Shipped and automatically checked:** `src/core/SphericalRefraction.h` and `.cpp` implement the
paraxial numerical model; `src/core/SphericalRefractionReport.cpp` adapts it to the existing `Report`
format, with core regression, report HTML, CSV and workbook tests. A numerical object-distance sweep
returns separate finite data segments on opposite sides of an image-at-infinity pole.
`SphericalRefractionPage` connects those results to the schematic, chart, session data, notes and
report sources. Linux Qt 6, Windows MSVC and ASan/UBSan CI run the interaction, translation,
accessibility-name and export checks; the tracked baseline includes English light and dark captures.

An agent follow-up source and visual review checked the imaging and magnification signs, the curvature
shown for positive R, both plane-interface limits, the distant-object focal limit, virtual objects and
the two finite chart branches. The regression values are now pinned explicitly, including the
extreme-index case `{n_a = 1e-200, n_b = 1e200, R = 1e200 m, s = 1 m}` (`s' = 1e200 m`,
`m = -1e-200`): magnification is evaluated as `-incidentVergence / denominator` so MSVC, whose
`long double` has `double` range, does not lose it through an underflowed `n_a / n_b`. This is
**not independent scientific review**. Human Arabic/RTL, screen-reader and scientific reviews
remain open. The canvas is deliberately conceptual rather than a ray construction; the optional object
height and ray-fan controls from the original proposal were not added.

* **Learning objective.** Track a ray across one *curved* refracting surface and find where it images,
  which is the step between a flat interface (Refraction & TIR) and a thin lens (Lenses & Mirrors).
  Students meet this as "the cornea", "the water drop", or the first surface of a thick lens.
* **Why it is a real gap (verified).** The catalog defines the imaging relation
  `na/s + nb/s' = (nb − na)/R` and the special case `s' = −(nb/na)s` (apparent depth) under
  `mirrors_lenses`, but:
  * `RefractionInput` is `{n₁, n₂, θ₁}` — it has **no curvature and no object distance**, so no
    interface page can express this;
  * Lenses & Mirrors has exactly two modes, *Thin lens* and *Mirror*, and works from a focal length,
    so it never shows the surface itself;
  * before P1, no dedicated experiment implemented these formulas; the standalone model and page now
    fill that gap.
* **Equations.**
  * `n_a/s + n_b/s' = (n_b − n_a)/R` (signed R, positive when the centre of curvature is on the
    outgoing side)
  * `m = −(n_a s')/(n_b s)`
  * Snell's law: `n_a sin θ_a = n_b sin θ_b`, with `θ` from the surface normal; in the paraxial
    approximation this becomes `n_a θ_a ≈ n_b θ_b` for angles in radians
  * plane-interface limit `|R| → ∞`: `s' = −(n_b/n_a)s`; this gives apparent depth for the stated
    propagation direction, with the object in medium `a` and the observer in medium `b`
  * distant-object limit `s → ∞`: `s' → n_b R/(n_b − n_a)` for finite nonzero `R` and `n_b ≠ n_a`;
    this is the image-side focal distance, not the plane-interface limit
* **Assumptions.** Paraxial (small angles to the normal); spherical surface; homogeneous isotropic
  media; real refractive indices; light travelling left to right with the standard sign convention
  already used by the app (`real-is-positive`, documented in the reference topics).
* **Inputs.** The shipped page takes `n_a`, `n_b` (unitless, > 0), signed radius of curvature R (m,
  default +0.10 m), and signed object distance s (m, default +0.30 m). The proposed object height h
  and ray-fan angle were deliberately left out with the ray construction; no 40° control is exposed,
  because 40° is not generally a paraxial angle. Medium presets remain a possible UI enhancement,
  not part of the numerical model.
* **Ranges / guards.** `n > 0`; `R ≠ 0` (zero radius is degenerate, not a flat surface; a flat
  interface is the `|R| → ∞` limit); `s ≠ 0`; the image is at infinity when the denominator
  `(n_b − n_a)/R − n_a/s` vanishes — for air→glass with `R = +0.10 m` that is `s = +0.20 m`, the
  surface's front focal point — and the model says so instead of returning `inf`. A virtual image
  keeps its negative `s'` and is identified in the register and signed chart; no sign is clamped, and
  the conceptual canvas does not invent a dashed ray construction.
* **Outputs.** Image distance `s'`, transverse magnification `m`, the image type (real/virtual,
  upright/inverted, enlarged/reduced), and the surface power `Φ = (n_b − n_a)/R` (D) for
  cross-checking against the thick-lens page. The plane-interface limit is covered by core tests and
  the learning guide rather than a separate sanity row. Chart: `s'` versus `s` sweeping the object,
  with a marker at the current `s` when it lies inside the finite vertical range.
* **Validation.** The paraxial imaging equation, sign convention, focal limit and magnification
  were compared with [UC Davis spherical refractors](https://phys.libretexts.org/Courses/University_of_California_Davis/UCD:_Physics_9B__Waves_Sound_Optics_Thermodynamics_and_Fluids/04:_Geometrical_Optics/4.04:_Spherical_Refractors)
  and the plane-interface worked example with [University of Tennessee single interface](http://labman.phys.utk.edu/phys222core/modules/m8/images_refraction.html).
  This is a reference check, not independent scientific review. Worked values:

  | case | result |
  |---|---|
  | air→glass, `R = +0.10 m`, `s = 0.30 m` | `s' = +0.900 m`, `m = −2.000` (real, inverted, enlarged) |
  | same, `s = 0.20 m` (front focal point) | `s' → ∞` — the guard case |
  | same, `s = 0.18 / 0.22 m` | `s' = −2.70 / +3.30 m` — the sign flips through infinity |
  | water→air, `n_a = 1.333`, `n_b = 1.0`, `R → ∞`, `s = 1.0 m` | `s' ≈ −0.750 m`, apparent depth about 3/4 of the real depth |
  | air→water, `n_a = 1.0`, `n_b = 1.333`, `R → ∞`, `s = 1.0 m` | `s' = −1.333 m` for an observer in water |
  | surface power `Φ = (n_b − n_a)/R` | `5.00 D`, cross-checkable against the thick-lens page |

  `R → ∞` must reproduce the flat interface exactly; that is the invariant tying this page to the
  existing Refraction page.
* **Tests.** `pausedWith` for `n_a`, `n_b ∈ {0, −1, NaN, inf}`; `R = 0`; `s = 0`; the infinity case;
  `allFinite` on every report; the `R → ∞` limit reproduces flat-interface `s'` to 1e-9; worked
  `m` values across real/virtual images; and a representable subnormal-scale `m` whose old
  intermediate `n_a / n_b` underflowed on MSVC.
* **Cost.** New core model and input struct, canvas, page, tests and screenshot baselines. Any new
  labels, explanations and validation messages need Arabic translations and review; existing symbols
  in the `variables` catalog include `s`, `s'`, `R`, `n₁`, `n₂`, `m` and `P`.

### P2 — Inverse-square law for a point source *(needs a decision)*

**Priority: 2 — blocked.**

* **Learning objective.** Irradiance from an isotropic point source falls as 1/r²; a tilted detector
  additionally picks up `cos θ`.
* **Equations.** `E = P/(4πr²)`; `E₂/E₁ = (r₁/r₂)²`; Lambertian `I(θ) = I₀ cos θ`.
* **Assumptions.** Isotropic source, no absorption or scattering, detector small against r, and the
  source small against r (the departure from the law is precisely what a lab measures).
* **Inputs / outputs.** P (W), r (m), tilt θ (°) → E (W/m²), and an E-versus-r curve.
* **Why it is blocked.** This is chapter 10, whose page was **removed on request** on 2026-12-05. A
  physics model is not the same artefact as the removed UI, but that call is the maintainer's.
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

One experiment at a time. Per experiment:

- [ ] core model + input struct in `src/core/` (Qt-free, so `test_core` can reach it)
- [ ] `ModelReport` with registers, issues and guards in the house style
- [ ] canvas in `OpticsCanvases.cpp`, light drawn with `spectralInk` where a wavelength applies
- [ ] page in `ModelExperimentPages.cpp` on `ModelPage`, fields bound to existing `FieldIds`
- [ ] registration in `src/App.cpp` (page + `setSources` for report export)
- [ ] unit tests: valid, invalid, limiting cases, `allFinite`
- [ ] interaction test: the page opens, the register shows the expected value, the chart responds
- [ ] baselines re-rendered; README experiment list updated
- [ ] translate and review any new user-facing strings in the content database

---

## 5. Findings on the existing pages while comparing

Recorded because they were checked, not assumed:

* The Polarization "Brewster" tab charts `R_p(θ)` and `R_s(θ)` across 0–90° with a marker at θ_B and
  reports `R_p = 0` there. No new page is needed for Fresnel reflection at a dielectric interface.
* Its Fresnel helper clamps `cos θ_t` at zero, `sqrt(max(0, 1 − sin²θ_t))`. For internal reflection
  past θ_c this gives `cos θ_t = 0`, hence `r = (n₁cos θ_i − 0)/(n₁cos θ_i + 0) = 1`, which is the
  correct total-internal-reflection result. Verified numerically at 45°, 60°, 80°, 89° for
  `n₁ = 1.5 → n₂ = 1.0`. **Not a bug** — and worth noting because it looks like one at a glance.
* Every chapter except chapter 10 has at least one experiment page.

## Still open

* **Student/instructor feedback** — not obtainable from this repository. The syllabus comparison is
  complete and reproducible; the feedback half of the first bullet needs a human source.
* **P1 independent reviews** — a scientific reviewer, a fluent scientific-Arabic reviewer checking the
  live RTL page, and a screen-reader user still need to review the shipped page and guide. Automated
  names, translations, interaction tests and English light/dark captures do not replace those reviews.
* **P2 decision** — whether an inverse-square *model* (without the removed page's UI) is wanted.
