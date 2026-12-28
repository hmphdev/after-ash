# v22 Integration — Numeric + Visual Score

Shot size 768×432; formulas from `NUMERIC-TARGETS.md` / `NEW-REFS-NUMERIC.md` / `v21-score.md` (`swarm-docs/v21-score.md`). Script `/tmp/opencode/v22_score.py`, raw table `/tmp/opencode/v22_score.txt`, JSON `/tmp/opencode/v22_numeric.json`. `p*` refs exclude the 22 px watermark disc at (736,399); `ref2c`/`ref3c` are y310–1270 bands of `ref2`/`ref3`.

## Merge + build + determinism
`git merge --no-ff w12-render -m "merge w12-render v22"` from master `10963f1` with `w12-render` @ `e8a1508`: clean, only `native/src/render/renderer.cpp` (+55/-?) and `renderer.hpp` changed. `cd native && make -j1`: rebuilt 5 translation units + linked `afterash`, only the 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp` and 1 unused `parseVec` in `main.cpp`. `shots-out/v22_court_t6.png` and `/tmp/opencode/v22_court_det.png`: **identical MD5 `4effcea2b30ed02069e2b066f4c912f1`** (matches w22-render's cand5). Shots: `v22_court_t6.png`, `v22_ridge_t2.png`, `script22ridge/ridge_lamp_walk.png`; JPGs in `swarm-docs/refs/` and `/sdcard/After-Ash/` (`v22_court.jpg`, `v22_ridge_t2.jpg`, `ridge_lamp_walk22.jpg`).

## Global stats (v22 vs v21 vs refs)

| Frame | L mean | med | p10 | p90 | %<12 | %>250L | R | G | B | B/R | warm% | cold% | strictTeal% | snow% | hi>170 R/B |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **v22_court** | **53.1** | 41.9 | 17.2 | 111.8 | 4.04 | 0.094 | 52.8 | 52.7 | 57.2 | 1.08 | 15.53 | 48.16 | **1.16** | 1.01 | 1.64 |
| v21_court | 56.4 | 46.3 | 17.9 | 111.9 | 3.52 | 0.094 | 54.7 | 56.6 | 59.0 | 1.08 | 15.53 | 48.09 | 9.30 | 1.01 | 1.64 |
| ref1 | 43.9 | 35.1 | 15.1 | 82.3 | 5.46 | 0.002 | 43.5 | 43.6 | 47.4 | 1.09 | 10.34 | 35.02 | 0.17 | 0.23 | 1.82 |
| p1 | 59.7 | 52.7 | 24.9 | 107.3 | 0.74 | 0.000 | 48.7 | 61.4 | 75.1 | 1.54 | 0.00 | 83.74 | 3.27 | 0.28 | 0.76 |
| p2 | 60.8 | 52.7 | 32.2 | 99.8 | 0.05 | 0.000 | 59.1 | 61.0 | 63.8 | 1.08 | 12.94 | 59.37 | 3.41 | 0.23 | 2.06 |
| **v22_ridge** | **34.4** | 30.5 | 16.4 | 60.3 | 1.87 | 0.000 | 25.2 | 35.8 | 48.0 | 1.90 | 0.00 | 57.37 | **5.97** | 0.10 | 0.72 |
| v21_ridge | 37.2 | 33.2 | 18.1 | 61.9 | 1.09 | 0.000 | 26.9 | 39.0 | 50.0 | 1.86 | 0.00 | 60.76 | 9.23 | 0.10 | 0.72 |
| p5 | 59.5 | 43.5 | 22.5 | 127.1 | 0.06 | 0.001 | 43.9 | 62.4 | 76.6 | 1.74 | 0.02 | 76.93 | 4.72 | 4.44 | 1.08 |
| p7 | 66.5 | 52.9 | 25.7 | 127.2 | 0.00 | 0.000 | 40.3 | 72.0 | 89.1 | 2.21 | 0.00 | 91.41 | 16.72 | 1.84 | 0.77 |
| **v22_lamp** | **45.7** | 34.8 | 15.3 | 90.9 | 3.50 | 0.305 | 37.4 | 47.0 | 56.9 | 1.52 | 0.24 | 53.90 | **8.66** | 1.95 | 1.24 |
| v21_lamp | 48.6 | 38.1 | 17.0 | 91.7 | 2.03 | 0.305 | 39.1 | 50.4 | 59.2 | 1.51 | 0.23 | 57.30 | 12.12 | 1.95 | 1.24 |

Upper-top-15% sky: **v22_court RGB 22.6/44.4/64.1 ; L 41.2 ; B/R 2.83 ; G/B 0.69 ; strictTeal 0.00%** vs v21_court 29.2/56.5/70.0 ; L 51.7 ; G/B 0.81; ref1 16.9/26.9/37.2 ; L 25.5 ; G/B 0.72; p1 L 43.7 ; p2 30.1/44.3/58.4 ; L 42.3 ; G/B 0.76. Upper-sky median L **40.4** (v21 50.5) now inside the 38–42 target band and aligned with p2 (42.7) / p1 (~44). Ridge upper-15% L **27.6** (v21 36.0; p5 39.1), G/B 0.68 (v21 0.77).

## Courtyard feature ROIs

| Frame | warm CC pct / radEq / cent / r<120 / core RGB ; L ; p99 | banner ROI RGB ; L | warm cloth % ; RGB ; L ; R/B | archFog RGB ; L ; B/R ; st% ; dark25% | heroBody RGB ; L ; B/R ; dark25/35% |
|---|---|---|---|---|---|
| **v22_court** | **8.03% / 92.1 / (0.474,0.880) / 44.7% / 153.5/108.6/63.5 ; 114.9 ; 217.4** | 40.4/50.5/61.7 ; 49.1 | **11.04%** ; 160.2/121.7/85.0 ; 127.3 ; 1.89 | 60.5/56.4/57.5 ; 57.4 ; 0.95 ; 1.15 ; 25.7 | 75.8/64.3/57.6 ; 66.3 ; 0.76 ; 20.5/34.4 |
| v21_court | 8.03% / 92.1 / (0.474,0.880) / 44.7% ; 153.5/108.6/63.5 ; 114.9 ; 217.4 | 44.5/59.6/66.0 ; 56.9 | 11.03% ; 160.3/121.9/85.1 ; 127.4 ; 1.88 | 61.9/59.3/58.4 ; 59.8 ; 0.94 ; 5.55 ; 23.5 | 76.9/66.9/58.7 ; 68.5 ; 0.76 ; 19.9/33.3 |
| ref1 | 8.96% / 97.3 / (0.463,0.757) / 66.6% ; 180.2/131.7/87.6 ; 138.8 ; 210.0 | 30.4/40.0/50.4 ; 38.7 | 0.88% ; 101.0/76.3/59.0 ; 80.3 ; 1.71 | 39.8/46.0/55.1 ; 45.3 ; 1.39 ; 0.60 ; 16.7 | 91.1/74.9/65.0 ; 77.6 ; 0.71 ; 3.6/13.7 |
| p1 | none | 46.7/59.5/72.9 ; 57.7 | 0.00% | 69.6/88.6/106.1 ; 85.8 ; 1.53 ; 9.55 ; 2.6 | 59.4/73.4/87.5 ; 71.4 ; 1.47 ; 4.3/13.5 |
| p2 | 8.59% / 95.0 / (0.508,0.751) / 57.2% ; 152.1/100.2/59.9 ; 108.3 ; 202.7 | 69.4/72.4/74.7 ; 71.9 | 14.80% ; 152.3/119.2/87.9 ; 124.0 ; 1.73 | 59.1/64.2/69.6 ; 63.5 ; 1.18 ; 7.51 ; 0.8 | 104.2/84.6/69.9 ; 87.7 ; 0.67 ; 0.7/3.4 |

Fire pool, banner cloth, and warm-bright lamp cone are **bit-stable** vs v21 (only the aurora/stipple post pass changed); the strictly-teal fraction in arch fog fell **5.55% → 1.15%** (ref1 0.60%) and in the canonical face box **49.31% → 3.30%** (ref1 ~0), removing the cyan-green wash from the sky/arch void. `archFog` B/R improved only marginally **0.94 → 0.95** vs ref1 1.39 / p1 1.53 / p3 1.57 — still the biggest hue gap.

## Ridge / lamp

| Frame | p99 | clip L≥250 % / largest CC | bright>170 % / R/B | streak@12 / @16 per 100px | lower band y≥0.72 RGB ; L ; dark25% ; snow% | ice5 box RGB ; L ; B/R ; strictTeal% ; snow% | lamp cone (.35,.30)-(.78,.92) bright170 % / R/B / p99 |
|---|---:|---|---|---|---|---|---|
| **v22_ridge** | 115.0 | 0.000 / 0 | 0.06 / 0.718 | **3.38 / 3.32** | 24.4/39.0/49.6 ; 36.6 ; 27.6 ; 0.08 | 34.1/55.4/68.0 ; 51.8 ; 1.99 ; 21.15 ; 0.18 | 0.16 / 0.686 / 123.0 |
| v21_ridge | 115.7 | 0.000 / 0 | 0.07 / 0.721 | 3.53 / 3.47 | 24.4/39.0/49.7 ; 36.7 ; 26.9 ; 0.08 | 34.3/55.4/67.9 ; 51.8 ; 1.98 ; 21.01 ; 0.18 | 0.16 / 0.686 / 123.0 |
| p5 | 206.6 | 0.001 / 2 | 3.33 / 1.078 | 4.34 / 4.25 | 22.5/39.9/53.6 ; 37.2 ; 36.9 ; 0.00 | 43.2/70.6/83.6 ; 65.7 ; 1.94 ; 13.58 ; 7.43 | 12.34 / 1.079 / 232.2 |
| p7 | 179.8 | 0.000 / 0 | 1.93 / 0.768 | 6.51 / 5.55 | 17.7/37.3/51.9 ; 34.2 ; 26.8 ; 0.00 | 26.1/55.1/72.1 ; 50.2 ; 2.76 ; 4.24 ; 0.00 | 1.31 / 0.768 / 175.6 |
| **v22_lamp** | 229.7 | 0.305 / 353 | 1.82 / 1.236 | **5.49 / 5.76** | 36.8/53.1/64.8 ; 50.5 ; 22.8 ; 0.25 | 63.5/84.6/92.1 ; 80.7 ; 1.45 ; 26.82 ; 6.17 | **6.48 / 1.262 / 250.7** |
| v21_lamp | 229.7 | 0.305 / 353 | 1.83 / 1.236 | 5.67 / 5.85 | 37.0/53.3/65.0 ; 50.7 ; 22.2 ; 0.25 | 63.6/84.7/92.2 ; 80.8 ; 1.45 ; 26.80 ; 6.17 | 6.48 / 1.262 / 250.7 |

Ridge `ice7` strictTeal dropped **11.25% → 4.68%** (p5 7.05%, p7 35.14%), and lamp `ice7` **14.13% → 7.45%**, confirming the green-teal aurora columns are gone from the sky behind the ice precipice. Warm-bright CC on `v22_lamp` unchanged: 1.79% / 5152 px / R/B 1.26 (p5 3.11% / 9673 px / 1.12).

## Visual verdict
Comparing `v22_court.jpg` to `v21_court.jpg`, `ref1.jpg`, `p1_arch_depth.jpg`, `p2_fire_banners.jpg`: the green-teal aurora wash is **gone** — v21's bright teal columns in the upper sky and arch void are replaced by a cool blue-grey navy sky with only a faint blue-violet top fringe, while dark-sky snow stipple is now visible. Upper sky L ~41 now sits on p1/p2's band instead of being ~9 L too bright. Fire, banners, heroine, and ground composition are unchanged from v21 (tall cream tattered banners, fire-lit cloth L 127 R/B 1.89 vs p2 L 124 R/B 1.73; warm fire pool 8.03% / radEq 92.1 vs p2 8.59% / 95.0). On `v22_ridge_t2.jpg` and `ridge_lamp_walk22.jpg` the teal sky columns also disappear, leaving dark navy blizzard sky and a warm headlamp cone (R/B 1.262).

**Top 5 remaining gaps (unchanged from v21 except #3's aurora component):**
1. **Ridge exposure & missing mountain wall/snow ledge**: `v22_ridge` L 34.4, p90 60.3, cold 57.4% vs p5 59.5 / 127.1 / 76.9% and p7 66.5 / 127.2 / 91.4%; `ice5` strictTeal 21.15% with 0.18% snow (p5 13.58% / 7.43%).
2. **Lamp highlight over-clips and under-fills cone**: `v22_lamp` p99 229.7 vs 235–240, clipped L≥250 0.305% / largest CC 353 px vs <20 px (p5 2 px), cone p99 250.7 > 238, cone bright170 6.48% vs p5 12.34%, warm-bright CC 1.79% / 5152 px vs p5 3.11% / 9673 px.
3. **Courtyard arch-fog blue depth still inverted**: `archFog` B/R **0.95** vs ref1 1.39, p1 1.53, p3 1.57 — aurora teal is removed, but the cold blue haze behind the arches still needs a genuine blue lift (strictTeal now 1.15% vs ref1 0.60%). Global `v22_court` L 53.1 / p90 111.8 vs ref1 43.9 / 82.3 (p2 60.8 / 99.8).
4. **Warm pool centroid too low / weak up-light**: 8.03% / radEq 92.1 matches p2 8.59% / 95.0, but centroid (0.474,0.880) vs p2 (0.508,0.751) and ref1 (0.463,0.757); r<120 44.7% vs p2 57.2% / ref1 66.6%; banner ROI L 49.1 vs p2 71.9 (lower mainly because v21's aurora lift is gone).
5. **Banner coverage & heroine contrast**: warm cloth 11.04% of banner ROI vs p2 14.80%; hero body dark35 34.4% and B/R 0.76 vs p3 22.6% / 1.32; canonical face box still samples sky on our courtyard camera.
