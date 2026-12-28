# w25-world — kill electric-blue arch hotspot + softer snow dashes + broader lamp cone + ridge rock midtones

Branch `w12-world` @ `/tmp/opencode/wt/w12-world`; merged master `dff7366`
first (`a818946`, clean merge, owned files untouched). Single commit `949a582`:
**"w25 world remove blue arch hotspot softer dashes broader lamp"**.
Owned/changed file: `native/src/game/world.cpp` (+58/−43). `world.hpp`
unchanged; no renderer/shader/geometry edits.

Compile-check:
`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/game/world.cpp -o /tmp/opencode/w25_world.o`
→ exit 0 (only the 2 pre-existing `-Wmisleading-indentation` warnings in
`core/image.hpp`). Full scratch test binary `/tmp/opencode/w25_afterash`
linked from all 11 worktree `.cpp` files (`/tmp/opencode/w25_build.sh`, no
`make` in worktree); exact `afterash shot` 768×432 seed 12345 renders:
`shot court.png 6 768 432`, `AA_SCENE=ridge shot ridge.png 2 768 432`, and
`script` `lamp on / wait 1 / walk -0.874 -0.486 3 / snap ridge_lamp_walk.png`
(`/tmp/opencode/w23_render.py`). Scored with exact v24 formulas
(`/tmp/opencode/w25_score.py`, `/tmp/opencode/w25_submitted/w25_metrics.json`).

## 1. Exact old → new constants (`world.cpp`, `dff7366` → `949a582`)

| Location | Symbol / expression | v24 (`dff7366`) | w25 (`949a582`) | Why |
|---|---|---|---|---|
| `init` 92 | `materials[0].albedoTint` (court ground) | `{0.24,0.30,0.45}` | **`{0.36,0.30,0.40}`** | Warmer slate ground balances gentle blue-grey arch fog so global B/R ~1.12 while archFog B/R ~1.22 |
| `init` 106 | `materials[3].albedoTint` (ridge rock) | `ridgeMode ? {0.44,0.49,0.58} : {0.34,0.39,0.47}` | **`ridgeMode ? {0.90,1.00,1.15} : {0.34,0.39,0.47}`** | Coordinator's ridge knob: lifts rock facets out of near-black into dark blue-grey against connected snow drifts; court unchanged |
| `init` 164 | `materials[12]` skin albedo | `L(0.47,0.44,0.58)` | **`L(0.50,0.44,0.52)`** | Rewarm face under broadened cool haze: tightFace B/R 0.938 (v24 0.939, target 0.89–0.95) |
| `drawLampCones` 632 | hero cone `size` | `0.24f + d*0.32f` | **`0.50f + d*0.65f`** | Broader additive volumetric haze |
| `drawLampCones` 633 | hero cone `coreW` | `1.40f - 0.70f*u` | **`1.05f - 0.25f*u`** | Flatter falloff shifts energy from near-lamp into mid-cone |
| `drawLampCones` 634 | hero cone `op` | `.0075f * exp(-d/3.2f) * coreW` | **`.080f * exp(-d/3.2f) * coreW`** | Makes the broad volumetric cone visible without changing surface spots |
| `drawParticles` 735 | coneSnow round `op` | `0.50f` | **`0.42f`** | Trim bright cone flakes |
| `drawParticles` 738–740 | coneSnow streak stride / cap / `sx` / `sy` / `op` | `(i%2)==0`, `<260`, `.24f+g*.20f`, `.085f`, `0.80f` | **`(i%3)==0`, `<170`, `.19f+g*.16f`, `.068f`, `0.62f`** | −21% dash size, −23% opacity, −33% cone streak count → lamp streak@12 8.29→5.40 |
| `drawParticles` 770–772 | `inCone` / `nearFire` / lamp-on `else` round & streak ops | `.50/.80`, `.45/.80`, `.90` | **`.42/.62`, `.36/.58`, `.72`**; lamp-on tint `{1.35,.88,.38}`→**`{1.25,.82,.36}`** | Smaller, dimmer lit dashes; court no longer has white slashes crossing fire/banners |
| `drawParticles` 784–785 | courtyard streak `sx` / `sy` | `(0.34f+g*0.35f)` / `0.080f` | **`(0.25f+g*0.26f)` / `0.062f`** | −26% length, −22.5% thickness; ridge streak quad unchanged (ridge streak@12 4.34) |
| `stepAndDraw` 871 | `lights.fogColor` ridge | `{0.0205,0.0290,0.0445}` | **`{0.018,0.026,0.040}`** | Holds lower band L 38.1 / snow 1.23% with the lifted rock tint (without trim: 40.3) |
| `stepAndDraw` 872 | `lights.fogColor` court | `{0.014,0.029,0.058}` | **`{0.014,0.029,0.068}`** | Gentler global blue-grey haze (replaces local blue spot) |
| `stepAndDraw` 873 | `lights.exposure` | `1.38f - min(.14f,g*.07f)` | **`1.38f - min(.14f,g*.07f) + ((ridgeMode && lampOn) ? 0.14f : 0.f)`** | Lamp-only mid-cone lift to p99 ~214 without loss of highlight control |
| `stepAndDraw` 888–889 | hero spot `color` / `intensity` / `range` / `cosInner` / `cosOuter` | `{1,.66,.26}` / `2.02` / `36` / `.56` / `.26` | **`{1,.68,.30}` / `1.30` / `42` / `.30` / `.01`** | Broad sweeping warm cone, lower peak so clipped CC stays <100 px |
| `stepAndDraw` 895–896 | companion spot `intensity` / `cosInner` / `cosOuter` | `0.25` / `.62` / `.32` | **`0.45` / `.40` / `.10`** | Broadens warm shelf fill near the pair (cone b170 4.27→7.85%) |
| `stepAndDraw` 902–905 | warm fill `points[3]` `pos` / `intensity` / `range` | `facing*2.8f + {0,2.10,0}` / `0.07` / `14.0` | **`facing*7.0f + {0,2.6,0}` / `0.55` / `34`** | Moves warm energy from near-lamp to mid-cone shelf |
| `stepAndDraw` 910–917 | courtyard arch-mist spot (`spots[0]`) | `pos {0,3.0,-2.4}` / `dir {0,-.05,-1}` / `color {0.06,0.20,1.0}` / `intensity 13.0` / `range 15` / `cosInner .94` / `cosOuter .72` | **`pos {0,4.5,-2.4}` / `dir {0,-.15,-1}` / `color {0.17,0.29,1.0}` / `intensity 1.10` / `range 45` / `cosInner .25` / `cosOuter .02`** | **Hotspot killed**: 3–4× wider cone, 3× range, −91.5% peak, desaturated blue-grey aimed into fog; royal-blue pixels 7566→0 |
| `stepAndDraw` 1020 | `setSkyClearColor` (court) | `{0.012,0.025,0.042}` | **`{0.012,0.025,0.048}`** | Slight blue-grey upper/arch sky while median L stays 29.5 |

