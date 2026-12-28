# w12-assets — gritty painterly PBR + frozen ice set

Worktree `/tmp/opencode/wt/w12-assets` (branch `w12-assets`). Owned files ONLY:
`native/src/assets/procedural_textures.hpp`, `native/src/assets/procedural_textures.cpp`.
Seed used for all stats/hashes: `12345` (native default).

## Files changed + exact line ranges

- `native/src/assets/procedural_textures.hpp`
  - L29–31: added 3 fields to `ProceduralTextures` (`iceAlbedo`, `iceNormal`, `iceRough`).
  - All existing field names/types/order and the `generateProceduralTextures(uint64_t)` / `heightToNormal(...)` signatures are unchanged; `streak` remains 128×32 analytic.
- `native/src/assets/procedural_textures.cpp`
  - L245: `Rng chipRng` (dedicated sub-stream).
  - L251–323: stone palette desaturation, mortar/chip/soot contrast, bottom-edge grime streaks, normal strength 2.6→3.65, roughness var.
  - L351, L357–366, L450, L496, L503–533: ground albedo palette desaturation + crystalline grain / wind-ripple streaks in albedo and height→normal/roughness.
  - L647–725: snow palette desaturation + crust/sparkle micro-variation in height→normal and roughness.
  - L878–885: flame hotter yellow-white base-centre core (RGB only; alpha silhouette byte-identical).
  - L955–1043: NEW procedural 256×256 ice PBR set (`iceAlbedo` / `iceNormal` / `iceRough`).

## Contract change for world agent (materials[23] ice)

`aa::ProceduralTextures` now exposes three additional `Image` fields:

```cpp
Image iceAlbedo; /* 256x256, deep teal fractured cyan ice */
Image iceNormal; /* 256x256, tangent-space normal (heightToNormal strength 3.2) */
Image iceRough;  /* 256x256, grayscale roughness .12-.38 (base .22) */
```

World agent: upload `tex.iceAlbedo` (sRGB), `tex.iceNormal` and `tex.iceRough` (linear) and bind to material 23. No existing field/function/signature changed; no main RNG stream shifts (all new randomness uses dedicated `seed ^ const` sub-RNGs), so all frozen downstream sets are byte-identical.

## Constants / values old → new

**Stone** (L251–323):
- brick `(98,107,119)*jit` → `(101,105,111)*jit`; mortar `(60,61,66)` → `(52,54,58)`; noise `±6` → `±8`; faceH `0.72..0.88` → `0.76..0.92`; mortar h `0.22±0.05` → `0.15±0.06`; bevel lerp `0.55` → `0.65`; underside shade `0.70` → `0.63`, right arris `0.84` → `0.80`.
- crack dip `0.32` → `0.44`, crack colour `(30,32,38)` → `(24,26,31)`, alpha `0.75` → `0.85`; chips `520` (same main-stream count) + `160` sub-rng chips, `dh ±0.13` → `±0.19`, light `(155,163,176)` → `(146,152,162)`, dark `(50,54,62)` → `(34,38,44)`, alpha `.18-.45` → `.22-.56`.
- bottom-edge grime: `ly >= bh-9`, `g = (0.30+0.70*streak)*gy^2*0.36` darkens RGB and dips height by `0.04*g`; wavy `lx`-local mask derived from existing `jit/warm` (no RNG draws, no wrap discontinuity).
- normal strength `2.6` → `3.65` (1.40×); roughness `(0.92, 0.16)` → `(0.93, 0.22)`.

**Ground** (L351–533):
- base `(88,100,118)` → `(98,102,108)`; light patch `(122,134,152)` → `(118,123,131)`, dark `(88,96,110)` → `(83,87,93)`; speckle `(160,172,190)`/`(78,86,100)` → `(150,156,164)`/`(78,82,88)`; dust composite `(122,136,156)` → `(118,123,131)`; fine dots `(132,144,164)` → `(126,132,140)`; sparkles `(208,224,242)`/`(240,248,255)` → `(206,214,224)`/`(236,240,246)`.
- new sub-RNG `seed ^ 0xC4A5711E5EED1234ull`: 24-cycle + 48-cycle periodic wind ripples + per-pixel crystalline grain added to height (`0.016/0.008/0.022`) and albedo (`1.75/0.85/3.0` luminance).
- normal strength `0.9` → `1.25`; roughness `(0.9, 0.22)` → `(0.9, 0.24)`.

