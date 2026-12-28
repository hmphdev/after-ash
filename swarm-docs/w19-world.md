# w19-world — Misty arch depth + heroine cool/dark read

Branch `w12-world` @ `/tmp/opencode/wt/w12-world`; merged `master 9cc98d8` fast-forward
(no conflicts), committed `d1c7f82`. Owned/changed files: **only**
`native/src/game/world.cpp` (+29 / -10). `native/src/game/world.hpp` unchanged
(no new members needed — cool fill reuses existing `Lights::points[2]`).

Compile-check: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/game/world.cpp -o /tmp/opencode/w19_world.o` → exit 0, 67888 bytes (only the 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).

## 1. Exact old → new constants (`native/src/game/world.cpp`)

| Location | Symbol | v18 | v19 | Why |
|---|---|---|---|---|
| `init` ~150 | mat 9 hero coat `albedoTint` | `L(0.10,0.11,0.14)` | **`L(0.055,0.065,0.085)`** | requested charcoal shift (linear ~0.27x) |
| `init` ~152 | mat 11 dark cloth (dominant coat body/trim in `buildFigure(9,11,...)`) | `L(0.16,0.18,0.22)` (both scenes) | **`ridgeMode ? L(0.16,0.18,0.22) : L(0.08,0.09,0.11)`** | mat 9 is only vest/yoke/epaulettes; mat 11 covers most of the torso. Courtyard darkened; ridge mat 11 byte-identical to v18 |
| `init` ~153 | mat 12 skin | `L(0.58,0.43,0.32)` | **`L(0.52,0.44,0.40)`** | less orange under fire, cool-pale |
| `init` ~300 | `lights.fogColor` | `{0.0075,0.0105,0.016}` | unchanged as ridge default; courtyard overridden per frame | ridge dark abyss preserved |
| `stepAndDraw` ~839 | courtyard `lights.fogColor` (override) | `{0.0075,0.0105,0.016}` | **`{0.014, 0.0205, 0.030}`** (~1.87x / 1.95x / 1.88x) | blue-grey mist through arches; ridge keeps old value |
| `stepAndDraw` ~838 | `lights.fogDensity` | `.045f + g*.032f` (both) | **`(ridgeMode ? .045f : .058f) + g*.032f`** | courtyard-only depth layering; ridge identical |
| `stepAndDraw` ~853 | `lights.pointCount` | `(ridgeMode && lampOn) ? 4 : (ridgeMode ? 1 : 2)` | **`(ridgeMode && lampOn) ? 4 : (ridgeMode ? 1 : 3)`** | activate slot 2 in courtyard only |
| `stepAndDraw` ~878 | courtyard `lights.points[2]` (new) | unused (`intensity=0`) | **`pos = heroPos + {0.85, 1.40, 0.55}`, `color={0.45,0.65,1.0}`, `intensity=0.8f`, `range=2.5f`** | soft cool moon rim/fill on heroine's shaded (moon-facing) side; guarded by `!ridgeMode` |

Unchanged by design: fire slot 0 range `5.2` / base intensity `7.2` (cap `8.5`), fire slot 1 `1.2`,
`lights.moonIntensity=1.2`, `moonColor={0.46,0.52,0.61}`, mat 13 hair, mat 20 red scarf,
mat 24 soft snow, eye mats 25–27, exposure `1.38 - min(.14, g*.07)`.

## 2. Fog simulation + measured frame metrics

Shader fog is `ff = 1 - exp(-(density*dist)^2)` in linear HDR, mixed toward `fogColor`
before ACES+exposure(1.38)+sRGB (`renderer.cpp:29,599`), then display-grade/vignette in
`drawPost`. Clear color uses the same `fogColor`, so sky through arch openings matches
fully-fogged geometry.

| Linear `fogColor` | ACES+exposure sRGB (pre-post) |
|---|---|
| v18 `{0.0075,0.0105,0.016}` | (12.8, 18.9, 28.9) |
| **v19 `{0.014,0.0205,0.030}`** | **(25.4, 36.4, 50.8)** |
| suggested ceiling `{0.016,0.024,0.036}` (tested, rejected) | (28.9, 41.9, 59.1) |

`ff` at camera→arch depth (~12.5 m): `.045 → .271`, **`.058 → .409`** (+13.8 pp mist);
at 20 m: `.555 → .740`; at 35 m: `.916 → .984`. So arch voids lift from near-black to
blue-grey mist while near foreground (5 m) only gains +3.2 pp fog — depth layering is
preserved rather than a flat wash.

Measured on exact engine renders (`afterash shot ... 6 768 432`, 601-weighted Luma,
`warm=(R>G*1.15)&(G>B*1.2)&(R>60)`, `cold=(B>R*1.15)&(B>40)`):

| Frame | L mean | p10 | %<12 | B/R | warm% | cold% |
|---|---|---|---|---|---|---|
| v18 court (base) | 35.23 | 13.0 | 6.22 | 0.953 | 8.37 | 13.89 |
| **v19 court (final)** | **39.75** | **19.0** | **1.21** | **1.079** | **8.10** | **31.83** |
| ref1 (coordinator) | 44.0 | 15.0 | 5.07 | 1.092 | 10.34 | 35.02 |
| p1_arch_depth (new ref) | 59.13 | 25.0 | 0.68 | 1.540 | 0.00 | 83.46 |
| v18 ridge / v19 ridge | 59.38 / 59.38 | 15.0 | 1.26 | 1.542 | 0.01 | 44.83 |

Sweep frontier (for coordinator context): pushing `fogColor` all the way to
`{0.016,0.024,0.036}` at `.058` gives L 42.10, B/R 1.120, warm 8.1 but cold 44.4 and
p10 21 — too milky vs the 20–30% cold / 14–16 p10 ask. Final `{0.014,0.0205,0.030}`
at `.058` is the balance: L mean ~40, cold ~32 (approaching ref1 35), B/R 1.079
(≈ref1 1.092), warm 8.10 in band, %<12 1.21 ≤7. The one residual trade-off is **p10 19
vs ref1 15**: this renderer's distance fog mixes into mid-distance ground/stone, so any
fog bright enough to lift arch mist also lifts the 10th-percentile luminance; there is no
fog-only setting that reaches both L≈40–44 and p10≈15 simultaneously.

## 3. Heroine read — measured gain and remaining blocker

Hero box (`x 435..495, y 190..355`) v18 → v19:
mean RGB `[91.0, 60.7, 39.9]` → `[85.3, 57.5, 40.4]`, **B/R 0.439 → 0.474**, L 65.7 → 62.2.
Cool point + darker albedo measurably cools and darkens the figure, and arch openings now
read blue-grey mist visually (confirmed against `v18_court.jpg`, `p1_arch_depth.jpg`,
`p11_swatches.jpg`, `p3_heroine.jpg`).

**Honest limitation:** heroine still reads warm brown/tan rather than p3's near-black
charcoal. Diagnostic renders proved why: zeroing mat 9 albedo (0.10 → 0.010) changes the
850 coat pixels only from `[101,63,31]` to `[128,82,41]` in absolute terms / ~3 RGB net,
and zeroing fire intensity drops them to `[15,15,17]`. The dominant orange is **albedo-independent**
fire illumination in the renderer: `col += uPointColor[0]*att*0.025` in-scatter haze
(`renderer.cpp:504`, unshadowed by fire visibility) plus fire GGX specular, bloom and the
post warm-highlight split-tone. That is outside the files owned here, and fire range/intensity
may not be touched (warm pool radEq 80.9 vs ref1 97.3). **Round-20 recommendation for the
renderer agent:** gate/scale that albedo-independent fire haze by albedo or fire-shadow
visibility, or add a charcoal-preserving shadow-side term; world-side mat 9/11/12 and the
cool point are already in place to take advantage of it.

## 4. Verification / preserved v18 work

- **Compile:** `/tmp/opencode/w19_world.o` OK (above).
- **Determinism:** two consecutive courtyard `t=6` renders SHA-256 identical
  (`c71c53d7f3a05526`). No new RNG draws or time sources; cool point derived from
  deterministic `heroPos`.
- **Ridge dark abyss:** `AA_SCENE=ridge` `t=2` stats identical to v18 (L 59.38, p10 15.0,
  %<12 1.26, B/R 1.542); only 175 pixels differ (the distant tiny heroine's mat 9/12
  darkening; mat 11 and all ridge fog/lights untouched).
- **Preserved:** locked landscape/ridge `CameraRig` constants, fire shadow pass
  (158° / near .06 / far 9), moon PCF shadow pass, height/normal/roughness bindings,
  `renderer.setAurora(0.75f)`, v18 God rays wiring (`projectGodRayUv`, strength .80,
  tint {1,.62,.30}), mat24 soft snow, courtyard companion/rope hidden, streaks
  (`camRight`/`camUp`), `drawPost(simTime,.34f,.050f)`, and fixed-substep simulation.
