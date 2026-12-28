# w21-world — blizzard density, warm cream lamp beam, ridge exposure, bluer sky clear

Branch `w12-world` @ `/tmp/opencode/wt/w12-world`; merged `master 36590f2` first
(fast-forward, our owned files untouched by master). Commit `1af585f`:
**"w21 world blizzard lamp ridge exposure"**. Owned/changed files:
`native/src/game/world.cpp` (+69 / -44) and `native/src/game/world.hpp` (+3,
one private `Vec3 camEye` member). No `renderer.cpp` / shader edits.

Compile-check:
`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/game/world.cpp -o /tmp/opencode/w21_world.o`
→ exit 0 (only the 2 pre-existing `-Wmisleading-indentation` warnings in
`core/image.hpp`). Full test binary compiled in scratch `/tmp/opencode/w21_final_build`
(no `make` in worktree); exact `afterash shot` / `script` renders.

## 1. Exact old → new constants (`world.cpp`, v20 `36590f2` → v21)

| Location | Symbol / expression | v20 | v21 | Why |
|---|---|---|---|---|
| `init` ~259 | `snow.reserve`, loop count | `2400` | **`ridgeMode ? 4800 : 2400`** | 2× ridge candidate pool; extras draw from dedicated `Rng extraRng(seed ^ 0x5EEDB10Aull)` so the first 2400 rng draws and `emberDat` stay byte-identical; courtyard frozen |
| `init` ~300 | `lights.moonIntensity` | `1.2f` | **`ridgeMode ? 0.65f : 1.2f`** | Ridge cold light gives way to the warm lamp beam so `bright>170` R/B warms from 0.84 to 1.18 and lower-band snow falls below 1% |
| `init` ~306 | `lights.ambientIntensity` | `0.82f` | **`ridgeMode ? 0.55f : 0.82f`** | Same; courtyard unchanged |
| `drawLampCones` ~630 | hero cone base `op` | `.0135f` | **`.0060f`** | Halves additive stacking on top of the warm spot (no white clip blob) |
| `drawLampCones` ~632 | hero cone `tint` | `{1.0f, 0.72f, 0.38f}` | **`{1.0f, 0.66f, 0.26f}`** | Warm cream haze |
| `drawLampCones` ~650 | companion cone `tint` | `{1.0f, 0.68f, 0.34f}` | **`{1.0f, 0.62f, 0.22f}`** | Warm cream haze (op `.0093f` kept) |
| `drawParticles` ~696 | streak roll | single `streakRoll` (`wind3.y=-1.0f`) | **`streakRoll` + `streakRollShallow` (`wind3s.y=-0.20f`, ≈−12° ridge) + `streakRollFor(idx)` jitter `sin(idx*12.9898f+1.7f)*0.122f` (±7°), shallow on `(idx%2)==0`** | Breaks mechanical parallelism; short axis-aligned elongated CCs register in `streaks@12` detectors |
| `drawParticles` ~734 | cone streak predicate / size / op | `(i%3)==0`, `<160`, `sx .30+g*.35`, `sy .080f`, `op 1.0f` | **`(i%2)==0`, `<260`, `sx .24+g*.20`, `sy .085f`, `op .90f`** | ~210 cone streak candidates, cream-bright without clipping |
| `drawParticles` ~768 | cold outside-cone `streakOp` | `.45f` | **`.60f`** (`tint {.60f,.74f,.95f}` unchanged) | Dark-sky dashes read against navy |
| `drawParticles` ~779 | general streak predicate | `(i%4)==0 && p.p.y<14.f && streakN<420` | **`ridgeMode ? ((i%2)==0 && p.p.y<18.f && streakN<1500 && (p.p-camEye).length()>4.5f) : (v20 expression)`** | Full ridge wrap band + near-lens cull (added `camEye` in `.hpp`, set alongside `camPos` in `stepAndDraw`) prevents close particles ballooning into large blotches |
| `drawParticles` ~782 | ridge general `sx` / `sy` | `0.30+g*0.35`, `0.080f` | **`(0.24f+g*0.28f)*(0.65f+0.70f*(i&15)/15.f)`, `0.105f`** | Mixed short/long chunky dashes (courtyard frozen at v20) |
| `stepAndDraw` ~871 | ridge `lights.fogColor` | `{0.0075f, 0.0105f, 0.016f}` | **`{0.0225f, 0.0315f, 0.048f}`** (3.0×) | Lifts ridge abyss/sky floor (ridge `setSkyClearColor` remains `{0,0,0}`, so `renderer.clear` uses this fogColor) |
| `stepAndDraw` ~872 | courtyard `lights.fogColor` | `{0.021f, 0.03075f, 0.045f}` | **`{0.014f, 0.029f, 0.058f}`** | Bluer far mist behind arches while density stays `.025` (no milky ground) |
| `stepAndDraw` ~892 | hero spot0 `color / intensity / range / cosInner / cosOuter` | `{1,.72,.42} / 4.8 / 15 / .90 / .72` | **`{1,.64,.22} / 2.0 / 18 / .70 / .42`** | Warmer, wider, flatter beam; trims the near-lamp clipped core |
| `stepAndDraw` ~900 | companion spot1 `color / intensity / range / cosInner / cosOuter` | `{1,.68,.38} / 3.6 / 11 / .86 / .70` | **`{1,.60,.20} / 4.4 / 14 / .70 / .42`** | Broadens warm cream illumination across the ledge, lifts p99 to 235 |
| `stepAndDraw` ~906 | warm fill `points[3]` `pos / color / intensity / range` | `facing*.70+(0,1.30,0)` / `{1,.62,.30}` / `0.42` / `3.5` | **`facing*2.8+(0,2.10,0)` / `{1,.56,.18}` / `1.8` / `9.0`** | Pushed ahead of the pair so warm fill spreads instead of stacking a tight saturated blob |
| `stepAndDraw` ~1010 | `renderer.setSkyClearColor` courtyard | `{0.024f,0.035f,0.052f}` | **`{0.014f,0.036f,0.065f}`** | Bluer arch void while keeping upper sky median L 39.8 (target 38–42); ridge stays `{0,0,0}` |

