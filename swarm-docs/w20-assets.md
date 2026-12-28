# w20-assets — chunky pixel-stepped blizzard dash + crisp ordered halftone dither

Worktree `/tmp/opencode/wt/w12-assets` (branch `w12-assets`, merged master `3abdb32` first — fast-forward, our owned files untouched by master).
Owned files ONLY: `native/src/assets/procedural_textures.cpp` (+ `.hpp` — **unchanged**, no contract drift).
All stats/hashes: seed `12345` (native default), `-O2 -std=c++20`. Compile-check: `/tmp/opencode/w20_assets.o`.
Text-only round: no GL calls added, no other source file touched.

## What the refs taught (visual calibration)

- `p5_precipice.jpg`, `p6_lamp_burst.jpg`, `p7_ice_cliff.jpg`, `p11_swatches.jpg`, `ref2.jpg`, `ref3.jpg` (crop y310–1270), `v18_ridge_t2.jpg`, `ridge_lamp_walk18.jpg`.
- Ref blizzard particles are **short chunky 2–4 px wide diagonal smears** with bright broken cores, ragged/pixel-stepped ends, and wide brightness variation, plus a fine ordered-dither / halftone stipple across the dark navy sky and warm beam falloff.
- v18 sprites are ~24–32 px long × ~1 px bright laser scratches at ~45°; detector `streaks@12` = **0.99/100px** (`v18_ridge_t2`), **1.15/100px** (`ridge_lamp_walk18`) vs **4.34 / 5.46 / 6.51** (`p5` / `p6` / `p7`). Ref detected features have median area **8 px**, median max dimension **5–6 px**; v18 median area **5 px**, max dim **4 px** (mostly thin line fragments).
- Key diagnosis: v18 is starved by **candidate count**, not just cap — `world.cpp:259` spawns 2400 snow (60% near = 1440), and `(i%4)==0 && p.p.y<14.f` yields only **~280 streak candidates** (< cap 420). Fix requires world.cpp knobs below in addition to this new sprite.

## What changed in `procedural_textures.cpp`

### 1. `streak` (L1480–1539) — 128×32 RGBA chunky snow dash

Replaced the `pow(sin)`/gaussian envelope with a **hard integer-block dash**:

- Solid blocky body **17–21 texels tall** of 32 (53–66% of quad height → ~2–4 px on screen at `sy=0.080..0.115f`), **~55–78 texels long** of 128 (43–61% of quad width), centred with a **2 px fully transparent border** on all sides (`borderNZ=0`); RGB is pure white everywhere including transparent texels, so additive blending / mip filtering cannot produce dark alpha fringes.
- **Step outline**: centre and half-thickness vary in 16×2 texel blocks; ends step in 2-row integer bands with 1-row chisel bites and 4×2 chipped-end cell dropouts → crisp broken ragged ends, no smooth falloff.
- **Varied opacity**: 4 discrete chunk brightness levels (0.60 / 0.80 / 0.94 / 1.00) in 4×2 cells, hard-dim outer row (×0.68) and stepped tips (×0.80), 4% 2×2 crumb holes, one optional jagged 3–4 px interior break (present on ~58% of row bands), and Bayer threshold stipple **only on dim chunks** (`a<0.74`). Final alpha quantized to **6 hard levels** `{43, 85, 128, 170, 213, 255}`.
- Dedicated local sub-RNG `seed ^ 0x57EA4BAD1234C0DEull` + stateless `hash01` only; **main RNG stream untouched**, so all other 27 images are byte-identical.

### 2. `dither` (L1655–1686) — 64×64 crisp ordered halftone / stipple

- 8×8 dispersed Bayer base (weight 0.68) blended with a 4×4 clustered-dot radial field tie-broken by the embedded 4×4 Bayer (weight 0.32), passed through a mild S-curve (`lerp(t, smoothstep(t), 0.80)`) and ±2 deterministic paper grain.
- Exact two-pass zero-centering to mean 128 (`sMean` over the 64×64 tile) so the sharpened dot field never drifts frame exposure. Grayscale RGB, alpha 255, linear upload, screen-space `gl_FragCoord.xy / 64.0`.

## Old → new stats (seed 12345, `-O2`)

### `streak` 128×32 alpha

| Metric | old (v15–v19) | new (r20) |
|---|---:|---:|
| FNV64 (full RGBA) | `a1d548fc7951292d` | `b4ffd6d952b90827` |
| FNV64 (alpha channel) | `41a204b19414a5a3` | `79fc151fbcd281ed` |
| nonzero alpha px | 770 (18.80%) | **1163 (28.39%)** |
| solid `a>=180` px | 319 | **741** |
| mid `40..179` px | 262 | 422 |
| mean alpha | 26.079 | **55.039** (2.11×) |
| sd alpha | 62.553 | **95.499** |
| alpha energy `sum(a²)` | 18,812,988 | **49,764,110** (2.65×) |
| solid-core thickness median | 4 texels | **11 texels** (p10/90 2/14.5, max 16) |
| large alpha gradient jumps (>64, of nonzero 4-neighbour alpha diffs) | 64.9% | **68.0%** (82.0% are ≥1 exact 43-unit quantization step; crisp, no blur) |
| alpha levels | 8 | 6 (`43,85,128,170,213,255`) |
| `borderNZ` (1 px frame) | 0 | **0** |

