# w26-ridge — smooth curved snow drifts + readable navy crevices + enriched ice cliff facets

Worktree `/tmp/opencode/wt/w12-ridge`, branch `w12-ridge`; merged master `4827042`
(`42f444f`), final commit **`a36be42`** (`w26 ridge smooth drifts + richer ice facets`).
Files changed ONLY: `native/src/scene/ridge.cpp`, `native/src/scene/ridge.hpp`.
`world.cpp`, `renderer.cpp`, `environment.cpp`, materials, lights, figures, colliders untouched.

## Problem diagnosed in v25 (`w26_base/ridge_t2.png`, MD5 `888323550ebf140903e752bc785047c5` = v25)

1. Snow on the mat-4 wall shelf (item 14) was selected per lattice cell from the wall grid,
   so drift/outcrop borders stepped in 1-cell staircases (sawtooth zigzags) instead of
   p5/p7's wind-tapered curved tongues and wedge tips.
2. `strataNormal()` left too many wall facets near-black (`TR L<25` = 37.0% of the upper-right
   quadrant; overall p10 19.0 vs p5 22.5), while only 7.49% of the quadrant read as
   moon-grazed blue-grey rock.
3. Every mat-23 ice triangle sampled the same fixed UV triangle `(0,0)-(1,0)-(0.5,1)` with
   its flat geometric normal, so the ice cliff read as broad uniform teal planes: `ice5`
   RGB 49.6/74.0/90.5, strictTeal 20.93% (p5 13.58%), narrow per-item facet range
   (cliff p10–p90 44.2–70.2, spread 26.0; apron 38.3–63.5, spread 25.2).

## What changed (only `ridge.cpp` + `ridge.hpp` doc comment)

### 1. Smooth snow drift/outcrop boundaries — `snowFieldAt()` + `buildSnowShelves()`
- Replaced per-cell snow membership with a **continuous signed snow field** on the same
  shared `wallVertex()` lattice (85×37 vertices / 84×36 cells): shoulder band, 4 diagonal
  ribbon/gully fields, 8 sheared-elliptic rock outcrop fields, and the lower-right envelope.
- Ribbon tips now pinch smoothly to curved points (`0.20/0.24` taper, width
  `halfW*1.12*(0.06+0.94*taper)`, smooth `0.42` field edge noise + `0.10` wave), so members
  meet as tapered wedges/curved tongues with no 1-cell stubs.
- Extracted by **marching squares** on the shared wall grid: edge crossings are computed once
  per shared lattice edge (`crossH`/`crossV`), so adjacent cells meet exactly (no cracks or
  T-junctions), with saddle disambiguation and convex 3–5-gon fan triangulation.
- Same `+0.040..+0.065 m` offset above the ±5 cm rock jitter; CCW +Y winding enforced
  (`nonUp=0`, `minNy=+0.11331`); explicit wind-swept `driftNormal()` per triangle; pure
  `hash01`/noise, **no Rng draws**. Item 14 is now 992 tris, **1 connected component**
  (v25: 640 tris / 4 components), total scene 11,776 tris (≤12k).

### 2. Rock crevice lift — `strataNormal()`
- Retuned 4 moon-grazed strata bands to thresholds `<0.08 / 0.44 / 0.84`, u-biases
  `{0.72, 1.20, 2.20, 2.80}`, Y-lifts `{0.52, 0.68, 1.14, 1.45}`, per-facet jitter 0.11,
  and `lowFade` ramp `b0 = 0.08 + (bias-0.08)*fade`, `l0 = 0.22 + (lift-0.22)*fade`
  (`smoothstep((is-4)/6)`) keeping the abyss-adjacent lowest rock rows deep navy.
- Lifted the blackest strata out of near-black into readable dark navy / moon-grazed
  blue-grey while holding lower-band L inside 34–38.

