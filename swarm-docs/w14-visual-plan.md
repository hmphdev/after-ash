# Visual quality plan — closing the gap to `ref1–3` / `p1–p11`

> **Author direction (Dec 29):** make our own PBR textures procedurally (uniqueness),
> **reuse optimized open-source shader/engine CODE** from GitHub rather than writing every
> effect from scratch, and do **not** depend on external 3D/texture asset packs.

Reviewed refs: `ref1.jpg` (courtyard hero+fire), `ref2/ref3.jpg` (ridge blizzard lamp),
`p1_arch_depth`, `p2_fire_banners`, `p3_heroine`, `p4_ground`, `p5_precipice`,
`p6_lamp_burst`, `p7_ice_cliff`, `p8_road`, `p9_quiet_camp`, `p10_overlook`,
`p11_swatches`. Current lookdev: `v25_court.jpg`, `v25_ridge_t2.jpg`.

## Diagnosis of "it looks bad"

| Area | v25 current | Ref target |
|---|---|---|
| Stone arches | flat saturated navy-blue, chunky uniform blocks, no edge wear | desaturated charcoal-grey chipped ashlar, 3–4cm mortar, beveled arrises, soot/streaks, snow caps, column plinths/capitals (`p1`, `p11` TL) |
| Ground | smooth brown-grey plane, sparse rocks | cracked flagstone paving with snow/ash in joints, gravel, pebbles, dry grass tufts, warm radial fire pool (`p4`, `p2`, `p11` TR) |
| Banners | wide flat cream sheets, straight-ish bottom | narrow weathered cloth with vertical folds, frayed/torn alpha-masked edges, grime stains, tattered hem (`p2`, `p9`) |
| Trees | stacked white snow cones on dark stick | fractal branching conifers with needle/leaf alpha cards, irregular snow load (`p8`, `p10`) |
| Ridge ice/snow | faceted cyan slabs with black gaps; angular sawtooth drift | layered translucent ice cliffs with soft internal facet variation, wind-smoothed snow drifts, icicles (`p5`, `p7`, `p11` BL/BR) |
| Lighting | hard binary shadows, no crevice occlusion, uniform blue ambient | soft penumbra radial palisade shadows, AO in mortar/joints and between rocks, warm fire bounce + cool moon rim, layered aerial fog (`p2`, `p1`, `p6`) |
| Texture density | stone 256², ground 512², wood 256², snow 256², cloth 128×192 | 512–1024² multi-scale procedural PBR (albedo + normal + roughness + height) with anisotropic filtering and tighter tiling |

## Requested features and how to get them at 60 fps on Adreno 610

Ashfall-native BALANCED on this same phone achieves its look by **baking detail into
textures and vertex-lighting cheap geometry**, not by brute-force per-pixel effects.
Apply the same principle here; desktop gets higher settings, Android gets efficient
variants with a shared material/lighting model:

1. **Procedural textures** (CPU, one-time generation — zero per-frame GPU cost):
   - Stone ashlar 512²/1024²: multi-scale FBM grain, chipped bevels, soot streaks,
     lichen, mortar depth; derive normal + roughness + height from the same buffer.
   - Ground flagstone 512²/1024²: irregular Voronoi/cracked slabs, snow in joints,
     grit/pebble scatter, tire/foot scuff variation; height map drives AO + parallax.
   - Wood 512²: split grain, knots, frost on upper edges.
   - Banner cloth 256×384: woven threads, dirt gradient, frayed hem alpha.
   - Snow 512²: wind ripple + powder grain micro-normals.
   - Anisotropic filtering (4x on Android if supported, 8–16x desktop).
2. **Displacement / parallax**:
   - Desktop: 4–8 step height parallax + crevice AO on stone/ground (`uHeightMap`).
   - Android: 2-step parallax or vertex displacement on subdivided ground/stone only,
     gated by distance; normal maps carry the rest.
3. **Alpha masking / cutouts**:
   - Dry grass tufts and weeds scattered around stones/walls (alpha-masked cards,
     `fwidth`-widened cutoff, opaque early-Z preserved, no sorting).
   - Torn banner hems and edges via alpha mask, so banners read as weathered cloth
     instead of solid rectangles.
   - Conifer needle cards for trees (replaces stacked snow cones).
4. **Fractal trees**:
   - Recursive L-system / fractal branching conifer mesh generator with snow-weighted
     branch tops and alpha needle cards; LOD by distance, ~1–3k tris/tree.
