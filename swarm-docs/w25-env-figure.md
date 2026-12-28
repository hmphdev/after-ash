# w25-env-figure — Flagstone crevice snow, soft banner top drape, slimmer heroine brows

**Agent**: `w25-env-figure` · branch `w12-geometry` @ `/tmp/opencode/wt/w12-geometry`, merged `master dff7366` first (clean fast-forward `ed38b0a..dff7366`, no conflicts).
**Owned/changed only**: `native/src/scene/environment.cpp` (+105/−26) and `native/src/scene/figure.cpp` (+41/−31). `environment.hpp` / `figure.hpp` and all other sources untouched.
**Compile-check**: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/environment.cpp -o /tmp/opencode/w25_env.o` → OK, `112784` bytes (only the 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`); `figure.cpp` → `/tmp/opencode/w25_figure.o` OK, `140744` bytes, zero warnings. Full isolated build of all 11 TUs → `/tmp/opencode/w25geo_exe` (562432 bytes; `game/world.o` bit-identical to authoritative `/root/After-Ash/native/obj/game/world.o`), render determinism `shot ... 6 768 432` twice identical MD5 `e581535be6ab39e2269b2369b8591630`.
**Harnesses**: no-GL env projection/z-buffer/mesh/baseline-diff harnesses (`w21env_check`, `w21env_vis`, `w21env_occ`, `w21env_mesh`, `w23env_diff2`, `w24env_fold`, new `w25geo_topdiag`), figure subpixel/harness (`w20_figure_harness`) and sword diagnostic (`w20_sword_diag`). Render scored with exact `v24_score.py` predicates via `/tmp/opencode/w25geo_measure.py`.

---

## 1. Ground (`environment.cpp`) — +22 cold-snow flagstone crevice slivers + 6 dark chips

### Exact changes

| Item | Before (v24) | After (w25) | Δ |
|---|---|---|---|
| `crev[38]` mat24 snow seam slivers | `16` | **`38`** (`+22` indices 16..37) | 16 → 38 thin `makeRock(1,sr)` slivers, `len .30–.46m`, `wid .050–.064m`, y `groundHeight+.018`, scale y `.048`, yaw following flagstone joints |
| `peb[16][3]` mat3 dark pebble chips | `10` | **`16`** (`+6`) | added `(-1.75,2.05)`, `(1.55,1.85)`, `(-2.65,.90)`, `(2.55,.70)`, `(-2.55,-2.65)`, `(1.95,-3.15)` — `r .032–.040m`, clustered along new snow seams |
| Placement rule | fire pool + arch approach | **+22 focused around fire perimeter (cool left/right shadow bands) and the three arch column bases** | all new slivers projected ≥150 px from warm-pool centroid `(360,381)` (radEq 97 px), so the radial warm fire shadow fan and warm pool stay untouched |
| RNG / colliders / shadow | local seeds `0xACED1401 + i*977`, `0xACED1501 + i*977`; 32 colliders; `castShadow=false` on all 3 merged craft items | **unchanged seeds for existing indices; new indices continue same local streams** | main rng stream untouched (`rng match=1`) |

### Before → after numbers (768×432, t=6, authoritative master world.cpp)

| Metric | Before (v24) | After (w25) | Target / gate |
|---|---:|---:|---|
| Items / colliders / colHash | `180` / `32` / `f4b39ea7190d3532` | **`180` (≤185) / `32` / `f4b39ea7190d3532`** | unchanged ✓ |
| `castShadow` / mat4 / mat24 / mat8 / tris | `90 / 2 / 25 / 5 / 53494` | **`90 / 2 / 25 / 5 / 55734`** (+2240 tris, no new casters) | fan intact ✓ |
| Warm pool `% / radEq / centroid / r<120 / r<1.2R` | `8.92% / 97.1 / (.468,.882) / 48.4% / 49.5%` | **`8.92% / 97.1 / (.468,.882) / 48.4% / 49.5%`** | **unchanged** ✓ (radEq ~97) |
| Snow% global / lower-half (`y≥0.45`) / `y≥0.5` | `1.77% / 1.91% / 1.68%` | **`1.93% / 2.20% / 1.99%`** | **1.2–2.5% ✓** |
| Global L / warm% / cold% / B/R | `52.24 / 16.24% / 46.11% / 1.07` | **`52.79 / 16.22% / 46.42% / 1.07`** | cold +0.31 pts only ✓ |
| `archFog` L / B/R | `60.1 / 1.18` | **`61.0 / 1.18`** | left arch mist visible ✓ |
| Double-build env hash | `cbe7095c98c550dd` | **`577d8db22ce6503a` twice identical**, `col=f4b39ea7190d3532`, `ban=6465e17d531c75c2` | DET=PASS ✓ |
| Baseline diff vs `HEAD` | — | **main RNG `rng match=1`; only items 166–169 (banners) and appended merged items 177/178 differ; all other 174 items bit-identical** | ✓ |