### 3. Ice cliff facet enrichment — `icePatchUV()` + `enrichIceFacets()`
- Applied to mat-23 items **2 (apron), 3 (slabs), 11 (cliff)** only. Positions, triangle
  count, CCW winding and shared edge positions are unchanged; each source triangle is
  re-emitted with 3 unshared render vertices, a **flat explicit shading normal** and a
  patch UV into the existing 12345-seed `iceAlbedo/iceNormal/iceRough` set.
- Deterministic **hash01-only** tone selection (`salt` 17/23/29; **no Rng draws added**):
  - `tone 2` glacial top caps (`g.y > 0.52`): brightest `iceAlbedo` veins (L≈124 at
    uv .533/.096 etc.), normal tilted up + moonward → brighter pale-cyan top planes;
  - `tone 1` lit facets: bright low-rough veins (L≈85–87, G/B≈0.88), tilted up+moonward;
  - `tone 0` mid facets: random small patch from bright/lit/mid/darker veins, jittered
    normal (slightly away from moon) → varied translucent teal planes;
  - `tone -1` dark crevice facets: darkest rough crack patches of `iceAlbedo` (L≈47–57,
    G/B≈0.81–0.84), normal tilted away from moon → readable dark blue recesses.
- Watertightness/volume of the solid ice cliff (item 11) and buttresses (item 13 tail)
  verified unchanged by the no-GL harness.

## Verification

- **Compile-check**: `g++ -std=c++17 -O2 -Wall -Wextra -I native/src -c native/src/scene/ridge.cpp -o /tmp/opencode/w26_ridge.o`
  → rc 0, 0 errors; only the 2 pre-existing `core/image.hpp:23,26` `-Wmisleading-indentation`
  warnings. Object 82,208 bytes, MD5 `3ab2cc618bcbabd9c539217618845d27`.
- **Full build**: `cd /tmp/opencode/wt/w12-ridge/native && make -j4` → rc 0; binary rebuilt cleanly.
- **No-GL harness** (`/tmp/opencode/w21_btight.cpp` → `/tmp/opencode/w26_btight`, output
  `/tmp/opencode/w26_btight.txt`):
  - `items=15 colliders=5`, mats exact `4 4 23 23 3 3 3 3 3 2 2 23 2 3 4`, `totalTris=11776`.
  - 5 colliders byte-identical to v12: `(-5.4440,0.6373) r=.7875`, `(3.9445,4.9380) r=.9450`,
    `(-3.8187,-4.4083) r=.5775`, `(0.3988,4.1121) r=.6300`, `(-9.6754,-0.2263) r=.5250`.
  - Seating unchanged: hero `1.882205`, companion `1.747630`, origin `1.818951`; figure
    `s=-0.161/-0.273`; walk band `s[-0.50,0.10]`.
  - Item 14 (mat 4) 992 tris, CCW grid `minNy=+0.11331`, `nonUp=0`; snow-mesh union-find
    `/tmp/opencode/w26_snowcomp`: 992 tris, **1 component**, 0 tiny components (≤4 tris).
  - Watertight CCW solids: cliff item 11 560 tris `deg=0 open=0 nonMan=0 sameDir=0`
    `vol=+60.892` **PASS**; buttress item 13 tail 336 tris `deg=0 open=0 nonMan=0 sameDir=0`
    `vol=+47.268` **PASS**.
  - `corridorAboveCrest verts=0`; item 11 `s[-2.373,-0.232] minY=-4.209`.
  - Determinism double-build: `det sizes items 15/15 colliders 5/5`, `determinism PASS`.
- **Real GL shots** (768×432, `AA_SCENE=ridge native/afterash`, integrated master lighting):
  - Final t2 `/tmp/opencode/w26/ridge_t2.png` = twin `/tmp/opencode/w26/ridge_t2_det.png`,
    identical MD5 **`c8f2946398338c805279dd4515df58ce`**.
  - Final lamp walk `/tmp/opencode/w26/script/ridge_lamp_walk.png` MD5
    **`1888142c1df7b9c6a4a2ffe0c310fc99`**.
  - v25 baseline `/tmp/opencode/w26_base/ridge_t2.png` MD5
    `888323550ebf140903e752bc785047c5` (matches HANDOFF v25 ridge MD5); baseline lamp
    `d45c18ab07d500dd888d3bd4e1428a74`.

