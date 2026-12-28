# New Reference Numeric Lookdev Target Sheet

Computed from the 11 new generated refs `swarm-docs/refs/p1..p11*.jpg` (768x432), `ref1.jpg` (768x432), `ref2.jpg` gameplay band y310-1270 (`ref2c`), `ref3.jpg` y310-1270 (`ref3c`), and latest renders `/tmp/opencode/v18_court.jpg`, `/tmp/opencode/v18_ridge_t2.jpg`.

## Method (same formulas as NUMERIC-TARGETS.md)

- `L = 0.2126*R + 0.7152*G + 0.0722*B` (Rec.709, 0-255 sRGB).
- `warm`: `R>G*1.15 && G>B*1.2 && R>60`; `cold`: `B>R*1.15 && B>40`; `loose teal`: `G>R*1.25 && B>R*1.4 && G>45`; `strictTeal`: loose teal && `G>B*0.85`; `snow`: `min(R,G,B)>140`.
- `darkMat%` = `L<25` (with `L<35` also reported); `%>250(any)` = any channel >250; `streaks@12` = elongated local-contrast bright features (`L>uniform21(L)+12`, `L>55`, area 3-160, elongation >=2, length <=45) per 100x100 px, as in `v18_score.py`.
- **UI watermark**: all 11 `p*.jpg` contain a small white 4-point sparkle bottom-right, centered (736,399), radius ~18 px. A disc of radius 22 px at (736,399) is excluded from every statistic on those frames (1,521 px = 0.46% of frame).
- Full machine-readable numbers: `/tmp/opencode/new_refs_numeric.json`; script `/tmp/opencode/new_refs_numeric.py`.

## 1. Overall stats (all refs + v18 frames)

### 1a. Luminance, clipping, RGB means

| Frame | L mean | med | p10 | p90 | %<12 | %>250(any) | R | G | B | B/R |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| p1 | 59.7 | 52.7 | 24.9 | 107.3 | 0.74 | 0.000 | 48.7 | 61.4 | 75.1 | 1.54 |
| p2 | 60.8 | 52.7 | 32.2 | 99.8 | 0.05 | 0.173 | 59.1 | 61.0 | 63.8 | 1.08 |
| p3 | 62.2 | 57.2 | 30.7 | 101.3 | 0.36 | 0.000 | 52.6 | 63.8 | 75.0 | 1.43 |
| p4 | 77.2 | 70.8 | 31.6 | 136.0 | 0.32 | 0.001 | 68.7 | 78.7 | 87.3 | 1.27 |
| p5 | 59.5 | 43.5 | 22.5 | 127.1 | 0.06 | 0.128 | 43.9 | 62.4 | 76.6 | 1.74 |
| p6 | 74.0 | 50.6 | 23.6 | 170.3 | 0.07 | 0.382 | 68.5 | 75.0 | 80.3 | 1.17 |
| p7 | 66.5 | 52.9 | 25.7 | 127.2 | 0.00 | 0.000 | 40.3 | 72.0 | 89.1 | 2.21 |
| p8 | 80.5 | 71.6 | 36.7 | 141.0 | 0.06 | 0.017 | 66.7 | 83.0 | 95.7 | 1.44 |
| p9 | 62.7 | 58.2 | 29.7 | 100.4 | 0.19 | 0.036 | 56.6 | 63.8 | 70.0 | 1.24 |
| p10 | 73.9 | 71.9 | 36.0 | 113.8 | 0.04 | 0.001 | 56.7 | 76.8 | 95.8 | 1.69 |
| p11 | 92.1 | 73.7 | 31.6 | 184.9 | 0.25 | 0.110 | 82.8 | 94.1 | 100.7 | 1.22 |
| ref1 | 43.9 | 35.1 | 15.1 | 82.3 | 5.46 | 0.098 | 43.5 | 43.6 | 47.4 | 1.09 |
| ref2c | 53.8 | 37.1 | 17.2 | 117.9 | 2.32 | 0.212 | 49.8 | 54.2 | 62.1 | 1.25 |
| ref3c | 53.3 | 26.6 | 12.2 | 131.9 | 9.40 | 0.397 | 47.0 | 54.3 | 62.2 | 1.32 |
| v18_court | 35.0 | 22.7 | 13.4 | 81.9 | 5.88 | 0.390 | 36.9 | 34.4 | 35.2 | 0.95 |
| v18_ridge_t2 | 60.0 | 25.1 | 16.1 | 158.1 | 0.80 | 0.105 | 48.4 | 62.0 | 74.6 | 1.54 |

