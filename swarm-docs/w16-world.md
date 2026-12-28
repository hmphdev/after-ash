# w16-world — ridge lamp blowout fix, charcoal heroine, mat 24/25/26/27 bindings, flame seating

Worktree: `/tmp/opencode/wt/w12-world` (branch `w12-world`, fast-forward merged master `adf512a` first).
Owned files only: `native/src/game/world.hpp`, `native/src/game/world.cpp`. Text-only (no image reads, no game runs).
Compile-check: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -I /tmp/opencode/w16_hdr -I native/src -c native/src/game/world.cpp -o /tmp/opencode/w16_world.o` → exit 0 (only the 2 pre-existing `-Wmisleading-indentation` warnings in untouched `native/src/core/image.hpp:23,26`). `/tmp/opencode/w16_hdr/render/renderer.hpp` is an overlay of the current `renderer.hpp` carrying the documented w16-render `Material` fields (`softEdge`, `coldMix`, `softFeather`, `softPlanar`) and `Renderer::setAurora(float)` declaration, since the w16-render/w16-aurora branch was not yet merged into this worktree's `master` (`adf512a`) at check time. Once merged, the plain `-I native/src` check compiles identically.

## 1. Ridge lamp walk blowout fix (`stepAndDraw`, `world.cpp:822-853`)

Root cause addressed: closer ridge camera (`dist 9.4`), hero spot 7.5 `{1,.80,.50}`, hero warm point fill 1.2, warm cone additive → p99 247.7 (ref2 221.1), clipped `any>250` 1.467% / largest CC 3985px (v15 0.156% / 332px), bright `L>170` R/B 0.813 (v15 0.953, ref2 1.072) — a clipped cold-white ellipse.

| Constant | Before | After |
|---|---:|---:|
| `lights.spots[0].intensity` (hero) | `7.5f` | **`4.8f`** |
| `lights.spots[0].color` | `{1.f,.80f,.50f}` | **`{1.f,.72f,.42f}`** |
| `lights.spots[1].intensity` (companion, ridge only) | `5.5f` | **`3.6f`** |
| `lights.spots[1].color` | `{1.f,.76f,.45f}` | **`{1.f,.68f,.38f}`** |
| `lights.points[3].intensity` (warm hero-lamp fill, ridge lampOn only) | `1.2f` | **`0.42f`** |

Unchanged: spot ranges `15.f`/`11.f`, `cosInner` `.90f`/`.86f`, `cosOuter` `.72f`/`.70f`, lamp positions/dirs, `points[3].color {1.f,.62f,.30f}` and `range 3.5f`, light count (`4` ridge lampOn / `1` ridge idle / `2` courtyard), volumetric cone tints `{1.f,.72f,.38f}` (hero) and `{1.f,.68f,.34f}` (companion), all cone additive sizes/opacities, snow/lamp particle tints.
Target: p99 ~215-225, `%>250 <0.2%`, largest clipped CC `<200px`, `L>170` R/B `>=1.05` (ref2 1.072), broad warm-white burst on snow ~4-8% of content, not a flat white disc.

## 2. Courtyard heroine dark charcoal (fire pool untouched)

`world.cpp:127-136` — fire point slot 0 range `5.2` / base intensity `7.2` (cap `8.5`), slot 1 `1.2`/`2.8m`, flame HDR tints, exposure `1.38-...`, and shadow passes are **unchanged**, so the warm pool stays at v16's measured `radEq 99.7px` / `warm% 10.70` (ref1 `97.3` / `10.34`).

| Material | Before (`L()` = sRGB→linear) | After | Linear approx. |
|---|---|---|---|
| 9 hero coat | `L(0.22f,0.26f,0.32f)` | **`L(0.10f,0.11f,0.14f)`** | `(.0074,.0086,.0141)` vs `(.0384,.0552,.0848)` (~2.2-5x darker) |
| 10 companion coat (ridge only) | `L(0.50f,0.39f,0.20f)` | **`L(0.40f,0.31f,0.16f)`** | ~0.64x linear (slight darken) |
| 12 skin | `L(0.72f,0.54f,0.40f)` | **`L(0.58f,0.43f,0.32f)`** | ~0.64x linear |

Mat 20 scarf hero red `L(0.62f,0.12f,0.14f)`, mat 11 dark cloth, mats 13-19, 21-22 and all env/wood/ice tints (incl. mat 4 snow, mat 5/6 bark, mat 23 ice) unchanged.

## 3. Material slots 24-27 + footprint decal (exact indices)

`world.cpp:166-195` (mat 24 exact line range **166-178**; face mats **179-183**). Indices `0..23` are bit-identical to master `adf512a` (mat 4 snow stays bright for ridge slope/snow trees; mat 5/6 bark PBR intact).

Mat 24 is the exact recommended w16-render setup (clone mat 4, then override — avoids double-darkening from a raw linear tint × `coldMix`):

```cpp
materials.push_back(materials[4]);        // snowMap/snowN/snowR + useSnowMask + snowSparkle
materials[24].albedoTint = {0.72f, 0.78f, 0.90f};
materials[24].snowSparkle = 0.35f;
materials[24].hasHeight = false; materials[24].parallaxScale = 0.f;
materials[24].softEdge = true;
materials[24].coldMix = 0.75f;
materials[24].softFeather = 0.30f;
materials[24].softPlanar = false;         // makeRock spherical UVs on drifts/caps
```

`opacity 1.f`, `additive false`, `normalScale 1.0f`, `metallic 0.f`, `useSnowMask true` are inherited unchanged from mat 4. The earlier placeholder `snowHeightTex` upload/member/release was removed entirely (mat 24 has `hasHeight=false`, no height tap). All 24 courtyard snow drift/cap items in `environment.cpp` use mat 24 per `w16-env.md`; mat 4 remains bright for ridge slope item 0 and snow-tree loads. No new RNG draws.

| Slot | Usage | Exact binding |
|---:|---|---|
| **25** | `eyeWhite` (sclera) | `albedoTint=L(0.86f,0.86f,0.84f)`, `roughness=0.35f` |
| **26** | `eyeIris` (iris/pupil/eyelash/brow) | `albedoTint=L(0.035f,0.030f,0.035f)`, `roughness=0.7f` |
| **27** | `lip` | `albedoTint=L(0.34f,0.16f,0.16f)`, `roughness=0.8f` |

Footprint decal (`opacity 0.99f`, unused by draws — prints come from the world snow mask) moved from slot 24 to the end of the vector so 25/26/27 stay exact; `footprintMatId` is computed dynamically as `materials.size()-1` (now 28) and is not referenced by any draw call. No textures on mats 25-27; no new RNG draws.

## 3b. Aurora enable (`World::init`, `world.cpp:31-34`)

```cpp
  /* v16 aurora: subtle drifting green/teal/violet curtain in dark sky pixels
     (kPostFS, gated to lum<~0.18 so snow/fire/hero stay untouched); both
     courtyard and ridge are night scenes. Set to 0.f to disable. */
  renderer.setAurora(0.75f);
