# Round 15 Plan (from v13 structural audit; verify against v14 frames first)

Status: planning only. Do NOT start until v14 frames exist in `swarm-docs/refs/v14_*.jpg`.
Every agent: read `README.md`, `NUMERIC-TARGETS.md`, this file, and its own `w14-*.md` before editing.

## CRITICAL PIVOT — LANDSCAPE DEFAULT
User confirmed the game is LANDSCAPE. All v10–v13 shots were 360x720 portrait
(`native/src/main.cpp:51`, `native/src/game/world.hpp:70`), which invalidated every
portrait camera calibration, hero-scale estimate, and pixel-size streak metric.
Round 15 switches default resolution to 768x432 (16:9, matches Ref1 exactly) and
adds optional W/H args to `script` mode. Re-tune camera + figure framing for
landscape; do NOT reuse portrait `r14_cam_patch.txt` constants. Ref1 has ONE hero
(no companion/rope in courtyard); rope belongs only on the ridge (Ref2).

## A. Courtyard arch / palisade / brazier / fog — `w12-env` (environment.cpp)
- Arch lintel fill (`environment.cpp:431-460`): replace solid dark brick wall with ~3 ragged blocks/scattered voussoirs so arch openings show misty depth.
- Distant flat-box silhouettes (`environment.cpp:843-868`, e.g. `{1,-18,8,5}`): replace grey rectangle with broken pier pair / irregular ruined silhouette.
- Voussoirs: `bw 1.42-1.62 -> 1.8-2.1`, fewer, chunkier blocks (ref1 blocks ~3.3%W).
- Brazier: audit says still ~2.2x ref1. Scale iron basket x0.55: hub y 1.18->.68, hoops r .13/.19/.16, legs .62m, stone ring r .64->.42. Keep firePos exact and campfire collider unchanged; coordinate flame heights with world agent (flame centers .54-.76 -> .32-.48).
- Palisade: stakes r .06/.09 -> .10/.14, h 1.4-2.3m, tilt +-0.28; add X-braced crossed pairs. Place 3 banners in-frame at local x -0.4/+0.9/+2.0 (currently -1.5 off-frame). Keep banners valid, mat8, no new colliders.
- Crossed timber pile around firePos: 8-10 leaning planks at 45-70deg near brazier; keep items <=200, report counts.
- Criteria: >=2 arch openings with misty blue-grey interiors; brazier width ~0.5x hero width; >=3 visible banners + >=6 crossed leaning planks.

## B. Ridge terrain / ice wall / abyss — `w12-ridge` (ridge.cpp/.hpp)
- Cliff falloff `7*smoothstep(s/2.6)` -> ~11.5*smoothstep(s/2.0) (`ridge.cpp:93-96`) so dark chasm occupies lower/right ~40% of frame.
- Ice strip `s=.30..2.0` -> `.30..3.2` with flat-faceted quads; boost slab/shelf/teeth relief (`ridge.cpp:483-545`, `592-680`).
- Criteria: strict-cyan BR 8-12% (do not raise brightness), dark abyss >=25% of lower half, faceted silhouette not smooth ribbon.
- Coordinate: ridge camera change (`az .62->.50, el .64->.50`) lives in world.cpp and belongs to `w12-world`.

## C. Blizzard streak texture + fog — `w12-assets` (procedural_textures.cpp) + `w12-world` (world.cpp)
- `streak` texture (`procedural_textures.cpp:908-928`): replace smooth `pow(sin(pi*u),1.5)` with hard-edged choppy dash + dither alpha (refs: 3-10px x 2-4px dashes at 37-47deg, 367-1076 features vs our 25-39).
- World: `wind3.y=-0.45` -> ~-.95..-1.10 (roll ~-45deg); particles 2400->4000; streak cap 280->700, coneStreakN 100->200, subset i%4->i%2; `sx=.14+g*.12` or `.30+g*.35` (audit vs previous task conflict — pick whichever gives median run 3-10px, p90 <=15px at 360w), `sy .035-.085` (2-4px wide).
- Criteria: features/100px @d12 >=1.2 (ref 1.44-1.81), median angle 37-45deg, p90 len <=15px, dark-sky local contrast specks >12 >=5%, >40 >=1.5%.