### 1b. Color predicates and quadrants (qL = mean L; qST = strictTeal%)

| Frame | warm% | cold% | strictTeal% | snow% | qL TL/TR/BL/BR | qST TL/TR/BL/BR | hi>170 R/B |
|---|---:|---:|---:|---:|---|---|---:|
| p1 | 0.00 | 83.74 | 3.27 | 0.28 | 58.6/58.6/61.8/59.8 | 5.54/1.49/3.71/2.33 | 0.76 |
| p2 | 12.94 | 59.37 | 3.41 | 0.23 | 50.6/55.5/67.5/69.7 | 3.72/3.69/2.48/3.76 | 2.06 |
| p3 | 0.28 | 78.81 | 4.30 | 0.72 | 52.0/49.8/73.4/73.8 | 1.47/2.12/8.90/4.71 | 1.18 |
| p4 | 2.59 | 69.25 | 5.82 | 3.68 | 92.9/75.3/61.3/79.2 | 13.87/5.29/3.15/0.88 | 0.81 |
| p5 | 0.02 | 76.93 | 4.72 | 4.44 | 47.5/80.8/68.2/41.1 | 0.09/6.71/5.83/6.30 | 1.08 |
| p6 | 2.33 | 52.82 | 3.06 | 12.60 | 44.2/70.3/84.5/97.3 | 0.33/0.39/4.07/7.52 | 1.24 |
| p7 | 0.00 | 91.41 | 16.72 | 1.84 | 87.7/87.8/56.1/33.8 | 28.75/28.30/8.38/1.14 | 0.77 |
| p8 | 2.69 | 86.54 | 9.78 | 3.83 | 59.0/79.5/87.0/96.6 | 9.31/9.59/9.64/10.59 | 0.92 |
| p9 | 5.62 | 61.59 | 2.73 | 0.40 | 46.9/61.2/65.8/77.1 | 3.05/1.72/1.70/4.48 | 1.89 |
| p10 | 0.02 | 94.23 | 4.75 | 0.35 | 67.5/82.0/71.2/75.1 | 5.84/2.55/8.22/2.37 | 0.90 |
| p11 | 4.54 | 64.14 | 8.27 | 16.20 | 85.6/70.9/85.0/127.7 | 4.26/3.97/24.47/0.25 | 0.86 |
| ref1 | 10.34 | 35.02 | 0.17 | 0.23 | 34.5/29.3/57.8/53.9 | 0.33/0.08/0.08/0.19 | 1.82 |
| ref2c | 0.24 | 30.97 | 1.78 | 5.77 | 48.6/83.6/38.5/44.5 | 0.95/0.00/0.07/6.09 | 1.11 |
| ref3c | 0.27 | 31.14 | 2.99 | 6.27 | 36.9/46.8/53.7/75.8 | 0.25/1.77/0.41/9.53 | 1.08 |
| v18_court | 8.21 | 13.49 | 0.22 | 0.60 | 25.0/21.7/47.0/46.3 | 0.49/0.18/0.07/0.13 | 1.39 |
| v18_ridge_t2 | 0.00 | 44.75 | 6.04 | 8.34 | 29.2/19.9/110.7/80.4 | 2.06/1.45/3.16/17.48 | 0.73 |

Notes: legacy `NUMERIC-TARGETS.md` rows for `ref1/ref2/ref3` differ slightly (e.g. ref1 L 43.7 vs 43.9 here; ref2c 55.2 vs 53.8; ref3c 48.4 vs 53.3) because the current JPEG files and this crop (y310-1270) were re-measured with the exact Rec.709 predicate set above. New refs are considerably brighter and bluer-misted than `ref1` (L 60-92 vs 43.9; cold 53-94% vs 35%), with very few true blacks (%<12 <=0.74 vs 5.46 in ref1).

## 2. Per-ROI target values for key gaps

All ROI boxes are normalized `(x0,y0)-(x1,y1)` on 768x432. RGB/L/B/R format = `R / G / B ; L ; B/R`.

### 2a. p1_arch_depth — arch mist vs stone (also v18_court, ref1)

- `arch_fog` = union of `(0.12,0.18)-(0.38,0.58)` + `(0.50,0.25)-(0.70,0.60)` (two arch openings).
- `stone_arch` = `(0.05,0.05)-(0.25,0.35)` (left pier + inner voussoir edge).

