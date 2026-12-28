# w20-env-tree — Flanking fire timber, clear banners/arches, ground craft, organic snow trees

**Agent**: `w20-env-tree` · branch `w12-geometry` @ `/tmp/opencode/w12-geometry`, merged `master 21bbba7` first (already up to date).
**Owned/changed only**: `native/src/scene/environment.cpp` (+~290/-~60) and `native/src/render/geometry.cpp` (parameter/topology changes in `makeSnowTree`). `environment.hpp` untouched.
**Verification**: no-GL CPU projection + mesh harnesses, plus a headless EGL render of the courtyard (`/tmp/opencode/w20_court_final.jpg`, w19 world) for visual comparison against `p1_arch_depth.jpg`, `p2_fire_banners.jpg`, `p4_ground.jpg` and `ref1.jpg`.

---

## 1. Flanking X timber — brazier + flame unobstructed

v19's single item 172 (8 thick `r .056-.072`, ~1.5 m shafts at azimuths 1.55..3.95 rad around `firePos`) formed a giant tan tripod over the brazier. In v20 it is replaced by **two DrawItems (170 left, 171 right)**, 4 sharpened logs per side (~.65× radius `r .038-.048`, ~.65× length, cone points `.16` vs `.24`), plus one short lash cylinder through each X crossing (p2 grammar). Both clusters lean inward from ~1.3–1.6 m out and stop ~0.85 m short of `firePos` — iron basket and flame column are fully clear. `castShadow=true` on both items preserves the sharp radial fire-shadow fan; local Rng `0xACED0D51`, no colliders, right cluster nudged +.06 m x to clear the hero's boot.

**No-GL projection check** (`/tmp/opencode/w20_proj.cpp`, exact courtyard camera replica, breathing `t = 0..12` s, union of iron brazier item 94 bbox + all 8 flame/gust sprite quads):

| t=6 NDC bbox | x | y |
|---|---|---|
| iron brazier + flame union | `[-0.221, +0.142]` | `[-1.031, -0.232]` |
| left timber cluster (item 170) | `[-0.814, -0.384]` | `[-1.243, -0.237]` |
| right timber cluster (item 171) | `[+0.225, +0.667]` | `[-1.092, -0.240]` |

`OVERLAP = no` for **13/13 camera breathe frames**; left clearance `+0.163` NDC (~63 px), right clearance `+0.083` NDC (~32 px) at 768×432. Both timber items stay `castShadow=1`.

## 2. Banners moved clear of left arch

The 3 new `makeTatteredBanner` poles (wood item 166, cloth items 167–169) shifted right and narrowed to `.52/.50/.46` m cloth, still hanging from crossbars behind the timber piles and `topPos` exact (err `0.0000 m` on all 5 banners):

| Banner | item | norm bbox x | norm bbox y |
|---|---|---|---|
| 2 | 167 | `[.286, .352]` | `[.358, .618]` |
| 3 | 168 | `[.345, .398]` | `[.358, .580]` |
| 4 | 169 | `[.394, .437]` | `[.353, .543]` |

All 3 in frame within target `x ~.28-.44`, `y ~.34-.62`; left arch opening (`norm x ~.20-.33`) is now clear of banner cloth. Original 2 banners (items 53/56) bit-identical.

## 3. Arch openings — flat dark backing slabs removed

v19 left 5 flat distant ruin boxes (`sils[0,1,3,4,5]`); `sils[1]` at `(11,-15,6,9)` projected to NDC `x[.296,.714] y[-.409,.877]` — a near-black wall filling the right arch opening. In v20 every remaining flat backing wall is replaced by **narrow broken ashlar pier stacks** (1–3 piers of `~.22*w` width with jittered drums, tilted broken crowns, wide open gaps; local Rng `0xACED0C80 + si*977`, zero main-stream draws, no colliders). The z=-9.1 dark lintel band (item 114) is also reduced 3 → 2 narrow ragged blocks. v19's broken pier fragments (item 100) and the 3 broken arch lintels remain; no dark slab now spans an opening, so world's brighter clear-color/fog reads through the gaps.

CPU z-buffer ASCII visibility (120×54 courtyard projection) in the right-arch ROI: dark `mat2` coverage fell **53.8% → 45.1%**, open sky/mist gap rose **12.0% → 16.9%**. Left-arch dark also nudged down `33.0% → 31.8%` (remaining dark is intended arch voussoirs and broken pier fragments, not a backing wall).

## 4. Ground craft (28 grass tufts, 18 pebbles, 6 slabs + 8 seams)

