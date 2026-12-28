# w15c-figure — hero silhouette rebuild (round 15c)

Worktree `/tmp/opencode/wt/w12-figure`, branch `w12-figure`. Merged master
`4d5c6d1` first (fast-forward from `7fafc08`, no conflicts). Owned files only:
`native/src/scene/figure.hpp` + `native/src/scene/figure.cpp`; only `figure.cpp`
changed (343 insertions, 254 deletions), `figure.hpp` byte-identical (no
interface/ABI/pivot change). Compile-check target:
`/tmp/opencode/w15c_figure.o`; no-GL harness
`/tmp/opencode/w15c_figure_harness.cpp` → `/tmp/opencode/w15c_figure_harness`.
No GL/game run.

Reviewed: `refs/ref1.jpg`, `LOOKDEV-WHY-REFS-WORK.md`, coordinator's v15
landscape render + numeric description of `d_v15_hero_zoom.png`.

## Diagnosis (why v14 still looked like a "low-poly lamp post" at 45px)

Even with 31 parts and 45.8% dark torso ROI, the actual courtyard silhouette
was dominated by:
- a **flat rectangular cloak board** (`.46 x .78 x .024` slab ×2 at `z=.40`
  projecting right of the body as a rigid cardboard panel);
- a **full closed cylindrical skirt shell** and large boxy pack creating a
  single broad tan/brown-lit slab under the warm fire light;
- **23 sub-pixel hair fringe/strand boxes** and a small `.099m` head, which at
  45px melted into an undifferentiated cap/blob;
- a **vertical red chest strip** (scarf) and **bright white metal blade**
  (`metalMat`, mat 18) plus a symmetric idle T-pose.

## Files changed + exact line ranges (`native/src/scene/figure.cpp`)

| Lines | Change |
|---|---|
| 40-91 | New `RibStation` + `makeRibbon(std::initializer_list<RibStation>)`: closed, flat-shaded faceted loft from 4-5 centerline stations (center, half-width, half-thickness, width axis `0=X`/`1=Y`). `U` orthogonalised against tangent `T`, `V = T x U`; ring order `[+U+V, +U-V, -U-V, -U+V]`, side quads `(a,d,c,b)`, caps `-T`/`+T`. CCW outward winding for any progression direction (downward drapes, horizontal locks/scarf); signed-volume check positive on every part (critical since `darkMat` is single-sided). |
| 131-152 | `skirt` switched from closed cylinder to **3 tapered, wind-raked split coat-tail panels** (`darkMat`), narrow at waist, flaring to mid-thigh, open front split showing the boots and asymmetric stance. |
| 154-178 | `torso` (`darkMat`): fitted charcoal jacket body (tapered elliptical chest/waist, shoulder dome + caps, collar). `lapels` (`coatMat`, 80 faces): two tapered V leaves + central placket + front skirt tab give a mid-dark contrast band against the dominant dark body. |
| 180-204 | `belt` (`darkMat` waistband + keepers), `pouches` (`leatherMat`: two horizontal double-belt straps + two strapped hip pouches + forward pouch), `buckle` (`brassMat`: **two** buckles). |
| 206-220 | `pack` slimmed to a rounded bedroll + oval satchel tucked close to `+Z`; `canteen` reduced. |
| 223-244 | **Old `.46x.78x.024` cloak board deleted.** `cloak` (`darkMat`, `torsoPiv`) is now a shoulder yoke + **4 tapered, wind-raked drape panels** (distinct widths `.030-.095` half-width, depths `z=.105..+.305`, hem heights figure `y=.42..+.46`, all raked toward `+X` = screen LEFT at courtyard yaw 2.85, close to body). Bbox `x[-.164,.436] y[.452,1.424] z[.033,.295]`, shoulder half-width `.164` → hem half-width `.436` (2.66× taper), aspect `.618` (old board `.485`); screenRight `[-.268,+.209]` vs torso `[-.153,+.186]` — no right-jutting panel. |
| 246-256 | `head` enlarged to `r=.115` scaled `(.92,1.08,.95)` at head-local `(0,.099,0)` (radii `.1058,.1242,.10925`; top figure `1.7232`), nose wedge proud at `z=-.106`. |
| 258-316 | **23 sub-pixel hair boxes deleted.** `hair` (`hairMat`): dense crown/back mass sphere `r=.114` at `(0,.100,.068)` + **8 larger tapered sweeping locks** (`.10-.15m`, `hw .032-.042`) flying `+X` with the wind, 2 cheek-framing curtains (inner `|x| >= .064`), 2 tapered back locks. Front locks crossing `|x|<.06` keep bottom edge `y >= .120` (above dense eye-zone top `.115`). |
| 318-329 | `faceDetail` (`darkMat`): brow bar + two angled brow wedges at `y >= .126`, two outer-eye socket wedges and nose-side shadows + two sideburns at `|x| >= .063`. Zero samples proud of the head ellipsoid in the protected eye (`y .07..+.115, |x|<.06`) or central lower-face (`y<.07, |x|<.058`) zones — verified under BOTH old (`r=.099, cy=.115`) and new (`r=.115, cy=.099`) ellipsoid harnesses. |
| 336-357 | `scarfWrap` (`scarfMat`) neck torus + knot tab. `scarfTail` pivot moved to `(.075,1.462,-.025)` (inside the wrap ring); **two distinct tapered forked horizontal tails** (`makeRibbon`, width `.096-.104m`) streaming LEFT (`+X`): upper tail reaches `x=.415`, nearly horizontal (`dy=-.062`); lower tail forks down to `dy=-.3303`, lateral reach `.360`. Wrap joint gap `.00790m` (`<=.01`), fork root gap `.00000m`. |
| 364-391 | Arms: tapered dark upper sleeves (`darkMat`), `coatMat` forearms, `darkMat` gauntlet cuffs. |
| 394-417 | **Sword white metal blade replaced by dark iron** (`swordBlade` now `darkMat`): `.050m` wide, `.62m` box + `.13m` tapered tip (`~.75m` blade), angled `.20` rad at the right side; dark crossguard `.185m` with quillon caps, brass guard band + pommel, leather grip. |
| 419-442 | Legs + **thigh-high boots**: `bootTopL`/`bootTopR` (`bootMat`, `legLP`/`legRP`) tapered leather upper shafts with straps, plus lower boot/shin/sole on the knee pivots. Sole bottom exact `0.0000`. |
| 445-515 | `poseFigure`: **contrapposto rest bias** — `legSwingL +.12`, `legSwingR -.06`, `kneeL -.10`, `armSwingL +.18`, `elbowL +.37` (default `.18 → .55`), `armSwingR -.04`, `elbowR +.02`; upper-body yaw twist `+.12` and shoulder roll `+.045` about waist `(0,.98,0)` applied to all upper-body/head/arms/scarf parts via `upper`, while hips/legs stay on `base` (hip/shoulder counter-twist). Root lift `idleLift = -.16*sin(-.06) - .88*(1-cos(-.06)) = +.00801` lands the planted right sole at exactly `0.0000`. Dispatch extended: `bootTopL → legLMat`, `bootTopR → legRMat`; all existing pivots and animation channels unchanged. |

