# w13-solid — Android-only compact solid + post shader tier

Target: Redmi Note 8 (SD665 / Adreno 610), 640x360 prop FBO, courtyard baseline
`avg 100.9 ms`, `solidDrawMs ~58-60`, `spriteDrawMs ~14-25`, `moonShadowMs ~4`,
`godRaysMs ~1.5`, `postMs ~6.5`, blit `2.5`. Desktop is bit-identical to `42e0f34`.

All changes live in `native/src/render/renderer.cpp` under `#ifdef __ANDROID__`
(or `#ifndef __ANDROID__` / `#else` guards). No renderer.hpp change needed.

## What changed

1. **Separate compact Android programs (no uber-shader runtime branches)**
   - `kSolidVSMobile` + `kSolidFSMobile`: `precision mediump float;` (fp16 at 2x
     fp16 rate on Adreno 6xx), `highp` reserved for `vWorldPos`, `uCamPos`,
     `uShadowVP`, `uFireShadowVP` and shadow UV/depth refs. `mediump` varyings
     for normal/UV/local pos.
   - Removed from the Android fragment source: `snowFBM`, `snowValueNoise`,
     `sparkHash`/snow sparkle, `tangentBasis`, `perturbNormal`, normal-map and
     roughness-map fetches, height parallax + cavity AO taps, fire-haze
     multi-smoothstep stack, v20/v23 charcoal/coat/skin rim stacks, GGX D/G/F
     with `pow(...,5)`, the 4-point + 2-spot uniform arrays and loops, and
     `pow()` sRGB encoding.
   - Kept the look: albedo texture * tint (hardware sRGB decode), world snow
     mask (prints/scrapes), 1-hash albedo variation, soft ground snow-patch
     dither + cold ambient grounding, hemisphere ambient + fake AO, moon
     directional diffuse + cheap ^8 specular, 1 fire point (slot 0) with warm
     upward ground bounce, 1 lamp cone (spot slot 0), compact teal ice sheen
     and cool charcoal coat rim, exp2 fog, Narkowicz ACES + `sqrt()` sRGB.
   - Only 4 texture units bound per draw (albedo, snow mask, moon shadow, fire
     shadow) instead of 7; ~16 uniform uploads instead of ~35; no CPU point/spot
     array packing (`#ifndef __ANDROID__`).

2. **Hardware shadow compare + 16-bit depth**
   - `makeShadowTarget` on Android allocates `GL_DEPTH_COMPONENT16` +
     `GL_UNSIGNED_SHORT` and enables `GL_COMPARE_REF_TO_TEXTURE` /
     `GL_LEQUAL` after FBO completeness is verified.
   - Mobile solid FS declares `highp sampler2DShadow` and takes exactly one
     hardware compare tap for moon and one for fire (with the same slope-scaled
     normal offset and bias as baseline), replacing the 25-tap / 9-tap PCF
     loops and ALU depth compares.

3. **Compact Android post + flat + sprite shaders**
   - `kPostFSMobile`: `mediump`, 3 bloom taps total (center + 2 axis) with a
     `max(rgb-0.45,0)` bright-pass instead of 17 taps, 1 god-ray tap, mild
     toe/warm-highlight/shadow-pedestal grade, sqrt-free vignette
     (`dot(q,q)`), 1-op interleaved-gradient grain. Drops the aurora sine
     stack, stipple/dash hash stack and 3-channel grain hashes.
   - `kFlatFSMobile` / `kSpriteFSMobile`: `mediump`, shared Narkowicz ACES +
     `sqrt()` sRGB chunk (`kTonemapChunkMobile`), no `pow()`.

4. **Zero production `glFinish()`**
   - All five `glFinish()` probes (endShadowPass, drawGodRays, 2 in drawPost,
     drawSpriteRoll) plus all `gTiming` chrono work are gated behind
     `debugProfileEnabled()`, which reads
     `__system_property_get("debug.afterash.profile", buf) > 0 && buf[0]=='1'`
     once (cached). Default production path has zero CPU/GPU serialization;
     the `AA_LOGI("gpu moonShadowMs ...")` log line still works when enabled.

5. **Tiler-friendly depth invalidate**
   - In `drawPost` on Android, after the color scene copy is taken and the
     caller's FBO restored, `glInvalidateFramebuffer(GL_FRAMEBUFFER, 1,
     &GL_DEPTH_ATTACHMENT)` discards the dead main-FBO depth tile. Safe because
     all remaining passes are fullscreen with depth off, shadow passes use
     their own depth targets, and the next frame's `clear()` clears depth.

## Expected savings (640x360, courtyard)

| Stage | Baseline | Expected | Why |
|---|---|---|---|
| solidDrawMs | ~58-60 ms | 5-9 ms | fp16 mediump ALU, ~1/6 the fragment instructions, 1 shadow tap/hardware compare, 2-3 texture fetches instead of ~7, 4 binds + 16 uniforms per draw |
| postMs | ~6.5 ms | 1-2 ms | 3 bloom taps, no aurora/stipple/multi-hash grade, mediump |
| spriteDrawMs | ~14-25 ms | moderate drop | mediump FS + sqrt sRGB instead of pow |
| moonShadowMs | ~4 ms | ~2-3 ms | 16-bit depth target (unchanged 512/256 sizes) |
| glFinish stalls | 5/frame | 0/frame | async production path |

Combined with the other swarm tracks (sprite overdraw / Android entry), this
targets <=16.7 ms (60 fps) on the device.

## Verification

- `make clean && make -j4 && ./afterash shot /tmp/opencode/w13_solid_court.png 6 768 432`
  -> `5e5c5908732d1a0b66fbf777c925cf6a` (desktop bit-identical to `42e0f34`).
- `g++ -std=c++20 -fsyntax-only -DNDEBUG -D__ANDROID__ -I/tmp/opencode/android_stubs -Isrc src/render/renderer.cpp` -> pass.
- `g++ -std=c++20 -fsyntax-only -DNDEBUG -Isrc src/render/renderer.cpp` -> pass.
- All five Android GLSL ES 3.00 shader sources extracted and compiled/linked
  against a GLES3 (Mesa 25) context -> all OK.
- Android-compiled renderer (`-D__ANDROID__`) linked into the headless shot
  harness renders a full courtyard frame with intact composition, moonlight,
  fire pool, lamp cone and fog (visual smoke test; no device measurement here).
