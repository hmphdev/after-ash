# w26-env — Separated draped banners + palisade stake tip alignment

**Agent**: `w26-env` · branch `w12-geometry` @ commit **`0970541`** (`w26 env separated draped banners`, on top of merged master `4827042`) in `/tmp/opencode/wt/w12-geometry`.
**Owned/changed only**: `native/src/scene/environment.cpp` (+18/−5). `environment.hpp` and all other sources untouched (`git status` clean after commit).

**Compile-check**: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/environment.cpp -o /tmp/opencode/w26_env.o` → rc 0, **112,920 bytes**, MD5 **`ce3dcf07a9e245a00e2e534e78236887`** (identical to the env object in the clean full build). Only the 2 pre-existing `-Wmisleading-indentation` warnings in `native/src/core/image.hpp:23,26`; none from `environment.cpp`.

**Full clean build + render check**: all 11 TUs rebuilt from current source into `/tmp/opencode/w26_geo_priv/final_obj` → `/tmp/opencode/w26_geo_priv/final_afterash` (562,480 bytes); renders `/tmp/opencode/w26_geo_priv/final.png` and `final2.png` are identical MD5 **`ca2d3138dfd47ac7813e16dd3ae1162f`**, equal to cand9 render; no shared `/tmp/opencode/w26_build` artifacts used for final evidence.
**Baseline validation**: HEAD (`env_head.cpp`, pre-edit) rebuilt with the same clean build renders `/tmp/opencode/w26_geo_priv/base.png` = **`5e5c5908732d1a0b66fbf777c925cf6a`**, bit-identical to authoritative `shots-out/v25_court_t6.png`.

---

## 1. Three separated draped banners (`environment.cpp`)

### Exact pole changes (before → after)

| Pole | Baseline (v25) `x, z, topY, w, h, yaw` | w26 final `x, z, topY, w, h, yaw` |
|---|---|---|
| 0 (left) | `-1.42, -0.85, 2.58, .826, 1.48, .20` | **`-1.74, -0.62, 2.94, .52, 1.32, .20`** |
| 1 (mid) | `-0.70, -1.20, 2.74, .861, 1.56, .13` | **`-0.90, -0.90, 3.22, .54, 1.43, .12`** |
| 2 (right) | `-0.22, -1.65, 2.58, .814, 1.44, .07` | **`0.03, -1.18, 3.06, .53, 1.34, .04`** |

Poles now stagger in X (`-1.74 / -0.90 / +0.03 m`) and Z (`-0.62 / -0.90 / -1.18 m`), with ~10% top-height variation (`2.94 / 3.22 / 3.06 m`) and narrower cloths (`.52 / .54 / .53 m` wide, `1.32 / 1.43 / 1.34 m` tall). Same local `Rng` seeds (`poleRng 0xACED0D01`, cloth `0xACED0E01 + i*977`); `makeSoftTatteredBanner` untouched: each cloth remains 24×16 grid (425 verts / 768 tris), clean weathered-strip UVs, no sigils, deep vertical folds, catenary top sag and irregular rounded hems. `topPos` unchanged offset math.

### No-GL camera projection / mutual screen-overlap harness

`/tmp/opencode/w26_geo_priv/check.cpp` (+ baseline `base_check` / `final_check.txt`; exact courtyard camera 768×432):

| Metric | Before (v25) | After (w26) |
|---|---|---|
| Banner 0 bbox `x / y` (normalized) | `[0.279,0.386] / [0.307,0.616]` | **`[0.257,0.331] / [0.225,0.507]`** |
| Banner 1 bbox `x / y` | `[0.364,0.463] / [0.291,0.592]` | **`[0.362,0.428] / [0.185,0.468]`** |
| Banner 2 bbox `x / y` | `[0.418,0.501] / [0.349,0.603]` | **`[0.464,0.520] / [0.245,0.489]`** |
| **Pair 0–1 mutual overlap px** | **1270** | **0** |
| **Pair 0–2 mutual overlap px** | 0 | **0** |
| **Pair 1–2 mutual overlap px** | **2981** | **0** |
| Pair 0–1 / 0–2 / 1–2 bbox X gap px | `-16.8 / +24.9 / -34.0` | **`+23.5 / +102.0 / +27.4`** |
| Raster mask px (0/1/2) | `9126 / 8282 / 6148` | **`5602 / 5166 / 4047`** |
| Raster ROI px (0/1/2) | `1304 / 5300 / 3138` | **`0 / 5166 / 3987`** |
| Projected cloth area total | `0.14213` (47,155 px) | **`0.08932`** (29,634 px) |
| `topPos` error (all banners) | `0.0000` | **`0.0000`** (all 5) |
| 13-frame breathe overlaps (`t=0..12`) | `fire=0/39 hero=0/39` | **`fire=0/39 hero=0/39`** |

Pixels: mask 0 bbox `x[198,253] y[97,218]`; mask 1 `x[278,328] y[80,201]`; mask 2 `x[357,399] y[106,210]` — both ROI-contributing cloths fully inside banner ROI `(0.36,0.10)-(0.80,0.48)`, left arch mist clear.

### Render measurement (768×432, `t=6`, authoritative world.cpp)

`/tmp/opencode/w26_geo_priv/measure.py` (exact v24/v25 score predicates):

| Metric | Before (v25_court) | After (w26) | Target / gate |
|---|---:|---:|---|
| **Banner warm-cloth % of ROI** | `10.50%` | **`12.82%`** | **10–13% ✓** |
| **Warm cloth RGB** | `175.7 / 135.1 / 98.2` | **`164.0 / 123.4 / 87.0`** | **155–170 / 120–132 / 86–96 ✓** (p2 `152/119/88`) |
| Warm cloth L / **R:B** | `141.1 / 1.79` | **`129.4 / 1.88`** | **R/B 1.75–1.90 ✓** (p2 1.73) |
| `bannerROI` L | `51.8` | **`52.5`** | — |
| Global L / B/R | `54.26 / 1.12` | `51.91 / 1.16` | court band L 50–60, B/R 1.1–1.4 ✓ |
| Global warm / cold / snow / lowerSnow | `16.92% / 55.54% / 1.97% / 1.04%` | `15.55% / 55.36% / 1.75% / 0.66%` | — |
| `archFog` L / B/R | `61.5 / 1.22` | `57.3 / 1.29` | left arch mist visible ✓ |
| Warm pool `% / radEq / centroid / r<120 / r<1.2R` | `9.78% / 101.6 / (.478,.885) / 50.5% / 49.9%` | `9.78% / 101.6 / (.478,.885) / 50.8% / 50.2%` | unchanged ✓ |
| `heroBody` L / B/R | `77.8 / 0.83` | `70.3 / 0.87` | — |

### Mesh fold / sag diagnostics (before → after, items 167/168/169)

All three banner meshes stay 24×16 (768 tris each), monotone rows (`minDy > 0`), pleated (`zRange > 0`), catenary sag positive, rounded hems, `pleatZeroCross=0`:

| Item | `minDy` | `zRange` | `topSag` (m) | `topNotchMin` |
|---|---|---|---|---|
| 167 | `0.06464 → 0.05765` | `0.2314 → 0.1457` | `0.0662 → 0.0591` | `2.4341 → 2.7663` |
| 168 | `0.07175 → 0.06577` | `0.1818 → 0.1103` | `0.0550 → 0.0504` | `2.6849 → 3.1555` |
| 169 | `0.06713 → 0.06247` | `0.1435 → 0.0859` | `0.0777 → 0.0723` | `2.5023 → 2.9877` |

(Fold depths scale with the narrower cloths; sag remains 3.36–4.82% of height, 0.050–0.072 m.)

---

## 2. Palisade stake tip cone alignment (`environment.cpp:880-893`)

Both palisades (2 × 9 = 18 stakes) previously placed cones at `{lx, h + .13f, 0}`, while `transformed()` rotates each mesh about its own local centre; with tilt up to ±0.28 rad the cone stayed on an unrotated vertical offset and visibly detached from the tilted shaft. Fixed with the same Euler and pure-axis offset, **zero extra RNG draws**:

```cpp
Vec3 axis = Mat4::fromTRS({0, 0, 0}, {0, yawJ, tilt}, {1, 1, 1})
                .transformPoint({0, 1, 0});
