# w20-world — Cream fire-lit banners + luminous blue-grey arch mist without milky ground

Branch `w12-world` @ `/tmp/opencode/wt/w12-world`, merged `master 21bbba7` (already up
to date). Owned/changed files: **only** `native/src/game/world.cpp` (+15 / -7);
`native/src/game/world.hpp` unchanged. Commit `66d826f`: "w20 world cream banners + arch mist".

Compile-check:
`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/game/world.cpp -o /tmp/opencode/w20_world.o`
→ exit 0, 67888 bytes (only the 2 pre-existing `-Wmisleading-indentation` warnings in
`core/image.hpp`).

## 1. Exact old → new constants (`native/src/game/world.cpp`)

| Location | Symbol | v19 (master `21bbba7`) | v20 final | Why |
|---|---|---|---|---|
| `init` ~134 | `materials[8].albedoTint` (banner cloth; **raw LINEAR** multiplier on `tex.banner` base `#5c4f3c` ≈ `(0.104,0.075,0.040)` linear) | `{0.26f,0.30f,0.38f}` | **`{3.00f,3.35f,3.95f}`** (~11.5x / 11.2x / 10.4x) | Firelit cloth reads warm cream instead of dark brown; blue-leaning raw tint offsets fire's `{1,.48,.15}` orange so cloth hits p2 RGB ≈(152,119,88), R/B ≈1.73, while moon-shadowed folds stay dark/slate rather than glowing |
| `stepAndDraw` ~844 | courtyard `lights.fogDensity` base | `.058f + g*.032f` | **`.025f + g*.032f`** | Removes the v19 `.058` milky wash from near/mid ground and stone; p10 19.5 → 16.4, %<12 1.51 → 4.00 |
| `stepAndDraw` ~845–846 | courtyard `lights.fogColor` | `{0.014f,0.0205f,0.030f}` | **`Vec3{0.021f,0.03075f,0.045f}`** (1.50x) | Blue-grey far mist / clear color (ACES+exposure sRGB 37/52/71, L 50 vs v19 25/36/51, L 35); ridge branch untouched |

Ridge fog/lights/abyss **byte-identical**: ridge keeps `.045f + g*.032f` and
`Vec3{0.0075f,0.0105f,0.016f}`. Ridge never draws mat 8 (`native/src/scene/ridge.cpp`
has no `kMatBanner` or mat-8 item; banner cloth is created only in
`native/src/scene/environment.cpp` for the courtyard), so the global mat-8 tint
cannot touch the ridge.

Preserved verbatim: fire point 0 range `5.2` / base intensity `7.2` (cap `8.5`),
fire point 1 `1.2` / range `2.8`, moon `1.2` / `{0.46,0.52,0.61}`, ambient `0.82`,
cool fill `points[2]` `{0.45,0.65,1.0}` / `0.8` / `2.5`, mat 9/11/12 v19 charcoal/skin
tints, mat 13 hair, mat 20 red scarf, mat 24 soft snow, eye mats 25–27,
`renderer.setAurora(0.75f)`, v18 God rays wiring, `drawPost(simTime,.34f,.050f)`,
exposure `1.38 - min(.14, g*.07)`, camera constants, fixed-substep simulation.

## 2. Measurement method

Exact engine renders: `./afterash shot <out>.png 6 768 432` (courtyard `t=6`) and
`AA_SCENE=ridge ./afterash shot <out>.png 2 768 432`, built via the plain `g++` Makefile
in scratch build dir `/tmp/opencode/w20_wbuild` (no `make` in the worktree). Stats use
`w20_world_score.py` (Rec.709 Luma; `warm=(R>G*1.15)&(G>B*1.2)&(R>60)`,
`cold=(B>R*1.15)&(B>40)`), plus:

* **mat-8 cloth mask** (15,689 visible px, bbox `x 0..332, y 170..312`): diagnostic
  render with `materials[8].albedoTint={0,8,0}` differenced against baseline.
* **arch(noCloth)**: `p1_arch_depth` `arch_fog` ROI (union of
  `(.12,.18)-(.38,.58)` and `(.50,.25)-(.70,.60)`) with mat-8 pixels excluded,
  so banner brightening cannot contaminate the mist metric.
