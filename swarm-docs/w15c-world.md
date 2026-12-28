# w15c-world — landscape camera patch, bark tint lift, courtyard companion/rope removal

Worktree: `/tmp/opencode/wt/w12-world` (branch `w12-world`, merged master `4d5c6d1` first — fast-forward to `4d5c6d1`, then applied `/root/After-Ash/swarm-docs/r15_cam_patch.txt` verbatim).
Owned files only: `native/src/game/world.hpp`, `native/src/game/world.cpp`. No image reads, no game runs.

## 1. Exact camera constants (from validated `r15_cam_patch.txt` / `w15-camera.md`)

`native/src/game/world.hpp:16-22` (`CameraRig` defaults):

| Field | Before | After |
|---|---:|---:|
| `az` | `0.22f` | **`-0.18f`** |
| `el` | `0.55f` | **`-0.14f`** |
| `dist` | `10.2f` | **`3.6f`** |
| `fovY` | `47.f * pi/180` | **`46.f * 3.14159265f/180.f`** |

`native/src/game/world.cpp:309-311` (ridge override in `World::init`, only `cam.*` lines changed):
`cam.az = 0.48f`, `cam.el = 0.50f`, `cam.dist = 9.4f` (was `.62f / .64f / 12.8f`; `fovY` inherits 47°, ridge target formula untouched).

`native/src/game/world.cpp:910-916` (courtyard target bias in `stepAndDraw`):
```cpp
tgt = Vec3{heroPos.x + (env.firePos.x-heroPos.x)*.83f, 1.30f,
           heroPos.z + (env.firePos.z-heroPos.z)*.83f};
```
was `.30f` / `1.05f`. Ridge branch (`tgt = 0.7*hero + 0.3*companion`, `y = ridgeSurfaceHeightAt + 1.0`) unchanged.

`CameraRig::place` (`world.cpp:11-21`), breathe (`c.dist = cam.dist*(1+sin(t*.21)*.012)`, `world.cpp:919`), and all r14/r15 world edits (warm headlamp `{1,.80,.50}`/`{1,.76,.45}` at 7.5/5.5, fire 158° shadow pass, height-map bindings, wind roll `-1.0`, 420 streak cap, 420 coneSnow) are preserved bit-for-bit.

## 2. NDC bboxes — courtyard 768×432 (aspect 1.7778)

Independent no-GL harness `/tmp/opencode/w15c_cam_harness.cpp` (compiled against real `environment.cpp`, `figure.cpp`, `geometry.cpp`; replicates `CameraRig::place`, `Mat4::lookAt/perspective`, `poseFigure` with hero height 1.7281 m, `heroPos=(0.55,0,0.5)`, `heroYaw=2.85`, `firePos=(-0.55,0,1.75)`, arch mesh vertices from `environment.cpp:357-482`, snow-tree mesh vertices items 162–167; NDC y-up, norm `(x,y)` top-left origin, px in 768×432). Evaluated at `t=0` (`wob=1`) for both before and after; `t=6` breathe cross-check matches `w15-camera.md` exactly.

| Element | BEFORE (`az .22 / el .55 / dist 10.2 / fov 47°`, bias `.30`, `y 1.05`) | AFTER (`az -.18 / el -.14 / dist 3.6 / fov 46°`, bias `.83`, `y 1.30`) |
|---|---|---|
| `tgt` | `(0.2200, 1.0500, 0.8750)` | `(-0.3630, 1.3000, 1.5375)` |
| `eye` (t=0) | `(2.118, 6.381, 9.361)` | `(-1.001, 0.798, 5.045)` |
| **Hero bbox** (NDC) | `x[+0.010,+0.100] y[-0.179,+0.173]` | `x[+0.119,+0.271] y[-0.763,+0.124]` |
| Hero norm / size | `x[.505,.550] y[.414,.589]` · 34.6×75.9px = **17.6% H** | `x[.560,.635] y[.438,.881]` · 58.3×191.5px = **44.3% H** (`t=6`: 43.82% / 189.3px) |
| **Fire flame centre** (y=.65) | NDC `(-0.124,-0.164)` → norm `(.4380,.5819)` | NDC `(-0.059,-0.439)` → norm **`(.4704,.7197)`** (`t=6`: `(.4708,.7170)`) |
| Fire proxy bbox (r .34, y 0..0.95) | NDC `x[-.169,-.078] y[-.332,-.062]` → norm `x[.415,.461] y[.531,.666]` | NDC `x[-.204,+.077] y[-.999,-.210]` → norm `x[.398,.539] y[.605,.999]` |
| Fire–hero horizontal delta | `.089 W` | **`.129 W`** (`t=6`: `.1259 W`; ≤ `.16 W`) |
| ARCH LEFT `mat1` (item20) | NDC `x[-.483,+.051] y[+.406,+1.201]` (crown cropped) | NDC `x[-1.274,-.230] y[-.564,+.641]` → norm `x[-.137,.385] y[.180,.782]` |
| ARCH MAIN `mat1` (item40) | NDC `x[-.257,+.292] y[+.358,+1.120]` (crown cropped) | NDC `x[-.726,+.154] y[-.510,+.522]` → norm `x[.137,.577] y[.239,.755]` |
| ARCH RIGHT `mat1` (item30) | NDC `x[+.114,+.671] y[+.287,+1.187]` (crown cropped) | NDC `x[-.154,+.595] y[-.491,+.455]` → norm `x[.423,.798] y[.273,.745]` |
| Dark lintel `mat2` tops (21/41/31) | NDC `y1 = 1.353 / 1.230 / 1.339` (all cropped) | NDC `y1 = +.901 / +.723 / +.596` → norm `y0 = .050 / .139 / .202` (crowns in upper half) |
| Snow trees 162/163 (left) | norm `x[.207,.294] y[-.011,.290]` | norm `x[-.271,-.044] y[.268,.775]` (partial perimeter edge) |
| Snow trees 164/165 (right) | norm `x[.807,.936] y[.028,.394]` | norm `x[.778,.917] y[.354,.770]` (right perimeter, in frame) |
| Snow trees 166/167 (left) | norm `x[.323,.413] y[-.065,.236]` | norm `x[.028,.177] y[.346,.769]` (left perimeter, in frame) |

