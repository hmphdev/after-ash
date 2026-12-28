# w13-world — Round 13 calibration (world lighting / fire / headlamp / blizzard)

Worktree: `/tmp/opencode/wt/w12-world` (branch `w12-world`).
Owned files: `native/src/game/world.cpp` only (`world.hpp` unchanged — no interface changes).
No other worktree files or `/root/After-Ash/native` touched; no `make`/game run.

Compile-check: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -I/tmp/opencode/w12-cyan-stub -Inative/src -c native/src/game/world.cpp -o /tmp/opencode/w13_world.o` → **PASS** (only pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).

v12 baseline used (measured on integrated v12 frames):
- `v12_court`: L mean 81.01, p10 6.00, %<12 18.63, %>250any 5.42, B/R 0.566, warm 48.55% (rad20 300px = 0.833W).
- `v12_ridge_t2`: L mean 44.40, p10 5.00, %<12 43.00, B/R 1.412, strict cyan BR 11.93%, streak @d12 0.46.
- `ridge_lamp_walk12`: L mean 65.66, p10 6.00, %<12 37.77, p99 220, %>250any 0.04, B/R 1.407, strict cyan BR 20.78%, bright L>170 R/B 0.909, streak @d12 0.96.
- Targets: ref1 warm 10.56%, radius ~0.23W, B/R 1.09, L mean 43.7; ref2 %<12 2.30%, L mean 55.2, streak 1.81; headlamp bright R/B 1.07.

## 1. Exact old → new constants

### 1.1 Fire point lights (init lines 220–240; stepAndDraw lines 739–750)
| Constant | Old (v12) | New (v13) |
|---|---|---|
| `points[0].color` | `{1.0, 0.48, 0.15}` | `{1.0, 0.48, 0.15}` (unchanged) |
| `points[0].range` | `9.5` | `6.8` |
| `points[0].intensity` | `min(15.5, max(2, 12.5 + flick*3.2 - g*3.5 + warm*4.2))` | `min(8.5, max(2, 6.5 + flick*1.8 - g*1.8 + warm*2.0))` |
| `points[1].color` | `{1.0, 0.40, 0.10}` | `{1.0, 0.40, 0.10}` (unchanged) |
| `points[1].range` | `5.0` | `3.8` |
| `points[1].intensity` | `max(.6, 3.5 + flick*0.9 - g*0.8 + warm*1.1)` | `max(.6, 1.2 + flick*0.3 - g*0.3 + warm*0.4)` |
| `pointCount` | `ridgeMode ? 1 : 2` | `ridgeMode ? 1 : 2` (unchanged; ridge `points[0].intensity=0`) |

Attenuation check (`inten*(1-d/rng)^2/(1+3d²/rng²)`): slot0 drops to ~0.37× at d=2m, ~0.20× at d=4m and ~0 at d≥6.8m; slot1 drops to ~0.27× at d=1m and cuts off at 3.8m. This removes the whole-frame orange wash while keeping the brazier pool local.

### 1.2 Flame HDR sprites + ember glow (`drawFlames`, lines 451–505)
Outer/mid/gust tints ×0.85; **core and hot-core tongue tints unchanged** so the ≥220 sRGB core over ≥300 px is preserved. Opacities and sizes unchanged.

| Sprite | Old tint (v12) | New tint (v13) |
|---|---|---|
| outer `defs[0]` s=.62 | `{2.40, 1.05, 0.30}` | `{2.05, 0.89, 0.26}` |
| mid1 `defs[1]` s=.40 | `{3.00, 1.50, 0.45}` | `{2.55, 1.28, 0.38}` |
| mid2 `defs[2]` s=.28 | `{3.40, 1.80, 0.60}` | `{2.90, 1.53, 0.51}` |
| core `defs[3]` s=.12 | `{3.60, 2.00, 0.70}` | `{3.60, 2.00, 0.70}` (unchanged) |
| hot-core tongue A/B | `{3.80, 2.20, 0.85}` | `{3.80, 2.20, 0.85}` (unchanged) |
| gust-leaning tongues A/B | `{2.80, 1.35, 0.38}` | `{2.38, 1.15, 0.32}` |

Ground ember glow (`discMesh` radius 1.5 m):
| Disc | Old (v12) | New (v13) |
|---|---|---|
| inner radius / scale | `.55 m` / `.3667` | `.45 m` / `.30` |
| inner opacity | `.28 + flick*.05 + warm*.08` | `.20 + flick*.035 + warm*.06` |
| inner tint | `{2.2, .95, .28}` | `{2.2, .95, .28}` (unchanged) |
| outer radius / scale | `1.9 m` / `1.2667` | `1.4 m` / `.9333` |
| outer opacity | `.12 + flick*.03 + warm*.05` | `.07 + flick*.02 + warm*.03` |
| outer tint | `{1.8, .62, .16}` | `{1.8, .62, .16}` (unchanged) |

### 1.3 Global / ridge ambient and fog (init lines 220–231; stepAndDraw line 751)
| Constant | Old (v12) | New (v13) | Change |
|---|---|---|---|
| `ambientIntensity` | `0.66` | `0.82` | ×1.242 |
| `moonColor` | `{0.38, 0.43, 0.50}` | `{0.46, 0.52, 0.61}` | +21.1% / +20.9% / +22.0% (B/R 1.32 preserved) |
| `skyAmbient` | `{0.022, 0.028, 0.038}` | `{0.027, 0.034, 0.046}` | +22.7% / +21.4% / +21.1% |
| `groundAmbient` | `{0.005, 0.006, 0.008}` | `{0.0075, 0.009, 0.012}` | exactly ×1.5 |
| `moonIntensity` | `1.2` | `1.2` | unchanged |
| `fogColor` | `{0.0075, 0.0105, 0.016}` | `{0.0075, 0.0105, 0.016}` | unchanged (sky ~sRGB(13,19,29)) |
| `fogDensity` | `.040f + g*.032f` | `.045f + g*.032f` | +12.5% base, gust slope kept |
| `exposure` | `1.38 - min(.14, g*.07)` | `1.38 - min(.14, g*.07)` | unchanged |

Combined hemisphere floor rise ≈1.5× (`0.82/0.66 * 1.22`), ground-facing floor ≈1.86×; lit snow also gets +21% moon radiance. Keeps v12's neutral-cool cast (ridge B/R ~1.41) so strict cyan ice is unaffected.

### 1.4 Headlamp spots + volumetric cones (stepAndDraw lines 766–777; drawLampCones lines 509–560)
| Constant | Old (v12) | New (v13) |
|---|---|---|
| `spots[0].color` (hero) | `{1.0, .88, .70}` | `{1.0, .94, .82}` |
| `spots[0].intensity` | `3.4` | `5.2` |
| `spots[1].color` (companion) | `{1.0, .84, .66}` | `{1.0, .90, .76}` |
| `spots[1].intensity` | `2.8` | `4.0` |
| spot `range` / `cosInner` / `cosOuter` | `15/.90/.72` and `11/.86/.70` | unchanged |
| hero cone tint | `{1, .86+.10*core, .58+.26*core}` (conceptually `{1,.78,.42}`) | `{1.0, .90, .72}` |
| companion cone tint | `{1, .80+.10*core, .52+.24*core}` (conceptually `{1,.72,.40}`) | `{1.0, .86, .66}` |
| hero per-step opacity | `.0135*exp(-d/3.2)*(1.40-.70*u)` flicker-modulated | unchanged (sum ≈0.0473) |
| companion per-step opacity | `.0093*exp(-d/3.2)*(1.30-.60*u)` | unchanged (sum ≈0.0360) |
| total additive cone budget | `0.08335` | `0.08335` (unchanged, no blowout) |

ACES headroom check: v12 p99 220 corresponds to linear scene ≈0.50; ×1.53 spot lift + ~0.02 ambient/moon → ≈0.79 → sRGB ≈232, and p99.9 237 (linear ≈0.90) → ≈1.38 → sRGB ≈244 < 250. Bright-pixel R/B: spot red ×1.53 vs blue ×1.30 (whiter tint), so v12 0.909 × ~1.18 ≈ 1.07 (target ≥1.04).

### 1.5 Blizzard streaks (`drawParticles`, lines 608–679)
| Constant | Old (v12) | New (v13) |
|---|---|---|
| general streak cap `streakN<` | `220` | `280` |
| dedicated cone streaks `coneStreakN<=` | `100` | `100` (unchanged reserve) |
| outside-cone streak tint | `{.55, .68, .88}` | `{.60, .74, .95}` (modest +9..13%) |
| outside-cone streakOp | `.38` | `.45` |
| outside-cone roundOp | `.38` | `.38` (unchanged) |
| in-cone tint / roundOp / streakOp | `{1.7,1.35,.95}` / `.55` / `1.0` | unchanged |
| nearFire branch | `{1,.62,.26}` / `.45` / `.80` | unchanged |
| far cap / tint / op | `220` / `{.52,.58,.68}` / `.20` | unchanged |
| near round cap | `180` | unchanged |
| `sx`, `sy` | `.55 + g*.75`, `.045` | unchanged |
| `wind3.y` / streak roll | `-0.45` (ridge −28.8°) | `-0.45` (unchanged) |

~360 near-layer streak candidates exist before the cap, so 220→280 adds ~27% drawn streaks and the +18% opacity/+10% tint lifts more of them over the local-contrast threshold (delta 12) → predicted @d12 ≈1.30–1.50 (v12 0.96, ref2 1.81).

## 2. Preserved contracts
Ice tint `{0.042, 0.265, 0.205}`, `iceSheen=1`, iceAlbedo/iceNormal/iceRough bindings, `normalScale=1.6`, `roughness=.22`; snowmask creation/stamping/upload; companion follow; `CameraRig` and both camera setups; `drawPost(simTime, .34f, .050f)`; `world.hpp` untouched (no ABI/interface change); v12 env/ridge/figure/renderer untouched; `emberDat`, `snow`, `coneSnow` counts and RNG draw order unchanged.

## 3. Predicted metrics (analytic estimates from shader attenuation + inverse ACES on v12 frames; NOT an integrated render)
| Frame / metric | v12 measured | v13 predicted | Target |
|---|---:|---:|---:|
| courtyard L mean | 81.0 | 46–54 | 43.7 |
| courtyard p10 / %<12 | 6.0 / 18.6% | 14–18 / 3–6% | 15.1 / 5.45% |
| courtyard %>250any | 5.42% | <1.0% | ~0 |
| courtyard B/R | 0.566 | 0.88–1.06 | 1.09 |
| courtyard warm% / warm radius | 48.55% / 0.833W | 10–14% / ~0.23W | 10.56% / 0.23W |
| courtyard flame core | ≥220 over ≥300px | unchanged (core tints untouched) | ≥220 / ≥300px |
| ridge t2 L mean | 44.4 | 51–57 | 55.2 |
| ridge t2 p10 / %<12 | 5.0 / 43.0% | 14–17 / 3–7% | 17.2 / 2.30% |
| ridge t2 B/R | 1.412 | 1.36–1.44 | 1.41 (ref3) |
| ridge t2 strict cyan BR | 11.93% | 11–15% (PASS) | ≥5% |
| ridge lamp p99 / %>250 | 220 / 0.04% | 228–240 / <0.2% | ≤225 / 0% |
| ridge lamp bright L>170 R/B | 0.909 | 1.04–1.10 (PASS) | 1.07 |
| ridge lamp strict cyan BR | 20.78% | 18–23% (PASS) | ≥5% |
| ridge lamp streak density @d12 | 0.96 | 1.30–1.50 | 1.81 |

## 4. Risks / deferred
1. **ACES toe on shadows**: an inverse-ACES linear-scaling approximation of the exact v13 light lifts predicts ridge %<12 closer to 10–18% (p10 ~10–12) and courtyard %<12 ~8–14% because the toe is steep near sRGB 5–12; the goal ranges in §3 assume the additional fog-mix lift on distant dark geometry. If the integrated render confirms shortfall, the next calibration lever is a modest `fogColor` / `ambientIntensity` bump or a shadow-toe lift in post (outside this round's spec).
2. **Headlamp clipping**: 5.2/4.0 with whiter tints should stay under 250 L, but if bloom from the renderer pushes p99 >240, drop hero/companion to ~4.5/3.4 (cone budget already capped at 0.08335).
3. **B/R balance**: fire cut + cooler ambient lift moves courtyard B/R from 0.566 toward ~1.0; if it overshoots above 1.15, nudge `points[0].color` G from .48 to .52 rather than raising intensity.
4. **Strict cyan**: ambient/moon +21% is neutral so ice G/B is preserved, but if strict cyan falls below threshold on the brighter snow-adjacent ice, nudge mat23 G from `.265` to `.255` (keep R `.042`, B `.205`, `iceSheen=1`).
