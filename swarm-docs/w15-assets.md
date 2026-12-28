# w15-assets — illustrated weathered surfaces, choppy snow dash, height/dither maps

Worktree `/tmp/opencode/wt/w12-assets` (branch `w12-assets`, merged master `502f499` first).
Owned files ONLY: `native/src/assets/procedural_textures.hpp`, `native/src/assets/procedural_textures.cpp`.
All stats/hashes below: seed `12345` (native default), `-O2 -std=c++20`.
Text-only round: no image reads, no GL calls added, no renderer/world edits.

## Contract additions (`procedural_textures.hpp`)

All existing field names, types, order, dimensions, and the
`generateProceduralTextures(uint64_t)` / `heightToNormal(...)` signatures are unchanged.
Five new `Image` fields appended at the end of `ProceduralTextures`:

| Field | Size | Encoding | Upload | UV tiling |
|---|---|---|---|---|
| `stoneHeight` | 256×256 | grayscale relief (dark=recessed mortar/chips, bright=ashlar face) | linear `srgb=false` | same as `stone.*` (`kStoneWoodTile`) |
| `groundHeight` | 512×512 | grayscale relief (dark=flagstone seams, bright=plates/pebbles) | linear `srgb=false` | same as `ground.*` (`kGroundTile`) |
| `snowHeight` | 256×256 | grayscale relief (fine wind ripples + granular powder, no cloudy blobs) | linear `srgb=false` | same as `snow.*` |
| `woodHeight` | 256×256 | grayscale relief (grain grooves, knots, splinters, hewing facets) | linear `srgb=false` | same as `wood` (`kStoneWoodTile`) |
| `dither` | 64×64 | monochrome 8×8 ordered Bayer + subtle paper grain, RGB grayscale, alpha 255; mean 128.0, sd 67.1, range 9..247 | linear `srgb=false` | screen-space (`gl_FragCoord.xy / 64.0`) |

All five are power-of-two, so `uploadTexture(img, false)` in `renderer.cpp:883` gives
`GL_REPEAT` + `GL_LINEAR_MIPMAP_LINEAR` + mipmaps automatically. `heightImage(hh, W, Hh)`
already writes `u8unit(clamp01(h))` to R=G=B, alpha 255, so dark = low height = recessed,
bright = high = raised, matching the `heightToNormal` convention.

### Binding contract for coordinator (wire in `world.cpp`; NOT edited here)

```cpp
unsigned sh = uploadTexture(tex.stoneHeight,  false);  // mat1/mat2 uHeightMap
unsigned gh = uploadTexture(tex.groundHeight, false);  // mat0 uHeightMap
unsigned nh = uploadTexture(tex.snowHeight,   false);  // mat4 uHeightMap
unsigned wh = uploadTexture(tex.woodHeight,   false);  // mat5/mat6 uHeightMap
unsigned dh = uploadTexture(tex.dither,       false);  // post/solid pass uDither
```

Recommended cheap shader use (no extra geometry, 0–2 extra taps):
- **Mortar / crevice AO (1 tap, strongest win):**
  `float h = texture(uHeightMap, vUv).r; albedo.rgb *= mix(0.45, 1.0, smoothstep(0.08, 0.45, h));`
  This deepens stone mortar (~`h=0.10..0.16`) and flagstone seams (~`h=0.17..0.27`)
  without adding tris, and gives snow powder micro-shadowing.
- **Cheap relief parallax (1–2 taps, stone/ground only):**
  `vec2 duv = viewDirTS.xy / max(viewDirTS.z, 0.25) * uHeightScale * (0.5 - h);`
  sample albedo/normal/rough at `vUv + duv`, `uHeightScale ≈ 0.006..0.012` UV units
  (~1–2 cm at `kStoneWoodTile=1.8m`); clamp tap count to 2 on mobile.
- **Dither / halftone grain (post or solid FS):**
  `float d = texture(uDither, gl_FragCoord.xy / 64.0).r;`
  `color -= (d - 0.5) * k;` with `k ≈ 0.02..0.05` weighted toward dark sky and the
  headlamp beam falloff (avoid raising %<12 or blowing highlights; `dither` is zero-mean
  so it preserves frame luminance). Screen-space UV keeps the grain stable under camera motion.

