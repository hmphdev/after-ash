# LOOKDEV-v11 — locked numeric constants

Frozen snapshot of the **v11 baseline** (`47deb48`). Values below are the
numbers to preserve or change *intentionally* during lookdev rounds; for
module contracts and rationale see `ARCHITECTURE.md`, `PORT-NOTES.md`,
`SCRIPT.md`; for the numeric score gates see `/root/After-Ash/swarm-docs/NUMERIC-TARGETS.md`.

## Camera (`CameraRig` in `game/world.hpp`, `CameraRig::place` / `World::stepAndDraw`)

`eye = target + (sin(az)*cos(el), sin(el), cos(az)*cos(el))*dist`; `lookAt` (RH, det +1, `GL_CCW`); `perspective(fovY, W/H, 0.1, 220)`.
Both scenes inherit `fovY = 47°`; breathe = `dist * (1 + sin(t*0.21f)*0.012)`.

| | courtyard (default) | ridge (`AA_SCENE=ridge`) |
|---|---|---|
| az / el / dist | `0.22` / `0.55` (~31.5°) / `10.2` | `0.62` / `0.64` / `12.8` |
| target XZ | `hero + 0.30*(firePos - hero)`, `y=1.05` | `0.7*hero + 0.3*companion`, `y=ridgeSurfaceHeightAt+1.0` |
| camera basis | `camRight=(.976,0,-.218)`, `camUp=(-.114,.852,-.510)` | `camRight=(.814,0,-.581)`, `camUp=(-.347,.802,-.486)` |

Default portrait `360x720`, default seed `12345`. Initial hero `(0.55,0,0.5)`, `heroYaw=2.85`;
courtyard companion `(-0.85,0,-0.15)`, `companionYaw=2.2`. Ridge: `heroYaw=companionYaw=1.06`
(front `-u`, away from SE camera), `companionPos = heroPos + (0.874,0,0.486)*1.35`, both
Y-seated via `ridgeSurfaceHeightAt`. FirePos courtyard `(-0.55,0,1.75)`; ridge `{0,0,0}` (unused).

## Lights, fire, cones, blizzard (`renderer.hpp` `Lights`, `world.cpp`)

| Constant | v11 value |
|---|---|
| moonDir / moonColor / moonIntensity | `{0.42,0.72,0.28}` / `{0.32,0.42,0.58}` / `1.2` |
| skyAmbient / groundAmbient / ambientIntensity | `{0.032,0.051,0.083}` / `{0.010,0.012,0.018}` / `0.66` |
| fogColor / fogDensity | `{0.014,0.026,0.044}` / `0.048 + gust*0.032` (exp²) |
| exposure | `1.38 - min(0.14, gust*0.07)` (ACES + sRGB in shader; `Renderer::clear` matches CPU-side) |
| fire point (slot 0) | color `{1.0,0.48,0.15}`, range `6.5`, pos `(firePos.x,0.75,firePos.z)` + flicker jitter, `intensity = max(2, 8.5 + flick*2.1 - gust*2.36 + warm*2.83)`; **forced 0 in ridge**; `pointCount=1` |
| flick | `sin(11.3t)*.5 + sin(23.7t+1.7)*.3 + sin(5.1t)*.2` |
| gust | target jump every `3 + fmod(abs(sin(t*12.9898)*43758.5453),5)` s; `h<.45 ? .7+h*2 : h*.25`; relaxes `dt*1.4`; plus `sin(.7t)*.12 + sin(2.3t)*.05`, clamped ≥0 |
| shadow | moon PCF 3×3, ortho ±17 near 5 far 90, eye `hero + moonDir*40`, 2048 (fallback 1024), bias `clamp(.0012+.004*slope,0,.01)`, normal offset `.02+.06*slope` |

**Fire sprites** (`drawFlames`, courtyard only): 4 teardrop billboards `(size, opacity, y) =
(.62,.20,.54), (.40,.26,.62), (.28,.24,.70), (.12,.12,.76)`, scale `*(1+sin(9t+i*1.7)*.18+flick*.1-g*.1)`;
ground ember pool = additive disc, tint `{1,.54,.19}`, opacity `.07+flick*.025+warm*.06`.
**Embers** (`drawParticles`, courtyard only): 110 sprites, size `.038`, tint `{1,.42,.10}`,
opacity `.42-gust*.08`, `rise = life*3.1`, wind drift `+gust*life*2.4` X / `+gust*life*.9` Z.

