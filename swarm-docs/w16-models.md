# w16-models — High-detail modular models (branch `w16-models`, base `4b4e916`)

Grounded immersive PBR detail pass matching `ref1.jpg`, `p2_fire_banners.jpg`,
`p3_heroine.jpg` and `p7_ice_cliff.jpg`. 16:9 landscape cameras untouched;
all generation deterministic from `seed`, no external assets, no lore/rope/
snow-climbing mechanics.

## Exact edits

### `native/src/render/geometry.hpp` / `geometry.cpp` (additive only)
- `geometry.hpp:4` added `<initializer_list>`; `geometry.hpp:45-68` declared
  `makeChippedAshlar` (both arg orders), `chipFacets`, `ClothStation` +
  `makeClothStrip`, `makeIcicleCluster`, `makeCorniceSlab`.
- `geometry.cpp:680-928`: implementations. Existing primitives, signatures and
  constants (`kStoneWoodTile`, `kGroundTile`, `kRockTile`) unchanged.
  - `makeChippedAshlar`: convex ashlar cut by deterministic corner chips +
    rim bevels with world-planar UVs matching `makeBox` (local Rng only).
  - `chipFacets`: watertight per-edge chipping keyed on quantized endpoint
    positions (shared edges get identical split points — no tears), ZERO Rng
    draws so caller main streams stay bit-identical.
  - `makeClothStrip`: tapered multi-station cloth ribbon with XY S-waves,
    Z wind curl, per-quad flat normals (fold ridges catch firelight).
  - `makeIcicleCluster` / `makeCorniceSlab`: reusable ridge-lip detail helpers
    for the ridge owner (local Rng only, CCW watertight).

### `native/src/scene/figure.hpp` / `figure.cpp`
- `figure.hpp` unchanged (interface, material mapping, `poseFigure`, `Pose`
  preserved; materials 9..22 unchanged, eye/lip 25..27 unchanged).
