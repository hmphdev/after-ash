# w14-figure — hero detail / silhouette pass (round 14)

Worktree `/tmp/opencode/wt/w12-figure`, branch `w12-figure`, merged master
`502f499` (v13 checkpoint) first so this pass starts from the exact v13 figure.
Owned files: `native/src/scene/figure.hpp` + `native/src/scene/figure.cpp`.
Only `figure.cpp` changed (99 insertions, 36 deletions); `figure.hpp` is
byte-identical (no interface/ABI change, all existing pivots and material IDs
preserved, hood/nose untouched). Compile-check target:
`/tmp/opencode/w14_figure.o`; no `make`, no GL/game run.

Reviewed refs/frames: `refs/ref1.jpg`, `ref2.jpg`, `v13_court.jpg`,
`ridge_lamp_walk13.jpg`.

## Diagnosis

At v13 courtyard scale (360x720, hero ~19-20% frame height) the hero's torso
reads as a flat mid-tone slab: a depth-buffered visible-material tally in the
torso ROI (courtyard yaw 2.85, az .22, el .55, dist 10.2, fovY 47 deg) gives
**91.0% `coatMat`, 1.9% `darkMat`, 5.4% `leatherMat`, 1.7% `brassMat`** —
almost no dark cloth in front view because the only torso `darkMat` part was
the back `cloak` (hidden behind the coat from the front). Ref1's heroine has a
dark charcoal jacket/vest with a dark waist belt, red scarf, pale face and
dark hair, with layered luminance bands across the chest and waist. Since the
cloth tints live in read-only `world.cpp`, all contrast work is done by
expanding the existing `darkMat` (mat 11) distribution inside `figure.cpp`.

## Files changed + exact line ranges (`native/src/scene/figure.cpp`)

| Lines | Change |
|---|---|
| 85-97 | `belt` moved from `leatherMat` (14) to `darkMat` (11): same elliptical torus tube r=.022 + two dark hip keeper straps `.042x.15x.018` @ `(+/-.088,-.012,-.098)` Ry `+/-.22`; `belt` 240 -> 216 faces. |
| 99-106 | New `pouches` part (`leatherMat`, `torsoPiv`): the 4 original leather hip/forward-left pouch + flap boxes split out of `belt` so the warm mid-tone band survives above/beside the dark waistband. |
| 108-131 | `buckle` unchanged; new `vest` part (`darkMat`, `torsoPiv`, 108 faces): two front chest panels `.082x.32x.028` @ `(+/-.072,.255,-.108)` Ry `+/-.14`, two angled lapels `.048x.18x.020` @ `(+/-.050,.335,-.118)` Ry `+/-.26` Rz `-/+.10`, shoulder mantle yoke `.37x.075x.20` @ `(0,.405,-.015)`, two front shoulder tabs `.095x.13x.030` @ `(+/-.115,.325,-.085)` Ry `+/-.32`, two lower waist panels `.072x.14x.026` @ `(+/-.070,.105,-.092)` Ry `+/-.14`. `coatMat` stays visible as the central placket, side seams, sleeves and skirt. |
| 146-169 | `cloak` (`darkMat`, `torsoPiv`): lower fall split into two V-folded panels `.23x.78x.024` @ `(+/-.115,-.19,.40)` Rx `-.05` Rz `-/+.06` plus two inner lining strips `.055x.72x.018` @ `(+/-.20,-.17,.365)` Rx `-.05` Rz `-/+.06`; shoulder yoke + upper fall unchanged. 36 -> 72 faces; bbox `x[-.253,.253] y[.394,1.438] z[.040,.431]`. |
| 236-257 | New `faceDetail` part (`darkMat`, `headPiv`, 72 faces): two tilted brow shadow wedges `.046x.012x.008` @ `(+/-.026,.126,-.096)` Rz `-/+.10` (lowest edge head-local y >= +.1177 > eye zone top +.115), two nose-side shadow wedges `.012x.045x.010` @ `(+/-.069,.095,-.075)` Ry `+/-.10`, and two thin sideburn locks `.014x.125x.016` @ `(+/-.076,.040,-.078)` Ry `+/-.10` Rz `+/-.05` (inner |x| >= .0625 > eye zone .060 and central lower face .058). |
| 267-284 | `scarfTail` widths widened 1.25x `.09/.075/.055 -> .11/.09/.068`; positions/rotations unchanged except box 0 x `.0811 -> .0711` (-1 cm toward the neck wrap) to close the widened neck joint gap. |
| 299-314 | New `cuffL`/`cuffR` (`darkMat`, pivots `elbLP`/`elbRP`): flared wrist torus `R=.040 r=.011` @ `(0,-.205,0)` + dark gauntlet sleeve cylinder `.041/.038 x .095` @ `(0,-.215,0)` (192 faces each). |
| 318-337 | Sword: `swordBlade` longer/thinner `.042x.52x.018 -> .032x.58x.014` @ `(0,-.64,-.055)` Rx `.18`, cone tip `.030x.10 -> .022x.11` @ `(0,-.979,-.117)`; new `swordGuard` (`darkMat`, `elbRP`, 36 faces): dark crossbar `.17x.022x.030` @ `(0,-.342,-.022)` Rx `.10` + two quillon caps `.022x.048x.022` @ `(+/-.080,-.342,-.022)` Rx `.10`, sitting just below the existing brass guard so a brass sliver still glints. |
| 411-419 | `poseFigure` name dispatch extended: `cuffL -> elbowLMat`, `cuffR -> elbowRMat`, `swordGuard -> elbowRMat`; a non-rest pose probe confirms matrix equality with the parent elbow frames. |