* **arch void proxy** (83,053 px): dark far geometry below sky where a
  `{0.10,0.15,0.22}` fog render differs strongly (`ΔB>40`) from a no-fog render.

Shader fog is `ff = 1 - exp(-(density*dist)^2)` in linear HDR mixed toward `fogColor`
before ACES+exposure+sRGB, then display-grade/vignette; `renderer.clear` uses the same
`fogColor`, so sky through arches matches far-fogged ruins.

## 3. Task 1 — Cream banners sweep (exact renders)

Banner tint sweep at v19 fog (`{0.014,0.0205,0.030}` @ `.058`); `L62` =
`L(.62,.56,.46)` = raw `(0.349,0.276,0.181)`, the task's example. "Warm cloth" =
warm-predicate pixels within the 15,689 px mat-8 mask.

| `materials[8].albedoTint` (raw linear) | cloth all L / RGB | warm cloth px | warm cloth L / RGB / R/B | frame p10 | %<12 |
|---|---|---|---|---|---|
| v19 `{0.26,0.30,0.38}` | 29.0 / (35,28,24) | 64 | 46.2 / (62,43,31) / 2.02 | 19.5 | 1.51 |
| `L(.62,.56,.46)` `{0.349,0.276,0.181}` | 29.1 / (39,27,21) | 466 | 43.1 / (65,39,24) / 2.65 | 19.5 | 1.51 |
| `{0.8,1.0,1.4}` | 50.8 / (61,49,42) | 3909 | 64.4 / (80,62,46) / 1.73 | 19.6 | 1.51 |
| `{1.2,1.6,2.4}` | 68.0 / (78,66,58) | 3682 | 78.7 / (95,76,59) / 1.62 | 19.6 | 1.51 |
| `{2.0,2.6,3.6}` | 92.1 / (106,90,75) | 5716 | 101.8 / (122,98,76) / 1.61 | 19.7 | 1.50 |
| `{3.0,3.8,5.2}` | 117.1 / (134,114,95) | 6570 | 129.1 / (154,125,97) / 1.59 | 19.8 | 1.46 |
| `{3.3,3.7,4.7}` | 116.7 / (140,113,90) | 10047 | 126.2 / (155,121,92) / 1.68 | 19.8 | 1.46 |
| `{4.5,5.6,7.5}` | 149.0 / (171,145,119) | 8083 | 165.0 / (195,160,124) / 1.57 | 20.1 | 1.42 |
| `{6.5,8.0,10.5}` | 179.5 / (205,176,143) | 8432 | 190.3 / (224,185,144) / 1.55 | 20.3 | 1.40 |
| **`{3.00,3.35,3.95}` FINAL (at v20 fog)** | **117.8 / (143,114,85)** | **12074** | **124.4 / (153,120,87) / 1.76** | **16.4** | **4.00** |

