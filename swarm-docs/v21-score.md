# v21 Integration — Numeric + Visual Score

Shot size 768×432. Formulas from `NUMERIC-TARGETS.md` / `NEW-REFS-NUMERIC.md` / `v20-score.md`; script `/tmp/opencode/v21_score.py`, raw table `/tmp/opencode/v21_score.txt`, JSON `/tmp/opencode/v21_numeric.json`. `p*` refs exclude the 22 px watermark disc at (736,399); `ref2c`/`ref3c` are the y310–1270 gameplay bands of `ref2`/`ref3`.

## Merge + build
Master `/root/After-Ash` at `0f89710` with all round-21 code merged (build verified earlier). `cd native && make -j1`: **0.111 s**, `Nothing to be done for 'all'`, **0 new warnings**, binary `native/afterash` **562120 B**. No surgical fixes needed.

## Global stats

| Frame | L mean | med | p10 | p90 | %<12 | %>250L | R | G | B | B/R | warm% | cold% | strictTeal% | snow% | hi>170 R/B |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **v21_court** | **56.4** | 46.3 | 17.9 | 111.9 | 3.52 | 0.094 | 54.7 | 56.6 | 59.0 | 1.08 | 15.53 | 48.09 | 9.30 | 1.01 | 1.64 |
| v20_court | 48.7 | 41.6 | 18.1 | 94.2 | 3.10 | 0.041 | 50.5 | 48.0 | 51.3 | 1.02 | 11.41 | 48.33 | 0.87 | 0.80 | 1.46 |
| ref1 | 43.9 | 35.1 | 15.1 | 82.3 | 5.46 | 0.002 | 43.5 | 43.6 | 47.4 | 1.09 | 10.34 | 35.02 | 0.17 | 0.23 | 1.82 |
| p1 | 59.7 | 52.7 | 24.9 | 107.3 | 0.74 | 0.000 | 48.7 | 61.4 | 75.1 | 1.54 | 0.00 | 83.74 | 3.27 | 0.28 | 0.76 |
| p2 | 60.8 | 52.7 | 32.2 | 99.8 | 0.05 | 0.000 | 59.1 | 61.0 | 63.8 | 1.08 | 12.94 | 59.37 | 3.41 | 0.23 | 2.06 |
| p3 | 62.2 | 57.2 | 30.7 | 101.3 | 0.36 | 0.000 | 52.6 | 63.8 | 75.0 | 1.43 | 0.28 | 78.81 | 4.30 | 0.72 | 1.18 |
| **v21_ridge** | **37.2** | 33.2 | 18.1 | 61.9 | 1.09 | 0.000 | 26.9 | 39.0 | 50.0 | 1.86 | 0.00 | 60.76 | 9.23 | 0.10 | 0.72 |
| v20_ridge | 27.1 | 18.1 | 13.2 | 53.4 | 4.14 | 0.000 | 18.7 | 28.8 | 35.4 | 1.90 | 0.01 | 18.55 | 9.55 | 1.32 | 0.74 |
| ref2c | 53.8 | 37.1 | 17.2 | 117.9 | 2.32 | 0.177 | 49.8 | 54.2 | 62.1 | 1.25 | 0.24 | 30.97 | 1.78 | 5.77 | 1.11 |
| ref3c | 53.3 | 26.6 | 12.2 | 131.9 | 9.40 | 0.194 | 47.0 | 54.3 | 62.2 | 1.32 | 0.27 | 31.14 | 2.99 | 6.27 | 1.08 |
| p5 | 59.5 | 43.5 | 22.5 | 127.1 | 0.06 | 0.001 | 43.9 | 62.4 | 76.6 | 1.74 | 0.02 | 76.93 | 4.72 | 4.44 | 1.08 |
| p7 | 66.5 | 52.9 | 25.7 | 127.2 | 0.00 | 0.000 | 40.3 | 72.0 | 89.1 | 2.21 | 0.00 | 91.41 | 16.72 | 1.84 | 0.77 |
| **v21_lamp** | **48.6** | 38.1 | 17.0 | 91.7 | 2.03 | 0.305 | 39.1 | 50.4 | 59.2 | 1.51 | 0.23 | 57.30 | 12.12 | 1.95 | 1.24 |
| v20_lamp | 42.6 | 19.9 | 13.7 | 99.1 | 3.43 | 0.156 | 32.5 | 44.7 | 52.0 | 1.60 | 0.11 | 28.49 | 13.30 | 6.35 | 0.84 |
| **v21_hero** | **53.1** | 43.8 | 22.6 | 98.8 | 1.37 | 0.095 | 49.1 | 53.7 | 59.7 | 1.22 | 12.36 | 55.97 | 8.39 | 0.77 | 1.60 |
| v20_hero | 46.9 | 39.7 | 23.8 | 82.8 | 0.95 | 0.024 | 47.1 | 46.3 | 51.8 | 1.10 | 8.92 | 55.33 | 0.57 | 0.65 | 1.55 |

