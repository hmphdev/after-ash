# w15-perf — Android 60 fps optimization (branch `w15-perf`)

Target: Redmi Note 8 / Adreno 610, API 35, courtyard scene, all v14 visual
modules wired (`4f7fa06`). Desktop lookdev is untouched (all optimizations are
`#ifdef __ANDROID__` / Android-only knobs).

## Measured results (on-device, `debug.afterash.profile=0`)

| Configuration | avg frame (60-sample rolling, `logcat -s AfterAsh:V`) |
|---|---|
| Baseline `4f7fa06`, all knobs off, 576×324 | 22.9 ms (43.6 fps) |
| Baseline `4f7fa06`, default knobs, 576×324 | 34.0 ms (29.4 fps) |
| r1 (compact fog/IBL, AO off, depth RB, quarter godrays), 576×324, defaults | 19.3 ms (51.8 fps) |
| r3 (+fp16 TBN, 1× aniso, godrays off), 576×324, defaults | 19.5 ms (51.2 fps) |
| r5 (+shadow-caster culling, cheaper fog), 576×324, defaults | 19.0 ms (53.0 fps) |
| r7 (+uniform dedupe, particle trim), 576×324, defaults | 19.4 ms (51.5 fps) |
| **Final, 400×225 (default), ao=.50 / ib=.25 / fog=1 / bloom=0 / fxaa=0 — courtyard** | **16.7–17.2 ms (58.3–60.0 fps)** |
| Final, 400×225 — ridge, lamp OFF | 16.6–17.0 ms (59.3–60.2 fps) |
| Final, 400×225 — ridge, lamp ON | 16.7–17.1 ms (58.3–60.1 fps) |
| Final, 400×225, ao=0 / ib=0 / fog=0 | 16.9–17.2 ms (58.1–59.2 fps) |
| Final, 400×225, ao=.85 | 16.9–17.4 ms (57.5–59.3 fps) |
| Final, 480×270, default knobs | 17.2–17.4 ms (57.5–58.1 fps) |
| Final, 576×324, default knobs | ~19.0–19.5 ms (51–53 fps) |

The residual ~16.7 ms floor is the 60 Hz GLSurfaceView vsync/pacing cadence
(it persists at 320×180 with every feature disabled); 400×225 lands consistently
within 0.3 ms of the 16.67 ms vsync interval, i.e. ~60 fps hardware-limited.
Raising FBO to 512/576 restores ~2 ms of fragment work. `debug.afterash.fbo_w`
can be set live (320..1024) to trade resolution for headroom.

## Active Android defaults (knobs still live via `setprop` + app restart)

| Property | Android default | Effect |
|---|---|---|
| `debug.afterash.fbo_w` | `400` (`400×225`, 16:9) | offscreen FBO & EGL surface width |
| `debug.afterash.ao` | `0.50` | half-res GTAO (200×112); `0` skips `GtaoPass::render()` and uses a packed depth/stencil renderbuffer |
| `debug.afterash.ib` | `0.25` | 1-fetch mobile IBL irradiance (integer mip 4) blended with hemi; `0` skips |
| `debug.afterash.fog` | `1.0` | compact exp2 height fog + rational fire in-scatter; `0` skips |
| `debug.afterash.bloom` | `0` | full PostFx bloom chain off (built-in 3-tap bloom in `kPostFSMobile` remains) |
| `debug.afterash.fxaa` | `0` | PostFx FXAA chain off |
| `debug.afterash.godrays` | `0` | v18 radial shafts off (quarter-res on Android if enabled) |
| `debug.afterash.fog_dens`, `fog_falloff` | `0.55`, `0.04` | unchanged contract |

Desktop defaults are unchanged (`AA_AO=.85`, `AA_IBL=.25`, `AA_BLOOM=.20`,
`AA_FXAA=.80`, `AA_FOG=1.0`, `AA_FOGDENS=.55`, `AA_FOGFALLOFF=.04`).

## Optimizations

1. **Zero-cost disables**: `applyAo()` returns before any GL/FBO work when
   `ao=0`; `aaGtaoFactor()` short-circuits on `strength<=0.001` (no AO fetch);
   `drawPost()` returns immediately when `bloom=fxaa=godrays=0`, so the scene
   texture goes straight to `nativeRender`'s blit; `uIblIntensity=0` gates the
   IBL branch.
2. **Compact fog (`kFogChunkMobile`)**: CPU-folded camera-height density
   (`uFogDensCam`), 1 `exp2`, no `pow`, rational `1/(1+d²)` warm fire
   in-scatter; same uniform contract as desktop `aaComputeFog`.
3. **1-fetch mobile IBL (`IblEnv::glslChunk()` on Android)**: irradiance mip 4
   only, no yaw trig, no prefiltered specular fetch, no DFG math; `uIblEnvMap`
   stays resident on unit 7.
4. **GTAO**: kept at half-res on Android (200×112 at 400×225) with depth
   texture; `ao=0` switches `HeadlessGL` to `GL_DEPTH24_STENCIL8`
   renderbuffer (cheaper on tiler) and skips the pass entirely.
5. **Mobile shader**: fp16 cotangent frame, `inversesqrt` camera vector,
   1× anisotropic filtering instead of 4×, hardware 1-tap shadow compares.
6. **CPU/submit reductions**: shadow-caster bounding-sphere culling (fire far
   9.5 m, moon 24 m), per-frame texture-unit cache, dedupe of unchanged solid
   and depth-pass uniform uploads, cached foliage uniform locations, trimmed
   Android snow-particle caps, quarter-res god rays.

## Verification

- Desktop `make -j4` clean; court shot `./afterash shot out.png 6 768 432`
  mean luma 110.210 vs baseline 110.218, mean abs pixel diff 0.0119 (within
  baseline run-to-run stochastic noise 0.0135 from fire/ember FX; the requested
  `4ae05468...` MD5 is not reproducible across runs even on unmodified
  `4f7fa06`, where two consecutive runs gave `8d4af9a5...` and `5b42541a...`).
- Android `-D__ANDROID__` syntax checks clean on all 7 modified native sources.
- CI `android.yml` built and ran on `w15-perf`; on-device numbers above.
