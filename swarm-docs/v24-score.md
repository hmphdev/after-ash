# v24 Integration — Numeric + Visual Score

Shot size 768×432; exact Rec.709 / predicate / CC / streak formulas from `NUMERIC-TARGETS.md`, `NEW-REFS-NUMERIC.md` and `swarm-docs/v23-score.md`. Script `/tmp/opencode/v24_score.py` (adapted verbatim from `v23_score.py`), raw dump `/tmp/opencode/v24_score.txt`, JSON `/tmp/opencode/v24_numeric.json`; `p*` refs exclude the 22 px watermark disc at (736,399); `ref2c`/`ref3c` are y310–1270 bands of `ref2`/`ref3`.

## Merge / build / determinism

- Three `--no-ff` merges into master `2549f65` in order `w12-geometry` (`ed38b0a`), `w12-ridge` (`120b907`), `w12-world` (`bbf940c`) → `b1ec1a4`; zero conflicts, tracked tree clean.
- `cd native && make -j4`: **562,432 bytes**, **17.33 s** wall (`user 52.08 s`), rc 0. Only 3 pre-existing `-Wmisleading-indentation` warnings (`core/image.hpp:23,26` in `set`/`blend`, echoed by including TUs); **no surgical fixes needed**.
- Shots: `shots-out/v24_court_t6.png`, `shots-out/v24_ridge_t2.png`, `shots-out/script24ridge/ridge_lamp_walk.png` (+ `ridge_lamp_walk2.png`), `shots-out/script24hero/hero_close.png`; JPGs `v24_court.jpg`, `v24_ridge_t2.jpg`, `ridge_lamp_walk24.jpg`, `v24_hero_close.jpg` in `/tmp/opencode/`, `swarm-docs/refs/` and `/sdcard/After-Ash/` (`ffmpeg -v error -vf scale=768:-1 -q:v 3`).
- Determinism twin `shots-out/v24_court_t6.png` vs `/tmp/opencode/v24_court_det.png`: **identical MD5 `976096cc5120a12454dd2ebb586f8c94`** (DET=PASS).
- Eye subpixels from the merged `figure.cpp` subpixel harness (identical to branch `ed38b0a`): per-eye sclera L/R `4.83×3.33` / `5.06×3.71 px` (v23 `4.04×2.80` / `4.27×3.12`), both-eye span `12.82×3.88 px`, brow L/R `6.34/6.85 px`, upper/lower lash `5.51/5.97` and `4.28/4.39 px`, catchlight `0.91×0.94 px`; `VISIBLE_FACE` subpixels **eyeWhite 313** (v23 216, +44.9%), **eyeIris 470** (335, +40.3%), **lip 61** (52, +17.3%), **catchlight 17** (13); `hairVsEye=0`, `darkOverEye=0`.

## 1. Global (L / p10 / %<12 / B/R / warm% / cold% / TR quadrant L / p90 / snow%)

| Frame | L | p10 | %<12 | B/R | warm% | cold% | TR L | p90 | snow% |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **v24_court** | **52.2** | **18.2** | **3.75** | **1.07** | **16.24** | **46.11** | **33.5** | **115.6** | **1.77** |
| v23_court | 52.3 | 15.5 | 5.32 | 1.34 | 13.99 | 56.51 | 38.5 | 107.0 | 1.10 |
| ref1 | 43.9 | 15.1 | 5.46 | 1.09 | 10.34 | 35.02 | 29.3 | 82.3 | 0.23 |
| p1 | 59.7 | 24.9 | 0.74 | 1.54 | 0.00 | 83.74 | 58.6 | 107.3 | 0.28 |
| p2 | 60.8 | 32.2 | 0.05 | 1.08 | 12.94 | 59.37 | 55.5 | 99.8 | 0.23 |
| p3 | 62.2 | 30.7 | 0.36 | 1.43 | 0.28 | 78.81 | 49.8 | 101.3 | 0.72 |
| **v24_ridge** | **50.8** | **22.1** | **0.29** | **1.75** | **0.00** | **78.49** | **61.6** | **119.6** | **1.40** |
| v23_ridge | 63.2 | 19.1 | 0.92 | 1.59 | 0.00 | 70.28 | 77.5 | 192.0 | 14.56 |
| ref2c | 53.8 | 17.2 | 2.32 | 1.25 | 0.24 | 30.97 | 83.6 | 117.9 | 5.77 |
| ref3c | 53.3 | 12.2 | 9.40 | 1.32 | 0.27 | 31.14 | 46.8 | 131.9 | 6.27 |
| p5 | 59.5 | 22.5 | 0.06 | 1.74 | 0.02 | 76.93 | 80.8 | 127.1 | 4.44 |
| p7 | 66.5 | 25.7 | 0.00 | 2.21 | 0.00 | 91.41 | 87.8 | 127.2 | 1.84 |
| **v24_lamp** | **44.5** | **16.5** | **2.25** | **1.58** | **0.02** | **63.03** | **33.8** | **74.6** | **1.93** |
| v23_lamp | 58.8 | 18.4 | 2.03 | 1.51 | 0.00 | 72.06 | 49.5 | 99.4 | 3.80 |
| v24_hero | 48.7 | 20.9 | 1.77 | 1.18 | 12.68 | 51.47 | 35.1 | 103.6 | 1.10 |
| v23_hero | 48.7 | 18.6 | 2.64 | 1.64 | 9.25 | 67.53 | 39.3 | 94.4 | 0.85 |