## Courtyard feature ROIs

| Frame | warm CC pct / radEq / cent / r<30,60,90,120,150 / core RGB ; L ; p99 | banner ROI RGB ; L | warm cloth % of ROI ; RGB ; L ; R/B | archFog RGB ; L ; B/R ; st% ; dark25% | heroBody RGB ; L ; B/R ; dark25/35% | face RGB ; L ; B/R |
|---|---|---|---|---|---|---|
| **v21_court** | **8.03% / 92.1 / (0.474,0.880) / 82.7,69.9,57.2,44.7,38.4% (1.2R 47.9%)** ; 153.5/108.6/63.5 ; 114.9 ; 217.4 | 44.5/59.6/66.0 ; 56.9 | **11.03%** ; 160.3/121.9/85.1 ; 127.4 ; 1.88 | 61.9/59.3/58.4 ; 59.8 ; 0.94 ; 5.55 ; 23.5 | 76.9/66.9/58.7 ; 68.5 ; 0.76 ; 19.9/33.3 | 39.3/82.8/97.3 ; 74.6 ; 2.48* |
| v20_court | 3.65% / 62.1 / (0.466,0.877) / 69.8,54.7,40.3,34.6% ; 158.7/110.0/57.3 ; 116.5 ; 212.4 | 35.2/42.0/51.5 ; 41.3 | 1.70% ; 144.2/111.7/79.7 ; 116.3 ; 1.81 | 47.4/45.7/49.4 ; 46.4 ; 1.04 ; 0.93 ; 24.8 | 62.9/54.1/50.3 ; 55.7 ; 0.80 ; 23.2/37.1 | 44.4/54.6/68.3 ; 53.4 ; 1.54* |
| ref1 | 8.96% / 97.3 / (0.463,0.757) / 54.4,85.7,83.7,66.6,50.8% ; 180.2/131.7/87.6 ; 138.8 ; 210.0 | 30.4/40.0/50.4 ; 38.7 | 0.88% ; 101.0/76.3/59.0 ; 80.3 ; 1.71 | 39.8/46.0/55.1 ; 45.3 ; 1.39 ; 0.60 ; 16.7 | 91.1/74.9/65.0 ; 77.6 ; 0.71 ; 3.6/13.7 | 20.3/30.6/40.7 ; 29.1 ; 2.01 |
| p1 | none | 46.7/59.5/72.9 ; 57.7 | 0.00% | 69.6/88.6/106.1 ; 85.8 ; 1.53 ; 9.55 ; 2.6 | 59.4/73.4/87.5 ; 71.4 ; 1.47 ; 4.3/13.5 | 43.9/52.9/63.8 ; 51.8 ; 1.45 |
| p2 | 8.59% / 95.0 / (0.508,0.751) / 46.9,71.7,69.6,57.2,47.8% ; 152.1/100.2/59.9 ; 108.3 ; 202.7 | 69.4/72.4/74.7 ; 71.9 | **14.80%** ; 152.3/119.2/87.9 ; 124.0 ; 1.73 | 59.1/64.2/69.6 ; 63.5 ; 1.18 ; 7.51 ; 0.8 | 104.2/84.6/69.9 ; 87.7 ; 0.67 ; 0.7/3.4 | 42.2/58.6/74.1 ; 56.3 ; 1.76 |
| p3 | 0.05% / 7.4 ; 121.7/84.7/64.2 ; 91.0 ; 112.0 | 49.5/59.8/71.7 ; 58.4 | 0.75% ; 109.3/71.0/51.9 ; 77.8 ; 2.10 | 48.3/62.8/75.9 ; 60.7 ; 1.57 ; 4.12 ; 3.3 | 56.2/64.1/74.0 ; 63.1 ; 1.32 ; 10.7/22.6 | 78.3/67.0/69.8 ; 69.6 ; 0.89 |

