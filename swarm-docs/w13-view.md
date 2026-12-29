# w13-view — display-hardware upscale, CPU/GPU overlap, scheduler priority

Target device: Redmi Note 8 (SD665 / Adreno 610), 2340x1080 landscape.
Based on `42e0f34`. Files changed:

- `android/app/src/main/java/com/hmphdev/afterash/AfterAshView.kt`
- `android/app/src/main/cpp/android_entry.cpp`
- `swarm-docs/w13-view.md` (this file)

## 1. Display-hardware upscale via `SurfaceHolder.setFixedSize`

Baseline: `World` rendered into a 640x360 FBO, then `nativeRender()` blitted that
texture to a full-resolution 2340x1080 GLSurfaceView default framebuffer —
2.53M fragments and ~2.5 ms/frame spent on a plain texture copy, plus the
EGL surface allocated full-resolution color/depth/stencil buffers.

Now `AfterAshView` fixes the EGL surface to the exact 16:9 FBO grid
(`DEFAULT_FBO_W = 576` → `576x324`, 186,624 pixels), mirroring
`AA_FBO_W = 576` / `AA_FBO_H = 324` in `android_entry.cpp`. SurfaceFlinger
scales that buffer to the full 2340x1080 display in hardware at no GPU cost
(the same trick proven on Adreno 610 in `/root/ashfall-native`).

- `applyFixedSize()` (UI thread) reads `debug.afterash.fbo_w` (clamped
  320..1024, `h = w * 9 / 16`), checks `holder.surfaceFrame`, and calls
  `holder.setFixedSize(w, h)` only when different. Called in `init` (before
  surface creation), `onSizeChanged`, `onResume`, and posted from our
  `SurfaceHolder.Callback2.surfaceCreated` after surface recreation.
- The existing `Callback2` teardown pattern is preserved verbatim
  (`surfaceDestroyed` → `stopPump()`, `closeHintSession()`,
  `queueEvent { NativeEngine.nativeShutdown() }`), so fixed-size surface
  recreation and activity teardown still clean up GL objects on the GL thread.
- `onSurfaceCreated` now passes `holder.surfaceFrame` (actual surface size)
  rather than `width`/`height` of the full-screen View to `nativeInit`;
  `onSurfaceChanged` forwards the fixed size to `nativeResize`.
- `nativeRender()` queries the live EGL draw surface with `eglQuerySurface`
  (`EGL_WIDTH`/`EGL_HEIGHT`) and uses that for `glViewport(0, 0, g_viewW, g_viewH)`,
  so the blit always targets the true surface dimensions even across surface
  recreation or prop changes. `g_viewW`/`g_viewH` default to `AA_FBO_W/H`
  and are also kept in sync by `nativeResize`.

**Expected savings:** ~2.4 ms/frame on the blit (2.53M → 0.19M fragments,
~13.6x fewer pixels; ~0.1 ms blit), plus ~4x smaller default EGL surface
color/depth allocations. World's offscreen FBO drops from 640x360 (230k) to
576x324 (187k), a further ~19% fewer scene fragments.

## 2. Live `debug.afterash.fbo_w` knob

- `android_entry.cpp`: `fboWidthFromProp()` / `refreshFboSize()` unchanged in
  behavior (clamp 320..1024, `h = w * 9 / 16`), still applied on every
  `nativeStep` / `nativeInit` / `nativeResize` with no rebuild or restart.
- `AfterAshView`: `fboWidthFromProp()` mirrors it via best-effort reflection on
  `android.os.SystemProperties.get(String, String)` wrapped in `runCatching`
  (falls back to `DEFAULT_FBO_W` when hidden-API reflection is restricted).
  `onDrawFrame` checks at ~2 Hz; on change it posts `applyFixedSize()` to the
  UI thread, so the recreated surface tracks the new FBO size 1:1.

## 3. Diagnostic `glFinish()` gated behind profiling

Both `glFinish()` calls (in `nativeStep` and `nativeRender`) now run only when
`adb shell setprop debug.afterash.profile 1`. The `step total` and `blit`
timing logs are gated with them; the rolling `avg frame %.1f ms (%.1f fps)`
log remains unconditional. Production frames no longer force a CPU/GPU
pipeline stall.

`__system_property_get` declaration is guarded with `__has_include` so the
host-side syntax-check stub set without `<sys/system_properties.h>` still
compiles while the real NDK uses its official header.

## 4. Render-thread priority + PerformanceHintManager

- `onSurfaceCreated`: `Process.setThreadPriority(Process.THREAD_PRIORITY_DISPLAY)`
  on GLSurfaceView's render thread (SD665 has only two fast cores).
- API 31+ (`Build.VERSION.SDK_INT >= 31`): creates a
  `PerformanceHintManager.Session` for `Process.myTid()` with a
  16_666_667 ns target, calls `reportActualWorkDuration(frameNanos)` at the
  end of `onDrawFrame`, and closes the old session before recreating / on
  `surfaceDestroyed` and `onDetachedFromWindow`. Everything wrapped in
  `runCatching` and stored in `Any?` (loosely typed for `minSdk = 26`),
  mirroring the proven `/root/ashfall-native/GameSurfaceView.kt` pattern.

## 5. EGL config: explicit 0x MSAA, 8/8/8/8, 16-bit depth, 0 stencil

Replaced `setEGLConfigChooser(8, 8, 8, 8, 24, 8)` (last arg was stencil, not
samples) with `SurfaceConfigChooser`, which explicitly requests
`EGL_SAMPLE_BUFFERS = 0`, `EGL_SAMPLES = 0`, RGBA8888, 16-bit depth,
0 stencil, ES3 renderable; falls back to RGB565 / 16-bit depth / 0 stencil.
Scene depth/stencil lives in `HeadlessGL`'s FBO (`GL_DEPTH24_STENCIL8`), and
the default framebuffer only receives a depth-test-disabled blit, so reducing
surface depth/stencil does not affect the look.

## Verification

- C++ syntax (exact task command):
  `g++ -std=c++20 -fsyntax-only -DNDEBUG -D__ANDROID__ -I/tmp/opencode/android_stubs -I/tmp/opencode/wt/w13-view/native/src android/app/src/main/cpp/android_entry.cpp` → OK.
  Also OK with `-I/tmp/opencode/android-stubs` (alternate stub dir containing
  `sys/system_properties.h`).
- Kotlin: no local `kotlinc`/Gradle; reviewed imports, API-31 guards,
  nullability, `SurfaceHolder.Callback2` overrides, and `EGLConfigChooser`
  signature against the equivalent proven code in
  `/root/ashfall-native/app/src/main/java/com/ashfall/game/GameSurfaceView.kt`.
  CI Gradle build will compile `AfterAshView.kt`.
- `MainActivity.kt` and `build.gradle.kts` needed no changes.

## On-device checks suggested

1. `adb logcat -s AfterAsh`: expect `World ready FBO 576x324 surface 576x324`,
   `avg frame` near 16.7 ms, and no `blit`/`step total` spam.
2. `adb shell setprop debug.afterash.profile 1` re-enables GPU-synced
   `step total` / `blit` diagnostics for A/B measurement.
3. `adb shell setprop debug.afterash.fbo_w 512` → surface and FBO both become
   512x288 within ~0.5 s (if reflection is permitted on device); otherwise
   FBO changes and blit bilinearly scales 512x288 into the 576x324 surface.
