# w16-render — Soft ground snow-patch material path

Branch `w12-render`, merged `master` @ `adf512a` first. Owned files:
`native/src/render/renderer.cpp`, `native/src/render/renderer.hpp`.
No other files were touched; all existing material defaults are unchanged,
so ridge snow slope (`mat 4`) and snow-tree loads (`mat 4`) are untouched.

## 1. Problem

Courtyard snow drifts / rock-base snow caps are `kMatSnow=4` faceted
`makeRock` patches shaded with full snow PBR: linear albedo
~(0.65,0.72,0.83) * tint, `snowSparkle=1`, blue hemi, half-Lambert wrap,
subsurface rim. In `v16_court.jpg` they read as bright white, hard-edged
blobs tucked against the rock bases.

## 2. Opt-in material contract for `world.cpp` (`mat24`)

`aa::Material` (in `native/src/render/renderer.hpp`) gains four fields with
defaults that leave every existing draw bit-identical:

```cpp
bool  softEdge     = false;  // master gate (uSoftEdge 0/1)
float coldMix      = 0.f;    // 0..1 cold ambient tint strength
float softFeather  = 0.30f;  // feather width, fraction of patch radius
bool  softPlanar   = false;  // false = makeRock spherical UVs; true = planar 0..1 UVs
```

Recommended `materials[24]` setup (clone mat 4, then override):

```cpp
materials[24] = materials[4];        // snowMap/snowN/snowR + snowSparkle=1 + useSnowMask
materials[24].albedoTint = {0.72f, 0.78f, 0.90f}; // optional slight pre-dim
materials[24].softEdge   = true;
materials[24].coldMix    = 0.75f;    // recommended 0.70..0.85
materials[24].softFeather= 0.30f;    // recommended 0.25..0.35
materials[24].softPlanar = false;    // makeRock UVs (see UV requirements below)
// opacity stays 1.f, additive stays false, hasHeight/parallaxScale stay 0
```

Then bind `kMatSnowSoft = 24` on the courtyard **snow drifts** (the 8-item
loop in `environment.cpp` around line 344) and the **rock-base snow caps**
(around line 311) only. Leave ridge slope item 0 and snow-tree snow loads on
`kMatSnow=4`.

### New uniforms (kSolidFS only, uploaded per draw)

| Uniform | Source | Note |
|---|---|---|
| `uSoftEdge` | `mat.softEdge` | 0 or 1 per draw; gates all v16 branches |
| `uColdMix` | `mat.coldMix` | clamped 0..1 in shader |
| `uSoftFeather` | `mat.softFeather` | clamped 0.10..0.60 in shader |
| `uSoftPlanar` | `mat.softPlanar` | UV mode |
| `uTime` | `Renderer::solidTime` | frame uniform, `fmod(+1/24 s, 64)` — dither phase |

`uSoftEdge/ColdMix/Feather/Planar` are uploaded only in `drawSolid()`;
`uTime` is uploaded in `beginFrame()`. `SolidLocs` caches all five.

## 3. Cold ambient grounding

`coldAmbientTint()` derives the tint from the live hemisphere rig rather than
a fixed literal:

```glsl
vec3 amb = uSkyAmbient + uGroundAmbient + vec3(0.008, 0.012, 0.022);
return amb * (0.86 / max(amb.b, 1e-4));
```

At lookdev ambients (`sky=(0.050,0.075,0.115)`,
`ground=(0.010,0.012,0.018)`), `amb=(0.068,0.099,0.155)` →
`cold=(0.377,0.549,0.860)` (close to the tuned `(0.52,0.64,0.86)` target
after mixing). With `coldMix=0.75`, the albedo multiplier is
`(0.533,0.662,0.895)`; for snow albedo `(0.65,0.72,0.83)` and tint
`(0.85,0.90,1.0)` this turns `(0.552,0.648,0.830)` →
`(0.294,0.429,0.743)` linear — moonlit blue-grey, no white glow.

Applied to `albedo` after snow-mask compositing / FBM / micro-relief /
crevice AO and before `F0`, so hemisphere, moon diffuse, wrapped snow
scatter and fire/spot diffuse all inherit it coherently. The albedo-
independent `rim` in `directLight()` also receives the tint, and moon/fire
`snowSparkle` glints get a soft cool/dim multiplier
`mix(1, (0.55,0.70,0.95), coldMix)` so no bright white pinpoints survive.

## 4. Soft feathered alpha edges (dither cutout, depth-write ON)

