# Physics Guide

A theory-first companion to the app's **12 experiment pages**. The 11 articles cover the physical models, symbol definitions, derivations, equations, assumptions, domain limits, and worked checks; the polarization article covers both the Malus and Brewster pages. The equations explain what the simulator calculates—not replace the lab manual or the instructor's sign convention.

## Experiment articles

1. [Refraction and total internal reflection](refraction.md)
2. [Lenses and mirrors](lenses-mirrors.md)
3. [Prisms and dispersion](prism.md)
4. [Young's double-slit interference](double-slit.md)
5. [Polarization](polarization.md)
6. [Single-slit diffraction](single-slit.md)
7. [Diffraction grating and resolving power](grating.md)
8. [Thin-film interference and colour](thin-film.md)
9. [Michelson interferometer](michelson.md)
10. [Newton's rings](newton-rings.md)
11. [Thick lens and aberration](thick-lens.md)

## Reading the equations

- Unless an article says otherwise, angles are measured from a normal or optical axis as defined in that article. The UI generally accepts degrees; equations may use radians internally.
- Refractive index is dimensionless. Wavelengths and distances must use compatible units inside each equation; the app's input suffixes (`nm`, `mm`, `cm`, `m`, `µm`) indicate the UI boundary.
- Symbols such as `m`, `M`, `N`, and `n` are reused in different experiments. Use the definitions on the current page, not a symbol's meaning in another experiment.
- “Ideal” equations state assumptions. The app marks several results as approximations; a correct algebraic result is not automatically a complete model of a real apparatus.

For a student-facing quick start, see the [English guides](../en/index.md) and [Arabic guides](../ar/index.md). For implementation details, see the [developer guide](../developer-guide/README.md) and [architecture/project map](../ARCHITECTURE.md). The general Formula Solver catalogue is data-driven and separate from these 11 experiment articles; this folder explains the equations used by the experiment screens.

> **Review note:** These pages are explanatory documentation, not an independent scientific certification. Check the stated assumptions and lab convention with the course instructor before using them as a report reference.
