# w20-render — Charcoal-preserving fire haze + cool moon rim

Branch `w12-render` @ `/tmp/opencode/wt/w12-render`, merged `master 21bbba7`
(already up to date). Owned/changed files: **only**
`native/src/render/renderer.cpp` (+55 / -11) and
`native/src/render/renderer.hpp` (+9 / 0). Commit `w20 render charcoal-preserving fire haze`.

Compile-check:
`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/render/renderer.cpp -o /tmp/opencode/w20_render.o`
→ exit 0, `105752` bytes; only the 2 pre-existing `-Wmisleading-indentation`
warnings in `core/image.hpp`. All **7** GLSL programs still compile and link
on surfaceless EGL (`/tmp/opencode/w18_glsl_check.py`).

## 1. Root cause and exact changes

`renderer.cpp:504` (`if(i == 0) col += uPointColor[i] * att * 0.025;`) was an
unshadowed, albedo-independent warm in-scatter fill on **every** surface in
range of the fire. With `vis ≈ 0.75–0.91` on the heroine, it deposited a flat
orange wash on charcoal cloth and skin regardless of their near-black albedo,
while the fire's ground pool relied on the same term (removing it dropped the
warm CC from 11.52% to 0.37% / radEq 19.7 px).

### 1a. Shadow- and albedo-weighted fire in-scatter (`kSolidFS`, point loop)

```glsl
float fireHazeUp   = smoothstep(0.05, 0.65, N.y);
float fireHazePool = 1.0 - smoothstep(1.10, 1.55, d);
float fireHazeAlb  = smoothstep(0.012, 0.034, dot(albedo, vec3(0.2126, 0.7152, 0.0722)));
if(i == 0)
  col += uPointColor[i] * att
       * mix(0.008 * vis * mix(0.35, 1.0, fireHazeAlb),
             0.025, max(fireHazeUp, fireHazePool));
```

* Upright charcoal cloth/skin: **0.008 × `vis` × (0.35..1.0 albedo weight)** —
  both the task's 0.006–0.010 coefficient reduction and the albedo-luminance
  gate, plus fire-shadow `vis` from `fireVisibility()`.
* Upward ground/rocks and the immediate fire basin (`d < 1.10..1.55 m`):
  retains **0.025** so the radial warm pool and timber/brazier shadow fan
  survive. Bright banner cloth (linear luma ~0.26) gets the full upright
  weight; dark cloth (luma ~0.01–0.02) drops to ~0.35×.

### 1b. Charcoal-preserving fire GGX specular (`directLight`)

Added trailing `float specMul` to `directLight(...)`; `spec = min(spec, vec3(1.5)) * specMul;`.
Moon and spotlight calls pass `1.0`; point call passes
`(i == 0) ? fireSpecMul : 1.0`, where

```glsl
float fireSpecUp  = smoothstep(0.05, 0.65, N.y);
float fireSpecAlb = smoothstep(0.012, 0.034, dot(albedo, vec3(0.2126, 0.7152, 0.0722)));
float fireSpecMul = (i == 0) ? mix(1.0, mix(0.30, 1.0, fireSpecUp), 1.0 - fireSpecAlb) : 1.0;
```

Dark upright cloth keeps only 0.30× fire GGX (matte charcoal, no bright orange
pinpoints); snow, ground/rocks and bright banners stay at 1.0×.

### 1c. Cool slate-blue moon rim on dark upright cloth (`kSolidFS`, before fog)

```glsl
if(uPointIntensity[0] > 0.0){
  float charcoalDark = 1.0 - smoothstep(0.012, 0.045,
                     dot(albedo, vec3(0.2126, 0.7152, 0.0722)));
  float charcoalMoon = smoothstep(-0.25, 0.70, dot(N, uMoonDir));
  float charcoalFres = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 2.0);
  float charcoalFill = charcoalDark * (1.0 - smoothstep(0.05, 0.65, N.y))
                     * charcoalMoon * (0.40 + 0.60 * charcoalFres);
  col += uSkyAmbient * uAmbientIntensity * 2.0
       * vec3(0.50, 0.78, 1.45) * charcoalFill;
}
```

Uses only existing ambient/moon uniforms; gated on `uPointIntensity[0] > 0`
(courtyard only) so ridge is **byte-identical**. Fire's warm rim on the
opposite edge is untouched (`directLight` diffuse stays full).

### 1d. Post warm-highlight split-tone (checked, unchanged)