In `kSolidFS::main()` before any texture taps, when `uSoftEdge > 0.5`:

```glsl
float edgeAlpha = softPatchAlpha();
if(edgeAlpha < hash12(vec3(gl_FragCoord.xy, mod(uTime, 64.0)))) discard;
```

`hash12(vec3)` is a sin-free Dave Hoskins hash (stable on Mesa / mobile,
no `sin()` precision drift on large `gl_FragCoord`). Screen-space blue-noise-
like stipple gives alpha-to-coverage without MSAA or sorting; `glDepthMask`
stays `GL_TRUE` and blending stays disabled (the existing `drawSolid` state
path is untouched), so no transparency sorting issues.

`softPatchAlpha()` is scale-invariant and needs no per-patch radius uniform:

- **Spherical UV mode** (`softPlanar=false`, for `makeRock`): `makeRock`
  encodes `v = (0.5 + asin(dir.y)/PI)*2`, so `v=1` is the equator/perimeter
  and `v=2` the pole. Inverting gives horizontal radius
  `cos((v-1)*PI/2)`; `core = 1 - radius` is distance inward in radius units.
  With `softFeather=0.30`, the outer ~30% of the patch feathers and the
  central dusted core stays opaque.
- **Planar UV mode** (`softPlanar=true`, for 0..1 planar UVs):
  `core = 1 - clamp(length((vUv-0.5)*2), 0, 1)`.
- Both modes multiply by `mix(0.70, 1.0, smoothstep(-0.015, 0.085, vLocalPos.y))`
  so the low skirt fades before the crest, then `smoothstep(0, feather, core)`.

`kSolidVS` now passes `out vec3 vLocalPos = aPos;` for the height factor.

For `makeRock`-based drifts/caps the radial profile at `softFeather=0.30`
evaluates to:

| normalized radius | 1.00 (rim) | 0.95 | 0.87 | 0.71 | 0.60 | 0.44 (core) |
|---|---|---|---|---|---|---|
| `edgeAlpha` | 0.00 | 0.06 | 0.42 | 0.99 | 1.00 | 1.00 |

The stipple follows the illustrated grain look and lets floor/rock show
through the perimeter.

## 5. Preserved v15 features

Fire shadow map (`uFireShadowMap` / 3x3 tent PCF), 5x5 moon PCF, height
parallax + crevice AO, snow FBM detail, micro-relief / wrap scatter /
sparkle, `iceSheen`, world snow mask, ACES + sRGB tonemap, fog,
`drawPost` defaults (`vignette=0.30f, grain=0.045f, bloom=0.30f,
stipple=0.020f`), and all other `Material` defaults are unchanged. The v16
branches are gated on `uSoftEdge > 0.5`, which is a uniform per draw, so
existing materials take the identical code path as v15.

## 6. Verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c
  native/src/render/renderer.cpp -o /tmp/opencode/w16_render.o` → **exit 0**,
  91888 bytes; only 2 pre-existing `-Wmisleading-indentation` warnings in
  `native/src/core/image.hpp`.
- GLSL compile/link on Mesa OpenGL ES 3.2 surfaceless EGL
  (`/tmp/opencode/w15_glsl_check.py`): all 5 programs (`progSolid`,
  `progFlat`, `progSprite`, `progDepth`, `progPost`) compiled and linked OK.
  `uSoftEdge`, `uColdMix`, `uSoftFeather`, `uSoftPlanar`, `uTime` confirmed
  live uniform locations in linked `progSolid`.
- Render probe (`/tmp/opencode/w16_patch_probe.cpp`, top-down orthographic-
  equivalent look at a squashed `makeRock` patch, 256x256 RGBA8 offscreen
  FBO): baseline vs `softEdge` on the same mesh/light rig —
  - core RGB `(0.082,0.184,0.424)` → `(0.043,0.137,0.400)` (cooler, dimmer);
  - mean lit RGB `(0.121,0.230,0.464)` → `(0.050,0.145,0.413)`;
  - radial patch coverage `0..0.15`: `1.000 → 1.000` (opaque core),
    `0.15..0.30`: `1.000 → 0.922`, `0.30..0.45`: `0.586 → 0.209`,
    `0.45..0.60`: `0.029 → 0.000` (feathered dither skirt).
- Note for coordinator: for `makeRock`-shaped patches `softPlanar=false`
  is the correct mode; set `softPlanar=true` only if a mesh with planar
  0..1 UVs is bound to mat24.