**Headlamp spots** (`lamp on` only): lamp origin `figPos + facing*0.18 + (0,1.58,0)`,
`facing = (-sin(yaw),0,-cos(yaw))`; `spotCount=2`, no extra point fill.

| | hero (slot 0) | companion (slot 1) |
|---|---|---|
| dir tilt / color | `+ (0,-0.22,0)` / `{1,.96,.88}` | `+ (0,-0.38,0)` / `{1,.90,.75}` |
| intensity / range | `13` / `20` | `13` / `14` |
| cosInner / cosOuter | `.92` / `.84` | `.88` / `.82` |

**Additive lamp cones** (`drawLampCones`, budget **0.085**, 7 steps each — do not re-blow out):
hero `d=.8..5.2`, `size=.22+d*.20`, `op=.016*exp(-d/3.2)*(0.92+0.08*sin(23t+s))`, tint `{1,.78,.42}`;
companion `d=.7..3.8`, `size=.18+d*.16`, `op=.010*exp(-d/3.2)` (no flicker), tint `{1,.72,.40}`.

**Blizzard / snow** (`world.cpp`): 2400 particles, 60% near (`size=.05, fallScale=1`) /
40% far (`i%5>=3`, `size=.022, fallScale=.55`); `vy .7..1.9`, `vx .15..0.6`; drift
`vx*(.7+g*2.2)*windScale` X, `-vy*fallScale*(1+g*.25)` Y. Draw caps: far ≤170
(`{0.45,.55,.72}`, op `.16`), near round ≤150, streaks ≤110 (`i%4==0 && y<14`,
`sx=.42+g*.45`, `sy=.030`). Near-light tints / (roundOp, streakOp): in cone
(`d<20`, `dot(toP,dir)>.68`) `{1,.96,.88}` / `(.55,.95)`; near fire (`d<6.5`, courtyard)
`{1,.62,.26}` / `(.45,.80)`; else `{0.38,.46,.60}` / `(.30,.25)`.
Streak roll from `windXZ=normalize(1,0,-.35)`, `wind3.y=-.18`: `-5.3°` courtyard, `-18.0°` ridge.

## Materials (`World::init`, indices 0..24)

Tints are linear multipliers; `L(r,g,b)` = `pow(srgb, 2.2)`. Env 0..8 per `environment.hpp`.

| idx | name | key properties |
|---|---|---|
| 0 | ground | ground PBR, tint `{.27,.33,.43}`, normalScale `.38`, **`useSnowMask=true`** |
| 1 | stone | stone PBR, tint `{.40,.45,.54}`, normalScale `1.1` |
| 2 | stoneDark | tint `{.24,.28,.36}`, normalScale `.8` |
| 3 | rock | rock PBR, tint `{.34,.39,.47}` |
| 4 | snow | snow PBR, tint `{.85,.90,1.0}`, **`snowSparkle=1.0`**, **`useSnowMask=true`** |
| 5 / 6 | wood / woodDark | `L(.45,.38,.30)` / `L(.30,.25,.20)`, roughness `.95` |
| 7 | iron | `L(.24,.27,.31)`, rough `.5`, metallic `.8` |
| 8 | banner | banner map, `L`-less tint `{.26,.30,.38}`, rough `.95`, `doubleSide` |
| 9..21 | figure | 9 hero coat, 10 comp coat, 11 dark, 12 skin, 13 hair, 14 leather, 15/16 packs, 17 boot, 18 metal, 19 brass, 20 scarfH red, 21 scarfC; `doubleSide` on 9,10,20,21 |
| 22 | rope | `L(.46,.35,.18)`, rough `.9`; 20 solid box segments, endpoints `figPos+(0,1.05,0)`, sag `sin(uπ)*(.15+d*.04)` |
| 23 | teal ice (ridge) | tint `{.050,.190,.290}`, rough `.42`, metallic `0`, `doubleSide`, **`iceSheen=1.0`** |
| 24 | footprint decal | opacity `.99` (kept but **not drawn** — prints render through the snow mask) |

`Material::iceSheen` adds `(0.018,0.085,0.125)*(0.45+0.55*fres)` in linear HDR before fog/tonemap
(`fres = pow(1-dot(N,V), 2)`). `Material::snowSparkle` also selects `isSnowMaterial()`
(`uSnowSparkle>0.001`) → blue hemisphere multiplier `{0.55,0.72,1.05}` and view-dependent glints:
cells `floor(vWorldPos*14)`, `smoothstep(.996,1,h1)` gate, spec `pow(...,8)`,
`tint=mix({.45,.62,1.05},{1,.88,.68},wrapMoon)` with `wrapMoon=clamp((N·moon+.35)/1.35,0,1)`,
glint clamped to `1.2`. `Material::useSnowMask` opts into the ground/snow mask below.

