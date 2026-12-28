# v23 Integration — Numeric + Visual Score

Shot size 768×432; exact Rec.709 / predicate / CC / streak formulas from `NUMERIC-TARGETS.md`, `NEW-REFS-NUMERIC.md` and `swarm-docs/v22-score.md`. Script `/tmp/opencode/v23_score.py` (adapted verbatim from `/tmp/opencode/v22_score.py`), raw dump `/tmp/opencode/v23_score.txt`, JSON `/tmp/opencode/v23_numeric.json`; `p*` refs exclude the 22 px watermark disc at (736,399); `ref2c`/`ref3c` are y310–1270 bands of `ref2`/`ref3`.

## Merge / build / determinism

- Four `--no-ff` merges into master `73d362c` in order `w12-geometry` (`f7a9a6c`), `w12-ridge` (`770bc17`), `w12-render` (`5c5a1f4`), `w12-world` (`370462d`) → `b5899a8`; zero conflicts.
- `cd native && make clean && make -j4`: **562,504 bytes**, **35.87 s** wall, rc 0. Only 3 pre-existing warnings (`core/image.hpp:23,26 -Wmisleading-indentation`, `main.cpp:32 unused parseVec`); no surgical fixes needed.
- Shots: `shots-out/v23_court_t6.png`, `shots-out/v23_ridge_t2.png`, `shots-out/script23ridge/ridge_lamp_walk.png` (+ `ridge_lamp_walk2.png`), `shots-out/script23hero/hero_close.png`; JPGs `v23_court.jpg`, `v23_ridge_t2.jpg`, `ridge_lamp_walk23.jpg`, `v23_hero_close.jpg` in `swarm-docs/refs/` and `/sdcard/After-Ash/` (`ffmpeg -v error -vf scale=768:-1 -q:v 3`).
- Determinism twin `shots-out/v23_court_t6.png` vs `/tmp/opencode/v23_court_det.png`: **identical MD5 `dd1ba0cfc1cd2a76e98e3f090b53d1f4`** (DET=PASS).

## 1. Global (L mean / p10 / %<12 / B/R / warm% / cold%)

| Frame | L | p10 | p90 | %<12 | B/R | warm% | cold% | strictTeal% | snow% |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **v23_court** | **52.3** | **15.5** | **107.0** | **5.32** | **1.34** | **13.99** | **56.51** | 0.48 | 1.10 |
| v22_court | 53.1 | 17.2 | 111.8 | 4.04 | 1.08 | 15.53 | 48.16 | 1.16 | 1.01 |
| ref1 | 43.9 | 15.1 | 82.3 | 5.46 | 1.09 | 10.34 | 35.02 | 0.17 | 0.23 |
| p1 | 59.7 | 24.9 | 107.3 | 0.74 | 1.54 | 0.00 | 83.74 | 3.27 | 0.28 |
| p2 | 60.8 | 32.2 | 99.8 | 0.05 | 1.08 | 12.94 | 59.37 | 3.41 | 0.23 |
| p3 | 62.2 | 30.7 | 101.3 | 0.36 | 1.43 | 0.28 | 78.81 | 4.30 | 0.72 |
| **v23_ridge** | **63.2** | **19.1** | **192.0** | **0.92** | **1.59** | **0.00** | **70.28** | 5.71 | 14.56 |
| v22_ridge | 34.4 | 16.4 | 60.3 | 1.87 | 1.90 | 0.00 | 57.37 | 5.97 | 0.10 |
| ref2c | 53.8 | 17.2 | 117.9 | 2.32 | 1.25 | 0.24 | 30.97 | 1.78 | 5.77 |
| ref3c | 53.3 | 12.2 | 131.9 | 9.40 | 1.32 | 0.27 | 31.14 | 2.99 | 6.27 |
| p5 | 59.5 | 22.5 | 127.1 | 0.06 | 1.74 | 0.02 | 76.93 | 4.72 | 4.44 |
| p7 | 66.5 | 25.7 | 127.2 | 0.00 | 2.21 | 0.00 | 91.41 | 16.72 | 1.84 |
| **v23_lamp** | **58.8** | **18.4** | **99.4** | **2.03** | **1.51** | **0.00** | **72.06** | 11.18 | 3.80 |
| v22_lamp | 45.7 | 15.3 | 90.9 | 3.50 | 1.52 | 0.24 | 53.90 | 8.66 | 1.95 |
| v23_hero | 48.7 | 18.6 | 94.4 | 2.64 | 1.64 | 9.25 | 67.53 | 0.42 | 0.85 |

