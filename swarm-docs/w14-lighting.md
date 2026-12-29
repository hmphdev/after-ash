# w14-lighting — self-contained GLES 3.00 lighting / post-FX modules

Three new, dependency-free modules (all under `aa::`, only `<GLES3/gl3.h>` + `core/math.hpp`).
They do **not** include or modify `Renderer`; the coordinator wires them in with ~3 calls each.
All GL state touched by `init()` / `render()` is saved and restored.

| Module | Files | Cost at 576×324 (Adreno 610) |
|---|---|---|
| `aa::GtaoPass` | `native/src/render/gtao.{hpp,cpp}` | half-res 288×162, 8 taps/px, 1 draw |
| `aa::IblEnv` | `native/src/render/ibl.{hpp,cpp}` | startup only (6 sky faces + 5 atlas levels); 1–2 fetches/px in lit shader |
| `aa::PostFx` | `native/src/render/postfx.{hpp,cpp}` | 3 bloom draws (¼-res) + composite + FXAA = 5 fullscreen draws |

Build: add `src/render/gtao.cpp`, `src/render/ibl.cpp`, `src/render/postfx.cpp` to `native/Makefile` `SRCS`.
Merge `swarm-docs/NOTICES-LIGHTING.md` into `THIRD_PARTY_NOTICES.md`.

---

## 1. `aa::GtaoPass` — half-res horizon AO

```cpp
#include "render/gtao.hpp"
aa::GtaoPass gtao;
std::string err;
if (!gtao.init(&err)) { /* log err; keep AO disabled */ }

// After the scene colour+depth pass (depthTex bound as GL_DEPTH_ATTACHMENT):
unsigned aoTex = gtao.render(depthTex, invViewProj, camRight, camUp, sceneW, sceneH);
gtao.setRadius(1.2f); gtao.setStrength(0.85f); gtao.setFalloff(0.6f); // defaults

// In the lit shader: splice GtaoPass::glslChunk(), declare
//   uniform sampler2D uAo; uniform highp vec2 uAoInvSize;
// and wrap ONLY the hemispheric ambient term:
//   hemiAmb *= aaGtaoFactor(gl_FragCoord.xy, uCamPos, vWorldPos, uAoStrength);
// where uAoStrength = 0.85 (or 0 when AO is off).
```

* `aoTex` is `GL_R8`, `ceil(sceneW/2) × ceil(sceneH/2)`, `LINEAR`/`CLAMP_TO_EDGE`, cleared to 1.0 each call.
* `aoScaleX()` = `1/aoW`, `aoScaleY()` = `1/aoH`; `gl_FragCoord.xy * vec2(aoScaleX(), aoScaleY())` maps full-res fragment coords into the AO texture.
* `invVP` is clip → world (`Mat4`, column-major); `GtaoPass::render` inverts it back to world → clip for probe projection. `camRight`/`camUp` are the camera basis in world space.
* 8 taps (4 steps × 2 sides) along a **static per-texel hash** angle (no time term ⇒ no flicker); surface normal from 2 depth neighbours; `ao = clamp(1 - horizon/used * strength * 1.6, 0, 1)`.
* `glslChunk()` fades AO out from 45 m → 60 m where the 1.2 m probe radius is sub-pixel (matches After Ash `shaders.h:828-840`).
* If dynamic resolution renders into the bottom-left of a larger depth texture, set `uUvScale` in `kGtaoFS` to `(sceneW/depthW, sceneH/depthH)`; stock wiring uses full-size depth (`uUvScale = (1,1)`).

**Pass uniform contract** (set internally by `render()`): `uDepth` (unit 0), `uViewProj`, `uInvVP`, `uParams=(strength,radius,falloff,0)`, `uUvScale`, `uSceneSize`, `uCamRight`, `uCamUp`.

---

## 2. `aa::IblEnv` — procedural night-sky IBL

```cpp
#include "render/ibl.hpp"
aa::IblEnv ibl;
ibl.init(&err);              // builds 64² cubemap + 96×320 cubeUV atlas once
ibl.setMoonDir(lights.moonDir);
ibl.setFireDir(Vec3{0,0,-1}); // azimuth of the courtyard fire
ibl.bindUniforms(progSolid);  // after glUseProgram(progSolid)
// In kSolidFS / kSolidFSMobile: splice IblEnv::glslChunk() after precision lines.
//   vec3 irr = getIBLIrradiance(worldN);
//   vec3 pre = getIBLRadiance(worldV, worldN, roughness);
//   vec3 E   = getIBLSpecular(f0, NoV, roughness);   // split-sum DFG, no LUT
//   indirect = irr * diffuseColor * ao + pre * E * specAO;
```

* `envTexture()` is a **96×320 RGBA8** cubeUV/PMREM-style atlas (6 faces × 3, 5 roughness levels stacked vertically, gamma-2.0 encoded for dark-sky precision). No DFG texture, no cubemap retained after init.
* Prefilter: level 0 = direct sky; levels 1–3 = GGX importance sampling (`roughness = 0.25 / 0.5 / 0.75`, 64 samples desktop / 32 Android); level 4 = cosine-weighted diffuse irradiance (`getIBLIrradiance` multiplies by π).
* Sampling is 1 bilinear fetch at integer roughness, 2 at fractional roughness; `getIBLDfg()` returns analytic `vec2(dfgA, dfgB)` (Karis 2013 fit).
* Chunk uniforms (all set by `bindUniforms(prog)`): `uIblEnvMap` (sampler, unit `envUnit()`, default 0), `uIblIntensity` (default 1.0), `uIblYaw` (radians, default 0). If unit 0 is taken, call `ibl.setEnvUnit(n)` first.
* **Coordinate contract:** chunk expects **world-space** `normal` and `viewDir` (`normalize(camPos - worldPos)`).

