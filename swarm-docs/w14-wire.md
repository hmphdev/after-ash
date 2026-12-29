# w14-wire — wiring the w14 lighting / foliage modules into the live renderer

Branch `w14-wire` (based on `3b70573`, which merged `w14-pbr`, `w14-lighting`,
`w14-foliage`). Desktop lookdev stays matched to `v25_court.jpg` /
`v25_ridge_t2.jpg` / `p2_fire_banners.jpg`; Android defaults target the
`<=16.6 ms @576×324` budget with per-feature kill switches.

## Exact wiring

1. **Build / notices**
   - `native/Makefile`: `src/render/gtao.cpp`, `ibl.cpp`, `postfx.cpp` added to `SRCS`.
   - `android/app/src/main/cpp/CMakeLists.txt`: explicit `AA_LIGHTING_SRC` list
     for the same three files (excluded from `GLOB_RECURSE` to avoid duplicates).
   - `THIRD_PARTY_NOTICES.md`: full `swarm-docs/NOTICES-LIGHTING.md` appended.

2. **Foliage** (`native/src/game/world.cpp`)
   - File-scope `aa::FoliageSystem gFoliage` (avoids adding GL types to `world.hpp`).
   - `World::init`: `gFoliage.init(err)`, then `upload(Grass/Weed/Needles,
     env.grassInstances / weedInstances / needleInstances)` (3 static VBOs).
   - `World::shutdown`: `gFoliage.shutdown()` before `renderer.shutdown()`.
   - `World::stepAndDraw`: mirror `FoliageLighting` from `lights` + fire point 0,
     `gFoliage.draw(vp, camPos, t, 1.f)` after opaque solids/rope and before
     additive flames/particles and post. 3 instanced draws, full GL state
     save/restore inside `FoliageSystem::draw`.

3. **Fog / IBL / GTAO in solid shaders** (`native/src/render/renderer.cpp`, `.hpp`)
   - `kSolidFS` and `kSolidFSMobile` splice `PostFx::fogChunk()`,
     `IblEnv::glslChunk()` and `GtaoPass::glslChunk()`, and declare their
     uniforms (`uFog*`, `uIbl*`, `uAo*`, `uBannerUv`).
   - Flat `fogFactorExp2` mix replaced with premultiplied linear HDR fog:
     `vec4 f = aaComputeFog(vWorldPos); fogged = col*(1-f.a)+f.rgb;`
     before ACES/sRGB. `uFogHeightFalloff=0.04`, `uFogHeight=0`,
     `uFogDensity = lights.fogDensity * fogDensityScale`,
     `uFogStrength = fogStrength`, `uFogMoonColor = lights.moonColor*0.18`,
     `uFogFireColor = point[0].color * min(point[0].intensity,8)*0.035`.
     `World::init` multiplies `fogDensityScale` by `2.6` in ridge mode so
     Beer-Lambert extinction matches the high camera / locked v25 blue-grey snow.
   - GTAO (`aaGtaoFactor`) multiplies **only** the hemispheric ambient term.
   - IBL: desktop uses `getIBLIrradiance(N)` (1 fetch at mip 4) +
     `getIBLRadiance(V,N,clamp(roughness,.25,.95))` + `getIBLSpecular`
     (analytic DFG, no LUT); Android uses integer mips only (1 irradiance
     fetch at mip 4 + 1 specular fetch at roughness .75 = mip 3).
   - Sampler units **7** (`uIblEnvMap`, set by `IblEnv::setEnvUnit(7)`) and
     **8** (`uAo`) never collide with the existing 0..6 solid layout.
   - `Renderer::init`: `ibl.init()`, `gtao.init()`, `fx.init()` are optional
     (failures disable only that feature). `Renderer::shutdown` frees all three.
   - `Renderer::beginFrame` uploads `uFog*` + `uAoInvSize`/`uAoStrength` and
     calls `ibl.setMoonDir`/`setFireDir`/`bindUniforms(progSolid)`.
   - `Renderer::applyAo(gl.depthTex, W, H)` called in `World::stepAndDraw`
     after opaque solids, before foliage/post. `GtaoPass::ready()` is false
     until the first `render()` (AO texture is lazy), so `Renderer::gtaoInit`
     tracks successful init. Saves/restores caller FBO+viewport because
     `GtaoPass::resize()` binds FBO 0 before its own state save.

