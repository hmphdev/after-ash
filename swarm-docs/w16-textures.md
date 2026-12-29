# w16-textures — High-density 2048 PBR sets

## What changed

The six baked PBR sets in `assets/textures/<name>/` (`stone`, `ground`, `snow`,
`wood`, `banner`, `ice`) are now **2048x2048** instead of 512x512, keeping the
exact five map filenames (`albedo.png`, `normal.png`, `height.png`,
`roughness.png`, `ao.png`) so `world.cpp` bindings are untouched.

Bake pipeline (`.github/workflows/pbr-textures.yml`, artifact
`pbr-textures-2048`):

1. `hypbr synth ... --size 2048` at the pinned commit
   `83a0cb859ad03324185632019402ba01ba31f242` with the same seeds, materials,
   weather presets and wear/dirt/dust parameters as the 512 bake.
2. `hypbr verify` seam gate on all six base bakes (all pass).
3. Deterministic NumPy/PIL micro-detail layering (embedded in the workflow,
   seed per material), adding coherent **meso (5–30 cm)** and **micro (mm)**
   detail across all five maps:
   - periodic Fourier multi-scale relief (exact wrap by construction),
   - angular branching cleavage fractures / flagstone fissures / ice Voronoi
     veins / wood splits / cloth fold creases via toroidal random walks,
   - wrapped chips, grit, pebbles, frost crystals and frozen bubbles,
   - coherent height -> tangent normal slope addition (renormalized),
   - crevice dirt darkening in albedo + AO and roughness increase in recesses,
   - albedo mean preservation so `world.cpp` linear tints keep their calibration.
4. Final numeric seam gate on the layered `albedo`/`normal`/`height` maps.

Material details:

| Material | Meso | Micro |
| --- | --- | --- |
| stone | ashlar blocks, angular cleavage cracks, chipped arrises | mineral pores, grit, spall chips, chisel hatching |
| ground | flagstone plates, fissures, ash in crevices | sand/pebble grit, fine fractures |
| snow | wind-scoured ripples, thin crust fissures | frost crystals, faceted powder |
| wood | plank striations, hewn grain ridges, horizontal splits | splinters, saw-tooth micro-grain |
| banner | drape folds, 8 px twill weave | yarn fuzz, weave valleys |
| ice | Voronoi fracture plates, branching veins | frozen bubbles, crystal facets |

Albedo mean / std before -> after (2048, 8-bit):

| Material | before mean/std | after mean/std |
| --- | --- | --- |
| stone | 80 / 12.6 | 79.9 / 16.4 |
| ground | 132 / 15.0 | 131.5 / 17.9 |
| snow | 228 / 13.4 | 226.6 / 14.7 |
| wood | 167 / 20.2 | 166.0 / 23.5 |
| banner | 154 / 22.3 | 153.3 / 23.7 |
| ice | 175 / 32.2 | 174.6 / 33.9 |

Means are preserved within ~1% so `world.cpp` linear tints stay calibrated;
contrast (std) rises on every material, with matching increases in height,
normal, roughness and AO contrast.

## Desktop / Android tiers

`native/src/assets/procedural_textures.cpp` loads the 2048 PNGs through the
existing `stb_image` + `AAssetManager` path and applies an Android-only
integer-factor box downsample on load. AO is premultiplied into albedo **at
full 2048 resolution before downsampling**, so micro crevice dirt survives.
Normal maps are re-normalized in tangent space after averaging.

- Desktop: full 2048 for all five maps (30 × 16 MiB RGBA8 ≈ 480 MiB CPU).
- Android (`__ANDROID__`): albedo 1024, normal 512, height / roughness / AO 256.

Android VRAM budget (`uploadTexture` uses RGBA8 + mipmaps ≈ 4/3×):

| Set | albedo | normal | rough | height | AO | GPU MiB |
| --- | --- | --- | --- | --- | --- | --- |
| ground | 1024 | 512 | 256 | 256 | (256, not uploaded) | 7.33 |
| stone | 1024 | 512 | 256 | 256 | (256, not uploaded) | 7.33 |
| snow | 1024 | 512 | 256 | — | (256, not uploaded) | 7.00 |
| wood | 1024 | 512 | 256 | 256 (unused upload) | (256, not uploaded) | 7.33 |
| banner | 256×384 | 256×384 | 256×384 | — | (256, not uploaded) | ~1.7 |
| ice | 1024 | 512 | 256 | — | (256, not uploaded) | 7.00 |

**Total ≈ 37.7 MiB GPU** for the six sets (≤ 45 MiB target), plus ~5.75 MiB
per set of CPU `Image` storage and ~36 MiB transient peak during a single
2048 PNG decode pair.

`android/app/build.gradle.kts` already maps repo-root `assets/textures/**`
into APK `assets/textures/**` via `assets.srcDir("../../assets")`; no Android
packaging change was needed.

## Before / after

- Before: 6 × 5 = 30 PNGs @ 512×512, 5.7 MB on disk; flat low-frequency
  relief, no visible cracks or grit after mipmapping.
- After: 30 PNGs @ 2048×2048, ~102 MB on disk (APK asset — note APK size grows
  by ~96 MB; PNGs are already compressed so aapt cannot shrink them much);
  strong meso + micro relief that survives downscaling to 400×225, same
  calibrated albedo means and same material tone.

Verification results:

- `hypbr verify` on all 6 base 2048 bakes: **6/6 passed** (seam ratios
  0.44–1.51, all below outlier gate).
- Final seam check (border jump / 99th-percentile interior jump, both axes,
  all 30 maps): max outlier 1.10 on `ice/height`, 1.39 on `ice/ao` (AO is
  premultiplied into albedo and never uploaded directly); all albedo, normal
  and roughness maps <= 1.01. The CI final seam gate (albedo/normal/height)
  passes on all 6 sets.
- Desktop `make -j4`: clean.
- Android syntax check `g++ -std=c++20 -fsyntax-only -DNDEBUG -D__ANDROID__
  -I/tmp/opencode/android_stubs -Isrc src/assets/procedural_textures.cpp`: clean.
- Shots (`/tmp/opencode/tex_court.png`, `/tmp/opencode/tex_ridge.png` at
  768×432): surfaces visibly denser, no blow-out or tint shift.

Previews in `/tmp/opencode/tex_previews/`: `contact_sheet.jpg`,
`micro_zoom_stone_ground.jpg`, `micro_zoom_normals.jpg`, plus 12 full-res
`<material>_{albedo,normal}.png` files.
