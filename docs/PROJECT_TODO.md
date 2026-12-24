<img width="1920" height="1080" alt="Screenshot_20261223_171414" src="https://github.com/user-attachments/assets/db0af6ef-cad5-41c2-9382-9d6651c86dba" /># PHY104 Optical Assistant — Project To-Do

A practical roadmap of **open work only**. Remove items when completed; Git history and `LESSONS.md` preserve the record of resolved work. Section numbers are stable; gaps indicate closed sections. Start with §12 for concrete repository-review findings, then work through the broader quality and release sections.

## 2. Arabic localization and scientific language

- [ ] Have a fluent scientific-Arabic reviewer check screens, dialogs, menus, tooltips, validation messages, and experiment explanations.
- [ ] Review Arabic terminology for consistency and scientific correctness.
- [ ] Review RTL screenshots, punctuation, mixed Arabic/Latin equations, numeric entry, accessibility labels, and clipping at common window sizes.
  - Visual pass over the Arabic baselines (2026-12-15; layout follow-up 2026-12-23): catalog gaps closed (chart axis/legend labels, mirror/lens register classifications including the m-sign lines, thick-lens signed-radii and chart labels, the grating order-list mark with Arabic number agreement, coherence unified on الترابط and virtual image pinned to وهمية in the glossary). Layout: canvas labels sit on plates, the thick-lens caption cluster is spread out, chart legends clear the axis caption, Michelson captions keep their symbol with the last word, and status segments elide instead of clipping. Remaining from that pass: symbol+Arabic label pairs whose symbols dangle at the line edge under bidi (inherent to mixed runs), and a human screen-reader pass.
- [ ] Keep equations, symbols, units, and standard notation readable and consistent; use Arabic prose where appropriate.

## 3. README and GitHub project landing page

- [ ] Have a native speaker proofread the Arabic README; keep project naming, links, and release details current.
- [ ] Update the GitHub repository description, topics, About links, and release links. This needs a repository admin: an automated `gh repo edit` attempt returned HTTP 403 (“Resource not accessible by integration”). Ready-to-run form:
  `gh repo edit movdy2/Physics_Optical_Assistant --description "PHY104 Optical Assistant — a free, offline optics lab & study companion (C++20 / Qt 6, Windows & Linux) with interactive wave/geometric-optics experiments, a formula solver and a full Arabic RTL interface." --add-topic qt6 --add-topic cpp20 --add-topic optics --add-topic wave-optics --add-topic interference --add-topic diffraction --add-topic polarization --add-topic simulation`
- [ ] Suggested topics to complement the existing `cpp-programming`, `physics`, `physics-simulation`: `optics`, `education`, `qt6`, `cpp20`, `arabic`, `rtl`, `desktop-application`.

## 5. Experiments and scientific validation

- [ ] Prioritize experiment additions by curriculum relevance and learning value; implement one experiment at a time with clear inputs, visualization, explanations, and report/export support. See `EXPERIMENT_PROPOSALS.md` for proposals and source-checked assumptions.
- [ ] Independently validate existing and new experiment calculations, the formula solver, and reports. Check equations, units, signs, angle conventions, assumptions, input limits, and boundary/limiting cases against trusted sources or independent derivations.
- [ ] Document model limitations, correct confirmed physics errors, and add regression tests before release.
- [ ] Add unit, regression, and interaction tests for each new experiment, including invalid inputs and limiting cases.
- [ ] Keep experiment controls, plots, diagrams, reports, and terminology consistent across the app.

### Experiment-specific follow-up from screenshot reviews
 
---

3. **Wave plates and polarization** — Add quarter-wave and half-wave plates to show how linear, circular, and elliptical polarization change. This would extend Malus and Brewster into a small polarization lab.
----


rbuild the formla solver ui  from scratch 
make sure no confelct 
make the grpah btter and show 
make explain  the sptes show on latex 

make the svg higer quitly 

make newotn rings have small black outline  

add shine glory anmtion on newtin rings  when  run the exp 


make the expmrent  panel show same like result panle clear and no confelct on the buttons 

rebuild any page form scrtach if need it 

 rechk for the phyiscs sinftc things 
 and impove the expmrent exprens
 fix the movable mouse on pirsm 
add the rest parmter on every exp 

#### Thin-Film Interference
- [ ] Improve ray, layer, thickness, refractive-index, boundary, and phase-reversal labels.
- [ ] Improve spectrum axes, wavelength marker, reflectance readout, and swatch size.
- [ ] Ensure Reflection, Transmission, and Colours modes have clear selected states; improve controls/presets/uncertainty layout and action feedback.