| Frame | arch_fog RGB ; L ; B/R | arch_fog strictTeal% | stone_arch RGB ; L ; B/R | stone_arch dark25% |
|---|---|---:|---|---:|
| p1 | 69.6 / 88.6 / 106.1 ; 85.8 ; 1.53 | 9.55 | 47.4 / 59.8 / 73.4 ; 58.2 ; 1.55 | 17.1 |
| v18_court | 25.9 / 26.1 / 29.1 ; 26.3 ; 1.12 | 0.58 | 17.9 / 25.8 / 32.8 ; 24.6 ; 1.83 | 62.2 |
| ref1 | 39.8 / 46.0 / 55.1 ; 45.3 ; 1.39 | 0.60 | — | — |

Target (`p1`): arch-opening mist RGB **70 / 89 / 106**, L **85.8**, B/R **1.53**, strictTeal **9.6%**; stone arch RGB **47 / 60 / 73**, L **58.2**, B/R **1.55**, dark25 **17.1%**. `ref1` is a darker moodier fallback (fog RGB 40/46/55, L 45.3). v18_court fog is **26 / 26 / 29**, L 26.3 — the arch openings read as flat black holes instead of layered blue-grey mist.

### 2b. p2_fire_banners — fire pool, cream cloth, fire core

- largest `warm` CC: area (px / % frame), centroid norm `(x,y)`, equivalent radius `radEq` px, radial warm density inside `1.2*radEq` and fixed radii, `core` = warm pixels within `0.6*radEq`.
- `banner_roi` = `(0.36,0.10)-(0.80,0.48)`; `banner_warm_cloth` = warm-predicate pixels inside it.

| Frame | warm CC pct | centroid | radEq px | r<1.2radEq warm% | r<60/90/120/150 warm% | fire core RGB ; L ; p99 | banner ROI RGB ; L | warm cloth RGB ; L ; R/B (% of ROI) | %<12 |
|---|---:|---|---:|---:|---|---|---|---:|
| p2 | 8.59 | (0.508,0.751) | 95.0 | 59.6 | 72/70/57/48 | 152.1 / 100.2 / 59.9 ; 108.3 ; 203 | 69.4 / 72.4 / 74.7 ; 71.9 | 152.3 / 119.2 / 87.9 ; 124.0 ; 1.73 (14.8%) | 0.05 |
| v18_court | 6.36 | (0.517,0.798) | 82.0 | 49.6 | 57/53/44/36 | 150.2 / 104.6 / 57.6 ; 110.9 ; 208 | 20.5 / 26.7 / 31.9 ; 25.8 | 142.6 / 91.2 / 40.9 ; 98.5 ; 3.49 (1.0%) | 5.88 |
| ref1 | 8.96 | (0.463,0.757) | 97.3 | 67.9 | 86/84/67/51 | 180.2 / 131.7 / 87.6 ; 138.8 ; 210 | 30.4 / 40.0 / 50.4 ; 38.7 | 101.0 / 76.3 / 59.0 ; 80.3 ; 1.71 (0.9%) | 5.46 |

Target (`p2`): warm pool **8.6%** frame, centroid **(0.508,0.751)**, `radEq` **95 px**, `r<1.2radEq` **59.6%** warm (r<60/90/120/150 = 72/70/57/48%); fire core RGB **152 / 100 / 60**, L **108**, p99 **203**. Cream banner cloth RGB **152 / 119 / 88**, L **124**, R/B **1.73**, covering **14.8%** of banner ROI (ROI overall RGB 69/72/75, L 71.9). v18_court has only **1.0%** warm cloth in the banner ROI and it is too orange (R/B **3.49** vs 1.73); ref1 has only **0.9%** warm cloth there (ROI RGB 30.4/40.0/50.4, L 38.7).

### 2c. p3_heroine — charcoal body, face, warm vs cool rim

- `hero_body` = `(0.36,0.18)-(0.62,0.90)`; `face` = `(0.46,0.12)-(0.55,0.22)`.
- `warm_rim` / `cold_rim` = warm/cold predicate pixels inside `hero_body`; `rim_band` = outer 18% left+right columns of `hero_body`.

