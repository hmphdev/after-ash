# Android mobile quality tier — Adreno 610 GPU-timeout fix

Worktree `/tmp/opencode/wt/w12-android`, branch `w12-android`, based on master `bb9f0c3`
(v25 renderer; fast-forward merged before edits). Target device: Redmi Note 8
(SD665 / Adreno 610), 2340×1080 display, observed KGSL watchdog reset:

```
04:04:03.415 E kgsl-3d0: mphdev.afterash[29195]: gpu timeout ctx 21 ts 153216
04:04:03.415 E kgsl-3d0: mphdev.afterash[29195]: gpu fault ctx 21 ... status 00EF15E5
04:04:03.418 W Adreno-GSL: IOCTL_KGSL_DEVICE_WAITTIMESTAMP_CTXTID failed: errno 35
```

All native changes are `#ifdef __ANDROID__` only. Desktop/Mesa GLSL source strings
were verified **byte-identical** to `bb9f0c3` (`kSolidFS`, `kPostFS`,
`kGodRayBlurFS` dumps diffed with zero differences).

## Exact changes

### 1. `android/app/src/main/cpp/android_entry.cpp`
- `constexpr int AA_FBO_W = 768, AA_FBO_H = 432;` (16:9 exact lookdev grid).
- `g_viewW/g_viewH` remain the display/blit viewport (2340×1080); new
  `g_fboW/g_fboH` are used by `initWorld()` → `World::init(g_fboW, g_fboH, ...)`
  and `nativeResize()` → `g_world->gl.resize(g_fboW, g_fboH)`, so neither
  `World::init` nor `HeadlessGL::resize` ever allocates 2340×1080.
  `nativeRender()` still bilinearly blits `g_world->gl.colorTex` over the full
  display with `glViewport(0, 0, g_viewW, g_viewH)` — 7.6× fewer shaded
  fragments (331k vs 2.53M) with the chunky 768×432 lookdev pixel grid.
- Log: `AA_LOGI("World ready FBO %dx%d display %dx%d seed=%llu ridge=%d", ...)`.
- `nativeStep()` measures wall-clock intervals with `std::chrono::steady_clock`
  and logs every 60 frames: `AA_LOGI("avg frame %.1f ms (%.1f fps)", ...)`
  (pauses >1 s ignored so the average reflects live rendering).

### 2. `native/src/render/renderer.cpp` + `renderer.hpp` (`#ifdef __ANDROID__` only)
- **Shadow targets**: moon 2048²/1024² → **512²/256²**; fire 1024²/512² →
  **256²/128²** (16× fewer depth texels for each pass, far better Adreno
  tiled-cache locality).
- **Moon PCF** (`shadowVisibility`): 5×5 = 25 taps → **3×3 = 9 taps**,
  tent weights `2-|i|` in each axis (64% fewer shadow texture fetches).
  Fire PCF stays 3×3 tent (already minimal).
- **`progSolid` height/parallax relief**: the 2-step `uHeightMap` parallax
  block and its `tangentBasis` derivative math are compiled out on Android;
  `creviceAO = 1.0`, `drawSolid` forces `uParallaxScale = 0.f`, and
  `hasTB` only evaluates `tangentBasis` for `uHasNormal > 0.5`. No extra
  height fetches at all on Android (`stoneCav = 1.0` equivalent for w26's
  ±0.0085 UV stone-cavity taps; note master `bb9f0c3` is pre-w26, so those
  taps are not present in this baseline, and the guard is documented for
  when w26 lands).
- **`snowFBM` (progSolid)**: 3 octaves → **2 octaves** on Android
  (12 → 8 sin-hashes per call × 3 calls per snow/ground fragment,
  renormalised by 0.75). `snowValueNoise` micro-relief and aurora kept.
- **`progPost` bloom**: 17-tap bright-pass blur → **5 taps** (center .44,
  4 axis ±2 px .14, weights sum to 1.0), 12 fewer texture fetches per
  post pixel; warm fire/lamp halo preserved.