#### Thick Lens & Aberration
- [ ] Visually review lens/ray visibility, labels, zoom/pan, and scale/not-to-scale indication across supported window sizes.
- [ ] Improve graph axes, curve explanation, current-point marker, limits, and live updates.
- [ ] Make controls accessible while scrolling; synchronize sliders/numeric inputs and clarify radius signs/ranges.

#### Diffraction Grating
- [ ] Group and clarify right-panel controls and units/ranges.
- [ ] Improve ray fan/angle/order labels and angular-screen distinction; keep graph readable as order count changes.

#### Single-Slit Diffraction
- [ ] Improve slit/screen/axis/minimum labels and make the central maximum width clear. Ensure scale matches parameters or mark the drawing schematic.
- [ ] Improve graph angle range/units and mark central maximum and first minima; provide a useful adjustable range for side lobes.
- [ ] Explain Incident Wave, Intensity Scale, and Geometry Model options; synchronize numeric inputs, sliders, and units.

## 6. UI/UX and GUI quality

- [ ] Review navigation, forms, focus, validation, results, notes, and export flows. Treat prior audit/CI results as historical evidence, not verification of a new patch.
- [ ] Test keyboard focus order beyond the sidebar, result reading, dark/light palettes, forced-colors mode, and screen-reader announcements.
- [ ] Refine page hierarchy, typography, spacing, labels, control sizing, action clarity, resizable layouts, and loading/empty/success/error feedback.
- [ ] Preserve keyboard and screen-reader access; verify English and Arabic RTL.
- [ ] Review all 16 database themes, including the Nour El Ain family, including semantic colors and hover/pressed/selected/focus/disabled/success/warning/error/link/chart states. Preserve palette identity; update contrast/state tests, `docs/THEMES.md`, and reviewed screenshots.
- [ ] Audit supported minimum and standard window sizes, 125–150% scale, and Arabic RTL. Check clipping, truncation, overlays, focus, touch targets, and chart/diagram labels; add focused regression tests for confirmed defects.
- [ ] Walk through input → validation → result → notes → export. Inspect Dashboard, Notes, calculator, and dense controls in fresh captures; ensure labels/units, axes, actions, focus, and feedback are clear.
- [ ] Verify older observations in `docs/UI_AUDIT.md` against a fresh build. Recheck Dashboard headings, Refraction/TIR legend, Study Hub constants, empty states, draggable-ray targets, Calculator keypad/scrolling, and Notes toolbar/split view in compact/wide captures and English/Arabic.
- [ ] Visually review the docked Equation Lab keyboard at 1280×800 and collapsed-sidebar minimum size. Confirm usable editor/variable-table heights and Escape focus restoration; consider a resizable dock only if review shows need.
- [ ] Visually review sidebar hierarchy, expanded/collapsed states, selected/hover/focus, footer/status, LTR/RTL, light/dark, and high-DPI behavior; confirm 224 px expanded width and 1080×700 expanded minimum.
- [ ] Visually review Nour El Ain body-text ink in both variants; verify readability before release.

### Study Hub
- [ ] Make Chapters, Notes, and Optical Setups tabs consistent in width, alignment, and selected state; improve page spacing and responsive behavior.
- [ ] Improve chapter list readability/selection and constants table name/value association.
- [ ] Improve study-material list readability; eliminate unintended horizontal scrolling and make search/filter easy to find.
- [ ] Improve selected-note heading/metadata, distinguish Key Points and Equations, and verify equation rendering.
- [ ] Improve setup list, diagram scale/labels, explanatory grouping, and Export PNG placement.
- [ ] Test all tabs, long titles/equations/constants, window sizes, and unintended scrolling.

### Formula Solver
- [ ] Standardize value/unit fields, placeholders, and inline validation; verify unit conversions.
- [ ] Improve helper-text contrast, selected-formula state, and primary/secondary action hierarchy.
- [ ] make a grpah that show the visuatlan data about the formal
- [ ]   

### Themes
- [ ] Ensure switching themes updates the entire app; test all themes and semantic states.
- [ ]  make font color not be yellow and make it match the whloe theme
- [ ]   dont make a at all color flilter it  make it clear and change the object color like the lies on exp fonts else ...
- [ ] on sloraized theme
- [ ] make font color not be yellow and make it match the whloe theme 
- dont make a at all color flilter it  make it clear and change the object color like the lies on exp fonts else ...
- after doing this delte sloraized theme and take its plaet and replaced with nour elan
- make the nosloraizedrd theme copy it and make it for nour eland and after it delte the nord
- get anmtion for static lines on movable place on exp
- remove the thikns  line on the  expment controls 
make it show like the result screen small line around the   expment controls  andd all with same color 
make the  expment controls  show same as result panel  remove this dark thiknes line around the panel


