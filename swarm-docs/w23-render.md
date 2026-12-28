# w23-render — Heroine cool moon rim / skin fire damping + courtyard dark-sky snow dashes

Branch `w12-render` @ `/tmp/opencode/wt/w12-render`; merged `master 73d362c` first
(`git merge --no-edit 73d362c`: clean fast-forward, docs-only delta from `e8a1508`).
Owned/changed files: **only** `native/src/render/renderer.cpp` (+65 / -8) and
`native/src/render/renderer.hpp` (+8 / -0). Commit `w23 render hero cool rim + sky stipple`
(`5c5a1f4`).

**LOW-CPU build:** `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter
-Inative/src -c native/src/render/renderer.cpp -o /tmp/opencode/w23_render.o`
→ exit 0, `111184` bytes; only the 2 pre-existing `-Wmisleading-indentation`
warnings in `core/image.hpp`. Test binary `/tmp/opencode/w23_exe` links that
object with the `73d362c`-identical object cache from `/tmp/opencode/w22_build`
(`make` never run in the worktree). All **7** GLSL programs compile and link on
surfaceless EGL (`/tmp/opencode/w18_glsl_check.py`); all 10 `progPost` uniforms
located.

## 1. Exact constants (v22 → w23)

### 1a. Material-property gates (`kSolidFS` / `SolidLocs` / `init` / `drawSolid`)

Two new per-draw uniforms, **no hard-coded material indices** and no shader API
changes to Lights/Material:

```glsl
uniform float uSkinShade;  /* untextured smooth dielectric (figure skin) */
uniform float uCoatDark;   /* untextured cool-tinted dark cloth (figure coat) */
```

```cpp
float skinLike = (!mat.hasMap && !mat.hasNormal && !mat.hasRough
                  && mat.metallic < 0.1f
                  && mat.roughness >= 0.55f && mat.roughness <= 0.80f) ? 1.f : 0.f;
float darkCloth = (!mat.hasMap && !mat.hasRough && mat.hasNormal
                   && mat.metallic < 0.1f && mat.roughness >= 0.85f
                   && mat.albedoTint.z > mat.albedoTint.x
                   && mat.albedoTint.x < 0.02f) ? 1.f : 0.f;
glUniform1f(S.skinShade, skinLike);
glUniform1f(S.coatDark, darkCloth);
```

`skinLike=1` on mat12 skin (roughness .68, no maps, non-metal) and mat26 eye
iris/lash (tiny area); `darkCloth=1` only on mat9 hero coat and mat11 dark cloth
(linear `albedoTint.x` .0016/.0037 < .02, `z > x`, roughness .88/.90, cloth
normal map). Every environment material (ground, stone, rock, wood, banner,
snow, ice, mat24) has an albedo map or is metallic → gates are exactly **0** on
all environment draws, so ridge and courtyard ground/stone/banner shading are
untouched.

### 1b. Fire specular/diffuse damping on skin (point loop, slots 0 & 1)

v20/v21 gating (`vis`, `fireSpecUp`, `fireSpecAlb`, `fireGroundUp`,
`fireWidePool`, `fireHazeUp`, `fireHazePool`, ground-only `2.0 *
smoothstep(0.55,0.92,N.y)` bounce and `0.020 * fireGroundUp * fireWidePool`)
is **unchanged**. Added only:

| Location | v22 | w23 |
|---|---|---|
| point specular (`i<=1`) | `fireSpecMul` (1.0 on skin) | **`fireSpecMul *= 1.0 - 0.75 * uSkinShade`** (0.25× on skin) |
| point direct (`i<=1`) | `col += directLight(...) * vis` | **`vec3 ptDirect = directLight(...) * vis; if(i<=1) ptDirect *= 1.0 - 0.30*uSkinShade; col += ptDirect;`** (0.70×) |
| fire in-scatter upright (`i==0`) | `0.008 * vis * mix(0.35,1.0,fireHazeAlb)` | **`... * (1.0 - 0.30*uSkinShade)`** |
| fire in-scatter up/pool (`i==0`) | `0.018` | **`0.018 * (1.0 - 0.35*uSkinShade)`** |

Moon directional, cool point slot 2 (`{0.45,0.65,1.0}`, intensity .8), spotlights
and all non-skin materials are unaffected.

### 1c. Additive cool slate-blue moon rim (`kSolidFS`, courtyard-only `uPointIntensity[0] > 0`)

The v20 charcoal moon rim (`charcoalDark`, `charcoalMoon`,
`charcoalFill`, `uSkyAmbient*uAmbientIntensity*2.0*vec3(0.50,0.78,1.45)`) is
**left byte-identical**. Added after it:

```glsl
float coatMoon = smoothstep(-0.50, 0.60, dot(N, uMoonDir));
float coatFres = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 2.0);
float coatRim  = uCoatDark * (1.0 - smoothstep(0.15, 0.75, N.y))
               * coatMoon * (0.30 + 0.70 * coatFres);
col += uSkyAmbient * uAmbientIntensity * 3.4
     * vec3(0.22, 0.58, 1.80) * coatRim;
col += uSkyAmbient * uAmbientIntensity * 2.2
     * vec3(0.32, 0.78, 1.65) * uSkinShade * coatMoon
     * (0.35 + 0.65 * coatFres);
```

Because `uCoatDark`/`uSkinShade` are 0 on ridge, ridge is bit-stable; because
they are 0 on textured ground/stone/banners, the warm pool and cream cloth stay
preserved while the charcoal coat's moon-facing/shaded side gains p3's cool
slate-blue rim and warm fire rim on the opposite edge stays intact.

### 1d. Dark-sky snow stipple/dash contrast (`kPostFS`, `uStipple` block)

No particle geometry, counts, RNG streams or `uStipple` (`0.020`) changed:

```glsl
float courtSky = step(0.60, uGodRay)
               * smoothstep(2.25, 2.60, col.b/max(col.r, 1e-3))
               * smoothstep(0.52, 0.70, vUv.y);
float darkSpeck = step(0.78, hS) * ((hS - 0.78)/0.22)
                * uStipple * (0.60 + 0.35*courtSky) * blueSky * cyanGuard;
vec2 dPx = floor(vUv*uRes / vec2(3.0, 2.0));
float hD = hash12(dPx + vec2(frame*5.17, frame*9.31) + vec2(31.7, 17.3));
float darkDash = step(0.994, hD) * ((hD - 0.994)/0.006)
               * (uStipple*5.0) * courtSky * blueSky * cyanGuard;
col += vec3(darkSpeck + midDither) + vec3(0.86, 0.93, 1.0) * darkDash;
```

Courtyard `uGodRay = 0.80` and navy clear sky `b/r ≈ 2.83`; ridge is
`uGodRay = 0..0.45` and blizzard sky `b/r ≈ 2.0`, so the gate is exactly 0 on
ridge, midtones and ground (`vUv.y < 0.52`). `midDither` (zero-mean) and
`cyanGuard`/`blueSky` are unchanged.

## 2. Exact before → after on `afterash shot ... 6 768 432`

Before = merged `73d362c` baseline (`/tmp/opencode/w23_out/base_court.png`,
MD5 `4effcea2b30ed02069e2b066f4c912f1` = exact `v22_court_t6.png`);
after = w23 (`/tmp/opencode/w23_out/final_court.png`, MD5
`2177bbc3ac2de2f5af3f7ed25e05dea0`). Formulas = `/tmp/opencode/v22_score.py`
and `/tmp/opencode/w23_score.py` (Rec.709 Luma; same values on PNG and
q95 JPEG within ±0.2).

