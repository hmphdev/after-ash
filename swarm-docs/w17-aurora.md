# w17-aurora — Procedural aurora borealis in the post/sky stage

Branch `w12-render` @ `/tmp/opencode/wt/w12-render` (already contains w16
`softEdge`/`coldMix`; `master adf512a` is an ancestor). Owned/changed files:
`native/src/render/renderer.cpp` and `native/src/render/renderer.hpp` only.
No new geometry, no new textures, no other scenes altered.

## 1. Problem

The night scenes have no sky dome or sky shader: `World` calls
`renderer.clear({fogColor}, exposure)` to fill the main FBO with the tonemapped
fog colour, draws solid geometry and sprites, then `drawPost()` runs
bloom + split-tone grade + vignette + stipple + grain. Feature asks for an
opt-in, subtle, drifting aurora borealis in the upper night sky without
touching the geometry or washing out bright snow, fire or hero.

## 2. Renderer API contract (for coordinator / `world.cpp`)

In `aa::Renderer` (`renderer.hpp`):

```cpp
float auroraStrength = 0.f;        // default 0 => v16 bit-identical
void  setAurora(float strength);   // no GL calls; clamps negatives to 0
```

Recommended usage before `renderer.drawPost(...)` in night scenes:

```cpp
renderer.setAurora(0.5f);   // courtyard (subtle) ... 1.0f (full, still atmospheric)
```

`setAurora()` only stores `strength > 0.f ? strength : 0.f`. `drawPost()`
uploads it once per post pass.

### Exact uniform

| Uniform | Program | Cached location | Upload site | Value |
|---|---|---|---|---|
| `uAurora` | `kPostFS` (`progPost`) | `PostLocs::aurora` (init) | `drawPost()` via `glUniform1f(P.aurora, auroraStrength)` | `auroraStrength` (= `setAurora()`), clamped `0..1.25` in shader; `<= 0.001` skips the entire aurora branch |

No other new uniforms. `uTime` (already passed as `simTime` to `drawPost()`)
drives the 24 fps stepped drift; `uRes` is unchanged. All v16 solid-pass
uniforms (`uSoftEdge`, `uColdMix`, `uSoftFeather`, `uSoftPlanar`, `uTime`)
are untouched.

## 3. Shader implementation (`kPostFS`)

Injected immediately after `vec3 col = c.rgb;` — i.e. **before** bloom, grade,
vignette, stipple and grain, so the aurora is graded/grained/stippled/vignetted
by exactly the same pipeline as the cleared fog-colour sky:

```glsl
if(uAurora > 0.001){
  float skyLum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float skyGate = 1.0 - smoothstep(0.135, 0.18, skyLum);
  float aurTime = floor(uTime*24.0)/24.0;
  col += auroraCurtain(vUv, aurTime) * (clamp(uAurora, 0.0, 1.25) * skyGate);
}
```

`skyGate == 0` for any pixel with display luminance `>= 0.18`, so bright snow,
fire/embers, headlamp beam and lit hero get **zero** aurora (taper begins at
0.135 so cleared sky at lum ≈ 0.115 gets full strength). `aurTime` is quantised
to 24 fps to match the existing `frame = floor(uTime*24.0)` stipple/grain
cadence.

`auroraCurtain(vec2 uv, float t)` is purely analytic (zero textures, zero
geometry):

- **Curtain folds**: 3 layered sines in `uv.x` with slow opposite drifts
  `sin(x*7.3 + t*0.15)*0.050 + sin(x*14.7 - t*0.10 + 1.9)*0.022
  + sin(x*26.1 + t*0.06 + 0.7)*0.009` → ribbon centre `uv.y = 0.805 + fold`
  (±0.081, so ~`0.72..0.89`).
- **Ribbon envelope**: `1.0 - smoothstep(0.015, 0.215, abs(d))` where
  `d = uv.y - (0.805 + fold)` (`d > 0` is the upper edge), times
  `band = smoothstep(0.56, 0.74, uv.y) * (1.0 - smoothstep(0.93, 1.00, uv.y))`.
  Output is exactly 0 for `uv.y <= 0.56` and `uv.y >= 1.00`.
- **Tapered wispy vertical striations**: two phase-modulated sine ray fields
  `rayA = 0.55+0.45*sin(x*39.0 + sway + t*0.18)`,
  `rayB = 0.62+0.38*sin(x*83.0 - 0.7*sway - t*0.14 + 2.3)`,
  `sway = sin(x*9.0 + t*0.12)*1.6`; `stria = mix(0.28, 1.0, rayA*rayB)`.
