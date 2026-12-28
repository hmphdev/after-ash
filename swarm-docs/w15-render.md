# w15-render — real fire shadows, softer moon PCF, height parallax, snow feel, stipple

Worktree `/tmp/opencode/wt/w12-render`, branch `w12-render`, base `e4e910b`
(v14 grade). Owned files only: `native/src/render/renderer.cpp`,
`native/src/render/renderer.hpp`. Compile-check `/tmp/opencode/w15_render.o`
(**exit 0**, 87328 bytes; only 2 pre-existing `-Wmisleading-indentation`
warnings in `native/src/core/image.hpp`). No `make`, no game run.

## 0. Diagnosis verified in code (v14 baseline)

- Real moon directional shadow map existed: `beginShadowPass`, ortho ±17 m,
  2048/1024 `GL_DEPTH_COMPONENT24`, 3×3 PCF in `shadowVisibility`
  (`renderer.cpp:208-232` in v14), fake AO at `:286`.
- **Fire point 0 and both headlamp spots were unshadowed** (`renderer.cpp:320-324`
  v14 comment). That is exactly why Ref1's signature long sharp radial shadow
  fan from the crossed timber pile + brazier ribs across the ground was missing.
- v15 adds a second depth target for fire point 0 only (single 2D wide-angle
  perspective map, no cube faces), widens moon PCF to a distance-scaled 5×5
  tent, adds optional 2-step height parallax + crevice AO, makes snow read as
  snow, and adds optional 24 fps dark-sky/midtone stipple in `kPostFS`.

**Texture unit map in `progSolid` (unchanged 0–4, new 5–6):**

| Unit | Uniform |
|---:|---|
| 0 | `uMap` |
| 1 | `uNormalMap` |
| 2 | `uRoughMap` |
| 3 | `uShadowMap` (moon) |
| 4 | `uSnowMask` |
| 5 | `uHeightMap` (v15 parallax) |
| 6 | `uFireShadowMap` (v15 fire shadow) |

---

## 1. Fire shadow map (`point slot 0`)

### New renderer state
- Second depth target `fireShadowTex` / `fireShadowFBO`, **`fireShadowSize = 1024`
  with `512` fallback**; `fireShadowReady=false` and `uFireShadowEnabled=0` if
  the FBO is incomplete — never fatal, no `init()` failure.
- `fireShadowVP`, `fireShadowCaptured` (sticky once a `beginFireShadowPass`
  succeeds), `fireSavedViewport[4]`, `fireSavedFramebuffer`,
  `fireShadowActive`, `cachedFireIntensity`.
- `beginShadowPass` / `endShadowPass` and `beginFireShadowPass` /
  `endFireShadowPass` share `setupDepthTarget` / `restoreDepthTarget`;
  `drawDepth` draws into whichever pass is active (nested passes also restore
  the outer FBO + depth VP correctly). `drawPost` refuses to copy either
  depth-only FBO.
- Uniforms in `kSolidFS`: `uFireShadowMap` (unit 6), `uFireShadowVP`,
  `uFireShadowEnabled`, `uFireShadowTexel = 1/fireShadowSize`. Uploaded in
  `beginFrame` **and** at the end of `beginFireShadowPass`, so either call order
  works.
- **Gate:** `uFireShadowEnabled = (fireShadowReady && fireShadowCaptured &&
  lights.points[0].intensity > 0)`. In ridge mode (`intensity=0`) it is exactly
  0, plus `fireVisibility` re-checks `uPointIntensity[0] <= 0.0`. Outside the
  fire frustum (`uvz` outside `[0,1]` or `sc.w<=0`) returns 1.0 (lit).

### `fireVisibility(worldPos, nrm)` (`renderer.cpp:267-301`)
- `L = normalize(uPointPos[0] - worldPos)`, `slope = 1 - abs(dot(N,L))`.
- Normal offset `p = worldPos + N * (0.012 + 0.025*slope)` (1.2–3.7 cm);
  avoids acne on relief ground without visible peter-panning.
- Slope-scaled perspective bias `0.0003 + 0.0012*slope` (clamped ≤0.004):
  at the ground plane (view depth 0.75 m, near .12 / far 9) `0.001 uvz ≈ 1.1 mm`,
  so bias is ~0.3–1.6 mm on ground and ~5–21 mm on elevated casters.
