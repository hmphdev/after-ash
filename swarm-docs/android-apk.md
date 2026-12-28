# After Ash — playable Android lookdev APK

Built by GitHub Actions (`.github/workflows/android.yml` on branch `w12-android`, merged to master) from the same C++ `native/src` World/Renderer as the desktop shot runner. GLSurfaceView provides the EGL GLES3 context; `HeadlessGL` reuses that context for the offscreen FBO and a tiny fullscreen blit shader presents the exact lookdev frame.

## Download / install

- Rolling release: <https://github.com/hmphdev/after-ash/releases/tag/ci-master>
- Direct APK: <https://github.com/hmphdev/after-ash/releases/download/ci-master/AfterAsh.apk>
- Local copy: `/sdcard/After-Ash/AfterAsh.apk` (also `/tmp/opencode/AfterAsh.apk`)
- APK sha256: `c112257061cd3daef05699865222b8ca2b706b26f1434104ac463e02e59c6901`
- Size: 1,763,515 bytes (~1.68 MiB)

On the phone: open the release link, download `AfterAsh.apk`, tap to install (allow browser installs). From a computer:

```sh
adb install -r /sdcard/After-Ash/AfterAsh.apk
```

Debug-signed with a CI-persisted `~/.android/debug.keystore`, so `-r` upgrades previous builds without uninstalling. Package `com.hmphdev.afterash` (does not clash with `com.ashfall.game`), minSdk 26, targetSdk 35, arm64-v8a, GLES3, landscape, immersive fullscreen. App label: **After Ash**.

## Controls

- **Left half drag** — touch joystick: drag up = walk forward (away from camera), left/right = strafe. Magnitude ≤ 1, camera-relative.
- **SCENE: COURTYARD / RIDGE** (top right) — switch between the courtyard lookdev and the ridge + headlamp scene.
- **LAMP: OFF / ON** (top right) — toggle the headlamp (useful in the ridge scene).
- **Top-left overlay** — current scene, lamp state, FPS.

## Notes

- Trigger a fresh build with `gh workflow run android.yml -R hmphdev/after-ash` or any push to `master`.
- Desktop native build verified unchanged: `make -j4` and `v25_court_t6.png` MD5 `5e5c5908732d1a0b66fbf777c925cf6a`; preprocessor output of `headless_gl.cpp` on desktop is byte-identical to master `fb0eaf4`, and `headless_gl.cpp` compile-checked to `/tmp/opencode/w26_android_headless.o`.
