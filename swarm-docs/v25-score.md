# v25 Integration — Numeric + Visual Score

Shot size 768×432; exact Rec.709 / predicate / CC / streak formulas from `NUMERIC-TARGETS.md`, `NEW-REFS-NUMERIC.md` and `swarm-docs/v24-score.md`. Script `/tmp/opencode/v25_score.py`, raw dump `/tmp/opencode/v25_score.txt`, JSON `/tmp/opencode/v25_numeric.json`; `p*` refs exclude the 22 px watermark disc at (736,399); `ref2c`/`ref3c` are y310–1270 bands of `ref2`/`ref3`; `trRock` = TR quadrant `L∈[35,55) & B>1.3R` (`w25-world` definition); royal-blue = `B/R>2.0 & B>120` in arch/banner ROI `(0.12,0.10)-(0.75,0.65)`.

## Merge / build / determinism

- Three `--no-ff` merges into master `ea491da` in order `w12-geometry` (`8cdf299` → `5b78414`), `w12-ridge` (`8ab00c2` → `fab6b66`), `w12-world` (`949a582` → `d4de023`); zero conflicts, tracked tree clean (3 untracked round-25 branch reports retained).
- `cd native && make -j4`: **562,504 bytes**, **19.94 s** wall, rc 0. Only the 3 pre-existing `-Wmisleading-indentation` warnings (`core/image.hpp:23,26`, echoed by including TUs); **no surgical fixes needed**.
- Shots: `shots-out/v25_court_t6.png`, `shots-out/v25_ridge_t2.png`, `shots-out/script25ridge/ridge_lamp_walk.png` (+ `ridge_lamp_walk2.png`), `shots-out/script25hero/hero_close.png`; JPGs `v25_court.jpg`, `v25_ridge_t2.jpg`, `ridge_lamp_walk25.jpg`, `v25_hero_close.jpg` in `/tmp/opencode/`, `swarm-docs/refs/` and `/sdcard/After-Ash/`.
- Determinism twin `shots-out/v25_court_t6.png` vs `/tmp/opencode/v25_court_det.png`: **identical MD5 `5e5c5908732d1a0b66fbf777c925cf6a`** (DET=PASS).
- Eye subpixels from the merged `figure.cpp` subpixel harness (`/tmp/opencode/v25_figure_harness`, identical to branch `8cdf299`): per-eye sclera L/R `4.83×3.33` / `5.06×3.71 px`, both-eye span `12.82×3.88 px`, brow L/R `6.32×1.24` / `6.82×1.64 px` (v24 `6.34×1.42` / `6.85×1.56`, ~16% slimmer), upper/lower lash `5.51/5.97` and `4.28/4.39 px`, iris `2.30×1.77 px`, catchlight `0.91×0.94 px`; `VISIBLE_FACE` subpixels **eyeWhite 302** (v24 313), **eyeIris 458** (470), **lip 61** (61), `visibleCatchlight 16` (17), `hairVsEye=0`, `darkOverEye=0`, `VISIBLE_TORSO dark% 74.3`.

## 1. Global (L / p10 / %<12 / B/R / warm% / cold% / TR quadrant L / p90 / snow%)

