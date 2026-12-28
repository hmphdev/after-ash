# w12-env — Ref-1 courtyard composition, brazier, ground relief & rubble

Agent: `w12-env` · worktree `/tmp/opencode/wt/w12-env` (branch `w12-env`)
Files changed: **`native/src/scene/environment.cpp` only** (1179 lines).
`native/src/scene/environment.hpp` **unchanged** — no interface/contract change.
Fire position `Environment::firePos` stays EXACT `(-0.55f, 0, 1.75f)`.

## Exact line ranges (final file)

| Range | Content |
|---|---|
| 65–119 | `appendAshlarColumn` — v12 massive piers (~1.4x drums/base/capital, drum height *1.30, v11 draw count preserved) |
| 151–238 | `hashNoise`, `sstep`, `valueNoise`, `groundHeight`, `makeGroundRelief` (new, no main rng use) |
| 244–249 | item 0: `makeGroundRelief(96, 40.f)` replaces `makePlane(90, 90)` |
| 251–298, 301–332 | rocks + rock-top caps + faceted drifts seated on `groundHeight` |
| 335–623 | arches: v12 placements/scale, thicker voussoirs, dark broken lintel/spandrels, caps, foot rubble, colliders |
| 431–461 | dark broken lintel + haunch spandrels (mat2, local Rng appended to `darkParts`) |
| 469–623 | v11 snow caps retained; crown slab shrunk to `bw*.28 × bd*.42`; seated |
| 625–701 | wall stub + palisades/banners seated (banner count/indices unchanged) |
| 703–776 | ground scatter, cart wheel, planks seated |
| 779–841 | campfire: larger stone ring, thicker logs, ribbed iron brazier basket, taller hub |
| 843–869 | distant silhouettes seated |
| 871–970 | v11 foreground framing rocks/drifts seated |
| 972–1022 | **urgent snow-chip fix**: 10/12 chips dark rock, 2 tiny sunken snow crust, seated |
| 1024–1174 | **new appended items 112–131**: 2 closer dark piers, 1 dark broken lintel backdrop, 10 rubble/masonry-chip clusters, 7 dry-grass tufts (all local Rng) |

## Constants old → new

| Item | v11 | v12 |
|---|---|---|
| Ground mesh | `makePlane(90,90)` flat (2 tris) | `makeGroundRelief(96,40)` 97×97 verts / 18 432 tris, ~.417 m grid, 6 m UV tile (phase `x/6+7.5`, `-z/6+7.5`), `castShadow=false` |
| Ground height | 0 | 3-octave FBM `.40 * (.58/.28/.14)` + wind sastrugi `.068 sin(w*2.7+..)+.024 sin(w*5.9+..)` (`w=.51x-.86z`) + berms (fire `.075`, rocks `.065`, arch feet `.070`), blended to 0 within 1.5 m of fire/hero origin/hero north path (smoothstep to 2.8 m) |
| Column `drumH` / `floorY` / `capH` | .55 / .42 / .34 | **.55 / .42 / .34 (unchanged to keep drum count / main rng stream bit-identical)** |
| Column base block | 1.25 × .42 × 1.15 | **1.72 × .56 × 1.58** (1.38x); drums mesh height `drumH*1.04` → **`drumH*1.30`**, capital 1.2×.34×1.1 → **1.66×.46×1.52** |
| Column drum radius | .46–.52 | **.64–.72** (1.40x) |
| Capital / broken fragment | 1.2 × .34 × 1.1 / frag .55–.8 | **1.66 × .46 × 1.52** / frag **.80–1.10** |
| Arch `colX` / ring `rise` | 2.1 / 1.32 | **2.25 / 1.55** |
| Voussoir `bw/bh/bd` | 1.02–1.22 / .50–.62 / .90–1.05 | **1.42–1.62 / .72–.86 / 1.28–1.48** (~1.45–1.5x) |
| Crown cap slab | bw*.40 × .05 × bd*.55 | **bw*.28 × .05 × bd*.42** (smaller caps preserved) |
| Arch 0 (LEFT) `(x,z,yaw,h,scale)` | (-5.8,-7.5,.3,2.5,.90) | **(-4.5,-7.0,.28,2.5,1.12)** |
| Arch 1 (RIGHT) | (3.4,-7.8,-.3,2.5,.85) | **(3.4,-7.8,-.30,2.5,1.10)** |
| Arch 2 (MAIN) | (-1.05,-5.8,.15,2.2,.90) | **(-1.05,-6.3,.15,2.2,1.06)** |
| Arch foot collider r | .8*scale | .82*scale |
| Campfire ring | 9 stones r .14–.22 @ radius .52, y .10 | 9 stones **r .20–.30 @ radius .64, y .13** |
| Campfire logs | r .038/.05, len .48 | **r .055/.068, len .60** |
| Iron tripod → brazier | 3 legs r .010/.014 len .98, hub y 1.02 r .032 | 3 legs **r .014/.018 len 1.12**, hub **y 1.18 r .036**, **3 hoops** (R .23/.33/.29, tube .028/.036/.024) + **6 ribs** (r .013/.016, len .66), collider r .95 → **1.05** |
| Ground break-up chips (items 107–111) | 5 clusters, 12 chips: 9 mat3 + **3 mat4 snow** (r .12–.14, yScale .32, proud ~.04 m = white stickers) | 5 clusters, same 12 chips: **10 mat3 rock + 2 mat4 snow** (cluster 3 r*.70, yScale .22, sunk → max proud **0.0096 m**); cluster 4 (nearest fire) all dark rock |
| Items / colliders / banners | 112 / 28 / 2 | **132 / 32 / 2** (+20 items, +4 colliders) |