| Metric | v22 (before) | w23 (after) | Δ | Target / note |
|---|---:|---:|---:|---|
| **tightFace `(.585,.42)-(.625,.485)` RGB / L / B/R** | **84.7/71.6/63.5 ; 73.80 ; 0.750** | **75.4/65.1/65.5 ; 67.35 ; 0.868** | −9.3/−6.5/+2.0 ; −6.45 ; **+0.118** | **0.85–0.95 ✓**; p3 78.3/67.0/69.8 L 69.6 B/R 0.89 |
| face crop `px(450:478,190:220)` RGB / L / B/R | 121.7/76.2/56.4 ; 84.4 ; 0.463 | 110.8/68.9/59.8 ; 77.2 ; 0.540 | −10.9/−7.3/+3.4 ; −7.2 ; +0.077 | skin still warm-lit, cooled without blue cast |
| **coatTorso `px(445:485,225:290)` RGB / L / B/R** | **51.6/42.6/45.2 ; 44.7 ; 0.876** | **59.6/54.7/69.1 ; 56.8 ; 1.158** | +8.0/+12.1/+23.9 ; +12.1 ; **+0.282** | **cool slate blue ✓** |
| coatLeft / coatRight shaded-lit B/R | 0.664 / 1.069 | **0.995 / 1.300** | +0.331 / +0.231 | **1.0–1.3 ✓** |
| **heroBody `(.36,.18)-(.62,.90)` RGB / L / B/R** | **75.8/64.3/57.6 ; 66.29 ; 0.760** | **76.2/65.1/59.5 ; 67.10 ; 0.781** | +0.4/+0.8/+1.9 ; +0.81 ; **+0.021** | charcoal preserved (d25 20.5→20.2%, d35 34.4→32.5%) |
| **GLOBAL L / p10 / p90 / %<12** | **53.06 / 17.17 / 111.83 / 4.04%** | **53.29 / 17.20 / 111.85 / 4.03%** | +0.23 / +0.03 / +0.02 / −0.01 | ref1 43.9 / 15.1 / 82.3 / 5.46 |
| GLOBAL RGB / B/R / warm% / cold% / strictTeal% | 52.8/52.7/57.2 ; 1.084 ; 15.53 / 48.16 / 1.16% | **52.9/52.9/57.7 ; 1.091 ; 15.49 / 48.84 / 1.17%** | +0.1/+0.2/+0.5 ; +0.007 ; −0.04/+0.68/+0.01 | aurora blue-violet preserved |
| **warm pool pct / radEq / centroid** | **8.034% / 92.11 / (.474,.880)** | **8.034% / 92.11 / (.474,.881)** | **0 / 0 / +.001** | **92.1 ✓**, r<120 44.69→44.68% |
| **fire core RGB / L / p99** | 153.5/108.6/63.5 ; 114.9 ; **217.45** | 153.5/108.6/63.5 ; 114.9 ; **217.44** | **−0.01** | **203–220 ✓** |
| banner warm cloth % / RGB / L / R/B | 11.04% / 160.2/121.7/85.0 / 127.3 / 1.89 | 10.93% / 159.0/120.9/84.7 / 126.4 / 1.88 | −0.11 / −1.2/−0.8/−0.3 / −0.9 / −0.01 | cream banners preserved |
| archFog RGB / L / B/R / strictTeal% | 60.5/56.4/57.5 ; 57.37 ; 0.950 ; 1.15% | **60.7/56.8/58.5 ; 57.76 ; 0.965 ; 1.13%** | +0.2/+0.4/+1.0 ; +0.39 ; **+0.015** ; −0.02 | B/R not inverted by renderer |
| **top-15% sky RGB / L / strictTeal%** | 22.6/44.4/64.1 ; 41.21 ; 1.57% | **22.8/44.6/64.3 ; 41.39 ; 1.65%** | +0.2/+0.2/+0.2 ; +0.18 ; +0.08 | **38–42 ✓** |
| upper-left dark-sky local-contrast features (ΔL>10 / >15, 15px uniform, 0..269×0..86) | 44 / 25 | **55 / 31** | **+11 / +6** | ref1 59 / 32 |
| **ground `y>0.80` L** | **77.55** | **77.55** | **0.00** | warm ground preserved |
| `hi>170` R/B / `clip L≥250` | 1.637 / 0.094% | 1.626 / 0.094% | −0.011 / 0 | fire highlights preserved |

### Ridge (`t=2`) and lamp walk preservation

* Ridge `t=2`: `/tmp/opencode/w23_out/final_ridge.png` MD5
  `51ad0aa5e569c2a7b852a9a2c877923a` = **byte-identical** to `v22_ridge_t2.png`
  (L 34.4, p10 16.4, B/R 1.90, streak@12 3.38, top15 L 27.6, snow 0.10%).
* Lamp walk (`t=4`, same w23 renderer, compared with `v22_lamp` via
  `/tmp/opencode/w23_score.py`): L 45.7, p99 229.3, clipL≥250 0.305% / largest
  CC 339, `hi>170` R/B 1.228, streak@12 5.61, lamp cone b170 6.47% / R/B 1.252
  / p99 250.0, warmBright 1.79% / 5146 px — **all unchanged**.

## 3. Honest note on hero/ROI alignment

`heroBody` is a wide ROI containing mostly background (banner, timber, ground),
so lifting only the figure's charcoal coat moves `heroBody B/R` by +0.021 rather
than all the way to p3's 1.32; the figure-local `coatTorso` B/R **0.876 → 1.158**
and `coatLeft` **0.664 → 0.995** are where the requested 1.0–1.3 cool slate-blue
shaded side lands. `heroBody` dark35 stays 32.5% (v22 34.4%, p3 22.6%), keeping
the charcoal coat dark rather than re-lit. The parallel world-side mat12 skin
cooling will stack with this shader-side fire damping; skin is deliberately left
slightly warm-neutral (tightFace B/R 0.868) so it does not turn blue when that
landing arrives. `archFog B/R` remains 0.965 (ref1 1.39, p1 1.53): its inversion
is structural banner-overlap geometry (see `w22-render.md` §3), unchanged here.

## 4. Verification

* **Determinism:** two consecutive `t=6` courtyard renders both MD5
  `2177bbc3ac2de2f5af3f7ed25e05dea0`; no new RNG/time sources (stipple/dash
  hashes use the existing 24 fps `frame`).
* **GLSL:** all 7 programs (solid, flat, sprite, depth, post, god-ray occ/blur)
  compile and link; all 10 `progPost` uniforms located; 2 new `progSolid`
  uniforms located and uploaded.
* **Untouched:** v20 charcoal-preserving fire haze gating, v21 ground-only warm
  bounce, God rays, PCF + fire shadow maps, height parallax, mat24, aurora,
  bloom, split-tone grade, vignette/grain, light/camera APIs, particle geometry.