| Frame | hero body RGB ; L ; B/R | dark25% / dark35% / %<12 | face RGB ; L | warm px (% body) RGB ; R/B ; L | cold px (% body) RGB ; R/B | rim_band warm% / cold% (warm R/B / cold R/B) |
|---|---|---|---|---|---|---|
| p3 | 56.2 / 64.1 / 74.0 ; 63.1 ; 1.32 | 10.7 / 22.6 / 1.67 | 78.3 / 67.0 / 69.8 ; 69.6 | 0.97% ; 111.1/74.7/56.0 ; 1.98 ; 81.1 | 60.8% ; 64.1/81.3/96.2 ; 0.67 | 0.03% / 6.13% (2.14 / 0.65) |
| v18_court | 55.5 / 45.4 / 37.2 ; 46.9 ; 0.67 | 40.3 / 59.5 / 2.59 | 18.5 / 30.2 / 36.4 ; 28.2 | 21.92% ; 139.4/90.4/47.9 ; 2.91 ; 97.8 | 14.7% ; 32.2/40.9/52.2 ; 0.62 | 1.96% / 0.95% (2.94 / 0.59) |

Target (`p3`): hero charcoal body RGB **56 / 64 / 74**, L **63.1**, B/R **1.32**, `darkMat` (`L<25`) **10.7%** / `L<35` **22.6%**; face RGB **78 / 67 / 70**, L **69.6**, B/R **0.89** (warm skin, not blue). Warm-rim pixels RGB **111 / 75 / 56**, R/B **1.98**, only **0.97%** of body; cool ambient-rim pixels R/B **0.67** covering **60.9%**. v18_court body is much darker and too warm (L 46.9, B/R 0.67, dark35 59.5%) and face L 28.2 (RGB 19/30/36) — **~41 L too dark**.

### 2d. p4_ground — snow in crevices, warm right edge

| Frame | overall RGB ; L ; B/R | lower-half (y>=0.45) RGB ; L ; B/R | snow-in-crevice bright% (snow px in lower half) ; mean L | right 15% warm-edge RGB ; L ; B/R ; warm% |
|---|---|---|---|---|
| p4 | 68.7 / 78.7 / 87.3 ; 77.2 ; 1.27 | 66.2 / 72.1 / 77.9 ; 71.3 ; 1.18 | 1.42% ; 170.7 | 68.4 / 65.7 / 65.9 ; 66.3 ; 0.96 ; 14.9% |
| v18_court | 36.9 / 34.4 / 35.2 ; 35.0 ; 0.95 | 52.4 / 42.9 / 39.5 ; 44.7 ; 0.75 | 0.41% ; 209.0 | 20.3 / 23.1 / 28.8 ; 22.9 ; 1.42 ; 0.0% |

Target (`p4`): overall RGB **68.7 / 78.7 / 87.3**, L **77.2**, B/R **1.27**; snow-in-crevice bright pixels **1.42%** of frame (RGB 160.6/172.4/183.1, L 170.7); warm right 15% edge RGB **68 / 66 / 66**, L **66.2**, warm **14.8%**. Snow lives in cracks and ledges, not as a uniform flat ground slab.

### 2e. p5_precipice + p7_ice_cliff — teal ice, abyss, snow ledge, lamp cone, streaks

- `ice_roi`: p5 `(0.33,0.52)-(0.70,0.88)` (main ice cliff faces), p7 `(0.12,0.05)-(0.75,0.67)` (main ice cliff faces).
- `abyss_lower` = `(0,0.72)-(1,1)`; `snow_ledge` = snow-predicate pixels in y<0.67.
- `lamp_cone_roi`: p5 `(0.34,0.30)-(0.70,0.62)`, p6 `(0.35,0.30)-(0.78,0.92)`; `bright170` = pixels with L>170 inside the cone ROI; p7 has no warm lamp (its bright170 row is cool ice).

| Frame | ice ROI RGB ; L ; B/R | ice strictTeal% / snow% | abyss lower RGB ; L ; %<12 / dark25% | snow ledge L (pct frame) | lamp cone bright170 RGB ; R/B ; p99 | streaks@12 /100px |
|---|---|---|---|---|---|---:|
| p5 | 43.2 / 70.6 / 83.6 ; 65.7 ; 1.94 | 13.6% / 7.4% | 22.5 / 39.9 / 53.6 ; 37.2 ; 0.15 / 36.9 | 189.1 (4.4%) | 203.7 / 197.6 / 188.8 ; 1.08 ; 238 | 4.34 |
| p7 | 63.0 / 105.2 / 123.6 ; 97.5 ; 1.96 | 35.1% / 4.6% | 17.7 / 37.3 / 51.9 ; 34.2 ; 0.00 / 26.8 | 182.6 (1.8%) | 154.3 / 189.0 / 200.8 ; 0.77 ; 180 | 6.51 |
| p6 | — | — | 81.7 / 93.9 / 101.5 ; 91.8 ; 0.07 / 7.2 | 188.8 (5.7%) | 217.8 / 198.8 / 176.0 ; 1.24 ; 238 | 5.46 |
| v18_ridge_t2 | 109.5 / 134.6 / 159.8 ; 131.1 ; 1.46 | 8.4% / 40.6% | 94.4 / 117.5 / 139.3 ; 114.2 ; 0.09 / 8.5 | 178.7 (0.6%) | 178.0 / 204.6 / 235.0 ; 0.76 ; 160 | 0.99 |