## Exact before → after numbers (`w26_score.py` exact v25 formulas)

| t2 metric (768×432) | v25 baseline | **w26 final** | Δ | p5 ref |
|---|---:|---:|---:|---:|
| overall L / p10 / p90 / p99 | 56.4 / 19.0 / 144.1 / 183.4 | **58.7 / 22.5 / 146.3 / 187.3** | +2.3 / +3.5 / +2.2 / +3.9 | 59.4 / 22.5 / 127.2 |
| overall snow% / strictTeal% / cold% | 3.43 / 7.44 / 71.10 | **4.51 / 7.46 / 79.17** | +1.08 / +0.02 / +8.07 | 4.42 / 4.70 / 76.62 |
| TR quadrant L | 75.0 | **80.1** | +5.1 | 80.8 |
| TR snow% | 6.28 | **10.62** | +4.34 | 9.32 |
| TR blue-grey rock% / RGB | 7.49% / 28.0,41.3,63.1 | **18.42% / 27.3,41.0,62.7** | +10.93pp | 24.27% / 29.9,45.6,60.4 |
| TR crevice (L<25) % / RGB | 37.0% / 14.5,19.8,31.1 | **16.9% / 13.9,19.7,31.5** | −20.1pp | 6.0% / 13.6,22.7,32.7 |
| lower band y≥.72 L / snow% / dark25% | 35.7 / 1.23 / 33.8 | **37.4 / 1.25 / 28.8** | +1.7 / +0.02 / −5.0 | 37.3 / 0.02 |
| `ice5` L / RGB / B/R | 70.0 / 49.6,74.0,90.5 / 1.82 | **70.9 / 50.0,75.0,91.7 / 1.83** | +0.9 / +0.4,+1.0,+1.2 | 65.7 / 43.2,70.6,83.6 / 1.94 |
| `ice5` strictTeal% / snow% | 20.93 / 3.31 | **22.08 / 3.28** | +1.15 / −0.03 | 13.58 / 7.43 |
| `ice5` p10–p90 spread | 121.0 (25.4–146.4) | **119.1 (27.5–146.6)** | −1.9 | 128.7 (17.7–146.4) |
| `iceTeal` p10–p90 spread / dark<45% | 95.5 (55.1–150.6) / 1.5 | **97.0 (53.8–150.9) / 1.7** | +1.5 / +0.2 | 79.6 / 5.7 |

Lamp walk (`ridge_lamp_walk.png`, walk 3 m):

| lamp metric | v25 baseline | **w26 final** | Δ |
|---|---:|---:|---:|
| overall L / p10 / p90 / p99 | 54.7 / 19.1 / 98.3 / 218.7 | **58.4 / 20.7 / 101.1 / 220.3** | +3.7 / +1.6 / +2.8 / +1.6 |
| snow% / strictTeal% / cold% | 4.35 / 8.34 / 63.77 | **4.71 / 8.83 / 68.64** | +0.36 / +0.49 / +4.87 |
| TR L / TR snow% | 49.9 / 3.75 | **54.6 / 4.35** | +4.7 / +0.60 |
| TR rock% / RGB | 3.86% / 34.9,43.5,56.9 | **4.55% / 35.9,44.4,57.9** | +0.69pp |
| TR crevice% / RGB | 41.6% / 15.1,19.2,29.2 | **38.1% / 14.9,19.6,30.4** | −3.5pp |
| lower band L / snow% | 48.4 / 0.59 | **52.2 / 0.68** | +3.8 / +0.09 |
| `ice5` L / RGB / strictTeal% | 78.2 / 62.7,81.6,89.6 / 26.62 | **82.0 / 67.0,85.4,93.1 / 26.18** | +3.8 / +4.3,+3.8,+3.5 / −0.44 |
| `iceTeal` p10–p90 spread / dark<45% | 29.0 (67.5–96.5) / 0.2 | **37.9 (64.5–102.3) / 0.2** | +8.9 |

