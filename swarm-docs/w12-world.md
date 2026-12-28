# w12-world — World lighting / fire / blizzard / ice (Round 12)

Worktree: `/tmp/opencode/wt/w12-world` (branch `w12-world`).
Owned files ONLY:
- `native/src/game/world.hpp` (+7 lines, line 80–86)
- `native/src/game/world.cpp` (lines 122–132, 155, 195–213, 220–236, 420–441, 448–501, 504–556, 558–695, 736–777)

No other files in the worktree or `/root/After-Ash/native` were touched; no `make`/game run.

## 1. Old → new table (exact constants)

### 1.1 Cool fill / deep blacks / fog (init lines 220–232; stepAndDraw line 748)
| Constant | Old (v11) | New (v12) | Why |
|---|---|---|---|
| `ambientIntensity` | `0.66` | `0.66` (unchanged) | locked |
| `moonColor` | `{0.32, 0.42, 0.58}` | `{0.38, 0.43, 0.50}` | ridge B/R 1.81 → 1.32 (target mean B/R 1.22); desaturate snow toward neutral-cool slate |
| `skyAmbient` | `{0.032, 0.051, 0.083}` | `{0.022, 0.028, 0.038}` | B/R 2.59 → 1.73; ~30–55% lower ambient floor → deeper blacks |
| `groundAmbient` | `{0.010, 0.012, 0.018}` (renderer default) | `{0.005, 0.006, 0.008}` | halves shadow floor for p10≈15 / %<12≈5.5% / upper-half L<25≈41% |
| `fogColor` | `{0.014, 0.026, 0.044}` | `{0.0075, 0.0105, 0.016}` | dark navy sky ~sRGB(13,19,29); B/R 3.14→2.13; distant arches fade dark instead of milky blue |
| `fogDensity` | `.048f + g*.032f` | `.040f + g*.032f` | crisp arch silhouettes (15 m fog ff .40→.30) while 30 m arches still fade (ff .87→.76); gust slope kept |

### 1.2 Courtyard fire light (init lines 232–236; stepAndDraw lines 736–747)
| Constant | Old | New |
|---|---|---|
| `points[0].range` | `6.5` | `9.5` |
| `points[0].color` | `{1.0, 0.48, 0.15}` | `{1.0, 0.48, 0.15}` (unchanged; flame hue already matches ref1 R/B 1.87 vs 1.91) |
| `points[0].intensity` | `max(2, 8.5 + flick*2.1 - g*2.36 + warm*2.83)` | `min(15.5, max(2, 12.5 + flick*3.2 - g*3.5 + warm*4.2))` |
| `points[1]` (NEW low bounce) | unused | color `{1.0, 0.40, 0.10}`, range `5.0`, pos `{firePos.x, .22, firePos.z}`, intensity `max(.6, 3.5 + flick*0.9 - g*0.8 + warm*1.1)` (flicker-synced with slot 0) |
| `pointCount` | `1` everywhere | `2` courtyard / `1` ridge (`ridgeMode ? 1 : 2`); ridge `points[0].intensity=0`, `points[1].intensity` untouched |

Note: original mission 1 suggested slot1 `(-.55,.35,1.75)`, `{1,.36,.10}`, `~3.2`, range `~7.5`; the later urgent audit #1/#4 specification (`fire + (0,.22,0)`, `{1,.40,.10}`, `3.5`, range `5`) wins. Wide amber spread comes from slot0 range 9.5 + intensity 12.5 + two ground glow discs.