---

## 3. `aa::PostFx` — bloom + ACES + FXAA

```cpp
#include "render/postfx.hpp"
aa::PostFx fx;
fx.init(&err);
// Splice PostFx::acesChunk() and PostFx::fogChunk() into kSolidFS / kSolidFSMobile.
// Per frame, after rendering the scene into sceneTex:
unsigned outTex = fx.render(sceneTex, vpW, vpH, exposure, 0.35f, 0.8f, time);
// outTex == fx.finalTexture(), fx.finalFbo() is ready for glBlitFramebuffer
// to the caller's bound default FBO (or draw as a fullscreen triangle).
```

* **Input contract:** by default `sceneTex` is **linear HDR** (RGBA8 or RGBA16F): bright-pass thresholds `sceneTex * exposure`, composite applies exposure + `aaAcesFitted` + sRGB, then FXAA runs on the resulting display-space LDR texture (FXAA 3.11 wants non-linear LDR input). Call `fx.setInputIsDisplay(true)` if `sceneTex` is already ACES+sRGB encoded (stock `kSolidFS`): bright-pass uses raw `0.9` threshold, bloom is added in display space, ACES/sRGB are skipped.
* **Bloom chain:** ARM Mali SDK quarter-res bright-pass (`MIN_LUMINANCE 0.9`) + separable 6-tap Gaussian (`0.2270270270, 0.3162162162, 0.0702702703` at ±1/±2/±3 texels) = **3 passes on Android**; desktop adds a second ⅛-res octave (2 extra passes). `bloomStrength <= 0` skips all bloom passes; `fxaaStrength <= 0` early-outs the FXAA shader.
* **HDR path:** `GL_RGBA16F` bloom targets when `GL_EXT_color_buffer_float` is present and `setHdrEnabled(true)` (default); automatic RGBA8 fallback on incomplete FBO or missing extension. No desktop-only extension required.
* `time` is used only for a ±0.5/255 debanding dither in the composite pass.

### `PostFx::acesChunk()` uniform contract
No uniforms. Provides `aaAcesFitted(vec3 color, float white)` (Godot 3.x fitted ACES), `aaAcesFast(vec3)` (Narkowicz), `aaLinearToSrgb(vec3)`, `aaScreenDither(vec2)`. All `aa*` prefixed, no `PI` redefinition.

### `PostFx::fogChunk()` uniform contract
Upload once per frame in `beginFrame()` (all `highp`):

| Uniform | Meaning / suggested After Ash value |
|---|---|
| `uFogColor` | base linear fog color, e.g. `lights.fogColor` `{0.010,0.019,0.034}` |
| `uFogCamPos` | camera world position |
| `uFogDensity` | extinction at `uFogHeight` (1/m), e.g. `lights.fogDensity` `0.042` |
| `uFogHeightFalloff` | height falloff (1/m), e.g. `0.18` |
| `uFogHeight` | reference world Y (m), e.g. `0.0` |
| `uFogStart` | fog start distance (m), e.g. `0.0` |
| `uFogMaxOpacity` | cap, e.g. `0.92` |
| `uFogStrength` | master multiplier (`0` = off, `1` = full) |
| `uFogMoonDir` | normalized, toward moon (`lights.moonDir`) |
| `uFogMoonColor` | cool blue inscatter, e.g. `lights.moonColor` |
| `uFogFirePos` | courtyard fire world position |
| `uFogFireColor` | warm fire in-scatter, e.g. `{0.55,0.22,0.07} * fireIntensity` |

`vec4 aaComputeFog(vec3 worldPos)` returns **premultiplied** linear fog radiance in `.rgb` and opacity in `.a`; apply as:
```glsl
vec4 f = aaComputeFog(vWorldPos);
color.rgb = color.rgb * (1.0 - f.a) + f.rgb;
```
Also provides `aaNightSkyGlow(dir, moonDir, moonColor)` for sky/void shading (zero loops, zero texture fetches).

---

## 4. Optional PCSS (not shipped as a module)

Strict allowed-files list excludes a `pcss.*` file. If desired later, the tuned 25-tap blocker search + 5-tap PCF + 5-tap moments blur is in `/root/ashfall-native/app/src/main/cpp/engine/shaders.h`:
- `kLitFSBody` `shadowAt()` lines 417–449 (25 half-res blocker taps on `RG16F` moments + 5 hardware compare taps),
- `kShadowMomentsFS` lines 1114–1127,
- `kBlurFS` lines 1139–1157 (weights `0.227027 / 0.3162162 / 0.0702703`, same Gaussian as the bloom chain).

---

## Verification

* `g++ -std=c++20 -fsyntax-only -DNDEBUG -I native/src` on all three `.cpp`: clean, `-Wall -Wextra` clean.
* Same with `-D__ANDROID__ -I /tmp/opencode/android_stubs`: clean.
* Headless Mesa GLES 3.2 (`HeadlessGL` EGL context, 576×324): `GtaoPass::init/render`, `IblEnv::init`, `PostFx::init/render` (both linear-HDR and display-input modes) all succeed with zero `glGetError()`; GTAO step-edge darkens AO to ~0.80; IBL atlas roughness levels show decreasing peak radiance; spliced chunks compile with both `highp` and `mediump` default float precision.