- **Colour** (additive, display space, low intensity):
  `vec3(0.08, 0.55, 0.42) * (0.235 * mask)` (green/teal/cyan curtain) plus
  a faint violet upper fringe
  `vec3(0.18, 0.12, 0.45) * (0.070 * fringe)` where
  `fringe = smoothstep(0.01,0.10,d) * (1-smoothstep(0.10,0.27,d))
           * band * (0.45+0.55*rayA)`.

Analytic peak before grade (at `uAurora=1`, `uv=(0.37,0.80)`):
`(0.0189, 0.1290, 0.0989)` display-space. Row profile confirms the violet
fringe: mean `G/B` is `(0.0638, 0.0557)` at `y=0.85` and flips to
`(0.0247, 0.0304)` at `y=0.95`. Mean per-channel change for one 24 fps step
is `2.4e-5` — slow, restrained drift (~0.02 UV/s horizontal phase).

## 4. Simulated aurora contribution (measured on surfaceless EGL)

`/tmp/opencode/w17_aurora_probe.py` extracts the live `kPostVS`/`kPostFS` from
`renderer.cpp`, renders a 768×432 `GL_RGBA8` scene texture on Mesa GLES 3.2
surfaceless EGL with the exact `world.cpp` post settings
(`time=6.0`, `vignette=0.34`, `grain=0.050`, `bloom=0.30`, `stipple=0.020`),
and reads back `uAurora=0` vs `uAurora=0.5 / 1.0`. Scene texture is the exact
`clear()` sky from `fogColor {0.010,0.019,0.034}` × exposure 1.25 → sRGB8
`(16,31,52)` (display float `(0.0628,0.1215,0.2037)`, lum `0.115`), plus two
bright swatches: snow `(210,222,235)` and fire `(245,150,75)`.

| `uAurora` | peak ΔRGB (sRGB, 0..1) | peak ΔRGB (8-bit) | peak ΔLum (sRGB) | mean ΔLum upper 45% | frame affected (`>0.001`) |
|---|---|---|---|---|---|
| `0.50` | `(0.0039, 0.0549, 0.0667)` | `(+1, +14, +17)` | `0.0438` (~11/255) | `0.00876` | `31.54%` |
| `1.00` | `(0.0196, 0.1176, 0.1216)` | `(+5, +30, +31)` | `0.0946` (~24/255) | `0.01871` | `33.49%` |

Peak channel delta at `uAurora=1.0` is **0.1216 sRGB** (within the requested
`0.10..0.18` sRGB ceiling), moody night sky rather than neon.

Guards / metric preservation (measured on the same 768×432 frame):

- Bright snow swatch ΔLum = `0.00000`, fire swatch ΔLum = `0.00000`.
- `cold%` (`B>R*1.15 && B>40`) unchanged `100.00% -> 100.00%` on uniform sky;
  `>250` crossings = `0`; `<12` crossings = `73` (`0.022%`) at 0.5 and `84`
  (`0.025%`) at 1.0 (tiny stipple-gate interaction on dark sky, far below the
  `2..6%` `%<12` courtyard budget).
- `uAurora=0` base frame FNV1a hash `e49ef324` is **bit-identical** to the
  pre-w17 baseline `kPostFS` (`HEAD` shader) rendered through the same probe.

## 5. Preserved features

`src/render/renderer.cpp` changes are additive and gated on `uAurora > 0.001`
(a uniform constant per `drawPost` call), so with `auroraStrength = 0` the
shader executes the identical v16 path. Bloom (17-tap bright-pass), split-tone
grade, warm highlight boost, shadow-floor toe, vignette, 24 fps stipple, grain,
fire shadow map, moon 5×5 PCF, height parallax + crevice AO, `softEdge` /
`coldMix` snow patches, `iceSheen`, snow mask, snow sparkle, snow FBM and ACES
+ sRGB tonemapping are all unchanged.

## 6. Verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c
  native/src/render/renderer.cpp -o /tmp/opencode/w17_aurora.o` → **exit 0**,
  94128 bytes; only the 2 pre-existing `-Wmisleading-indentation` warnings in
  `native/src/core/image.hpp`.
- `/tmp/opencode/w15_glsl_check.py` (Mesa OpenGL ES 3.2 surfaceless EGL):
  all 5 programs (`progSolid`, `progFlat`, `progSprite`, `progDepth`,
  `progPost`) compiled and linked **OK**; `uAurora` confirmed live in linked
  `progPost` (location 7 in the probe).
- EGL post-pass probe (`/tmp/opencode/w17_aurora_probe.py`) as reported above:
  bit-identity at `uAurora=0`, quantified peak sRGB delta and bright-pixel
  gate at 0.5 / 1.0.