## D. Headlamp beam / fire / world polish — `w12-world` (world.cpp/.hpp)
- Beam pitch `-.22 -> -.65` (~33deg down); spot color warm `{1,.84,.60}`; intensity 7.0-7.5; cosOuter .62-.72; cone tint `{1,.80,.55}`; per-sprite opacity `.0135 -> .010` to kill flat disc.
- Warm-bright extent >=2-4% of content, L>170 R/B >=1.05 (ref 1.07).
- Rope: hero-companion separation 1.35 -> 2.0m on ridge; sag `.15+d*.04` -> `.05`; tint `.46,.35,.18` -> `.32,.26,.16`. Rope visibly spans both figures.
- Footprints: 14 seeds -> 8 with +-.04m lateral jitter + `stampScrape` blend (snowmask.cpp: world.cpp:256-274, 382).
- Ridge camera: az .50 / el .50 if v14 camera patch didn't already change it (coordinate).
- Fire: keep v13 40% cut; v14 tightened range; do not re-widen warm pool.

## E. Figures — `w12-figure` (figure.cpp/.hpp)
- Head r .099 -> .115; 2 dark eye sockets + brow strip >=.012m proud; fringe 23 sub-pixel boxes -> 5-7 larger wind-blown locks (.08-.14m).
- Scarf forked streamer: tail to (+.45,-.20,-.35), second forked end, `scarfSway ~ -0.28`; shrink chest drape .06x.14. Bbox aspect >=1.3 streaming left.
- Cloak: rigid .46x.78x.024 slab -> 3 tapered wind-raked panels.
- Sword: dark-iron material L(.22,.24,.28) rough .55, blade .042->.055, tilt .18->.26; blade non-white L<170. (material tint in world.cpp — coordinate with world agent or ask coordinator.)
- Idle contrapposto in poseFigure: legSwingL +.12, legSwingR -.06, kneeL -.10, armSwingL +.18, elbowL .55, base yaw .12.
- Companion: darker coat/position (tint in world.cpp: .50,.39,.20 -> .32,.27,.20; pos -> (-1.45,0,-0.85)).
- Keep dense face-zone 0 violations, sole 0.0000, height 1.70-1.74, determinism.

## F. Figures scale framing — camera patch (world.cpp rig)
- v14 camera patch potentially moves courtyard dist 10.2 -> ~6.0 aiming hero 30-38% frame height; verify arch crown + fire + hero all in frame.
- Round 15: refine if hero <26% or >38%, or fire-hero dx >0.16W (ref1 0.148W).
- Hero target: 26-30% of 720px (190-215px) or as close to 47.5% of 432 as composition allows without cropping arch/fire.

## G. Renderer grade — `w12-render`
- Only touch if v14 numeric gates fail after world+env+figure merge; otherwise hold.

## Asset/renderer contract already landed (w15-assets, 2026-12-28)
`ProceduralTextures` now exports height/dither maps (same UV tiling as counterparts, linear upload):
- `stoneHeight` 256², `groundHeight` 512², `snowHeight` 256², `woodHeight` 256², `dither` 64².
- `ground`: 10×10 Voronoi cracked flagstones (sdL 3.68→7.44, normal strength 1.25→2.4, meanL ~unchanged).
- `stone`: 64×128 chipped ashlar + mortar + erosion (normal 4.0); `wood`: adze facets/knots/splinters;
  `banner`: stains/folds/fray; `streak`: hard-edged choppy dithered snow dash.
- Renderer/world wiring pending: `uHeightMap` (unit 5) + `uParallaxScale` for mat 1/0, `dither` sampling
  in kPostFS, and `beginFireShadowPass` call from world.cpp (see w15-render.md when it lands).

## H. Docs — `w12-docs`
- Update `native/docs/LOOKDEV-v11.md` / `ARCHITECTURE.md` / `SCRIPT.md` with v14/v15 changes; keep `swarm-docs/README.md` current.
