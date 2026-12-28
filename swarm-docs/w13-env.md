# w13-env — Round 13 calibration: courtyard scatter de-sticking, snow-chip removal, relief verdict

Agent: `w13-env` · worktree `/tmp/opencode/wt/w12-env` (branch `w12-env`, commit on that branch)
File changed: **`native/src/scene/environment.cpp` only** (no geometry/header/renderer/world sync, no other files touched).
Harness artifacts: `/tmp/opencode/w13_env.o`, `/tmp/opencode/w13_env_compile.log`, no-GL harnesses in `/tmp/opencode/w13_*`.

## Verdicts on the four v12 visual issues

### 1. Ground relief + amber-light "wavy blotches" — NO geometry-only change needed

Ground relief geometry is **bit-identical to v12** (kept deliberately). No change to `groundHeight` or `makeGroundRelief(96, 40.f)`:

- 9 409 verts / 18 432 tris, 6 m UV tile with v11 phase, `castShadow=false`.
- Central 12×12 m: **RMS 0.1369 m**, mean 0.0894, min −0.1900, max +0.3461; normal.y ∈ [0.859, 1.000].
- Height at fire, hero origin, hero north path: `0.00000 m` each.

Reasoning: the warm-pool blotches in `v12_court.jpg` / `court_trail12.jpg` extend across the flat 1.5 m fire zone (where the mesh is exactly y=0), so they are dominated by the renderer's world-space FBM ground albedo/normal detail multiplied by the amber bounce (`materials[0].albedoTint` / `normalScale=.38f` in world.cpp), not by the baked relief. Changing relief amplitude/normals here would break the ±0.20 m / RMS .137 contract while barely touching the blotches. **Recommendation to world/render owner:** reduce ground FBM albedo contrast / amber bounce modulation / `materials[0].normalScale` (or raise roughness) rather than editing geometry. Geometry-only change: **not needed**.

### 2. Flat brown rectangular "stick / board" rubble → irregular dark shard rocks

Two appended groups were the culprits (both in items 112–131):

- **Masonry chip clusters, items 123 & 124** (`kMatStoneDark`, mat2): built from `makeBox(rr*1.2..2.0, rr*.85, rr*.9..1.6)` at `gy + rr*.30` — flat rectangular boards (item 123 is the small square/board at lower-right in `court_trail12.jpg`).
- **Dry-grass tufts, items 125–131** (`kMatWoodDark`, mat6): 6 thin splayed cone blades per spot (`rad .012–.022`, `h .20–.40`, `tilt .20–.55`) — reads as brown sticks.

No `makeShardRock` exists in this worktree; geometry headers/sources were **not** synced. Both groups now use existing `makeRock(r, localRng)` with flattened shard scale `{1.05–1.15, .85, .90}`, ~**35% smaller radius** (`rr*.65`, tuft shards `s.r*.65*range(.55,1)`) and **~50% deeper seating** (centre `gy - sr*.06`, old cone base `gy-.02`, old box base `gy-.125*rr`). Spot positions, spot radii, colliders and all local Rng seed bases (`0xACED0801`, `0xACED0901`) are unchanged; tufts changed material mat6 → `kMatRock` (mat3), masonry shards stay `kMatStoneDark` (mat2) with irregular faceted shape instead of boxes.

**Old → new item sizes** (world bbox `X×Z×Y`, proud-above-local-ground range, exact NDC vertex bbox; camera replica `az .22, el .55, dist 10.2, fovY 47°, aspect .5, tgt (.22,1.05,.875)`):