`renderer.cpp:780–792` was audited: `warmHi = smoothstep(0.45,0.85,lum) *
smoothstep(0.95,1.05,r/b)` gives `0` on charcoal coat/hero box (display
lum ~0.24) and only `+6% R / -6% B` on bright fire core / ridge lamp highlights.
It is required for ridge lamp bright170 R/B 1.08–1.24 and fire core p99
200–230, so left verbatim.

## 2. Measured before → after on exact engine renders

Exact engine binary linked from the worktree tree (`./afterash shot ... 6 768 432`
courtyard, `AA_SCENE=ridge ./afterash shot ... 2 768 432`), scored with
`/tmp/opencode/w20_render_score.py` (Rec.709 Luma; `warm=(R>G*1.15)&(G>B*1.2)&(R>60)`;
`cold=(B>R*1.15)&(B>40)`; hero box `x435..495, y190..355`).

| Metric | Before (master `21bbba7`) | After | Reference / guard |
|---|---:|---:|---|
| **HERO** RGB | `85.4 / 57.6 / 40.5` | **`56.0 / 42.6 / 44.6`** | p11 B2 charcoal swatch `48/39/39`; p3 body cool |
| HERO B/R | 0.474 | **0.796** | p3 1.32 (p11 B2 0.81) |
| HERO L / dark25 | 62.2 / 5.3% | **45.6 / 12.9%** | p3 dark25 ~10.7% |
| HERO warm% / cold% | 62.43 / 23.14 | **12.06 / 36.69** | cool rim dominates |
| **FACE** abs `(190:220,450:478)` RGB | `152.8 / 87.9 / 53.0` (L 99.2, B/R 0.347) | **`131.6 / 73.6 / 53.6`** (L 84.5, B/R 0.408) | p3 face `78/67/70`, L ~70, B/R 0.89 |
| GLOBAL L / p10 / %<12 | 41.54 / 19.5 / 1.51% | **42.09 / 20.5 / 1.45%** | %<12 ≤7 |
| GLOBAL B/R / warm% / cold% | 0.955 / 12.49 / 31.47 | **1.086 / 9.61 / 39.28** | B/R ~1.09, warm 8–12 |
| WARM CC pct / radEq px | 11.52% / 110.3 | **8.20% / 93.1** | radEq 80–97, warm 8–12 |
| WARM core RGB / p99 | `150.2/99.3/49.1` / 204.9 | **`147.5/99.4/55.9` / 208.6** | p99 200–230 |
| GLOBAL strict teal / hi>170 R/B / clip250max | 1.29% / 1.154 / 27 | **1.31% / 1.113 / 27** | preserved |
| RIDGE t=2 | SHA `efee1df3e6e6fde204502ff5b7920c2f` | **byte-identical** | L 60.05, p10 15.4, B/R 1.542, strict 8.08%, lamp b170 R/B 0.728 / p99 192.9 |

**Honest face limitation:** face L drops 14.7 and B/R rises 0.06, but p3's
`78/67/70` (B/R 0.89) is not reached: the residual comes from fire **direct
diffuse** on bright skin albedo, which cannot be attenuated without also
dimming the cream banners (`mat 8`, similar linear albedo) and shrinking the
warm pool. Closing that last gap needs a world-side skin/cool-fill change.

### 2a. Robustness on merged w20 proxy

Also verified against a scratch tree overlaying the w20 branches
(`w12-world 66d826f`, `w12-env 06da707`, `w12-figure bccdcb2`,
`w12-assets 445d2ff`) — this approximates the coordinator's final merge:

| Metric | Proxy before | Proxy after |
|---|---:|---:|
| GLOBAL L / p10 / %<12 / B/R / warm% | 42.32 / 15.1 / 5.08 / 0.980 / 10.93 | **42.67 / 15.6 / 4.71 / 1.064 / 8.50** |
| WARM CC pct / radEq / core p99 | 9.20% / 98.6 / 209.3 | **6.74% / 84.3 / 209.8** |
| HERO RGB / B/R / L / dark25 | `88.6/60.8/42.3` / 0.478 / 65.4 / 5.8% | **`57.6/44.8/46.0` / 0.799 / 47.6 / 16.1%** |
| FACE RGB / L | `150.1/92.4/53.2` / 101.9 | **`122.7/75.5/54.5` / 84.0** |
| RIDGE t=2 | L 60.37, strict 8.09%, lamp R/B 0.734 | **byte-identical** |