| Frame | L | p10 | %<12 | B/R | warm% | cold% | TR L | p90 | snow% |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **v25_court** | **54.3** | **20.9** | **2.53** | **1.12** | **16.92** | **55.54** | **34.2** | **115.9** | **1.97** |
| v24_court | 52.2 | 18.2 | 3.75 | 1.07 | 16.24 | 46.11 | 33.5 | 115.6 | 1.77 |
| ref1 | 43.9 | 15.1 | 5.46 | 1.09 | 10.34 | 35.02 | 29.3 | 82.3 | 0.23 |
| p1 | 59.7 | 24.9 | 0.74 | 1.54 | 0.00 | 83.74 | 58.6 | 107.3 | 0.28 |
| p2 | 60.8 | 32.2 | 0.05 | 1.08 | 12.94 | 59.37 | 55.5 | 99.8 | 0.23 |
| p3 | 62.2 | 30.7 | 0.36 | 1.43 | 0.28 | 78.81 | 49.8 | 101.3 | 0.72 |
| **v25_ridge** | **56.4** | **19.0** | **1.35** | **1.71** | **0.00** | **71.10** | **75.0** | **144.1** | **3.43** |
| v24_ridge | 50.8 | 22.1 | 0.29 | 1.75 | 0.00 | 78.49 | 61.6 | 119.6 | 1.40 |
| ref2c | 53.8 | 17.2 | 2.32 | 1.25 | 0.24 | 30.97 | 83.6 | 117.9 | 5.77 |
| ref3c | 53.3 | 12.2 | 9.40 | 1.32 | 0.27 | 31.14 | 46.8 | 131.9 | 6.27 |
| p5 | 59.5 | 22.5 | 0.06 | 1.74 | 0.02 | 76.93 | 80.8 | 127.1 | 4.44 |
| p7 | 66.5 | 25.7 | 0.00 | 2.21 | 0.00 | 91.41 | 87.8 | 127.2 | 1.84 |
| **v25_lamp** | **54.7** | **19.1** | **1.14** | **1.45** | **0.02** | **63.77** | **49.9** | **98.3** | **4.35** |
| v24_lamp | 44.5 | 16.5 | 2.25 | 1.58 | 0.02 | 63.03 | 33.8 | 74.6 | 1.93 |
| p6 | 74.0 | 23.6 | 0.07 | 1.17 | 2.33 | 52.82 | 70.3 | 170.3 | 12.60 |
| **v25_hero** | **50.0** | **22.4** | **1.54** | **1.24** | **13.17** | **58.37** | **34.8** | **102.5** | **1.25** |
| v24_hero | 48.7 | 20.9 | 1.77 | 1.18 | 12.68 | 51.47 | 35.1 | 103.6 | 1.10 |

`v25_court` upper-15% sky median L **29.5** (v24 29.1, ref1 25.5, p2 42.3), global B/R **1.12** still on ref1 1.09 / p2 1.08 while cold% 46.11 → 55.54 tracks the broader blue-grey haze and crevice snow. `v25_ridge` L 56.4 and snow 3.43% now sit between v24 (50.8 / 1.40%) and p5 (59.5 / 4.44%); TR L 61.6 → **75.0** vs p5 80.8, while p90 144.1 is +17 over p5 127.1.

## 2. Courtyard feature ROIs

| Frame | warm pool % / radEq / centroid / core RGB ; r<120 | banner warm cloth % ; RGB ; L ; R/B | archFog RGB ; L ; B/R | royal-blue px (B/R>2 & B>120) | heroBody RGB ; L ; B/R ; dark25/35% | tightFace RGB ; L ; B/R |
|---|---|---|---|---|---|---|
| **v25_court** | **9.78% / 101.6 / (0.478,0.885) / 150.7/106.1/61.9 ; 50.5%** | **10.50% ; 175.7/135.1/98.2 ; 141.1 ; 1.79** | **62.1/59.8/75.9 ; 61.5 ; 1.22** | **0 (0.000%)**, max B/R 1.97 | **89.1/74.8/74.3 ; 77.8 ; 0.83 ; 8.4/18.4** | **68.8/57.9/64.5 ; 60.7 ; 0.938** |
| v24_court | 8.92% / 97.1 / (0.468,0.882) / 152.0/107.6/62.2 ; 48.4% | 10.51% ; 168.5/127.3/90.0 ; 133.3 ; 1.87 | 59.3/59.3/70.2 ; 60.1 ; 1.18 | 7566 (6.568%), max B/R 17.86 | 88.1/79.0/80.0 ; 81.0 ; 0.91 ; 7.8/20.0 | 66.7/57.2/62.6 ; 59.6 ; 0.939 |
| ref1 | 8.96% / 97.3 / (0.463,0.757) / 180.2/131.7/87.6 ; 66.6% | 0.88% ; 101.0/76.3/59.0 ; 80.3 ; 1.71 | 39.8/46.0/55.1 ; 45.3 ; 1.39 | 0 (0.000%) | 91.1/74.9/65.0 ; 77.6 ; 0.71 ; 3.6/13.7 | 48.5/48.9/55.2 ; 49.3 ; 1.140 |
| p1 | — | 0.00% ; — | 69.6/88.6/106.1 ; 85.8 ; 1.53 | 0 (0.000%) | 59.4/73.4/87.5 ; 71.4 ; 1.47 ; 4.3/13.5 | 63.7/86.2/108.3 ; 83.0 ; 1.699 |
| p2 | 8.59% / 95.0 / (0.508,0.751) / 152.1/100.2/59.9 ; 57.2% | 14.80% ; 152.3/119.2/87.9 ; 124.0 ; 1.73 | 59.1/64.2/69.6 ; 63.5 ; 1.18 | 0 (0.000%) | 104.2/84.6/69.9 ; 87.7 ; 0.67 ; 0.7/3.4 | 52.5/56.3/60.4 ; 55.8 ; 1.151 |
| p3 | — | 0.75% ; 109.3/71.0/51.9 ; 77.8 ; 2.10 | 48.3/62.8/75.9 ; 60.7 ; 1.57 | 3 (0.003%) | 56.2/64.1/74.0 ; 63.1 ; 1.32 ; 10.7/22.6 | 50.9/68.8/83.5 ; 66.1 ; 1.639 |