## FBM / snow mask / post (`renderer.cpp`, `scene/snowmask.hpp`)

- **FBM detail** (mat 0 + mat 4 only, `max(step(.001,uSnowSparkle),uUseSnowMask)`): 3 octaves,
  lacunarity `2.03`, gain `.5`, normalized by `/0.875`; world-space `p = vWorldPos.xz*3.1`
  (~0.32 m cell); central difference `e = 0.45*3.1 = 1.395`; `N = normalize(N - grad*0.13)`,
  `albedo *= (0.965 + 0.07*hc)`.
- **SnowMask**: `init(14.f, 256)` — 14×14 m square centred at origin, 256² RGBA8
  `(dep*255, rim*255, 0, 255)`; `kTau = 45 s` decay. Print: forefoot+heel ellipse pair,
  lateral `side*0.11`, depression `1` for d≤.6 → 0 at d=1.15, rim ring d∈(1.15,1.6) peak `.45`.
  Scrape: capsule width `.24`, dep `1` at ≤.95 → 0 at 1.05, rim (1.05,1.3] peak `.15`.
  World recenters when hero >`3.5 m` from origin (whole-texel shift), re-uploads ≤every `.15 s`.
  Shader UV: `muv = (vWorldPos.xz - uMaskOrigin)/uMaskCoverage + 0.5`, sample
  **`vec2(muv.x, 1.0 - muv.y)`** on **unit 4** (uploadTexture flips rows; `1-v` corrects Z mirror).
  Depression is multiplicative: `albedo *= mix(1, {0.30,0.42,0.66}, dep)`;
  rim: `albedo = mix(albedo, {0.50,0.60,0.75}, rim*0.22)`. Outside [0,1) → no sample.
- **Post** (`drawPost(simTime, .34f, .050f)`; `bloom` uses header default `.40f`): display-space
  (post-ACES, post-sRGB), 9-tap bright-pass `smoothstep(.55,.95,lum)` weights `.294` center /
  `.118` edges (±2 px) / `.059` corners (±3 px); vignette `smoothstep(.45,.95,length(q)*1.42)`
  ×`.34`; film grain `hash12` with `frame=floor(uTime*24)` amplitude `.050`.

## Companion follow & walk cadence (`world.cpp`)

- Hero walk speed `3.1*sp*(1-min(.45,gust*.18))`, yaw `approachAngle(heroYaw, atan2(-dx,-dz), dt*10)`,
  `walkPhase += dt*7.5`; XZ clamped ±11.5, colliders `r+0.32`.
- Print cadence `0.55 m` alternating (`footSide` hero `-1` left, `compFootSide` companion `+1` right);
  `FootprintTrail::kLifetime=40 s`, `kMaxPrints=176`; ridge `init` pre-seeds 14 prints per figure
  (`seedBehind` + `snowMask.stampPrint`).
- **Ridge companion**: target = `heroPos - (-sin(heroYaw),0,-cos(heroYaw))*1.35`; moves at
  `min(dist, 3.1*dt)`, yaw `atan2(-dirX,-dirZ)` approached at `dt*5`, Y seated on
  `ridgeSurfaceHeightAt`, stamps prints/scrapes along the way. **Courtyard companion**: idle,
  turns toward hero at `dt*.6`.

## Script commands for shots (`main.cpp`, `SCRIPT.md`)

```
./afterash shot out.png [t=6] [w=360] [h=720] [seed=12345]
AA_SCENE=ridge ./afterash shot out.png 2 360 720 12345
AA_SCENE=ridge ./afterash script [script.txt|-] [outdir=shots]
```
Commands (one per line, `#` comments): `walk dx dz seconds`, `wait seconds`,
`lamp on|off`, `warm 0..1`, `snap name.png`, `seed value`.
`shot` pre-rolls with `advance(1/30)` then `stepAndDraw(1/60)`; `script` chunks at `.016 s`,
`advance`/`stepAndDraw` substep at `1/120 s`; `snap` calls `stepAndDraw(1/60)` before capture.
Note: `main.cpp`'s top comment mentions `walkrel`, but no dispatcher implements it — do not use.