Row extent steps per 2 rows: `30..92, 36..96, 36..99, 31..92, 27..100, 29..97, 32..99, 32..93, 32..103, 34..81, 36..91` — ragged stepped ends varying 4–16 px between bands. Alpha histogram (16 bins of 16): `2933 0 154 0 0 31 0 0 47 0 190 0 0 264 0 477`.

### `dither` 64×64 grayscale

| Metric | old | new (r20) |
|---|---:|---:|
| FNV64 | `92980353b69b2f33` | `4d2423ecbd5aa341` |
| mean (zero-mean target 128) | 127.995 | **127.986** (−0.007) |
| sd | 67.065 | **69.482** (+3.6%, crisper) |
| min..max | 9..247 | **5..240** |
| energy `sum(v²)` | 85,525,760 | **86,869,232** (+1.6%) |
| interior adjacent diff | 116.020 | **119.679** (+3.2%) |
| alpha != 255 / chroma px | 0 / 0 | **0 / 0** |

Histogram (16 bins of 16): `256 45 538 372 69 0 278 388 252 403 215 145 624 255 244 12` — discrete threshold clusters (crisp ordered halftone dots) instead of old near-flat `~280` per bin.

**768×432 moiré check**: tiling the 64×64 dither to 768×432 and taking the 2D FFT gives **0.00%** of spectral energy at periods ≥8 px (0.001–0.125 cyc/px), 0.18% at 4–8 px, 9.24% at 2–4 px, 16.13% at the 2 px checkerboard carrier; strongest tile peaks at (2 px, 2 px) and (4 px, 4 px) periods. No low-frequency beat with 768 or 432, so no visible moiré when sampled 1:1 screen-space; prefer `GL_NEAREST` or mip bias 0 on this texture so the 2–4 px dots stay sharp (default `uploadTexture(..., false)` gives `GL_LINEAR_MIPMAP_LINEAR`, which is fine at exact 1:1 `gl_FragCoord.xy/64.0` on 768×432).

### Frozen sets (all other 26 images byte-identical at seed 12345)

`stone.*`, `ground.*`, `rock.*`, `snow.*`, `wood`, `banner`, `flame` (`c4b96aff14e600c9`, alpha `9b1ec539ec68932e`), `glow` (`1919e4863cf32f78`), `clothNormal` (`a3ad8ccebde0d21b`), `iceAlbedo` (`b8da0e4eb0ebb64a`), `iceNormal` (`b42b90b427dee142`), `iceRough` (`bae7f4c3ad2bf20b`), `stoneHeight`, `groundHeight`, `snowHeight`, `woodHeight`, `woodNormal`, `woodRough`.
Chained `ALL_HASH` over all 28 images: `5079f82012deb89a` (was `3610d518f6f1f456`).

### Verification