- `figure.cpp:208-223` added `skirtTrim` (leather hem piping on the split coat
  tails); `:288-300` added diagonal cross-body satchel strap + two stitched
  breast pockets to `stitching`; `:663-682` added 4 fine stray wind hair locks
  to `hair` (all outside eye/brow plane); `:707-731` rebuilt `scarfTail` using
  `makeClothStrip` as two multi-station S-wave forked tapered tails (reach
  .425 m, dy -.318 m, replacing v20's stiff straight horizontal wings);
  `:864-897` added angled thigh/instep/ankle straps, rear gusset seam and
  brass strap rivets to the thigh-high boots.
- Contrapposto `poseFigure` rest pose, sole 0.0000 and height envelope kept.

### `native/src/scene/environment.cpp`
- `:13` `kOne`; `:62-91` local-Rng stone helpers `stoneSeed`, `chippedBlock`,
  `chippedDrum`, `chippedRock` (ZERO extra main-stream Rng draws).
- `:183-186` deeper wave on palisade `makeBannerCloth`; `:203-260` rebuilt
  `makeGrassTuft` as 9 fine 2-segment curved winter blades (5.5 mm roots,
  downwind bend) instead of 6 thick 12 mm cone spikes.
- `:282-385` `makeSoftTatteredBanner`: 7 tear/fray bays (was 5), broader
  folds (`folds` 1.55-2.25, `foldAmp` .062-.085 × w), sharper crease term,
  1.6× wind billow, pinned top corners/topPos preserved.
- Main-stream rock calls wrapped in `chippedRock` (identical `makeRock` Rng
  draws); local-Rng rubble clusters use `makeShardRock` cleavage facets.
- Ashlar column bases/drums/capitals, voussoirs, fallen apex, broken stubs,
  lintels, spandrels, wall stub and broken piers use `chippedBlock` /
  `chippedDrum` with local seeds; arch snow caps use `makeCorniceSlab`.
- `:1102-1253` campfire: charred logs lifted onto an OPEN iron bottom grate
  with 3 camera-facing split log ends; removed v14's opaque frustum bowl;
  basket now has 10 two-stage flared ribs, 4 slim hoops, diagonal front
  cross-lattice and rivets (open cage over glowing coals, radial shadow fan
  intact); `:1227-1250` added one merged mat19 ember/coal bed (20 faceted
  nuggets biased to the camera-facing front). Flame tongues remain World's
  additive sprites bursting above the rim.
- `:1787-1793` three in-frame banner poles narrowed (.66/.71/.62 m) and
  spaced/staggered in height so cloths no longer merge into a beige wall.
- `:1851-1915` X-braced timber pile: 6 bowed two-segment tapered logs per
  side (was 4), bark-knot shards, sharpened tips, 2 lash bars per cluster.
- `:2218-2245` appended one merged mat24 item with 4 chipped snow caps on
  prominent fractured boulders (last item — zero index/Rng disruption).

### `native/src/scene/fractal_tree.cpp`
- `:208-216` needle spray `pairs` 12 -> 18 with finer needles and more snow
  frosting; `:248-271` grass atlas 10-12 finer frosted blades (.010 vs .017
  half-width); `:411-423` two clustered/angled needle-card instances per
  bough (independent snowLoad/phase, still one GPU-instanced draw);
  `:497-503` needle atlas cell 128 -> 256 px, grass 64 -> 128 px for soft
  antialiased alpha edges with RGB dilation.

## Triangle / draw-count before → after (seed 12345 probe)

| Scope | Before | After |
|---|---|---|
| Courtyard `Environment` items | 180 | 182 (+2 merged items: ember bed, rock snow caps) |
| Courtyard colliders / banners | 32 / 5 | 32 / 5 |
| Courtyard triangles | 59,852 | 76,282 (+27.4%) |
| Courtyard grass / weed / needle instances | 159 / 24 / 396 | 159 / 24 / 792 (needles still 1 instanced draw) |
| Heroine `Figure` parts / triangles | 57 / 11,380 | 58 / 12,208 (+7.3%) |
| Fractal tree tier0 bark / snow / cards | 5,104 / 1,360 / 202 | 5,104 / 1,360 / 404 |
| Ridge items / colliders / triangles | 15 / 5 / 32,298 | 15 / 5 / 32,298 (unchanged) |

Android budget: courtyard +2 draws, each figure +1 draw, needle instances
doubled inside the existing single instanced draw; triangle increases are
merged into existing items where possible.

## Contract checks (all PASS)
- Exact `Environment` ridge item count **15**, material order
  `4 4 23 23 3 3 3 3 3 2 2 23 2 3 4`, **5** rock colliders,
  `ridgeCrestHeightAt(0,0) == 1.818951`, `ridgeSurfaceHeightAt(0,0) == 1.818951`
  (bit-identical to base).
- Main-stream Rng order: 32 courtyard colliders and first 2 banner topPos
  bit-identical to `4b4e916` for seeds 12345 and 777; the last 3 banner
  topPos changed intentionally by the pole-spacing edit, with `env.banners`
  indices updated automatically. Ridge main-stream draws unchanged (uses
  unmodified `makeBox`/`makeRock`).
- Material indices 0..23, `iceSheen` / `snowSparkle` / `useSnowMask` untouched;
  figure materials 9..22 and eye/lip 25..27 unchanged; `poseFigure` interface
  and contrapposto/sole envelope preserved.
- Deterministic from seed, no external asset packs, no lore/rope/snow-climb.

## Verification
- `cd native && make -j4`: clean build.
- `./afterash shot /tmp/opencode/models_court.png 6 768 432` and
  `AA_SCENE=ridge ./afterash shot /tmp/opencode/models_ridge.png 2 768 432`:
  no crashes or broken geometry; downscaled JPGs read and inspected.
  Visible improvement: flowing forked red scarf, readable tailored coat/
  straps/pouches, open iron brazier with visible coals/logs and layered flame
  tongues above rim, denser X-braced timber, folded/frayed separated banners,
  chipped ashlar arches with settled snow, fractured faceted rocks with snow
  caps, finer dry grass, denser snow-frosted conifer needle cards.
- `-D__ANDROID__ -fsyntax-only` clean on all 4 modified `.cpp` sources and
  all 4 headers (only pre-existing warnings from `core/image.hpp`).

## Scope note / deferred
- `native/src/scene/ridge.cpp` is outside `w16-models`' allowed file list, so
  chipped snow-cornice and denser icicle-curtain *wiring* on ridge items 1/11
  was not applied here. `makeCorniceSlab` and `makeIcicleCluster` are provided
  in `render/geometry.hpp` as drop-in helpers for the ridge owner; mesh-only
  use consumes local Rng and preserves the 15-item / 5-collider / mat-order /
  15-14-5 draw contracts.
- The saturated additive flame core inside the brazier is drawn by
  `World::drawFlames` (`game/world.cpp`, outside this swarm's scope); the open
  lattice + dark charred log ends + ember bed break it up as far as geometry
  allows without touching world.cpp.
