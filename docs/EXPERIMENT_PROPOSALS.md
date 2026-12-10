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
| 2 | Imaging | Lenses & Mirrors | **partly covered** (see P1) |
| 3 | Dispersion | Prisms | covered |
| 4 | Interference | Wave Interference (double slit) | covered |
| 5 | Diffraction | Single-Slit Diffraction | covered |
| 6 | Gratings | Diffraction Grating | covered |
| 7 | Polarized light | Polarization (Malus & Brewster) | covered |
| 8 | Interference in films | Thin-Film Interference, Newton's Rings | covered (two pages) |
| 9 | Interferometry | Michelson Interferometry | covered |
| 10 | **Light sources** | *none* | **gap — deliberately** |

The optics syllabus is therefore nearly complete: **ten chapters, eleven experiment pages**, with
chapter 8 carrying two. That is worth stating plainly, because it changes the nature of the remaining
work — it is gap-filling and depth, not breadth.

---

## 3. Proposals

### P1 — Refraction at a single spherical surface

**Priority: 1 (recommended).**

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
  * nothing in `src/` calls the two formulas.
* **Equations.**
  * `n_a/s + n_b/s' = (n_b − n_a)/R` (signed R, positive when the centre of curvature is on the
    outgoing side)
  * `m = −(n_a s')/(n_b s)`
  * paraxial Snell: `n_a sin θ_a = n_b sin θ_b`, with `θ` from the surface normal
  * apparent depth as the far-field limit `s → ∞` or `R → ∞`
* **Assumptions.** Paraxial (small angles to the normal); spherical surface; homogeneous isotropic
  media; real refractive indices; light travelling left to right with the standard sign convention
  already used by the app (`real-is-positive`, documented in the reference topics).
* **Inputs.** `n_a`, `n_b` (unitless, > 0, presets from `optics_media`), radius of curvature R (m or
  cm, signed, default +0.10 m), object distance s (m, default 0.30), object height h (cm) to draw the
  image, ray fan angle (0–40°) for the diagram.
* **Ranges / guards.** `n > 0`; `R ≠ 0` (0 is the flat surface, which must say "use Refraction & TIR"
  rather than divide by zero); `s ≠ 0`; the image is at infinity when the denominator
  `(n_b − n_a)/R − n_a/s` vanishes — for air→glass with `R = +0.10 m` that is `s = +0.20 m`, the
  surface's front focal point — and the model must say so instead of returning `inf`; a virtual image
  gets a negative `s'` and a dashed construction — no sign is silently clamped.
* **Outputs.** Image distance `s'`, transverse magnification `m`, the image type (real/virtual,
  upright/inverted, enlarged/reduced), the surface power `Φ = (n_b − n_a)/R` (D) for cross-checking
  against the thick-lens page, and the apparent-depth limit as a sanity row. Chart: `s'` versus `s`
  sweeping the object, with the marker at the current `s` — the same presentation as Lenses & Mirrors.
* **Validation.** Worked values, all checked numerically while writing this:

  | case | result |
  |---|---|
  | air→glass, `R = +0.10 m`, `s = 0.30 m` | `s' = +0.900 m`, `m = −2.000` (real, inverted, enlarged) |
  | same, `s = 0.20 m` (front focal point) | `s' → ∞` — the guard case |
  | same, `s = 0.18 / 0.22 m` | `s' = −2.70 / +3.30 m` — the sign flips through infinity |
  | water `n_b = 1.333`, `R = ∞`, `s = 1.0 m` | `s' = −1.333 m`, apparent depth 3/4 of the real depth |
  | surface power `Φ = (n_b − n_a)/R` | `5.00 D`, cross-checkable against the thick-lens page |

  `R → ∞` must reproduce the flat interface exactly; that is the invariant tying this page to the
  existing Refraction page.
* **Tests.** `pausedWith` for `n_a`, `n_b ∈ {0, −1, NaN, inf}`; `R = 0`; `s = 0`; the infinity case;
  `allFinite` on every report; the `R → ∞` limit reproduces flat-interface `s'` to 1e-9; `m` sign
  behaviour across real/virtual.
* **Cost.** New core model + input struct, canvas, page, ~120 lines of tests, baselines. No new
  translatable strings beyond field labels; every symbol already exists in the `variables` catalog
  (`s`, `s'`, `R`, `n₁`, `n₂`, `m`, `P`).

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
- [ ] no new translatable strings that would need a SQL catalog edit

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