---

## 2. Banners (`environment.cpp`) — soft catenary top sag + irregular pleats

`makeSoftTatteredBanner` keeps the 24×16 grid, 425 verts / 768 tris, clean-strip UVs, 3+2 rounded torn hem bays, no sigils and local Rng only. Additions:

- **Top sag**: shallow asymmetric catenary `sag = h * rng.range(.028,.042)` × `sin(pi*u)^1.35 * (1 + skew*(u-.5))`, plus 3 small varied cosine-shoulder top-edge notches (`c ∈ [.20,.80]`, `hw ∈ [.040,.075]`, `d = h * .006–.015`), faded down the cloth by `v^5`. Both pole attachment corners (`u=0,1`) stay at exactly `y=+h/2`; centering now uses the pinned max-y row so `topPos` error stays `0.0000`.
- **Irregular folds**: phase warp `uw = u + warpA*sin(2pi*u+wPhase) + .018*sin(4pi*u+fPhase2)` (`warpA .030–.060`), fold count `2.65–3.35 → 2.35–3.55`, smoothed per-column amplitude `colAmp .72–1.28` × `(.88+.12*sin(5.1u+fPhase))`, keeping `foldAmp = w*.072–.094`. Pleats no longer read as evenly spaced vertical strips.

### Before → after numbers (768×432, t=6)

| Metric | Before (v24) | After (w25) | Target / gate |
|---|---:|---:|---|
| Top-edge drop (measured max of top row, 167/168/169) | **`0.0000 m` (rigid straight)** | **`0.0662 / 0.0550 / 0.0777 m`** (3.66–5.18% of h) | soft drape ✓ |
| `topPos` error (all 5 banners) | `0.0000` | **`0.0000`** | exact ✓ |
| Banners / mesh / UVs / hem | `3 / 24×16 / clean strips / rounded tears` | **identical** | ✓ |
| Mesh check (167/168/169) | `425 verts / 768 tris`, 0 bad, 0 UV-out, 0 degen, nrm 1.00000 | **identical; 0 NaN, 0 bad normals, 0 UV-out, 0 degenerate tris** | exact ✓ |
| Accurate 24×16 `minDy` (rows monotone) | `0.06464 / 0.07175 / 0.07418 > 0` | **`0.06464 / 0.07175 / 0.06713 > 0`** (no folded rows) | ✓ |
| `zRange` / `xRange` (167/168/169) | `0.2625/0.2693/0.1708` ; `0.8579/0.8239/0.8077` | **`0.2314/0.1818/0.1435`** ; **`0.8495/0.8964/0.8332`** | varied pleat depth ✓ |
| 3 cloth projected triangle area | `0.14327` frame (47534 px) | **`0.14213` frame (47155 px)** (−0.8%) | — |
| CPU z-buffer visible cloth in ROI | `7468 px` (13.47% of ROI) | **`7358 px` (13.27% of ROI)** | — |
| Cloth visibility vs ideal | `19779 / 19808 px` (99.9%, 29 px pole wood) | **`19266 / 19305 px` (99.8%, 39 px pole wood)** | unchanged ✓ |
| Banner bbox x / y (167/168/169) | `[.278,.388]/[.370,.460]/[.403,.472]` ; `[.315,.623]/[.290,.592]/[.349,.603]` | **`[.279,.386]/[.364,.463]/[.418,.501]`** ; **`[.308,.616]/[.292,.592]/[.359,.603]`** | left arch mist clear ✓ |
| 13-frame breathe overlaps (`t=0..12`) | `fire=0/39 hero=0/39` | **`fire=0/39 hero=0/39`** | 0 ✓ |
| **Render banner warm-cloth % of `bannerROI`** | **10.51%** | **10.55%** | **10–13% ✓** (p2 14.80%) |
| Warm cloth RGB / L / R:B | `168.5/127.3/90.0 ; 133.3 ; 1.87` | **`175.6/135.1/98.1 ; 141.0 ; 1.79`** | p2 `152/119/88 ; 124.0 ; 1.73` |
| `bannerROI` L | `53.5` | **`54.3`** | p2 71.9 |

---

## 3. Heroine brows / cheeks (`figure.cpp`) — ~16% thinner, steeper brows + slimmer V jaw

### Exact geometry changes (before → after)

