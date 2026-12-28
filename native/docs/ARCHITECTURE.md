# Architecture (stable contracts only)

This doc records *interfaces and decision rationale* — things that won't
change when tuning values. Look values themselves live in code
(`src/game/world.cpp`, `src/render/renderer.hpp` Lights), in `docs/LOOKDEV.md`
as ranges tied to screenshots, and frozen per-version in `docs/LOOKDEV-v11.md`,
so they can move.

## Modules (dependencies point down)

```
core/      math.hpp · rng.hpp · image.hpp        (no deps)
platform/  headless_gl.hpp/.cpp                  (EGL surfaceless, GLES3)
assets/    procedural_textures.hpp/.cpp          (core only)
render/    geometry.hpp/.cpp · renderer.hpp/.cpp (core, assets for upload)
scene/     environment.hpp/.cpp · figure.hpp/.cpp · ridge.hpp/.cpp ·
           footprints.hpp/.cpp · snowmask.hpp/.cpp  (core, render/geometry)
game/      world.hpp/.cpp                        (everything below)
main.cpp   shot runner + stdin script interpreter
```

Rules:

- Lower layers never include higher ones. `scene/` knows nothing about
  the window, input, or script. `render/` knows nothing about the scene.
- `game/world` is the only owner of GL object lifetimes. Textures are
  uploaded once in `World::init`; materials hold raw GL ids after that.
- All randomness flows through `aa::Rng` seeded explicitly. No `std::rand`,
  no time seeds — shots must be reproducible.
- Headless first: the renderer draws to an FBO and reads back PNG.
  A windowed front-end, when it comes, presents the same FBO.
- Scene builders share one contract: `buildEnvironment` (courtyard) and
  `buildRidge` (Deathzone ridge) both return an `Environment` —
  draw items keyed by World-owned material ids, colliders, fire
  position, banners — so `World` switches scenes without a second
  scene type. `World::init`'s optional ridge flag selects the builder;
  the `AA_SCENE=ridge` environment variable sets it for shot/script
  runs (courtyard is the default; see `docs/SCRIPT.md`).
- Terrain-height queries stay outside the builders:
  `ridgeSurfaceHeightAt(x, z)` in `scene/ridge.hpp` is the analytic
  surface-height query `World` uses in ridge mode to place figures,
  the lamp anchor, and footprint heights.
- `FootprintTrail` (`scene/footprints.hpp`) is geometry-only: it
  generates its texture and world-space quad mesh CPU-side with no GL
  calls, and `World` owns uploading the texture once and re-uploading
  the mesh whenever the trail dirties (the decal mesh is kept but not
  drawn in v11 — prints shade through `SnowMask`); `SnowMask`
  (`scene/snowmask.hpp`) is likewise CPU-only, with `World` publishing
  its RGBA8 density grid to the renderer's snow-mask unit 4.

## Why surfaceless EGL

No display server exists on the build box, and driving a browser for
screenshots OOMs it. `EGL_PLATFORM_SURFACELESS_MESA` gives a real GLES3
context with zero window system; Adreno on-device uses the same path.

## Why procedural textures in C++

The look is locked by generators, not files: stone/ground/rock ship as
matched albedo+normal+roughness sets derived from one height field
(Sobel → normal). Exporting PNGs from the web prototype would couple
the engine to throwaway artifacts; generated sets are deterministic
and portable to the real engine as-is.

## Coordinate / facing conventions (do not change casually)

- World: Y-up, meters. Figure front = −Z at yaw 0 (backpack +Z);
  front = `(−sin yaw, −cos yaw)` and right = `(cos yaw, −sin yaw)`.
  Yaw 0 faces −Z; movement facing uses `atan2(−dx, −dz)` (matches
  `figure.cpp`/`footprints.hpp`, not the old Three.js `atan2(dx, dz)`).
  Positive X joint rotation swings limbs forward (−Z) and knee flexion
  is negative. These were symptoms of shot-by-shot fixes in the web
  prototype; flipping them re-creates backwards-walk/headlamp bugs.
- Camera rig: azimuth from +Z (south), elevation, distance, FOV in
  `CameraRig` — these numbers *are* the "IG camera" and are treated
  as lookdev values, not architecture.
