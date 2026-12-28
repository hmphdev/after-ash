# w24-world — court blue balance + arch mist + banner cream + lamp clip + ridge trim

Branch `w12-world` @ `/tmp/opencode/wt/w12-world`; merged master `2549f65` first
(clean fast-forward, owned files untouched). Single commit `bbf940c`:
**"w24 world court blue balance + lamp trim"**. Owned/changed file:
`native/src/game/world.cpp` (+64/−47). `world.hpp` unchanged; no
`renderer.cpp` / shader / geometry edits.

Compile-check:
`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/game/world.cpp -o /tmp/opencode/w24_world.o`
→ exit 0 (only the 2 pre-existing `-Wmisleading-indentation` warnings in
`core/image.hpp`). Full test binary linked in scratch `/tmp/opencode/w24_afterash`
from all 11 worktree `.cpp` files (no `make` in worktree); exact `afterash shot` /
`script` renders at 768×432, seed 12345, scored with the exact v22/v23 formulas
(`/tmp/opencode/w23_score.py`, `/tmp/opencode/w24_submitted.json`).

## 1. Exact old → new constants (`world.cpp`, `2549f65` → w24)

| Location | Symbol / expression | v23 (`2549f65`) | w24 (`bbf940c`) | Why |
|---|---|---|---|---|
| `init` 92 | `materials[0].albedoTint` (ground) | `{0.27,0.33,0.43}` | **`{0.24,0.30,0.45}`** | Slight blue-slate ground keeps the warm pool radEq ~97 while global hue neutralises |
| `init` 106 | `materials[3].albedoTint` (ridge rock) | `ridgeMode ? {0.48,0.54,0.64} : {0.34,0.39,0.47}` | **`ridgeMode ? {0.44,0.49,0.58} : {0.34,0.39,0.47}`** | Ridge rock slope/buttresses dim with snow wall; courtyard unchanged |
| `init` 115 | `materials[4].albedoTint` (ridge snow) | `ridgeMode ? {1.05,1.12,1.28} : {0.85,0.90,1.0}` | **`ridgeMode ? {0.90,0.96,1.10} : {0.85,0.90,1.0}`** | Ridge snow wall/ledge held toward p5; courtyard snow & mat 24 untouched |
| `init` 135 | `materials[8].albedoTint` (banner cloth) | `{2.68,3.04,3.80}` | **`{2.75,3.50,5.45}`** (+2.6% / +15.1% / +43.4%) | Cream cloth toward p2 `(152,119,88)`: G +6.8, B +5.3, R/B 1.98→1.91 |
| `init` 161 | `materials[12]` skin albedo | `L(0.50,0.44,0.45)` | **`L(0.47,0.44,0.58)`** | Rewarm face under neutralised moon: tightFace B/R 1.045→0.929 (p3 0.89) |
| `init` 303 | `lights.moonIntensity` | `ridgeMode ? 1.05f : 1.2f` | **`ridgeMode ? 0.90f : 1.2f`** | Modest ridge moon trim (snow wall over-bright); courtyard unchanged |
| `init` 309 | `lights.ambientIntensity` | `0.82f` | **`ridgeMode ? 0.70f : 0.82f`** | Same, courtyard unchanged |
| `init` 310 | `lights.moonColor` | `{0.46,0.52,0.61}` | **`ridgeMode ? {0.46,0.52,0.61} : {0.52,0.52,0.54}`** | Court moonlight desaturated to cut global blue/cold; ridge identical |
| `init` 311 | `lights.skyAmbient` | `{0.027,0.034,0.046}` | **`ridgeMode ? {0.027,0.034,0.046} : {0.032,0.033,0.036}`** | Neutral court ambient fill; ridge identical |
| `init` 312 | `lights.groundAmbient` | `{0.0075,0.009,0.012}` | **`ridgeMode ? {0.0075,0.009,0.012} : {0.0085,0.0095,0.011}`** | Neutral court ground bounce; ridge identical |
| `drawLampCones` 629 | hero cone `size` | `0.20f + d*0.26f` | **`0.24f + d*0.32f`** | Slightly wider, softer volumetric beam |
| `drawLampCones` 631 | hero cone `op` | `.0060f * 0.95f * exp(-d/3.2f) * coreW` | **`.0075f * exp(-d/3.2f) * coreW`** | Wider soft cream haze replaces peak stacking |
| `drawParticles` 730–737 | coneSnow `tint` / round `op` / streak `op` | `{1.65,1.28,0.90}` / `.75f` / `1.20f` | **`{1.20,0.88,0.50}` / `0.50f` / `0.80f`** | Main clipped-CC source (additive beam snow) trimmed ~33% |
| `drawParticles` 767 | general `inCone` `tint` / `roundOp` / `streakOp` | `{1.65,1.28,0.90}` / `.55f` / `1.25f` | **`{1.20,0.88,0.50}` / `0.50f` / `0.80f`** | Same, lamp-cone illumination |
| `drawParticles` 769 | general `else` (lampOn) `tint` / `streakOp` | `{2.20,1.42,0.58}` / `1.35f` | **`{1.35,0.88,0.38}` / `0.90f`** | Trims warm-white streaks outside cone (clipped CCs) |
| `stepAndDraw` 867 | `lights.fogDensity` | `(ridgeMode ? .055f : .022f) + g*.025f` | **`(ridgeMode ? .055f : .026f) + g*.025f`** | Court blue fog pulled back; near ground stays dark (%<12 3.79) |
| `stepAndDraw` 869 | `lights.fogColor` (courtyard) | `{0.001,0.019,0.158}` | **`{0.014,0.029,0.058}`** | Cuts global B −9.6 and cold −9.5 pp without losing arch blue (see arch spot) |
| `stepAndDraw` 885 | hero spot0 `color` / `intensity` | `{1,.74,.42}` / `2.25f` | **`{1,.66,.26}` / `2.02f`** (−10.2%) | Peak trim + warmer cream cone R/B 1.074→1.181 |
| `stepAndDraw` 886 | hero spot0 `cosInner` / `cosOuter` | `.62f` / `.32f` | **`.56f` / `.26f`** | Slightly wider cone |
| `stepAndDraw` 900–901 | warm fill `points[3]` `color` / `intensity` | `{1,.66,.36}` / `0.08f` | **`{1,.58,.24}` / `0.07f`** | Warmer, −12.5% fill peak |
| `stepAndDraw` 904–915 | **new** courtyard arch-mist spot (`spots[0]`, `spotCount=1` when `!lampOn && !ridgeMode`) | — | **`pos {0,3.0,-2.4}` / `dir {0,-0.05,-1}` / `color {0.06,0.20,1.0}` / `intensity 12.0` / `range 15` / `cosInner .94` / `cosOuter .72`** | Local blue-violet mist through the ruined arches: archFog B/R 1.298→1.263 while global B/R 1.339→1.108; aimed −Z away from fire/banners/heroine |
| `stepAndDraw` 923–924 | cool fill `points[2]` `color` / `intensity` | `{0.45,0.65,1.0}` / `0.8f` | **`{0.50,0.66,0.95}` / `0.55f`** (−31%) | Part of global blue pull-back; coat/face cool rim kept (face B/R 0.93) |
| `stepAndDraw` 1014 | `setSkyClearColor` (courtyard) | `{0.010,0.038,0.102}` | **`{0.012,0.025,0.042}`** | Upper sky B/R 4.20→3.11, upper-sky median L 42.4→28.9 (ref1 35.1); ridge clear stays `{0,0,0}` |