`v24_court` upper-15% sky median L **29.1** (v23 42.4, ref1 25.5, p2 42.3): global B/R **1.34 → 1.07** now matches ref1 1.09 / p2 1.08, and cold% 56.51 → 46.11 heads toward ref1 35.02. `v24_ridge` L 50.8 sits on ref2c/ref3c (53.8/53.3), p90 **192.0 → 119.6** vs p5 127.1 and snow **14.56 → 1.40%** vs p5 4.44% — the over-bright slab is gone, now slightly under-snowed.

## 2. Courtyard feature ROIs

| Frame | warm pool % / radEq / centroid / core RGB ; p99 | banner warm cloth % ; RGB ; L ; R/B | archFog RGB ; L ; B/R | heroBody RGB ; L ; B/R ; dark25/35% | tightFace RGB ; L ; B/R |
|---|---|---|---|---|---|
| **v24_court** | **8.92% / 97.1 / (0.468,0.882) / 152.0/107.6/62.2 ; 216.9** | **10.51% ; 168.5/127.3/90.0 ; 133.3 ; 1.87** | **59.3/59.3/70.2 ; 60.1 ; 1.18** | **88.1/79.0/80.0 ; 81.0 ; 0.91 ; 7.8/20.0** | **23.3/42.3/64.9 ; 39.9 ; 2.79** |
| v23_court | 7.78% / 90.6 / (0.474,0.881) / 154.0/108.8/64.2 ; 217.7 | 8.63% ; 154.1/112.2/78.0 ; 118.6 ; 1.98 | 48.3/47.7/62.6 ; 48.9 ; 1.30 | 75.3/64.4/65.6 ; 66.8 ; 0.87 ; 21.2/32.5 | 26.4/60.7/102.7 ; 56.5 ; 3.89 |
| ref1 | 8.96% / 97.3 / (0.463,0.757) / 180.2/131.7/87.6 ; 210.0 | 0.88% ; 101.0/76.3/59.0 ; 80.3 ; 1.71 | 39.8/46.0/55.1 ; 45.3 ; 1.39 | 91.1/74.9/65.0 ; 77.6 ; 0.71 ; 3.6/13.7 | 20.3/30.6/40.7 ; 29.1 ; 2.01 |
| p2 | 8.59% / 95.0 / (0.508,0.751) / 152.1/100.2/59.9 ; 202.7 | 14.80% ; 152.3/119.2/87.9 ; 124.0 ; 1.73 | 59.1/64.2/69.6 ; 63.5 ; 1.18 | 104.2/84.6/69.9 ; 87.7 ; 0.67 ; 0.7/3.4 | 42.2/58.6/74.1 ; 56.3 ; 1.76 |
| p3 | — | 0.75% ; 109.3/71.0/51.9 ; 77.8 ; 2.10 | 48.3/62.8/75.9 ; 60.7 ; 1.57 | 56.2/64.1/74.0 ; 63.1 ; 1.32 ; 10.7/22.6 | 78.3/67.0/69.8 ; 69.6 ; 0.89 |

Additional: `bannerROI` L 53.5 / RGB 45.1/54.2/71.2 (v23 48.9 / 36.6/49.6/77.2; p2 71.9); warm pool r<120 48.4% (v23 43.9%, p2 57.2%, ref1 66.6%); `archFog` strictTeal 0.58% (ref1 0.60%); `stone_arch` L 30.2 / dark25 25.1% (ref1 26.3 / 56.8%). Banner cloth rose 8.63 → 10.51% with RGB 168/127/90 (p2 152/119/88) and L 133.3 (p2 124.0) — the geometry branch alone predicted 11.40%, lowered ~0.9 pts by the integrated world fog/sky rebalance. `heroBody` brightened +14.3 L and dark35 fell 32.5 → 20.0% (p3 22.6%); canonical face box still samples blue sky (B/R 2.79 vs v23 3.89, p3 0.89).

## 3. Ridge / lamp / hero-close