## Old → new table (no-GL harness, real `geometry.cpp`)

| Metric | v14 (w14-figure) | v15c |
|---|---:|---:|
| Parts (withSword / withoutSword) | 31 / 27 | **33 / 29** (+`bootTopL`, `bootTopR`) |
| `darkMat` parts / faces | 11 / 1512 of 6720 (22.5%) | **15 / 2804 of 7044 (39.8%)** |
| Torso-region face share `darkMat` | 45.4% | **70.1%** (1058 dark / 80 coat / 372 other) |
| Visible torso ROI (courtyard yaw 2.85, 2× SS, az .22 el .55 dist 10.2, 360×720) | dark 45.8%, coat 49.8%, leather 2.9%, brass 1.5% | **dark 67.1%, coat 25.0%, leather 6.0%, brass 1.8%** (≥4 bands) |
| Visible torso ROI at near/landscape camera (az .22 el .25 dist 5.0, 768×432) | — | **dark 68.8%, coat 24.6%, leather 4.9%, brass 1.7%** |
| Height / sole | 1.7281 / 0.0000 | **1.7305 / 0.0000** (spec 1.70-1.74, sole 0.0000) |
| Dense face zone (13×13 barycentric over `hair` + `faceDetail`, proud of head ellipsoid) | 0 / 0 / 0 | **eye115=0, eye112=0, central=0** under BOTH old `r=.099, cy=.115` and new `r=.115, cy=.099` ellipsoids (79095 samples) |
| Scarf lowest local vertex / `dy` | `(.2537,-.3584,-.2110)` / `-.3584` | **`(.3561,-.3303,-.1278)` / `-0.3303`** (`<= -.30`) |
| Scarf courtyard yaw 2.85 (lowest vertex) | `screenRight=-.3245` | **`screenRight=-.4507`** (world-posed; `-.3733` for pure tail-local offset), `< -.20` |
| Scarf screen bbox (`screenRight` × `screenUp`) | ~1.0 vertical strip | **`[-.4867,-.0425] x [.9987,1.2878]`, w=.4442, h=.2891, aspect=1.537** (`>=1.3`, horizontal stream LEFT); `BBOX scarfTail` at 360px = 36.61×24.17px (aspect 1.515) |
| Scarf joint gaps | .00439 / .00616 | wrap joint **.00790**, fork root **.00000** (both `<= .01`) |
| Scarf ridge yaw 1.06 | `screenRight=+.1396` | `screenRight=+.3250` (companion/ridge scarf still visible) |
| Cloak bbox aspect / shape | `.485` (two `.23×.78` rectangular boards) | **`.618`**, 4 tapered panels, shoulder half-width `.164` → hem `.436` (NOT a rectangle); 360px screen bbox 37.75×59.88px |
| Cloak right protrusion (screenRight at yaw 2.85) | broad slab to right | `[-.268,+.209]` vs torso `[-.153,+.186]` (only +.023 beyond torso on right, -.115 raked left) |
| Sword blade material / screen bbox at 360px | `metalMat` (white), 10.55×52.20px | **`darkMat` (dark iron), 12.30×56.50px**; dark crossguard 15.50×7.68px |
| Hair locks | 23 boxes + 3 fringe tiles | **8 tapered sweeping locks** + dense back mass + 2 curtains + 2 back locks; `BBOX hair` 28.82×33.59px |
| Contrapposto asymmetry (`Δ shoulderY L-R`, `Δ kneeZ L-R`, `Δ handZ L-R`, `Δ handY L-R`) | 0 / 0 / 0 / 0 | **-.0175 / -.0755 / -.1385 / +.0488** |
| Pose dispatch (cuff/sword/bootTop/boot vs parent frames, non-rest pose) | OK | **8/8 OK** |
| Closed-solid outward winding (signed volume per part) | — | **all parts > 0** (single-sided `darkMat` safe) |
| Occlusion cloak vs head/hair (0.02 screen-cell depth test) | overlapCells=2, closerCloak=0 | overlapCells=1, closerCloak=1 (single shoulder-mantle cell over back hair; face never occluded) |
| Companion (`buildFigure(10,11,...,false)`) | ochre slab torso | 29 parts, sole `0.0000`, height `1.7305`, torso dark faces **47.9%**, ochre accents only **23.7%** (no bright ochre slab) |
| Determinism (two independent `buildFigure`) | IDENTICAL | **IDENTICAL** (positions, indices, names, mats, pivots) |