v23_court upper-15% sky RGB 19.7/47.1/82.8 ; L 43.8 ; B/R 4.20 ; median L 42.4 (v22 41.2, p2 42.3) — bluer than ref1 (25.5) and p2 (42.3 L), slightly above the 38–42 band. v23_ridge L 63.2 now sits between ref2c/ref3c (53.8/53.3) and p5/p7 (59.5/66.5), but p90 192 and snow 14.56% overshoot p5's 127.1 / 4.44%: the connected mountain wall plus lifted snow/moon tint stack super-linearly.

## 2. Courtyard feature ROIs

| Frame | warm pool % / radEq / centroid / core RGB ; p99 | banner warm cloth % ; RGB ; L ; R/B | archFog RGB ; L ; B/R ; strict% | heroBody RGB ; L ; B/R ; dark25/35% | tightFace RGB ; L ; B/R |
|---|---|---|---|---|---|
| **v23_court** | **7.78% / 90.6 / (0.474,0.881) / 154.0/108.8/64.2 ; 217.7** | **8.63% ; 154.1/112.2/78.0 ; 118.6 ; 1.98** | **48.3/47.7/62.6 ; 48.9 ; 1.30 ; 0.19** | **75.3/64.4/65.6 ; 66.8 ; 0.87 ; 21.2/32.5** | **72.8/65.8/76.1 ; 68.0 ; 1.05** |
| v22_court | 8.03% / 92.1 / (0.474,0.880) / 153.5/108.6/63.5 ; 217.4 | 11.04% ; 160.2/121.7/85.0 ; 127.3 ; 1.89 | 60.5/56.4/57.5 ; 57.4 ; 0.95 ; 1.15 | 75.8/64.3/57.6 ; 66.3 ; 0.76 ; 20.5/34.4 | 84.7/71.6/63.5 ; 73.8 ; 0.75 |
| ref1 | 8.96% / 97.3 / (0.463,0.757) / 180.2/131.7/87.6 ; 210.0 | 0.88% ; 101.0/76.3/59.0 ; 80.3 ; 1.71 | 39.8/46.0/55.1 ; 45.3 ; 1.39 ; 0.60 | 91.1/74.9/65.0 ; 77.6 ; 0.71 ; 3.6/13.7 | 20.3/30.6/40.7 ; 29.1 ; 2.01 |
| p2 | 8.59% / 95.0 / (0.508,0.751) / 152.1/100.2/59.9 ; 202.7 | 14.80% ; 152.3/119.2/87.9 ; 124.0 ; 1.73 | 59.1/64.2/69.6 ; 63.5 ; 1.18 ; 7.51 | 104.2/84.6/69.9 ; 87.7 ; 0.67 ; 0.7/3.4 | 42.2/58.6/74.1 ; 56.3 ; 1.76 |
| p3 | — | 0.75% ; 109.3/71.0/51.9 ; 77.8 ; 2.10 | 48.3/62.8/75.9 ; 60.7 ; 1.57 ; 4.12 | 56.2/64.1/74.0 ; 63.1 ; 1.32 ; 10.7/22.6 | 78.3/67.0/69.8 ; 69.6 ; 0.89 |

Additional courtyard specifics: `bannerROI` L 48.9 / RGB 36.6/49.6/77.2 (v22 49.1 / 40.4/50.5/61.7; p2 71.9); warm pool r<120 43.9% (v22 44.7%, p2 57.2%, ref1 66.6%); `coatTorso` `(445:485,225:290)` RGB 64.8/60.1/77.5 ; L 62.4 ; B/R 1.20 ; dark35 16.4% (v22 51.6/42.6/45.2 ; 44.7 ; 0.88 ; 33.3%; p3 1.48 / dark35 9.0%); canonical face `(0.46,.12)-(.55,.22)` RGB 26.4/60.7/102.7 ; L 56.5 ; B/R 3.89 (still samples blue sky, not the face); lower-half snow-in-crevice 1.19% (v22 1.15%). `archFog` B/R **0.95 → 1.30** (ref1 1.39, p3 1.57) is the largest hue win this round, with strictTeal down to 0.19% (ref1 0.60%). Banner warm-cloth coverage dropped 11.04% → 8.63% (p2 14.80%) because the mat8 cloth tint, dimmer warm predicate and bluer arch void stack; cloth colour 154/112/78 (p2 152/119/88) is close. Face cool rim stacks slightly past p3's 0.89 to 1.05 (v22 0.75), while coat torso B/R rises 0.88 → 1.20 toward p3 1.48.

## 3. Ridge / lamp / hero-close