Ref1 target: hero `x[.553,.657] y[.428,.903]` (47.5% H); fire ~`(.47,.72)`; dx ≤ `.16 W`; two massive arches with crowns visible in upper half. All three arch openings/crowns are inside frame (`w15-camera.md` §2: LEFT opening `x[.064,.264]`, MAIN `x[.287,.459]`, RIGHT `x[.527,.675]` at `y≈.61`), no column crosses hero or fire, and bark/snow trees remain in the perimeter.

Ridge 768×432 (`w15-camera.md` §3, unchanged by the companion/rope hiding since ridge companion + rope stay active): hero **18.59% H** (`x[.4700,.5138] y[.4051,.5910]`), companion **20.38% H** (`x[.5216,.5718] y[.4540,.6578]`), union **25.27% H**; crest line `(.316,.358) → (.790,.939)` with teal ice/abyss on lower-right. No further ridge adjustment needed.

**Constant adjustment for companion/rope hiding:** none — the validated camera constants are unaffected because the courtyard hero/fire/arch projections are unchanged; the only consequence is that the previously visible companion + yellow rope no longer appear in the courtyard (matching Ref1).

## 3. Bark material tint lift (mat 5 `kMatWood` / mat 6 `kMatWoodDark`)

`native/src/game/world.cpp:96-105`: albedoTint changed from `L(0.45f,0.38f,0.30f)` / `L(0.30f,0.25f,0.20f)` (linear `.1725,.119,.071` / `.0703,.0476,.029`) to **raw linear** `{0.28f,0.24f,0.20f}` / `{0.20f,0.17f,0.14f}` — a 1.6–2.8× / 2.8–4.8× linear lift so snow-tree trunks/boughs read in moonlight. Note: the brief's example `L(.28,.24,.20)` would have *darkened* the existing `L(.45,.38,.30)` by ~2.8× (because `L()` is sRGB→linear), so the suggested numbers were applied as raw linear multipliers, consistent with mats 0–4 and with the "lift ~1.5–2×" intent. PBR bindings `materials[5].normal = woodNormalTex`, `materials[5].rough = woodRoughTex`, `hasMap/hasNormal/hasRough = true`, `normalScale = 0.8f`, and `materials[6] = materials[5]` inheritance are all intact; `woodHeightTex` upload/release intact. Rope mat 22 tint and sag left unchanged (ridge rope exactly as-is).

## 4. Courtyard companion/rope guards (exact)

All guards are `ridgeMode`-gated; ridge companion + slack dark rope behave exactly as before:

| Lines (`world.cpp`) | Guard |
|---|---|
| 428–454 | `advance`: companion follow block now `if(ridgeMode){ ... }` only — removed the `else` courtyard idle-turn toward hero. |
| 573–590 | `drawLampCones`: companion volumetric cone wrapped in `if(ridgeMode){ ... }`. |
| 734–739 | `drawRope`: early exit `if(!ridgeMode) return;` before any segment generation (no rope in courtyard). |
| 803–811 | `stepAndDraw` headlamp spots: companion `spots[1]` setup wrapped in `if(ridgeMode){ ... }`, `lights.spotCount = 2` on ridge else `1`. `spot[0]` warm hero headlamp (`{1,.80,.50}`, 7.5) unchanged. |
| 867–869 | Fire shadow pass: companion `drawDepth` caster loop wrapped in `if(ridgeMode)`. |
| 898–900 | Moon shadow pass: companion `drawDepth` caster loop wrapped in `if(ridgeMode)`. |
| 970–975 | Main pass: companion `drawSolid` loop wrapped in `if(ridgeMode)`. |

`cm = poseFigure(companionFigure, ...)` at `world.cpp:840-843` is still computed (cheap, no draw), shared with shadow pass loops that are now ridge-gated.

## 5. Verification

Compile-check (`-I native/src` — merged master already carries the v15 `renderer.hpp` and `procedural_textures.hpp`, so `/tmp/opencode/w15_overlay` is stale and must NOT be used):

```
cd /tmp/opencode/wt/w12-world
g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter \
  -I native/src -c native/src/game/world.cpp -o /tmp/opencode/w15_world_cam.o
```
Exit 0; `/tmp/opencode/w15_world_cam.o` written. Only the 2 pre-existing `-Wmisleading-indentation` warnings in untouched `native/src/core/image.hpp:23,26`. No `make`, no game run, no image reads.