| Frame | p99 | clip L≥250 % / largest CC | bright>170 % / R/B | streak@12 / @16 | lower band y≥0.72 L / snow% | ice5 RGB ; L ; strictTeal% ; snow% | lamp cone b170 % / R/B / p99 |
|---|---:|---|---|---|---|---|---|
| **v24_ridge** | **182.9** | **0.198 / 96** | **1.18 / 0.864** | **4.22 / 4.55** | **38.5 / 1.26** | **47.3/70.9/86.8 ; 67.0 ; 20.54 ; 3.17** | **2.42 / 0.855 / 228.7** |
| v23_ridge | 218.5 | 0.270 / 86 | 13.92 / 0.777 | 4.55 / 4.43 | 37.9 / 1.51 | 56.6/81.1/98.1 ; 77.1 ; 19.05 ; 17.31 | 24.39 / 0.762 / 239.9 |
| p5 | 206.6 | 0.001 / 2 | 3.33 / 1.078 | 4.34 / 4.25 | 37.2 / 0.00 | 43.2/70.6/83.6 ; 65.7 ; 13.58 ; 7.43 | 12.34 / 1.079 / 232.2 |
| p7 | 179.8 | 0.000 / 0 | 1.93 / 0.768 | 6.51 / 5.55 | 34.2 / 0.00 | 26.1/55.1/72.1 ; 50.2 ; 4.24 ; 0.00 | 1.31 / 0.768 / 175.6 |
| ref2c | 219.3 | 0.179 / 93 | 4.14 / 1.113 | 2.89 / 2.21 | 24.3 / 0.68 | 51.7/63.6/76.3 ; 62.0 ; 9.51 ; 8.75 | 12.06 / 1.147 / 220.4 |
| ref3c | 213.0 | 0.194 / 87 | 4.23 / 1.084 | 2.74 / 2.16 | 28.0 / 0.93 | 55.2/62.8/68.0 ; 61.6 ; 8.71 ; 6.28 | 7.42 / 1.185 / 219.2 |
| **v24_lamp** | **200.5** | **0.070 / 69** | **1.55 / 1.142** | **8.29 / 8.20** | **42.3 / 0.77** | **45.1/64.4/72.5 ; 60.8 ; 26.20 ; 3.24** | **4.27 / 1.206 / 226.0** |
| v23_lamp | 234.4 | 0.560 / 206 | 2.96 / 1.050 | 7.05 / 7.23 | 53.2 / 1.27 | 55.1/76.8/87.0 ; 72.9 ; 27.98 ; 3.89 | 7.20 / 1.074 / 253.6 |
| p6 | 237.6 | 0.004 / 10 | 10.0 / 1.240 | 5.46 / 4.73 | 91.8 / 19.19 | 157.0/149.6/139.7 ; 150.4 ; 4.48 ; 60.10 | 37.51 / 1.238 / 237.6 |
| v24_hero | 181.7 | 0.074 / 73 | 1.47 / 1.414 | 6.27 / 6.75 | 58.2 / 0.73 | 77.3/64.7/62.5 ; 67.2 ; 0.49 ; 2.52 | 3.24 / 1.635 / 223.5 |

Warm-bright CC (`L>150 & R>0.95B`, ≥20 px): `v24_lamp` 1.47% / 2483 px / R/B 1.29 (v23 2.69% / 4396 px / 1.11; p5 3.11% / 9673 px / 1.12); `v24_ridge` 0.24% / 86 px / R/B 1.01. Lamp clipping improved sharply (0.560% / 206 px → **0.070% / 69 px**, cone p99 253.6 → **226.0**) and cone R/B **1.074 → 1.206** vs p5 1.079 / p6 1.238, but overall p99 fell below the 235–240 band and cone b170 coverage dropped to 4.27% (p5 12.34%, p6 37.51%). `v24_hero` (`wait 6; snap hero_close.png`): heroBox RGB 65.0/50.8/56.3 ; L 54.2 ; B/R 0.87 ; dark25 7.7% ; dark35 23.7% (p3 1.42 / 10.7% / 22.6%).

## 4. Visual verdict