- **Brows (mat26 `faceDark`)**: station half-height `hw` `.0024/.0038/.0038/.0026/.0010 → .0020/.0032/.0032/.0022/.00085` (**−15% to −18% thickness**), station y `.1425/.1465/.1490/.1480/.1440 → .1405/.1450/.1490/.1490/.1450` — inner end lowered 2 mm and outer shoulder lifted 1 mm, increasing the inner→outer tilt from `6.5 mm / 40 mm ≈ 9.2°` to `8.5 mm / 40 mm ≈ 12°` with a lifted (unwilted) outer wing for a sharper p3 expression. `ht` trimmed slightly `.0036→.0032`, `.0043→.0038`, `.0034→.0030`.
- **Eye dark mass compensation**: iris `r .0110 → .01122` (+2.0%) and upper/lower lash `hw` ×1.07 (`.0029/.0036/.0029 → .0031/.0039/.0031`, `.0013/.0017/.0012 → .0014/.0018/.0013`) so the slimmer brows do not reduce the eye's dark subpixel count below 450.
- **Cheek taper**: inverted V jaw cone radius `.054 → .050` (−7.4%); cheekbone spheres `.024@±.042, scale(.88,.66,.50) → .022@±.039, scale(.84,.68,.52)` (−8.6% outer cheek width), narrowing the flat cheek plane while leaving the proud eye plane (sclera/iris/lashes/catchlights) untouched.

### Before → after subpixel/harness numbers (4× SS face raster, exact v16 courtyard camera)

| Metric | Before (v24) | After (w25) | Δ / gate |
|---|---:|---:|---|
| `SUBFEAT brow` L w × h | `6.34 × 1.42 px` | **`6.32 × 1.24 px`** | local hw −16%; bbox h −12.7% |
| `SUBFEAT brow` R w × h | `6.85 × 1.56 px` | **`6.82 × 1.64 px`** | local hw −15.6%; angled span raises R bbox h slightly |
| `FEATURE eyeWhites` L / R w × h | `4.83×3.33 / 5.06×3.71 px` | **`4.83×3.33 / 5.06×3.71 px`** | unchanged |
| `SUBFEAT upperLash` L/R w | `5.51 / 5.97 px` | **`5.51 / 5.97 px`** | unchanged span |
| **VISIBLE_FACE `eyeWhite`** | **313** | **302** | **≥300 ✓** |
| **VISIBLE_FACE `eyeIris`** | **470** | **458** | **≥450 ✓** |
| `VISIBLE_FACE` lip / skin | `61 / 3739` | **`61 / 3756`** | — |
| **OCCLUSION `visibleCatchlight`** | **17** | **16** | **≥13 ✓** |
| **`OCCLUSION hairVsEye` / `darkOverEye`** | **0 / 0** | **0 / 0** | **0 ✓** |
| **`ZONE HAIR_ONLY` eyeBox / central** | **0 / 0** | **0 / 0** | **0 ✓** |
| `CLEARANCE centralHair minY` | `0.1483` | **`0.1483`** | unchanged ✓ |
| `CONTRAST darkVsSkin / whiteVsSkin / irisVsWhite` | `335.10× / 2.35× / 788.65×` | **unchanged** | mat12/25/26/27 contract ✓ |

### All v21/w20 figure gates preserved

| Gate | Before | After |
|---|---:|---:|
| Parts withSword / withoutSword | `57 / 52` | **`57 / 52`** |
| `VOLUME positive / nonpositive` | `57 / 0` | **`57 / 0`** (57 closed positive solids ✓) |
| `HEIGHT sole / top / height` | `-0.0000 / 1.7368 / 1.7368` | **`-0.0000 / 1.7368 / 1.7368`** (sole 0, 1.70–1.74 ✓) |
| `VISIBLE_TORSO dark%` | `74.3%` | **`74.3%`** (≥65% ✓) |
| Scarf twin thin ribbons (`aspect`, `heroRelative min`) | `1.396`, `-0.4699` | **`1.396`, `-0.4699`** |
| Sword (`w20_sword_diag`) | `84.5 px`, `38.6°`, blade+edge `82.8% / 95.1%` unoccluded by body, guard `98.0%` | **identical** ✓ |
| `DISPATCH all` / `DETERMINISM` | `OK` / `IDENTICAL` | **`OK` / `IDENTICAL`** ✓ |
| Render determinism (two consecutive shots) | `976096cc…` | **`e581535be6ab39e2269b2369b8591630` twice identical** ✓ |

---

## 4. Visual verdict

`w25geo_court.jpg` vs `v24_court.jpg`: banner tops now dip in a shallow catenary with small irregular notches between the pole rings instead of forming a rigid straight horizontal block, and the vertical pleats vary in width and depth while warm cream coverage holds at **10.55%** (10–13%) with rounded torn hems and visible blue-grey arch mist. In the cool blue shadow bands around the fire perimeter and arch bases, **22 additional thin mat24 snow slivers** trace flagstone seams alongside **6 new dark pebble chips**, bringing lower-half snow **1.91% → 2.20%** while leaving the warm pool **8.92% / radEq 97.1**, the radial fire shadow fan, colliders **32 / `f4b39ea7190d3532`** and item count **180** exactly unchanged. The heroine's brows are ~16% slimmer and steeper for a sharper expression, the cheek taper is subtly narrower, and every eye/body/sword/determinism gate passes.

**Commit**: `w25 env flagstone crevices banner sag + figure brows`