## Exact NDC projection harness results

Camera replica (world.cpp rest pose): `az .22, el .55, dist 10.2, fovY 47°, aspect .5,
tgt (.22,1.05,.875)`, eye `(2.118,6.381,9.361)`; `Mat4::perspective * Mat4::lookAt`
(`transformPoint` divides by clip w). Seed `12345 ^ 0xA25B`.

### Arch bboxes (mat1 main stones, exact vertex NDC)

| Arch | v11 NDC x | v11 NDC y | v12 NDC x | v12 NDC y | spanX before → after | top y before → after |
|---|---|---|---|---|---|---|
| LEFT (item 20) | [-1.662, -0.391] | [0.465, 1.005] | **[-1.717, +0.180]** | **[0.406, 1.201]** | 1.271 → **1.897** | 1.005 → **1.201** |
| RIGHT (item 30) | [+0.702, +2.015] | [0.338, 0.939] | **[+0.405, +2.385]** | **[0.287, 1.187]** | 1.313 → **1.979** | 0.939 → **1.187** |
| MAIN (item 40) | [-0.683, +0.761] | [0.334, 0.907] | **[-0.914, +1.037]** | **[0.358, 1.120]** | 1.444 → **1.951** | 0.907 → **1.120** |
| COMBINED | [-1.662, +2.015] | [0.334, 1.005] | **[-1.717, +2.385]** | **[0.287, 1.201]** | 3.677 → **4.102** | 1.005 → **1.201** |

Targets `top y > .85` and `span x > 1.2` met by all three arches (MAIN crown 1.099,
just above the frame edge; LEFT/RIGHT haunches extend above the frame as in ref1).
Dark upper-frame silhouettes added: per-arch mat2 broken lintel + spandrels (items
21/31/41), closer left/right dark piers item 112 NDC x[-1.034,-0.553] y[0.311,1.094]
and item 113 x[+0.719,+1.205] y[+0.296,+1.024], broken lintel backdrop item 114
x[-1.121,+2.889] y[+0.890,+1.229]. Coarse NDC dark-material coverage proxy (mat1/2/5/6/7/8):
upper-half **46.1% → 65.6%**, arch ROI (x[-1,.45], y[.25,1]) **44.7% → 77.1%**,
lower-half **0.9% → 4.2%**, lower-half snow **0.3% → 0.0%**. (Proxy includes lit mat1;
actual `L<25` mass depends on world lighting, but the added mat2 lintels/piers are the
darkest stone material.)

### Brazier / ring proportions (within .85 m of fire)

| Part | v11 NDC | v12 NDC |
|---|---|---|
| Campfire all | x[-0.739,-0.105] y[-0.373,-0.079], spanX .635 | **x[-0.826,-0.015] y[-0.400,-0.049], spanX .811** (1.28x) |
| Iron | x[-0.720,-0.188] y[-0.325,-0.079], spanX .531 | **x[-0.759,-0.155] y[-0.334,-0.049], spanX .604** (1.14x) |
| Ring stones | x[-0.739,-0.105] y[-0.373,-0.160], spanX .635 | **x[-0.826,-0.015] y[-0.400,-0.126], spanX .811** |
| Fire-wide fraction of frame width | .317 | **.406** (ref1 warm pool radius ~.23W → NDC halfwidth ~.46; world agent boosts bounce simultaneously) |

No snow drift or snow chip sits within 1.5 m of the fire; ground is flat (`y=0`) inside
1.5 m so warm bounce spreads evenly.

### Ground relief & seating