Unchanged v20 invariants: mat 8 banner `{3.00f,3.35f,3.95f}`, mat 9/11/12/13/20/24,
fire range `5.2` / base intensity `7.2`, cool fill `points[2]` `{0.45,0.65,1.0}` / `0.8` / `2.5`,
`inCone` particle tint `{1.7f,1.35f,.95f}`, God rays wiring (`strength .80 / .45`,
tints `{1,.62,.30}` / `{1,.82,.55}`), `setAurora(0.75f)`, `drawPost(simTime,.34f,.050f)`,
fog density `.025` (court) / `.045+g*.032` (ridge), exposure `1.38 - min(.14,g*.07)`,
all camera constants, fixed-substep simulation, deterministic sin-hash seeds.

## 2. Measurement method

Exact engine renders at 768×432, seed 12345:
* courtyard `./afterash shot ... 6 768 432` (`w21_court_t6.png`),
* ridge `AA_SCENE=ridge ./afterash shot ... 2 768 432` (`w21_ridge_t2.png`),
* lamp walk `printf 'lamp on\nwait 1\nwalk -0.874 -0.486 3\nsnap ridge_lamp_walk.png\nwait .5\nsnap ridge_lamp_walk2.png\n' | AA_SCENE=ridge ./afterash script - <outdir>`.

Scoring uses `/tmp/opencode/w21_world_score.py` (identical Rec.709 / warm / cold /
strictTeal / snow / `streaks@12` / clipped-CC formulas as `v20_score.py`). To compare
against the coordinator's v20 JPEG-based `v20-score.md`, each PNG was converted to
JPEG at quality 90 (`/tmp/opencode/w21_build/base_*_q90.jpg` for v20 baseline,
`/tmp/opencode/w21_final_shots/*.jpg` for v21) — same transform on both sides.

## 3. Measured deltas v20 → v21 (q90 JPEG, identical transform)

| Frame / metric | v20 | v21 | Δ | Ref target |
|---|---:|---:|---:|---|
| **ridge L mean** | 27.13 | **38.20** | **+11.07** | p5 59.5 / ref2c 53.8 (partial) |
| ridge p10 / p90 | 13.08 / 53.24 | **18.87 / 64.30** | +5.79 / +11.06 | ref2c 17.2 / 117.9 |
| ridge cold% / %<12 | 18.58 / 5.61 | **62.32 / 0.27** | **+43.74** / −5.34 | ref2c 30.97 / p5 76.93 |
| ridge lower band L / snow% | 29.78 / 1.06 | **42.29 / 0.09** | +12.51 / −0.98 | p5 37.2 / p7 34.2, snow <1–3% |
| ridge `ice5` RGB / L / B/R | 37.1/69.0/80.6 ; 63.0 ; 2.17 | **39.0/70.2/84.2 ; 64.5 ; 2.16** | +1.5 L | p5 43/71/84 ; 65.7 ; 1.94 (close) |
| ridge `streaks@12` / @16 per 100px | 0.30 / 0.36 | **3.23 / 2.98** | **+2.92 / +2.62** | p5 4.34 / ref2c 2.89 |
| **lamp L mean / p10 / p90** | 42.63 / 13.23 / 99.18 | **52.63 / 17.72 / 105.30** | +10.00 / +4.49 / +6.12 | p5 59.5 |
| lamp p99 | 221.35 | **235.00** | **+13.65** | 235–240 ✓ |
| lamp clipped `L>=250` largest CC / pct | 207 px / 0.163% | **90 px / 0.173%** | **−117 px** | <20 px (improved 2.3×, not met) |
| lamp `bright>170` R/B | 0.837 | **1.178** | **+0.341** | 1.08–1.24 ✓ |
| lamp cone6 `bright170` R/B / p99 | 0.843 / 247.2 | **1.204 / 248.6** | **+0.361** | 1.08–1.24 (p5 1.08 / p6 1.24) ✓ |
| lamp cone5 `bright170` R/B | 0.983 | **1.209** | **+0.226** | warm cream |
| lamp warm-bright CC (L>150, R>0.95B) | 1.12% / 1257 px / R/B 1.07 | **2.02% / 2012 px / R/B 1.22** | +0.90 pp / +755 px | p5 3.11% / 1.12 |
| lamp lower band L / snow% | 60.53 / 11.77 | **60.80 / 0.26** | +0.27 / **−11.51** | snow <1–3% ✓ |
| lamp `streaks@12` / @16 | 1.12 / 0.66 | **5.12 / 5.09** | **+4.00 / +4.43** | p5 4.34 / p6 5.46 ✓ |
| **court `archFog` B/R / L** | 1.042 / 46.37 | **1.155 / 46.11** | **+0.113** / −0.26 | 1.3–1.4 / L 43–47 (L ✓) |
| court top-15% median L | 41.09 | **39.76** | −1.33 | 38–42 ✓ |
| court L mean / p10 / %<12 | 48.72 / 17.79 / 3.53 | **48.26 / 17.59 / 3.59** | −0.46 / −0.20 / +0.06 | v20 invariants preserved |
| court `hi>170` R/B / `warm%` | 1.424 / 11.29 | **1.422 / 11.11** | −0.002 / −0.18 | fire/banner untouched |