Key targets: teal ice RGB **43 / 71 / 84** (p5, L 65.7, B/R 1.94, strictTeal 13.6%) to **63 / 105 / 124** (p7, L 97.5, B/R 1.96, strictTeal 35.1%); abyss lower band L **34-37** (RGB 18-22 / 37-40 / 52-54, dark25 27-37%); snow ledge L **183-189**; lamp-beam bright170 R/B **1.08** (p5) / **1.24** (p6), cone p99 **238**; blizzard streak density **4.34** (p5) / **6.51** (p7) per 100x100 px (cand 9.7-10.5%). v18_ridge_t2 ice ROI is RGB **110 / 135 / 160** (L 131.1, snow 40.6%) and lower band L **114.2** — snow and ice are both ~65-80 L too bright and lack cyan separation (B/R 1.46 vs 1.94).

### 2f. p6_lamp_burst — beam cone, clipping, streaks

- beam cone ROI `(0.35,0.30)-(0.78,0.92)`: mean RGB **149.5 / 141.7 / 131.2**, L **142.6**, p99 **237.6**, bright170 **33047 px (10.0% frame)**, RGB **217.8 / 198.8 / 176.0**, R/B **1.24** (warm white, not clipped blue-white).
- largest warm-bright (L>150, R>0.95B) CC: area **29727 px**, centroid **(0.553,0.721)**, bbox norm **[0.352, 0.779, 0.514, 0.921]**, R/B **1.19**, p99 **238**.
- clipped `L>=250`: **0.004%** frame, largest CC **10 px** (any-channel >250 = 0.382%); streaks@12 **5.46/100px**, streaks@16 **4.73/100px**.

### 2g. p9 / p10 / p11 — quiet camp, overlook, swatch panels

- `p9_quiet_camp` and `p10_overlook` overall only (see tables 1a/1b): p9 L **62.7**, RGB **56.6 / 63.8 / 70.0**, B/R **1.24**, warm **5.62%**, cold **61.59%**, strictTeal **2.73%**; p10 L **73.9**, RGB **56.7 / 76.8 / 95.8**, B/R **1.69**, cold **94.23%**, strictTeal **4.75%**.
- `p11_swatches` 3x2 panel means (each 256x216; T1..B3 = top row left->right, bottom row left->right):

| Panel | Content | R | G | B | L | B/R | warm% | strictTeal% |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| T1 | stone wall | 58.1 | 68.8 | 77.5 | 67.1 | 1.33 | 0.0 | 4.9 |
| T2 | arch fog | 88.6 | 106.6 | 115.5 | 103.4 | 1.30 | 0.0 | 7.4 |
| T3 | fire brazier | 72.3 | 62.7 | 55.7 | 64.3 | 0.77 | 25.6 | 0.1 |
| B1 | teal ice cliff | 75.0 | 114.6 | 130.7 | 107.3 | 1.74 | 0.0 | 36.6 |
| B2 | charcoal coat + red scarf | 48.4 | 38.9 | 39.1 | 40.9 | 0.81 | 1.5 | 0.2 |
| B3 | snow ground | 156.4 | 175.1 | 187.9 | 172.0 | 1.20 | 0.0 | 0.2 |

## 3. Top 6 numeric deltas (v18 -> new refs) and round-20 targets

