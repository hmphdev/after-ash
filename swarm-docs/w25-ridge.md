# w25-ridge — continuous swept snow shelf + rock outcrops, moon-grazed rock facet midtones (v25)

Worktree `/tmp/opencode/wt/w12-ridge`, branch `w12-ridge`; merged master `dff7366`
first (clean `--no-ff`, commit `merge master dff7366 into w12-ridge`), then committed
`w25 ridge connected snow drifts rock midtones, report`.
Files changed ONLY: `native/src/scene/ridge.cpp`, `native/src/scene/ridge.hpp`.
`world.cpp`, `renderer.cpp`, `environment.cpp`, materials, lights, figures, colliders untouched.

## Problem diagnosed in v24 (`v24_ridge_t2.jpg`, `ridge_lamp_walk24.jpg`)

v24 fixed v23's giant flat white sheets and hit the global numbers (p90 119.6 vs p5 127.1,
snow 1.40% vs p5 4.44%, TR L 61.6 vs p5 75.1), but its 49 isolated small angular
mat-4 patches were laid out on a greedy brick lattice with a mandatory >=1-cell dark
rock gap. On the mountain wall that reads as a **regular black-and-white checkerboard /
camo pattern** instead of `p5_precipice.jpg`'s **continuous wind-swept snow shelf**
with irregular dark rock outcrops/crags breaking through it and snow gullies feeding
down toward the ledge. Rock windows were near-black flat polygons adjacent to the
patches, and snow facet normals (`-uDir` bias) left drifts as dim blue-grey tiles
(~L 110–140) instead of bright snow.

## v25 geometry (what changed)

| Area | v24 | v25 |
|---|---|---|
| Wall snow (item 14, mat 4) | 49 isolated angular diamond tiles, `buildSnowPatchMap()` brick lattice, greedy 4-neighbour gap, 256 cells / 512 tris, 49 components, `+0.055..0.075 m` | **Connected wind-swept snow shelf**, `buildSnowMask()`: broad connected snow shoulder just above the ledge (irregular accumulation edge) + **4 elongated diagonal snow ribbons/gullies** (`kRibbons`, along-contour waves, jagged tapered tips, feeding gully linking upper shelf toward the ledge) + **8 sheared elongated dark rock outcrops/crags** breaking through the shelf; **320 cells / 640 tris, 4 connected components** on the exact shared `wallVertex()` grid at `+0.040..0.065 m` (always above the +/-5 cm rock jitter, never floating/buried). No checkerboard or regular lattice. |
| Wall snow coverage | item 13 41.39% / item 14 15.38% of frame (~27% snow, 73% rock) | item 13 37.01% / item 14 19.79% (~**35% snow, 65% dark rock** of visible wall, in target 55–70% rock) |
| Snow facet normals | tilted away from moon (`-uDir`), dim blue-grey tiles | broad 3-tone wind-scoured `driftNormal()` (upward + gently moonward, `-0.18..+0.30` along `+u`, `+0.36..0.64` up) so connected drifts read as bright snow with soft tonal variation instead of flat white or dim camo |
| Rock facet midtones (item 13, mat 3) | 3 `strataNormal` bands (bias `0.28/0.50/0.78 u`, `+0.22..0.34 Y`), very narrow tonal spread | **4 broad moon-grazed strata bands** (bias `-0.18/1.15/2.20/2.80 u`, `+0.06/0.60/1.15/1.45 Y`, connected low-frequency band field), ~45% of faces moon-grazed into dark blue-grey while 26% crevice facets stay deep navy; `lowFade` keeps abyss-adjacent lowest rows dark. Explicit per-triangle normals, CCW winding unchanged. |
| Junction / cliff / ledge | shared `lipYAt(along)` snow/ice/rock seam, 1.06 m flat ledge, 4 buttresses + 5 ice columns, 26+ lip icicles, strictTeal preserved | **all unchanged** (items 0–12, mat order `4 4 23 23 3 3 3 3 3 2 2 23 2 3 4`) |
| Determinism | 7 noise draws + 14 slab + 5 rock + 2 spire Rng slots; items 13/14 hash-only | identical Rng stream; all wall/ribbon/outcrop geometry `hash01`-only. 5 colliders byte-identical to v12, figure XZ/Y unchanged. |

## Verification

- **Compile**: `g++ -std=c++17 -O2 -Wall -Wextra -I native/src -c native/src/scene/ridge.cpp -o /tmp/opencode/w25_ridge.o` — rc 0, zero new warnings (only the 2 pre-existing `core/image.hpp` `-Wmisleading-indentation`); full `native/make -j4` succeeded.
- **No-GL harness** (`/tmp/opencode/w21_btight.cpp`, `/tmp/opencode/w24_patchcount.cpp`):
  - 15 items, exact mat order, **11,424 tris** (<=12k), `firePos=(0,0,0)`.
  - 5 colliders byte-identical to v12: `(-5.4440,0.6373) r=.7875`, `(3.9445,4.9380) r=.9450`, `(-3.8187,-4.4083) r=.5775`, `(0.3988,4.1121) r=.6300`, `(-9.6754,-0.2263) r=.5250`.
  - Figure seating unchanged: hero `1.882205`, companion `1.747630`, origin `1.818951`; figure `s=-0.161/-0.273`; walk band `s[-0.50,0.10]`.
  - Item 14 CCW grid `minNy +0.10640`, `nonUp=0`.
  - **Watertight CCW solids**: cliff(item 11) 560 tris deg=0 open=0 nonMan=0 sameDir=0 vol `+60.892` PASS; 4 buttresses (tail of item 13) 336 tris deg=0 open=0 nonMan=0 sameDir=0 vol `+47.268` PASS.
  - Path clearance `corridorAboveCrest verts=0`; determinism double-build **PASS** (exact mesh pos equality).
  - Snow-mask connected components: `snowCells=320 snowTris=640 components=4 minCells=1 maxCells=196` (v24: 49 components).
