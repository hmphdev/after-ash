# w15-world-wire — height parallax + fire 2D shadow pass in `world.cpp`

Worktree `/tmp/opencode/wt/w12-world`, branch `w12-world`.
Owned files only: `native/src/game/world.cpp`, `native/src/game/world.hpp`.
Preserves all uncommitted r14 world edits (warm headlamp, cone tints, 420 streak cap,
wind roll -45.3deg, fire range 5.2/2.8). No camera constants touched
(`CameraRig` in `world.hpp:16-22`, `tgt` target-bias in `world.cpp:893-901`).
No RNG draws added; `drawPost` call unchanged (`world.cpp:966`, stipple default 0.020f
from `renderer.hpp`).

## Contracts wired

- `w15-render.md` §4 + §6.2: `Material::{hasHeight,height,parallaxScale}`,
  `Renderer::setHeightMap(unsigned)` (unit 5 shared default, per-material `height` overrides).
- `w15-render.md` §1 + §6.1, fire VP long-fan variant (`158deg`, `near=0.06`, `far=9`):
  `Renderer::beginFireShadowPass(fireVP)` / `endFireShadowPass()` / `drawDepth`.
- `w15-assets.md` binding contract: `stoneHeight`, `groundHeight`, `woodHeight`
  uploaded linear (`srgb=false`).

## Exact line ranges (post-commit `world.cpp` / `world.hpp`)

| File | Lines | Change |
|---|---|---|
| `native/src/game/world.hpp` | 91–93 | New `World` members `stoneHeightTex`, `groundHeightTex`, `woodHeightTex` |
| `native/src/game/world.cpp` | 55–60 | `World::init`: linear height-map uploads (`srgb=false`) + `renderer.setHeightMap(stoneHeightTex)` default |
| `native/src/game/world.cpp` | 66–87 | Per-material height bindings and `parallaxScale` (see table below) |
| `native/src/game/world.cpp` | 318–323 | `World::shutdown`: `releaseTexture` on all 3 height ids + `renderer.setHeightMap(0)` before `renderer.shutdown()` |
| `native/src/game/world.cpp` | 832–857 | Fire 2D perspective shadow pass (courtyard-only, before moon pass and `beginFrame`/`clear`) |
| `native/src/game/world.cpp` | 859–885 | Moon directional shadow pass — **unchanged** |
| `native/src/game/world.cpp` | 966 | `renderer.drawPost(simTime, .34f, .050f);` — **unchanged** |

## Height-map binding table

| mat id | surface | `hasHeight` | `height` texture | `parallaxScale` |
|---:|---|---|---|---:|
| 0 | ground (cracked flagstones) | `true` | `groundHeightTex` | `0.012f` |
| 1 | stone (arch ashlar / voussoirs) | `true` | `stoneHeightTex` | `0.028f` |
| 2 | stoneDark (piers / shadow stone) | `true` | `stoneHeightTex` | `0.028f` |
| 3 | rock (rubble / boulders) | `true` | `groundHeightTex` | `0.018f` |
| 4 | snow | `false` (default) | — (default `stoneHeightTex` unused) | `0.f` |
| 5 | wood | `false` (default) | — | `0.f` |
| 6 | woodDark | `false` (default) | — | `0.f` |
| 7 | iron | `false` (default) | — | `0.f` |
| 8 | banner | `false` (default) | — | `0.f` |
| 9–22 | figure parts | `false` (default) | — | `0.f` |

Default on unit 5: `renderer.setHeightMap(stoneHeightTex)` (`world.cpp:60`); cleared to `0`
at shutdown (`world.cpp:323`). `woodHeightTex` is uploaded and released as required by the
assets contract, but left unbound since wood parallax is intentionally `0.f`. Rock uses
`groundHeightTex` (irregular seams/pebbles) rather than `stoneHeightTex`'s rectangular
ashlar courses. `drawSolid` forces `uParallaxScale=0` when scale is 0, so the shader's
uniform branch skips both extra height taps on all zero-scale materials.

## Fire shadow pass (`world.cpp:832–857`)

```cpp
if(!ridgeMode && lights.pointCount > 0 && lights.points[0].intensity > 0.f){
  Vec3 eye = lights.points[0].pos;
  Vec3 target{env.firePos.x, 0.f, env.firePos.z};
  Mat4 fireVP = Mat4::perspective(158.f*3.14159265f/180.f, 1.f, 0.06f, 9.f)
              * Mat4::lookAt(eye, target, Vec3{0,0,1});
  if(renderer.beginFireShadowPass(fireVP)){
    /* env castShadow items + all hero/companion figure parts (identical
       caster loop to the moon pass) */
    renderer.endFireShadowPass();
  }
}
```

- `lights.points[0].pos` is flickered in `stepAndDraw` around `(env.firePos.x, .75f, env.firePos.z)`,
  so the fire depth map tracks the actual light position each frame.
- `beginFireShadowPass` is non-fatal (`false` if `progDepth` or the 1024/512 fire FBO is
  unavailable); `endFireShadowPass` is called only on success.
- Moon pass isolation verified in `w12-render/native/src/render/renderer.cpp:1617–1683`:
  separate `fireShadowFBO`, `fireShadowVP`, `fireShadowActive`, `fireSavedViewport[4]`,
  `fireSavedFramebuffer`; `setupDepthTarget`/`restoreDepthTarget` suspend and restore the
  caller's viewport/FBO, so the sequential moon pass below is undisturbed. `drawDepth`
  dispatches to whichever pass is active.

## Verification

Compile-check (with the v15 `renderer.hpp` and `procedural_textures.hpp` headers overlaid
via `-I/tmp/opencode/w15_overlay`, since `w12-world` owns only `world.cpp` + `world.hpp`):

```
g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter \
  -I/tmp/opencode/w15_overlay -I/tmp/opencode/wt/w12-world/native/src \
  -c /tmp/opencode/wt/w12-world/native/src/game/world.cpp \
  -o /tmp/opencode/w15_world_wire.o
```

**Exit 0**, `/tmp/opencode/w15_world_wire.o`. Warnings: only the 2 pre-existing
`-Wmisleading-indentation` warnings in untouched `native/src/core/image.hpp:23,26`.
No `make`, no game run, no image reads.
