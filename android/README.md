# After Ash — Android lookdev APK

Touch-first landscape viewer for the `native/` After Ash lookdev build (same World/Renderer C++ code as the desktop shot runner, rendered into an offscreen GLES3 FBO and blitted to the screen).

## Install

- **From the phone:** open the rolling release <https://github.com/hmphdev/after-ash/releases/tag/ci-master> and download `AfterAsh.apk`, then tap it to install (allow installs from your browser).
- **From a computer with `adb`:**
  ```sh
  adb install -r AfterAsh.apk
  ```
  The APK is debug-signed with a persistent CI key, so `-r` upgrades previous builds without uninstalling.

`com.hmphdev.afterash`, minSdk 26, arm64-v8a, GLES3, landscape, immersive fullscreen.

## Controls

- **Left half drag:** touch joystick to walk (drag up = forward / away from camera, left/right = strafe).
- **SCENE: COURTYARD / RIDGE** (top right): switch between the courtyard and the headlamp ridge scene.
- **LAMP: OFF / ON** (top right): toggle the headlamp in the ridge scene.
- Top-left overlay shows the current scene, lamp state, and FPS.

The build is produced by `.github/workflows/android.yml` (manual `workflow_dispatch` or push to `master`).