- **Real GL shots** (768×432, `AA_SCENE=ridge native/afterash`, integrated master lighting):
  - Determinism twin `w25_t2_v6.png` vs `w25_ridge_det.png`: identical MD5 `c17b16cba3520b15b5194f78a1ee82e5`.

| Metric (t=2 unless noted) | v24_ridge | **w25_ridge** | p5 | v24_lamp | **w25_lamp** |
|---|---:|---:|---:|---:|---:|
| overall L / p10 / p90 | 50.8 / 22.1 / 119.6 | **57.5 / 18.1 / 145.1** | 59.5 / 22.5 / 127.1 | 44.6 / 16.6 / 74.7 | **47.6 / 16.4 / 80.0** |
| overall snow% / strictTeal% | 1.40 / 6.11 | **3.66 / 7.37** | 4.44 / 4.72 | 1.94 / 7.19 | **2.43 / 9.02** |
| clip L>=250 % / largest CC | 0.198 / 96 | **0.212 / 73** | 0.001 / 2 | 0.070 / 69 | **0.063 / 60** |
| TR quadrant L / snow% | 61.6 / 1.23 | **74.1 / 6.73** | 80.8 / 9.32 | 33.8 / 1.44 | **39.1 / 1.47** |
| lower band y>=.72 L / snow% | 38.5 / 1.26 | **37.1 / 1.26** | 37.2 / 0.00 | 42.7 / 0.78 | **44.2 / 0.77** |
| `ice5` L / strictTeal% / snow% | 67.0 / 19.71 / 3.17 | **70.4 / 20.47 / 3.47** | 65.7 / 13.58 / 7.43 | 60.8 / 28.62 / 3.24 | **60.4 / 25.68 / 2.71** |
| `ice5` RGB | 47.4/70.9/86.8 | **50.4/74.3/90.3** | 43.2/70.6/83.6 | 45.1/64.3/72.5 | **45.2/63.8/71.9** |

Visual read of `w25_t2_v4.jpg` / `w25_lamp.jpg`: the 49-tile checkerboard is replaced
by a continuous wind-swept snow shelf with a broad shoulder above the ledge, 4 connected
diagonally drifting ribbons/gullies tapering to jagged points, and elongated dark rock
outcrops breaking through it — organic, directional, ~65% dark rock. Snow coverage
3.66% (p5 4.44%), p90 145.1, TR L 74.1 (p5 80.8), TR snow 6.73% (p5 9.32%), lower
band L 37.1 / snow 1.26%, `ice5` strictTeal 20.5% (t2) / 25.7% (lamp), all in the
required bands. Residual highlight clipping (0.212% / largest CC 73 px) is dominated
by blizzard streaks, unchanged from v24 (0.198% / 96 px).

## Remaining world/render-only knobs (NOT edited here)

Geometry-only normals lift moon-grazed mat-3 rock facets from ~RGB 15/20/30 (L 20)
to ~RGB 21/30/46–26/39/57 (L 30–40) on ~40% of faces, but `materials[3].albedoTint`
in ridge mode (`{0.44,0.49,0.58}`) caps full-moon rock near L 30–35 under the locked
`lights.moonIntensity = 0.90`, so the target ~RGB 35–55 midtones need a ridge-only
albedo lift. Exact recommended ridge-only `world.cpp` knob (verified on a scratch
build with this ridge geometry, courtyard branch untouched):

1. **Rock midtones (primary)**: `materials[3].albedoTint` ridge branch
   `{0.44f,0.49f,0.58f}` → **`{0.90f,1.00f,1.15f}`** (2.0×). Scratch build gave TR L
   **76.1** (p5 80.8), overall snow **3.67%**, p90 **145.1**, lower band L **37.9**,
   and TR rock `L[35,45)` **7.65%** (RGB **28.7/40.8/61.8**) + `L[45,55)` **1.69%**
   (RGB **35.0/49.2/66.8**) while crevices stayed `L[15,25)` RGB **15.2/20.8/32.4**
   (deep navy). Keep `materials[4]` and `lights.moonIntensity` unchanged — trimming
   snow tint `{0.90,0.96,1.10}` → `{0.80,0.86,0.99}` would over-cut snow to ~1.7%.
2. **Optional ice trim**: `ice5` RGB 50.4/74.3/90.3 vs p5 43.2/70.6/83.6; a ridge-only
   `materials[23].albedoTint` ~0.92× and `iceSheen` ~0.94× bring it onto p5 without
   affecting strictTeal (20.5% t2 / 25.7% lamp, in 14–35%).
3. **Highlight clipping / headlamp burst (outside this branch)**: residual clipped
   L>=250 0.212% / 73 px comes mostly from blizzard streak dashes (v24 0.198% / 96 px)
   and is best fixed by capping particle dash length/brightness in `world.cpp` plus a
   display-referred highlight rolloff in `renderer.cpp` rather than dimming ridge snow.
