# w22-render — Subtle cold blue-violet aurora + dark-sky snow stipple

Branch `w12-render` @ `/tmp/opencode/wt/w12-render`, merged `master 10963f2`
(`git merge --no-edit 10963f124011e91e2bfe9bd33439158e8d4e27bb`, zero conflicts).
Owned/changed files: **only** `native/src/render/renderer.cpp` (+31 / -17) and
`native/src/render/renderer.hpp` (+3 / -3). Commit `w22 render subtle blue-violet aurora`.

**LOW-CPU build:** `make -j1` only in scratch `/tmp/opencode/w22_build` (never in
worktree); compile-check to `/tmp/opencode/w22_render.o` (exit 0, `107912` bytes,
only the 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).
Test binary `/tmp/opencode/w22_cand5_exe` links `/tmp/opencode/w22_render.o` with
the merged `10963f2` object cache. All **7** GLSL programs compile and link on
surfaceless EGL (`/tmp/opencode/w18_glsl_check.py`).

## 1. Exact constants (v21 → v22, `kPostFS` / `drawPost`)

### 1a. Aurora curtain (`auroraCurtain` + `main`)

| Location | v21 | v22 | Why |
|---|---|---|---|
| ribbon centre `d` | `uv.y - (0.805 + fold)` | **`uv.y - (0.90 + fold)`** | Move ribbon into the uppermost dark sky so it aligns with the raised gate (no mid-sky/arch spill) |
| `band` | `smoothstep(0.56,0.74,uv.y) * (1-smoothstep(0.93,1.0,uv.y))` | **`smoothstep(0.72,0.86,uv.y) * (1-smoothstep(0.96,1.0,uv.y))`** | Constrain folds to top ~14–28% of frame |
| ribbon color × amp | `vec3(0.08,0.55,0.42) * (0.235*mask)` | **`vec3(0.10,0.20,0.48) * (0.130*mask)`** | Green 0.48×, blue-dominant cold blue-violet; removes teal-green wash |
| violet fringe × amp | `vec3(0.18,0.12,0.45) * (0.105*fringe)` | **`vec3(0.16,0.11,0.40) * (0.075*fringe)`** | Faint upper violet fringe, 0.71× |
| upper-sky deepening | none | **`col *= 1.0 - 0.045*smoothstep(0.80,0.94,vUv.y)`** | Gentle navy deepening toward ref1, frees L headroom for the wisp |
| `skyGate` | `(1-smoothstep(0.30,0.44,skyLum)) * smoothstep(0.64,0.84,vUv.y)` | **`(1-smoothstep(0.20,0.30,skyLum)) * smoothstep(0.78,0.88,vUv.y)`** | Bright snow/banners excluded (`skyLum` is display 0..1; our upper sky ~0.156, arch void ~0.126, banner ~0.65), no aurora below top 12% |
| strength multiplier | `1.8 * clamp(uAurora,0,1.25)` | **`0.85 * clamp(uAurora,0,1.25)`** | **0.472× of v21** strength (`uAurora = 0.75` unchanged) |
| cold arch-void depth | none | **`coldVoid = smoothstep(1.10,1.45,b/r) * (1-smoothstep(0.12,0.32,voidLum)) * smoothstep(0.35,0.60,vUv.y)`; `col.r *= 1-0.18*coldVoid*uA`; `col.b += 0.025*coldVoid*uA`** | Cool dark navy mist behind arches without green; excludes warm banners, ground, fire |

Net aurora-on vs aurora-off (same final shader with `0.85/0.18/0.025` zeroed,
upper-sky deepening kept), upper dark sky `y<0.15`: mean **ΔL +1.67**, p99 **+4.79**,
mean **ΔRGB +0.23 / +1.84 / +4.20** (cold blue, no green), `31.9%` of px ΔL>2;
`archL` ΔL **−0.11**, `archR` **−0.06**, mid band **0.00**, ground `y>0.80`
**0.00 exact**. v21's same diagnostic was mean +10.14 / p99 +32.91, so w22
aurora luminance is **0.165× of v21** with 0.472× strength coefficient.

### 1b. Dark-sky snow stipple (`uStipple` block, particle geometry untouched)