**Snow (mat4)** (L647–725):
- base `(222,231,243)` → `(224,229,236)`; shadow `(168,184,205)` → `(176,184,195)`; crest `(238,245,253)` → `(238,242,248)`; grain `(238,244,252)`/`(196,208,224)` → `(238,241,247)`/`(198,205,214)`; grit `(120,135,155)` → `(128,138,150)`; sparkle seeds `(255,255,255)` → `(251,253,255)`.
- new sub-RNG `seed ^ 0x5E0A7C9E12345678ull`: crust micro-height (±0.018 per-pixel + 14-cycle cells) + 950 smooth glint facets into height and a `crust[]` roughness offset (±0.045 / ±0.025 / −0.08..−0.20 at facets).
- normal strength `0.65` → `1.05`; roughness remains `(0.80, 0.22)` plus `crust[]`.

**Flame** (L878–885):
- additive hot core `kc = 0.55*exp(-((tv-0.06)/0.16)^2)*exp(-(hn/0.38)^2)` lerping RGB toward `(255,238,185)`. Alpha formula and all gradient stops unchanged; tips `tv>0.6` unaffected.

**Ice (new)** (L955–1043):
- dedicated `Rng ir(seed ^ 0x1CE5A17E5EED4321ull)`, `ic(seed ^ 0x1CE5B0A7C0FFEE11ull)`.
- 3 diagonal periodic fracture families (`3u+2v`, `2u-3v`, `5u+v` with wrapped sine phase warp), 2 angular strata families (`2u-5v`, `4u+3v`, power 14/18), 10 wrap-aware random-walk branches, fine grain; deep teal base `(52,92,116)` graded `×(.79,.85,.80)` (micro-fix from `×(.84,.81,.85)` to hit strict cyan G/B≈0.88) → cyan veins `(136,188,202)`, fracture cores `(16,44,60)`.
- `iceNormal = heightToNormal(heightImage(hh,256,256), 3.2f)`; `iceRough` clamped `[0.12,0.38]` from `0.22 + 0.13*crack - 0.07*strata - 0.03*rim + 0.025*grain`.

## Old → new stats (seed 12345)

Luminance `L = .2126R + .7152G + .0722B`, RGB are channel means, `sdL` is luminance stddev, seamLR/seamTB are mean |wrapped edge difference| across RGB, `adj` is mean interior adjacent-pixel difference.

| Image | meanL old→new | sdL old→new | RGB old→new | B/R old→new |
|---|---|---|---|---|
| stone.albedo | 101.871 → **97.425** (−4.4%) | 20.393 → **23.391** | (95.15,102.70,113.41) → (94.59,97.72,102.85) | 1.192 → **1.087** |
| stone.normal | 134.760 → 133.408 | 30.691 → **36.377** | (128.13,125.83,242.77) → (128.57,124.52,235.73) | — |
| stone.roughness | 205.674 → 196.331 | 8.011 → **13.321** | 205.67 → 196.33 | — |
| ground.albedo | 100.468 → **102.107** (+1.6%) | 3.451 → **3.683** | (90.04,101.63,119.67) → (98.46,102.53,108.66) | 1.329 → **1.104** |
| ground.normal | 136.754 → 136.712 | 1.166 → **2.305** | (127.55,127.55,255.00) → (127.51,127.51,254.99) | — |
| ground.roughness | 200.642 → 198.023 | 10.305 → 11.293 | 200.64 → 198.02 | — |
| rock.albedo | 74.563 → 74.563 (frozen) | 6.512 → 6.512 | (65.97,75.55,90.08) | 1.365 |
| snow.albedo | 219.049 → **217.924** | 4.625 → **4.435** | (210.09,220.24,233.66) → (213.05,218.54,226.20) | 1.112 → **1.062** |
| snow.normal | 136.719 → 136.711 | 1.509 → **2.608** | (127.55,127.50,255.00) → (127.51,127.51,255.00) | — |
| snow.roughness | 163.930 → 163.366 | 2.974 → **7.962** | 163.93 → 163.37 | — |
| flame | 125.427 → 126.312 | 39.923 → 41.395 | (232.08,102.62,37.24) → (232.08,103.69,38.95) | 0.160 → 0.168 |
| **iceAlbedo (new, micro-fixed)** | — → **83.097** (was 81.202) | — → **16.988** (was 16.648) | (54.61,86.29,109.11) → **(51.36,90.55,102.69)** | **1.999** (was 1.998), G/B=**0.882** (was 0.791) |
| **iceNormal (new)** | — → **136.250** | — → **17.404** | (127.54,127.46,249.00) | — |
| **iceRough (new)** | — → **52.257/255 = 0.205** | — → 9.254/255 = 0.036 | 31..95 / 255 = **0.122..0.373** | — |