### Tiling advice (renderer owned; NOT edited here)

- `native/src/render/geometry.cpp:18`: `kStoneWoodTile = 1.8f` is shared by stone and wood.
  At 1.8 m/tile the new 64×128 ashlar blocks are ~0.45 m tall × 0.90 m wide (2:1).
  For larger, more monumental arch voussoirs, split into `kStoneTile ≈ 2.6..3.2f`
  (blocks ~0.65–0.80 m tall × 1.3–1.6 m wide) while keeping `kWoodTile = 1.8f`.
- Even at 1.8 m, per-block tone/tilt/chip/chisel/lichen variation plus quarter-block wrap
  offsets reduce obvious repetition; if wide flat arch faces still tile, add a low-frequency
  world-space macro tint/soot modulation in the solid shader (no texture change needed).
- `kGroundTile = 6.0f` gives ~0.6 m flagstones from the 10×10 toroidal Voronoi plate grid.

## What changed (line ranges in `procedural_textures.cpp`)

- Helpers L29–88: stateless `hash01`, 8×8 Bayer matrix `bayer8f`, `hairlineCrack`.
- **Stone** L288–544: legacy `bh=26, bw=64` brick loop retained verbatim (RNG stream frozen);
  L373–542 overlay replaces colour/height with 4 courses × 2 staggered 64×128 ashlar blocks
  (3 px deep mortar grooves, beveled arrises, 16 angular corner-erosion chips, 260 diagonal
  chisel gouges, lichen/soot, 7 hairline fractures, 420 mineral chips). Quarter-block offsets
  keep joints off the UV wrap. `heightToNormal` strength `3.65 → 4.0`; `stoneHeight` emitted.
- **Ground** L546–871: old mounds ×0.45, soft blotch/dust alphas ×0.55/×0.65 (same draw counts);
  L751–869 new 10×10 toroidal jittered Voronoi flagstone plates with sine-warped jagged
  edges, dark mortar seams, fine ash/dust in crevices, per-plate tilt/tone, 34 hairline
  fractures, 1900 pebble grain dots and 300 dry-grass flecks. `heightToNormal` `1.25 → 2.4`;
  `groundHeight` emitted.
- **Rock** L873–941: frozen, byte-identical.
- **Snow** L943–1090: drift blob amplitude ×0.45 (less cloudy); L1057–1087 dedicated granular
  powder relief (28-cycle fine wind ripples + per-pixel grain + 1400 powder clumps) on the
  height field. `heightToNormal` `1.05 → 1.35`; `snowHeight` emitted. `snow.albedo` frozen.
- **Wood** L1092–1220: `wh` height buffer added; L1131–1217 dedicated sub-RNG rough-hewn
  overlay (angled adze facets, 7 whorled dark knots, 85 tapered splinters, pale abraded
  sharpened-tip wear near V ends, 900 grit dots). `woodHeight` emitted.
- **Banner** L1221–1367: L1271–1365 woven 3 px warp/weft crosshatch, 3 vertical fold shadows,
  20 tide-lined water/ash stains, 14 vertical drips, 140 dangling 1 px frayed threads along
  torn/bottom edges, 40 hem pinholes. Tears and sigil preserved; main RNG untouched.
- **Flame / glow** L1368–1452: frozen, byte-identical (flame alpha hash unchanged).
- **Streak** L1453–1508: `pow(sin(pi*u),1.5)` laser replaced with choppy snow dash — per-row
  ragged pixelated ends (2-row stepped), uneven thickness along u, 2 choppy breaks, coarse
  8×4 chunk brightness, 8×8 Bayer dither on ends/rim, 3.5% crumb holes, 8-level stepped
  alpha, guaranteed transparent 1 px border. Dedicated sub-RNG; main stream frozen.
- **ClothNormal / ice** L1509–1621: frozen, byte-identical.
- **Dither** L1623–1640: new 64×64 `Image dither`.

RNG discipline: every new generator uses a dedicated `seed ^ const` sub-RNG or stateless
`hash01`; the main `Rng` draw count/order in every pre-existing block is unchanged, so all
frozen downstream textures remain byte-identical.

