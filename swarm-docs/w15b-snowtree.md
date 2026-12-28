# w15b-snowtree — round-15b full snow-load tree polish

Agent: `w15b-snowtree` · worktree `/tmp/opencode/wt/w12-geometry` (branch `w12-geometry`).
Merged `master 4d5c6d1` first (fast-forward from `0902ef9`).
Owned/changed: `native/src/render/geometry.cpp` (+120/-54 lines) and `native/src/scene/environment.cpp` (tree placement block only). `native/src/render/geometry.hpp` untouched — exact `SnowTreeMesh { Mesh bark; Mesh snow; }` / `makeSnowTree(Rng&, float)` contract preserved, local seed Rng preserved, 1 caller draw.

Problem addressed (from coordinator's 768×432 landscape renders `v15_court.jpg`, `v15_tree_near3.jpg`, `v15_tree_near.jpg`): v15 snow caps read as thin bright crescent arcs and the dark bark trunk/boughs disappeared against the dark background.

## 1. Geometry changes (`geometry.cpp`)

- **Broad overlapping snow tier skirts** (new `addSnowSkirt`, 10-sided closed CCW solid per tier, 80 tris/tier): a trunk-centred domed snow mantle with a scalloped, drooping, overhanging rim whose lobes track the tier's actual bough azimuths and reaches. Adjacent bough snow caps now merge into broad laden white tiers; undulating rim + exposed drooping branch tips keep the ragged wind-swept silhouette. Planar UVs in `[0,1]`.
- **~2× snow cap vertical thickness** (`rvUp`): `lerpf(.021,.013)H` → `lerpf(.042,.026)H`; lower lip ratio `0.38×th` → `0.26×th` (~0.7×); cap half-width `1.55×rb` → `2.75×rb × (.82 + .42·sin(πu))` (~1.8× average, flared broadest at mid-bough). Wind-scoured thin caps reduced from 20% to 14% and eased to `0.55..0.75×`.
- **Full upper-trunk/leader snow mantle**: replaced the tiny `t=.91..1.025` hood with a 5-station 6-sided closed snow sleeve wrapping the whole upper trunk `t=.60..1.025`, radius `(1.40·trunkR + .022H) × {1.00,1.25,1.30,.95,.16}` — a continuous white spire joining the tiers.
- **Thicker crotch/tip/fork snow clumps**: crotch `lerpf(.021,.013)H` → `lerpf(.036,.022)H` (1.7×, height 1.35×), tip `lerpf(.017,.011)H` → `lerpf(.028,.018)H` (1.65×), fork cap `0.010H` → `0.020H` (2×).
- **Substantial bark silhouette**: trunk flare `.055H`→`.072H`, body `.030H`→`.041H`, leader min `.0045H`→`.0062H` (~1.35×); bough base radius `lerpf(.018,.011)H` → `lerpf(.0245,.0150)H` (1.36×); buttress radius `.014..021H` → `.019..028H` (~1.35×).
- **Bough density**: `tiers` `irange(4,6)` → `irange(5,6)`; `nBough` `round(lerp(6,3))` → `round(lerp(7,3.6))`; missing-bough chance `.11` → `.08` (broken tiers retained).
- **Triangle budget management**: snow caps M 6→5, clumps M 5→4, skirts N 12→10 (no loss of load volume; keeps worst-case under 6000 tris).

Snow signed volume for the representative tree (`Rng(0xACED0B01), h=3.6`) rose `+0.1208 → +2.8903` (≈24×); bark `+0.1230 → +0.2382` (≈1.94×).

## 2. Placement (`environment.cpp:1256..1288`)

| Tree | Old (x,z,h) | New (x,z,h) | New pos (x,y,z) | NDC bbox (768×432) | dFire |
|---|---|---|---|---|---|
| 0 (mat5 bark + mat4 snow) | `(-8.2,-5.8,3.9)` | `(-5.4,-5.8,3.7)` | `(-5.40, 0.101, -5.80)` | `x[-0.416,-0.238] y[+0.413,+0.967]` | 8.97 m |
| 1 (mat6 bark + mat4 snow) | `( 7.2,-5.8,4.1)` | `( 5.4,-5.8,3.8)` | `( 5.40, 0.056, -5.80)` | `x[+0.437,+0.698] y[+0.266,+0.919]` | 9.61 m |
| 2 (mat6 bark + mat4 snow) | `(-6.6,-9.4,4.5)` | `(-6.6,-9.4,4.0)` | `(-6.60,-0.141, -9.40)` | `x[-0.389,-0.195] y[+0.520,+1.054]` | 12.69 m |

Two trees pulled into the left/right arch flanks (clear of boulders by +0.54 m / +0.37 m, clear of hero `x≈+0.05` and fire `x≈-0.12`, still background perimeter), third remains far-left backdrop; crowns fully in frame except the backdrop tip at `y 1.054`. Grounded at `groundHeight - .10` with local Rng per tree (`0xACED0B01 + i*977`).

## 3. No-GL harness results

### Single-tree geometry (`w15b_tree_harness`, 5 seeds h 2.8–4.6 m)
Representative `tree0(h=3.6)`: bark `v=4686 t=1562`, snow `v=9954 t=3318`, **total 4880 tris**; bark bbox `[-1.086,1.226]×[-0.123,3.585]×[-1.163,1.102]`, snow bbox `[-1.307,1.387]×[0.295,3.692]×[-1.298,1.235]`; UV `[0,1]`; signed volumes `+0.2382 / +2.8903`.
All 5 trees: `degen=0 badIdx=0 nonUnit=0 normalMismatch=0 openEdges=0 badWindingEdges=0 maxNrmErr=0.00e+00 minArea>=1.05e-06` → watertight outward-CCW closed solids with exact flat facet normals.
Determinism: bark/snow hashes identical on double-build; caller Rng advances exactly 1 draw. Max tris over 5 samples **5116 ≤ 6000**.
80-tree stress (`w15b_tree_stress`, 80 seeds, h 2.2–5.4 m): **3412..5460 tris, 0 failures**, all finite, positive bark+snow volumes.

### Environment (`w15b_tree_env_harness2`, seed `12345 ^ 0xA25B`, vs true v14 base `19b217c`)
- Items **168** (≤170) / colliders **32** / banners **2** / `firePos` exact `(-0.55,0,1.75)`; cast-shadow 78→84; total tris 36 244→49 312.
- Collider hash `7febf8ffb3892fc7`, banner hash `a1726f7f2367bc40` — **bit-identical** to v14.
- Determinism double-build **PASS** (`e92e8bdd1d50db83` both builds).
- First 162 v14 items: **161/162 bit-identical**; item 112 (broken pier) has 18/504 mesh pos floats differing by 1 ULP (<1e-7 m) purely from compiler FMA-contraction codegen caused by adding the tree block in the same TU (verified: compiling both TUs with `-ffp-contract=off` yields 0 differences; zero source edits to any v14 primitive).
- Grounding gaps (world y minus `groundHeight`): bark min `-0.2540 / -0.2673 / -0.2889 m`; trunk-collar gap ranges `[-0.102,-0.005]`, `[-0.105,+0.026]`, `[-0.117,+0.035] m` → **0 floating collars (>0.08 m)**; snow lowest-vertex gaps `+0.0596 / +0.0211 / +0.0627 m` (<0.08 m); 0 non-unit normals on all 6 tree items.

### 768×432 screen-space coverage (exact camera replica, z-buffered software raster, `w15b_tree_coverage`)
| Tree | v15 snow px | v15 bark px | v15 snow fraction | w15b snow px | w15b bark px | w15b snow fraction | w15b screen bbox |
|---|---|---|---|---|---|---|---|
| 0 | 734 | 861 | 0.460 | **3415** | 948 | **0.783** | `x[224,292] y[7,131]` (69×125 px) |
| 1 | 1164 | 1531 | 0.432 | **5046** | 1319 | **0.793** | `x[552,651] y[17,159]` (100×143 px) |
| 2 | 540 | 731 | 0.425 | **1290** | 268 | **0.828** | `x[236,308] y[0,94]` (73×95 px) |

Snow pixel counts up 2.4–4.7×, total tree silhouette up 2.4–2.7×, and snow now covers ~78–83% of visible tree pixels (was ~43–46%) — broad laden white tiers instead of thin arcs. Row-profile counts confirm continuous multi-pixel snow bands down each crown.

## 4. Compile / artifacts

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/render/geometry.cpp -o /tmp/opencode/w15b_tree_geo.o` — **OK, 0 warnings**.
- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/environment.cpp -o /tmp/opencode/w15b_tree_env.o` — **OK** (only 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).
- Re-exported `/tmp/opencode/snow_tree.obj` + `.mtl`; harnesses `/tmp/opencode/w15b_tree_{harness,stress,env_harness2,coverage}`. No GL render or full build run.

Note: coordinator is separately lifting the `mat5`/`mat6` bark tint in `world.cpp`; this work does not touch `world.cpp`.