Vec3 tipCtr = Vec3{lx, h / 2.f, 0} + axis * (h / 2.f + .13f);
darkWood.push_back(transformed(makeCone(.105f, .28f, 6),
                               tipCtr, {0, yawJ, tilt}, {1, 1, 1}));
```

No-GL mesh-extraction harness (`align.cpp`, reads actual `env.items[51/52]` and `[54/55]` transformed vertices; cone apex = mean of 7 apex verts, base centre = bottom-cap centre, cylinder top centre = top-cap centre): error is `|coneCentre − (cylTopCentre + axis*0.13)|` (cone centre is intentionally 0.13 m up the shaft axis from the cylinder top centre).

| Metric (18 stakes) | Before | After |
|---|---:|---:|
| Palisade 1 max alignment error | `2.650e-01 m` | **`4.768e-07 m`** |
| Palisade 2 max alignment error | `2.980e-01 m` | **`1.192e-07 m`** |
| Worst alignment error | **`2.980e-01 m`** | **`4.768e-07 m` (< 1e-5 ✓)** |
| Perpendicular-offset error range | `3.078e-01 m` max | **`4.965e-07 m` max** |
| Literal `|coneCtr − cylTopCtr|` range | `0.13001 … 0.30962 m` | **`0.13000 … 0.13000 m`** |
| Axis direction residual | `0.0198°` | `0.0280°` (float vertex noise) |

Zoomed render crop (`/tmp/opencode/w26_geo_priv/palisade_zoom_before_after.png`, 2.5× crop of 768×432 before/after): before shows cones offset/floating beside tilted shafts; after all 18 conical tips sit nested and axially aligned on their shafts. No visual artifacts at either palisade.

---

## 3. Preserved contracts / determinism

| Gate | Before | After |
|---|---|---|
| Items (≤185) | `180` | **`180`** ✓ |
| Colliders / `colHash` | `32 / f4b39ea7190d3532` | **`32 / f4b39ea7190d3532`** ✓ |
| Main RNG state after `buildEnvironment` | `d50a5fee8afd0d49` | **`d50a5fee8afd0d49`** ✓ (identical draws/order) |
| `firePos` | `(-0.5500, 0.0000, 1.7500)` | **same** ✓ |
| Material counts `mat8/mat4/mat24`, tris, castShadow | `5 / 2 / 25`, `55734`, `90` | **same** ✓ |
| Banner count / `topPos` error | `5 / 0.0000` | **`5 / 0.0000`** ✓ |
| Double-build env / banner hashes | `577d8db22ce6503a / 6465e17d531c75c2` | **`7f749546e0973fa0` twice / `540e3cec977bf570`** `DET=PASS` ✓ |
| Render determinism | `5e5c5908732d1a0b66fbf777c925cf6a` | **`ca2d3138dfd47ac7813e16dd3ae1162f`** (priv binary twin, clean full-build twin, final2 all identical) ✓ |

**Artifacts**: `/tmp/opencode/w26_geo_priv/{final.png,final2.png,base.png,compare_before_after.jpg,palisade_zoom_before_after.png,palisade_before_after.png,final_check.txt,before_check.txt,align_before,align_after,final_afterash}`; compile-check `/tmp/opencode/w26_env.o` (`ce3dcf07a9e245a00e2e534e78236887`).

**Visual verdict**: three previously merged slab-like banners now read as three separate hanging cream cloths with ~23–28 px of visible background between bboxes (zero mutual pixel overlap), individual catenary top dips, deep folds and rounded torn hems; warm-cloth coverage 12.82% / RGB 164/123/87 / R/B 1.88 sits inside the p2-driven target window, left arch mist stays visible, and both palisades' conical stakes tips follow their tilted shafts. **Commit `0970541`** on `w12-geometry`.