\* The canonical face box `(.46,.12)-(.55,.22)` is calibrated for p3's centered heroine; on our courtyard camera it samples the teal aurora sky, not the face. Tight face box `(.585,.42)-(.625,.485)` gives v21_court **85.4/71.5/62.3 ; L 73.8 ; B/R 0.73**, v20_court **89.5/71.2/60.1 ; L 74.3 ; B/R 0.67**, v21_hero **104.6/73.5/55.2 ; L 78.8 ; B/R 0.53**, ref1 48.5/48.9/55.2 ; L 49.3 ; B/R 1.14, p3 50.9/68.8/83.5 ; L 66.1 ; B/R 1.64.

Sky clear-color / aurora check: courtyard upper top-15% median **L 50.5** (v20 40.9; target 38–42 / ref1 23.6 / p2 42.7 / p3 46.9). `archFog` B/R fell to **0.94** (v20 1.04; ref1 1.39, p1 1.53, p3 1.57) because teal aurora glow dominates the arch void.

## Ridge / lamp / hero-close

| Frame | p99 | clip L≥250 % / largest CC | bright>170 % / R/B | streak@12 / @16 per 100px | lower band y≥0.72 RGB ; L ; dark25% ; snow% | ice5 box RGB ; L ; B/R ; strictTeal% ; snow% | lamp cone (.35,.30)-(.78,.92) bright170 % / R/B / p99 |
|---|---:|---|---|---|---|---|---|
| **v21_ridge** | 115.7 | 0.000 / 0 | 0.07 / 0.721 | **3.53 / 3.47** | 24.4/39.0/49.7 ; 36.7 ; 26.9 ; 0.08 | 34.3/55.4/67.9 ; 51.8 ; 1.98 ; **21.01** ; 0.18 | 0.16 / 0.686 / 123.0 |
| v20_ridge | 173.0 | 0.000 / 0 | 1.11 / 0.740 | 0.36 / 0.30 | 17.0/32.6/39.1 ; 29.8 ; 67.6 ; 1.06 | 37.2/69.0/80.6 ; 63.0 ; 2.17 ; 46.71 ; 9.10 | 4.17 / 0.740 / 189.9 |
| ref2c | 219.3 | 0.179 / 93 | 4.14 / 1.113 | 2.89 / 2.21 | 16.0/25.2/40.1 ; 24.3 ; 83.7 ; 0.68 | 51.7/63.6/76.3 ; 62.0 ; 1.48 ; 9.51 ; 8.75 | 12.06 / 1.147 / 220.4 |
| ref3c | 213.0 | 0.194 / 87 | 4.23 / 1.084 | 2.74 / 2.16 | 21.2/28.9/39.6 ; 28.0 ; 63.5 ; 0.93 | 55.2/62.8/68.0 ; 61.6 ; 1.23 ; 8.71 ; 6.28 | 7.42 / 1.185 / 219.2 |
| p5 | 206.6 | 0.001 / 2 | 3.33 / 1.078 | **4.34 / 4.25** | 22.5/39.9/53.6 ; 37.2 ; 36.9 ; 0.00 | 43.2/70.6/83.6 ; 65.7 ; 1.94 ; 13.58 ; 7.43 | 12.34 / 1.079 / 232.2 |
| p7 | 179.8 | 0.000 / 0 | 1.93 / 0.768 | **6.51 / 5.55** | 17.7/37.3/51.9 ; 34.2 ; 26.8 ; 0.00 | 26.1/55.1/72.1 ; 50.2 ; 2.76 ; 4.24 ; 0.00 | 1.31 / 0.768 / 175.6 |
| **v21_lamp** | **229.7** | 0.305 / **353** | 1.83 / **1.236** | **5.67 / 5.85** | 37.0/53.3/65.0 ; 50.7 ; 22.2 ; 0.25 | 63.6/84.7/92.2 ; 80.8 ; 1.45 ; 26.80 ; 6.17 | **6.48 / 1.262 / 250.7** |
| v20_lamp | 220.9 | 0.156 / 202 | 5.59 / 0.837 | 0.69 / 0.42 | 41.5/64.8/74.4 ; 60.5 ; 46.6 ; 11.67 | 57.6/96.5/107.5 ; 89.1 ; 1.87 ; 56.92 ; 19.83 | 18.10 / 0.843 / 247.2 |
| **v21_hero** | 184.0 | 0.095 / 118 | 1.43 / 1.598 | 6.87 / 6.96 | 71.0/57.4/53.2 ; 60.0 ; 15.4 ; 1.05 | 69.9/57.5/53.6 ; 59.8 ; 0.77 ; 0.60 ; 0.94 | 3.19 / 1.867 / 227.5 |
| v20_hero | 165.4 | 0.024 / 45 | 0.92 / 1.552 | 5.49 / 5.55 | 66.0/53.3/50.0 ; 55.8 ; 13.5 ; 0.74 | 69.8/56.5/50.8 ; 58.9 ; 0.73 ; 0.44 ; 0.56 | 1.85 / 2.029 / 214.5 |

