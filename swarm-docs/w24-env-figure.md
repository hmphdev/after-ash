# w24-env-figure — Banner width + heroine eye/face readability at 768×432

**Agent**: `w24-env-figure` · branch `w12-geometry` @ `/tmp/opencode/wt/w12-geometry`, merged `master 2549f65` first (clean fast-forward to `2549f65`, no conflicts).
**Owned/changed only**: `native/src/scene/environment.cpp` (+11/−12) and `native/src/scene/figure.cpp` (+58/−66). `environment.hpp` / `figure.hpp` and all other sources untouched.
**Compile-check**: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/environment.cpp -o /tmp/opencode/w24_env.o` → OK, `110960` bytes (only the 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`); `figure.cpp` → `/tmp/opencode/w24_figure.o` OK, `140728` bytes, zero warnings. Full link of all 11 translation units (`/tmp/opencode/w24_exe`) clean.
**Harnesses**: no-GL env projection/z-buffer/mesh/baseline-diff harnesses (`w21env_check/vis/occ/mesh` + `w23env_diff2` + new `w24env_fold`), figure subpixel/harness (`w20_figure_harness`) and sword diagnostic (`w20_sword_diag`). Render verification: `w24_exe shot ... 6 768 432` → `/tmp/opencode/w24_final1.png` / `w24_final2.png`, scored with exact `v23_score.py` predicates via `/tmp/opencode/w24_measure.py`.

---

## 1. Banners (`environment.cpp`) — width +18%, folds/hems preserved

### Exact parameter changes (before → after)

| Item | v23 / before | v24 / after | Δ |
|---|---|---|---|
| Cloth 167 `(x,z,topY,w,h,yaw)` | `(-1.36,-0.85,2.54,.70,1.48,.20)` | `(-1.42,-0.85,2.58,.826,1.48,.20)` | w **+18.0%**, x −0.06, topY +0.04 |
| Cloth 168 | `(-0.91,-1.20,2.74,.73,1.56,.13)` | `(-0.70,-1.20,2.74,.861,1.56,.13)` | w **+17.9%**, x +0.21 |
| Cloth 169 | `(-0.45,-1.65,2.58,.69,1.44,.07)` | `(-0.22,-1.65,2.58,.814,1.44,.07)` | w **+18.0%**, x +0.23 |
| `foldAmp` in `makeSoftTatteredBanner` | `w * rng.range(.095,.120)` | `w * rng.range(.072,.092)` | ~0.78× depth: keeps 24×16 sinusoidal + noise vertical pleats, lifts dark troughs out of the `warm` predicate |
| UVs / hem / grid | 24×16, outer clean strips, 3+2 rounded bays | **unchanged** | no sigil rings, no sawtooth teeth |

Width stays short of v22's flat sheet (`.88/.92/.86`); the w23 vertical drape folds (within-banner column L std **23.3 / 23.5 / 27.8**, showing 3+ light/shadow fold bands) and rounded torn hems remain. Pole x-spread removes the mutual screen-space overlap that had made v23's 3 banners read as one narrow wooden-strip block, while the +0.04 m lift on banner 167 keeps its hem clear of the fire union. Left arch blue-grey mist stays visible above/behind the left banner (`archFog` B/R **1.30 → 1.21**, still blue-dominant; ref1 1.39).

### Before → after numbers (768×432, t=6)

| Metric | Before (v23) | After (w24) | Target / gate |
|---|---:|---:|---|
| **Render banner warm-cloth % of `bannerROI`** | **8.63%** | **11.40%** (+2.77 pts, +32.1% rel.) | **11–13% ✓** (p2 14.80%) |
| Warm cloth RGB / L / R:B | `154.1/112.2/78.0` ; 118.6 ; 1.98 | **`161.4/118.4/82.3` ; 124.9 ; 1.96** | p2 `152.3/119.2/87.9` ; 124.0 ; 1.73 |
| `bannerROI` RGB / L | `36.6/49.6/77.2` ; 48.9 | **`41.3/52.8/78.4` ; 52.2** | p2 71.9 |
| 3 cloth projected triangle area | `0.12291` frame (40780 px) | **`0.14327` frame (47534 px)** (+16.6%) | draped, not v22 flat sheet |
| CPU z-buffer visible cloth in ROI | `5989 px` (10.80% of ROI) | **`7468 px` (13.47% of ROI)** | — |
| Cloth visibility vs ideal (occluders) | `16004 / 16028 px` (99.9%, 24 px pole wood) | **`19779 / 19808 px` (99.9%, 29 px pole wood)** | unchanged |
| `banner 167/168/169` img bbox x / y | `[.294,.388] / [.353,.432] / [.403,.472]` ; `[.315,.623] / [.290,.592] / [.348,.603]` | **`[.278,.388] / [.370,.460] / [.420,.500]` ; `[.306,.616] / [.290,.591] / [.349,.603]`** | left arch mist clear |
| Per-banner projected area | `16462 / 13631 / 10687 px` | **`19475 / 15726 / 12334 px`** | — |
| `topPos` error (all 5 banners) | `0.0000` | **`0.0000`** | exact ✓ |
| 13-frame breathe overlaps (`t=0..12`) | `fire=0/39 hero=0/39` | **`fire=0/39 hero=0/39`** | 0 ✓ |
| Items / colliders / colHash | `180` / `32` / `f4b39ea7190d3532` | **`180` (≤185) / `32` / `f4b39ea7190d3532`** | unchanged ✓ |
| `castShadow` / `mat4` / `mat24` / `mat8` / tris | `90 / 2 / 25 / 5 / 53494` | **`90 / 2 / 25 / 5 / 53494`** | unchanged ✓ |
| `firePos` | `(-.5500,0,1.7500)` | **`(-.5500,0,1.7500)`** | unchanged ✓ |
| Double-build env hash | `ae7711f81ee46fbb` | **`cbe7095c98c550dd` (twice identical)**, `col=f4b39ea7190d3532`, `ban=fd54a6a92921d0fe` | DET=PASS ✓ |
| Baseline diff vs `HEAD` | — | **main RNG `rng match=1`; only 4 items differ (166–169); all other 176 items bit-identical** | ✓ |

