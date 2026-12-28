# w18-world — Wire cheap half-res God rays in World

Branch `w12-world` @ `/tmp/opencode/wt/w12-world` (merged `master d445a85`
fast-forward, no conflicts). Owned/changed files: **only**
`native/src/game/world.cpp` (+44 / -0). `native/src/game/world.hpp` unchanged
(no new members needed — all ray state lives in `aa::Renderer`).

## 1. What changed (exact line ranges in `native/src/game/world.cpp`)

| Lines | Edit |
|---|---|
| `10–21` | New file-local `static bool projectGodRayUv(const Mat4& vp, const Vec3& p, float& u, float& v)` helper. |
| `49–51` | `World::init`: `renderer.setGodRayTint({1.f, 0.62f, 0.30f})` right after `renderer.setAurora(0.75f)` — warm courtyard fire default; strength stays `0.f` until `stepAndDraw` projects a source. |
| `983–1009` | `World::stepAndDraw`: per-frame god-ray state directly after `Mat4 vp = proj * view;` (line `982`) and before `renderer.beginFrame` / `renderer.drawPost` (line `1041`). |

The helper mirrors the exact API contract in `w18-render.md`:

```cpp
static bool projectGodRayUv(const Mat4& vp, const Vec3& p, float& u, float& v){
  float clipW = vp.m[3]*p.x + vp.m[7]*p.y + vp.m[11]*p.z + vp.m[15];
  if(clipW <= 0.01f) return false;
  Vec3 ndc = vp.transformPoint(p);   /* core/math.hpp:96 divides by clip.w */
  u = ndc.x*0.5f + 0.5f;             /* GL UV, (0,0) = bottom-left */
  v = ndc.y*0.5f + 0.5f;
  return u >= -0.2f && u <= 1.2f && v >= -0.2f && v <= 1.2f;
}
```

`core/math.hpp:96` `Mat4::transformPoint` returns `w==0 ? {x,y,z} : {x/w,y/w,z/w}`,
so the explicit `clipW <= 0.01f` guard is required before calling it. UV bounds
`[-0.2, 1.2]` reject off-screen sources; any rejection sets `setGodRays(0.f)`.

Per-frame source selection (lines `986–1009`):

- **Courtyard (`!ridgeMode`)**: `src = lights.points[0].pos + Vec3{0, 0.10f, 0}`
  (light slot 0 sits at ~y `.75` with deterministic `flick` jitter; `+.10`
  places the radial shaft origin on the visible flame's upper core at ~y `.85`),
  `setGodRays(0.80f)`, tint `{1.f, 0.62f, 0.30f}`.
- **Ridge (`ridgeMode`)**: tint `{1.f, 0.82f, 0.55f}` always; if `lampOn`,
  `src = heroPos + Vec3{-sin(heroYaw),0,-cos(heroYaw)}*0.18f + Vec3{0, 1.58f, 0}`
  (exact `lights.spots[0].pos` math from line `857`), `setGodRays(0.45f)`;
  if `!lampOn`, `setGodRays(0.f)`.

All setters are pure CPU state (no GL calls), placed after `CameraRig::place` so
the projection uses the exact breathe-modulated `view`/`proj` for this frame, and
consumed by `renderer.drawPost(simTime, .34f, .050f)` at line `1041`. Everything
is derived from deterministic `simTime`, `gust`, `flick`, `heroPos`, `heroYaw`
— no new RNG or time source, so shots stay bit-reproducible.

## 2. Compile / link / runtime verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -I/tmp/opencode/w18_inc -Inative/src -c native/src/game/world.cpp -o /tmp/opencode/w18_world_rays.o`
  → exit 0, `67656` bytes; only the 2 pre-existing `-Wmisleading-indentation`
  warnings in `native/src/core/image.hpp`. `/tmp/opencode/w18_inc/render/renderer.hpp`
  is a copy of `w12-render`'s w18 `renderer.hpp` overlaid on the worktree's own
  headers (only `renderer.hpp` differs from `d445a85`).
- Full local link smoke test (temp objects in `/tmp`, no worktree files touched)
  with `w12-render`'s `renderer.cpp` → `LINK_OK`.
- Runtime probe (temporary instrumented copy of `world.cpp` in `/tmp`, not in
  the worktree):
  - Courtyard `t=6`, `768×432`: `strength=0.800 uv=(0.465,0.350) tint=(1.00,0.62,0.30)`.
  - Ridge `lamp on`: `strength=0.450 uv=(0.478,0.588) tint=(1.00,0.82,0.55)`.
  - Ridge `lamp off`: `strength=0.000`.
  - Two consecutive courtyard shots at `t=6` are byte-identical.
- Note: current `w12-render` `renderer.cpp:2095` gates `drawGodRays()` on
  `godRaysReady`, which is only set *inside* `drawGodRays()` (`renderer.cpp:2023`),
  so on the first `drawPost` (and thus all single-frame `afterash shot` runs)
  `godOn` is false and shafts are not composited yet. That is a renderer-side
  initialization-order bug outside this agent's owned files; the world-side
  API calls are correct and verified above. With that guard fixed, the projected
  UV/strength/tint above drive the shafts directly.

## 3. Preserved v17 world work

No v17 behavior was removed or retuned: locked `CameraRig` constants
(`az=-0.18`, `el=-0.14`, `dist=3.6`, `fovY=46°`; ridge `az=.48`, `el=.50`,
`dist=9.4`), `renderer.setAurora(0.75f)`, mat24 / height bindings
(`stoneHeightTex`, `groundHeightTex`, `woodHeightTex`, bark normal/roughness,
`setHeightMap`), eye materials, fire point-shadow pass (`beginFireShadowPass`,
158° / near .06 / far 9), moon PCF shadow pass, snow-mask recenter/upload,
companion/rope hide (`!ridgeMode`), streak `camRight`/`camUp` extraction,
`drawFlames`/`drawParticles`/`drawLampCones`, `drawPost(simTime, .34f, .050f)`,
and fixed-substep deterministic simulation are all untouched.
