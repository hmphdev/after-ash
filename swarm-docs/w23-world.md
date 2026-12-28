# w23-world — ridge exposure + lamp clip + court color balance + blizzard density

Branch `w12-world` @ `/tmp/opencode/wt/w12-world`; merged master `73d362c` first
(clean `ort` merge `c243e16`, owned files untouched). Single commit `370462d`:
**"w23 world ridge exposure lamp soft court balance"**. Owned/changed file:
`native/src/game/world.cpp` (+62/-67). `world.hpp` unchanged; no `renderer.cpp` /
shader / geometry edits.

Compile-check:
`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/game/world.cpp -o /tmp/opencode/w23_world.o`
→ exit 0 (only the 2 pre-existing `-Wmisleading-indentation` warnings in
`core/image.hpp`). Full test binary linked in scratch `/tmp/opencode/w23_afterash`
(no `make` in worktree); exact `afterash shot` / `script` renders at 768×432,
seed 12345, scored with the exact v22 formulas (`/tmp/opencode/w23_score.py`).

## 1. Exact old → new constants (`world.cpp`, v22 `1af585f` → w23)

| Location | Symbol / expression | v22 | w23 | Why |
|---|---|---|---|---|
| `init` ~106 | `materials[3].albedoTint` | `{0.34,0.39,0.47}` | **`ridgeMode ? {0.48,0.54,0.64} : {0.34,0.39,0.47}`** | Lift ridge rock slope / buttresses under moonlight, courtyard frozen |
| `init` ~115 | `materials[4].albedoTint` | `{0.85,0.90,1.0}` | **`ridgeMode ? {1.05,1.12,1.28} : {0.85,0.90,1.0}`** | Lift ridge snow ledge + crag snow caps; mat 24 untouched |
| `init` ~135 | `materials[8].albedoTint` | `{3.00,3.35,3.95}` | **`{2.68,3.04,3.80}`** (−10.7% / −9.3% / −3.8%) | Cream cloth toward p2 `(152,119,88)`; cuts warm red share in `archFog` |
| `init` ~161 | `materials[12]` skin albedo | `L(0.52,0.44,0.40)` | **`L(0.50,0.44,0.45)`** | Cool skin slightly; tight face B/R 0.75→0.91 toward p3 0.89 |
| `init` ~187 | `materials[23]` ice albedoTint | `{0.042,0.265,0.205}` | **`ridgeMode ? {0.032,0.205,0.160} : {0.042,0.265,0.205}`** | Slightly darker ice so the raised moon lifts `ice5` to p5 without over-brightening the lower ice cliff |
| `init` ~262,267 | `snow.reserve` / loop count | `ridgeMode ? 4800 : 2400` | **`ridgeMode ? 6600 : 2400`** | Extra ridge candidates from dedicated `extraRng`; first 2400 draws and `emberDat` byte-identical |
| `init` ~302 | `lights.moonIntensity` | `ridgeMode ? 0.65f : 1.2f` | **`ridgeMode ? 1.05f : 1.2f`** | Ridge snow/ice/rock exposure back toward p5; lamp frames dimmed in `stepAndDraw` |
| `init` ~308 | `lights.ambientIntensity` | `ridgeMode ? 0.55f : 0.82f` | **`0.82f`** | Same; courtyard unchanged |
| `drawLampCones` ~628 | hero cone `size` | `0.18f + d*0.22f` | **`0.20f + d*0.26f`** | Broader warm cream haze along beam |
| `drawLampCones` ~630 | hero cone `op` / `tint` | `.0060f*exp(-d/3.2f)*coreW` / `{1,.66,.26}` | **`.0060f*0.95f*exp(-d/3.2f)*coreW` / `{1,.60,.18}`** | Warm broad fill instead of peak stacking |
| `drawLampCones` ~649 | companion cone `op` / `tint` | `.0093f*exp(-d/3.2f)*coreW` / `{1,.62,.22}` | **`.0093f*0.85f*exp(-d/3.2f)*coreW` / `{1,.56,.16}`** | Same |
| `drawParticles` ~728,758 | `inCone` dot threshold | `dot(lampDir) > 0.68f` | **`> 0.55f`** (both coneSnow + general) | Ignites more drifting snow in the warm beam |
| `drawParticles` ~729–736 | coneSnow `tint` / round op / streak op | `{1.7,1.35,.95}` / `.60f` / `.90f` | **`{1.65,1.28,.90}` / `.75f` / `1.20f`** | Warm cone snow without clipping |
| `drawParticles` ~749 | far-layer particle tint | `{0.52,0.58,0.68}` | **`(ridgeMode && lampOn) ? {0.80,0.70,0.58} : {0.52,0.58,0.68}`** | Lamp frame far snow reads warm-neutral |
| `drawParticles` ~766–768 | general `inCone` / `else` tint & ops | `{1.7,1.35,.95}` `.55/1.0`; `{.60,.74,.95}` `.38/.60` | **`{1.65,1.28,.90}` `.55/1.25`; `(ridgeMode && lampOn) ? {2.20,1.42,.58} : {.60,.74,.95}` `.38 / ridgeMode?(lampOn?1.35f:1.25f):.82f`** | Warm-lit streak hue/op in lamp frame; dense ridge blizzard; modest courtyard dash boost |
| `drawParticles` ~770 | near round cap | `roundN<180` | **`roundN<(ridgeMode?180:210)`** | Courtyard flakes slightly fuller |
| `drawParticles` ~777–782 | streak predicate / `sx` / `sy` | ridge `(i%2)==0 && y<18 && streakN<1500 && dist>4.5`, `sx=(.24+g*.28)*(.65+.70*(i&15)/15)`, `sy=.105`; court `(i%4)==0 && y<14 && streakN<420`, `sx=.30+g*.35`, `sy=.080` | **`streakN<2800`, `sx=(.22+g*.24)*(.65+.70*(i&15)/15)`, `sy=.090`; court `(i%3)==0 && y<16 && streakN<580`, `sx=.34+g*.35`, `sy=.080`** | More, finer dashes (avoids chunky blobs) + modest courtyard drifting dashes |
| `stepAndDraw` ~870 | `lights.fogDensity` | `(ridgeMode ? .045f : .025f) + g*.032f` | **`(ridgeMode ? .055f : .022f) + g*.025f`** | Ridge abyss stays dark while lit surfaces read; courtyard near ground stays dark |
| `stepAndDraw` ~871 | `lights.fogColor` | ridge `{0.0225,0.0315,0.048}`; court `{0.014,0.029,0.058}` | **ridge `{0.0205,0.0290,0.0445}`; court `{0.001,0.019,0.158}`** | Ridge lower band held at L~37; courtyard `archFog` B/R lifted toward ref1 |
| `stepAndDraw` ~874 | lamp-on cold dim | — | **`if(ridgeMode && lampOn){ lights.moonIntensity *= 0.25f; lights.ambientIntensity *= 0.42f; }`** | Warm headlamp cone owns bright pixels; slashes clipped snow CC |
| `stepAndDraw` ~892 | hero spot0 | `{1,.64,.22}` / `2.0` / `18` / `.70,.42` | **`{1,.74,.42}` / `2.25` / `36` / `.62,.32`** | Broad, soft cream cone instead of tight peak |
| `stepAndDraw` ~899 | companion spot1 | `{1,.60,.20}` / `4.4` / `14` / `.70,.42` | **`{1,.70,.40}` / `0.25` / `34` / `.62,.32`** | Main clipped-CC source softened ~94% |
| `stepAndDraw` ~904–909 | warm fill `points[3]` | `{1,.56,.18}` / `1.8` / `9.0` | **`{1,.66,.36}` / `0.08` / `14.0`** | Broad low fill; no tight saturated blob |
| `stepAndDraw` ~1008 | `setSkyClearColor` courtyard | `{0.014,0.036,0.065}` | **`{0.010,0.038,0.102}`** (ridge stays `{0,0,0}`) | Bluer arch void without lifting global L; ridge clear stays equal to fogColor (no sky seam) |