Global warm% 8.50 and radEq 84.3 stay inside the requested 8–12% / 80–97 px
band; p10 15.6 (~15) and %<12 4.71 (≤7) are preserved. The smaller warm
connected component (6.74% vs ref1 8.96%) is the deliberate trade-off of
suppressing the flat orange wash on dark upright timber/cloth.

## 3. BONUS — separate sky/void clear-color API (no world interface change)

Implemented in `renderer.hpp` / `renderer.cpp` (appended last in `struct Renderer`
to preserve all existing member offsets; no `Lights` layout change):

```cpp
/* Renderer */
Vec3 skyClearColor{0.f, 0.f, 0.f};   /* linear; all-zero = off */
void setSkyClearColor(const Vec3& color);  /* no GL calls */
```

`Renderer::clear(const Vec3& color, float exposure) const` (signature unchanged)
uses `skyClearColor` when `x+y+z > 0`, else `color`, and applies the same
ACES+exposure+sRGB conversion. `shutdown()` resets `skyClearColor` to zero.

**Exact coordinator wiring (one line per frame in `World::stepAndDraw`, no
`world.hpp`/`world.cpp` interface change required):**

```cpp
renderer.setSkyClearColor(ridgeMode ? Vec3{0.f, 0.f, 0.f}
                                   : Vec3{0.036f, 0.052f, 0.076f});
renderer.clear({lights.fogColor.x, lights.fogColor.y, lights.fogColor.z}, lights.exposure);
```

Measured on the w20 proxy with that one-line hook:

| Sky clear color (linear) | GLOBAL L / p10 / %<12 / B/R | Upper sky L | `arch_fog` ROI L / B/R | Aurora effect (upper sky max ΔL vs `setAurora(0)`) |
|---|---|---:|---|---:|
| off (default, fogColor) | 42.67 / 15.6 / 4.71 / 1.064 | 35.6 | 34.3 / 1.15 | 23 |
| `{0.028,0.041,0.060}` | 45.70 / 15.6 / 4.71 / 1.060 | 45.8 | 34.1 / 1.300 | 23 |
| `{0.032,0.047,0.069}` | 47.15 / 15.6 / 4.71 / 1.072 | 50.7 | 34.5 / 1.304 | 23 |
| **`{0.036,0.052,0.076}`** | **48.49 / 15.6 / 4.71 / 1.079** | **55.2** | **34.9 / 1.304** | **23** |
| `{0.040,0.058,0.084}` | 49.83 / 15.6 / 4.71 / 1.098 | 59.7 | 35.3 / 1.311 | 23 |

* Far voids/clear sky through arches become luminous blue-grey (upper sky L
  55, B/R ~1.56 vs 35.6 / 1.77 before; `arch_fog` B/R 1.15 → 1.304) while
  p10, %<12, warm pool and ridge dark abyss are **unchanged**; aurora remains
  active (max +23 L in dark sky pockets).
* Honest limitation: `arch_fog` ROI average L only moves 34.3 → 34.9 because
  most of that ROI is fogged geometry still mixed toward `lights.fogColor`;
  reaching ref1's 45.3 requires a distance-gated fog-color mix in the solid
  shader, which would risk lifting near/mid ground fog and was deliberately
  not attempted.

## 4. Verification / preserved features

* **Compile:** `/tmp/opencode/w20_render.o` exit 0 (2 pre-existing `image.hpp`
  warnings); GLSL check all 7 programs compile/link.
* **Determinism:** two consecutive courtyard `t=6` renders SHA-256 identical
  (`17a71a911f82a79fac91262ff5ff1396`). No new RNG/time sources.
* **Ridge byte-identical:** `AA_SCENE=ridge t=2` SHA
  `efee1df3e6e6fde204502ff5b7920c2f` equals baseline; teal ice, abyss,
  blizzard streaks (0.90/100px), moon PCF shadows and lamp cone unchanged.
* **God rays preserved:** half-res radial shaft pass untouched; with
  `strength=0.80` vs `0`, peak `ΔL +24.3` near fire (99th pct +13.0;
  baseline +23.4 / +14.2), arch-occluded corridor ~+0.7 L.
* **Post effects preserved:** aurora (`setAurora(0.75f)`), 17-tap bloom,
  split-tone warm-highlight boost, vignette, stipple/grain, mat24 soft snow,
  height parallax, fire/moon PCF shadow maps, v18 God ray API unchanged.