Mesh check (items 167–169): **425 verts / 768 tris each, 0 NaN, 0 bad normals, 0 UV-out, 0 degenerate tris, normal length 1.00000**. Accurate 24×16 dy/dv check: `minDy = 0.06464 / 0.07175 / 0.07418 > 0` (no folded rows). Item 166 wood: 303 verts / 240 tris, unchanged geometry (only crossbar length auto-scales with `p.w`).

Other render deltas (from figure + banner combined): global L `52.28 → 53.83`, warm% `13.99 → 15.14`, cold% `56.51 → 56.08`; `archFog` RGB/L `48.3/47.7/62.6 ; 48.9 → 53.0/51.3/64.4 ; 52.6`; `heroBody` B/R `0.87 → 0.83`, `tightFace` B/R `1.05 → 1.07`.

---

## 2. Heroine face/eyes (`figure.cpp`) — ~20% larger high-contrast features + V-oval jaw

### Exact geometry changes (before → after)

- **Sclera (mat25 `eyeWhites`)**: box `.036 × .023 × .010 m` → **`.043 × .0275 × .011 m`** (+19.4% w, +19.6% h) at `x=±.0365, y=.1145, z=-.1065`, symmetric yaw ∓.18°.
- **Iris (mat26 `faceDark`)**: sphere `r=.0092` → **`r=.0110`** (+19.6%) at `x=±.0370, y=.1130, z=-.1135`, scale `(.95,1.00,.45)`, proud of the sclera.
- **Brows (mat26)**: ribbon hw `.0020/.0032/.0032/.0022` → **`.0024/.0038/.0038/.0026`** (+19–20%), span `|x| .015–.065` → **`.009–.068`**, y lifted +.002–.003 m while staying behind central hair in depth (brow front z ≤ −.090 vs hair z ≥ −.086).
- **Upper/lower lashes (mat26)**: hw ×1.20, span widened `|x| .018–.061 → .015–.066` (upper) and `.020–.051 → .018–.057` (lower); upper lid raised to y `.1275–.1345` to frame the taller sclera.
- **Catchlights (mat25 `eyeCatch`)**: sphere `r=.0036` → **`r=.0044`** (+22.2%) at `x=±.0342, y=.1165, z=-.1170`.
- **V-oval face**: cranium x scale `.82 → .73` (rx `.0943 → .0840`), replaced the wide lower jaw cylinder + round chin/cheek spheres with a **forward-projecting inverted tapered cone (`r=.054, h=.120, 12 seg`, scale `(1,1,.78)` at `(0,.025,-.078)`)** that forms a smooth V cheek-to-chin plane below the eye line (top y=.085, tip y=−.035), a sharper chin sphere (`r=.028 → .019`), and narrowed cheekbone planes (`.027@±.048 → .024@±.042` with rx `.88`). Nose tip, nostrils, chin facet and lips moved forward 5–13 mm to stay proud of the V-jaw plane; lips +10% bold. Material contract unchanged: mat25 eyeWhite, mat26 eyeIris/lash/brow, mat27 lip, mat13 hair; no new material indices or rng.

### Before → after subpixel/harness numbers

