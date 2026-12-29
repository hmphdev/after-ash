# w14-foliage — fractal branching conifers + GPU-instanced foliage

## What changed
- `native/src/scene/fractal_tree.{hpp,cpp}` (new): deterministic 3-tier
  fractal branching conifer generator (`aa::generateFractalTree(Rng&, height)`)
  with golden-angle `2.39996`, geotropism `+0.18Y`, `lenRatio .62-.70`,
  `radRatio .55-.60`, folded 4-tri drooping boughs, cool snow tint baked on
  upward-facing bough faces (mat 4 snow / mat 5-6 bark), plus
  `aa::makeNeedleCutoutAtlas()` / `makeGrassCutoutAtlas()` 2x2 RGBA cutout
  atlases with 6-pass alpha-edge RGB dilation.
- `native/src/render/foliage.{hpp,cpp}` (new): self-contained `aa::FoliageSystem`
  with `init()/shutdown()/uploadInstances(kind, vector<float>)/draw(vp, camPos,
  windTime, gust)` and `setLighting(FoliageLighting)`. One shared crossed-quad
  card VBO (4 tris/card), one static instance VBO per kind (`vec4 posScale` +
  `vec4 tintPhase`, divisor 1), one `glDrawElementsInstanced` per kind
  (Grass/Weed/Needles = 3 draw calls). GLES 3.00 VS uses the phone-proven
  travelling-gust wind field (`t²` bend); FS uses the fwidth-widened alpha
  cutoff `max(0.5 - 0.5*fwidth(alpha), 0.25)`, coverage-preserving mip chain,
  `invariant gl_Position`, distance-fade cutoff, hemisphere+moon+fire tint,
  exp2 fog + ACES + `sqrt()` sRGB on Android (`mediump` FS).
  Attribution: `THIRD_PARTY_NOTICES.md`; wind/alpha-cutoff field adapted from
  `/root/ashfall-native/app/src/main/cpp/engine/shaders.h:142-168,532-546`.
- `native/src/scene/environment.{hpp,cpp}`: the 2 stacked-cone conifers now use
  `generateFractalTree()` tier 0 (same 2 item slots, same materials, yaws,
  colliders, banners); added `grassInstances`, `weedInstances`,
  `needleInstances` (8 floats/instance, `FoliageInstance` helper) placed
  deterministically near stones, wall/arch bases, road edges and on tree
  boughs. Court: 159 grass / 24 weed / 396 needle cards.
- `native/src/scene/ridge.{hpp,cpp}`: added 137 grass / 14 weed instances near
  snow shoulder edge and rock bases; all 15 items / 5 colliders / main Rng
  stream unchanged.
- `native/Makefile`: added the two new .cpp files.

Item indices, colliders, banners, firePos and material IDs are byte-identical
to `7e72d19` (verified by item-by-item dump diff; only the 4 tree item mesh
triangle counts changed).

## Exact wiring calls for `native/src/game/world.cpp` (after w14-pbr merges)

1. `world.hpp`: `#include "render/foliage.hpp"` and add member
   `FoliageSystem foliage;` next to `Renderer renderer;`.
2. `World::init` right after `env = ridgeMode ? buildRidge(rng) : buildEnvironment(rng);`:
   ```cpp
   if(!foliage.init(err)) return false;
   foliage.upload(FoliageSystem::Grass,   env.grassInstances);
   foliage.upload(FoliageSystem::Weed,    env.weedInstances);
   foliage.upload(FoliageSystem::Needles, env.needleInstances);
   ```
   (No new `Material` slots or textures needed; `FoliageSystem` owns its atlases.)
3. `World::shutdown`: call `foliage.shutdown();` (before `renderer.shutdown()`).
4. `World::stepAndDraw`, after `renderer.beginFrame(vp, lights)` / environment +
   figure draws and before `renderer.drawPost(...)`:
   ```cpp
   FoliageLighting fl;
   fl.moonDir = lights.moonDir; fl.moonColor = lights.moonColor;
   fl.moonIntensity = lights.moonIntensity;
   fl.skyAmbient = lights.skyAmbient; fl.groundAmbient = lights.groundAmbient;
   fl.ambientIntensity = lights.ambientIntensity;
   fl.fogColor = lights.fogColor; fl.fogDensity = lights.fogDensity;
   fl.exposure = lights.exposure;
   if(lights.pointCount > 0){
     fl.firePos = lights.points[0].pos;
     fl.fireColor = lights.points[0].color;
     fl.fireIntensity = lights.points[0].intensity;
     fl.fireRange = lights.points[0].range;
   }
   foliage.setLighting(fl);
   foliage.draw(vp, camPos, t, 1.f);
   ```
   `draw` saves/restores GL program, VAO, texture binding, cull/blend/depth
   state, and never touches opaque scene programs (early-Z preserved).
   Optional: pass the animated `g` gust scalar (0..1) instead of `1.f`.

## Verification
- `native && make -j4`: clean.
- `./afterash shot /tmp/opencode/w14_foliage_court.png 6 768 432` and
  `AA_SCENE=ridge ./afterash shot /tmp/opencode/w14_foliage_ridge.png 6 768 432`:
  no crash, no scene regressions, fractal conifers render in place of cones.
- Standalone GLES3 harness (`FoliageSystem::init` + `upload` + `draw` with all
  court + ridge instances): all 3 VS + FS variants compile/link, `glGetError()==0`.
  Preview build with the wiring above confirmed visible dry grass tufts and
  snow-laden needle cards without glitches.
- Android syntax checks: `-D__ANDROID__ -I/tmp/opencode/android_stubs` clean on
  all new/modified files; Android FS (`mediump` + `sqrt()`) compiles.
