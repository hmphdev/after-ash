# w15-snowtree — snow-laden conifer asset (PBR bark + sculpted snow loads)

Agent: `w15-snowtree` · worktree `/tmp/opencode/wt/w12-geometry` (branch `w12-geometry`).
Merged `w12-env` commit `19b217c` (v14 env) first, then `master 502f499` (already an ancestor after the fast-forward).
Files owned/changed (**purely additive**, 3 files, 433 insertions, 0 deletions):
- `native/src/render/geometry.hpp` **lines 44–50** (comment + `SnowTreeMesh` struct line 49, `makeSnowTree` declaration line 50).
- `native/src/render/geometry.cpp` **lines 679–804** (anonymous-namespace tube/facet/clump helpers), **lines 806–1072** (`makeSnowTree`). Pre-existing code lines 1–678 and 1074–1111 byte-identical to HEAD `19b217c`.
- `native/src/scene/environment.cpp` **lines 1256–1286** (3-tree placement block appended at the end of `buildEnvironment`, just before `return env` at line 1288). Lines 1–1255 byte-identical to `19b217c` (all v14 work intact).

Exact contract implemented:
```cpp
struct SnowTreeMesh { Mesh bark; Mesh snow; };
SnowTreeMesh makeSnowTree(Rng& rng, float height);
```

## 1. Asset construction (`geometry.cpp:679–1072`)

Not a green cone with white paint — a weathered, wind-swept conifer with two matching closed-solid meshes:

- **Trunk (bark)**: 10-station 7-sided faceted tube along a slightly crooked, wind-swept spine (lean + mid-height sway + wind drift); exponential root flare `0.055H*exp(-15t) + 0.030H*(1-0.92t)^1.28`, capped at `0.0045H` leader; shared per-angle flute jitter `0.86..1.14` for bark ridges; closed bottom/top caps; bottom sunk to `-0.02H`. Plus **5 flared root buttresses** (3-station 5-sided tapered spurs reaching `0.068..0.095H`, tips sunk to `-0.032H`).
- **Branch tiers (bark)**: `rng.irange(4,6)` irregular tiers from `0.205H` to `0.855H`, each with `6..3` boughs (azimuth jitter `±0.30` rad, tier phase random, ~11% boughs omitted for broken silhouette, wind-aligned length bias, upward pitch at root + quadratic tip droop `0.24..0.44 × len`, lateral wind sweep). Every bough is a closed 4-station 5-sided tapered elliptical solid; ~28% of lower boughs carry a forked 3-station 4-sided twig.
- **Sculpted snow loads (snow)**: every bough gets a **thick 4-station 6-sided domed cap** sitting on top of the bark bough (domed upper half `rvUp = 0.013..0.021H`, flattened overhanging lower lip `rvDown = 0.38×rvUp`, width `1.55×` bough radius for soft overhang, bottom overlapping the bough top so no seam; 20% of boughs get a wind-scoured thinner cap `0.45..0.68×`). Forked twigs carry their own 3-station 5-sided snow cap. Each bough also has a **crotch snow clump** wedged at the trunk junction and a **drooping tip snow clump** past the branch tip (`addSnowClump`, 3-station 5-sided squat lumpy closed solid). Upper leader gets a snow hood plus 2 trunk-crook clumps. Zero smooth spheres.
- **Normals / UVs / winding**: `emitFacet` emits flat per-triangle CCW-outward normals from `(b-a)×(c-a)` (matching `makeRock` / `emitPolyhedron` convention), with `u × v == -axis` tube frames so side/cap winding is outward. All UVs in `[0,1]`, aspect-correct per solid: bark U wraps circumference, V runs along trunk/bough axis (wood grain is vertical in `tex.wood`); snow U runs along the bough (`uvAlongU=true`, so `tex.snow` wind streaks follow the branch), V across the cap; cap UVs planar in `[0,0.55]`.
- **Determinism / RNG**: `makeSnowTree` draws exactly **1 value** from the caller's `Rng` (`rng.next64()`) and derives a private local stream from it + `(llround(height*1000)*0x9E3779B97F4A7C15)`. `environment.cpp` passes a **per-tree local Rng** (`0xACED0B01 + i*977`), so the shared environment Rng stream is never touched.