## Old → new stats (seed 12345, `-O2`)

`L = .2126R + .7152G + .0722B`; `sdL` = luminance stddev; RGB = channel means.
`strength` is the `heightToNormal` strength used for the normal map.

| Image | old meanL → new | old sdL → new | old B/R → new | normal strength old → new | FNV64 old → new |
|---|---:|---:|---:|---:|---|
| stone.albedo | 97.424 → **99.446** | 23.391 → **21.324** | 1.087 → 1.108 | 3.65 → **4.00** | `d6d173af1db3f874` → `88718f6c2874f44b` |
| stone.normal | 133.408 → **133.986** | 36.377 → **25.460** | — | | `9b2bf1ccf2d8d415` → `9075c721bb8bc7c1` |
| stone.roughness | 196.331 → **194.388** | 13.321 → **12.909** | — | | `c5e779696c4cf967` → `93f1bb1b14494b72` |
| ground.albedo | 102.107 → **101.501** | 3.683 → **7.437** | 1.104 → 1.103 | 1.25 → **2.40** | `15be5b8e628bdef9` → `d97849c9387a5234` |
| ground.normal | 136.712 → **136.479** | 2.305 → **15.068** | — | | `b3ddcb720f57a0bf` → `fd16420ee378d9e6` |
| ground.roughness | 198.023 → **190.264** | 11.293 → **6.301** | — | | `3194a7969e436e65` → `7753922d0e2913f7` |
| rock.albedo / normal / roughness | 74.563 / 136.542 / 216.580 | frozen | — | 2.00 frozen | `7673f390…` / `a804bddc…` / `87c76625…` frozen |
| snow.albedo | 217.924 → **217.924** (frozen) | 4.435 → 4.435 | 1.062 → 1.062 | 1.05 → **1.35** | `b4c0a9a1fe90d9ee` frozen |
| snow.normal | 136.712 → **136.692** | 2.608 → **5.089** | — | | `19a7bbc696a71c5b` → `acd80a3d2ad020c5` |
| snow.roughness | 163.366 → **163.169** | 7.962 → **7.907** | — | | `5a38fc1c75b175ee` → `48e73dbbc853b6db` |
| wood | 84.841 → **84.670** | 16.325 → **16.772** | 0.495 → 0.496 | — | `a8e1fcc9b1ab1f47` → `b10732892471a73f` |
| banner | 73.095 → **70.213** | 19.715 → **20.823** | 0.647 → 0.649 | — | `8a8a8eebe4e773eb` → `2d68f798a15c03fe` |
| flame | 126.312 → 126.312 (frozen) | 41.395 → 41.395 | — | — | `c4b96aff14e600c9` frozen (alpha `9b1ec539…` frozen) |
| glow | 255.000 (frozen) | 0.000 | — | — | `1919e4863cf32f78` frozen |
| streak (RGB) | 255.000 → 255.000 | 0.000 | — | — | `8701f6dec9e1e815` → `a1d548fc7951292d` (alpha `41a204b19414a5a3`) |
| clothNormal | 136.539 (frozen) | 12.833 | — | 1.10 frozen | `a3ad8ccebde0d21b` frozen |
| iceAlbedo / iceNormal / iceRough | 83.097 / 136.251 / 52.257 | frozen | — | 3.20 frozen | `b8da0e4e…` / `b42b90b4…` / `bae7f4c3…` frozen |

### New grayscale images (seed 12345)

| Image | size | meanL | sdL | min..max | FNV64 |
|---|---|---:|---:|---|---|
| `stoneHeight` | 256×256 | 188.812 | 53.731 | 0..255 (mortar ~26–41, face ~194–240) | `8fad5445188c30a1` |
| `groundHeight` | 512×512 | 163.486 | 26.226 | 0..213 (seams ~43–69, plates ~170–215) | `f8ea3d2e156d8263` |
| `snowHeight` | 256×256 | 182.939 | 13.075 | 135..229 | `44119314e5486fff` |
| `woodHeight` | 256×256 | 147.801 | 30.267 | 30..243 | `f51d3aad7e992e8a` |
| `dither` | 64×64 | 127.995 | 67.065 | 9..247 | `92980353b69b2f33` |