For reference, the coordinator's v20 JPEG score (`v20-score.md`) gave
`ridge` L 27.1 / cold 18.55% / loL 29.8 / `streaks@12` 0.36,
`lamp` p99 220.9 / clipCC 202 / hiRB 0.837 / cone6 0.99 / loSnow 11.67% / `streaks@12` 0.69,
`court` archFog B/R 1.04 / upper sky med 40.7 — the identical-transform deltas above
track those within JPEG-encoder noise.

## 4. Honest frontiers / trade-offs

1. **Ridge exposure vs lower band**: with ridge `setSkyClearColor` locked to `{0,0,0}`
   and fogColor driving both the abyss floor and empty sky, raising overall ridge L to
   50–55 (fogColor 3.8–4.4×) pushes the lower band to 51–56, above the 35–38 target.
   The chosen 3.0× fogColor lifts L 27.1 → 38.2 and cold 18.6 → 62.3% while keeping
   the lower band 42.3 with only 0.09% snow and the `ice5` cliff color nearly exactly
   on p5 (39/70/84 L 64.5 vs p5 43/71/84 L 65.7).
2. **Ridge p99 dropped 173 → 124** because the cold moon/ambient dimming needed for a
   warm lamp beam (and the 4.5 m near-lens cull that removes oversized blizzard
   blotches) removed the bright cold snow specks; the lamp-lit frame still reaches
   p99 235 and ice5/cliff illumination stays on target. Scanning moon/ambient back up
   to 0.80/0.65 restored ridge p99 to 140 but dropped lamp `bright>170` R/B to 1.008
   and raised lower-band snow to 3.09%, so 0.65/0.55 is the Pareto choice.
3. **Lamp clipped CC 90 px vs <20 px target**: the warm beam's saturated snow core
   shrank from 207/202 px to 90 px while p99 rose to 235 and R/B hit 1.18. Removing
   the last ~90 px requires display-referred highlight compression in `renderer.cpp`
   (outside this worktree's ownership).
4. **Courtyard archFog B/R 1.155 vs 1.3–1.4**: the archFog ROI contains 10.4% warm
   firelit cream-banner pixels (mat 8 invariant), which caps the channel-mean B/R.
   Pushing fogColor to `{0.002,0.022,0.10}` reached B/R 1.233 but turned far ruins
   saturated royal blue — visually worse than ref1. The chosen bluer sky clear
   `{0.014,0.036,0.065}` + fogColor `{0.014,0.029,0.058}` keeps top-15% L 39.8 and
   archFog L 46.1 on target with a visibly bluer arch void.
5. **Ridge `streaks@12` 3.23 vs p5 4.34**: 50% of ridge streaks use the ~−12° shallow
   roll so diagonal dashes register in the elongation detector (20% shallow gave 1.36
   ridge / 2.23 lamp). The lamp-walk frame hits 5.12/100px (p5 4.34 / p6 5.46);
   further density increases (pool 5600) add little while growing clipped CC.

## 5. Verification

* Compile-check: `/tmp/opencode/w21_world.o` exit 0.
* Determinism: two consecutive `w21_court_t6.png` renders identical MD5
  `928c14f92618982054655de54a68e733`; no time sources or `rng` stream changes.
* Exact render MD5s: `w21_court_t6.png` `928c14f92618982054655de54a68e733`,
  `w21_ridge_t2.png` `3ccb05c3999cd976a855398797859154`,
  `ridge_lamp_walk.png` `414c0cc35520c20bd590f4e23fa57a1d`.
* Sweep harness (scratch only): `/tmp/opencode/w21_fast_sweep.py`,
  `/tmp/opencode/w21_world_score.py`, `/tmp/opencode/w21_common.py`.
* Only `native/src/game/world.cpp` + `world.hpp` committed; `renderer.cpp` untouched.
