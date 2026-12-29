# w16-mobile-pack — pre-baked Android PBR tier + startup fix

Worktree `/tmp/opencode/wt/w16-mobile-pack`, branch `w16-mobile-pack`, base `9a3abc6`.
Target device: Redmi Note 8 / Adreno 610, 400×225 landscape.

Problem: after the 2048² PBR bake landed (w16), Android showed a white screen
for ~8–10 s at launch while `procedural_textures.cpp` decoded 30 × 2048 PNGs
and downscaled them on the CPU, and frame time rose to 17.2–19.5 ms (~51–58 fps)
from 16.6–17.2 ms (~58–60 fps).

## 1. Pre-baked mobile PBR set (`assets/textures_mobile/`)

Six materials (`stone`, `ground`, `snow`, `wood`, `banner`, `ice`) × five maps
(`albedo`, `normal`, `height`, `roughness`, `ao`), generated deterministically
from the **exact committed 2048 desktop maps** in `assets/textures/**`:

| Map | Mobile size | Downscale |
| --- | --- | --- |
| `albedo.png` (RGB) | 1024×1024 | ÷2 box, **AO premultiplied at full 2048 first** |
| `normal.png` (RGB) | 512×512 | ÷4 box, tangent vector averaged then re-normalized |
| `height.png`, `roughness.png`, `ao.png` (L) | 256×256 | ÷8 box |

The bake mirrors the removed `downscaleBaked()` / AO premultiplication math from
`procedural_textures.cpp` bit-for-bit (float32 power-of-two box sums, `u8c`
round-half-up, `nz = max(0.12, ...)`, tangent re-normalization, grayscale
R=G=B, alpha forced 255). It is embedded in
`.github/workflows/pbr-textures.yml` as a new step after the 2048 bake, with a
numeric **mobile seam verification gate** (same border/99th-percentile interior
jump criterion as `hypbr verify`) and a `pbr-textures-mobile` artifact.
Desktop `assets/textures/**` is untouched.

### Exact sizes

| Map | bytes across 6 sets | MiB |
| --- | ---: | ---: |
| `albedo.png` (6 × 1024²) | 9,159,727 | 8.74 |
| `normal.png` (6 × 512²) | 2,700,384 | 2.58 |
| `height.png` (6 × 256²) | 267,661 | 0.26 |
| `roughness.png` (6 × 256²) | 250,975 | 0.24 |
| `ao.png` (6 × 256²) | 226,203 | 0.22 |
| **Total (30 PNGs)** | **12,604,950** | **12.02 MiB (12.60 MB)** |

vs desktop `assets/textures/`: 109,325,566 bytes (104.26 MiB / 109.33 MB) —
**8.67× smaller**. Per-file sizes (bytes):

| Material | albedo | normal | height | roughness | ao |
| --- | ---: | ---: | ---: | ---: | ---: |
| stone | 1,485,332 | 564,560 | 45,327 | 45,521 | 46,066 |
| ground | 1,503,505 | 480,902 | 47,805 | 45,294 | 43,546 |
| snow | 1,328,184 | 374,134 | 40,716 | 34,340 | 33,277 |
| wood | 1,430,964 | 391,264 | 38,312 | 38,641 | 29,851 |
| banner | 1,693,123 | 451,454 | 50,676 | 39,206 | 37,503 |
| ice | 1,718,619 | 438,070 | 44,825 | 47,973 | 35,960 |

## 2. Android direct load (`native/src/assets/procedural_textures.cpp`)

- `#if defined(__ANDROID__)` selects `kBakedAssetDir = "assets/textures_mobile/"`;
  desktop (`!__ANDROID__`) keeps `"assets/textures/"` and full 2048 maps.
- `readBakedBytes()` strips the `assets/` prefix for `AAssetManager` as before,
  so mobile files resolve to APK `assets/textures_mobile/...` (packaged by
  `android/app/build.gradle.kts` via `assets.srcDir("../../assets")`; no build
  file change needed). Filesystem fallback works for host-side `-D__ANDROID__`
  checks.
