# Android 60 fps research — what `/root/ashfall-native/` does on this exact phone

Target: Redmi Note 8, Snapdragon 665 / **Adreno 610**, 1080 short side, 60 Hz.
Measured baseline of After Ash (`42e0f34`, FBO 640×360, via `logcat -d -s AfterAsh:V`):

| Scene | avg frame | solidDrawMs | spriteDrawMs | moonShadow | godRays | post | blit |
|---|---:|---:|---:|---:|---:|---:|---:|
| Courtyard | 100.9 ms (9.9 fps) | 58–60 | 14–25 | 4 | 1.4 | 6.5 | 2.7 |
| Ridge + lamp | 83.8 ms (11.9 fps) | 21–33 | 33–43 | 2 | 1.0 | 5 | 2.0 |
| Courtyard @ 320×180 | 66.0 ms (15.1 fps) | 28.2 | 17.1 | 3 | 1.0 | 2.5 | 1.8 |

The small drop from 640×360 → 320×180 (4× fewer shaded pixels, only 1.5× faster)
proves a large **fixed uber-shader ALU + per-draw-call CPU/driver floor**, not just fill rate.

## Key techniques from ashfall-native (same Adreno 610 hardware)

1. **Display-hardware upscale** (`app/src/main/java/com/ashfall/game/GameSurfaceView.kt:20-21,74-110`):
   `SurfaceHolder.setFixedSize()` sizes the GLES surface to the reduced render grid
   (540 BATTERY / 576 SMOOTH / 720 BALANCED short side, 0 MSAA) and SurfaceFlinger
   scales it to the display for free — "the single biggest win on Adreno 610-class GPUs".
   SGSR engine upscaling was measured *slower* than display scaling (`SMOOTH.md:17`).
   Presets in `GamePrefs.kt:126-140`, `GraphicsSettings.kt:51-88`; dynamic resolution
   via `glBeginQuery(GL_TIME_ELAPSED_EXT)` and `dynScale_` in `renderer.cpp:3141-3189`.
2. **Specialized programs, not an uber-shader** (`engine/shaders.h:319-321,347-351`,
   `renderer.cpp:385-429`): *"Mali/Adreno size every thread for the worst path"*;
   *"one uber-shader with runtime branches measured ~24 ms of a 40 ms frame on an Adreno 610"*.
   Compile-time `#define`s (`FIXED_*`, `Q_SHADOW_TAPS`, `Q_NORMAL_MAP`, `FAST_CEL_CUTOUT`)
   generate multiple small programs. `FAST_CEL_CUTOUT` (`shaders.h:200-235,584-595`)
   moves cel lighting, 2 point lights, rim, emissive and fog into the **vertex shader**,
   leaving the FS as one texture fetch + one shadow tap + fog mix. Opaque modes have
   no `discard` so early-Z / Forward Pixel Kill stay enabled (`shaders.h:527-530`).
3. **`mediump` everywhere except positions/shadow coords** (`README.md:129`):
   "Adreno runs fp16 at twice the rate". `kFinalize` uses Narkowicz ACES + `sqrt(c)`
   sRGB instead of `pow(c, 0.41666)`. Scalar F0 (`float f0 = 0.04`) avoids register blowup.
4. **Cheap post / no bloom chain** (`README.md:118`, `shaders.h:922-986`): fake bloom =
   additive halos + ground light pools; FXAA + 6-tap god rays in **one** fullscreen pass;
   sun rays skipped when light is off screen. `glBlitFramebuffer` fallback (`NO_POST`).
5. **Batched dynamic buffers + orphaning** (`renderer.cpp:2991-3035`, `:1400-1404`):
   `particleCap_ = 3072`, `lineCap_ = 4096`; all particles / streaks in one VBO via
   `glBufferData(... nullptr, GL_STREAM_DRAW)` each frame, `gl_PointSize` for round
   points, 16-bit indices where possible. Orphan every frame to avoid buffer stalls/copies.
   Static scenery in one batch per kind/chunk; cached index-buffer runs capped 128 KiB
   per selection / 256 KiB per frame (`:1663-1690`).
6. **Shadow strategy** (`renderer.cpp:1190-1218`): 16-bit `GL_DEPTH_COMPONENT16` hardware
   compare (`GL_COMPARE_REF_TO_TEXTURE`), 1 PCF tap on BATTERY/SMOOTH/BALANCED vs 4 on HIGH;
   redraw only when light/camera moved > `shadowReach()*0.3f`, shadow dirty, or budget-frame
   change; casters culled per 16 m cell; `shadowed` uniform zeroed beyond `kShadowCull`.
7. **EGL / scheduler** (`GameSurfaceView.kt:32-63,112-162`): 0 MSAA ("4× took the fire
   view from ~45 to ~15 fps at 720p"), `Process.setThreadPriority(THREAD_PRIORITY_DISPLAY)`
   so big.LITTLE keeps the GL thread on a fast core, and `PerformanceHintManager`
   `createHintSession(..., 16_666_667L)` + `reportActualWorkDuration` on API 31+.
   No `glFinish`/`glFlush` in app code.
8. **Tiler hints** (`renderer.cpp:1900-1919,3128-3133`): `bindWindow()`/`windowDone()`/
   `glInvalidateFramebuffer` for depth/stencil; single-sample immutable `glTexStorage2D`
   `GL_RGBA8` (`AFBC/UBWC` compression-friendly), `GL_DEPTH24_STENCIL8` renderbuffer.
9. **Telemetry** (`PerfReport.kt:24-98`, `platform.h:4-7`): GPU timer queries
   (`GL_EXT_disjoint_timer_query`), `cpuMs`, `drawCalls`, and Adreno KGSL sysfs
   (`/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage`, `gpuclk`, `max_gpuclk`).

Measured ashfall-native headless GPU times on this phone (not presented FPS):
- 854×480: spawn/fire 11.3/8.9 ms; 640×360: 8.0/6.4 ms (`STARTUP_WORK2.md:50`).
- Balanced 1280×720 vs Smooth 1024×576: spawn 18.45→13.36 ms, fire 15.82→11.32 ms
  (`SMOOTH.md:11-17`). On 19.5:9: 22.46→13.92 / 20.00→12.01 ms, dense forest 38.89→23.06 ms.
- Cutting foliage cards saved 13.61 ms; cheaper per-vertex cel lighting for cards took
  woodland trail 31.17→21.96 ms (`FOLIAGE_720.md:3-11`).

## Round-13 swarm assignment (all `#ifdef __ANDROID__`, desktop bit-identical)

| Worktree | Files | Target |
|---|---|---|
| `w13-solid` | `native/src/render/renderer.cpp/hpp` | compact mobile solid/post shaders (mediump, specialized lighting, fast ACES/sRGB), no production `glFinish` |
| `w13-sprites` | `native/src/game/world.cpp` | Android particle budgets/caps, shadow-pass throttling, fewer substeps |
| `w13-view` | `android_entry.cpp`, `AfterAshView.kt`, `MainActivity.kt` | `holder.setFixedSize` display upscale (default 576×324), no `glFinish`, `THREAD_PRIORITY_DISPLAY` + PerformanceHintManager |

Follow-up if sprite draw calls remain high after merge: batched/orphaned dynamic
sprite VBO (one draw per texture) in `renderer.cpp` + `world.cpp`, mirroring
ashfall-native's `particleCap_`/`lineCap_` batching.
