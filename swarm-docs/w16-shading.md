# w16-shading — dense PBR shading / lighting response (branch `w16-shading`, base `4b4e916`)

Goal: make multi-scale material detail read on screen and survive 400×225 downscaling
on Adreno 610, without changing camera/aspect, uniform names/semantics, draw
interfaces, `pbr-textures` contracts, or the debug knobs.

## Exact shader edits

### `native/src/render/renderer.cpp` — desktop `kSolidFS`
- **Detail-normal / micro-relief**: gate `uHasRough > 0.5 && uHasNormal > 0.5`
  (textured PBR only; untextured figure cloth/skin/metal excluded). Base normal
  `nBase = texture(uNormalMap, uv)` plus a second `nDetail = texture(uNormalMap, uv * 6.0)`
  (6× UV tile, **+1 fetch on already-bound unit 1**) blended RNM/whiteout:
  `nmap.xy = nBase.xy*(uNormalScale*1.45) + nDetail.xy*(uNormalScale*1.05)`,
  `nmap.z = max(nBase.z*nDetail.z, 0.12)`, `nmap = normalize(nmap)`, then
  `perturbNormal(N0, nmap, T, B)`. `nDetail.z` yields zero-cost micro-grain
  albedo contrast `mix(0.78, 1.04, microGrain)`.
- **Height / crevice contrast**: parallax crevice `mix(0.36, 1.0, smoothstep(0.10, 0.62, h1))`,
  albedo `macroVar * mix(0.52, 1.0, creviceAO) * mix(0.78, 1.04, microGrain)`.
- **World-space macro breakup** (biome-neutral, `uHasRough > 0.5`): two octaves of
  `snowValueNoise` on `vWorldPos.xz*0.24 + vec2(vWorldPos.y*0.17, -vWorldPos.y*0.13)`
  and `*2.3 + (9.7,4.1)` → albedo `0.86 + 0.28*m`, roughness `+ (m-0.5)*0.16`.
  Static under camera motion, no snow-specific accumulation.
- **Cloth fold/roughness** (`uHasRough < 0.5 && uHasNormal > 0.5`, no extra fetch):
  `roughness = clamp(roughness + 0.08*length(nBase.xy) - 0.06*(1-N0·V), 0.25, 1.0)`.
- **Material response**: GGX specular cap `1.5 → 1.20`; snowScatter `0.25 → 0.28`;
  cool hemi fill `* vec3(0.96, 1.00, 1.10)`; soft point/spot range penumbra
  `window *= mix(1.0, 1.0 - smoothstep(0.78, 1.0, d/rng), 0.7)`; spot cone
  `cone = mix(cone, sqrt(cone), 0.45)`.
- **Ice depth gradient + rim translucency** (replaces flat teal additive):
  `fres = pow(1-N·V, 3)`, `depth = 0.5-0.5*N.y`, world-space `strata` sine,
  `body = mix(0.42, 1.0, 0.55*depth + 0.45*strata)*creviceAO`,
  `col += mix(vec3(0.010,0.046,0.058), vec3(0.032,0.135,0.145), fres)*(0.42+0.95*fres)*body`.

### `native/src/render/renderer.cpp` — mobile `kSolidFSMobile` (zero extra fetches)
- Stronger crevice/normal response: `creviceAO = mix(0.38, 1.0, smoothstep(0.10, 0.62, h0))`,
  albedo `* mix(0.68, 1.02, creviceAO)`, `ao *= mix(1.0, creviceAO, 0.55)`;
  screen-space height gradient `reliefTilt = clamp(vec2(dFdx(h0), dFdy(h0))*1.6, ±0.40)`
  added to normal xy after `nxy *= uNormalScale * 1.45` (1–2 mads, no new tap).
- World-space macro breakup gated `uHasRough > 0.5`: 4× `dither12` bilinear at ~4 m,
  highp `mod(vWorldPos.xz, 256.0)` folding to prevent mediump swimming in an
  infinite world, albedo `0.88 + 0.24*m` (0 texture fetches, 0 new uniforms).