5. **Soft shadows / PCSS**:
   - Hardware 16-bit depth compare (`GL_COMPARE_REF_TO_TEXTURE`), 1 tap on mobile,
     PCF 3×3/5×5 desktop; soft penumbra via cheap blocker-search PCSS on desktop and
     a distance-scaled 1–2 tap softness approximation on Android.
   - Contact-hardening near casters (radial palisade fan stays crisp), softer far.
6. **AO / GTAO**:
   - Desktop: half-res GTAO (8–12 hemisphere samples + bilateral blur).
   - Android: cheap half-res SSAO (4–6 taps, depth-only, no blur or 3×3 cross-bilateral)
     + baked crevice AO from height maps, target <=2 ms at 576×324.
7. **GPU-instanced foliage**:
   - Single `glDrawElementsInstanced` draw per foliage kind (dry grass tufts, weeds,
     conifer needle cards) with per-instance transform/scale/tint/cull attributes in a
     static `GL_ARRAY_BUFFER`, wind sway computed in the **vertex shader** (GPU),
     alpha-masked cutoff (`fwidth`), no per-instance CPU draw calls or sorting.
   - Instance placement generated deterministically from terrain height/slope around
     stones, walls and road edges; frustum/distance cull via instance buffer compaction
     or per-instance clip-space cull in VS.
8. **IBL + tone mapping**:
   - Procedural night-sky irradiance + prefiltered specular environment (small cubemap
     or octahedral atlas with roughness mip chain, generated once at init), sampled in
     `progSolid` for diffuse hemisphere + GGX specular reflection (moon/sky/ground
     tint), replacing the flat `hemi` constant.
   - Keep ACES filmic tone mapping (`kTonemapChunk` already present); add exposure
     calibration + highlight shoulder / toe refinement for HDR emissive + bloom.
9. **Emissive + bloom**:
   - Add material emissive channel (`uEmissive` / emissive map) for brazier coals,
     fire core, lamp lens, sparks and ice glints, rendered in linear HDR before
     tone mapping.
   - Replace current display-referred 5-tap bloom with a proper bright-pass + separable
     downsampled blur (half/quarter-res mip chain) feeding additive HDR bloom;
     desktop full quality, Android 1–2 cheap downsampled passes.
10. **Texture splatting**:
    - Terrain/ground uses a splat weight map (or procedural height/slope/noise weights)
      blending 4 layers: cracked flagstone, packed dirt/gravel, snow patches, ash/soot
      near fire, with per-layer albedo/normal/roughness/height; gates each layer fetch
      on `w > 0.004` as in ashfall-native so unused layers cost nothing.
11. **Atmospheric scattering**:
    - Analytic night-sky Rayleigh/Mie-inspired gradient + horizon glow, height-based
      aerial perspective (exponential + height falloff) in linear HDR space, warm
      fire in-scatter and cool blue moon/sky haze; matches `p1`/`p8`/`p10` layered
      depth instead of a flat fog color.

## Budget on Adreno 610 (16.6 ms total)

| Stage | Budget |
|---|---:|
| Solid geometry (splat + IBL + parallax/displacement) | 5–6 ms |
| AO (half-res GTAO-lite, 4–6 taps) | 1.5–2 ms |
| Shadows (16-bit compare + PCF/PCSS-lite) | 2 ms |
| GPU-instanced foliage + alpha cutouts + batched sprites | 2–3 ms |
| Post (atmosphere + emissive bloom + god rays + ACES grade) | 2 ms |
| Blit / display hardware upscale | 0.5 ms |
| CPU sim + submit | 2 ms |

## Module map for visual swarm (disjoint ownership)

| Module | Files | Features |
|---|---|---|
| Procedural PBR + splat textures | `native/src/assets/procedural_textures.cpp/hpp` | 512–1024² stone/ground/wood/snow/cloth albedo+normal+rough+height, splat weights, grass/needle alpha masks |
| Scene geometry + instancing | `native/src/scene/environment.cpp/hpp`, `ridge.cpp/hpp`, `figure.cpp/hpp` | fractal trees, grass/weed instance placement buffers, terrain displacement, snow/ice detail |
| Solid/lighting shader | `native/src/render/renderer.cpp/hpp` | IBL, texture splatting, displacement/parallax, alpha masking, emissive, PCSS/soft shadows, GTAO/SSAO pass, instanced foliage draw, atmospheric scattering, HDR bloom chain |
| World orchestration | `native/src/game/world.cpp` | wire instanced foliage + AO/bloom passes, splat uniforms, emissive lights |