| Item | v12 old (size / proud / NDC) | v13 new (size / proud / NDC) |
|---|---|---|
| 123 (mat2) | `.666×.729×.225 m` / `[−.049,+.149]` / x`[+.708,+1.041]` y`[−.533,−.389]` (flat board cluster) | `.604×.790×.140 m` / `[−.063,+.080]` / x`[+.696,+1.024]` y`[−.579,−.439]`; proud max **.149→.080 m (−46%)**, 72→720 verts |
| 124 (mat2) | `.622×.682×.250 m` / `[−.097,+.199]` / x`[−.681,−.475]` y`[+.239,+.315]` | `.660×.551×.131 m` / `[−.082,+.072]` / x`[−.712,−.489]` y`[+.250,+.285]`; proud max **.199→.072 m (−64%)** |
| 125 (mat6→3) | `.140×.031×.351 m` / `[−.008,+.358]` / x`[−.767,−.713]` y`[+.098,+.155]` | `.374×.382×.150 m` / `[−.078,+.127]` / x`[−.768,−.648]` y`[+.075,+.121]`; proud max **.358→.127 m**, sink **−.008→−.078 m** |
| 126 (mat6→3) | `.156×.038×.284 m` / `[−.015,+.292]` / x`[−.180,−.129]` y`[+.195,+.239]` | `.333×.405×.134 m` / `[−.070,+.086]` / x`[−.177,−.067]` y`[+.183,+.221]` |
| 127 (mat6→3) | `.143×.039×.318 m` / `[−.020,+.298]` / x`[+.652,+.700]` y`[−.014,+.041]` | `.396×.352×.125 m` / `[−.046,+.080]` / x`[+.626,+.781]` y`[−.029,+.012]` |
| 128 (mat6→3) | `.147×.039×.381 m` / `[−.021,+.375]` / x`[+.974,+1.017]` y`[+.025,+.090]` | `.350×.336×.150 m` / `[−.072,+.092]` / x`[+.959,+1.091]` y`[+.014,+.048]` |
| 129 (mat6→3) | `.193×.043×.360 m` / `[−.024,+.320]` / x`[−1.160,−1.066]` y`[−.170,−.101]` | `.384×.470×.140 m` / `[−.068,+.086]` / x`[−1.156,−.990]` y`[−.199,−.135]` |
| 130 (mat6→3) | `.164×.034×.345 m` / `[−.021,+.318]` / x`[+.583,+.654]` y`[−.421,−.349]` | `.370×.442×.148 m` / `[−.070,+.093]` / x`[+.573,+.756]` y`[−.459,−.381]` |
| 131 (mat6→3) | `.152×.039×.340 m` / `[−.027,+.310]` / x`[−.996,−.908]` y`[−.476,−.405]` | `.404×.352×.146 m` / `[−.065,+.090]` / x`[−1.021,−.811]` y`[−.506,−.436]` |

Per-shard radius scale is ~35% of the old tuft spot radius (`s.r .26–.32 m → rr .107–.208 m`), individual shard height proud ≤ .12 m vs old blade height .20–.40 m, and base sunk ~3× deeper. Each former stick is now 3 clustered low faceted dark shards rather than a tall flat brown slat; no rectangular box chips remain anywhere in appended scatter.

### 3. Arch dark mass / banners / palisade — material untouched

No arch/column/lintel/palisade/banner material, placement or geometry change (world/render agents are lifting ambient/toe for the `%<12=18.63` upper-half overshoot). Verified unchanged:

- 3 main arch bboxes (mat1): LEFT x`[−1.717,+0.180]` y`[+.406,+1.201]`, RIGHT x`[+.405,+2.385]` y`[+.287,+1.187]`, MAIN x`[−.914,+1.037]` y`[+.358,+1.120]`; combined spanX 4.102, top y 1.201.
- Dark framing silhouettes items 112 (x`[−1.034,−.553]` y`[+.311,+1.094]`), 113 (x`[+.719,+1.205]` y`[+.296,+1.024]`), 114 (x`[−1.121,+2.889]` y`[+.890,+1.229]`) unchanged.
- Coarse NDC dark-material coverage proxy: upper-half **65.4%**, arch ROI **77.0%**, lower-half dark **3.6%** (small drop from 65.6/77.1/4.2 solely because brown woodDark sticks became dark rock shards — arch contribution identical).
- **Banners 2 valid**: indices 53/56, `topPos` `(-3.909,1.795,0.012)` / `(-2.758,1.922,-2.243)`, topNDC `(-1.564,.315)` / `(-.794,.477)` — same as v12, cloth top edge consistent with cloth items.

### 4. White snow chips at right midground — fully removed