- Removed `downscaleBaked()` and `bakedDownscaleDiv()` entirely: **zero runtime
  downscale work at startup**. AO premultiplication into albedo is desktop-only
  now (already baked into the mobile albedo PNG). `stb_image` + `AAssetManager`
  and the `ProceduralTextures` public interface are unchanged; all seeded 512
  procedural fallbacks and `applyBakedTextures()` remain intact.
- `native/src/assets/procedural_textures.hpp` doc comment updated.

### Load-time estimate

Host measurement of `generateProceduralTextures(12345)` compiled with
`-D__ANDROID__` (same code path, x86-64 host CPU):

| Path | Total | 3× stone albedo+normal decode |
| --- | ---: | ---: |
| Old (30 × 2048 decode + runtime downscale) | 10,067 ms | 2,745 ms |
| New (30 pre-baked mobile PNG decode) | 1,231 ms | 314 ms |

**~8.2× less startup work** (≈8.8 s removed on this host), matching the measured
~8–10 s Android white screen. On the Redmi Note 8 the remaining ~1–2 s is
seeded procedural generation + small PNG decode + GL upload; no 2048 PNG is
decoded on Android at launch. GPU texture footprint is unchanged (~37.7 MiB).
Note: the APK still contains `assets/textures/**` alongside the mobile set
(build.gradle packaging was outside this task's allowed files), so APK size is
~+12 MB but launch no longer reads the desktop maps.

## 3. Conservative Android-only frame trims (`native/src/game/world.cpp`)

Only inside existing `#ifdef __ANDROID__` blocks; desktop path byte-unchanged:

- `AndroidShadowGate::due()` safety refresh cadence **every 4th → every 6th
  frame** (~17% fewer moon depth passes while stationary; the >0.15 m hero
  movement trigger is unchanged, so moving scenes refresh as before).
- `visibleParticle` range cull **26 m → 22 m** (sub-pixel and fog-faded flakes
  at the 768×432 Android FBO; saves ~7% of the cull volume / a few sprite
  submits).

No draw-cap, sprite-count, lighting, or shader changes. Expected ~0.5–1.5 ms
recovery with no noticeable visual change.

## Verification

- `cd native && make -j4`: clean; desktop shots
  `./afterash shot /tmp/opencode/mpack_court.png 6 768 432` and
  `AA_SCENE=ridge ./afterash shot /tmp/opencode/mpack_ridge.png 2 768 432`.
  Mean absolute luma diff vs base `9a3abc6` shots: **court 0.0228**,
  **ridge 0.0088** (both < 0.05; within same-binary llvmpipe run-to-run noise
  of 0.011–0.023). All 30 desktop baked `Image`s verified **byte-identical** to
  `9a3abc6`.
- Pixel-exact downscale proof: C++ harness compiling the base (w16)
  `procedural_textures.cpp` with `-D__ANDROID__` (old runtime downscale path)
  vs the new `-D__ANDROID__` loader reading `assets/textures_mobile/` and vs
  decoded mobile PNGs: **24/30 maps byte-identical**; the 6 normal maps differ
  only by **max 1 LSB on 2–9 of 1,048,576 bytes** (mean abs diff ≤ 0.000009)
  from float32 sqrt rounding. All albedo / height / roughness / AO maps are
  exact.
- Mobile seam check: **6/6 materials pass** (albedo, normal, height; both axes).
- Workflow step Python verified to regenerate all 30 committed mobile PNGs
  **SHA-256 byte-identical**.
- Android syntax checks clean:
  `g++ -std=c++20 -fsyntax-only -DNDEBUG -D__ANDROID__ -I/tmp/opencode/android_stubs -Isrc src/assets/procedural_textures.cpp`
  and `... src/game/world.cpp`.