Preserved invariants: aurora `.75`, God rays (`strength .80/.45`), mat 24
(`{0.72,0.78,0.90}`, `coldMix .75`, `softEdge true`), ridge ice tint
`{0.032,0.205,0.160}`, ridge fog density `.055+g*.025`, court fog density
`.026+g*.025`, camera constants (`cam.az/el/dist`, `CameraRig`), fire range
`5.2` / base intensity `7.2`, radial fire shadow fan, ±7° streak roll jitter,
fixed-substep determinism, `drawPost(simTime,.34f,.050f)`.

## 2. Measured deltas (exact engine PNGs, `dff7366` → `949a582`)

### 2a. Global / feature ROIs

| Metric | v24 | w25 | Δ | Target / ref |
|---|---:|---:|---:|---|
| **court royal-blue px** (`B/R>2.0 & B>120` in arch/banner ROI `(0.12,0.10)-(0.75,0.65)`) | **7566 (6.568%)** | **0 (0.000%)** | **−7566** | **zero saturated blue hotspot ✓** |
| max `B/R` among `B>120` px in that ROI | 17.86 | **1.97** | −15.89 | <2.0 ✓ (p99 B/R 1.73) |
| court global B/R / cold% / L | **1.068 / 46.11 / 52.24** | **1.120 / 55.54 / 54.26** | +0.052 / +9.43 pp / +2.02 | B/R 1.07–1.12 ✓; cold above ref1 35.02 (trade for archFog) |
| court upper-15% sky median L / qL_TL (upper-left quadrant) | 29.06 / 55.70 | **29.46 / 58.95** | +0.41 / +3.25 | 26–32 ✓ / 50–60 ✓ |
| court p10 / p90 / %<12 / clipCC | 18.25 / 115.58 / 3.76 / 91 | **20.89 / 115.94 / 2.53 / 90** | +2.64 / +0.36 / −1.23 / −1 | deep blacks held |
| warm pool % / radEq / r<120 / core RGB | 8.92 / 97.1 / 48.4 / 152/108/62 | **9.78 / 101.6 / 50.5 / 151/106/62** | +0.86 / +4.6 / +2.1 | 8–10% ✓; radEq +1.6 over ~100; fire core warm ✓ |
| `banner_warm_cloth` % / RGB / L / R/B | 10.51 / 168/127/90 / 133.3 / 1.87 | **10.50 / 176/135/98 / 141.1 / 1.79** | −0.01 / +7/+8/+8 / +7.8 / −0.08 | 10–13% ✓; closer to p2 R/B 1.73 |
| `archFog` RGB / L / B/R / strictTeal | 59.3/59.3/70.2 ; 60.1 ; 1.184 ; 0.58% | **62.1/59.8/75.9 ; 61.5 ; 1.222 ; 0.07%** | +0.037 B/R | archFog B/R 1.22–1.38 ✓; ref1 1.39 / 0.60% |
| `stone_arch` L / dark25% | 30.2 / 25.1 | **38.5 / 15.9** | +8.3 / −9.1 | blue-grey haze on masonry, no neon faces |
| `tightFace` RGB / L / B/R | 66.7/57.2/62.6 ; 59.6 ; 0.939 | **68.8/57.9/64.5 ; 60.7 ; 0.938** | −0.001 | 0.89–0.95 ✓ (p3 0.89) |
| `heroBody` L / B/R / dark35% | 81.0 / 0.908 / 20.0 | **77.8 / 0.835 / 18.4** | −3.2 / −0.073 / −1.5 | charcoal held |