```

Called once right after `renderer.init(err)` at **`native/src/game/world.cpp:34`**, so it applies to both courtyard and ridge night scenes (0.f disables). No other changes.

## 4. Flame sprite heights for ~0.65x brazier/timber (`drawFlames`, `world.cpp:516-560`)

Anticipating the environment agent's ~0.65x brazier/timber shrink (not yet merged in `adf512a`), all flame sprite centers were lowered so the burst rises above the smaller basket rim. Sizes, tints, opacities, flicker phases, ember glow discs (ground y `.03`/`.025`) are unchanged.

| Sprite group | Before y | After y |
|---|---:|---:|
| `defs[0]` outer (`s .62`) | `.54f` | **`.37f`** |
| `defs[1]` mid (`s .40`) | `.62f` | **`.42f`** |
| `defs[2]` inner (`s .28`) | `.70f` | **`.48f`** |
| `defs[3]` core (`s .12`) | `.76f` | **`.52f`** |
| 2 hot-core tongues | `.68f + i*.08f` (`.68/.76`) | **`.46f + i*.055f`** (`.46/.515`) |
| 2 gust-leaning tongues | `.72f + .06f*i` (`.72/.78`) | **`.48f + .04f*i`** (`.48/.52`) |
| `drawParticles` `fireC.y` (near-fire flake tint) | `.6f` | **`.42f`** |
| ember `c.y` base (`+ rise`, rise stays `life*3.1f`) | `.55f` | **`.38f`** |

Fire point light `points[0].pos.y = .75f + flick*.02f` and the 158° fire shadow pass are intentionally unchanged to preserve the v16 warm pool size and radial shadow fan.

## 5. Preserved v15/v16 world work

Landscape camera defaults `az -0.18f`, `el -0.14f`, `dist 3.6f`, `fovY 46°`; ridge camera `az .48f`, `el .50f`, `dist 9.4f`; courtyard target bias `.83f` / `y 1.30f`; courtyard companion, rope, companion spot/cone and companion shadow casters all `ridgeMode`-gated; bark raw-linear tints + `woodNormalTex`/`woodRoughTex`; fire point-shadow pass + moon PCF shadow pass; height bindings (stone/ground/rock parallax + default `renderer.setHeightMap(stoneHeightTex)`); snow mask opt-in + throttled re-upload; wind-blown streak roll `wind3.y=-1.0`, 420 coneSnow, 420 streak cap, 220 far / 180 near-round caps; deterministic RNG draw order (no new draws); `L()` lambda and all light/particle stepping unchanged. `world.hpp` is unchanged from master `adf512a`.