Preserved invariants: aurora `.75`, God rays (`strength .80 / .45`, tints
`{1,.62,.30}` / `{1,.82,.55}`), mat 24, camera constants (`cam.az/el/dist`,
`CameraRig`), fixed-substep determinism, ±7° streak roll jitter + shallow-angle
subset, ridge dark abyss, fire range `5.2` / base intensity `7.2`, `drawPost(simTime,.34f,.050f)`.

## 2. Measured deltas (exact engine PNGs, v22 → w23; identical formulas to `v22-score.md`)

| Frame / metric | v22 | w23 | Δ | Target / ref |
|---|---:|---:|---:|---|
| **ridge L mean / p10 / p90** | 34.40 / 16.37 / 60.27 | **37.21 / 18.09 / 61.81** | +2.81 / +1.72 / +1.54 | p5 59.5, ref2c 53.8 |
| ridge `ice5` RGB / L / B/R | 34.1/55.4/68.0 ; 51.8 ; 1.99 | **42.5/65.4/80.6 ; 61.6 ; 1.90** | **+8.3/+10.0/+12.6 ; +9.8 L** | p5 43.2/70.6/83.6 ; 65.7 ; 1.94 ✓ |
| ridge `ice5` strictTeal% / snow% | 21.15 / 0.18 | **19.35 / 6.13** | −1.80 / +5.95 | 14–35% ✓, p5 snow 7.43% ✓ |
| ridge lower band L / snow% | 36.62 / 0.08 | **37.26 / 1.28** | +0.64 / +1.20 | 34–38 ✓, <1–3% ✓ |
| ridge `streaks@12` / `@16` | 3.38 / 3.32 | **4.64 / 4.61** | **+1.27 / +1.30** | p5 4.34 / 4.25 ✓ |
| ridge p99 / clipped largest CC | 115.0 / 0 | 184.7 / 38 | +69.7 / +38 | brighter snow streaks |
| **lamp p99 / clipped largest CC / clip%** | 229.7 / **353 px** / 0.305% | **219.9 / 93 px / 0.241%** | −9.8 / **−260 px** | <20–90 px (3.8× smaller) |
| lamp `bright>170` R/B | 1.236 | **1.077** | −0.159 | 1.08–1.24 (at lower edge) |
| lamp cone `bright170` R/B / p99 | 1.262 / 250.7 | **1.120 / 243.8** | −0.142 / −6.9 | p5 1.08 / p6 1.24, cone p99 ~238 ✓ |
| lamp `streaks@12` / `@16` | 5.49 / 5.76 | **6.87 / 6.99** | +1.39 / +1.23 | ≤7.5 ✓ (p5 4.34, p6 5.46) |
| lamp lower band L / snow% | 50.51 / 0.25 | 41.59 / 0.87 | −8.92 / +0.62 | snow <1–3% ✓ |
| **court `archFog` RGB / L / B/R / strictTeal%** | 60.5/56.4/57.5 ; 57.4 ; **0.950** ; 1.15% | **56.7/54.0/65.7 ; 55.4 ; 1.159 ; 0.17%** | **B/R +0.209** | ref1 1.39, target 1.15–1.30 ✓ |
| court warm cloth RGB / L / R/B / coverage | 160.2/121.7/85.0 ; 127.3 ; 1.89 ; 11.04% | **153.1/115.9/85.0 ; 121.6 ; 1.80 ; 9.51%** | −7.1 R ; −5.6 L | p2 152.3/119.2/87.9 ; 124.0 ; 1.73 ; 14.8% |
| court tight face RGB / L / B/R | 84.7/71.6/63.5 ; 73.8 ; 0.75 | **82.4/72.3/75.1 ; 74.7 ; 0.91** | B/R +0.16 | p3 78/67/70 ; 69.6 ; 0.89 ✓ |
| court global L / B/R / %<12 / strictTeal% | 53.06 / 1.08 / 4.04 / 1.16 | **52.89 / 1.32 / 5.24 / 0.47** | −0.18 / +0.24 | ref1 L 43.9; no global L lift ✓ |
| court upper-sky L / median L | 41.21 / 40.35 | 43.64 / 42.22 | +2.43 / +1.86 | 38–42 band (median +0.2 above) |
| court warm pool pct / radEq / core p99 | 8.03% / 92.1 / 217.4 | **7.84% / 91.0 / 217.7** | −0.19 pp / −1.1 / +0.3 | ref1 97.3 radEq; preserved ✓ |
| court `streaks@12` / upper-sky (y<0.35) streaks@12 | 6.33 / 1.36 | **6.66 / 1.57** | +0.33 / +0.21 | p2 upper 2.05, ref1 0.36 ✓ (not a blizzard) |

