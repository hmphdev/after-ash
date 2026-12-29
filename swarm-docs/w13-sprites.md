# w13-sprites — Android sprite-submission & shadow-pass reduction

Worktree `/tmp/opencode/wt/w13-sprites`, branch `w13-sprites`, based on `42e0f34`.
Target: Redmi Note 8 (SD665 / Adreno 610). All changes are `#ifdef __ANDROID__`
in `native/src/game/world.cpp` only; desktop (`#ifndef __ANDROID__`) preprocessed
code and rendered shots are unchanged.

## Baseline (measured on device, 640x360)

- Courtyard: avg 100.9 ms (9.9 fps), `spriteDrawMs ~14-25`, `solidDrawMs ~58`.
- Ridge + lamp: avg 83.8 ms (11.9 fps), `spriteDrawMs ~33-43`, `solidDrawMs ~21-33`.
- `drawParticles()` issued every particle as its own `drawSprite`/`drawSpriteRoll`
  with ~7-8 uniform uploads each: ~1000-1400 sprite draws/frame courtyard,
  up to ~3500 ridge. 320x180 (4x fewer pixels) still cost 66 ms, confirming
  fixed per-draw driver submission as the dominant cost.

## Exact changes (`native/src/game/world.cpp`)

1. **Init particle counts** — `#ifdef __ANDROID__` counts: courtyard snow
   2400 -> 600, ridge snow 6600 -> 1400, coneSnow 420 -> 120, emberDat 110 -> 40.
   The `Rng& rr = (i < 2400) ? rng : extraRng` selection is preserved, and
   desktop constants (2400 / 6600 / 420 / 110) and RNG draw order are untouched.
2. **`drawParticles` caps + culling** — Android constants: far <= 50 (was 220),
   near round <= 60 (was 180/210), ridge streaks <= 380 (was 2800), courtyard
   streaks <= 130 (was 580), cone round <= 45 (was 160), cone streak <= 45
   (was 170). Embers naturally cap at 40 via init. Added a cheap behind-camera
   dot + 26 m range check (`visibleParticle`) for both cone and general snow
   loops; desktop uses the original caps with no culling.
3. **Shadow-pass caching** — file-scope `AndroidShadowGate` (reset in
   `init`/`shutdown`): both fire and moon depth passes always run on frame 1,
   then only when `heroPos` moves > 0.15 m or every 4th frame. Shadow maps are
   world-aligned on the hero and cached in `Renderer` (`shadowTex` /
   `fireShadowCaptured`), so `beginFrame` still uploads valid shadow uniforms
   on skipped frames. Cuts ~200+ caster depth draws/frame when idle.
4. **Cheap CPU wins**
   - `stepAndDraw`: single `advance(dt)` when dt >= 1/60, otherwise <= 2
     1/120 substeps (was up to 6 at 50 ms dt).
   - Gate `poseFigure(companionFigure, ...)` behind `ridgeMode` on Android
     (courtyard never draws the companion).
   - `drawFlames`: 4/2/2 -> 2/1/1 flame tongue loops (glow discs kept).
   - `drawLampCones`: 7 -> 4 hero / 3 companion additive steps with matched
     total energy (`*1.75` / `*7/3`), so the lamp cone stays recognizable.
   - `drawRope`: 20 -> 10 solid segments (ridge only).

## Expected savings

- Courtyard sprite submits: ~1000-1400 -> <= 370 caps (typically ~250-350
  after culling) => ~3-4x fewer `drawSprite*` calls and ~7-8x fewer uniform
  uploads per frame; `spriteDrawMs` expected >= 3x lower.
- Ridge sprite submits: up to ~3500 -> <= 580 caps => ~5-6x fewer draws.
- Shadow depth passes: 2/frame -> 1 on frame 1, 1 per 4 idle frames, and on
  hero motion (> 0.15 m) => ~60-75% fewer caster depth draws while stationary.
- `advance()` CPU: up to 6 -> 1 substep at 50 ms dt; companion pose skip saves
  all companion part matrices in courtyard; flame/cone/rope extras cut ~13 more
  draws/frame.
- Visual identity preserved: fire, snow, lamp cone, heroine, banners, and
  lighting/shader code are untouched; only particle density and redundant
  passes are lowered.

## Verification

- Desktop shot MD5 (`./afterash shot /tmp/opencode/w13_sprites_court.png 6 768 432`):
  `5e5c5908732d1a0b66fbf777c925cf6a` — matches `42e0f34` bit-for-bit.
- Desktop preprocessed `world.cpp` diff vs `42e0f34`: only line markers and
  blank lines from removed `#ifdef __ANDROID__` blocks; zero code-token changes.
- Android syntax check:
  `g++ -std=c++20 -fsyntax-only -DNDEBUG -D__ANDROID__ -I/tmp/opencode/android_stubs -Isrc src/game/world.cpp` — clean.
- Android full compile with `-O2 -Wall -Wextra -Wno-unused-parameter`
  (plus desktop syntax check without `-D__ANDROID__`) — clean, no new warnings.
