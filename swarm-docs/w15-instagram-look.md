# w15-instagram-look — ridge Instagram look + courtyard value hierarchy

Branch `w15-instagram-look` (base `4f7fa06`). Owned files: `native/src/game/world.{cpp,hpp}`,
`native/src/render/renderer.cpp`, `native/src/main.cpp`, `android/app/src/main/cpp/android_entry.cpp`,
`android/app/src/main/java/com/hmphdev/afterash/{AfterAshView,MainActivity}.kt`, this doc.
`native/src/scene/ridge.cpp/hpp` untouched (owned by another agent).

## A. Ridge camera & 4:5 portrait framing (`world.cpp`, `main.cpp`, Android)
- `World::init` ridge camera: `az 0.48 -> -1.40`, `el 0.50 -> 0.70`, `dist 9.4 -> 13.0`
  (ledge flips `\` -> `/`, figures 18% -> 11.5% of frame height, ~40-50% dark void).
- `heroYaw 1.06 -> -2.08` (front = `+u`, walking into beam); `companionPos = heroPos - u*1.35`
  (trails lower-left on the ledge).
- Camera target bias: `tgt = {tgtX - 1.25f, ridgeSurfaceHeightAt(tgtX,tgtZ) + 1.60f, tgtZ + 1.90f}`.
  Projected 4:5 feet UV: hero `(0.37, 0.50)`, companion `(0.27, 0.56)`, figure height ~11.5%.
- `fogDensityScale` ridge `2.6 -> 1.4` so additive cone haze and blizzard streaks survive sprite
  `vFogFade = exp(-(fogDensity*scale*dist)^2)` at the 13 m camera.
- Desktop shot `AA_SCENE=ridge ./afterash shot ... 2 576 720` uses 4:5; script mode defaults
  `cur.lampOn = ridgeMode`.
- Android runtime aspect switch: `android_entry.cpp` `fboHeightFor(w, ridge)` returns `w*5/4` on
  ridge (576x720) and `w*9/16` on courtyard (576x324); `refreshFboSize(ridge)` is called from
  `initWorld`, `nativeStep` and `nativeResize`. `AfterAshView.applyFixedSize()` (now public) uses
  `w*5/4` when `input.ridgeMode`, with a ~2 Hz poll for prop or scene changes. `MainActivity`
  switches `requestedOrientation` PORTRAIT/LANDSCAPE with the scene, sets `lampOn=true` on ridge,
  and `InputState.lampOn` defaults true.

## B. Lamp ON by default + focused cone / chiaroscuro (`world.hpp`, `world.cpp`)
- `World::lampOn` default `false -> true`; `World::init` sets `lampOn = ridgeMode` (courtyard OFF).
- Ridge moon/ambient: `moonIntensity 0.90 -> 0.30`, `ambientIntensity 0.70 -> 0.45`;
  lamp-on dimming `*0.25 / *0.42 -> *0.40 / *0.58`.
- Hero spot: `cosInner .30 -> .92`, `cosOuter .01 -> .80`, `intensity 1.30 -> 3.4`,
  `range 42 -> 20`, `color {1,.68,.30} -> {1,.72,.36}`; aim `dir.y -0.22 -> -0.70`.
- Companion spot: `cosInner .40 -> .55`, `cosOuter .10 -> .20`, `range 34 -> 24`,
  `color {1,.70,.40} -> {1,.72,.36}`.
- `points[3]` mid-cone fill: `facing*7.0 + y2.6 -> facing*4.5 + y2.2`, `intensity .55 -> .78`,
  `range 34 -> 24`, `color {1,.58,.24} -> {1,.66,.32}`.
- Ridge exposure lamp bonus `+0.14 -> +0.08`; ridge `fogColor {0.018,.026,.040} -> {0.036,.042,.054}`,
  `fogDensity .055` unchanged.
- `drawLampCones`: hero throw `5.2 -> 7.0 m`, `op .080*exp(-d/3.2) -> .070*exp(-d/3.6)`,
  `size .50+d*.65 -> .60+d*.75`, tint `{1,.60,.18} -> {1,.73,.40}`;
  companion `op .0093 -> .014`, `exp(-d/3.2) -> exp(-d/3.6)`, tint `{1,.56,.16} -> {1,.70,.36}`.
- Blizzard streaks: `wind3.y -1.0 -> -0.55`, `wind3s.y -0.20 -> -0.62` (~40-45 deg diagonal under
  the 4:5 ridge camera); general `sx (0.22+g*.24)*(0.65+.70*(i&15)/15) -> (0.13+g*.12)*(0.70+.60*(i&15)/15)`,
  `sy .090 -> .048`; cone streak `sx .19+g*.16 -> .12+g*.10`, `sy .068 -> .045`;
  near-lens cull `4.5 -> 5.5 m`; desktop `kStreakCap 2800 -> 1700`; ridge streak opacity
  `0.72 -> 1.15`, cone streak `0.62 -> 0.72`, cone tint `{1.20,.88,.50} -> {1.25,.84,.42}`.

## C. Courtyard value hierarchy (`world.cpp`, `renderer.cpp`)
- `fogColor {0.014,0.029,0.068} -> {0.014,0.024,0.038}`, `fogDensity .026 -> .038`;
  sky clear `{0.012,.025,.048} -> {0.012,.022,.038}`.
- Fire `points[0]` `range 5.2 -> 3.8`, `intensity 7.2 -> 5.0` (cap `8.5 -> 6.5`);
  `points[1]` `range 2.8 -> 2.0`.
- `materials[1]` tint `{.80,.80,.86} -> {.68,.68,.73}`, `materials[2]` `{.46,.46,.50} -> {.39,.39,.43}`
  (courtyard only; ridge mat 2 unchanged).
- `drawPost(simTime, .34f, .050f) -> (.48f, .030f)` (vignette 0.48, grain 0.030).
- `darkSpeck` weight `.60 -> .40`, `midDither` `1.5 -> 1.0`.

## D. Figure rim / grounding + 4x4 Bayer ordered dither (`renderer.cpp`)
- Extended charcoal/coat/skin rim gate to `uPointIntensity[0] > 0.0 || (uSpotCount > 0 && uPointIntensity[3] > 0.0)`
  so ridge gets the cool moon rim stacks too.
- Added subtle warm fire-facing rim on heroine coat/skin in courtyard (`uPointColor[0] * 0.012`,
  range-gated 1..4.2 m).
- New ridge lamp rim block (`uSpotCount > 0 && uPointIntensity[3] > 0.0`) with material gate
  `max(uCoatDark, uSkinShade, uHasNormal*(1-uHasRough)*(1-uMetallic))`: warm lamp rim
  `uSpotColor[0]*0.055` on the beam side + cool moon rim
  `uMoonColor*uMoonIntensity*0.22*{.55,.78,1.20}` on the opposite edge.
- Mobile compact shader gets a matching warm lamp rim (`uSpotParam.x > 0`, cost 1 dot + 1 mad).
- Both desktop `kPostFS` and mobile `kPostFSMobile` now include `aaBayer4()` recursive 4x4
  Bayer ordered dither (0..15), amplitude `0.022`, gated to dark/mid navy luminance
  `smoothstep(.015,.07) * (1 - smoothstep(.22,.48))` → ~2-3 display luma halftone screen
  after the low-res FBO upscale; raw `uGrain` stays low (0.030).

## Verification — measured before/after (L = Rec.709 on 0-255 sRGB)
Shots: `AA_SCENE=ridge ./afterash shot ig_ridge.png 2 576 720` and
`./afterash shot ig_court.png 6 768 432`; `native/make -j4` clean.

| Metric | ridge before | ridge after | ref2_game | court before | court after | ref1 |
|---|---|---|---|---|---|---|
| p10 | 21.1 | 19.9 | 17.1 | 24.6 | 19.2 | 15.1 |
| p50 | 46.6 | 33.9 | 36.7 | 42.0 | 34.8 | 35.1 |
| p90 | 134.7 | 100.4 | 125.3 | 119.5 | 88.1 | 82.3 |
| dark L<30 (%) | 30.8 | 38.2 | 44.7 | 22.3 | 37.3 | 40.6 |
| clip >250 (%) | 0.81 | 1.02 | 0.00 | 0.68 | 0.29 | 0.10 |
| mean B/R | 1.686 | 1.279 | 1.246 | 0.988 | 1.110 | 1.092 |
| canonical warm% | 0.00 | 0.03 | 0.32 | 19.50 | 7.48 | 10.34 |
| canonical teal% | 12.87 | 10.13 | 2.21 | 0.02 | 0.01 | 0.17 |
| broad warm% (r>g*1.05, r>60) | 0.02 | 3.73 | 11.55 | — | — | — |
| broad teal% (g,b>r*1.10, g>40) | 52.38 | 14.93 | 9.73 | — | — | — |
| tight cone ROI B/R | 1.581 | **0.938** | 0.847 | — | — | — |
| dark-band 4px RMS | 16.94 | 8.63 | 8.16 | — | — | — |

Canonical warm/teal = NUMERIC-TARGETS preds; broad ratios track the four Instagram analyses'
windows (`warm ~5-9%`, `teal ~15-22%`, cone ROI B/R `~0.93-1.0`): tight cone ROI B/R is 0.938
and broad teal 14.9% lands on the target band; broad warm 3.7% is near the 5-9% band without
exaggerating the snow into orange. Figure height 11.5% (feet UV 0.37/0.50 hero, 0.27/0.56
companion), ~40-50% dark void, Bayer halftone RMS 8.63 vs ref2 8.16.

Android syntax checks (`g++ -std=c++20 -fsyntax-only -DNDEBUG -D__ANDROID__
-I/tmp/opencode/android_stubs -Isrc`) clean for `renderer.cpp`, `world.cpp`, `main.cpp` and
`android_entry.cpp`; mobile post GLSL dump verified to contain `aaBayer4` + `bayGate`.