### Seam / luminance / morphology checks

- **Ground albedo**: mean `102.107 → 101.501` (−0.59%, no frame brightening), B/R `1.104 → 1.103`
  (cool blue-slate preserved), seamLR/TB `0.581/0.550` vs interior adjacent `0.689` (seamless),
  sdL `3.683 → 7.437` (2.0× breakup), 16×16 blocks `>mean+10 = 0.000%`, max block mean
  `109.22` (+7.72); no bright blotches. `groundHeight` seamLR/TB `2.797/2.869` vs adj `2.168`.
- **Stone**: seamLR/TB `4.853/4.684` vs adj `2.162` (quarter-block offset removed the old
  26-px course wrap discontinuity: old seamTB `8.770`, normal seamTB `51.232 → 5.161`).
  `stoneHeight` seamLR/TB `5.523/5.246` vs adj `3.243`. Normal sd dropped `36.4 → 25.5`
  because there are fewer (but deeper, 3 px) joints on larger blocks; compensate depth in the
  shader via `uHeightMap` AO/parallax rather than raising `normalScale`.
- **Snow**: albedo byte-identical; normal sd `2.608 → 5.089` (crisper powder relief),
  `snowHeight` seamLR/TB `6.609/7.109` vs adj `2.383` (periodic ripples + per-pixel grain).
- **Streak** (128×32): 770/4096 nonzero alpha pixels (18.80%), 319 solid `>=180`, 451 dithered
  fringe/crumb pixels, mean alpha `26.08`, `borderNZ=0` (no harsh rect edges). Row profiles show
  stepped ragged ends (first/last x vary per row by 8–14 px) and 2 choppy mid-dash breaks.
  RGB stays pure white for renderer tinting.
- **Dither** (64×64): zero-mean Bayer 8×8 tiled with ±5 paper grain; seamLR/TB high by design
  (ordered threshold jumps), intended for screen-space `gl_FragCoord` sampling only.

### Determinism / compile / sanitizers

- **Double-generate hash**: `DETERMINISM_X2=IDENTICAL` for seeds `12345`, `777`, `99999`
  on both `-O2` and `-O1 -fsanitize=undefined -fno-sanitize-recover=all` builds.
  `ALL_HASH` over all 25 images (FNV-1a 64 chained): `-O2 seed12345 = 8aa9ac9df3460b4e`;
  UBSan `-O1` seeds `12345 / 777 / 99999 = b2736fbddf284490 / bac679ea8e643d01 /
  84fc3424f4fd1a7d` (small float-to-byte FMA rounding differences between `-O1`/`-O2` are
  pre-existing; repeat generation within a build is bit-identical). UBSan clean on all 3 seeds.