Warm-bright CC on `v21_lamp` (L>150, R>0.95B): **1.79% frame, largest 5152 px, R/B 1.26** (v20 1.13%, 1285 px, 1.07; p5 3.11%, 9673 px, 1.12). `v21_lamp2` (t=4.5) is nearly identical to `v21_lamp` (t=4.0): L 48.5 vs 48.6, streak@12 5.91 vs 5.67, lamp cone R/B 1.258 vs 1.262.

## Determinism
`shots-out/v21_court_t6.png` and `/tmp/opencode/v21_court_det.png`: **identical MD5 `87573dfc8132954d15b1bbf60e4b25cf`**.

## Visual verdict
Large v21 gains on the courtyard: three tall cream tattered banners now dominate the center-left with fire-lit cloth matching p2's hue/luminance (160/122/85 L 127 R/B 1.88 vs p2 152/119/88 L 124 R/B 1.73), the warm fire pool nearly tripled in radius toward p2/ref1 (8.03% / radEq 92.1 vs p2 8.59% / 95.0), and the blizzard streaks read clearly. On the ridge, the darker abyss+ice precipice is now closer to p5's lower band (L 36.7 dark25 26.9% vs p5 37.2 / 36.9%), streak density jumped from 0.36 to 3.53/100px (lamp 5.67), and the headlamp beam is genuinely warm (cone bright170 R/B 1.262 vs p5 1.079, p6 1.24). However, a strong teal aurora now washes both scenes — inverting arch fog blue depth and replacing p5/p7's grey-blue snowy mountain wall — and the lamp core clips hotter than target.

**Top 5 remaining gaps (concrete numbers):**
1. **Ridge exposure & missing mountain wall/snow ledge**: `v21_ridge` L 37.2, p90 61.9, cold 60.8% vs p5 59.5 / 127.1 / 76.9% and p7 66.5 / 127.2 / 91.4%; ice5 strictTeal 21.0% with only 0.18% snow still reads as a single saturated teal slab (p5 13.6% / 7.43% snow, p7 4.2% / 0%), and teal aurora columns in the sky diverge from p5/p7's blue-grey blizzard.
2. **Lamp highlight over-clips and under-fills cone**: `v21_lamp` p99 229.7 short of 235–240, clipped L≥250 **0.305% with largest CC 353 px** vs <20 px target (p5 2 px), cone p99 **250.7** > 238, cone bright170 only **6.48%** vs p5 12.34% / p6 10.0%, warm-bright CC 1.79% / 5152 px vs p5 3.11% / 9673 px.
3. **Courtyard too bright with inverted arch-fog hue**: `v21_court` L 56.4, p90 111.9, upper sky median 50.5, strictTeal 9.30% vs ref1 43.9 / 82.3 / 23.6 / 0.17% (p2 60.8 / 99.8 / 42.7 / 3.41%); `archFog` RGB 61.9/59.3/58.4 L 59.8 **B/R 0.94** (v20 1.04) vs ref1 B/R 1.39, p1 1.53, p3 1.57 — the aurora glow removes the cold blue depth behind the arches.
4. **Warm pool centroid too low / weak up-light**: 8.03% / radEq 92.1 matches p2 8.59% / 95.0, but centroid **(0.474,0.880)** vs p2 (0.508,0.751) and ref1 (0.463,0.757); r<120 44.7% vs p2 57.2% / ref1 66.6%; banner ROI L 56.9 vs p2 71.9 — firelight is concentrated on the ground rather than climbing banners and timber.
5. **Banner coverage & heroine contrast**: warm cloth 11.03% of banner ROI vs p2 14.80% (still ~3.8 pp short; cloth RGB 160/122/85 R/B 1.88 slightly orange vs p2 1.73); hero body dark35 **33.3%** and B/R **0.76** vs p3 22.6% / 1.32 (heroine reads too dark/warm-lit versus p3's cool grey leather), and canonical face ROI is misaligned with the courtyard camera.
