# w21-render — Ground-only warm fire bounce + visible upper-sky aurora

Branch `w12-render` @ `/tmp/opencode/wt/w12-render`, merged `master 36590f2`
(`git merge --no-ff 36590f2`, zero conflicts). Owned/changed files: **only**
`native/src/render/renderer.cpp` (+35 / -14) and
`native/src/render/renderer.hpp` (+2 / -1). Commit `w21 render ground warm bounce + aurora`.

Compile-check:
`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/render/renderer.cpp -o /tmp/opencode/w21_render.o`
→ exit 0, `106960` bytes; only the 2 pre-existing `-Wmisleading-indentation`
warnings in `core/image.hpp`. All **7** GLSL programs still compile and link
on surfaceless EGL (`/tmp/opencode/w18_glsl_check.py`). Test binary built
outside the worktree: `/tmp/opencode/w21_afterash` (linking
`/tmp/opencode/w21_render.o` with the merged `36590f2` object cache in
`/tmp/opencode/w21_base`).

## 1. Root cause and exact changes

### 1a. Ground/upward-normal-only warm fire bounce (`kSolidFS`, point loop, slot 0)

v20 reduced the albedo-independent fire in-scatter to
`mix(0.008 * vis * albW, 0.025, max(fireHazeUp, fireHazePool))`; that kept
charcoal cloth dark but collapsed the warm CC to 3.52% / radEq 61.0 px
(v19 11.59% / 110.6 px; p2 8.59% / 95.0; ref1 8.96% / 97.3). The lost pool
lives on upward ground/rock/timber (`N.y ≈ 1`), so a normal-gated bounce
restores it without touching vertical cloth (`N.y ≈ 0`).

Added immediately after the fire `directLight(...)` call:

```glsl
if(i == 0)
  col += uPointColor[i] * att * albedo * max(dot(N, Lp/d), 0.0)
       * vis * 2.0 * smoothstep(0.55, 0.92, N.y);
```

and in the v20 in-scatter block:

```glsl
float fireGroundUp = smoothstep(0.55, 0.92, N.y);
float fireWidePool = 1.0 - smoothstep(1.55, 4.20, d);
if(i == 0)
  col += uPointColor[i] * att
       * (mix(0.008 * vis * mix(0.35, 1.0, fireHazeAlb),
              0.018, max(fireHazeUp, fireHazePool))
          + 0.020 * fireGroundUp * fireWidePool);
```

* `groundUp = smoothstep(0.55, 0.92, N.y)` is exactly 0 on vertical charcoal
  coat, skin and upright banner cloth; the v20 `0.008 * vis * albW` upright
  term is unchanged, so the charcoal fire-haze fix is preserved.
* Both new terms reuse the fire shadow-map visibility `vis` and `max(dot(N,L),0)`,
  so the timber/brazier radial shadow fan stays sharp (verified in zoom crop).
* Near-pool base trimmed `0.025 → 0.018` to keep the fire core from
  brightening while the wider `1.55..4.20 m` falloff spreads warm light
  outward onto the surrounding ground and sloping timbers.

### 1b. Upper-dark-sky aurora gate + strength (`kPostFS`, `drawPost`)

`skyClearColor = {0.024,0.035,0.052}` lifted courtyard sky to display
lum ~0.16, above the v17 `skyGate = 1 - smoothstep(0.135,0.18,skyLum)` cutoff
(0 at ≥0.18), killing the aurora. Exact changes:

```glsl
/* auroraCurtain violet upper fringe */
vec3(0.18, 0.12, 0.45) * (0.105 * fringe);   /* was 0.070 */

/* drawPost */
float skyGate = (1.0 - smoothstep(0.30, 0.44, skyLum))
              * smoothstep(0.64, 0.84, vUv.y);
col += auroraCurtain(vUv, aurTime)
     * (1.8 * clamp(uAurora, 0.0, 1.25) * skyGate);
```

`renderer.hpp` doc comment updated to match the new gate. World constants
(`fogColor`, `setSkyClearColor`, fire intensity/range, exposure, `setAurora(0.75f)`,
God rays, bloom, vignette/grain) are untouched; all shader APIs and struct
layouts are unchanged.

## 2. Exact before → after on `afterash shot ... 6 768 432`

Before = worktree at merged `36590f2`, after = same tree with w21 renderer;
PNG renders scored with `/tmp/opencode/w21_score.py` (v20_score.py formulas,
Rec.709 Luma; `warm=(R>G*1.15)&(G>B*1.2)&(R>60)`). Note PNG vs v20's JPEG
differs by ≤0.15 on warm CC / radEq (before PNG 3.52% / 61.0 vs v20_court.jpg
3.65% / 62.1; archFog RGB identical 47.4/45.8/49.4, L 46.4, B/R 1.042).