z<img width="1920" height="1080" alt="Screenshot_20261223_151549" src="https://github.com/user-attachments/assets/1b5fb7c8-014e-46e4-9954-c7ebda4bf401" />

<img width="1920" height="1080" alt="Screenshot_20261223_170407" src="https://github.com/user-attachments/assets/e56cb6d5-0437-4e61-97fd-49b718b11cb1" />
<img width="340" height="846" alt="Screenshot_20261223_150301" src="https://github.com/user-attachments/assets/95061a82-2cad-48f5-8c61-d33e0764af0f" />


<img width="1920" height="1080" alt="Screenshot_20261223_152053" src="https://github.com/user-attachments/assets/c7a77d08-8dc9-44dd-a716-ef51953d2995" />
<img width="1920" height="1080" alt="Screenshot_20261223_163420" src="https://github.com/user-attachments/assets/8188bc21-6ff7-42f5-afd8-285083bc0da4" /><img width="1920" height="1080" alt="Screenshot_20261223_151549" src="https://github.com/user-attachments/assets/4737a984-6e12-4015-b49d-b176fc5e1ea7" />


<img width="1920" height="1080" alt="Screenshot_20261222_025606" src="https://github.com/user-attachments/assets/a2f5d2b3-d9a2-4e65-8add-c88ae9fb1c25" />
<img width="1920" height="1080" alt="Screenshot_20261222_025639" src="https://github.com/user-attachments/assets/844405a3-56e9-4d0c-bd3c-47e75031f780" />
<img width="1920" height="1080" alt="Screenshot_20261222_031150" src="https://github.com/user-attachments/assets/7c06b66a-483d-4eb7-bee6-875f1043456a" />
<img width="1920" height="1080" alt="Screenshot_20261222_061026" src="https://github.com/user-attachments/assets/cb8ba388-4fe6-4453-abff-9b3d86ce69e7" />
<img width="1920" height="1080" alt="Screenshot_20261222_061038" src="https://github.com/user-attachments/assets/63f6b700-5555-4db3-9896-0f6cb4a47e07" />
<img width="1920" height="1080" alt="Screenshot_20261222_061042" src="https://github.com/user-attachments/assets/36c94b59-0893-48f1-a6ae-1fd0fa299a0f" />
<img width="1920" height="1080" alt="Screenshot_20261222_061055" src="https://github.com/user-attachments/assets/275259db-d54f-48c0-bfa9-6531c00c68ff" />
<img width="1920" height="1080" alt="Screenshot_20261222_061100" src="https://github.com/user-attachments/assets/8bd4356f-f1b2-468a-b5a4-d17cbcd759b5" />
<img width="1920" height="1080" alt="Screenshot_20261222_061146" src="https://github.com/user-attachments/assets/bbb53435-2979-4cf4-9965-65bd6f3a74fb" />
<img width="1920" height="1080" alt="Screenshot_20261222_144902" src="https://github.com/user-attachments/assets/f37f62bf-eb87-465b-b73b-45cabfccff8e" />
<img width="1920" height="1080" alt="Screenshot_20261222_151153" src="https://github.com/user-attachments/assets/9a1d65d8-5a13-4ecc-939c-29b5e43f930a" />
<img width="1920" height="1080" alt="Screenshot_20261222_151242" src="https://github.com/user-attachments/assets/8d658f94-d2af-4c9b-bf93-5be2c5377bba" />
<img width="1920" height="1080" alt="Screenshot_20261222_234439" src="https://github.com/user-attachments/assets/bdf9c00b-3ce8-4f6c-8e81-f596f50d6149" />
<img width="1920" height="1080" alt="Screenshot_20261222_234457" src="https://github.com/user-attachments/assets/b6cabc05-5cbc-4918-b361-c62300e59137" />
<img width="1920" height="1080" alt="Screenshot_20261223_021441" src="https://github.com/user-attachments/assets/211bb1cd-c4aa-4cb2-a888-4be26ac580c8" />
<img width="1920" height="1080" alt="Screenshot_20261223_021450" src="https://github.com/user-attachments/assets/0cfb0c42-c8d7-407e-83f8-a2d9e4134661" />
<img width="1920" height="1080" alt="Screenshot_20261223_021852" src="https://github.com/user-attachments/assets/7f728d2c-9f1e-4132-818d-52c3c40531d9" />
<img width="1920" height="1080" alt="Screenshot_20261223_021906" src="https://github.com/user-attachments/assets/28b7810a-4bf9-4857-9c8a-fa7c7290db5f" />
<img width="1920" height="1080" alt="Screenshot_20261223_050614" src="https://github.com/user-attachments/assets/09f7a342-b04c-47d6-a905-4a3ea8a9669e" />
<img width="1920" height="1080" alt="Screenshot_20261223_051402" src="https://github.com/user-attachments/assets/bd872d7f-4bc7-4a8e-8f51-ccb32497569e" />
<img width="1920" height="1080" alt="Screenshot_20261223_051402-1" src="https://github.com/user-attachments/assets/253d6dc0-034e-4de1-af8c-af43e56bff7b" />
<img width="1920" height="1080" alt="Screenshot_20261223_051413" src="https://github.com/user-attachments/assets/42e77ba1-eab2-46f7-bd97-c22611961523" />
<img width="1920" height="1080" alt="Screenshot_20261223_055527" src="https://github.com/user-attachments/assets/567de024-098d-457e-92f9-663e4448756b" />
<img width="356" height="868" alt="Screenshot_20261223_145154" src="https://github.com/user-attachments/assets/9fc00631-721f-4e0c-80f8-a789afdd43a4" />
<img width="340" height="846" alt="Screenshot_20261223_150301" src="https://github.com/user-attachments/assets/86b6d65d-14c0-4ccb-a9b7-17596be2b383" />
<img width="1920" height="1080" alt="Screenshot_20261223_151246" src="https://github.com/user-attachments/assets/d3438140-bd90-491c-8c04-64c1ae59b428" />


