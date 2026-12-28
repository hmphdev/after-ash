# w12-figure — Ref1 heroine silhouette pass (round 12)

## Starting version
Worktree `w12-figure` was branched at `47deb48 baseline: After Ash native engine v11`, whose
`native/src/scene/figure.cpp` had the **v11 committed** three-segment tapered scarf tail
(`PE(makeBox(.09,.02,.2829), {.146,-.0707,.0659}, {.4238,1.0121,0})` etc.). Per instructions I
synced ONLY `figure.cpp` from `/root/After-Ash/native/src/scene/figure.cpp` before editing
(md5 `d3a976aa371dce3313d78662e33b7af2`), i.e. the **v11 06:12 working pass** that restored the
two-end back+right streaming scarf (`PE(.09,.02,.211) {.0811,-.0897,.0828} {.7078,.5308,0}`, etc.)
with v11 face/scarf/hair locks already present. All edits build on that synced v11 pass.
`native/src/scene/figure.hpp` was NOT changed.

## Files changed + exact line ranges
Only `/tmp/opencode/wt/w12-figure/native/src/scene/figure.cpp` (53 insertions, 22 deletions):
- Lines 85–96: belt comment + forward-left pouch w/ flap merged into `belt`.
- Lines 119–133: new `cloak` part (dark cloth, `torsoPiv`) + rationale comment.
- Lines 170–175: hair comment documenting v12 strand locks.
- Lines 197–199: 3 thin dark hair strand locks merged into `hair`.
- Lines 222–237: shifted context only (scarf tail unchanged; v11 scarf geometry untouched).
- Lines 294–298: dark-leather boot cuff torus + front strap tab merged into `bootMesh` (`bootL`/`bootR`).

## Old → new table
| Metric / element | Old (synced v11) | New (v12) |
|---|---|---|
| Parts (withSword / withoutSword) | 24 / 21 | **25 / 22** (+1 `cloak`) |
| Height / sole | 1.7281 / 0.0000 | 1.7281 / 0.0000 |
| Belt | torus tube r=.020, 2 side hip pouches, brass `buckle` | tube r=.022 + 2 side pouches + forward-left pouch `.058x.078x.046` @ `(-.105,-.005,-.082)` & flap `.062x.018x.050` @ `(-.105,+.034,-.086)`; `belt` verts 167→215, `leatherMat` |
| Cloak | absent | 1 part `cloak`, `darkMat`(11), `torsoPiv`: shoulder yoke `.39x.055x.18` @ `(0,.43,.13)`; upper fall `.38x.24x.026` @ `(0,.30,.29)` Rx `-.55`; lower fall `.46x.78x.024` @ `(0,-.19,.37)` Rx `-.05` (closed slabs, 72 verts) |
| Hair locks | 20 primitives (918 verts) | +3 thin locks (990 verts): L/R `.018x.24x.022` @ `(+/-.079,-.085,-.070)` Rx `+.06`, Rz `+/-.08`; R jaw wisp `.016x.16x.018` @ `(.078,-.145,-.080)` Rx `+.08`, Rz `-.09` |
| Boot cuffs | shaft only (366 verts/boot) | +torus `R=.054,r=.012` @ `(0,-.048,0)` + front strap `.022x.042x.012` @ `(0,-.066,-.054)` (495 verts/boot, `bootMat` dark leather) |
| Scarf tail | v11 two-end ribbon | **unchanged** (v11 already met left-stream + dy) |
| Pivots / mats / hood / nose / sword | unchanged | unchanged |

## No-GL harness (real `geometry.cpp`, `/tmp/opencode/w12_figure_harness.cpp`)
- `counts: withSword=25 withoutSword=22` (expected +1 cloak part).
- `height: sole=0.0000 top=1.7281 height=1.7281` (spec 1.70–1.74, sole 0.0000).
- Dense hair triangle grid (13×13 barycentric over all 330 hair tris) + all merged verts:
  `VIOLATIONS eye115=0 eye112legacy=0 central=0` (both eye-zone definitions and central lower face).
- Scarf lowest real mesh vertex local `(+0.1928,-0.3584,-0.2023)`, dy `-0.3584`:
  - courtyard yaw 2.85 / az .22 / el .55: `screenRight=-0.2672` (<0, streams LEFT), `screenUp=-0.3485`, `dy=-0.3584`, angle 37.5° from vertical.
  - ridge yaw 1.06 / az .62 / el .64: `dy=-0.3584` (<=-0.28), `screenRight=+0.0882`, `screenUp=-0.1291`, angle 34.3° from vertical (near-vertical in world drop; ridge camera sees the sweep from the opposite side).
- Cloak bbox (figure space): `y[0.3999, 1.4375] z[+0.0400, +0.4015] x[-0.2300, +0.2300] mat=dark cloth`, sole clearance `0.3999` (no feet/ground intersection); shoulder width .39 → hem .46 (slight outward taper), draped behind the pack (`pack` rear z+.256).
- Front-low occlusion check (courtyard yaw 2.85, az .22, el .55, 0.02 screen-cell depth test over all cloak vs head+hair vertices): `overlapsCloser=0` (cloakMinDep 9.720 > faceHairMaxDep 9.953 in overlapping cells — cloak never occludes face/hair).
- Determinism: two independent `buildFigure` calls → `IDENTICAL` (positions, indices, names, mats, pivots).

## Compile result
`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -c src/scene/figure.cpp -o /tmp/opencode/w12_figure.o` → exit 0, **zero warnings**, object `/tmp/opencode/w12_figure.o` (78048 bytes). Harness linked with real `src/render/geometry.cpp` → `/tmp/opencode/w12_figure_harness`, exit 0.

## Contract changes other agents must know
- `buildFigure` now returns **25 parts with sword / 22 without** (was 24/21). New part is named `cloak`, material `darkMat` (11 hero / 11 companion), pivot `torsoPiv` `(0,.98,0)`, static in figure space (no new named animation pivot; `poseFigure` maps it via the default `base * T(pivot)` branch). `figure.hpp` interface unchanged. Any agent asserting fixed part counts must update to 25/22.
- Cloak uses `darkMat`, which is single-sided in `world.cpp` (mat 11 has no `doubleSide`); all cloak primitives are closed boxes so no double-sided material change is needed.
- Belt/cuffs/hair additions are merged into existing parts; no extra GPU mesh uploads beyond one cloak mesh.

## Risks / deferred
- Both hero and companion get the cloak (single `buildFigure`); companion's ochre coat + dark cloak matches the dark ridge silhouette in Ref2/Ref3, but if a lighter companion cloak is desired a separate material argument would be needed (out of scope).
- Cloak hem at figure y ~0.40, z ~0.39 sits behind the pack; on steep ridge slopes a strong walk lean could bring the hem near the snow surface — not verifiable without the GL/game run (agent did not run `make` or the game).
- Ridge scarf screen angle remains 34.3° from vertical (v11 baseline; dy satisfies <=-.28). Changing it would require re-tuning the v11 courtyard left-stream compromise; deliberately left untouched.