| Metric | Before (`36590f2`) | After (w21) | Delta | Target |
|---|---:|---:|---:|---|
| **Warm CC pct** | 3.52% | **8.08%** | **+4.56** | p2 8.59 / ref1 8.96 |
| **Warm radEq px** | 61.0 | **92.4** | **+31.4** | p2 95.0 / ref1 97.3 |
| **Warm centroid** | (.466,.876) | **(.474,.881)** | (+.008,+.005) | p2 (.508,.751), ref1 (.463,.757) |
| r<60/90/120/150 warm% | 69.2/53.9/39.9/34.4 | **70.1/57.5/45.2/39.3** | +0.9/+3.6/+5.3/+4.9 | p2 72/70/57/48 |
| **Fire core RGB / L / p99** | 160.2/110.6/56.8 ; 117.3 ; 213.6 | **153.4/108.6/63.4 ; 114.9 ; 217.1** | -6.8/-2.0/+6.6 ; -2.4 ; +3.5 | p2 152/100/60 ; 108 ; 203 |
| **archFog RGB / L / B/R** | 47.4/45.8/49.4 ; 46.4 ; 1.042 | **47.7/47.4/51.0 ; 47.7 ; 1.069** | +0.3/+1.6/+1.6 ; +1.3 ; +0.027 | ref1 39.8/46/55.1 ; 45.3 ; 1.39 |
| archFog strictTeal% (PNG) | 3.11% (JPEG v20 0.93%) | **5.80%** | +2.69 | p1 9.55 / ref1 0.60 |
| **heroBody RGB / L / B/R** | 62.9/54.1/50.3 ; 55.7 ; 0.799 | **64.1/56.9/53.2 ; 58.2 ; 0.831** | +1.2/+2.8/+2.9 ; +2.5 ; +0.032 | p3 56/64/74 ; 63.1 ; 1.32 |
| heroBody dark25 / dark35% | 23.7 / 37.3 | **24.1 / 37.8** | +0.4 / +0.5 | p3 10.7 / 22.6 |
| **GLOBAL L / p10 / %<12** | 48.72 / 17.7 / 3.64% | **53.15 / 17.6 / 3.79%** | +4.43 / -0.1 / +0.15 | ref1 43.9, p1–p3 ~60 |
| GLOBAL R/G/B / B/R | 50.4/48.0/51.3 ; 1.016 | **53.4/52.8/55.6 ; 1.041** | +3.0/+4.8/+4.3 ; +0.025 | ~1.1–1.4 |
| GLOBAL warm% / cold% / strict% | 11.29 / 48.29 / 3.75 | **12.66 / 48.20 / 8.63** | +1.37 / -0.09 / +4.88 | strict 2–5 |
| GLOBAL %>250(any) / %>250L / hi>170 R/B | 0.487 / 0.047 / 1.460 | **0.593 / 0.065 / 1.499** | +0.106 / +0.018 / +0.039 | protected |
| **top15 sky RGB / L / B/R** | 34.1/42.6/54.1 ; 41.6 ; 1.589 | **39.1/54.2/65.5 ; 51.8 ; 1.675** | +5.0/+11.6/+11.4 ; +10.2 ; +0.086 | dark upper sky |
| `face(.46,.12)-(.55,.22)` sky-ROI | 44.2/54.6/68.2 ; B/R 1.545 | 50.7/79.8/95.1 ; B/R 1.874 | +6.5/+25.2/+26.9 | see note below |

### Aurora visibility (aurora ON vs `setAurora(0)` on the w21 shader)

| ROI | mean ΔL | p99 ΔL | px ΔL>2 / >8 |
|---|---:|---:|---:|
| upper dark sky y<0.15 (vUv.y>0.85) | **+10.14** | **+32.91** | 78.8% / 59.9% |
| arch-opening left `(.12,.18)-(.38,.58)` | +2.68 | +32.31 | 27.0% / 16.0% |
| arch-opening right `(.50,.25)-(.70,.60)` | +0.76 | +30.87 | 15.4% / 5.6% |
| upper mid band y 0.55–0.78 | -0.4 (grain only) | +2.0 | 1.0% / 0.5% |
| ground y>0.80 | **0 (exact, `vUv.y<0.64` gate)** | — | — |

Baseline v17 gate on the same upper sky gave only mean ΔL **+0.04** / p99 +14.07
(2.6% px>2) — aurora was effectively invisible. Visually the final frame shows
soft cold teal/violet vertical folds in the upper dark sky, with the blue-grey
arch mist and snow kept clean.

### Honest notes on hero face / body (item 3)

* The `face (.46,.12)-(.55,.22)` box from `v20-score.md` lands on **upper sky**
  in the engine framing (above the heroine), which is why its B/R rose with the
  aurora. The actual heroine face crop `px(450:478, 190:220)` is warm fire-lit
  and **unchanged** by this round: `123.3/76.1/55.1`, B/R 0.45 (already warmer
  than p3's 78/67/70, B/R 0.89), so no extra fire diffuse was added to skin.
* `heroBody` B/R moved 0.799 → 0.831 (dark35 37.3 → 37.8%), preserving the
  charcoal coat rather than re-oranging it; reaching p3's B/R 1.32 / dark35
  22.6% needs figure/lighting-side work, not a warmer fire bounce.

## 3. Verification / preserved features

* **Determinism:** two consecutive courtyard `t=6` renders SHA-256 identical
  (`d1a21481712493c43d673491cf95e49e5457647b8b61453725a546f050727c00`).
  No new RNG/time sources.
* **GLSL:** all 7 programs compile and link on surfaceless EGL.
* **God rays, PCF shadow maps, height parallax, mat24 soft snow, bloom,
  split-tone, vignette/grain:** shader blocks and C++ APIs untouched. The
  god-ray on/off diagnostic in this headless environment gives ΔL 0.0 (same
  as baseline), i.e. code path byte-preserved; the radial fire shadow fan
  remains crisp in both full frame and zoom crop.
* **Ridge (`t=2`):** no geometry/lighting change (fire slot 0 intensity is 0),
  but the aurora gate intentionally brightens the dark upper sky slightly:
  L 27.13 → 27.85 (+0.72), p10 12.2 → 12.4, %<12 8.97 → 8.42, B/R 1.910 →
  1.951, strictTeal 8.15 → 8.42, top15 L 17.0 → 20.0 (+3.0), hi>170 R/B
  0.738 and snow 1.32% unchanged. Not byte-identical to v20 for that deliberate
  aurora reason only.
