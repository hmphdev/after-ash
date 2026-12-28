# w26 Render — Ridge Highlight Rolloff + Stone Cavity Depth

Worktree `/tmp/opencode/wt/w12-render`, branch `w12-render`, commit **`962710d`** (`w26 render ridge highlight rolloff + stone cavity depth`, based on v25 checkpoint `4827042`). Owned files only:

- `native/src/render/renderer.cpp`
- `native/src/render/renderer.hpp`

Compile-check / binary:
- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -I native/src -c native/src/render/renderer.cpp -o /tmp/opencode/w26_render.o` (only pre-existing `core/image.hpp` indentation warning; renderer clean).
- Relinked against `/tmp/opencode/w26_build/obj/*.o` to `/tmp/opencode/w26_afterash`.
- Exact before baseline `/tmp/opencode/w26_base3` (v25 MD5s: court `5e5c5908732d1a0b66fbf777c925cf6a`, ridge `888323550ebf140903e752bc785047c5`, lamp `d45c18ab07d500dd888d3bd4e1428a74`).
- Final shots `/tmp/opencode/w26_final`; independent repeat `/tmp/opencode/w26_final_repeat`; all three MD5s identical (deterministic):
  - court `8a47592fbc9df49da84a23f6dd96e7f9`
  - ridge `623544fa095147dd4543fbb447bdc2b8`
  - lamp `f59826f285c44e1cd8301a093a4426d0`

## Exact implementation / constants

### Goal 1 — ridge display-referred highlight rolloff (post pass, ridge-gated)

- Scene gate: `Renderer::beginFrame` sets `frameRidge = (cachedFireIntensity <= 0.f);` using point slot 0. `world.cpp` always forces ridge fire slot 0 to `0` (even with lamp/point lights on); courtyard fire is always `> 0`, so courtyard gate is 0. No world API change.
- Uniform `uRidgeMode` in `kPostFS` uploaded in `drawPost` as `frameRidge ? 1.f : 0.f`.
- Applied **after** bloom, painterly grade and vignette, **before** ±0.025 film grain, and only when `uRidgeMode > 0.5` (court post arithmetic path unchanged):
  - `knee = 0.88`, `ceiling = 0.94`, `span = max(ceiling - knee, 1e-4) = 0.06`
  - `l = dot(c, vec3(0.2126, 0.7152, 0.0722))`
  - `if (l <= knee) return c;`
  - `mapped = knee + span * (1.0 - exp(-(l - knee) / span));`
  - `return c * (mapped / max(l, 1e-4));`
  - Luminance-ratio RGB scaling preserves snow/lamp hue and highlight gradation instead of flat-white clipping. `0.94 + 0.025 ` grain gives final L ceiling ~246 (measured max 244.4 / 244.2).

### Goal 2 — stone slots 1/2 cavity/AO + varied per-face shading

- Property gate derived in `drawSolid`, not material indices:
  - `stoneDepth = (mat.hasHeight && mat.hasMap && mat.hasNormal && mat.hasRough && mat.parallaxScale > 0.022f) ? 1.f : 0.f;`
  - isolates stone slots 1/2 (`parallaxScale = 0.028`); ground `.012`, rock `.018`, all others `0` remain untouched.
- `kSolidFS` (`uStoneDepth > 0.5`) adds four height taps around the parallax-corrected `uv`:
  - offsets `(±0.0085, 0)` and `(0, ±0.0085)`; `hC = texture(uHeightMap, uv).r`; `hAvg = 0.25*(hn+hs+he+hw)`
  - `crease = smoothstep(0.03, 0.28, hAvg - hC)`
  - `stoneCav = mix(0.70, 1.0, smoothstep(0.12, 0.58, hC)) * (1.0 - 0.24 * crease)`
  - albedo (after existing `creviceAO`): `*= mix(0.74, 1.0, stoneCav) * stoneFace`
  - AO: `ao *= mix(0.82, 1.0, stoneCav)`
- Geometric-normal face tone (`stoneFace`, scalar multipliers preserving stone B/R hue):
  - `upTone = mix(0.78, 1.08, smoothstep(-0.55, 0.55, N0.y))` — up-facing tops lifted, undersides / inner-arch soffits shadowed
  - `sideTone = 1.0 + 0.07 * dot(normalize(N0.xz + 1e-4), normalize(uMoonDir.xz + 1e-4)) * (1.0 - abs(N0.y))` — moonward vertical faces varied
  - `viewTone = 0.96 + 0.04 * clamp(dot(N0, V), 0.0, 1.0)`
  - `stoneFace = upTone * sideTone * viewTone`
- All new factors are scalar (no blue-channel bias), preserving the v25 0-royal-blue result.

### Protected v25 paths

- Court post gate = 0, so no court post rolloff branch executes; mat8 banner, mat24 soft snow patches, figure `uSkinShade`/`uCoatDark`, dark-sky stipple, fire-haze gating and ground-only warm bounce code are untouched. Stone gate excludes banner (no height), mat24 (height/parallax zeroed), snow, ice, ground, rock and figure.
- No edits outside `renderer.cpp` / `renderer.hpp`; worktree commit clean.

## Before → after metrics (`/tmp/opencode/w25_score.py`, 768×432)

### Court (`court.png`, tick 6)

| Metric | v25 baseline | w26 | Δ |
|---|---:|---:|---:|
| Global L | 54.2636 | 54.1542 | −0.1094 |
| p10 | 20.8855 | 20.7278 | −0.1577 |
| p90 | 115.9372 | 115.9263 | −0.0109 |
| p99 | 206.8603 | 206.8523 | −0.0080 |
| %<12 (dark12) | 2.5291 | 2.5608 | +0.0316 pp |
| dark25 | 16.9732 | 17.1221 | +0.1489 pp |
| B/R | 1.1197 | 1.1179 | −0.0018 |
| mean RGB | 55.9079 / 52.9333 / 62.5995 | 55.8221 / 52.8255 / 62.4049 | −0.086 / −0.108 / −0.195 |
| royal-blue px (B/R>2, B>120) | **0** | **0** | 0 |
| royal-blue max B/R / p99 B/R | 1.9733 / 1.7291 | 1.9733 / 1.7183 | 0 / −0.0108 |
| archFog L (RGB) | 61.4535 (62.102 / 59.805 / 75.875) | 61.0694 (61.764 / 59.424 / 75.328) | −0.3841 |
| archFog B/R | 1.2218 | 1.2196 | −0.0022 |
| archFog dark25 / strictTeal | 12.5125 / 0.0743 | 12.7649 / 0.0674 | +0.2524 pp / −0.0069 pp |
| stone_arch L (RGB) | 38.5100 (28.721 / 38.859 / 63.877) | 38.2268 (28.464 / 38.579 / 63.489) | −0.2832 |
| stone_arch B/R | 2.2240 | 2.2305 | +0.0065 |
| stone_arch dark25 | 15.9267 | 16.0022 | **+0.0755 pp** |
| warmPool % / radEq | 9.7831 / 101.6450 | 9.7801 / 101.6293 | −0.0030 pp / −0.0157 |
| warmPool centroid | (0.4783, 0.8851) | (0.4783, 0.8851) | unchanged |
| warmPool core RGB / coreP99 | 150.744/106.102/61.912 / 216.7372 | 150.744/106.099/61.907 / 216.7378 | −0.000 / −0.003 / −0.005 / +0.0006 |
| bannerCloth RGB / L / R/B | 175.749/135.101/98.183 / 141.0774 / 1.7900 | 175.749/135.101/98.183 / 141.0773 / 1.7900 | <0.0004 |
| tightFace RGB / L / B/R | 68.821/57.903/64.537 / 60.7033 / 0.9378 | 68.824/57.910/64.522 / 60.7077 / 0.9375 | ≈0.00 |
| clip ≥250 | 0.0600% / 90 px | 0.0600% / 90 px | unchanged (not snow/lamp target) |
| streak@12 | 8.0777 | 7.9572 | −0.1206 |

Stone visual diff: 56,902 px (17.15% frame) changed, mean |Δ| over changed px 1.49/255, p90 2, max 17; 53,086 darker vs 3,203 brighter. Difference is localized to stone masonry/flagstones (mortar grooves darken, top arrises/up faces lift, undersides/soffits drop); banner/figure/ground/rock/mat24/fire code paths are untouched.

### Ridge (`AA_SCENE=ridge`, tick 2)

| Metric | v25 baseline | w26 | Δ |
|---|---:|---:|---:|
| L | 56.4014 | 56.3590 | −0.0424 |
| p90 | 144.0590 | 144.0590 | 0.0000 |
| p99 | 183.4115 | 183.4115 | 0.0000 |
| snow % | 3.4267 | 3.4267 | 0.0000 |
| clip ≥250 % / largest CC | **0.2007% / 73 px** | **0.0000% / 0 px** | **−0.2007 pp / −73 px** |
| min-RGB≥254 saturated pixels | 0.407% | 0.145% | −0.262 pp |
| L max / p99.9 | 255.00 / 254.36 | 244.41 / 239.21 | −10.59 / −15.15 |
| %≥220 / %≥230 / %≥240 / %≥245 | 0.550 / 0.385 / 0.292 / 0.253 | 0.550 / 0.365 / 0.078 / 0.000 | 0 / −0.020 / −0.214 / −0.253 pp |
| ice5 RGB | 49.642 / 74.036 / 90.470 | 49.493 / 73.894 / 90.298 | −0.149 / −0.142 / −0.172 |
| ice5 L / p99 | 70.0361 / 242.1017 | 69.8906 / 233.6563 | −0.1455 / −8.4454 |
| ice5 strictTeal % / snow % | 20.9281 / 3.3141 | 20.9281 / 3.3141 | 0 / 0 |
| hiRB (>170 R/B) | 0.8139 | 0.8146 | +0.0007 |
| lowerBand L / snow % | 35.7474 / 1.2268 | 35.7065 / 1.2268 | −0.0409 / 0 |
| streak@12 / @16 | 5.0938 / 4.9732 | 5.0938 / 4.9732 | 0 / 0 |
| ridge lampCone p99 / b170% / R/B | 231.0132 / 3.3129 / 0.8215 | 229.5740 / 3.3129 / 0.8227 | −1.4392 / 0 / +0.0012 |

Snow % and p90/L are preserved (no dulling); the 0.201% clipped white particle/snow peaks now roll off softly into 230–244 range with detail.

### Lamp (`ridge_lamp_walk.png`, tick 3)

| Metric | v25 baseline | w26 | Δ |
|---|---:|---:|---:|
| Global L | 54.7383 | 54.7103 | −0.0280 |
| p90 | 98.2869 | 98.2869 | 0.0000 |
| p99 | 218.6523 | 218.6523 | 0.0000 |
| snow % | 4.3514 | 4.3514 | 0.0000 |
| clip ≥250 % / largest CC | **0.0630% / 90 px** | **0.0000% / 0 px** | **−0.0630 pp / −90 px** |
| L max / %≥245 | 255.00 / 0.091% | 244.16 / 0.000% | −10.84 / −0.091 pp |
| cone b170 % | 9.9217 | 9.9217 | 0.0000 pp |
| cone RGB | 219.358 / 202.831 / 181.655 | 219.094 / 201.756 / 180.474 | −0.264 / −1.075 / −1.181 |
| cone R/B | 1.2076 | 1.2140 | +0.0064 |
| cone p99 | 235.9255 | 232.2166 | −3.7089 |
| ice5 L / strictTeal % / snow % | 78.1621 / 26.6237 / 7.8619 | 78.0687 / 26.6237 / 7.8619 | −0.0934 / 0 / 0 |
| ice5 p99 | 234.9354 | 231.7858 | −3.1496 |
| streak@12 / @16 | 5.6062 / 5.9980 | 5.6062 / 5.9980 | 0 / 0 |
| warmBrightCC % / largest | 3.8523 / 7483 px | 3.8487 / 7483 px | −0.0036 pp / 0 |

## Verdict

- Ridge clipping target met: **0.2007% / 73 px → 0.0000% / 0 px** (ridge) and **0.0630% / 90 px → 0.0000% / 0 px** (lamp); max final L 244.4 / 244.2 with full snow % unchanged and p90/p99 global unchanged.
- Stone slots 1/2 now have subtle mortar/cavity darkening plus geometric-normal per-face depth (top/underside/moonward variation); all stone metrics remain in v25 range, 0 royal-blue px preserved (max B/R unchanged 1.9733).
- All v25 gates retained; deterministic repeat MD5s identical for court, ridge and lamp.