## Ashfall-native exact recipes to mirror (from `swarm-docs/android-perf-research.md` follow-up)

- **BALANCED look secret**: offline-baked 512² stylized PBR (ETC2 albedo+alpha rough,
  RG11 normal), painted per-layer with FFT periodic blur, `fbm`, soft `bands()`,
  `warp`, Voronoi coursed ashlar (`gap=4px`, `round=4px`), Sobel normals `strength 6.0`,
  `ao_strength=0.7` baked into albedo. `tools/assets/stylized_surfaces.py:56-128,433-476`.
- **Anti-tiling** (`shaders.h:622-643,713-758`): coarse tap `uv*0.034` warps UVs
  `smoothstep(16,80,dist)*0.9`, non-periodic vertex waves, fine `uv*9.0` grain ×0.30.
- **4-layer terrain splat** (`shaders.h:618-671`): weights in vertex attribs, each layer
  gated `if (w > 0.004)` so unused fetches cost zero.
- **Hardware soft shadows**: `GL_DEPTH_COMPONENT16` + `GL_COMPARE_REF_TO_TEXTURE` /
  `GL_LEQUAL` / `sampler2DShadow`, 1 tap BALANCED, 4-tap diagonal HIGH, `polygonOffset(2,4)`,
  texel-snapped ortho centre, shadow refresh only on movement > `reach*0.3`.
  `renderer.cpp:1190-1246`, `shaders.h:450-468`.
- **PCSS HIGH** (`shaders.h:417-449`, `renderer.cpp:1081-1109,1286-1325`): half-res
  `RG16F` moments `(d,d²)`, separable 5-tap Gaussian (0.227027 / 0.3162162 / 0.0702703),
  5×5 blocker search, `penumbra = (z - avgBlocker)/avgBlocker`,
  `radius = clamp(0.35*penumbra*24, 0.5, 12)`, 1 center + 4 cardinal taps.
- **GTAO HIGH** (`shaders.h:1159-1235`, `renderer.cpp:1111-1151,3074-3126`): single
  half-res `GL_R8` pass, 4 steps × 2 dirs = 8 taps, static per-pixel hash angle,
  `uParams=(0.85, 1.2, 0.6, 0)` (strength .85, radius 1.2m, falloff .6), normal from
  2 depth neighbours, scale **only hemisphere ambient**, distance fade 45→60m.
- **Cheap BALANCED AO**: vertex-colour wall gradient `lerp(0.62,1,smoothstep(0,1.1,y))`
  plus painted texture AO; zero runtime passes.
- **Displacement HIGH**: CPU heightfield relief baked from the same procedural field
  (`bakeAmp=0.10m`, ±5cm + 8m/4m grain ±11cm) so geometry, collision, scatter, and
  shadows share one surface; GPU parallax/vertex offset deliberately removed as dead code.
- **Fractal trees HIGH** (`fractal_tree.cpp:52-63,88-111,229-285`): pre-baked recursive
  L-system, golden angle `2.39996`, geotropism `+0.18Y`, `lenRatio .66-.74`,
  `radRatio .55-.60`, 3 tiers LOD, 2 crossed leaf cards or 4-tri drooping conifer boughs
  with cutout texture.
- **Alpha masking**: `if (alpha < max(0.5 - 0.5*fwidth(alpha), 0.25)) discard;` in
  colour/depth/shadow pass; coverage-preserving mips via binary search; colour dilation
  into transparent texels. FAST_CEL_CUTOUT moves all card lighting into VS (FS = texture +
  1 shadow tap + fog); skip depth prepass on Adreno 610.
- **Post BALANCED**: in-material Narkowicz ACES + `sqrt(c)` sRGB + dither; single
  fullscreen FXAA 3.11 + 6-tap god rays pass; fake bloom = additive halos and ground
  light pools (`a = max(1-r²,0); a=a*a*(0.35+0.65*a)`).
- **Measured Adreno 610 costs @720p**: FXAA+rays 3.67ms, foliage alpha cards 13.61ms,
  shadow lookup 1.50ms, terrain 2.15ms; 576×324 is ~4.5× fewer pixels than 1280×720.

All features must be behind quality knobs (`#ifdef __ANDROID__` + runtime props where
useful) so desktop can use full quality and Android can scale down gracefully while
keeping the same art direction. Desktop v25 shot MD5 must remain a documented
baseline when regressions are intentional (score numerically with `v25-score.md`
rather than demanding byte-identity for visual upgrades).