- **3×3 tent PCF (1-2-1 outer product, sum 16)** with tap spacing
  `1.35 * uFireShadowTexel`: ~5.5 mm/texel on ground at 1024 → kernel span
  ±14.8 mm, ~3 cm full / ~2 cm effective penumbra = sharp radial fan.
- Applied in the point-light loop for `i == 0` to the whole `directLight()`
  term (diffuse + specular); the existing `uPointColor[0]*att*0.025` warm
  in-scatter haze stays unshadowed on purpose so fire glow wraps into shadow.
  Points `i>0` and both headlamp spots remain unshadowed.

### Exact recommended fire VP math (world.cpp)
```cpp
const Vec3& fp = lights.points[0].pos;              /* (fx, .75f, fz) */
Vec3 eye = fp;                                       /* EXACT light position */
Vec3 target{fp.x, 0.0f, fp.z};                       /* straight down */
Mat4 fireView = Mat4::lookAt(eye, target, Vec3{0, 0, 1});
Mat4 fireProj = Mat4::perspective(150.f * 3.14159265f / 180.f,
                                  1.f, 0.12f, 9.0f);
Mat4 fireVP = fireProj * fireView;
```
`lookAt` uses `up=(0,0,1)`, `f=(0,-1,0)` → `s=(-1,0,0)`, `u=(0,0,1)`,
det=+1; no gimbal degeneracy. For ground at y=0 (`view z = -0.75`):
`u = 0.5 - (x - fx) / (2*0.75*tan(fovY/2))`,
`v = 0.5 + (z - fz) / (2*0.75*tan(fovY/2))`,
`uvz.z = 0.8514` (constant on the ground plane; `d(uvz.z)/dm ≈ 0.90/m`).

| fovY | tan(fovY/2) | ground half-width (inscribed circle r) | 1024 texel on ground |
|---:|---:|---:|---:|
| 135° | 2.414 | 1.81 m | 3.54 mm |
| 140° | 2.747 | 2.06 m | 4.02 mm |
| **150° (recommended)** | 3.732 | **2.80 m** | **5.47 mm** |
| 158° | 5.145 | 3.86 m | 7.54 mm |
| 165° | 7.596 | 5.70 m | 11.13 mm |

**Near-plane caveat (verified numerically):** with a straight-down perspective
at y=0.75 and `near=0.12`, casters with `y > 0.63` are clipped by the near
plane. Current brazier lower hoops (`y=.40`, `r=.23`) cast to ground
`r = .75*.23/(.75-.40) = 0.49 m`; lower legs (`y=.40`, `r=.48`) to `1.03 m`;
vertical ribs from `y=.38..0.63` (`r≈.29`) cast out to `1.81 m` — a crisp
radial fan across the brazier/flagstone ring, plus crossed timber segments
below y=.63. If the coordinator wants the **full long fan** from ribs up to
y≈.70 (theoretical reach `r = .75*.29/.06 = 3.62 m`), use the variant
`fovY = 158°`, `near = 0.06`, `far = 9`: `y_max = 0.69`, ground half-width
3.86 m, 7.54 mm/texel, `uvz.z(ground) = 0.8196`. `near=.04` reaches 5.44 m at
11.1 mm/texel. Both variants are non-fatal and use the same API.

---

## 2. Softer moon PCF (`shadowVisibility`, `renderer.cpp:234-265`)

- 5×5 separable tent PCF, weights `(3-|ix|)*(3-|iy|)` → `[1,2,3,2,1]²`,
  sum 81. Tap spacing `radius = mix(1.5, 3.5, smoothstep(0.15,0.85,uvz.z))`
  texels (distance-scaled in shadow-map depth).
- **Receiver offset `(0.02 + 0.06*slope)` and bias
  `clamp(0.0012 + 0.004*slope, 0, 0.01)` unchanged from v14** → no added
  peter-panning or acne.
- Penumbra on a 2048 map (34 m / 2048 = 16.60 mm/texel):