Frozen (byte-identical): `rock.*`, `wood`, `banner`, `glow`, `streak`, `clothNormal` — unchanged FNV-1a 64 hashes below.

## FNV-1a 64 hashes (over full RGBA bytes, old → new)

| Image | old | new | status |
|---|---|---|---|
| stone.albedo | `4b09c796c8ac4526` | `d6d173af1db3f874` | intentional |
| stone.normal | `a0286b282e08bd42` | `9b2bf1ccf2d8d415` | intentional |
| stone.roughness | `c072df8ff5576837` | `c5e779696c4cf967` | intentional |
| ground.albedo | `50c242ea62e79739` | `15be5b8e628bdef9` | intentional |
| ground.normal | `b62e43c15a5c4ee4` | `b3ddcb720f57a0bf` | intentional |
| ground.roughness | `19dac2a66299494c` | `3194a7969e436e65` | intentional |
| rock.albedo | `7673f39095b4dbe4` | `7673f39095b4dbe4` | frozen |
| rock.normal | `a804bddcff68fb1a` | `a804bddcff68fb1a` | frozen |
| rock.roughness | `87c766258e32bcc3` | `87c766258e32bcc3` | frozen |
| snow.albedo | `b47bd0c0dee188ba` | `b4c0a9a1fe90d9ee` | intentional |
| snow.normal | `2b86528982136dfc` | `19a7bbc696a71c5b` | intentional |
| snow.roughness | `38fa2efc319fe840` | `5a38fc1c75b175ee` | intentional |
| wood | `a8e1fcc9b1ab1f47` | `a8e1fcc9b1ab1f47` | frozen |
| banner | `8a8a8eebe4e773eb` | `8a8a8eebe4e773eb` | frozen |
| flame | `31d62e01d152425b` | `c4b96aff14e600c9` | intentional (RGB core only) |
| flame alpha channel | `9b1ec539ec68932e` | `9b1ec539ec68932e` | **identical v11 silhouette** |
| glow | `1919e4863cf32f78` | `1919e4863cf32f78` | frozen |
| streak | `8701f6dec9e1e815` | `8701f6dec9e1e815` | frozen |
| clothNormal | `a3ad8ccebde0d21b` | `a3ad8ccebde0d21b` | frozen |
| iceAlbedo | — | `b8da0e4eb0ebb64a` (was `e78d22ce96b7269a`) | new, cyan micro-fix |
| iceNormal | — | `b42b90b427dee142` | new |
| iceRough | — | `bae7f4c3ad2bf20b` | new |

## Flame samples (x=64 centre, x=48 near edge, x=36 far edge)

| t (0 base → 1 tip) | old centre → new centre RGB | new near-edge (x=48) | new far-edge (x=36) | alpha (identical) |
|---|---|---|---|---|
| 0.05 | (255,188,98) → **(255,215,145)** | (255,180,94) | (255,164,74) | 253 / 217 / 94 |
| 0.25 | (255,178,88) → **(255,186,102)** | (255,159,72) | (255,138,51) | 233 / 209 / 139 |
| 0.50 | (251,152,70) → (251,152,70) | (247,121,46) | (244,96,27) | 192 / 169 / 107 |
| 0.80 | (224,109,49) → (224,109,49) | (208,68,23) | (200,47,10) | 127 / 95 / 0 |