Root cause of "no snow dashes/dither in the courtyard": the v15 `cyanGuard`
`1 - 0.85*smoothstep(0.95,1.25,b/r)*smoothstep(1.20,1.40,g/r)` evaluated to
**0.15** on dark navy sky (b/r 2.59, g/r 1.88), and `blueSky`'s
`1-smoothstep(0.07,0.20,lumS)` evaluated to **0.26** at our sky lum 0.156 —
so `darkSpeck` was multiplied by ~0.04 (~0.06/255), effectively invisible.

| Symbol | v21 | v22 |
|---|---|---|
| `blueSky` lum window | `1-smoothstep(0.07,0.20,lumS)` | **`1-smoothstep(0.12,0.24,lumS)`** (covers navy sky lum ~0.156) |
| `blueSky` B/G gate | `smoothstep(1.05,1.35,b/g)` | **`smoothstep(1.00,1.30,b/g)`** |
| `cyanGuard` | `1-0.85*ss(0.95,1.25,b/r)*ss(1.20,1.40,g/r)` | **`...* smoothstep(0.18,0.30,lumS)`** (dark sky exempt; bright cyan ice still guarded) |
| `darkSpeck` | `step(0.62,hS)*((hS-0.62)/0.38) * uStipple` | **`step(0.78,hS)*((hS-0.78)/0.22) * uStipple * 0.60`** (sparser, finer 2×2 px specks) |

`midDither` is untouched (zero-mean); `uStipple = 0.050` (`world.cpp`) untouched;
no particle geometry or RNG stream changed.

## 2. Exact before → after on `afterash shot ... 6 768 432`

Before = merged `10963f2` baseline (`/tmp/opencode/w22_shots/base_court.png`,
MD5 `87573dfc8132954d15b1bbf60e4b25cf`, i.e. the exact `v21_court_t6.png`);
after = w22 renderer (`cand5_court.png`, MD5 `4effcea2b30ed02069e2b066f4c912f1`).
Formulas from `/tmp/opencode/v21_score.py` via `/tmp/opencode/w22_score.py`.

| Metric | v21 (before) | w22 (after) | Δ | Target / note |
|---|---:|---:|---:|---|
| **top-15% sky L mean / median** | **51.65 / 50.49** | **41.21 / 40.35** | **−10.44 / −10.14** | **38–42 ✓** (ref1 23.6, v20 40.9) |
| top-15% sky RGB / B/R / strictTeal% | 29.2/56.5/70.0 ; 2.394 ; 29.86% | **22.6/44.4/64.1 ; 2.830 ; 1.57%** | −6.6/−12.1/−5.9 ; +0.436 ; −28.29 | green wash gone |
| **GLOBAL L / p10 / p90 / %<12** | **56.36 / 17.94 / 111.87 / 3.52%** | **53.06 / 17.17 / 111.83 / 4.04%** | −3.30 / −0.77 / −0.04 / +0.52 | ref1 43.9 / 15.1 / 82.3 / 5.46 |
| GLOBAL RGB / B/R | 54.7/56.6/59.0 ; 1.079 | **52.8/52.7/57.2 ; 1.084** | −1.9/−3.9/−1.8 ; +0.005 | blue balance preserved |
| **GLOBAL warm% / cold% / strictTeal%** | 15.53 / 48.09 / **9.30%** | **15.53 / 48.16 / 1.16%** | 0 / +0.07 / **−8.14** | ref1 strict 0.17%; teal wash removed |
| `clipL≥250` / `hi>170` R/B / `streak@12` | 0.094% / 1.636 / 6.84 | **0.094% / 1.637 / 6.33** | 0 / +0.001 / −0.51 | fire/blizzard preserved |
| **warm pool pct / radEq / centroid** | **8.03% / 92.1 / (.474,.880)** | **8.03% / 92.1 / (.474,.880)** | **0 / 0 / 0** | **85–100 ✓** (ref1 97.3) |
| r<30/60/90/120/150 warm% | 82.7/69.9/57.2/44.7/38.4 | **82.7/69.9/57.2/44.7/38.4** | 0 | preserved |
| **fire core RGB / L / p99** | 153.5/108.6/63.5 ; 114.9 ; **217.4** | **153.5/108.6/63.5 ; 114.9 ; 217.4** | **0** | **203–220 ✓** |
| banner warm cloth % / RGB / L | 11.03% / 160.2/121.7/85.0 / 127.3 | **11.04% / 160.2/121.7/85.0 / 127.3** | +0.01 / 0 / 0 | cream banners preserved |
| **archFog RGB / L / B/R / strictTeal%** | 61.9/59.3/58.4 ; 59.78 ; **0.943** ; 5.55% | **60.5/56.4/57.5 ; 57.37 ; 0.950 ; 1.15%** | −1.4/−2.9/−0.9 ; −2.41 ; **+0.007** ; −4.40 | see §3 (≤1.25 structural cap) |
| **heroBody RGB / L / B/R** | 76.9/66.9/58.7 ; 68.46 ; 0.764 | **75.8/64.3/57.6 ; 66.29 ; 0.760** | −1.1/−2.6/−1.1 ; −2.17 ; −0.004 | charcoal coat preserved (not re-warmed) |
| tightFace `(.585,.42)-(.625,.485)` RGB / L / B/R | 85.4/71.5/62.3 ; 73.8 ; 0.73 | **84.7/71.6/63.5 ; 73.8 ; 0.75** | −0.7/+0.1/+1.2 ; 0 ; +0.02 | unchanged; materials agent territory |