- 9409 verts, 18432 tris, UV corners `(4.167,10.833)` → `(10.833,4.167)` (6 m tiles).
- Central 12×12 m: **RMS height 0.1369 m** (target ≥ .12), mean .0894, min -.1900,
  max +.3461; ground normal.y ∈ [0.859, 1.000].
- Height at fire, hero origin, hero north path: **0.00000 m** each.
- Grounded-item seating check (all non-elevated items, sampled every vertex):
  **0 floating items** (>0.08 m), worst gap 0.0774 m at item 86; 17 flagged
  "floating" items in the raw scan are intentional elevated rock/arch snow caps,
  banners, and the raised broken lintel. Snow crust item 110 max proud **0.0096 m**
  (≤ .04 m).
- Hero/fire clearance: all arch geometry projects y ≥ .287, so no pillar occludes the
  hero body (NDC x .10–.31, y -.16–.16) or brazier (x -.85–-.04, y -.39–-.05).
  No collider within 1.6 m of north path point (.6,-2); only baseline scatter
  collider [18] (.58,.23,r .31) is near the hero origin and fire collider [23]
  (r 1.05) at fire. V11 foreground framing items 101–106 min fire distance
  **4.711 m** ≥ 3.5; no new item geometry reaches z > 3.3 (all new items
  ≥ 1.48 m from fire, none in the foreground z>3.5 band).
- Total triangles: 32 060 (18 432 ground + 13 628 scene).
- Determinism: two independent builds with seed `12345^0xA25B` give bitwise-identical
  hash `16f3c74f78282a1e` (items, colliders, banners, all mesh pos/nrm/idx).
- Rng contract: every main-stream draw count and order is unchanged from v11
  (diff of full collider tables baseline vs v12: scatter colliders 18–21 and
  foreground colliders 24–27 are bit-identical; banner x/z are bit-identical and
  banner y moved only by `groundHeight`). Only intentional arch-foot collider
  placement/radius (9–14), fire collider radius (23) and 4 appended colliders
  (28–31) differ. All new geometry uses local Rng bases `0xACED0600`, `0xACED0701..03`,
  `0xACED0801`, `0xACED0901`. Banner count 2, indices 53/56 unchanged; no smooth
  sphere snow drifts; v11 faceted drifts, small caps, thin iron legs and no white
  ellipses all intact.

## Interface / contract changes

**None.** `Environment`, `DrawItem`, `Collider`, `buildEnvironment(Rng&)`, material
IDs 0–8, `firePos`, banner animation contract (`itemIndex` + `topPos` consistent with
cloth item) are all unchanged. Ground item 0 now has baked relief and non-unit
normals; world.cpp already uploads item 0 mesh per vertex and uses
`useSnowMask` on mat0, so no renderer/world change is required. Ground mesh covers
40×40 m instead of 90×90 m; all environment items lie within ±18.5 m so none fall
outside the ground.

## Compile / harness verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -c
  src/scene/environment.cpp -o /tmp/opencode/w12_env.o` — **OK**
  (only the two pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).
- No-GL harnesses compiled against `w12_env.o` + `src/render/geometry.cpp`:
  `/tmp/opencode/w12_env_harness` (projection/determinism/coverage) and
  `/tmp/opencode/w12_env_harness2` (ground relief/seating/ASCII silhouette).
  No `make` or game binary run in this worktree.

## Risks / deferred

1. Upper-frame dark mass could read **too wall-like** without a rendered frame: the
   coarse proxy reports 65.6% dark-material coverage vs ref1's 41% `L<25`; lighting,
   not geometry alone, decides final luminance (mat1 stone is lighter than mat2).
   Per-arch lintels already include sky gaps (k=2,5) and the backdrop lintel has
   3 gaps; if the integration shot still looks too solid, reduce `darkParts` lintel
   block heights (line 437–449) or remove the backdrop lintel (item 114).
2. Ground relief raises some outer rocks/arches by up to ~.35 m; seating uses
   `groundHeight` at anchors (arches sunk .06 m), and the grounded-item harness
   finds no floating items, but world.cpp's hero footstep snow-mask conforms to
   the ground height through the shader, not CPU collision; the flat 1.5 m zone
   keeps the walkable hero/campfire area at y=0.
3. Two palisade banners remain at NDC top x -1.56 (off-frame) and -0.79 (near left
   edge); repositioning them would move the palisade collider onto the hero north
   path, so they were left unchanged (contract: banners 2 valid).
4. Wider iron basket hoops (R .33) at y .74 sit close to world.cpp's flame sprites
   (y .54–.76); if the flame appears occluded by a front rib, lower the top hoop
   to y .68 or thin ribs to .010.