Hotter yellow-white core is confined to `t<0.35`; tips stay deep orange, alpha byte-identical.

## Seam / bright-patch / determinism checks

- **Ground albedo seams**: seamLR `2.527 → 3.112`, seamTB `2.630 → 3.220` vs interior adjacent `0.886 → 1.093` (ratio ~2.85/2.95, essentially unchanged — periodic ripples + wrap-aware noise). Largest 16×16 block mean = `107.62` (mean + 5.51); **0.000%** of blocks > mean+6, > mean+10, > mean+15 — no bright patches >0.5%, max pixel 133.7, `>230 = 0.000%`.
- **Snow albedo**: seamLR `0.738 → 0.771`, seamTB `0.987 → 1.001` vs adj `0.293 → 0.295`; `>230 = 0.255%`, `>245 = 0.137%` (90 single-px sparkle seeds), 0.000% of 16×16 blocks > mean+10.
- **Snow roughness**: seamLR 7.551 / seamTB 6.910 vs adj 2.483 (per-pixel crust white noise, same ~3× ratio as baseline's 0.727/0.150).
- **Stone normal**: seamTB 51.232 vs adj 4.127 (brick course `bh=26` splits across the 256 wrap by design; baseline ratio 33.081/2.952 ≈ 11.2 vs new 12.4 — no new discontinuity). seamLR 6.581 vs adj 4.127.
- **Ice seams**: iceAlbedo seamLR 5.379 / seamTB 5.116 vs adj 2.119 (2.5× from wrap-aware random-walk branches; periodic families wrap exactly). iceNormal 6.690/6.548 vs adj 3.128; iceRough 5.328/5.051 vs adj 1.889.
- **Determinism**: `DETERMINISM_X2=IDENTICAL` across all 21 images for seeds `12345`, `777`, `99999`; UBSan (`-fsanitize=undefined -fno-sanitize-recover=all`) clean for all 3 seeds; no NaN (all values finite uint8, `pow` bases clamped non-negative).
- **Compile**: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -c src/assets/procedural_textures.cpp -o /tmp/opencode/w12_assets_cyan.o` → OK (only 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`, untouched). No `make`, no game run.
- **Final cyan micro-fix**: only `cg * 0.81f → cg * 0.85f`, `cr * 0.84f → cr * 0.79f`, `cb * 0.85f → cb * 0.80f` in the iceAlbedo grade; `iceAlbedo` G/B 0.791→**0.882**, B/R 1.998→**1.999**, RGB (54.61,86.29,109.11)→**(51.36,90.55,102.69)**, FNV `e78d22ce96b7269a`→`b8da0e4eb0ebb64a`. `iceNormal`, `iceRough`, and every other set are byte-identical to the pre-fix build; `DETERMINISM_X2=IDENTICAL`.

## Contract changes / risks / deferred

- **Contract**: new `iceAlbedo`, `iceNormal`, `iceRough` on `ProceduralTextures` (world agent wires to `materials[23]`); `streak` and all other field names/signatures unchanged.
- **Risk**: mean blue bias reduced by desaturating albedos; whole-scene blue cast also depends on lighting/fog/tint multipliers owned by other agents (`world`/`env`/`render`), so combined B/R should be re-measured on rendered frames.
- **Risk**: stone normal relief 1.4× and deeper mortar may read slightly harsher under the moon light; shadowed arch mass should now be darker (meanL 97.4 vs 101.9, B/R 1.087 vs 1.192).
- **Minor note**: on aarch64 with FMA contraction (`-O2` default), a handful of float-to-byte rounding LSBs can differ between `-O1` and `-O2`; the Makefile `-O2` build is bit-stable across repeated generation (determinism x2 identical). No `#pragma` added, to keep frozen sets byte-identical to baseline.
