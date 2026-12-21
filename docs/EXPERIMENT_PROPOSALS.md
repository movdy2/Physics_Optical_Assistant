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
| 2 | Imaging | Lenses & Mirrors; Spherical Surface Refraction | **covered in the current source** (page registered; local Qt tests, visual/accessibility/RTL review and independent scientific review remain open; see P1) |
| 3 | Dispersion | Prisms | covered |
| 4 | Interference | Wave Interference (double slit) | covered |
| 5 | Diffraction | Single-Slit Diffraction | covered |
| 6 | Gratings | Diffraction Grating | covered |
| 7 | Polarized light | Polarization (Malus & Brewster) | covered |
| 8 | Interference in films | Thin-Film Interference, Newton's Rings | covered (two pages) |
| 9 | Interferometry | Michelson Interferometry | covered |
| 10 | **Light sources** | *none* | **gap — deliberately** |

The application has **ten Study Hub topics and twelve experiment pages**, including the implemented,
not-yet-independently-reviewed spherical-interface page. The Study Hub comparison is a proxy for course coverage,
not verification against an external syllabus.

---

## 3. Proposals

### P1 — Refraction at a single spherical surface

**Original priority: 1 (recommended).**

**Implementation status: present in the current source; verification and review remain open.**
`src/core/SphericalRefraction.h` and `.cpp` implement the paraxial numerical model;
`src/core/SphericalRefractionReport.cpp` adapts it to the existing `Report` format. The model and report
have core regression tests, and the object-distance sweep returns separate finite data segments on
opposite sides of an image-at-infinity pole. `src/ui/SphericalRefractionPage.cpp` exposes the model in
a page with four inputs (`n₁`, `n₂`, signed `R` in metres, and `s` in metres), a conceptual schematic,
a marker for finite current results and a sweep chart; `src/App.cpp` registers it and includes it among the report
sources. The result includes `s′`, magnification, image description and surface power; the sweep is
available to session data and export. Core and interaction test source is present; the core suite
passed in a temporary GUI-disabled CMake build. The Qt build and interaction/export suite remain
unrun because Qt 6 development components are unavailable. Screenshots, accessibility, Arabic/RTL
and independent scientific review also remain open. The schematic is explicitly not a ray
construction or scale drawing, and no ray-angle control is present.

* **Learning objective.** Determine where an object images at one *curved* refracting surface under
  the paraxial approximation, bridging the flat interface (Refraction & TIR) and a thin lens (Lenses
  & Mirrors). Students encounter curved interfaces in the cornea, a water drop or the first surface of
  a thick lens.
* **Why it was a real gap when proposed (verified).** The catalog defines the imaging relation
  `na/s + nb/s' = (nb − na)/R` and the special case `s' = −(nb/na)s` (apparent depth) under
  `mirrors_lenses`, but the existing `RefractionInput` is `{n₁, n₂, θ₁}` — it has **no curvature and
  no object distance** — while Lenses & Mirrors has only *Thin lens* and *Mirror* modes based on focal
  length. Those pages could not represent imaging at the curved interface. P1 closed that gap in the
  current source: the standalone model is now connected to the registered `SphericalRefractionPage`
  (implementation and remaining verification are summarized above).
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
* **Inputs (implemented).** `n₁`, `n₂` (unitless, > 0), signed radius R in metres (default +0.10 m),
  and object distance s in metres (default +0.30 m). The proposed object height and ray-fan controls
  were not added: the page's schematic is conceptual, not a ray construction, and arbitrary-angle
  rays would overstate the paraxial model. Revisit that scope only after independent scientific review.
* **Ranges / guards.** Finite `n₁,n₂ > 0`; finite `R ≠ 0` (zero radius is degenerate, not a flat
  surface; a flat interface is the `|R| → ∞` limit); finite `s ≠ 0`; the image is at infinity when the denominator
  `(n₂ − n₁)/R − n₁/s` vanishes — for air→glass with `R = +0.10 m` that is `s = +0.20 m`, the
  surface's front focal point — and the model reports that state instead of returning `inf`; a virtual
  image gets a negative `s′` and is described as virtual, with no sign silently clamped. The chart also
  declines sweeps outside its finite numeric range.
* **Outputs (implemented).** Image distance `s′`, transverse magnification `m`, image description
  (real/virtual, upright/inverted, enlarged/reduced), and surface power `Φ = (n₂ − n₁)/R` (D) for
  cross-checking against the thick-lens page. The chart sweeps `s′` versus `s`, marks the current
  object distance, and keeps the finite branches separate at an image-at-infinity pole. The
  apparent-depth limit remains a guide/validation example, not a live result row.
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
* **Tests in source.** `tests/test_core.cpp` covers valid and invalid indices/distances, the focal
  state, finite reports, signed images, the plane-interface limit, sweeps and exports. The
  `sphericalRefractionInputsAndExport` interaction case in `tests/test_interaction.cpp` exercises the
  registered page and its changing sweep/export data. The core suite passed in a temporary
  GUI-disabled CMake build; the Qt interaction/export case remains unrun because Qt 6 development
  components are unavailable. Test source is not evidence of a passing GUI build.
* **Implementation scope.** The Qt-free model, report adapter, page, app/report-source registration,
  core regression source and interaction source are present. Screenshot review, accessibility,
  Arabic/RTL review and independent scientific review are still work, not deliverables inferred from
  the code or tests.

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

One experiment at a time. For each proposal accepted for implementation, tailor this checklist to the
current architecture; it is a guide, not a requirement that every page use `ModelPage` or live in
`ModelExperimentPages.cpp` (P1 uses a dedicated `SphericalRefractionPage`).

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
* **P2 decision** — whether an inverse-square *model* (without the removed page's UI) is wanted.