| Frame | p99 | clip L≥250 % / largest CC | bright>170 % / R/B | streak@12 / @16 | lower band y≥0.72 L / snow% | ice5 RGB ; L ; strictTeal% ; snow% | lamp cone b170 % / R/B / p99 |
|---|---:|---|---|---|---|---|---|
| **v23_ridge** | **218.5** | **0.270 / 86** | **13.92 / 0.777** | **4.55 / 4.43** | **37.9 / 1.51** | **56.6/81.1/98.1 ; 77.1 ; 19.05 ; 17.31** | 24.39 / 0.762 / 239.9 |
| v22_ridge | 115.0 | 0.000 / 0 | 0.06 / 0.718 | 3.38 / 3.32 | 36.6 / 0.08 | 34.1/55.4/68.0 ; 51.8 ; 21.15 ; 0.18 | 0.16 / 0.686 / 123.0 |
| p5 | 206.6 | 0.001 / 2 | 3.33 / 1.078 | 4.34 / 4.25 | 37.2 / 0.00 | 43.2/70.6/83.6 ; 65.7 ; 13.58 ; 7.43 | 12.34 / 1.079 / 232.2 |
| p7 | 179.8 | 0.000 / 0 | 1.93 / 0.768 | 6.51 / 5.55 | 34.2 / 0.00 | 26.1/55.1/72.1 ; 50.2 ; 4.24 ; 0.00 | 1.31 / 0.768 / 175.6 |
| **v23_lamp** | **234.4** | **0.560 / 206** | **2.96 / 1.050** | **7.05 / 7.23** | **53.2 / 1.27** | **55.1/76.8/87.0 ; 72.9 ; 27.98 ; 3.89** | **7.20 / 1.074 / 253.6** |
| v22_lamp | 229.7 | 0.305 / 353 | 1.82 / 1.236 | 5.49 / 5.76 | 50.5 / 0.25 | 63.5/84.6/92.1 ; 80.7 ; 26.82 ; 6.17 | 6.48 / 1.262 / 250.7 |
| p6 | 237.6 | 0.004 / 10 | 10.0 / 1.240 | 5.46 / 4.73 | 91.8 / 19.19 | 157.0/149.6/139.7 ; 150.4 ; 4.48 ; 60.10 | 37.51 / 1.238 / 237.6 |
| ref2c | 219.3 | 0.179 / 93 | 4.14 / 1.113 | 2.89 / 2.21 | 24.3 / 0.68 | 51.7/63.6/76.3 ; 62.0 ; 9.51 ; 8.75 | 12.06 / 1.147 / 220.4 |
| ref3c | 213.0 | 0.194 / 87 | 4.23 / 1.084 | 2.74 / 2.16 | 28.0 / 0.93 | 55.2/62.8/68.0 ; 61.6 ; 8.71 ; 6.28 | 7.42 / 1.185 / 219.2 |
| v23_hero | 174.8 | 0.063 / 78 | 1.15 / 1.295 | 6.72 / 6.84 | 59.2 / 0.77 | 72.4/58.9/66.6 ; 62.3 ; 0.10 ; 2.14 | 2.44 / 1.657 / 218.0 |

Warm-bright CC (`L>150 & R>0.95B`, ≥20 px): v23_lamp 2.69% / 4396 px / R/B 1.11 vs v22_lamp 1.79% / 5152 px / 1.26 and p5 3.11% / 9673 px / 1.12; v23_ridge 0.30% / 78 px / R/B 1.00. Ridge `ice7` strictTeal 4.98% (v22 4.68%, p5 7.05%); lamp `ice7` 8.47% (v22 7.45%, p5 7.05%). Lamp overall p99 234.4 now hits the 235–240 target band, but clipping rose to 0.560% / largest CC 206 px (v22 353 px; p5 2 px, p6 10 px), and cone p99 253.6 still exceeds ~238. Ridge `streak@12` 4.55 matches p5 4.34; lamp `streak@12` 7.05 is just under the 7.5 ceiling (p6 5.46). `v23_hero` (`wait 6; snap hero_close.png`) is the same courtyard camera at t=6 with a different particle frame: heroBox RGB 64.4/52.2/67.5 ; L 55.9 ; B/R 1.05 ; dark25 9.4% ; dark35 23.2% (p3 1.42 / 10.7% / 22.6%).

## 4. Visual verdict