Additional: `bannerROI` L **51.8** / RGB 44.9/51.7/73.2 (v24 53.5; p2 71.9); `stone_arch` L **38.5** / dark25 15.9% (v24 30.2 / 25.1%, ref1 26.3 / 56.8%); `archFog` strictTeal 0.07% (ref1 0.60%, p2 7.51%). The electric-blue arch spot is fully removed: royal-blue count **7566 → 0**, max B/R among B>120 px **17.86 → 1.97**; warm pool grew 8.92 → 9.78% / radEq 101.6 (p2 95.0, ref1 97.3) with centroid still low y=0.885. Banner cloth R/B **1.87 → 1.79** (p2 1.73) with catenary top sag and irregular pleats; `heroBody` dark35 20.0 → 18.4% (p3 22.6%), `tightFace` B/R 0.938 (p3 0.89), canonical face box still samples blue sky (B/R 3.07, v24 2.79).

## 3. Ridge / lamp / hero-close

| Frame | p99 | clip L≥250 % / largest CC | bright>170 % / R/B | streak@12 / @16 | lower band y≥0.72 L / snow% | TR blue-grey rock % ; crev L<25% | ice5 RGB ; L ; strictTeal% ; snow% | lamp cone b170 % / R/B / p99 |
|---|---:|---|---|---|---|---|---|---|
| **v25_ridge** | **183.4** | **0.201 / 73** | **1.90 / 0.814** | **5.09 / 4.97** | **35.7 / 1.23** | **7.49% ; 37.0%** | **49.6/74.0/90.5 ; 70.0 ; 20.93 ; 3.31** | **3.31 / 0.822 / 231.0** |
| v24_ridge | 182.9 | 0.198 / 96 | 1.18 / 0.864 | 4.22 / 4.55 | 38.5 / 1.26 | 2.32% ; 24.3% | 47.3/70.9/86.8 ; 67.0 ; 20.54 ; 3.17 | 2.42 / 0.855 / 228.7 |
| ref2c | 219.3 | 0.179 / 93 | 4.14 / 1.113 | 2.89 / 2.21 | 24.3 / 0.68 | 0.61% ; 1.7% | 51.7/63.6/76.3 ; 62.0 ; 9.51 ; 8.75 | 12.06 / 1.147 / 220.4 |
| ref3c | 213.0 | 0.194 / 87 | 4.23 / 1.084 | 2.74 / 2.16 | 28.0 / 0.93 | 8.46% ; 53.5% | 55.2/62.8/68.0 ; 61.6 ; 8.71 ; 6.28 | 7.42 / 1.185 / 219.2 |
| p5 | 206.6 | 0.001 / 2 | 3.33 / 1.078 | 4.34 / 4.25 | 37.2 / 0.00 | 24.27% ; 6.0% | 43.2/70.6/83.6 ; 65.7 ; 13.58 ; 7.43 | 12.34 / 1.079 / 232.2 |
| p7 | 179.8 | 0.000 / 0 | 1.93 / 0.768 | 6.51 / 5.55 | 34.2 / 0.00 | 20.62% ; 0.0% | 26.1/55.1/72.1 ; 50.2 ; 4.24 ; 0.00 | 1.31 / 0.768 / 175.6 |
| **v25_lamp** | **218.7** | **0.063 / 90** | **2.99 / 1.175** | **5.61 / 6.00** | **48.4 / 0.59** | **3.86% ; 41.6%** | **62.7/81.6/89.6 ; 78.2 ; 26.62 ; 7.86** | **9.92 / 1.208 / 235.9** |
| v24_lamp | 200.5 | 0.070 / 69 | 1.55 / 1.142 | 8.29 / 8.20 | 42.3 / 0.77 | 8.76% ; 62.2% | 45.1/64.4/72.5 ; 60.8 ; 26.20 ; 3.24 | 4.27 / 1.206 / 226.0 |
| p6 | 230.0 | 0.004 / 10 | 10.06 / 1.237 | 5.46 / 4.73 | 91.8 / 19.19 | 17.21% ; 7.4% | 157.0/149.6/139.7 ; 150.4 ; 4.48 ; 60.10 | 37.51 / 1.238 / 237.6 |
| **v25_hero** | **188.1** | **0.048 / 72** | **1.78 / 1.382** | **8.38 / 8.08** | **59.9 / 1.04** | **23.21% ; 17.1%** | **78.6/63.4/63.0 ; 66.6 ; 0.10 ; 1.72** | **3.21 / 1.799 / 216.9** |
| v24_hero | 181.7 | 0.074 / 73 | 1.47 / 1.414 | 6.27 / 6.75 | 58.2 / 0.73 | 15.22% ; 21.4% | 77.3/64.7/62.5 ; 67.2 ; 0.49 ; 2.52 | 3.24 / 1.635 / 223.5 |