`L(.62,.56,.46)` — the task's example — is only 1.34x v19 in linear R and still reads
dark brown (L 29), because `albedoTint` is a raw linear multiplier on an already-dark
linear banner texture (~0.10/0.075/0.040). Reaching p2 cream L 124 requires ~11x the
v19 linear tint; the blue-leaning R/B = 0.76 ratio keeps firelit R/B at 1.76 rather
than orange (v19's `L(.62,.56,.46)` gave R/B 2.65). Shadowed tail: 378 of 15,689 cloth
px (2.4%) at L 44.9 / RGB (57,42,34) — dark, no glow; residual warmth there is the
renderer's albedo-independent fire in-scatter haze (`renderer.cpp`), outside this file.
The 3 banners are courtyard-only, so the tint is safe globally.

**Banner ROI geometric ceiling (honest limitation):** p2's `banner_roi`
`(.36,.10)-(.80,.48)` contains only **599 of 55,432 px (1.08%) of mat-8 cloth** at
`t=6` — the 3 v19 banner poles project to norm `x .16-.43, y .39-.66` (left of the
fire), not `x .36-.80, y .10-.48`. Measured warm-cloth coverage in that ROI rises from
v19 0.94% to v20 **1.62%** (including adjacent firelit timber/stone), so 14.8% is
unreachable from `world.cpp` alone; closing it requires moving/enlarging the banner
poles in `environment.cpp` or reframing the camera. Cloth **color** (the world-owned
part) hits the p2 target.

## 4. Task 2 — `(fogColor, fogDensity)` frontier table (exact `afterash shot` renders)

Columns: full-frame L / p10 / %<12 / B/R / cold%; `arch(noCloth)` L / B/R; arch-void
proxy L / B/R; banner-ROI warm-pixel % / L / R/B; warm mat-8 cloth RGB @ L / R/B.

| ID | `fogColor` | density base | full L | p10 | %<12 | B/R | cold% | arch(noCloth) L / B/R | void L / B/R | ROI warm % / L / R/B | warm cloth RGB @ L / R/B |
|---|---|---:|---:|---:|---:|---:|---:|---|---|---|---|
| `v19_base` | `(0.014,0.0205,0.030)` | .058 | 41.54 | 19.5 | 1.51 | 0.955 | 31.47 | 33.6 / 1.23 | 28.1 / 1.78 | 0.94% / 97.8 / 2.81 | 62,43,31 @46 / 2.02 |
| `final_d025` | `(0.018,0.026,0.038)` | .025 | 46.58 | **15.7** | **4.69** | 0.881 | 34.21 | 33.0 / 1.14 | 25.9 / 1.67 | 1.68% / 107.6 / 2.14 | 159,123,89 @128 / 1.78 |
| `final_d030` | `(0.018,0.026,0.038)` | .030 | 46.82 | 16.8 | 3.62 | 0.889 | 35.48 | 33.4 / 1.15 | 26.9 / 1.69 | 1.66% / 107.2 / 2.15 | 158,122,89 @127 / 1.77 |
| `final_d035` | `(0.018,0.026,0.038)` | .035 | 47.05 | 17.9 | 2.72 | 0.899 | 37.19 | 33.9 / 1.17 | 27.9 / 1.70 | 1.62% / 106.5 / 2.16 | 157,121,89 @126 / 1.77 |
| `final_d040` | `(0.018,0.026,0.038)` | .040 | 47.25 | 18.9 | 2.13 | 0.908 | 38.90 | 34.4 / 1.19 | 28.9 / 1.72 | 1.60% / 105.9 / 2.15 | 156,120,88 @126 / 1.76 |
| `final_d045` | `(0.018,0.026,0.038)` | .045 | 47.40 | 19.9 | 1.70 | 0.917 | 40.59 | 34.9 / 1.21 | 29.8 / 1.74 | 1.56% / 105.3 / 2.17 | 155,119,88 @125 / 1.76 |
| `final_d050` | `(0.018,0.026,0.038)` | .050 | 47.51 | 20.9 | 1.39 | 0.926 | 42.08 | 35.5 / 1.22 | 30.6 / 1.75 | 1.53% / 104.6 / 2.17 | 153,119,88 @124 / 1.75 |
| `ds135_d025` | `(0.0189,0.02768,0.0405)` | .025 | 47.03 | 16.0 | 4.44 | 0.884 | 35.96 | 33.4 / 1.14 | 26.7 / 1.66 | 1.68% / 107.9 / 2.14 | 159,123,90 @128 / 1.78 |
| `ds135_d045` | `(0.0189,0.02768,0.0405)` | .045 | 47.98 | 20.5 | 1.56 | 0.923 | 43.19 | 35.6 / 1.21 | 30.9 / 1.73 | 1.54% / 105.5 / 2.16 | 155,120,88 @125 / 1.75 |
| `ds170_d025` | `(0.0238,0.03485,0.051)` | .025 | 49.89 | 17.1 | 3.43 | 0.904 | 42.27 | 36.0 / 1.16 | 31.7 / 1.61 | 1.67% / 108.0 / 2.14 | 159,123,90 @128 / 1.77 |
| `ds170_d045` | `(0.0238,0.03485,0.051)` | .045 | 51.43 | 22.7 | 1.11 | 0.945 | 50.18 | 39.2 / 1.24 | 37.0 / 1.67 | 1.49% / 106.0 / 2.17 | 156,121,90 @126 / 1.74 |
| `hi200_d020` | `(0.028,0.041,0.060)` | .020 | 51.87 | 16.5 | 4.03 | 0.901 | 42.09 | 37.4 / 1.14 | 34.6 / 1.53 | 1.67% / 108.6 / 2.14 | 160,124,90 @129 / 1.77 |
| `hi250_d025` | `(0.035,0.05125,0.075)` | .025 | 56.01 | 19.4 | 2.12 | 0.948 | 48.15 | 41.5 / 1.20 | 42.4 / 1.58 | 1.60% / 108.6 / 2.15 | 160,124,91 @129 / 1.76 |
| `sw_s220_d038` | `(0.0308,0.0451,0.066)` | .038 | 55.90 | 23.1 | 1.10 | 0.950 | 51.91 | 42.8 / 1.23 | 43.8 / 1.57 | 1.45% / 108.7 / 2.18 | 165,126,94 @132 / 1.74 |
| `mid_d025` | `(0.021,0.03075,0.045)` | .025 | 47.99 | 16.4 | 3.99 | 0.896 | 39.06 | 34.4 / 1.15 | 28.7 / 1.64 | 1.63% / 106.3 / 2.16 | 154,120,88 @125 / 1.76 |
| `mid_d028` | `(0.021,0.03075,0.045)` | .028 | 48.21 | 17.2 | 3.31 | 0.902 | 40.37 | 34.7 / 1.16 | 29.5 / 1.65 | 1.61% / 106.3 / 2.16 | 154,119,87 @124 / 1.76 |
| `mid_d032` | `(0.021,0.03075,0.045)` | .032 | 48.48 | 18.1 | 2.58 | 0.911 | 42.16 | 35.2 / 1.18 | 30.4 / 1.67 | 1.56% / 105.8 / 2.18 | 153,119,87 @124 / 1.76 |
| `mid_d036` | `(0.021,0.03075,0.045)` | .036 | 48.72 | 19.1 | 2.10 | 0.919 | 43.94 | 35.8 / 1.19 | 31.4 / 1.69 | 1.54% / 105.4 / 2.19 | 153,118,87 @123 / 1.75 |
| **`FINAL`** | **`(0.021,0.03075,0.045)`** | **.025** | **47.97** | **16.4** | **4.00** | **0.896** | **39.06** | **34.3 / 1.15** | **28.7 / 1.64** | **1.62% / 106.4 / 2.16** | **153,120,87 @124 / 1.76** |

Frontier reading / why final deviates from the suggested `.045–.050` density:

* At the suggested fogColor `(0.018,0.026,0.038)` and `.045–.050` density, p10
  **rises** to 19.9–20.9 and %<12 falls to 1.4–1.7 (worse than v19's 19.5 / 1.51):
  the `.058`-era density fogs near/mid ground and stone into a milky wash. That fails
  "without lifting p10" / "without milky ground", so density is cut to `.025`.
* `fogColor` controls the far-mist/sky floor (fully-fogged sRGB for `(0.021,0.03075,0.045)`
  = 37/52/71, L 50; for v19 `(0.014,0.0205,0.030)` = 25/36/51, L 35), while `density`
  controls near/mid lift (at 12.5 m: `.058 → ff .409`, `.045 → .271`, `.025 → .089`;
  at 25 m: `.058 → .896`, `.025 → .335`). Higher `fogColor` + lower `density` is the
  only way to brighten far blue-grey ruins behind the arches while keeping foreground
  blacks: e.g. `hi200_d020` `(0.028,0.041,0.060)` @ .020 gives void L 34.6 with
  p10 16.5 / %<12 4.03, and `hi250_d025` gives void L 42.4 / B/R 1.58 (hitting the
  arch-opening L 42–48 target) but lifts sky/clear color to a flat grey-blue
  (full L 56.0, cold 48.2).
* Final `(0.021,0.03075,0.045)` @ `.025` is the balance: matches the dark-ground
  targets (p10 16.4 vs ref1 15.1, %<12 4.00 vs ref1 5.07), lifts far-mist/clear
  color ~1.5x over v19 (blue-grey ruins now read through arch openings) and keeps
  cold 39.06 / full L 47.97 between ref1 (35.02 / 43.9) and p1 (83.5 / 59.7).
  The `p1_arch_depth` arch ROI still averages L 34.3 (B/R 1.15) / void proxy 28.7
  (B/R 1.64), below p1's 85.8 (generated refs are ~1.5x brighter overall — do not
  chase p1 exposure) and ref1's 45.3; reaching 42–48 requires 2.2–2.5x fogColor,
  which flattens the sky and reintroduces the milky look. This is an honest
  world-only frontier: the remaining arch-mist gap is coupled to sky brightness
  via `renderer.clear({fogColor})`, which is outside world.cpp's control.

## 5. Measured deltas v19 → v20 (exact same source tree, `t=6`)

| Metric | v19 base | v20 final | Δ | ref1 / p2 target |
|---|---:|---:|---:|---|
| full-frame L mean | 41.54 | **47.97** | +6.43 | ref1 44.0 |
| p10 | 19.5 | **16.4** | **−3.1** | ref1 15.0 (ask 15–16) |
| %<12 | 1.51% | **4.00%** | **+2.49 pp** | ref1 5.07% (ask 4–6) |
| B/R | 0.955 | 0.896 | −0.059 | ref1 1.092 |
| warm% / cold% / strictTeal% | 12.49 / 31.47 / 1.29 | 16.37 / 39.06 / 1.73 | +3.88 / +7.59 / +0.44 | ref1 10.34 / 35.02 / 0.17 |
| mat-8 cloth mean L / RGB | 29.0 / (35,28,24) | **117.8 / (143,114,85)** | +88.8 | — |
| warm mat-8 cloth px / L / RGB / R/B | 64 / 46.2 / (62,43,31) / 2.02 | **12074 / 124.4 / (153,120,87) / 1.76** | 189x px, +78.2 L | p2 14.8% ROI / L 124 / (152,119,88) / 1.73 |
| banner ROI warm cloth % | 0.94% | **1.62%** | +0.68 pp | p2 14.8% (geometry ceiling 1.08% mat8) |
| `arch_fog` ROI L / B/R (with cloth) | 32.8 / 1.12 | 49.7 / 0.88 | +16.9 / −0.24 | p1 85.8 / 1.53; ref1 45.3 / 1.39 |
| `arch(noCloth)` L / B/R | 33.6 / 1.23 | 34.3 / 1.15 | +0.7 / −0.08 | ref1 45.3 / 1.39 |
| arch-void proxy L / B/R | 28.1 / 1.78 | 28.7 / 1.64 | +0.6 / −0.14 | — |
| stone_arch L / dark25% | 31.3 / 21.5% | 34.7 / 14.9% | +3.4 / −6.6 pp | p1 58.2 / 17.1% |
| warm CC % / radEq px | 11.52% / 110.3 | 14.97% / 125.7 | +3.45 pp / +15.4 px | p2 8.59% / 95.0; ref1 8.96% / 97.3 |

Note on warm-pool metrics: fire range `5.2` and base intensity `7.2` are unchanged;
the warm connected component grows because the now-cream banners adjacent to the
fire/timber join the fire's warm CC. `coreRGB` stays `(154,101,48)` (v19 `(150,99,49)`).

## 6. Verification

* **Compile:** `/tmp/opencode/w20_world.o` (above) exit 0.
* **Determinism:** two consecutive `afterash shot ... 6 768 432` renders SHA-256
  identical (`a61c79eb305001da`). No new RNG draws or time sources.
* **Ridge byte-identical:** `AA_SCENE=ridge` `t=2` SHA-256 `554bf23e45b4da31`
  equals the v19 baseline render (L 60.05, p10 15.4, %<12 2.08, B/R 1.542,
  cold 44.83). Only `world.cpp` courtyard overrides and mat 8 changed; ridge
  fog/lights/abyss and mat 8 usage are untouched.
* **Preserved:** all constants listed in §1; no changes to `.hpp`, `renderer.cpp`,
  `environment.cpp`, `ridge.cpp`, `main.cpp`, camera or assets.