**What improved.** `v23_court.jpg`: the 3 banners now hang in deep vertical drape folds with irregular rounded hems and no dark circular sigil rings; cold snow slivers catch in flagstone seams; arch openings have a genuine blue-violet mist depth (`archFog` B/R 1.30, matching ref1's 1.39), dark-sky snow dashes read clearly, and the heroine's charcoal coat and face pick up a cool slate-blue moon rim (`coatTorso` B/R 1.20, `tightFace` 1.05) while the fire pool (7.78% / radEq 90.6 / p99 217.7) and warm fire edge stay intact. `v23_ridge_t2.jpg` / `ridge_lamp_walk23.jpg`: the 4–6 floating snow-capped crags are gone, replaced by a connected dark rock mountain wall with stepped faces and broad snow shelves climbing off the top/right frame; the walkable snow ledge is now 1.06 m wide; the dark navy abyss and teal ice cliff survive with blizzard streaks at p5 density (4.55/100px), and the headlamp beam warms the cone (R/B 1.074 vs p5 1.079). `v23_hero_close.jpg` shows the cool-rim coat and red scarf clearly with dark35 23.2% against p3's 22.6%.

**What still misses.** On `v23_ridge_t2.jpg` the connected snow wall is a single, very bright, hard-edged polygonal slab occupying the right half (p90 192, snow 14.56%, clipped L≥250 0.270% / 86 px vs p5 127.1 / 4.44% / 2 px); p5's mountain has broken dark rock ribs interleaved with snow rather than one flat bright sheet, and `ice5` is brighter/less teal than p5 (L 77.1 vs 65.7, B/R 1.73 vs 1.94, snow 17.31% vs 7.43%). The lamp frame's cone is narrower and dimmer than p6's sweeping warm burst (cone-ROI b170 7.20% vs 37.51%), its snow still clips (0.560% / 206 px, cone p99 253.6), and its lower band is too bright (L 53.2 vs p5/p7 34–37). In `v23_court.jpg` banner warm-cloth coverage fell to 8.63% (p2 14.80%) with the pleats reading somewhat like vertical wooden strips; the blue arch/sky lift is stronger than ref1's muted grey-blue (global B/R 1.34 vs 1.09; upper sky B/R 4.20), the warm pool centroid remains low (0.881 vs p2 0.751 / ref1 0.757), and one thick white snow dash crosses the fire in `v23_hero_close.jpg`.

## 5. Top 5 remaining gaps

1. **Ridge snow wall over-bright / under-articulated**: `v23_ridge` p90 192.0, snow 14.56%, clip 0.270% / 86 px and `ice5` L 77.1 / strictTeal 19.05% / snow 17.31% vs p5 127.1 / 4.44% / 0.001% / 2 px and 65.7 / 13.58% / 7.43%. Needs smaller/darker mat-4 snow shelves, more dark mat-3 rock windows across the wall, and reduced ridge snow/moon exposure so the snow reads as broken ledges rather than one bright slab.
2. **Lamp clipping + cone shape**: `v23_lamp` clip L≥250 0.560% / largest CC 206 px and cone p99 253.6 vs target <20 px and ~238 (p6 10 px / 237.6); cone bright170 7.20% / R/B 1.074 vs p6 37.51% / 1.24, warm-bright CC 4396 px vs p5 9673 px. Needs display-referred highlight compression plus a wider, softer warm beam (and lower lamp lower-band L 53.2 vs 34–37).
3. **Courtyard arch/sky blue overshoot vs warm-cloth shortfall**: `archFog` B/R 1.30 is close to ref1 1.39, but global B/R 1.34 (ref1 1.09), upper-sky B/R 4.20 and `bannerROI` RGB 36.6/49.6/77.2 are too blue; simultaneously banner warm-cloth coverage fell 11.04% → 8.63% (p2 14.80%). Need a slightly less saturated fog blue and a warmer/brighter mat8 cloth so the cream banners read as p2's 14.8% coverage with R/B 1.73.
4. **Warm pool up-light / centroid**: 7.78% / radEq 90.6 / core p99 217.7 match p2 (8.59% / 95.0 / 202.7), but centroid (0.474,0.881) and r<120 43.9% remain far below p2 (0.508,0.751 / 57.2%) and ref1 (0.463,0.757 / 66.6%); banner ROI L 48.9 vs p2 71.9.
5. **Heroine figure scale / face sampling / dark dash artifact**: `heroBody` B/R 0.87, dark35 32.5% and `coatTorso` B/R 1.20, L 62.4 still short of p3's 1.32 / 22.6% / 1.48 / 78.2; `tightFace` B/R 1.05 is slightly over-cool vs p3 0.89 while the canonical face box still samples blue sky; occasional oversized courtyard snow dashes cross the fire in `v23_hero_close.jpg`.