### 1.3 Flame + ground glow (drawFlames, lines 448–501)
Sprite FS tonemaps `t.rgb*uTint` before additive blend; v11 near-white tints (~1.0 linear) + `.20–.26` opacity capped the flame at ~+40 sRGB. Fixed with HDR tints (audit #1 + #4):

| Sprite | Old tint / opacity / size | New tint / opacity / size |
|---|---|---|
| outer | `pow2.2(0xfff2e2)` (~{1,.89,.76}) / `.20` / `.62` | `{2.4,1.05,0.30}` / `.70` / `.62` |
| mid 1 | `pow2.2(0xffffff)` / `.26` / `.40` | `{3.0,1.50,0.45}` / `.80` / `.40` |
| mid 2 | `pow2.2(0xfff6e8)` / `.24` / `.28` | `{3.4,1.80,0.60}` / `.85` / `.28` |
| core | `pow2.2(0xffffff)` / `.12` / `.12` | `{3.6,2.00,0.70}` / `.95` / `.12` |
| hot-core tongue A (NEW) | — | `{3.8,2.20,.85}` / `.95` / `.22` (sc, h=sc*1.6) |
| hot-core tongue B (NEW) | — | `{3.8,2.20,.85}` / `.95` / `.12` |
| gust-leaning licking tongues A/B (NEW, `drawSpriteRoll`) | — | `{2.8,1.35,.38}` / `.80 - g*.12` / sc `.30±.12` (×.75, ×1.35), roll = `atan2(wind3.U,wind3.R) * (.35 + g*.45)` with `wind3.y=-.45` |

Total 8 flame sprites (was 4). Target: flame core ≥220 sRGB over ≥300 px, visible bloom halo ≥10 px, warm% ≥6–8% with radius ≥0.18W.

Ground ember glow (two additive discs; `discMesh` radius 1.5m):
| Disc | Old | New |
|---|---|---|
| inner | single disc scale `.9` (r 1.35m), op `.07 + flick*.025 + warm*.06`, tint `{1,.54,.19}` | scale `.3667` (r `0.55m`), op `.28 + flick*.05 + warm*.08`, tint `{2.2,.95,.28}` |
| outer | — | scale `1.2667` (r `1.9m`), op `.12 + flick*.03 + warm*.05`, tint `{1.8,.62,.16}` |

### 1.4 Headlamp spots (stepAndDraw lines 762–776) — clipped-white diagnosis
v11 integrated render showed 3.57% clipped white on ridge lamp walk (v10 3.46%), 9,069 px clipped component → NOT cone sprites (already cut 7.3×), but the **spotlight on snow** (intensity 13) + bloom. With `albedo*snowMod ≈ (.56,.72,1.02)` and exposure 1.38, ACES saturates >225 already around intensity 4.5–5, so we cut below the suggested 4.5–6.0:

| Constant | Old (v11) | New (v12) |
|---|---|---|
| `spots[0]` (hero) intensity | `13.0` | `3.4` |
| `spots[0]` color | `{1.0, .96, .88}` | `{1.0, .88, .70}` (warm-white R/B ≥1.02) |
| `spots[0]` range | `20.0` | `15.0` |
| `spots[0]` cosInner / cosOuter | `.92 / .84` | `.90 / .72` (softer, wider ~44° outer) |
| `spots[1]` (companion) intensity | `13.0` | `2.8` |
| `spots[1]` color | `{1.0, .90, .75}` | `{1.0, .84, .66}` |
| `spots[1]` range | `14.0` | `11.0` |
| `spots[1]` cosInner / cosOuter | `.88 / .82` | `.86 / .70` |

Predicted clipping elimination: peak spot contribution at d≈1.58–2 m drops ~3.8–4.6× (13→3.4 / 13→2.8 plus shorter range window), moving the snow pool from ACES ~0.99 (>250 L) to ~0.75–0.83 (≈215–232 L); p99 target ≤225, %>250 = 0.00%. Softer/wider cone keeps the forward warm pool ~2.4–4.5% of frame (ref2 4.48%, ref3 2.44%). If a render still measures p99 >225, lower hero/companion spot intensity to ~2.5/2.0 (no other changes needed).

### 1.5 Volumetric cone SHAPE (drawLampCones, lines 504–556) — budget preserved
| Constant | Old (v11) | New (v12) |
|---|---|---|
| hero per-step opacity | `.016f * exp(-d/3.2f)` | `.0135f * exp(-d/3.2f) * (1.40f - 0.70f*u)` (u = s/6) |
| hero size | `.22f + d*.20f` | `.18f + d*.22f` (tight bright core → wider flare) |
| hero tint | `{1.0, .78, .42}` | `{1.0, .86 + .10*core, .58 + .26*core}`, `core = exp(-d*d/2.2f)` |
| companion per-step opacity | `.010f * exp(-d/3.2f)` | `.0093f * exp(-d/3.2f) * (1.30f - 0.60f*u)` |
| companion size | `.18f + d*.16f` | `.15f + d*.18f` |
| companion tint | `{1.0, .72, .40}` | `{1.0, .80 + .10*core, .52 + .24*core}` |
| additive budget sum | `0.08510` | `0.08335` (−2.1%, no blowout) |

Flicker modulation on hero (`0.92f + 0.08f*sin(t*23+s)`), d ranges (.8..5.2 / .7..3.8), STEPS=7, lamp positions/dirs unchanged.

### 1.6 Blizzard particles (init lines 195–213; advance lines 420–441; drawParticles lines 558–695)
| Constant | Old (v11) | New (v12) |
|---|---|---|
| snow wrap box | y `<0` respawn at `16+fmod`, x wrap only if `> hero.x+28` (`-=56`), XZ ±24–28 | recentred on `heroPos` with `±10m XZ, y heroPos.y..heroPos.y+10`, 2-sided wrap on both X and Z |
| `coneSnow` (NEW, `world.hpp:86`) | — | 300 dedicated particles, sin-hash init (no rng draws), wrapped into 7×7×5 m box centred `heroPos + facing*2.6f`, drawn BEFORE capped general layers, `coneRoundN<=120`, `coneStreakN<=100` |
| far cap / tint / opacity | `170`, `{0.45,0.55,0.72}`, `.16` | `220`, `{0.52,0.58,0.68}`, `.20` |
| near round cap | `150` | `180` |
| streak cap | `110` | `220` (plus up to 100 dedicated cone streaks) |
| in-cone tint / roundOp / streakOp | `{1,.96,.88}` / `.55` / `.95` | `{1.7,1.35,.95}` / `.55` / `1.0` (HDR, streak-only boost) |
| outside-cone tint / roundOp / streakOp | `{.38,.46,.60}` / `.30` / `.25` | `{.55,.68,.88}` / `.38` / `.38` |
| nearFire branch | `{1,.62,.26}` / `.45` / `.80` | unchanged |
| streak sx / sy | `.42 + g*.45` / `.030` | `.55 + g*.75` / `.045` |
| `wind3.y` (streak roll) | `-0.18` | `-0.45` (courtyard roll −18.0°, ridge roll −28.8°; was −5.3° / −18.0°) |
| `streakTexId`, `glowTexId` | unchanged | unchanged |

Structural bug fixed: v11 caps took the FIRST low indices, starving particles inside the lamp cone; dedicated cone particles now draw before general capped layers.

### 1.7 Embers (drawParticles lines 678–695)
| Constant | Old (v11) | New (v12) |
|---|---|---|
| size | `.038` | `.055` |
| tint / opacity | `{1,.42,.10}` / `.42 - g*.08` | `{2.0,.65,.15}` / `.65 - g*.10` (HDR) |
| count | 110 | 110 (unchanged) |
| plume turbulence | — | `turbX = sin(simTime*1.1 + i*2.399)*(.10+.22*life)`, `turbZ = cos(simTime*.9 + i*1.731)*(.10+.22*life)`, `turbY = sin(simTime*1.7 + i*.913)*.05` — sin of simTime + index, ZERO extra RNG draws |

### 1.8 Ice material (init lines 122–132)
| Constant | Old | New |
|---|---|---|
| `materials[23].map/.normal/.rough` | none | `uploadTexture(tex.iceAlbedo,true)`, `uploadTexture(tex.iceNormal,false)`, `uploadTexture(tex.iceRough,false)` with `hasMap=hasNormal=hasRough=true` |
| `materials[23].normalScale` | `1.0` (default) | `1.6f` |
| `materials[23].roughness` | `.42f` | `.22f` |
| `materials[23].albedoTint` | `{0.050, 0.190, 0.290}` | `{0.042, 0.265, 0.205}` (final cyan micro-fix, `world.cpp:133`; comment 130–132) |
| `iceSheen`, `normalScale`, `roughness`, map bindings | `1.0`, `1.6f`, `.22f`, iceAlbedo/iceNormal/iceRough | unchanged (locked) |

**Final cyan recalibration (mat23, `world.cpp:130–133`)**: ridge agent measured visible mat23 ice at 10.97% of frame / 20.59% of BR, but strict cyan (`G>1.25R && B>1.4R && G>0.85B`) = 0.00% because the old tint `{0.050,0.190,0.290}` (G/B = 0.655) multiplied by w12-assets' `iceAlbedo` (G/B ≈ 0.791) yielded blue-dominant ice (linear B/G ≈ 1.3). New tint `{0.042, 0.265, 0.205}` has G/B = 1.293; combined with `iceAlbedo` G/B 0.791 gives linear G/B ≈ 1.02 (displayed ≈ 1.0), satisfying `G>0.85B` while keeping `G>1.25R` (G/R = 6.31) and `B>1.4R` (B/R = 4.88). No other world values changed.

## 2. Interface / contract changes for other agents
- **New required fields on `aa::ProceduralTextures`** (w12-assets): `Image iceAlbedo, iceNormal, iceRough;` (256×256, albedo sRGB, normal/roughness linear). `world.cpp:127` references these exact names; compile is **pending-assets** until w12-assets lands them.
- `Lights::pointCount` is now `2` in courtyard (slots 0 + 1 both active), `1` in ridge. Any agent reading `lights.points` must not assume slot 1 is idle. `Renderer::Lights` already supports up to 4 points — no renderer header change needed from this agent.
- `World::coneSnow` added (`world.hpp:86`); no method signature or ABI change to `init/shutdown/stepAndDraw/advance/applyScript/renderToImage`.
- `drawFlames` now calls `drawSpriteRoll` (uses `camRight/camUp` already set in `stepAndDraw`); `drawPost(simTime, .34f, .050f)`, camera rig, snow mask, companion follow, `Material::iceSheen/snowSparkle/useSnowMask`, `streakTexId` all preserved unchanged.
- Dependencies on renderer agent (w12-render): sprite FS double `vFogFade` fix and bloom tuning. Our cone total (0.08335) is slightly BELOW v11 (0.08510), so removing the double fog fade will not blow out the cone; spot cut is the primary clip fix.

## 3. Verification
- **Final compile-check to `/tmp/opencode/w12_world_cyan.o`**:
  `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -I/tmp/opencode/w12-cyan-stub -I/tmp/opencode/wt/w12-world/native/src -c native/src/game/world.cpp -o /tmp/opencode/w12_world_cyan.o`
  → **PASS** using a read-only `-I` overlay containing w12-assets' actual `procedural_textures.hpp` (ice fields `iceAlbedo/iceNormal/iceRough` present); only pre-existing `-Wmisleading-indentation` warnings from `core/image.hpp`. No assets files were edited in this worktree.
- Earlier compile to `/tmp/opencode/w12_world.o` passed with a temporary 3-field stub (`pending-assets` at that time); without any overlay the only errors are the 3 expected missing `ProceduralTextures` ice fields at world.cpp:127–128, confirming no other syntax/type issues.
- No `make`, no game/shot run (per worktree isolation).

## 4. Risks / deferred
1. **Ice fields pending in this worktree**: w12-assets has landed `iceAlbedo/iceNormal/iceRough` in its own worktree; integration must include them or `world.cpp:127` fails. Verified compile against w12-assets' actual header. Strict-cyan share should be re-measured on the integrated frame after the `{0.042,0.265,0.205}` recalibration; if `B>1.4R` becomes marginal, nudge G down slightly (e.g. `.255`) rather than raising R.
2. **Warm% / warm radius**: point0 12.5 + range 9.5 + slot1 3.5 + 2 glow discs should push warm coverage from 1.76% toward ≥6–8% and radius ≥0.18W; actual frame metrics require an integrated render. Cap `15.5` on point0 protects >250 L.
3. **Spot p99**: predicted ~215–232 L with 0% >250. If post/bloom from w12-render pushes p99 above 225, drop spots to 2.5/2.0 (the wider cosOuter .72/.70 keeps beam extent).
4. **Deep blacks**: fogColor `{0.0075,.0105,.016}` projects to ~sRGB(13,19,29) sky; if upper-half L<25 / %<12 still short, lower `groundAmbient`/`skyAmbient` another ~20% (keep `ambientIntensity=.66`).
5. **Draw-call budget**: coneSnow adds up to 220 draws, general caps raised to 220+180+220=620, +8 flame sprites +1 glow disc +110 embers → ~960 max draws/frame (only when `lampOn` for cone). Acceptable for a 360×720 headless shot, but watch frame time.
6. **Determinism**: sin-hash cone initialization adds no RNG draws; `emberDat` keeps v11 per-seed values. `snow` wrap box changed from ±28 to ±10 recentred on hero, so snow positions differ from v11 (intended).