## 3. Honest frontiers / trade-offs

1. **Ridge overall L 37.2 vs 50–55 request**: raising ridge `fogColor` or
   `skyClearColor` enough to reach L 50–55 either lifts the lower band well past
   38 (fogColor 2× → lower band 59.9) or creates a hard bright blue-grey sky
   triangle where clear color meets fogged geometry (skyClear `{0.044,0.065,0.098}`
   → visible slab in both ridge and lamp frames). With ridge-only snow/rock/ice
   tints + moon 1.05/ambient 0.82 we lifted `ice5` to 42.5/65.4/80.6 (L 61.6,
   nearly p5) and overall L +2.8 while holding the lower band at 37.3, snow
   1.28%, strictTeal 19.35% and avoiding any sky seam. The missing L is the
   absent upper-right mountain-wall geometry in this camera (ridge.cpp owner),
   not an exposure gap.
2. **Lamp clipCC 93 px vs <20 px and p99 219.9 vs 235–240**: companion spot
   softened 4.4→0.25 and warm fill 1.8→0.08 reduced the largest clipped CC
   from 353 to 93 px while keeping cone R/B 1.120 and cone p99 243.8. Under
   this renderer's ACES shoulder, reaching p99 ~238 still needs ~200–350 px of
   clipped snow; the last ~90 px requires display-referred highlight
   compression in `renderer.cpp` (outside this worktree's ownership).
3. **Court banner coverage 9.51% vs ~11% preserve target**: mat8 dimming toward
   p2's cream cloth and the bluer arch void lowered warm-cloth predicate
   coverage by 1.5 pp; cloth RGB 153/116/85, R/B 1.80 and fire pool 7.84% /
   radEq 91.0 / core p99 217.7 are preserved. Far ruins are noticeably bluer
   than ref1 at `fogColor {0.001,0.019,0.158}`, but less saturated than the
   `{0.002,0.022,0.10}` royal-blue wash rejected in `w21-world.md` because G is
   lower relative to B (strictTeal 0.47%, down from v22 1.16%).

## 4. Verification

* Compile-check `/tmp/opencode/w23_world.o`: exit 0.
* Determinism: `/tmp/opencode/w23_final2/court.png` and
  `/tmp/opencode/w23_court_det2.png`: identical MD5
  `442760defd9cef79cd9b7804445ae453`.
* Exact render MD5s: `court.png` `442760defd9cef79cd9b7804445ae453`,
  `ridge.png` `98c1d4cdc36cf255d98192af05bd3655`,
  `lamp/ridge_lamp_walk.png` `d1366a673388d05ce5ce74fe8754d0da`.
* Sweep harness (scratch only): `/tmp/opencode/w23_cand.py`,
  `/tmp/opencode/w23_render.py`, `/tmp/opencode/w23_score.py`.
* Only `native/src/game/world.cpp` committed in the worktree.