4. **Depth texture** (`native/src/platform/headless_gl.cpp`)
   - `GL_DEPTH24_STENCIL8` + `GL_DEPTH_STENCIL_ATTACHMENT` replaced with
     `GL_DEPTH_COMPONENT24` + `GL_DEPTH_ATTACHMENT` so GTAO can sample `.r`.

5. **Bloom + FXAA** (`Renderer::drawPost`)
   - `fx.setInputIsDisplay(true)` (solid shaders still output ACES+sRGB);
     `fx.setHdrEnabled(false)` on Android (RGBA8 bloom targets).
   - After the legacy graded frame, copy it into `postTex`, call
     `fx.render(postTex, W, H, frameExposure, bloomStrength, fxaaStrength, time)`
     and blit `fx.finalTexture()`/`finalFbo()` back into the caller's FBO.
   - Desktop: half+quarter bloom (5 passes) + FXAA .80; Android: quarter-res
     bloom (3 passes) + FXAA .65; `bloomStrength<=0` skips all bloom passes.

6. **Banner weave fix** (`Material::fineWeave`, mat 8 in `World::init`)
   - Mirror-tile the banner's clean outer UV strip 4×3 (`uBannerUv`) in both
     solid shaders, soften baked linen weave toward weathered cream
     (`mix(albedo, vec3(.30,.27,.22)*uTint, .55)`), `normalScale .75→.15`,
     `albedoTint {0.92,1.00,1.28}→{0.72,0.78,0.98}`. Zero new assets.

## Runtime knobs

Android `adb shell setprop` (read once at `Renderer::init`, restart app):

| Property | Android default | Effect (`0` disables) |
|---|---|---|
| `debug.afterash.ao` | `0.60` | GTAO strength; `0` skips AO pass entirely |
| `debug.afterash.ib` | `0.25` | IBL irradiance/specular intensity |
| `debug.afterash.bloom` | `0.18` | PostFx display-space bloom strength |
| `debug.afterash.fxaa` | `0.65` | PostFx FXAA strength |
| `debug.afterash.fog` | `1.00` | `aaComputeFog` master multiplier |
| `debug.afterash.fog_dens` | `0.55` | multiplier on `lights.fogDensity` (×2.6 on ridge) |
| `debug.afterash.fog_falloff` | `0.04` | height falloff (1/m) |

Desktop env equivalents for lookdev A/B: `AA_AO`, `AA_IBL`, `AA_BLOOM`,
`AA_FXAA`, `AA_FOG`, `AA_FOGDENS`, `AA_FOGFALLOFF` (defaults `.85`, `.25`,
`.20`, `.80`, `1.0`, `.55`, `.04`; ridge density scale ×2.6).

Android budget per frame @576×324: IBL 2 solid fetches, GTAO 8 taps half-res
(288×162), foliage 3 instanced draws, bloom 3 quarter-res passes + composite +
FXAA (~9 taps), 2 extra full-res blits for the display-space PostFx copy.

## Verification

- `cd native && make -j4` clean; desktop shots `768×432`:
  `./afterash shot .../w14wire_final_court.png 6 768 432` and
  `AA_SCENE=ridge ./afterash shot .../w14wire_final_ridge.png 2 768 432`.
  Judged against `swarm-docs/refs/v25_court.jpg`, `v25_ridge_t2.jpg`,
  `p2_fire_banners.jpg`: no black/blown-out AO or bloom; banner banner-region
  banner-region luma 124.7 / std 26.4 vs p2 120.9 / 25.5; ridge p90 141.8 vs v25 143.9.
- GL error harness across all stages (`init`, `clear`, `beginFrame`,
  `applyAo`, `drawPost`) reports `glGetError()==0` for both scenes; the only
  `0x500` seen in full `World::init` is identical on baseline `3b70573`.
- Android syntax checks: `g++ -std=c++20 -fsyntax-only -DNDEBUG -D__ANDROID__
  -I/tmp/opencode/android_stubs -Isrc` clean on `renderer.cpp`, `world.cpp`,
  `platform/headless_gl.cpp` (and all five render modules).