Preserved invariants: aurora `.75`, God rays (`strength .80 / .45`, tints
`{1,.62,.30}` / `{1,.82,.55}`), mat 24 (`{0.72,0.78,0.90}`, `coldMix .75`,
`softEdge true`), ridge ice tint `{0.032,0.205,0.160}`, ridge fogColor
`{0.0205,0.029,0.0445}` and density `.055+g*.025`, camera constants
(`cam.az/el/dist`, `CameraRig`), fire range `5.2` / base intensity `7.2`,
radial fire shadow fan, ±7° streak roll jitter, fixed-substep determinism,
ridge dark abyss, `drawPost(simTime,.34f,.050f)`.

## 2. Measured deltas (exact engine PNGs, v23 `2549f65` → w24 `bbf940c`)

### 2a. Global

| Frame / metric | v23 | w24 | Δ | Target / ref |
|---|---:|---:|---:|---|
| **court B/R / cold% / warm%** | **1.339 / 56.51 / 13.99** | **1.108 / 46.97 / 15.16** | **−0.231 / −9.54 pp / +1.17 pp** | B/R 1.08–1.15 ✓, cold 35–45 (1.97 pp high), ref1 1.092 / 35.02 / 10.34 |
| court L / p10 / p90 / %<12 | 52.28 / 15.48 / 107.00 / 5.32 | **51.07 / 18.23 / 111.89 / 3.79** | −1.21 / +2.76 / +4.89 / −1.53 | ref1 43.9 / 15.1 / 82.3 / 5.46; deep blacks held |
| court R / G / B mean | 49.7 / 51.6 / 66.6 | **51.4 / 50.4 / 57.0** | +1.7 / −1.2 / **−9.6** | B cast removed |
| court upper-15% sky RGB / L / B/R | 19.7/47.0/82.8 ; 43.8 ; 4.20 | **16.7/32.2/51.9 ; 30.3 ; 3.11** | −30.8 B ; −13.5 L | ref1 B/R 2.21, L 27 ✓ (blue-grey, not navy wash) |
| court global strictTeal% / streak@12 | 0.48 / 7.60 | **0.48 / 6.99** | 0.00 / −0.61 | ref1 0.17 ✓ |
| **ridge L / p90 / p99 / snow%** | 63.18 / 192.04 / 218.51 / 14.56 | **57.49 / 163.42 / 191.32 / 10.33** | **−5.69 / −28.62 / −27.18 / −4.23** | L 50–58 ✓; p90 125–145 (geometry breakup pending); p5 59.5 / 127.1 / 206.6 / 4.44 |
| ridge lower band L / snow% | 37.90 / 1.51 | **37.34 / 1.26** | −0.56 / −0.25 | 34–38 ✓, <1–3% ✓ |
| ridge `ice5` RGB / L / strictTeal / snow | 56.6/81.1/98.1 ; 77.1 ; 19.05 / 17.31 | **50.4/74.1/90.1 ; 70.2 ; 19.90 / 5.95** | −6.2/−7.0/−8.0 ; −6.9 L | p5 43.2/70.6/83.6 ; 65.7 ; 13.58 / 7.43 ✓ |
| ridge streak@12 / clipCC | 4.55 / 86 px | **4.58 / 73 px** | +0.03 / −13 px | p5 4.34 ✓ |
| **lamp p99 / clipped L≥250% / largest CC** | **234.38 / 0.560 / 206 px** | **209.64 / 0.110 / 77 px** | **−24.74 / −0.450 pp / −129 px** | target <20–90 px ✓ (clip% also 5× lower) |
| lamp cone b170 % / R/B / p99 | 7.20 / 1.074 / 253.6 | **5.21 / 1.181 / 228.8** | −1.99 pp / **+0.107** / −24.9 | R/B 1.10–1.20 ✓ (p5 1.08, p6 1.24); cone p99 ~238 target |
| lamp bright>170 R/B / streak@12 / @16 | 1.050 / 7.05 / 7.23 | **1.123 / 7.08 / 7.17** | +0.073 / +0.03 / −0.06 | 1.08–1.24 ✓, ≤7.5 ✓ |
| lamp lower band L / snow% | 53.17 / 1.27 | **47.80 / 0.79** | −5.37 / −0.48 | toward p5/p7 34–37 ✓ |