All additive at the end with local Rng only, world-baked vertices (`pos=0`), **zero new colliders**, **24 mat24 snow patches untouched**:

- `makeGrassTuft`: 6 crossed tapered 3-sided blades (flattened cones, varied tilt/height, sunk `.022 m`), merged into 2 items by material — **20 dark stalks mat6 (item 172)** + **8 ochre stalks mat5 (item 173)** = **28 tufts** around fire, palisade, arch approach; avoids hero corridor and fire ring.
- **18 fine dark pebble chips** (`r .025-.055 m`, flattened `makeRock`, local Rng per chip) merged into one mat3 item (174).
- **6 shallow cracked flagstone slabs** (`makeShatteredSlab`, `h .028`, 6 bevel chips, seated on existing 96×96 relief for height parallax) merged into one mat1 item (175), plus **8 hairline seam grooves** (thin dark box strips, mat2 item 176). Visible at 768×432: slabs 2522 px, seams 274 px, pebbles 272 px, grass ~1000 px in the lower half.

## 5. Snow trees — 2 edge-only, organic clumps

- Courtyard tree count **3 → 2**, pushed to far frame edges `(-6.0,-5.6,h3.7)` and `(7.6,-5.4,h3.8)`; the old middle-right tree `(5.4,-5.8)` that sat across the right arch is gone. Screen coverage: tree 0 `x[0,96] y[124,335]`, tree 1 `x[609,759] y[159,331]` (was `x[503,649]`).
- `makeSnowTree` / `geometry.cpp`: replaced the uniform horizontal `addSnowSkirt` tier plate with a new watertight `addSnowClumpTilted` helper (5-sided lumpy bent/drooping closed solid, CCW via `addTubeSolid`), 2–5 irregular overlapping clumps per tier with varied azimuth, reach, tilt, droop and deliberate 12% skips for dark bark gaps. Bough snow caps narrowed (`3.55 → 2.45` broad factor), variable thickness/droop, 14% thin wind-scoured; upper-trunk mantle jitter widened `.84-1.16 → .74-1.26`. Bark mat5/mat6 + snow mat4 contract, deterministic local Rng, **1 caller Rng draw** unchanged.

| Tree | bark tris | snow tris | total | open / badWinding / badNrm / degen / uvOut | vol |
|---|---:|---:|---:|---|---|
| 0 | 1482 | 3058 | **4540** (≤6000) | 0/0/0/0/0 | +0.4131 / +1.5881 |
| 1 | 1402 | 2852 | **4254** (≤6000) | 0/0/0/0/0 | +0.4568 / +1.6912 |

80-seed stress (`h 2.2–5.4 m`): **3684..5560 tris**, **0 failures**, all positive volumes, double-build PASS. Snow-vs-bark screen coverage: snowFrac **.927/.937 → .760/.816** and rows showing both snow and bark **24/19 → 80/85**, i.e. organic clumps with dark bark gaps rather than stacked white plates.

---

## 6. Invariants & compile checks

| Metric | v19 (`21bbba7`) | v20 |
|---|---:|---:|
| items | 173 | **177** (≤185) |
| colliders | 32 | **32** (`f4b39ea7190d3532`, identical) |
| banners | 5 (all valid, mat8) | **5** (all valid, mat8) |
| totalTris | 50524 | **49302** |
| castShadow items | 89 | **90** |
| mat4 / mat24 / mat8 counts | 3 / 24 / 5 | **2 / 24 / 5** |
| ground relief tris | 18432 (96×96) | **18432** (bit-identical) |
| `firePos` | `(-0.55, 0, 1.75)` | **exact** |
| determinism double-build | PASS | **PASS** (`env=9eccee4b802dc993`) |

**Baseline invariance**: per-item hash diff vs `21bbba7` shows only intentional edits — 95..99 (distant silhouettes), 112/113 (1-ULP float codegen difference `≤5.96e-8 m`, 18/504 position components, normals/UVs/indices bit-identical; no source edit in those blocks), 114 (z=-9.1 lintel), 162..165 (2 trees), 166..171 (banner wood/cloth + flanking timber), 172..176 (new ground craft). 24 mat24 snow patches, brazier `.65×`, 30 rubble chips, 3 arches/crowns/caps, both original banner cloths, ground relief and all 32 colliders are bit-identical.

**Compile checks (both OK)**:
- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/environment.cpp -o /tmp/opencode/w20_env.o` (only 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).
- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/render/geometry.cpp -o /tmp/opencode/w20_geo.o` (0 warnings).

Harnesses: `/tmp/opencode/w20_{harness,proj,verify,tree,coverage,view,view2,court_final}`.