| `uvz.z` | radius (texels) | 5×5 full support | tent-effective |
|---:|---:|---:|---:|
| 0.00–0.20 | 1.50–1.53 | 10.0–10.2 cm | ~5.0–5.1 cm |
| 0.41 (typical courtyard ground) | 2.12 | 14.1 cm | ~7.0 cm |
| 0.50 | 2.50 | 16.6 cm | ~8.3 cm |
| 0.80–1.00 | 3.47–3.50 | 23.0–23.2 cm | ~11.5–11.6 cm |

  v14 was a 3×3 hard box at 1.875 texels: ±3.11 cm, 6.23 cm full support.
  v15 is ~2.3×–3.7× softer with a smooth Gaussian/tent falloff; on the 1024
  fallback map all widths double.

---

## 3. Stipple / halftone grain (`kPostFS`, `renderer.cpp:682-696`)

- `uStipple` uniform, `drawPost` 5th defaulted parameter `stipple = 0.020f`;
  `stipple=0` skips the block entirely (uniform branch, no extra hashes).
- Applied after the grade + vignette, before existing 24 fps `grainChannel`
  film grain; uses 2×2 px cells `floor(vUv*uRes*0.5)` and existing `hash12`
  animated at `frame = floor(uTime*24.0)`.
- `darkSpeck = step(.62,h)*((h-.62)/.38) * uStipple * blueSky * cyanGuard`:
  **positive-only** up to +0.020 display (+5.1 L) on sparse 38% of dark blue
  sky cells (`blueSky = smoothstep(1.05,1.35,B/G) * (1-smoothstep(.07,.20,L))`)
  → cannot raise `%<12`. `midDither` is zero-mean ±0.015 on midtones
  (`L ∈ .10..80` band) for the Ref2/Ref3 stipple feel. `hash12` has a measured
  mean ≈0.374 on these cell coords (sin-free hash bias), so `midDither`
  subtracts `0.374` (not `0.5`) to stay truly zero-mean and keep `L mean`,
  `p90`, and the v14 grade neutral.
- `cyanGuard = 1 - 0.85*smoothstep(.95,1.25,B/R)*smoothstep(1.20,1.40,G/R)`
  suppresses stipple on strict-cyan ice; bright warm cores fall outside both
  sky and midtone bands → no highlight clipping.

---

## 4. Cheap height-derived depth for stone/ground (per additional requirement)

- New `Material` fields (`renderer.hpp`): `bool hasHeight=false; unsigned height=0;
  float parallaxScale=0.f;` plus `Renderer::setHeightMap(unsigned tex)` for a
  shared default height texture on unit 5. Default `0.0` → **all existing
  draws unchanged** (uniform branch skips both taps).
- In `kSolidFS::main` **before the normal-map and albedo samples**
  (`renderer.cpp:304-330`): `V` and `tangentBasis(N0,T,B)` (shared with
  `perturbNormal`, no extra derivatives) →
  ```glsl
  float h0 = texture(uHeightMap, uv).r;
  vec2 vt  = clamp(vec2(dot(V,T), dot(V,B)) / max(dot(V,N0), 0.35),
                   vec2(-1.5), vec2(1.5));
  vec2 uv1 = uv - vt * (h0 * uParallaxScale);
  float h1 = texture(uHeightMap, uv1).r;
  uv = uv - vt * (h1 * uParallaxScale);
  creviceAO = mix(0.62, 1.0, smoothstep(0.15, 0.55, h1));
  ```
  **Exactly 2 extra texture taps** (≤3 budget), 2-step UV offset along the
  view tangent. `uv` then drives `uMap`, `uRoughMap`, `uNormalMap`.
- Crevice AO applied to `albedo *= mix(0.82, 1.0, creviceAO)` (darkens seams
  under both direct and ambient light) **and** to `hemi` via
  `ao = aoN*aoH*creviceAO`. Bright height = proud brick, dark = recessed mortar.

### Material contract (exact `world.cpp` material IDs)
`world.cpp` env ids: `0 ground`, `1 stone`, `2 stoneDark`, `3 rock`,
`4 snow`, `5/6 wood`, `7 iron`, `8 banner`.