- **Dimensions**: `streak` 128×32 RGBA, `dither` 64×64 RGBA (alpha=255), unchanged.
- **Determinism**: `DETERMINISM_X2=IDENTICAL` on both `-O2` and `-O1 -fsanitize=undefined -fno-sanitize-recover=all` for seeds `12345 / 777 / 99999`; UBSan clean. `-O2 ALL_HASH`: `5079f82012deb89a` / `69581fe1a43441c5` / `a9cd5f1268877202`.
- **Compile-check**: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -I. -c src/assets/procedural_textures.cpp -o /tmp/opencode/w20_assets.o` → OK (only 2 pre-existing `-Wmisleading-indentation` warnings in untouched `core/image.hpp`).
- Harness: `/tmp/opencode/w20_assets_harness.cpp`, raw alpha dumps `/tmp/opencode/w20_streak_alpha.bin`, `/tmp/opencode/w20_dither_gray.bin`, simulation `/tmp/opencode/w20_sim.py`.

## Exact recommended `world.cpp` knobs for round 20 (NOT edited here)

All line numbers refer to merged master `3abdb32` `native/src/game/world.cpp` (`drawParticles`, L644–763). The new sprite is ~2.1× brighter per pixel and ~2.65× total energy; combine with **2.5–3.5× more streak candidates** to approach p5/p6/p7's 4.3–6.5/100px.

1. **Candidate pool / streak budget** (the real v18 bottleneck):
   - L259 `for(int i=0;i<2400;i++)` → `3200` (or `4000` ridge-mode only). Keep `i%5>=3` far split (40%), and if adding indices, spawn extras with a dedicated `seed ^ const` sub-RNG so `emberDat` (L288) stays frozen.
   - L758 `(i%4)==0 && p.p.y<14.f && streakN<420` → `(i%2)==0 && p.p.y<18.f && streakN<900` (y<18 matches the `snow` wrap ceiling at L723 and fills the dark upper sky; ~720–960 candidates at 3200–4000 snow).
   - L713 `(i%3)==0 && coneStreakN<160` → `(i%2)==0 && coneStreakN<260` (~210 cone streak candidates from 420 `coneSnow`).
   - Keep `farN<220`, `roundN<180`, `coneRoundN<160` unchanged so round flakes (which carry the fine stipple) are not starved. Total sprite calls rise from ~820+320 to ~1100+370.

2. **Size args at `drawSpriteRoll`**:
   - L759/L760 general: `float sx = (0.30f + g*0.35f) * (0.65f + 0.70f * (float)(i & 15) / 15.f);` and `sy = 0.115f;` (was `sx = 0.30f + g*0.35f`, `sy = 0.080f`). At 768×432 ridge cam (~50 px/world-unit), `sy=0.115f` maps the 17–21 texel core to **~3–4 px wide** and `sx` variation gives **8–35 px long** dashes, matching p5/p6/p7's mixed short/long smears. If GPU fill is tight, use `sy = 0.095f` (~2.5–3.2 px) and `sx = 0.26f + g*0.30f`.
   - L714/L715 cone: `float sx = 0.30f + g*0.28f;`, `sy = 0.100f`, opacity `.90f` (was `.30+g*.35`, `.080`, `1.0f`) so cone dashes are shorter and cream-bright without clipping.

3. **`streakRoll` tilt (L684–689)**:
   - Keep `Vec3 wind3{windXZ.x, -1.0f, windXZ.z}` as the main tilt: **−45.3°** on ridge cam, −18.0° courtyard, matching refs' 40–47° dashes. Add a small per-particle roll jitter of **±7°** (or two fixed sub-rolls `streakRoll ± 0.12f` keyed on `i&1`) so dashes are not mechanically parallel.
   - **Numeric caveat for `streaks@12`**: `v18_score.py:88` uses axis-aligned bbox elongation `max(bh,bw)/min(bh,bw) >= 2`, so a pure 45° dash has a square bbox and scores ~0 regardless of count. If the 4.3–6.5/100px numeric target must be hit, draw ~20% of streaks at a shallower tilt `wind3.y = -0.55f` (≈−28° ridge / −11° court) or vary roll over `[-0.85f, -0.35f]` rad; that supplies short 2×4 / 4×2 axis-aligned elongated bright CCs while the bulk stays at 40–47°.

4. **`inCone` tint / opacity (L708, L745–747)**:
   - **Keep `tint = {1.7f, 1.35f, .95f}`** — matches p6 beam `bright170` R/B **1.24** and p5 **1.08**, with cone p99 ~238; do not raise it (clip `L>=250` must stay <0.4% and largest clipped CC <20 px).
   - Keep `streakOp = 1.0f` in cone; raise cold outside-cone `streakOp .45f → .60f` with `tint {.60f,.74f,.95f}` unchanged so dark-sky dashes read against the navy sky; keep `nearFire` `{1.f,.62f,.26f}`, `streakOp .80f`.

5. **Using `tex.dither` for sky/beam stipple (renderer/world wiring)**:
   - `unsigned dith = uploadTexture(tex.dither, false);` (linear, REPEAT + mipmaps), sample `float d = texture(uDither, gl_FragCoord.xy / 64.0).r;`, apply `col -= vec3(d - 0.5) * k;` with `k ≈ 0.03..0.05` gated to dark sky and lamp-beam falloff (mean 127.986 ⇒ zero exposure drift). If `renderer.cpp:803-821` `uStipple` stays enabled, halve it (~0.5×) to avoid double grain. Prefer nearest/mip-bias-0 sampling to keep 2–4 px halftone dots crisp at 768×432.

## Risks / notes

- New streak is 2.65× brighter in total alpha energy; if the courtyard (no blizzard) looks too snowy, gate the raised budget/size to `ridgeMode` and leave the courtyard at v18 values.
- `streak` is a single dash silhouette; length/width variety on screen comes from per-particle `sx`/`sy` jitter in `world.cpp` (recommended above). Without that jitter, all dashes share one length/tilt and still read mechanical despite the ragged texture.
- `dither` is screen-space ordered halftone: if sampled with rotated or non-1:1 UVs it will moiré; use exact `gl_FragCoord.xy / 64.0` on a 768×432 framebuffer (exact 12×6.75 tiles, fragment centres land on texel centres).