### 2b. Ridge / rock tint / lamp

| Metric | v24 | w25 (final) | Δ | Target / ref |
|---|---:|---:|---:|---|
| **ridge `materials[3]` rock albedo (ridgeMode)** | `{0.44,0.49,0.58}` | **`{0.90,1.00,1.15}`** | ×2.05 | coordinator's ridge rock knob adopted |
| ridge TR quadrant `L∈[35,55) & B>1.3R` blue-grey rock % / RGB | 2.32% / 26/39/55 | **20.33% / 26/40/61** | +18.01 pp ; +0/+1/+6 | ridge agent: ~9.3% RGB ~29/41/62–35/49/67 (dff7366 rock geometry differs from 8ab00c2) |
| TR crevice `L<25` % / RGB | 24.32% / 14/19/31 | **17.12% / 14/20/31** | −7.20 pp | crevices stay 15/21/32 ✓ |
| ridge overall L / p90 / p99 / clipCC | 50.82 / 119.56 / 182.90 / 96 | **50.85 / 118.55 / 182.43 / 96** | ~0 / −1.0 / −0.5 / 0 | L 50–58 ✓, clip <100 ✓ |
| ridge lower band L / snow% | 38.47 / 1.26 | **38.12 / 1.23** | −0.34 / −0.03 | 34–38 ✓, <3% ✓ (trimmed ridge fog cancelled rock lift in abyss) |
| `ice5` L / strictTeal% / snow% | 67.04 / 20.54 / 3.17 | **67.40 / 21.07 / 3.07** | +0.36 / +0.53 / −0.10 | 14–35% ✓ |
| ridge streak@12 / @16 | 4.22 / 4.55 | **4.34 / 4.70** | +0.12 / +0.15 | 4.2–4.8 ✓ (p5 4.34) |
| **lamp cone b170 % / R/B / p99** | **4.27 / 1.206 / 226.0** | **7.85 / 1.219 / 231.4** | **+3.58 pp / +0.013 / +5.3** | R/B 1.10–1.24 ✓; broader warm sweeping cone |
| lamp warm-bright CC (L>150, R>0.95B) % / largest px | 1.47 / 2483 | **3.19 / 4444** | +1.72 pp / +1961 | toward p5 3.11% / 9673 px |
| lamp overall p99 / clipped `L≥250` % / largest CC | 200.5 / 0.070 / 69 | **213.7 / 0.050 / 90** | +13.2 / −0.020 pp / +21 | p99 210–235 ✓, largest CC <100 px ✓ |
| lamp streak@12 / @16 | 8.29 / 8.20 | **5.40 / 6.18** | −2.89 / −2.02 | ≤7.5 ✓ (p5 4.34, p6 5.46) |
| lamp `bright>170` R/B / lower-band L / snow% | 1.142 / 42.31 / 0.77 | **1.191 / 49.28 / 0.59** | +0.049 / +6.96 / −0.18 | warm cone owns bright pixels |

Ridge rock knob intermediate checks (same world changes, rock tint only vs
rock + ridge fog trim): `{0.90,1.00,1.15}` alone gave ridge L **53.0**, lower
band **40.3**, ice5 strictTeal 20.72%, TR mid-blue-grey 26.33% RGB 27/41/62;
adding ridge fog `{0.018,0.026,0.040}` restored lower band **38.1** and ridge
L **50.8** while keeping TR mid RGB 26/40/61 and crevices 14/20/31 — adopted.

## 3. Verification / determinism

* Compile-check `/tmp/opencode/w25_world.o`: exit 0 (2 pre-existing header warnings only).
* Determinism twin `shot court.png 6 768 432`: `/tmp/opencode/w25_submitted/court.png`
  vs `/tmp/opencode/w25_det/court.png` and `/tmp/opencode/w25_verify/court.png` —
  identical MD5 **`5e5c5908732d1a0b66fbf777c925cf6a`** (DET=PASS).
* Exact render MD5s: `court.png` `5e5c5908732d1a0b66fbf777c925cf6a`,
  `ridge.png` `46c6579cf2c5c97877127f27bc80f61b`,
  `lamp/ridge_lamp_walk.png` `fb35c1ca1b293944bdc22d36f2b33fc0`.
* Royal-blue audit on final `court.png`, arch/banner ROI
  `(0.12,0.10)-(0.75,0.65)` and archFog union: **0 px** with `B/R>2.0 & B>120`;
  maximum `B/R` for any `B>120` pixel is **1.97** (v24 17.86).
* Sweep harness (scratch only): `/tmp/opencode/w25_build.sh`,
  `/tmp/opencode/w25_cand.py`, `/tmp/opencode/w25_cfg.py`,
  `/tmp/opencode/w25_score.py`, `/tmp/opencode/w25_submitted/`,
  `/tmp/opencode/w25_cands/`.