The bright dots were **item 110**'s two remaining `kMatSnow` (mat4) crust chips at `(1.75,−3.05)` and `(1.05,−3.75)`, NDC x`[+.551,+.823]` y`[+.147,+.228]`. Cluster 3 of the ground break-up chips is now `kMatRock` (mat3) with normal rock y-scale and `gy + r*.20` seating; the snow branch in that loop is dead code kept verbatim so items 107–109 stay bit-identical.

- Item 110: **mat4 → mat3**, size `.903×.901×.043 m` proud `[−.020,+.010]` → `.897×.896×.114 m` proud `[−.014,+.087]`, NDC x`[+.550,+.821]` y`[+.148,+.236]` (same screen footprint, now dark faceted stone).
- `VISIBLE ground centres |x|<1 y[−1,.2]`: **snow = 1 → 0**; lower-half snow coverage **0.0%**.
- All remaining mat4 items in frame are high arch/column snow caps (world y ≥ .91, NDC y ≥ .479); all ground snow drifts (items 105/106) project off-frame (x ≥ +1.205 or x ≤ −1.506). No flat white ground stickers remain.

## Contract / counts / determinism

| Check | Result |
|---|---|
| `Environment::firePos` | **exact `(-0.55f, 0, 1.75f)`** |
| Items / colliders / banners | **132 / 32 / 2** (≤140 items) |
| Banners valid | YES (cloth indices 53, 56 unchanged) |
| Total triangles | 33 812 (18 432 ground + 15 380 scene; +1 752 from faceted rock shards replacing low-poly boxes/cones) |
| Determinism (two builds, seed `12345^0xA25B`) | **YES**, full hash `73b33677f9454e5c` |
| Main rng stream invariance vs v12 | Items **0–109 except 110**, all 32 colliders and both banners **bitwise identical** to v12 HEAD (`items0..109` minus 110 diff empty; collider hash `2d1f71cf668142ed`, banner hash `d545b713d69f802e`). Only items 110 and 123–131 changed. |
| No floating items | `GROUNDED seating: bad(>0.08m)=0`, worst gap `0.0774 m` at item 86; raw `>0.12 m` count 17 = intentional elevated snow caps, banners, backdrop lintel (unchanged from v12). |
| Hero/fire clearance | Colliders near hero/fire unchanged: `[18]` `(0.58,0.23,r.31)`, `[19]` `(−0.91,2.84,r.36)`, `[23]` fire `(−0.55,1.75,r1.05)`; v11 foreground framing items 101–106 min fire distance `4.711 m ≥ 3.5`; no new scatter in foreground z>3.5 band. |
| Ground seating at fire | `0.00000 m` |

## Compile / harness verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -c src/scene/environment.cpp -o /tmp/opencode/w13_env.o` — **OK** (only the two pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).
- No-GL harnesses compiled against `/tmp/opencode/w13_env.o` + `src/render/geometry.cpp`:
  - `/tmp/opencode/w13_w12_env_harness` (counts/determinism/arches/fire/coverage),
  - `/tmp/opencode/w13_w12_env_harness2` (relief stats/seating/ASCII silhouette),
  - `/tmp/opencode/w13_w13_env_dump` (all item NDC/world bboxes),
  - `/tmp/opencode/w13_w13_env_metrics` (per-item old→new sizes/proud/NDC),
  - `/tmp/opencode/w13_w13_env_hash` and `/tmp/opencode/w13_w13_env_hash2` (per-item/collider/banner bitwise invariance vs HEAD).
- No `make`, game binary, or GL render run in this worktree.

## Risks / deferred

1. New dark shard clusters (items 123–131) are wider in plan than the thin sticks they replace (`.33–.47 m` footprint vs `.03–.04 m` for a single blade), but only `.125–.150 m` tall and mostly sunk; they read as low scattered dark rubble. If they still look too busy, reduce `shards.reserve(3)` count from 3 to 2 or scale `s.r*.65` → `s.r*.55` in the tuft loop.
2. Warm-pool blotches and arch `%<12` are out of environment's geometry scope; they depend on world/renderer ambient, toe, ground FBM albedo/normal scale and amber bounce.
