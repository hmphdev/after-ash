# w24-ridge — break up the giant flat white snow wall + tame ridge highlights (v24)

Worktree `/tmp/opencode/wt/w12-ridge`, branch `w12-ridge`, merged master `2549f65` first
(clean `--no-ff`, commit `merge master 2549f65 into w12-ridge`), then committed
`w24 ridge broken snow patches rock strata`.
Files changed ONLY: `native/src/scene/ridge.cpp`, `native/src/scene/ridge.hpp`.
`world.cpp`, `renderer.cpp`, `environment.cpp`, materials, lights, figures, colliders untouched.

## Problem diagnosed in v23 (`v23_ridge_t2.jpg`, `ridge_lamp_walk23.jpg`)

The connected mountain wall (item 13, mat 3) plus one continuous on-mask mat-4
snow cover (item 14) read in the integrated v23 lighting as **two enormous flat
pure-white polygonal sheets with sharp near-black triangular cutouts** filling
the right / upper-right frame (L 63.2, p90 192.1, snow 14.56%, `ice5` snow
17.31%, TR quadrant snow 41.2% / dark25 45.8% vs p5 6.7% / 8.9%). The snow
quads used a flat `{0,1,0}` normal on a coarse 57x25 grid, so whole sheets lit
uniformly bright; the mat-3 wall had only dark geometric facets, so un-snowed
windows went pure black instead of showing dark-blue-grey rock strata.

## v24 geometry (what changed)

| Area | v23 | v24 |
|---|---|---|
| Mountain wall (item 13, mat 3) | 57x25 regular `(t,s)` grid, 4 stepped faces, 4 ribs, 4 buttresses; single dark facet tone | **85x37 shared `(t,s)` grid** with deterministic in-plane jitter `<0.32` cell (`wallVertex()`, zero at the ledge seam) so quads are skewed angular rock facets instead of a rigid checkerboard; **3 moon-tilted dark-blue-grey strata facet bands** (`strataNormal()`, explicit per-triangle shading normals, CCW winding unchanged: biases `{0.28, 0.50, 0.78}` along `+u` plus `+0.22..0.34` up) lift shadowed rock windows out of pure black; 4 stepped faces, 4 ribs, 4 watertight buttresses unchanged. |
| Snow cover (item 14, mat 4) | ONE connected on-mask set of large quads, flat `{0,1,0}` normals, `+0.08 m` | **49 connected small angular wind-drifted patches** (256 grid cells / 512 tris) from a deterministic brick lattice of shear-rotated jagged diamond drifts (`buildSnowPatchMap()`, greedy 4-neighbour gap guarantees >=1-cell dark mat-3 rock gully between patches). Built on the **exact same jittered `wallVertex()` grid** at `+0.055..0.075 m` (always above the `+/-5 cm` rock jitter, zero floating / buried specks). Per-drift + per-cell facet normals (`driftNormal()`) break flat white slabs into varied wind-scoured tones. Lower boundary still climbs at high `t` so the abyss band stays dark. |
| Wall face coverage (no-GL t=2 raster) | item 13 39.21% / item 14 17.89% → 31.3% snow | item 13 41.39% / item 14 15.38% → **27.1% snow, 72.9% dark textured mat-3 rock** (target 65–75% dark rock). |
| Junction / cliff / walkable ledge | shared `lipYAt(along)` snow/ice seam, 1.06 m flat ledge, 4 buttresses + 5 ice columns, 26+ lip icicles, strictTeal preserved | **all unchanged** (items 0–12, mat order `4 4 23 23 3 3 3 3 3 2 2 23 2 3 4`). |
| Determinism | 7 noise draws + 14 slab + 5 rock + 2 spire Rng slots; items 13/14 hash-only | identical Rng stream; all wall/patch geometry `hash01`-only. 5 colliders byte-identical to v12, figure XZ/Y unchanged. |

## Verification

- **Compile**: `g++ -std=c++17 -O2 -Wall -Wextra -I native/src -c native/src/scene/ridge.cpp -o /tmp/opencode/w24_ridge.o` — rc 0, zero new warnings (only pre-existing `core/image.hpp` `-Wmisleading-indentation`); full `native/make -j4` succeeded (only pre-existing `image.hpp` / unused `parseVec` warnings).
- **No-GL harness** (`/tmp/opencode/w21_btight.cpp`, `/tmp/opencode/w24_patchcount.cpp`):
  - 15 items, exact mat order, **11,296 tris** (<=12k), `firePos=(0,0,0)`.
  - 5 colliders byte-identical to v12: `(-5.4440,0.6373) r=.7875`, `(3.9445,4.9380) r=.9450`, `(-3.8187,-4.4083) r=.5775`, `(0.3988,4.1121) r=.6300`, `(-9.6754,-0.2263) r=.5250`.
  - Figure seating unchanged: hero `1.882205`, companion `1.747630`, origin `1.818951`; figure `s=-0.161/-0.273`; walk band `s[-0.50,0.10]`.
  - CCW grids: item 0 `minNy +0.77152`, item 1 `+0.79441`, item 14 `+0.10599`, `nonUp=0`.
  - **Watertight CCW solids**: cliff(item 11) 560 tris deg=0 open=0 nonMan=0 sameDir=0 vol `+60.892` PASS; 4 buttresses (tail of item 13) 336 tris deg=0 open=0 nonMan=0 sameDir=0 vol `+47.268` PASS.
  - Path clearance `corridorAboveCrest verts=0`; determinism double-build **PASS** (exact mesh pos equality).
  - Patch diagnostic: `snowCells=256 snowTris=512 components=49 minCells=1 maxCells=18`.