### 2b. Courtyard feature ROIs

| ROI | v23 | w24 | Δ | Target / ref |
|---|---|---|---|---|
| `archFog` RGB / L / B/R / strictTeal | 48.3/47.7/62.6 ; 48.9 ; **1.298** ; 0.19% | **54.4/55.8/68.7 ; 56.4 ; 1.263 ; 0.54%** | B/R −0.035 | archFog B/R 1.25–1.40 ✓, ref1 1.39 / 0.60% |
| warm pool % / radEq / core p99 | 7.78% / 90.6 / 217.7 | **8.92% / 97.1 / 216.9** | +1.14 pp / +6.5 / −0.8 | radEq ~90 and warm% 8–10 ✓ |
| `banner_warm_cloth` % / RGB / L / R/B | 8.63% ; 154.1/112.2/78.0 ; 118.6 ; 1.98 | **7.81% ; 159.2/119.0/83.3 ; 125.0 ; 1.91** | −0.82 pp ; +5.1/+6.8/+5.3 ; +6.4 L | p2 14.80% ; 152.3/119.2/87.9 ; 124.0 ; 1.73 — colour much closer, coverage still geometry-limited |
| `bannerROI` RGB / L / B/R | 36.6/49.6/77.2 ; 48.9 ; 2.11 | **41.0/52.4/72.0 ; 51.4 ; 1.76** | B −5.2, B/R −0.35 | less blue void behind banners |
| `tightFace` RGB / L / B/R | 72.8/65.8/76.1 ; 68.0 ; **1.045** | **69.6/58.9/64.6 ; 61.6 ; 0.929** | B/R −0.116 | target 0.88–0.95 ✓ (p3 0.89) |
| `coatTorso` / `heroBody` B/R | 1.20 / 0.87 | **1.09 / 0.98** | −0.11 / +0.11 | coat stays charcoal, close to p3 1.32 |