- **Compile-check**: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -I. -c
  assets/procedural_textures.cpp -o /tmp/opencode/w15_assets.o` → OK (only the 2 pre-existing
  `-Wmisleading-indentation` warnings in untouched `core/image.hpp`).
- **No-GL harness**: `/tmp/opencode/w15_assets_harness.cpp` → `/tmp/opencode/w15_assets_harness`;
  full old/new stats in `/tmp/opencode/w15_assets_old.txt` and `/tmp/opencode/w15_assets_new.txt`.

## Risks / notes for coordinator

- `ground.normal` sd jumped `2.305 → 15.068`; `materials[0].normalScale` is `.38f` in
  `world.cpp`, so effective relief is tamed. If flagstones look too chiseled under the moon
  light, lower `normalScale` to `.25..30f` or `heightToNormal` strength `2.4 → 1.8`.
- Stone blocks are now 4× fewer per tile; if arches read *too* large, split `kStoneWoodTile`
  as advised above instead of shrinking the texture's block size.
- `banner` meanL dropped `73.1 → 70.2` due to fold troughs and stains; tint `(0.26,0.30,0.38)`
  on `materials[8]` is unchanged, so banners will read slightly darker and more draped.

## Addendum — bark PBR for `makeSnowTree` (`mat5` / `mat6`)

Two more fields appended to `ProceduralTextures` (all previous field names/order/sizes and
function signatures unchanged):

| Field | Size | Encoding | Upload |
|---|---|---|---|
| `woodNormal` | 256×256 | `heightToNormal(woodHeight, 2.5f)` — grain grooves, knots, adze facets, splinters | linear `srgb=false` |
| `woodRough` | 256×256 | grayscale roughness derived from the wood height float buffer + fine grain and longitudinal splinter variance; raised hewn/worn ridges smoother, grooves/knots rougher | linear `srgb=false` |

Seed 12345 stats (`-O2`):

| Image | meanL | sdL | min..max | RGB | seamLR / seamTB / adj | FNV64 |
|---|---:|---:|---|---|---|---|
| `woodNormal` | 136.342 | 12.947 | 87.1..184.5 | (127.46, 127.50, 250.06) | 10.608 / 12.566 / 4.062 | `53e99a3613096e1a` |
| `woodRough` | 222.061 (`=0.871`) | 5.249 | 204..242 (`0.800..0.949`) | (222.06, 222.06, 222.06) | 3.824 / 4.254 / 1.245 | `ff9ebd005740636e` |

`wood` (`b10732892471a73f`) and `woodHeight` (`f51d3aad7e992e8a`) are **byte-identical** to
the pre-addendum build, as are all 25 other images. No main RNG draws added: `woodRough`
uses one dedicated phase RNG (`seed ^ 0xA0B1C2D3E4F50617ull`) plus stateless `hash01`.

### Exact material binding contract for `world.cpp` (snow-tree agent / coordinator)

Current `world.cpp:49,80-83` only uploads `wMap = uploadTexture(tex.wood, true)` and sets
`materials[5]` (`wood`, albedo + constant `roughness=.95f`) and `materials[6]` (`woodDark` =
copy of `materials[5]` with darker `albedoTint`). Wire the bark PBR set as:

```cpp
  unsigned wMap = uploadTexture(tex.wood, true);
  unsigned wN   = uploadTexture(tex.woodNormal, false); /* linear, 256x256, REPEAT + mipmaps */
  unsigned wR   = uploadTexture(tex.woodRough,  false); /* linear, 256x256, REPEAT + mipmaps */

  /* 5 wood — bark/rough-hewn timber (also used by snow-tree bark halves) */
  materials[5].map = wMap;   materials[5].normal = wN;   materials[5].rough = wR;
  materials[5].hasMap = true; materials[5].hasNormal = true; materials[5].hasRough = true;
  materials[5].albedoTint = L(0.45f, 0.38f, 0.30f);
  materials[5].normalScale = 0.8f;  /* renderer multiplies nmap.xy; 0.7-1.0 recommended */
  /* 6 woodDark — inherits albedo + normal + rough ids from materials[5] */
  materials[6] = materials[5];
  materials[6].albedoTint = L(0.30f, 0.25f, 0.20f);
```

Notes: `renderer.cpp:256` samples roughness from `uRoughMap.g` and multiplies it by nothing
else when `uHasRough=1`, so the `.95f` constant on `materials[5]` becomes inactive;
`woodRough` mean `0.871` (range `0.80..0.95`) gives slightly more moonlight/fireside
response on hewn ridges. `woodNormal` uses the same world-planar UV as `tex.wood`
(`kStoneWoodTile = 1.8f`), so no UV change is needed on the snow-tree bark meshes.

### Addendum verification

- **Compile-check**: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -I. -c
  assets/procedural_textures.cpp -o /tmp/opencode/w15_assets_bark.o` → OK (only the 2
  pre-existing `core/image.hpp` `-Wmisleading-indentation` warnings).
- **Determinism (all 27 images, double-generate)**: `DETERMINISM_X2=IDENTICAL` on seeds
  `12345 / 777 / 99999` for both `-O2` and `-O1 -fsanitize=undefined -fno-sanitize-recover=all`
  (UBSan clean). `-O2` `ALL_HASH` = `67d5dc2491919c48` / `a8a2368a20dd4ffc` /
  `034d688a5e37d99d`.
- **No-GL harness**: `/tmp/opencode/w15_assets_harness.cpp` → `/tmp/opencode/w15_bark_harness`;
  stats `/tmp/opencode/w15_bark_new.txt`.