- **Real GL shots** (768x432, `AA_SCENE=ridge native/afterash`, integrated master lighting):
  - Determinism twin `w24_ridge_t2.png` vs `w24_ridge_det.png`: identical MD5 `df4836e10255f2e0fbfcd894ddc3b0aa`.

| Metric | v23_ridge | **w24_ridge** | p5 | v23_lamp | **w24_lamp** |
|---|---:|---:|---:|---:|---:|
| overall L / p10 / p90 | 63.2 / 19.1 / 192.1 | **55.9 / 23.7 / 145.0** | 59.5 / 22.5 / 127.1 | 58.8 / 18.0 / 98.7 | **50.0 / 17.4 / 84.2** |
| overall snow% / b170% | 14.56 / 13.90 | **4.19 / 2.94** | 4.44 / 3.33 | 3.81 / 2.95 | **3.29 / 2.59** |
| clip L>=250 % / largest CC | 0.233 / 81 | **0.194 / 100** | 0.001 / 2 | 0.472 / 189 | **0.330 / 71** |
| lower band y>=.72 L / snow% | 37.9 / 1.52 | **39.3 / 1.52** | 37.2 / 0.00 | 53.1 / 1.26 | **48.1 / 1.64** |
| `ice5` RGB | 56.7/81.1/98.1 | **52.8/77.3/94.7** | 43.2/70.6/83.6 | 55.1/76.7/87.0 | **48.7/68.4/77.7** |
| `ice5` L / strictTeal% / snow% | 77.1 / 19.18 / 17.38 | **73.4 / 19.50 / 11.35** | 65.7 / 13.58 / 7.43 | 72.9 / 29.05 / 3.90 | **64.9 / 27.37 / 3.03** |
| TR quadrant (x>.55,y<.65) L / snow% / dark25% | 96.5 / 41.2 / 45.8 | **76.4 / 8.2 / 16.9** | 75.1 / 6.7 / 8.9 | — | — |

Visual read of `w24_ridge_t2.jpg` / `w24_lamp.jpg`: the two enormous flat white polygonal
sheets are gone; the mountain face is ~73% dark textured rock with 3 intermediate
dark-blue-grey strata tone bands and 49 small jagged wind-drifted snow patches with
dark rock channels between them, matching p5's rocky snowy slope structure far more
closely while keeping the broad walkable snow ledge, alternating teal ice / rock
buttresses, long lip icicles and dark navy abyss untouched. StrictTeal stays in the
14–35% `ice5` band (19.5% t2 / 27.4% lamp); lower-band snow stays <2%.

## Remaining world/render-only knobs (NOT edited here)

Geometry is now within the p5 ballpark on snow coverage and wall articulation; remaining
brightness/highlight gaps are world/render knobs:

1. **Residual highlight clipping / p90**: `w24_ridge` p90 145.0 vs p5 127.1 and
   clipped L>=250 0.194% / largest CC 100 px vs p5 0.001% / 2 px (from bright snow
   ledge + brightest drift facets + blizzard streaks). Recommend a **display-referred
   highlight rolloff** in `renderer.cpp` tone mapping (compress L>180 toward ~210)
   rather than global dimming, since lamp cone p99 226.8 is still below p5's 238.
   Optional ridge-only tint trim `materials[4].albedoTint` `{1.05,1.12,1.28}` →
   `~{0.95,1.02,1.16}` or `lights.moonIntensity` ridge `1.05` → `~0.98` if a simpler
   scalar knob is preferred; compensate lamp spot +5–8% to keep cone p99 ~235–240.
2. **Ice face brightness**: `ice5` L 73.4 / snow 11.35% / RGB 52.8/77.3/94.7 vs p5
   65.7 / 7.43% / 43.2/70.6/83.6. Ridge-only `materials[23]` ice tint/sheen ~0.88x
   will bring it onto p5 without touching the courtyard.
3. **TR teal ice presence**: TR quadrant strictTeal 0.9% vs p5 9.0% is a
   camera/composition or ice-cliff extent difference (the teal cliff sits lower-left
   in this locked camera); not a wall-snow issue.
