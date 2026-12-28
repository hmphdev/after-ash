# w12-docs — documentation round 12 note

Worktree `/tmp/opencode/wt/w12-docs`, branch `w12-docs`. Owned only `native/docs/`;
no source edits, no `make`/game runs. Read `swarm-docs/README.md`, all 7 reference
frames, `swarm-docs/NUMERIC-TARGETS.md`, and all existing `native/docs/*`.

## Files changed

Added:
- `native/docs/LOOKDEV-v11.md` — locked v11 numeric constants (new file, ~150 lines).
- `native/docs/SWARM-WORKTREES.md` — worktree/isolation protocol, ownership matrix,
  integration checklist (new file, ~50 lines).

Updated (minimal consistency/pointer fixes, no duplication):
- `native/docs/ARCHITECTURE.md` lines 3-7 (pointer to LOOKDEV-v11), 15-17
  (`snowmask.hpp/.cpp` added to module map), 42-50 (FootprintTrail decal unused in v11
  + SnowMask CPU ownership), 63-71 (fixed movement facing to `atan2(-dx,-dz)`,
  documented front/right vectors and negative knee flexion).
- `native/docs/LOOKDEV.md` lines 3-7 (pointer to LOOKDEV-v11), 35-39 (rope = 20 solid
  box segments; footprints shade through world snow mask).
- `native/docs/PORT-NOTES.md` lines 3-4 (pointer), 27-30 (v11 snow-mask footprints),
  38-40 (box rope segments instead of ribbon).
- `native/docs/SCRIPT.md` lines 18-20 (pointer to LOOKDEV-v11 shot recipes; note that
  `walkrel` is unimplemented).

## Key constants captured in `LOOKDEV-v11.md`

- Cameras: courtyard `az .22 el .55 dist 10.2`; ridge `az .62 el .64 dist 12.8`;
  shared `fovY 47°`, near .1 far 220, breathe `dist*(1+sin(.21t)*.012)`; target
  bias `.30*(firePos-hero)` courtyard, `.7/.3` hero/companion ridge.
- Lights: moon `moonDir {0.42,0.72,0.28}`, `moonColor {0.32,0.42,0.58}`, `1.2`;
  sky `{0.032,0.051,0.083}` ground `{0.010,0.012,0.018}`, ambient `.66`;
  fogColor `{0.014,0.026,0.044}`, `fogDensity .048+g*.032`, exposure `1.38-min(.14,g*.07)`;
  fire slot 0 `{1,.48,.15}` range 6.5, `max(2, 8.5+flick*2.1-g*2.36+warm*2.83)`,
  0 in ridge; `pointCount=1`.
- Spots: hero `{1,.96,.88}` int 13 range 20 cos `.92/.84` tilt `-.22`; companion
  `{1,.90,.75}` int 13 range 14 cos `.88/.82` tilt `-.38`; lamp y `+1.58`, `+facing*.18`.
- Cone additive budget 0.085: hero 7 steps `d=.8..5.2`, `.016*exp(-d/3.2)` with
  8% flicker; companion 7 steps `d=.7..3.8`, `.010*exp(-d/3.2)`.
- Fire 4 teardrop layers, 110 embers, 2400 snow particles (60/40 near/far), draw caps
  170/150/110, streak roll `-5.3°` courtyard / `-18.0°` ridge, gust update formula.
- Materials 0..24 with `useSnowMask` on 0/4, `snowSparkle=1.0` on 4, `iceSheen=1.0`
  on 23 (teal ice), `doubleSide` on 8/9/10/20/21/23; footprint decal mat 24 unused.
- FBM 3 octaves lacunarity 2.03 gain .5 /0.875, world scale 3.1, `e=1.395`,
  `N-=grad*.13`, `albedo*=(.965+.07*hc)`; sparkle cells `*14`, gate
  `smoothstep(.996,1)`, spec `pow(...,8)`, glint clamp 1.2.