- 
- 
<img width="1920" height="1080" alt="Screenshot_20261223_163947" src="https://github.com/user-attachments/assets/98747643-5225-4eaf-891a-641926f6de78" />
<img width="1920" height="1080" alt="Screenshot_20261223_170400" src="https://github.com/user-attachments/assets/fce51b1f-5c97-4f6a-a230-371b78d4d7b1" />

## 7. Architecture and design

- [ ] Keep architecture decisions and the architecture map in `docs/ARCHITECTURE.md` current when design changes.

## 8. Packaging and operating systems

- [ ] **Nix:** maintain flake/package definitions; verify reproducible build/run instructions, runtime assets, and real desktop integration on x86_64/aarch64.
- [ ] **Arch:** maintain PKGBUILD/source metadata; verify dependencies, install paths, desktop entry, and clean package build/install.
- [ ] **Flatpak:** verify launcher, display, file dialogs, portals, and desktop integration on a real system; offscreen launch is not sufficient.
- [ ] **Windows:** verify installer and portable package startup on a clean Windows machine, plus install/reinstall/uninstall behavior.
- [ ] Keep package metadata and supported-version claims consistent with CMake, Qt requirements, release notes, and README.
- [ ] Run relevant package smoke tests in CI and report platform limitations accurately.

## 9. Release screenshots

- [ ] Capture screenshots from the final release-candidate build, not mockups.
- [ ] Refresh README cover and representative English/Arabic, experiment, notes, and calculator images.
- [ ] Review image quality, theme consistency, RTL, privacy, file size, and descriptive alt text.

## 11. Sustainable project growth

- [ ] Improve discoverability with an accurate README, useful releases/screenshots, and complete installation instructions.
- [ ] Invite feedback from PHY104 students, instructors, and physics educators; convert recurring needs into scoped issues.
- [ ] Share releases in relevant communities without spam or artificial engagement.

## 12. Repository review findings

- [ ] Run remaining unit and Equation Lab regressions in an equipped Qt build environment. The current GUI-disabled core build and four CTest checks pass locally; `interaction_tests`, `data_tests`, and `ui_tests` remain unavailable without Qt 6 development components. The last Qt run, workflow run 50865799112 on `d131e4a`, failed UI/interaction checks and screenshot comparison; it predates the current worktree and does not validate it. Re-run Qt CI on the exact updated PR revision.
- [ ] Verify Windows release artifacts and startup on a clean Windows machine.
- [ ] Verify Nix CI and desktop integration on a real system.
- [ ] Verify Flatpak desktop integration using `packaging/flatpak/io.github.movdy2.PhysicsOpticalAssistant.yml`; record results in packaging docs.
- [ ] Verify GitHub Pages settings and published site in a real browser. CI passed, but available GitHub integration returned 404 for the Pages API.
- [ ] Re-run Qt-backed data/UI/interaction tests and screenshot baseline review on the exact release candidate; historical test results do not certify later changes.

## Definition of done for a release

- [ ] Data migration is tested and user data is protected.
- [ ] Physics changes have documented assumptions and passing regression tests.
- [ ] English and Arabic interfaces are reviewed in LTR and RTL.
- [ ] Themes meet readability and contrast expectations.
- [ ] Supported platform packages build and launch; desktop integration limitations are recorded.
- [ ] README, repository landing page, release notes, and screenshots describe the shipped version accurately.
- [ ] No known critical UI/UX issue or unreviewed file removal remains.
- [ ] App builds and runs without known errors or regressions.