| mat id | surface | recommended `parallaxScale` |
|---:|---|---:|
| 1 | stone (arch ashlar / voussoirs) | **0.028** |
| 2 | stoneDark (piers / shadow stone) | **0.028** |
| 3 | rock (rubble / boulders) | **0.018** |
| 0 | ground (cracked flagstones) | **0.012** |
| 4,5,6,7,8 | snow, wood, iron, banner | **0** (leave default) |

Height source: one linear (`srgb=false`) grayscale texture with R = height,
same UV tiling as the stone/ground albedo+normal maps (e.g. derived from
`tex.stone.albedo` mortar luminance inverted, or `tex.ground.roughness`
crevice channel). Call `renderer.setHeightMap(hTex)` once after init and set
the four `parallaxScale` values; or set per-material
`materials[i].hasHeight=true; materials[i].height=hTex;`. `drawSolid` forces
`uParallaxScale=0` if neither map exists, and binds `gWhiteTex` on unit 5 as
fallback (`h=1 → creviceAO=1`).

---

## 5. Snow that feels like snow (automatic on `materials[4]`, `snowSparkle=1`)

1. **Micro-relief layered on existing FBM** (`renderer.cpp:341-356`, gated on
   `isSnowMaterial()`): 2 wind-ripple waves (`dot(xz,(39,14))`,
   `dot(xz,(-18,44))+1.7`, wavelengths 0.15 / 0.13 m = ~2.1–2.5× current
   0.32 m FBM frequency) + 0.08 m granular powder gradient (3
   `snowValueNoise` taps at `xz*12.5`), applied as
   `N = normalize(N - micro*0.06)` (~0.05–0.08 normal tilt) plus
   `albedo *= 0.975 + 0.05*g0`. Total snow-specific extra taps: 3.
2. **Wrapped / subsurface scatter** (`snowScatter`, `renderer.cpp:227-232`):
   `wrap = clamp((dot(N,L)+0.35)/1.35,0,1)`, `terminator = wrap*(1-clamp(ndl,0,1))`,
   `albedo*(radiance/PI)*terminator*0.25*mix(vec3(.55,.72,1.05), vec3(1), .35)`.
   Added to moon (× saved `moonVis`) and all active point lights (× `vis`,
   capped at `0.20` linear to protect highlights). Plus cool blue-grey
   subsurface bounce in moon-shadowed troughs:
   `col += hemi * vec3(0.06,0.09,0.16) * (1 - moonVis)` (snow only; lifts
   dark troughs slightly, helping `%<12`). Note `directLight` already used
   wrapped ndl for snow; v15 adds this explicit low-energy scatter layer.
3. **Denser fine sparkle that also responds to fire** (`renderer.cpp:430-474`):
   cell scale `14 → 16/m`, gate `smoothstep(.996,1) → smoothstep(.993,1)`
   (0.4% → 0.7% of cells, still sparse enough to avoid star-dots); moon glints
   unchanged in strength. New fire glint from point slot 0 reuses `nSpark`,
   attenuation `uPointColor[0]*attf`, specular `pow(...,8)`, multiplied by
   `fireVisibility(vWorldPos,N)` so the radial shadow fan also cuts sparkles,
   capped at `0.95`.

No changes to `iceSheen`, bloom, grade, or cyan ice guards.

---

## 6. Exact API contract for `world.cpp` (coordinator wiring)