- SnowMask: `14 m` @ `256²` RGBA8 `(dep,rim,0,255)`, `kTau=45 s`, recenter `>3.5 m`,
  upload throttle `.15 s`, unit 4 sampled `vec2(u,1-v)`, dep multiplicative
  `mix(1,{.30,.42,.66},dep)` + rim `mix(albedo,{.50,.60,.75},rim*.22)`.
- Post: `drawPost(simTime, .34, .050)` with default `bloom=.40`, 9-tap bright-pass
  `smoothstep(.55,.95)` weights `.294/.118/.059`, grain 24 Hz; moon PCF 3×3 ortho ±17.
- Companion: ridge 1.35 m behind hero along `-front`, `3.1 m/s`, yaw `dt*5`;
  courtyard idle turn `dt*.6`; print stride `.55 m`, hero side `-1`, companion `+1`.
- Script: `shot`/`script` CLI, `AA_SCENE=ridge`, 6 implemented commands, `1/120` s
  substeps, `.016` s script chunks, `1/60` s per `snap`.

## Source vs docs inconsistencies found (report only, no source edits)

1. `scene/snowmask.hpp:20-40` header doc is stale vs wired shader: it specifies
   absolute sRGB tint `(62,84,118)` by `R*0.62` and rim `(210,222,236)` by `G*0.18`,
   while `renderer.cpp:244-253` uses linear multiplicative `mix(1,{0.30,0.42,0.66},dep)`
   and `mix(albedo,{0.50,0.60,0.75},rim*0.22)`. Its "next round, not implemented here"
   note is also obsolete — mask wiring is live (`world.cpp:644-657`, `renderer.hpp:108-114`).
   Owned by `w12-snowmask`; note the *code* convention in `LOOKDEV-v11.md` is authoritative.
2. `scene/ridge.hpp:98-104` claims "MATERIAL 23 (NEW id) — REQUIRED World integration"
   and `materials.size() == 23`; `world.cpp:123-134` already appends mat 23 (ice) and
   mat 24 (footprint decal), so size is 25. `ridge.hpp:19-21` also mentions historical
   camera `el 0.75, dist 16` vs v11 `el .64, dist 12.8`. Owned by `w12-ridge`.
3. `main.cpp:7` header comment documents `walkrel <fwd> <strafe> <seconds>`, but the
   dispatcher (`main.cpp:85-119`) and `--help` (`main.cpp:36-44`) do not implement it;
   `SCRIPT.md` correctly omits it. Main-tree/integration-owned.
4. `scene/environment.hpp:26` comment says banners are "animated in game loop (vertex
   ripple)", but no banner animation exists in `world.cpp` (static cloth, per `LOOKDEV.md`).
   Owned by `w12-env`.
5. `render/renderer.hpp:31-51` `Lights` struct defaults (exposure 1.25, moonIntensity
   1.35, sky `{0.050,0.075,0.115}`, fogColor `{0.010,0.019,0.034}`, fogDensity .042)
   are overridden at runtime in `World::init`/`stepAndDraw`; reading the header alone
   gives wrong v11 values. `LOOKDEV-v11.md` captures the runtime values.
   Owned by `w12-render`.
6. `renderer.cpp:167-168` comment says FBM lacunarity `2.0` (code uses `2.03`), and
   `renderer.cpp:284` says "no shadow maps in v1" above fake AO while the moon PCF
   shadow pass is implemented (`shadowVisibility`, `world.cpp:669-697`). Minor stale
   source comments; `w12-render`.
7. Pre-existing doc errors fixed in *docs only*: `ARCHITECTURE.md` had `atan2(dx,dz)`
   (contradicting `world.cpp:308` and README's `atan2(-dx,-dz)`), omitted `snowmask`
   from its module map, and described footprint quads as drawn; `LOOKDEV.md` camera
   ranges/exposure/rope text had drifted from v11.
8. `swarm-docs/NUMERIC-TARGETS.md` acceptance gates were used verbatim in
   `SWARM-WORKTREES.md`; no conflict found with `README.md` locked conventions.

## Verification

- `git status --short` in worktree: only 4 modified + 2 new files, all under `native/docs/`.
- `git diff --stat`: 31 insertions / 20 deletions on existing docs; no source touched.
- No compile/harness run (documentation-only mandate).