- Cool hemi fill `* vec3(0.96, 1.00, 1.10)`, soft fire/spot range penumbra,
  compact ice depth+rim gradient (0 fetches).
- `uSkinShade` remains declared (black-screen guard from `4b4e916` intact).

### Companion chunks
- `postfx.cpp` `aaComputeFog` (desktop): layered blue-grey haze — `stratum =
  exp(-abs(view.y)*0.16)*(0.72+0.28*cos(view.y*0.42))`, `veil = 0.35+0.65*stratum`,
  `fogRgb += (uFogMoonColor*0.16 + uFogColor*0.28)*veil*(1-transmittance)`;
  gated by existing `(1-transmittance)` and `uFogStrength`.
- `renderer.cpp` `aaComputeFogMobile`: 2-mad `veil` using `uFogMoonColor` +
  `uFogColor`, no exp/pow/new uniform; `uFogMaxOpacity` `0.92 → 0.95` in
  `beginFrame` so far geometry converges to haze instead of black.
- `gtao.cpp` `aaGtaoFactor`: crevice shaping `crevice = mix(ao, ao*ao, 0.45)`
  for both tiers (2 mads, 0 fetches; open surfaces unchanged).
- `ibl.cpp` `getIBLRadiance`: reflection bend `roughness*roughness*0.78` for
  crisper low-roughness stone/ice/metal specular (0 fetches).
- Bayer 4×4 dither (`aaBayer4`) and film grain in `kPostFS`/`kPostFSMobile`
  untouched; exposure and ACES rolloff unchanged.

## Cost estimates
| Tier | Added texture fetches | Added texture units | Added uniforms | Added FBO passes |
|---|---|---|---|---|
| Desktop `kSolidFS` | +1 (`uNormalMap` at 6× UV) for `uHasNormal && uHasRough` draws; +0 on cloth/figures | 0 (reuses unit 1) | 0 | 0 |
| Mobile `kSolidFSMobile` | **0** (all gains are ALU: dFdx/dFdy + smoothstep + 4× `dither12` bilinear) | 0 (units 0..7 unchanged) | 0 | 0 |

All `debug.afterash.{ao,ib,bloom,fxaa,fog,fog_dens,fog_falloff,godrays}` knobs and
desktop `AA_*` equivalents remain live; `Renderer` interfaces and `pbr-textures`
map contract unchanged.

## Verification & visual notes
- `cd native && make -j4` clean; shots `./afterash shot /tmp/opencode/shade_court.png 6 768 432`
  and `AA_SCENE=ridge ./afterash shot /tmp/opencode/shade_ridge.png 2 768 432`,
  downscaled to 768×432 JPG and 400×225 JPG and visually read.
- Uniform audit over all 75 GLSL literals in `renderer/postfx/gtao/ibl.cpp`:
  121 `u*` identifiers referenced, 121 declared; desktop `kSolidFS` 71/71,
  mobile `kSolidFSMobile` 70/70, no missing; `uSkinShade` declared in both.
- Android `-D__ANDROID__` `g++ -fsyntax-only` clean on all four modified sources.
- **Courtyard before → after**: masonry ashlar pillars and left arch show denser
  chipped grain, deeper mortar seams and sharper micro-relief under moonlight;
  flagstone/snow ground around the brazier shows visible cracks and macro dirt
  breakup instead of a uniform tan plane; boulders and banner folds carry fine
  grain; fire highlights stay warm with no blowout (p99 173 → 172, clip 0.188%).
- **Ridge before → after**: flat uniform teal ice slabs replaced by a dark
  saturated blue-teal depth gradient with cyan rim translucency and crevice
  variation; snow crest keeps fine moon/headlamp response; distant arches and
  abyss recede into layered blue-grey haze (mean luma 37.97 → 38.51, p10 16 → 17,
  p99 181 → 186, clip 0.181%). 400×225 downscales preserve relief contrast with
  no added noise or clipping.