All required gates hold: overall snow 4.51% (3.5–6%), TR L 80.1 (70–80 band; p5 80.8),
lower band L 37.4 (34–38), lower-band snow 1.25% (<3%), `ice5` strictTeal 22.08% (14–24%),
`ice5` RGB 50.0/75.0/91.7 (near/above p5 43.2/70.6/83.6), TR crevice 16.9% vs 37.0% (p5 6.0%).

### Per-item mat-23 facet spread (t2, exact item-id map; pixel counts unchanged)
| item | metric | v25 | **w26** | Δ |
|---|---|---:|---:|---:|
| 2 apron (590 px) | L mean / p10 / p90 / p95 | 54.8 / 38.3 / 63.5 / 65.8 | **57.0 / 37.3 / 76.4 / 82.7** | +2.2 / −1.0 / +12.9 / +16.9 |
| 2 apron | RGB | 26.7,61.0,75.3 | **27.3,63.7,77.9** | +0.6,+2.7,+4.6 |
| 3 slabs (2768 px) | L mean / p50 / p90 / p95 | 70.1 / 57.7 / 85.1 / 204.8 | **68.5 / 56.9 / 82.6 / 206.6** | −1.6 / −0.8 / −2.5 / +1.8 |
| 11 cliff (26680 px) | L mean / p5 / p50 / p95 | 62.8 / 40.1 / 59.4 / 80.5 | **63.6 / 38.6 / 58.7 / 91.9** | +0.8 / −1.5 / −0.7 / +11.4 |
| 11 cliff | p10–p90 spread | 26.0 (44.2–70.2) | **38.4 (42.2–80.6)** | **+12.4** |
| 11 cliff | RGB | 28.5,71.0,82.7 | **29.1,71.8,83.6** | +0.6,+0.8,+0.9 |

Cliff facets now span L 38.6–91.9 (was 40.1–80.5) with brighter top planes and deeper blue
recesses; apron p90/p95 rose +12.9/+16.9 while its p10 stayed dark, widening the apron facet
spread 25.2 → 39.1.

## Visual read

- **t2**: wall snow now terminates in smooth curved tongues and tapered wedges over the dark
  rock outcrops (no 1-cell stair-step edges); the mountain face reads as navy rock with
  moon-grazed blue-grey facets and fewer black holes; the mat-23 apron/slabs/cliff show
  distinct bright pale-cyan glacial top planes, mid teal facets and dark blue recesses.
- **lamp walk**: snow shoulder brightens naturally with the headlamp cone, crevices stay
  readable dark navy rather than pure black, and the ice columns show stronger facet
  contrast in the cone (iceTeal spread 29.0 → 37.9).
- Ledge, figure seating, shared `lipYAt()` seam, 5 colliders, item/mat order and all
  watertight solids are unchanged.

## Artifacts

- Code: `/tmp/opencode/wt/w12-ridge/native/src/scene/ridge.cpp`, `ridge.hpp` (commit `a36be42`).
- GL shots: `/tmp/opencode/w26/ridge_t2.png`, `/tmp/opencode/w26/ridge_t2_det.png`,
  `/tmp/opencode/w26/script/ridge_lamp_walk.png`; baseline `/tmp/opencode/w26_base/ridge_t2.png`,
  `/tmp/opencode/w26_base/script/ridge_lamp_walk.png`.
- Scores: `/tmp/opencode/w26_final_score.txt` (`w26_score.py`); harness
  `/tmp/opencode/w26_btight.txt`; compile-check `/tmp/opencode/w26_ridge.o`,
  `/tmp/opencode/w26_compile.log`; snow-mesh union-find `/tmp/opencode/w26_snowcomp.cpp`.
- Earlier backups: `/tmp/opencode/w26/ridge_v2_final_candidate.cpp`,
  `ridge_v2_trial1.cpp` (final), `ridge_v2_trial2.cpp`, `/tmp/opencode/w26/ridge_smooth_v1.cpp`.