Warm-bright CC (`L>150 & R>0.95B`, ≥20 px): `v25_lamp` **3.85% / 7483 px / R/B 1.23** (v24 1.47% / 2483 px / 1.29; p5 3.11% / 9673 px / 1.12; p6 13.74% / 29727 px / 1.19); `v25_ridge` 0.24% / 69 px / R/B 1.01. Lamp cone b170 **4.27 → 9.92%** (p5 12.34%, p6 37.51%) with R/B **1.208** (p5 1.079, p6 1.238) and p99 **235.9** (p5 232.2, p6 237.6), clipping held at 0.063% / 90 px (p6 0.004% / 10 px). Ridge streak@12 **4.22 → 5.09** (p5 4.34, p7 6.51) and lamp streak@12 **8.29 → 5.61** (p5 4.34, p6 5.46) — lamp now under the 7.5 ceiling with −21% dash size. `v25_hero` (`wait 6; snap hero_close.png`): heroBox RGB 66.5/51.8/59.7 ; L 55.5 ; B/R 0.90 ; dark25 7.0% ; dark35 20.0% (p3 1.42 / 10.7% / 22.6%).

## 4. Visual verdict

**What improved.** `v25_court.jpg` vs `v24_court.jpg`: the electric-blue arch hotspot is gone (royal-blue 7566 → 0 px, max B/R 17.86 → 1.97) and the ruin arches now carry a gentle blue-grey haze with warmer slate ground; the three cream banners have soft catenary top sag, small notches and irregular pleats with cloth RGB 176/135/98 / R/B 1.79 close to p2's 152/119/88 / 1.73, and 22 thin snow slivers plus 6 dark chips trace the cold flagstone crevices around the fire and arch bases. `v25_ridge_t2.jpg`: v24's regular black-and-white angular checkerboard is replaced by a continuous wind-swept snow shelf with connected diagonal gullies and dark rock outcrops breaking through, while moon-grazed blue-grey rock midtones lift TR L 61.6 → 75.0 (p5 80.8) and snow 1.40 → 3.43% (p5 4.44%) with lower-band L 35.7 / snow 1.23% (p5 37.2 / 0.00%). `ridge_lamp_walk25.jpg`: the headlamp is now a broad warm volumetric glow with bright, warm snow on the ledge (cone b170 4.27 → 9.92%, p99 226.0 → 235.9, warm-bright CC 2483 → 7483 px) and oversized snow dashes are tamed (lamp streak@12 8.29 → 5.61, court no longer crossed by thick white slashes). `v25_hero_close.jpg`: heroine's brows are ~16% slimmer/steeper (brow h 1.42 → 1.24 px L), eye whites/irises hold 302 / 458 subpixels with 0 hair/dark occlusion, and the body dark35 is 20.0% (p3 22.6%).