## 2. Placement (`environment.cpp:1256–1286`)

3 snow trees, 2 DrawItems each at the identical transform (bark + snow), both `castShadow=true`, no colliders:

| Item | Pos (x, y, z) | Height | Bark mat | Snow mat | Yaw | NDC bbox (768×432 replica) | dFire |
|---|---|---|---|---|---|---|---|
| 162 / 163 | `(-8.20, 0.114, -5.80)` | 3.9 m | 5 (`kMatWood`) | 4 | 0.762 | `x[-0.578,-0.412] y[+0.421,+1.023]` | 10.75 m |
| 164 / 165 | `( 7.20,-0.071, -5.80)` | 4.1 m | 6 (`kMatWoodDark`) | 4 | 5.801 | `x[+0.615,+0.873] y[+0.212,+0.945]` | 10.82 m |
| 166 / 167 | `(-6.60,-0.141, -9.40)` | 4.5 m | 6 (`kMatWoodDark`) | 4 | 5.012 | `x[-0.354,-0.174] y[+0.529,+1.129]` | 12.69 m |

- Left/right perimeter near/behind the arch piers + one far-left backdrop behind the arch for an atmospheric depth plane; none intrude on the hero (`NDC x≈+0.05`) or fire (`x≈-0.12`), and no item lands in `z>3.5`.
- Seated at `groundHeight(x,z) - 0.10` so flared roots and lowest snow loads meet the 96×96 relief (ground relief untouched, bit-identical to v13/v14).
- **ridgeMode**: `world.cpp:41` builds `ridge` via `buildRidge(rng)` and does not call `buildEnvironment` at all, so courtyard-only placement is correct; no ridge files were touched.

## 3. Geometry harness numbers (no GL)

Single-tree harness `/tmp/opencode/w15_snowtree_harness.cpp` + `/tmp/opencode/w15_snowtree_geo.o`, representative exported tree `Rng(0xACED0B01), h=3.6 m` (`/tmp/opencode/snow_tree.obj`, `.mtl`):

| Part | Verts | Tris | BBox (local m) | UV range | Signed volume |
|---|---|---|---|---|---|
| bark | 4278 | 1426 | `[-1.052,1.088] × [-0.121,3.584] × [-0.975,1.017]` | `u 0.000..0.988, v 0.000..1.000` | `+0.1230` |
| snow | 9108 | 3036 | `[-1.149,1.203] × [ 0.210,3.689] × [-1.053,1.070]` | `u 0.000..0.590, v 0.000..0.741` | `+0.1208` |
| total | 13386 | **4462** | width `2.35`, height `3.81` | `[0,1]` | positive |

- CCW/normal sanity (all 5 sample trees, h 2.8–4.6 m): `degen=0`, `badIdx=0`, `nonUnit=0`, `normalMismatch=0`, `openEdges=0`, `badWindingEdges=0`, `maxNrmErr=0.00e+00`, `minArea>=8.1e-07` → every component is a watertight, outward-CCW closed solid with exact flat facet normals.
- Determinism double-build: bark hash `f7b9d7011a0e8b1a`, snow hash `8aadb1fb2e7b8c55` identical across two builds with the same seed; caller Rng state advances by exactly 1 draw.
- 80-tree stress (`/tmp/opencode/w15_snowtree_stress.cpp`, 80 seeds, h 2.2–5.4 m): **2470–4718 tris**, all finite, positive bark+snow signed volumes, **0 failures**, well under the 6000-tri cap.

## 4. Environment harness numbers (no GL)

`/tmp/opencode/w15_snowtree_env_harness.cpp` linked with `w15_snowtree_env.o + w15_snowtree_geo.o` (seed `12345 ^ 0xA25B`), compared against v14 base compiled from `19b217c:native/src/scene/environment.cpp`:

| Check | v14 base (`19b217c`) | v15 snowtree |
|---|---|---|
| Items / colliders / banners | 162 / 32 / 2 | **168 / 32 / 2** (≤170) |
| `firePos` | exact `(-0.55,0,1.75)` | **exact** |
| Cast-shadow items | 78 | **84** (all 6 new items shadow-casting) |
| Total triangles | 36 244 | **45 338** (+9 094 = 3 × 3 031 avg) |
| Material item counts | `0/1 1/4 2/22 3/101 4/24 5/2 6/5 7/1 8/2` | `0/1 1/4 2/22 3/101 4/27 5/3 6/7 7/1 8/2` |
| Collider hash | `7febf8ffb3892fc7` | **bit-identical** |
| Banner hash | `a1726f7f2367bc40` | **bit-identical** |
| Content full hash | `500857df02554071` | `4318cded284e3e43` |
| Determinism double-build | — | **PASS**, `4318cded284e3e43` both builds, 0 differing items |

- First 162 v14 items: **0 differences** (mesh bytes, transforms, material ids, castShadow flags all identical); 30 rubble chips, tattered banner hem, solid iron brazier, 96×96 relief, arch scale all intact.
- Seating / grounded gaps per new tree item (vertex world y minus `groundHeight` at that vertex):
  - bark min gaps `-0.2802 / -0.2829 / -0.2937 m` (buried bottom cap + root tips); trunk collar (`local y 0..0.02h, r<0.30m`, 150 verts each) gap ranges `[-0.115, +0.003]`, `[-0.110, -0.022]`, `[-0.096, +0.049] m` → **0 floating collars (>0.08m)**.
  - snow lowest-vertex gaps `-0.0415 / -0.1494 / +0.0770 m` → **worst gap `0.0770 m < 0.08 m`**; 0 non-unit normals on all 6 items.
- New tree per-item triangles: `1066 + 2064`, `1002 + 1926`, `1050 + 1986`.

## 5. Compile / artifacts

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/render/geometry.cpp -o /tmp/opencode/w15_snowtree_geo.o` — **OK, zero warnings**.
- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/environment.cpp -o /tmp/opencode/w15_snowtree_env.o` — **OK** (only the two pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).
- Export: `/tmp/opencode/snow_tree.obj` (44 626 lines, `g bark` / `usemtl bark`, `g snow` / `usemtl snow`, v/vt/vn) + `/tmp/opencode/snow_tree.mtl` documenting the mat5/mat4 PBR mapping.
- Harnesses: `/tmp/opencode/w15_snowtree_harness`, `w15_snowtree_stress`, `w15_snowtree_env_harness`, `w15_snowtree_env_base`. No `make`, game binary, or GL render run.

## 6. Risks / notes

1. `mat5`/`mat6` (wood) supply `tex.wood` albedo only (`world.cpp:80–83`) — no normal/roughness map on bark. The snow half uses the full `mat4` PBR chain (`tex.snow.albedo/normal/roughness`, `snowSparkle=1`, blue-shifted tint). No new textures or materials were added.
2. Bough snow caps are closed solids that overlap the bark boughs (intentional, hides any seam); the underside of the snow is inside the wood, so no z-fighting on the exposed domed top/overhang.
3. Tree NDC tops reach `y +0.92..+1.13` in the 768×432 replica, so the far-left backdrop tree's crown slightly crops at the top edge — reads as a tall tree just beyond the frame, not a clipping error; lower the `h` in `environment.cpp:1264–1268` if full crowns are wanted.

---
**ROUND-15b UPDATE:** see `w15b-snowtree.md` for the full snow-load / bark-thickness / placement polish (`master 4d5c6d1` merged, 4880 tris representative tree, 3412..5460 over 80 seeds, snow fraction 0.78-0.83 of visible tree pixels at 768x432 vs 0.43-0.46 in v15, artifacts `/tmp/opencode/w15b_tree_geo.o` and `/tmp/opencode/w15b_tree_env.o`).