## Old -> new table (no-GL harness, real `geometry.cpp`)

| Metric | v13 (master 502f499) | v14 |
|---|---:|---:|
| Parts (withSword / withoutSword) | 25 / 22 | **31 / 27** (+6: `pouches`, `vest`, `faceDetail`, `cuffL`, `cuffR`, `swordGuard`) |
| `darkMat` parts | **5** (`cloak`, `legL`, `legR`, `kneeL`, `kneeR`) | **11** (+`belt`, `vest`, `faceDetail`, `cuffL`, `cuffR`, `swordGuard`) |
| `darkMat` faces / total faces | **660 / 6060** (10.9%) | **1512 / 6720** (22.5%) |
| Torso-region face share `darkMat` (figure y .68..1.46) | 2.5% (30 dark faces) | **45.4%** (800 dark / 744 coat / 220 other) |
| **Visible** torso ROI material mix (courtyard yaw 2.85, 2x SS depth buffer) | dark **1.9%**, coat 91.0%, leather 5.4%, brass 1.7% | dark **45.8%**, coat 49.8%, leather 2.9%, brass 1.5% (>=4 distinct bands) |
| Height / sole | 1.7281 / 0.0000 | **1.7281 / 0.0000** (spec 1.70-1.74, sole 0.0000) |
| Dense face zone (13x13 barycentric over hair + `faceDetail` + all merged verts, proud of head ellipsoid) | samples 105570, proud 3448, `eye115=0 eye112legacy=0 central=0` | samples **113274**, proud 9511, **`eye115=0 eye112legacy=0 central=0`** |
| Scarf lowest local vertex / dy | `(.2472,-.3584,-.2101)` / `-.3584` | `(.2537,-.3584,-.2110)` / **`-0.3584`** (<= -.30) |
| Scarf courtyard yaw 2.85 (az .22, el .55) | `screenRight=-.3184`, `screenUp=-.3381`, 43.3 deg down-left | **`screenRight=-0.3245`** (< -.20), `screenUp=-0.3368`, 43.9 deg down-left |
| Scarf ridge yaw 1.06 (az .62, el .64) | `screenRight=+.1342`, `screenUp=-.1110`, 50.4 deg | `screenRight=+.1396`, `screenUp=-.1090`, 52.0 deg |
| Scarf joint corner gaps | joint0 .00009, joint1 .00047 | **joint0 .00439, joint1 .00616** (both <= .01) |
| Scarf visible width at 360px | box1 screen bbox 18.42x19.56px; total perp extent 24.63px; v13_court red runs 9-12px | box1 screen bbox **18.88x20.06px**; total perp extent **26.49px**; box0 cross-section 9.43px; expected red run ~11-15px (>=8px) |
| Sword blade screen bbox at 360px | 10.65 x 47.33px | **10.55 x 52.20px** (+10.3% length, -24% width, -22% depth) |
| Sword crossguard screen bbox at 360px | brass only 10.64 x 14.20px | new dark crossguard **13.93 x 7.83px** + brass 10.64 x 14.20px |
| Cloak vs head/hair occlusion (0.02 screen-cell depth test) | overlapCells=2, closerCloak=0 | **overlapCells=2, closerCloak=0** |
| Determinism (two independent `buildFigure`) | IDENTICAL | **IDENTICAL** (positions, indices, names, mats, pivots) |

## Compile result

`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/figure.cpp -o /tmp/opencode/w14_figure.o` -> **exit 0, zero warnings**, 95760 bytes.
No-GL harness `/tmp/opencode/w14_figure_harness.cpp` linked with real
`native/src/scene/figure.cpp` + `native/src/render/geometry.cpp` ->
`/tmp/opencode/w14_figure_harness`, exit 0, zero warnings in owned files.

## Contract changes other agents must know

- `buildFigure` now returns **31 parts with sword / 27 without** (v13: 25/22).
  Six new parts: `pouches` (`leatherMat`), `vest` (`darkMat`), `faceDetail`
  (`darkMat`), `cuffL`/`cuffR` (`darkMat`), `swordGuard` (`darkMat`, sword-only).
- `belt` material changed `leatherMat (14) -> darkMat (11)`; its 4 leather
  pouch boxes moved to the new `pouches` part (`leatherMat`). All other
  existing part materials unchanged (hood `coatMat`, nose `skinMat`).
- `figure.hpp` unchanged; all existing pivots unchanged; new parts use existing
  pivots (`torsoPiv`, `headPiv`, `elbLP`, `elbRP`).
- `poseFigure` now maps the three new named parts (`cuffL`, `cuffR`,
  `swordGuard`) to the existing elbow matrices; no new pivot fields or
  animation channels.

## Risks / deferred

- `darkMat` (mat 11) is single-sided in `world.cpp`; all new dark primitives
  are closed boxes/cylinders/tori, so no double-sided material change needed.
- Scarf box 1 is twisted near edge-on at courtyard yaw 2.85 (cross-sectional
  projection 4.12px for that single box), but the combined wrap + two tail
  ends still give an 18.88px streaming-segment bbox and 26.49px full ribbon
  spread, and the live v13 red run was already 9-12px; the 1.25x width bump
  should put the visible red band at ~11-15px. Not verifiable without a GL run.
- Overall hero height stays 1.7281m; the courtyard frame-height gap (~19% vs
  ref1 47.5%) is a camera/scale decision owned by the coordinator, not this
  pass. At larger scale the new vest/brow/belt/crossguard detail becomes
  progressively more legible.
- The cloak V-fold is still `darkMat` (same cloth tint as before); the extra
  facets add normal variation to break up the flat-slab read, but lighting
  under the courtyard fire cannot be validated without a render.