| # | Delta (v18 vs new ref) | Magnitude | Round-20 concrete target |
|---|---|---|---|
| 1 | **Arch-opening mist absent in court**: p1 arch fog L 85.8 / RGB 70/89/106 vs v18_court L 26.3 / RGB 26/26/29 | ΔL **-59.5**, ΔR -43.7, ΔG -62.5, ΔB -77.1; strictTeal 9.6% -> 0.6% | arch_fog ROI L **65-85**, RGB **(60-70, 75-90, 90-106)**, B/R **1.45-1.55**, strictTeal **6-10%**; stone arch L **55-60**, RGB **(47,60,73)**, dark25 **15-20%** |
| 2 | **Cream fire-lit banners missing**: p2 banner ROI L 71.9, warm cloth 14.8% RGB 152/119/88 vs v18_court ROI L 25.8, warm cloth 1.0% RGB 143/91/41 (R/B 3.49) | ΔL ROI **-46.1**; cloth area **~15x** too small; R/B +1.76 too orange | 3 hanging banners in `(0.36,0.10)-(0.80,0.48)`; warm-cloth coverage **12-15%**, cloth RGB **(150,120,88)**, L **120-125**, R/B **1.7**, banner ROI L **65-72** |
| 3 | **Heroine too dark / too warm**: p3 body L 63.1, dark35 22.6%, B/R 1.32, face RGB 78/67/70 L 69.6 vs v18_court body L 46.9, dark35 59.5%, B/R 0.67, face RGB 19/30/36 L 28.2 | Δface L **-41.4**; dark35 **+36.9 pts**; ΔB/R **-0.65** | hero_body RGB **(56,64,74)**, L **60-65**, B/R **1.3**, dark25 **10-13%**, dark35 **20-25%**; face RGB **(78,67,70)**, L **65-70**, B/R **~0.9**; warm rim R/B **~2.0**, cool rim R/B **~0.67** |
| 4 | **Ridge lower band is bright snow instead of abyss**: p5/p7 lower y>=0.72 L 37.2 / 34.2 (RGB 22/40/54, 18/37/52) vs v18_ridge L 114.2 (RGB 94/118/139, snow 25%) | ΔL **+77 to +80**, Δdark25 **-18 to -28 pts** | lower band L **34-38**, RGB **(18-22, 37-40, 52-54)**, B/R **2.8-2.9**, dark25 **27-37%**, snow **<1%**; confine bright snow to a narrow ledge L **183-189** |
| 5 | **Teal ice too bright, too blue-white**: p5 ice ROI RGB 43/71/84 L 65.7 B/R 1.94 strictTeal 13.6%; p7 RGB 63/105/124 L 97.5 B/R 1.96 strictTeal 35.1% vs v18_ridge same p5 box RGB 110/135/160 L 131.1 B/R 1.46 snow 40.6% | ΔL **+65.4**, ΔR +66, ΔB +76, snow **+33 pts** | ice face RGB **(45-63, 71-105, 84-124)**, L **65-98**, B/R **1.9-2.0**, strictTeal **14-35%**, snow **<10%**; overall ridge strictTeal **5-10%**, cold **70-90%** |
| 6 | **Blizzard + lamp highlight energy too weak/cold on ridge**: p5/p6/p7 streaks@12 = 4.34 / 5.46 / 6.51 per 100px, lamp-cone bright170 R/B 1.08-1.24 with cone p99 ~238 vs v18_ridge streaks@12 0.99, bright170 R/B 0.76, cone p99 160 | streaks **4-6x too low**; ΔR/B **-0.32 to -0.48**; Δcone p99 **-78** | ridge streaks@12 **>=4.3/100px** (target 4.5-6.5, cand 9-10%); beam bright170 R/B **1.08-1.24**, p99 **235-240**, any-channel >250 **<0.4%**, clipped largest CC **<20 px** |

### Secondary guards (round 20)

- Keep courtyard warm pool near `p2`/`ref1`: warm CC **8.6-9.0%** frame, radEq **95-97 px**, `r<1.2radEq` **60-68%** warm; fire core RGB **152/100/60** (p2) vs ref1 180/132/88.
- Keep deep blacks in the non-mist areas: `ref1` %<12 **5.46%**, p10 **15.1**; v18_court %<12 **5.88%**, p10 **13.4** (acceptable), but do not raise global black floor while lifting arch mist.
- Overall courtyard target band between `ref1` (L 43.9) and `p1/p2/p3` (L 59.7-62.2): L **50-60**, B/R **1.1-1.4**, cold **35-65%**, warm **8-13%**, strictTeal **2-5%**.

## 4. Reproducibility

- Script: `/tmp/opencode/new_refs_numeric.py` (Python 3, PIL + numpy + scipy).
- Raw values: `/tmp/opencode/new_refs_numeric.json`.
- No source files were modified.