- **`kGodRayBlurFS`**: 14-tap radial march → **7 taps** over the same 0.75
  ray length, decay `0.94² = 0.8836` per step for comparable falloff.
  God rays + aurora + stipple/grain are kept (cheap at 768×432).
- **`drawPost` scene copy**: on Android, `glCopyTexSubImage2D` from the
  tiled FBO attachment is replaced with an FBO-to-FBO
  `glBlitFramebuffer(..., GL_COLOR_BUFFER_BIT, GL_NEAREST)` into a
  texture-backed `postFbo` (`#ifdef __ANDROID__ unsigned postFbo` in
  `Renderer`), keeping the copy GPU-side instead of forcing a GMEM resolve
  plus texture re-upload. Desktop is unchanged (`glCopyTexSubImage2D`).

### 3. `android/app/src/main/java/com/hmphdev/afterash/AfterAshView.kt`
- `renderMode = RENDERMODE_WHEN_DIRTY` with a dedicated `HandlerThread`
  frame pump posting `requestRender()` at ~16.6 ms (60 Hz display refresh)
  intervals, subtracting each frame's own duration from the delay. No cap
  below 60 fps: if a frame takes longer than 16.6 ms, the next frame is
  requested immediately. This avoids redundant draws within one vsync.
- `onPause()`, `onResume()`, and `onDetachedFromWindow()` stop/restart the
  pump cleanly. A `SurfaceHolder.Callback2` registered on `holder` handles
  surface destruction (`GLSurfaceView.surfaceDestroyed` is final in the SDK),
  stopping the pump and queuing `NativeEngine.nativeShutdown()` onto the GL
  thread while its EGL context is still current. Touch joystick and buttons
  are untouched.

### 4. `.github/workflows/android.yml`
- Unchanged (`workflow_dispatch` + push to master).

## Desktop bit-identical proof (Mesa llvmpipe, 768×432, tick 6)

```
cd /tmp/opencode/wt/w12-android/native
make clean && make -j4
./afterash shot /tmp/opencode/w12_android_final_court.png 6 768 432
md5sum /tmp/opencode/w12_android_final_court.png
5e5c5908732d1a0b66fbf777c925cf6a  /tmp/opencode/w12_android_final_court.png
```

Authoritative baseline: `/root/After-Ash/shots-out/v25_court_t6.png` =
`5e5c5908732d1a0b66fbf777c925cf6a` (DET=PASS).

Compile checks:
- `g++ -std=c++20 -fsyntax-only -DNDEBUG -Isrc src/render/renderer.cpp` — clean.
- `g++ -std=c++20 -fsyntax-only -DNDEBUG -D__ANDROID__ -I/tmp/opencode/android_stubs -Isrc src/render/renderer.cpp` — clean.
- `g++ -std=c++20 -fsyntax-only -DNDEBUG -D__ANDROID__ -I/tmp/opencode/android_stubs -Isrc ../android/app/src/main/cpp/android_entry.cpp` (real `game/world.hpp`) — clean.
- Android GLSL strings dumped with `-D__ANDROID__` contain 2-octave FBM,
  3×3 moon PCF, 5-tap bloom, 7-tap god-ray blur, and no parallax block.

## Expected savings vs crashing build

| Factor | Before | Android tier | Reduction |
|---|---:|---:|---:|
| Shaded FBO px | 2340×1080 (2.53M) | 768×432 (331k) | 7.6× |
| Moon shadow depth texels | 2048² (4.19M) | 512² (262k) | 16× |
| Fire shadow depth texels | 1024² (1.05M) | 256² (65k) | 16× |
| Moon PCF taps / fragment | 25 | 9 | 2.8× |
| Height-map taps / fragment | 2 (+0–4 w26 cavity) | 0 | ∞ |
| Bloom taps / post px | 17 | 5 | 3.4× |
| God-ray march taps | 14 | 7 | 2× |
| FBM sin-hashes (×3/frag) | 18 | 12 | 1.5× |
| Frame pacing | continuous | 60 Hz vsync | no duplicate draws |