**What still misses.** Against `ref1.jpg` / `p2_fire_banners.jpg`, the three banners still overlap into one wide stiff vertical slab instead of p2's separate softly folded cloths with deep tattered hems (10.50% vs 14.80% warm cloth), the brazier reads as a boxy lantern rather than p2's open flame, and the fire up-light stays low at the ground (centroid y=0.885, r<120 50.5% vs p2 0.751 / 57.2%, ref1 0.757 / 66.6%) so ruins and banners lack warm bounce; masonry remains blocky/bright blue-grey (`archFog` L 61.5 / B/R 1.22 vs ref1 45.3 / 1.39) and snow flakes are chunkier than ref1's fine drift. Against `p5_precipice.jpg` / `p6_lamp_burst.jpg`, the ridge snow shelf still has sharp sawtooth polygon edges rather than a smooth continuous blanket, `ice5` strictTeal 20.93% (ridge) / 26.62% (lamp) exceeds p5 13.58%, crevices are much darker (TR crev L<25 37.0% vs p5 6.0%, TR blue-grey rock 7.49% vs p5 24.27%), and blizzard dashes remain bright white slashes (ridge clip 0.201% / 73 px vs p5 0.001% / 2 px). The lamp cone, though much broader, is still a patchy local glow rather than p6's long sweeping volumetric burst (b170 9.92% vs p5 12.34% / p6 37.51%; warm-bright CC 7483 px vs 9673 / 29727). One white snow dash still grazes the right side of the brazier in `v25_hero_close.jpg`, and the canonical face box still samples blue sky (B/R 3.07 vs p3 0.89).

## 5. Top 5 remaining gaps

1. **Lamp burst still short of p6's sweeping volumetric cone**: `v25_lamp` cone b170 9.92% / R/B 1.208 / p99 235.9 and warm-bright CC 7483 px vs p5 12.34% / 1.079 / 232.2 / 9673 px and p6 37.51% / 1.238 / 237.6 / 29727 px; overall p99 218.7 vs p6 230.0. Needs a longer, softer warm haze with display-referred roll-off so peak stays ~235–240 with <20 px clipped (currently 0.063% / 90 px, p6 0.004% / 10 px).
2. **Ridge rock/snow shape and teal balance**: connected shelf improves the checkerboard but edges are still sawtooth polygons; snow 3.43% (p5 4.44, ref2c 5.77, ref3c 6.27), p90 144.1 (p5 127.1), TR blue-grey rock 7.49% (p5 24.27%) with TR crev L<25 37.0% (p5 6.0%), and `ice5` strictTeal 20.93% / 26.62% (p5 13.58%). Needs smoother drift silhouettes, more midtone rock between 35–55 L, and a slight ice-teal trim.
3. **Courtyard banner drape + fire up-light**: warm cloth 10.50% (p2 14.80%), `bannerROI` L 51.8 (p2 71.9), banners still overlap as one broad strip block; warm pool centroid (0.478,0.885) and r<120 50.5% vs p2 (0.508,0.751) / 57.2% and ref1 (0.463,0.757) / 66.6% — open flame and higher warm bounce onto cloth, ruins and hero are still missing.
4. **Ruins tonal depth + heroine distance readability**: `archFog` L 61.5 / B/R 1.22 vs ref1 45.3 / 1.39 and p3 60.7 / 1.57, with blocky blue-grey masonry; `heroBody` B/R 0.83 vs p3 1.32, canonical face box still samples sky (B/R 3.07 vs p3 0.89), and eye whites/irises are 302 / 458 subpixels at gameplay distance (brows slimmer but the face remains doll-like).
5. **Snow dash clipping / streak ceiling**: ridge clip 0.201% / 73 px (p5 0.001% / 2 px) is dominated by bright white blizzard slashes; `v25_ridge` streak@12 5.09 and `v25_hero` 8.38 (p5 4.34, ref2c 2.89) with one white dash still grazing the brazier in `v25_hero_close.jpg`. Cap dash peak luminance/length further, especially in courtyard and upper ridge.