```cpp
/* 1) Fire shadow pass — courtyard only; once per frame, right after the
      existing moon shadow pass block (~world.cpp:831) and BEFORE
      renderer.setViewport(W,H) / beginFrame (after also works). */
if(!ridgeMode && lights.pointCount > 0 && lights.points[0].intensity > 0.f){
  const Vec3& fp = lights.points[0].pos;          /* (fx, .75, fz) */
  Vec3 eye = fp;
  Vec3 target{fp.x, 0.0f, fp.z};
  Mat4 fireView = Mat4::lookAt(eye, target, Vec3{0,0,1});
  Mat4 fireProj = Mat4::perspective(150.f * 3.14159265f / 180.f,
                                    1.f, 0.12f, 9.0f);
  Mat4 fireVP = fireProj * fireView;
  if(renderer.beginFireShadowPass(fireVP)){
    /* Same caster list as the moon pass (env castShadow + hm + cm);
       optionally skip items >5.5m from (fp.x,fp.z) for mobile savings.
       Crossed timbers / brazier ribs MUST have castShadow=true in env. */
    for(size_t i=0;i<env.items.size();i++){
      auto& it = env.items[i];
      if(!it.castShadow || i>=gpuEnv.size() || !gpuEnv[i].valid()) continue;
      Mat4 m = Mat4::fromTRS(it.pos, it.euler, it.scale);
      renderer.drawDepth(gpuEnv[i], m);
    }
    for(size_t i=0;i<hm.size() && i<gpuHero.size();i++)
      if(gpuHero[i].valid()) renderer.drawDepth(gpuHero[i], hm[i]);
    for(size_t i=0;i<cm.size() && i<gpuCompanion.size();i++)
      if(gpuCompanion[i].valid()) renderer.drawDepth(gpuCompanion[i], cm[i]);
    renderer.endFireShadowPass();
  }
}

/* 2) Height parallax (optional; default 0 leaves all draws unchanged). */
renderer.setHeightMap(hTex);                       /* linear grayscale, once */
materials[1].parallaxScale = 0.028f;               /* stone */
materials[2].parallaxScale = 0.028f;               /* stoneDark */
materials[3].parallaxScale = 0.018f;               /* rock */
materials[0].parallaxScale = 0.012f;               /* ground */

/* 3) Post pass — signature extended with a defaulted 5th arg; existing
      call renderer.drawPost(simTime, .34f, .050f) is unchanged and gets
      stipple=0.020f. Pass 0.f as 5th arg to disable stipple. */
renderer.drawPost(simTime, .34f, .050f, .30f, .020f);
```

`beginFireShadowPass` returns `false` (non-fatal, fire shadows stay off) if
`progDepth` failed or the 1024/512 depth FBO is incomplete; `endFireShadowPass`
must only be called when it returned `true` (it is a no-op otherwise). No
`Lights`, `Material` (except additive new defaulted fields), or `drawPost`
existing-signature breakage; no caller changes are required to compile.

---

## 7. Simulated before / after metrics (v14 → v15, text-only)

`/tmp/opencode/w15_sim.py`: exact analytic inversion of the v13 JPEGs back to
pre-grade display RGB (`w14_sim.invert_grade`), exact v14 forward grade
(`w14_final_sim.grade_w14`), then exact GLSL `hash12` stipple replica applied
post-grade/post-vignette (mean and max over `frame=0..23` at 24 fps). Metrics
match `v13_score.py` / `w14_final_sim.full_metrics` (Rec.601 `L` unless
noted; 709 in `pct12_709`). Both JPEGs are 720×360.

### `v13_court.jpg` (720×360) — v14 baseline → v15 simulated (24-frame mean)

| Metric | v14 (baseline) | v15 mean | v15 max | Δ |
|---|---:|---:|---:|---:|
| L mean | 50.016 | 50.160 | — | +0.143 |
| p10 (601 / 709) | 13.174 / 13.110 | 13.397 / 13.343 | — | +0.223 / +0.233 |
| p90 (601) | 101.808 | 101.738 | — | −0.070 |
| **%<12 (601 / 709)** | **5.662 / 6.472** | **5.144 / 5.807** | 5.191 / 5.847 | **−0.518 / −0.664** |
| %>250 L / any | 0.000 / 0.285 | 0.000 / 0.285 | 0.000 / 0.287 | 0.000 |
| B/R | 0.834 | 0.834 | 0.834 | 0.000 |
| warm% | 13.439 | 13.492 | 13.510 | +0.053 |
| cold% | 15.713 | 15.929 | 15.953 | +0.216 |
| strict-teal% / BR quadrant | 0.027 / 0.000 | 0.027 / 0.001 | 0.028 / 0.002 | ~0 |
| upper-half L<25 | 67.510 | 66.848 | — | −0.662 |
| L>170 R/B (v14 warm boost) | 1.976 | 1.977 | 1.980 | +0.001 |

Sky stipple weight >0.1 covers 45.10% of court pixels, midtone weight >0.1
54.62%. `%<12` **decreases** (positive-only dark specks), `%>250` stays 0,
`B/R` / warm-highlight ratio and cyan ice are unchanged.

### `ridge_lamp_walk13.jpg` (720×360) — v14 baseline → v15 simulated (24-frame mean)