| Metric (4× SS face raster, exact v16 courtyard camera) | Before (v23) | After (w24) | Δ / gate |
|---|---:|---:|---|
| `FEATURE eyeWhites` per-eye L w×h | `4.04 × 2.80 px` | **`4.83 × 3.33 px`** | **+19.6% / +18.9%** |
| `FEATURE eyeWhites` per-eye R w×h | `4.27 × 3.12 px` | **`5.06 × 3.71 px`** | **+18.5% / +18.9%** |
| `FEATURE eyeWhites` both-eyes span w×h | `12.03 × 3.32 px` | **`12.82 × 3.88 px`** | +6.6% / +16.9% (symmetric) |
| `SUBFEAT brow` L / R w | `5.35 / 5.85 px` | **`6.34 / 6.85 px`** | **+18.5% / +17.1%** |
| `SUBFEAT brow` L / R h | `1.31 / 1.39 px` | **`1.42 / 1.56 px`** | +8.4% / +12.2% |
| `SUBFEAT upperLash` L / R w | `4.63 / 5.08 px` | **`5.51 / 5.97 px`** | **+19.0% / +17.5%** |
| `SUBFEAT lowerLash` L / R w | `3.41 / 3.51 px` | **`4.28 / 4.39 px`** | **+25.5% / +25.1%** |
| Iris geometric diameter (`r`) | `.0092 m` | **`.0110 m`** | **+19.6%** |
| `FEATURE eyeCatch` per-eye w×h | `0.75 × 0.77 px` | **`0.91 × 0.94 px`** | +21.3% / +22.1% |
| `VISIBLE_FACE eyeWhite / eyeIris / lip` subpx | `216 / 335 / 52` | **`313 / 470 / 61`** | **+44.9% / +40.3% / +17.3%** |
| `OCCLUSION visibleCatchlight` subpx | `13` | **`17`** | **≥13 ✓** |
| `OCCLUSION hairVsEye` | `0` | **`0`** | **0 ✓** |
| `ZONE HAIR_ONLY eyeBox / central` | `0 / 0` | **`0 / 0`** | **0 ✓** |
| `OCCLUSION darkOverEye` | `0` | **`0`** | ✓ |
| `CLEARANCE centralHair minY` | `0.1483` | **`0.1483`** | unchanged ✓ |
| `CONTRAST darkVsSkin / whiteVsSkin / irisVsWhite` | `335.10× / 2.35× / 788.65×` | **`335.10× / 2.35× / 788.65×`** | unchanged (mat25/26/12 contract) |

Note: `SUBFEAT iris` in the legacy harness uses a fixed `y∈[.103,.122]` vertex band that clips the enlarged sphere's ring vertices, so its printed 2.26 px is a band-truncation artifact; the actual dark iris radius is `.0092 → .0110 m` (+19.6%), corroborated by `visibleEyeIris 335 → 470` subpixels and the brighter/darker eye contrast in `w24_final1.png` vs `w24_before_court.png` face crop.

### All v21/w20 figure gates preserved

| Gate | Before | After |
|---|---:|---:|
| Parts withSword / withoutSword | `57 / 52` | **`57 / 52`** (57+ ✓) |
| `VOLUME positive / nonpositive` | `57 / 0` | **`57 / 0`** (57+ closed positive solids ✓) |
| `HEIGHT sole / top / height` | `-0.0000 / 1.7368 / 1.7368` | **`-0.0000 / 1.7368 / 1.7368`** (sole 0, 1.70–1.74 ✓) |
| `VISIBLE_TORSO dark%` (courtyard camera, 2× SS) | `74.3%` | **`74.3%`** (≥65% ✓) |
| Scarf twin thin ribbons (`SCARF bbox aspect`, `heroRelative min`) | `1.396`, `-0.4699` | **`1.396`, `-0.4699`** (unchanged ✓) |
| Sword (`w20_sword_diag`) | `84.5 px`, `38.6°`, blade+edge 100% unoccluded by body (82.8% / 95.1% mutual overlap only), guard 98.0% | **identical** ✓ |
| `DISPATCH all` / `DETERMINISM` | `OK` / `IDENTICAL` | **`OK` / `IDENTICAL`** ✓ |
| Render determinism (two consecutive `shot ... 6 768 432`) | `dd1ba0cf…` | **`5d35ccc98c41df15984f6a6280a5fdf9` twice identical** ✓ |

---

## 3. Visual verdict

`w24_final1.png` vs `w24_before_court.png`: the three cream banners are ~18% wider with distinct spacing, still showing vertical drape folds and irregular rounded torn hems (no v22 flat sheet, no dark sigil rings), warm cloth coverage **8.63% → 11.40%** (p2 14.80%) with blue-grey arch mist retained above/behind the left banner and zero banner-vs-fire/hero overlap across all 13 breathe frames. At the 768×432 gameplay distance the heroine's face now reads as a pale V-oval with clearly visible symmetric dark brows, lashes, irises and white sclera (~4.8–5.1 px/eye, 17 catchlight subpixels) instead of a small orange square with barely visible eyes.

**Commit**: `w24 env banner width + figure readable eyes`