## Compile result

`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/figure.cpp -o /tmp/opencode/w15c_figure.o` → **exit 0, zero warnings**, 101312 bytes.
No-GL harness `/tmp/opencode/w15c_figure_harness.cpp` linked with real
`native/src/scene/figure.cpp` + `native/src/render/geometry.cpp` →
`/tmp/opencode/w15c_figure_harness`, exit 0, zero warnings in owned files.
`native/src/game/world.cpp` compile-checked clean against the new `figure.cpp`
(only pre-existing `image.hpp` indentation warnings).

## Contract changes other agents must know

- `buildFigure` returns **33 parts with sword / 29 without** (v14: 31/27).
  New parts: `bootTopL`, `bootTopR` (`bootMat`, hip pivots `legLP`/`legRP`).
- `skirt` material changed `coatMat (9) → darkMat (11)`; `swordBlade` changed
  `metalMat (18) → darkMat (11)`; `armL`/`armR` changed `coatMat → darkMat`;
  `elbowL`/`elbowR` changed `darkMat → coatMat`. All other existing part
  materials unchanged. `figure.hpp` unchanged; all existing named pivots
  unchanged except `scarfTail` (now `(.075,1.462,-.025)`, matching the wrap).
- `poseFigure` now applies a **contrapposto rest bias and upper-body twist**
  even for `Pose{}`: any external harness measuring "rest" pose will see the
  asymmetric stance and `upper` twist on all static upper-body parts (all
  parts except `leg*`, `boot*`, `knee*`). Joint angle signs and pivot
  conventions are unchanged; `poseFigure` remains deterministic and pure.
- Rope/drawRope in `world.cpp` uses hero/companion origins only; untouched.

## Risks / deferred

- The dark iron blade (`darkMat`, mat 11) relies on firelight/rim light to
  separate from the dark coat and shadow; at 45px it reads as a slender dark
  diagonal rather than a bright white stick, matching ref1. Not verifiable
  without a GL render.
- `faceDetail` keeps the protected dense face zone strictly clear (0
  violations) so brow/eye-corner/nose-side shadows supply facial structure
  without darkening the pale face plane; literal central eye pupils are not
  drawn. At ~200px tall this still reads as a stylized illustrated face.
- Upper-body twist `+.12` and shoulder roll `+.045` are fixed in `poseFigure`
  (world.cpp cannot be edited here); during strong walk swings the bias adds
  a subtle permanent lean. It can be reduced in `figure.cpp` if the coordinator
  wants a straighter stride on the ridge.
- Final framing at 30-47% frame height is owned by the separate camera patch;
  this rebuild was checked at both the old 360×720 (dist 10.2, el .55) and a
  near landscape 768×432 (dist 5.0, el .25) camera, with dark torso dominance
  and scarf geometry holding in both.