| Metric | v14 (baseline) | v15 mean | v15 max | Δ |
|---|---:|---:|---:|---:|
| L mean | 74.025 | 74.186 | — | +0.161 |
| p10 (601 / 709) | 14.415 / 14.361 | 14.522 / 14.506 | — | +0.107 / +0.145 |
| p90 (601) | 148.347 | 148.566 | — | +0.219 |
| **%<12 (601 / 709)** | **1.860 / 2.429** | **1.631 / 2.076** | 1.648 / 2.098 | **−0.229 / −0.354** |
| %>250 L / any | 0.000 / 0.003 | 0.000 / 0.004 | 0.000 / 0.005 | ~0 |
| B/R | 1.426 | 1.425 | 1.425 | −0.001 |
| warm% | 0.073 | 0.072 | 0.074 | −0.001 |
| cold% | 52.122 | 52.150 | 52.157 | +0.028 |
| strict-cyan% / BR quadrant | 6.682 / 17.449 | 6.697 / 17.471 | 6.711 / 17.508 | +0.015 / +0.021 |
| **L>170 R/B (v14 warm boost)** | **0.972** | **0.972** | 0.972 | 0.000 |
| upper-half L<25 | 79.083 | 78.895 | — | −0.188 |

Sky weight >0.1 = 43.76%, midtone weight >0.1 = 50.84%. Ref2/Ref3 stipple look
is added without raising `%<12`, `%>250`, or disturbing the v14 warm-highlight
boost or the strict-cyan ice wall.

### `v13_ridge_t2.jpg` (control)
v14 → v15 mean: `%<12` 2.482 → 2.168 (−0.314), `%<12_709` 3.353 → 2.863
(−0.490), `p10` 14.130 → 14.328 (+0.198), `%>250L/any` 0.000/0.000 →
0.000/0.001, `B/R` 1.510 → 1.508, strict-cyan BR 7.918 → 7.917, `warm%`
0.003 → 0.003, `brightRB` 0.817 → 0.816.

**Scope note:** these are exact post-grade simulations of the new stipple over
pre-grade images inverted from the v13 JPEGs. The fire/moon shadow PCF, height
parallax, and snow-microrelief/subsurface changes are geometric/lighting and
cannot be simulated from a flat JPEG; their quantitative effects are the
analytic penumbra/footprint/bias numbers in §§1–2, 4–5 above. The %<12 / %>250
guarantees above hold for the post-grade stipple; the snow trough scatter is
additive-positive (can only lower `%<12`), while fire shadows darken lit ground
inside the radial fan (expected, desired, and local to the courtyard warm pool).

---

## 8. Preserved v14 contracts

`kPostFS` grade is byte-identical to v14 except the new `uStipple` block:
toe `.77`, pedestal `.024/.006`, blue neutralization `×0.60` with `B/G
1.18..1.48` guard, warm split-tone `.25`, strictly gated warm highlight boost
(`lum>.45 && R>.95B`, `R×1.06 / B×0.94`), navy shadows `.45`, shoulder `.10`,
17-tap weighted bloom kernel and `.42..85` `brightOf`, `uBloom=0.30` default.
`kSolidFS` preserves `iceSheen` `(.018,.115,.125)*(.50+.70*fres)`, snow FBM,
snow mask compositing, fire in-scatter `0.025`, sprite fog once via alpha,
`drawPost` defaults `vignette=0.30f, grain=0.045f, bloom=0.30f` (plus new
`stipple=0.020f`).

## 9. Verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c
  native/src/render/renderer.cpp -o /tmp/opencode/w15_render.o` → **exit 0**,
  87328 bytes, only 2 pre-existing `-Wmisleading-indentation` warnings in
  `native/src/core/image.hpp`.
- GLSL compile/link check on Mesa OpenGL ES 3.2 surfaceless EGL
  (`/tmp/opencode/w15_glsl_check.py`): all 5 programs (`progSolid`,
  `progFlat`, `progSprite`, `progDepth`, `progPost`) compiled and linked OK.
- Simulation script: `/tmp/opencode/w15_sim.py`; GLSL harness:
  `/tmp/opencode/w15_glsl_check.py`, `w15_glsl_check.cpp`.