### Ridge (`t=2`) and lamp walk preservation

| Metric | v21 ridge | w22 ridge | Δ |
|---|---:|---:|---:|
| GLOBAL L / p10 / B/R / strictTeal% | 37.25 / 18.07 / 1.855 / 9.23% | **34.44 / 16.37 / 1.904 / 5.97%** | −2.81 / −1.70 / +0.049 / −3.26 |
| top-15% sky L / B/R | 35.97 / 1.899 | **27.58 / 2.026** | −8.39 / +0.127 (teal wash removed) |
| `streak@12` / snow% / `clipL` | 3.53 / 0.10% / 0.000 | **3.38 / 0.10% / 0.000** | −0.15 / 0 / 0 |

Lamp walk (`ridge_lamp_walk.png`, `t=4`): p99 **229.71 → 229.71**, `clipL≥250`
**0.305% → 0.305%**, `hi>170` R/B **1.236 → 1.236**, `streak@12`
**5.67 → 5.49**, GLOBAL L 48.60 → 45.70, strictTeal 12.12% → 8.66%
(green wash removed, warm beam and blizzard intact).

## 3. Honest note on `archFog B/R ≥ 1.25`

The v21 `archFog` B/R inversion is **not caused by the aurora**. Isolating
aurora to zero on the exact v21 baseline gives **B/R 0.908**; v21 aurora gave
**0.943** (+0.035); w22 gives **0.950**. The cause is structural ROI overlap
with the oversized cream banner plus w21's warm ground bounce:

| Frame | `archFog` warm px % | warm px RGB | share of ROI red | cool px RGB / B/R |
|---|---:|---|---:|---|
| v21 | **18.73%** | 189.1/139.2/92.9 | **57.5%** | 32.2/40.8/50.5 ; 1.565 |
| w22 | **18.74%** | 189.1/139.1/92.8 | **58.8%** | 30.5/37.2/49.3 ; 1.616 |
| ref1 | **2.37%** | 114.5/77.4/58.1 | **6.8%** | 37.9/45.2/55.0 ; 1.452 |

Reaching B/R 1.25 inside the renderer alone would require either dimming the
cream banner cloth by ~30% (breaking the p2 cloth match 160/122/85 L 127 vs
p2 152/119/88 L 124) or pushing dark arch mist to saturated royal blue
(B/R > 2.5, visually rejected in `w21-world.md` §4). Both violate explicit
preserve constraints, so w22 keeps banners/ground intact, removes the green
wash (`archFog strictTeal 5.55% → 1.15%`), and gains +0.007 B/R. Closing the
remaining gap needs geometry/composition work (smaller banners matching ref1's
2.37% overlap), outside renderer ownership.

## 4. Verification

* **Determinism:** `cand5_court.png` and `cand5_det.png` (two consecutive
  `t=6` renders) identical MD5 `4effcea2b30ed02069e2b066f4c912f1`.
* **GLSL:** all 7 programs (solid, flat, sprite, depth, post, god-ray occ/blur)
  compile and link; all 10 `progPost` uniforms located.
* **Untouched:** God rays, PCF shadow maps, height parallax, mat24 soft snow,
  bloom, split-tone grade, vignette/grain, light/camera/aurora APIs, particle
  geometry and RNG streams, world constants. Ground `y>0.80` receives exactly
  0.00 aurora/coldVoid delta, so the warm pool, radial shadow fan and mat24
  snow are byte-preserved.