**What improved.** `v24_court.jpg`: the three cream banners are ~18% wider and separated, with legible vertical drape folds, rounded torn hems and warmer cream cloth (warm cloth 8.63 → 10.51%, L 118.6 → 133.3), while the blue-grey arch mist remains; the sky/ruins blue overshoot is fixed (global B/R 1.34 → 1.07 vs ref1 1.09, upper-sky median L 42.4 → 29.1 vs ref1 25.5), the fire pool grew to 8.92% / radEq 97.1 (p2 8.59% / 95.0, ref1 8.96% / 97.3), and the heroine's face now reads as a pale V-oval with symmetric dark brows/lashes/irises and white sclera instead of a small orange square (eyeWhite 216 → 313, eyeIris 335 → 470 subpixels). `v24_ridge_t2.jpg`: v23's single bright flat snow slab is replaced by broken snow ledges interleaved with dark rock strata (p90 192.0 → 119.6, snow 14.56 → 1.40%, `ice5` L 77.1 → 67.0 vs p5 65.7); the teal ice cliff and blizzard streak density (4.22 vs p5 4.34) hold. `ridge_lamp_walk24.jpg` / `v24_hero_close.jpg`: headlamp cone R/B 1.206 (p5 1.079, p6 1.238) and snow clipping dropped 0.560% / 206 px → 0.070% / 69 px; hero close shows the warm pool, wider banners and readable eyes with dark35 23.7% against p3's 22.6%.

**What still misses.** On `v24_ridge_t2.jpg` / `ridge_lamp_walk24.jpg` the broken snow patches read as a regular high-contrast checkerboard / camo of angular rhomboids on the wall rather than p5's continuous swept snow shelf with organic dark rock outcrops; snow% 1.40 is below p5 4.44 / ref2c 5.77 / ref3c 6.27 and TR quadrant L 61.6 vs p5 80.8 / ref2c 83.6, while `ice5` strictTeal 20.54% is above p5 13.58%. The headlamp beam is still a small warm triangle on the snow, not p6's sweeping volumetric burst (cone b170 4.27% vs p5 12.34% / p6 37.51%; warm-bright CC 2483 px vs p5 9673 px) and `streak@12` rose to 8.29 (p5 4.34, p6 5.46) with oversized snow dashes. In `v24_court.jpg` the banners still resemble vertical wooden strips rather than p2's softly draped cloth (10.51% vs 14.80%), the fire up-light centroid remains low at y=0.882 with r<120 48.4% (p2 0.751 / 57.2%, ref1 0.757 / 66.6%), the ruins read flatter/brighter (`archFog` L 60.1 vs ref1 45.3, B/R 1.18 vs 1.39), and the heroine's coat is lighter than ref1/p3 (`heroBody` B/R 0.91 vs p3 1.32); one thick white snow dash again crosses the fire in `v24_hero_close.jpg`.

## 5. Top 5 remaining gaps

1. **Lamp burst too narrow / dim after highlight compression**: `v24_lamp` cone b170 4.27% / R/B 1.206 / p99 226.0 and warm-bright CC 2483 px vs p5 12.34% / 1.079 / 232.2 / 9673 px and p6 37.51% / 1.238 / 237.6; overall p99 200.5 fell below the 235–240 band even though clipping improved to 0.070% / 69 px (p5 2 px). Needs a wider, softer volumetric beam with display-referred highlight roll-off so peak stays ~235–240 with <20 px clipped.
2. **Ridge snow patchwork / under-snowed wall**: regular dark/light angular checkerboard instead of p5's organic snow shelf; snow% 1.40 (p5 4.44, ref2c 5.77, ref3c 6.27), TR L 61.6 (p5 80.8, ref2c 83.6), `ice5` strictTeal 20.54% (p5 13.58%) and ridge clip 0.198% / 96 px still above the <20 px target (p5 2 px). Needs fewer, larger connected snow shelf strips with irregular dark rock ribs and softer snow/moon exposure.
3. **Courtyard banner drape + fire up-light**: banner warm cloth 10.51% (p2 14.80%), `bannerROI` L 53.5 (p2 71.9), cloth pleats still read as vertical strips; warm pool centroid (0.468,0.882) and r<120 48.4% vs p2 (0.508,0.751) / 57.2% and ref1 (0.463,0.757) / 66.6% — fire needs to cast higher/wider warm bounce up the banners, ruins and hero.
4. **Ruins tonal depth + heroine shading**: `archFog` L 60.1 / B/R 1.18 vs ref1 45.3 / 1.39 and p3 60.7 / 1.57; `heroBody` L 81.0 / B/R 0.91 / dark35 20.0% vs ref1 77.6 / 0.71 / 13.7% and p3 63.1 / 1.32 / 22.6%; canonical face box still samples blue sky (B/R 2.79 vs p3 0.89), so face/eye contrast at gameplay distance needs cooler rim and darker coat facets without lifting the ruins' dark25 (17.8% vs ref1 16.7%).
5. **Snow dash artifact / streak ceiling**: `v24_lamp` streak@12 8.29/100px exceeds the 7.5 ceiling (p5 4.34, p6 5.46, ref2c 2.89) with oversized bright slashes; a thick white dash crosses the brazier in `v24_hero_close.jpg`. Cap dash length/brightness and keep particle density at p5's streak rate.
