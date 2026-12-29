# w14-pbr — Baked PBR depth on desktop + Android

## Reused assets & attribution (no hand-authored procedural art)

All six 512² PBR sets are synthesized headlessly by
[wrong-nebula/hypbr](https://github.com/wrong-nebula/hypbr) (MIT, pinned commit
`83a0cb859ad03324185632019402ba01ba31f242`) via `.github/workflows/pbr-textures.yml`,
which also runs `hypbr verify <dir> --json` on every set (all six `passed: true`,
zero seam errors/warnings) and uploads the packed PNGs as an artifact.
`assets/textures/<name>/` holds five maps per material: `albedo.png` (RGB8),
`normal.png` (RGB8, OpenGL +Y), `height.png`, `roughness.png`, `ao.png` (L8);
30 PNGs, **5.6 MB** total.

| Material | hypbr preset | seed | weathering |
|---|---|---:|---|
| `stone` | `basalt_ashlar_block` | 1337 | `--weather-preset aged --wear 0.45 --dust 0.15` |
| `ground` | `bluestone_flagstone` | 2049 | `--weather-preset dusty --wear 0.55 --dirt 0.35` |
| `snow` | `fresh_snow_ground` | 3109 | `--wear 0.00` |
| `wood` | `weathered_driftwood` | 4111 | `--weather-preset aged --wear 0.50 --dust 0.20` |
| `banner` | `khaki_chino_twill` | 5171 | `--weather-preset dusty --wear 0.65 --dirt 0.55` |
| `ice` | `glacier_blue_ice` | 6197 | `--wear 0.30` |

Loader: [stb_image v2.34](https://github.com/nothings/stb) (public domain / MIT)
vendored at `native/src/assets/stb_image.h`, fed through `stbi_load_from_memory`
from `std::ifstream` on desktop or `AAssetManager` on Android. Missing assets
fall back to the existing seeded generators. Baked AO is premultiplied into
albedo on load (`0.72 + 0.28*ao`) for zero-tap contact shading. Wood maps are
rotated 90° CW (with the tangent normal `(nx,ny) -> (ny,-nx)`) so grain follows
vertical palisade UVs; banner keeps its seeded tattered alpha fold silhouette at
256×384 with the baked twill albedo/normal/roughness.

Android APK bundling: `android/app/build.gradle.kts` adds `../../assets` to
`sourceSets.main.assets`; `android_entry.cpp` resolves `AAssetManager` from the
current Application context in `nativeInit` (Kotlin JNI signature unchanged) and
calls `aa::setTextureAssetManager`.

## Reused shader math (`kSolidFSMobile`)

- Derivative cotangent frame lifted from the author's prior
  `/root/ashfall-native/app/src/main/cpp/engine/shaders.h:497-509` `perturb()`
  (same math as three.js r180 MIT
  `normalmap_pars_fragment.glsl.js` `getTangentFrame`), behind `uHasNormal > 0.5`.
- 1-step near-field parallax + `creviceAO = mix(0.55, 1.0, smoothstep(0.15, 0.55, h0))`
  lifted from the in-repo desktop `kSolidFS` (`renderer.cpp:455-462`), gated to
  `uHasHeight > 0.5 && uParallaxScale > 0.0 && camDist < 8.0`.
- Per-draw gates `uHasNormal`/`uHasRough`/`uHasHeight`; at most 1 normal, 1
  roughness and 1 height tap. Roughness modulates the ^8 Blinn-Phong term via
  `(1-rough)^2 * 1.6`, keeping stone/wood/cloth matte and ice/eye glossy.
- 7-unit sampler layout (0 `uMap`, 1 `uSnowMask`, 2 `uShadowMap`,
  3 `uFireShadowMap`, 4 `uNormalMap`, 5 `uRoughMap`, 6 `uHeightMap`);
  `GL_EXT_texture_filter_anisotropic` enabled in `uploadTexture` (4× Android,
  16× desktop when supported). w13 economies kept: `mediump`, Narkowicz ACES +
  `sqrt()` sRGB, 1 fire + 1 spot, no snowFBM/sparkHash/fire-haze/rim stacks.

## Verification

- `cd native && make -j4`: clean (only 3 pre-existing `-Wmisleading-indentation`
  warnings in `core/image.hpp` + 1 unused helper in `main.cpp`).
- `./afterash shot /tmp/opencode/w14_pbr_court.png 6 768 432` and
  `AA_SCENE=ridge ./afterash shot /tmp/opencode/w14_pbr_ridge.png 2 768 432`
  both succeeded; `generateProceduralTextures` ~0.25 s (1.0 s incl. PNG dumps).
- Android `-D__ANDROID__ -I/tmp/opencode/android_stubs` syntax checks passed for
  `renderer.cpp`, `world.cpp`, `procedural_textures.cpp`, `android_entry.cpp`;
  desktop syntax checks passed too.
- Desktop court shot stats (`v25_score.py`, 768×432): L **60.4**, B/R **1.02**,
  cold **52.66%**, archFog L **61.0** / B/R **1.11**, stone L **36.5**,
  royal-blue **0 px** (v25: L 54.3, B/R 1.12, archFog 61.5 / 1.22, stone 38.5,
  royal-blue 0). Warm pool centroid improved y **0.885 → 0.754** (p2 0.751,
  ref1 0.757); banner cloth L **134.4** / R/B **1.97** (v25 141.1 / 1.79,
  p2 124.0 / 1.73).
- Visual: ashlar now shows chipped bevels and deep mortar instead of uniform
  navy blocks; flagstone joints and relief read on the right courtyard and ridge
  snow/ice shows fractured facets. Remaining flatness: the fire-washed center
  ground still blows out flagstone seams under the brazier, and palisade stakes
  retain faint cross-grain banding.