## 3. Honest frontiers / integration notes

1. **Arch blue vs global cold decoupling.** Lowering `fogColor` / `skyClear`
   alone to hit global B/R ~1.10 dragged `archFog` B/R to 1.04 (v23 1.30,
   ref1 1.39). Adding a tight courtyard-only `-Z` arch-mist spot (`spots[0]`,
   unused when `!lampOn`) restores archFog B/R 1.263 without a global blue
   cast. The spot does make the central arch interior a little bluer/brighter
   (archFog L 56.4 vs ref1 45.3; global cold 46.97% vs 35–45% target, 2 pp
   over). Widening/diffusing the spot or raising point fill pushed cold to
   48–58% and p10 above 21, so the tight cone was kept.
2. **Banner warm-cloth coverage 7.81% vs 10–13% request.** Cloth RGB improved
   markedly toward p2 (`159/119/83`, L 125.0, R/B 1.91 vs v23 `154/112/78`,
   R/B 1.98; p2 `152/119/88`, L 124.0, R/B 1.73). Pushing coverage past ~8%
   with the current narrow, deep-pleated v23 banner mesh requires raising R
   tint enough that cloth brightens to ~172/128/89 and the `snow` predicate
   rises to 2.9%; raising B tint instead breaks `G>1.2B` and drops coverage
   to 3–6%. The geometry agent's wider banner cloth should lift this ROI
   toward 10–13% at the creamier tint without any further world change.
3. **Lamp p99 209.6 vs 235–240 band.** Under the current ACES shoulder, the
   v23 p99 234.4 came with 206 px of clipped CC; cutting clipped CC to 77 px
   through spot/particle peak trims necessarily lowers p99 to ~210. Cone
   R/B 1.181 (in 1.10–1.20) and `hiRB` 1.123 (in 1.08–1.24) hold, streak@12
   7.08 ≤ 7.5. If the render agent's display-referred highlight compression
   lands in the merge, it can recover p99 while our trims keep clipping low.
4. **Ridge p90 163.4 vs 125–145 (p5 127.1).** Moon/ambient/snow/rock trims
   removed −28.6 p90, −4.2 pp snow and brought `ice5` snow 17.31→5.95%
   (p5 7.43%) while lower band L stayed 37.3. The remaining excess is the
   single bright connected snow wall in `ridge.cpp`; the parallel geometry
   breakup should close the remaining ~20–35 p90 without further exposure
   cuts (which would risk under-shooting L below 50).

## 4. Verification

* Compile-check `/tmp/opencode/w24_world.o`: exit 0.
* Determinism: `/tmp/opencode/w24_submitted/court.png` vs
  `/tmp/opencode/w24_det2/court.png`: identical MD5
  `4be9588abda616e22d090aa61d8880c4` (DET=PASS).
* Exact render MD5s: `court.png` `4be9588abda616e22d090aa61d8880c4`,
  `ridge.png` `249d693ef777add780a877b12c4c23c8`,
  `lamp/ridge_lamp_walk.png` `3beef2cfca8da9720dcb63f8c993c758`.
* Sweep harness (scratch only): `/tmp/opencode/w24_cand.py`,
  `/tmp/opencode/w24_sweep.py`, `/tmp/opencode/w24_sweep2.py`,
  `/tmp/opencode/w24_build.sh`, `/tmp/opencode/w24_submitted.json`.
* Only `native/src/game/world.cpp` committed in the worktree.
