# w18-figure — Ref1 heroine fidelity pass (round 18)

Worktree `/tmp/opencode/wt/w12-figure`, branch `w12-figure`. Merged master
`50ed833` first (fast-forward from `833ccf6`, no conflicts). Owned files only:
`native/src/scene/figure.hpp` + `native/src/scene/figure.cpp`; **only
`figure.cpp` changed** (+305 / −223 lines), `figure.hpp` byte-identical (no
interface/ABI/pivot change). Compile-check target `/tmp/opencode/w18_figure.o`;
world.cpp compile-check `/tmp/opencode/w18_world_check.o`; extended no-GL
harness `/tmp/opencode/w18_figure_harness.cpp` →
`/tmp/opencode/w18_figure_harness`; CPU raster preview
`/tmp/opencode/w18_preview.cpp`. No GL/game run.

## Diagnosis (from `ref1.jpg` vs `v17_hero_close.jpg` / `d_v17_hero_zoom.png`)

1. **Eyes / hair**: the v17 `forehead cap` sphere (bottom y=.136) plus 4
   near-horizontal bangs formed a flat brown shelf above the eyes, while a
   square `.011×.012` iris box inside a narrow sclera and heavy lashes read as
   two dark vertical slits. Two slate-blue `faceDetail` boxes at `x=±.070`
   looked like painted cheek bars rather than dark hair sideburns.
2. **Coat**: v17's fire-facing chest/abdomen was dominated by `darkMat` (mat11,
   linear albedo `L(.16,.18,.22) = (.018,.023,.035)`), which warm firelight
   (intensity ~7.2, color `(1,.48,.15)`) pushed to brown; only the thin V
   lapels used the ~2.7× darker `coatMat` (mat9, `(.0067,.0081,.0127)`).
3. **Silhouette**: 3 wide skirt panels (hem x ±.205, y≈.61) and 4 broad cloak
   drapes (hem x .436) merged into an A-line dress and hid the upper thighs.
4. **Scarf**: two `.10 m`-wide ribbon roots read as a red bowtie.
5. **Boots**: uniform warm-lit columns with no dark front seam or strap break.

## Changes (`native/src/scene/figure.cpp`)

| Area | v18 change |
|---|---|
| Fringe + crown (`hair`, mat13) | Raised parted/tilted crown cap (bottom y≥.174) so the **7 angled tapered bangs** alone define a diagonal, staggered fringe edge; one long pointed lock angles down across the +X (screen-left) cheek. All central samples stay above the brows/eyeBox. Hair + new `faceDetail` sideburns use mat13 (never wood/brown). |
| Eyes (`eyeWhites` 25, `faceDark` 26, new `eyeCatch` 25) | Sclera enlarged `.028×.018` → `.030×.020`; square iris box replaced by a rounded ellipsoid `.0068` scaled `(.88,.98,.42)`; upper lash thinned; brows rebuilt as 5-station softly arched rounded curves; **new `eyeCatch` part** adds a tiny white glint sphere on the upper-inner quadrant of each iris. |
| Sideburns (`faceDetail`) | Switched from mat11 (slate-blue cheek blocks) to mat13 tapered hair strands at `|x| >= .076`, continuous with the cheek curtains. |
| Cheeks (`head`) | Cheekbone planes softened (offset z −.064 → −.058, scale `1.35,.85,.65` → `1.15,.75,.55`). |
| Front tailoring | **New `frontVest`** (coatMat 9, near-black): tailored chest/abdomen panel with central zipper seam across y .392→−.040; **new `shoulderYoke`** (coatMat 9): sloped dark shoulder strips; `lapels` (darkMat 11) reframed as lighter slate V lapels around the near-black panel. Restrained `stitching`, narrower double belt straps, smaller pouches/rivets/buckles. |
| Skirt + cloak | `skirt` 3 panels narrowed ~45% and shortened to figure y≈.67–.68 (short split tails); `cloak` 4 thin wind-raked drapes ~40% narrower, kept behind/side (`z >= .048`), hem `.436` → `.329`, aspect `.618` → `.493`. |
| Scarf | `scarfWrap` gains a third tilted fold ring + tapered front fold (no boxy knot); `scarfTail` ribbons thinned ~40% (`hw .052→.031` root) with pointed tips; centerline/dy preserved. |
| Gloves + boots | Gloves gain wrist strap + knuckle guard and a separated third finger; boot shafts slimmed; **new `bootTopTrimL/R`, `bootTrimL/R`** (coatMat 9) add a near-black front seam + angled strap across each thigh-high boot, with brass buckles retained. Toe sphere restored to v17 `(0,-.43,-.135)` so sole stays `0.0000`. |
| Dispatch | New boot trim parts ride `legL/R` and `kneeL/R` frames; `eyeCatch` and head parts ride the unchanged head frame. `idleLift`, all pivots, contrapposto bias and pose convention unchanged. |

## Verification harness (exact v16 landscape courtyard camera)

`az=-.18, el=-.14, dist=3.6, fovY=46°, 768×432`,
`tgt=(-.3630,1.30,1.5375)`, hero `(0.55,0,0.5)`, `yaw=2.85`,
`poseFigure(..., Pose{})`. Same camera and projection as w17; extended with
`eyeCatch` visibility, hero-relative scarf screenRight, and closed-solid
signed volume.

### Before → after (v17 baseline → v18)

| Metric | Before (v17) | After (v18) |
|---|---:|---:|
| Parts (withSword / withoutSword) | 49 / 45 | **56 / 52** |
| Total faces | 9976 | 10928 |
| `darkMat` (11) parts / faces | 15 / 2792 | 14 / 2720 |
| TORSO darkFaceShare / darkAreaXY share (y .68–.46) | 47.2% / 81.5% | **49.1% / 74.6%** |
| **Visible torso ROI** (2× SS, 13201 cloth px): `darkMat` 11 | 70.6% | **71.3%** (≥65%) |
| Visible torso ROI: `coatMat` 9 (2.7× darker than 11) | 19.6% | **21.1%** |
| Visible torso ROI: combined dark charcoal (9+11) | 90.2% | **92.4%** |
| Visible torso ROI: leather / brass | 8.5% / 1.3% | **6.6% / 1.0%** |
| Height: sole / top / height | −0.0000 / 1.7234 / 1.7234 | **−0.0000 / 1.7341 / 1.7341** |
| `ZONE HAIR_ONLY` eyeBox / central proud samples | 0 / 0 | **0 / 0** |
| `ZONE ALL_FACE_ZONES` proud samples | 45970 | 69607 |
| `OCCLUSION` eyePx / hairVsEye | 459 / **0** | 482 / **0** |
| Visible eyeWhite / eyeIris subpixels (4× SS) | 118 / 283 | **195 / 231** |
| Visible catchlight subpixels (new `eyeCatch`) | — | **8** (L 0.58×0.60 px, R 0.58×0.60 px each) |
| `eyeWhites` L / R bbox (px) | 3.20×2.29 / 3.43×2.53 | **3.37×2.45 / 3.62×2.72** |
| `iris` L / R bbox (px) | 3.31×2.16 / 3.59×2.04 | **3.29×1.93 / 3.39×1.93** (round) |
| `upperLash` L / R bbox (px) | 4.26×0.89 / 4.61×1.21 | **4.51×0.67 / 4.89×1.00** |
| `brow` L / R bbox (px) | 4.94×0.97 / 5.32×1.37 | **5.22×1.39 / 5.68×1.20** (arched) |
| Central hair min y (browTop≈.151, lashTop≈.132) | .1602 | **.1505** (0 eyeBox, 0 occlusion) |
| Scarf `dy` / screen bbox aspect | −.3303 / 1.326 | **−.3286 / 1.393** |
| Scarf hero-relative screenRight (min) | −.4709 | **−.4704** (< −.20) |
| Cloak bbox x / y / z, aspect | [−.164,.436] [.444,1.416] [.033,.295], .618 | **[−.138,.329] [.469,1.417] [.048,.274], .493** |
| Shoulder halfW → hem halfW | .164 → .436 | **.138 → .329** |
| Stance asymmetry Δ shoulderY / kneeZ / kneeY / handZ / handY | −.0175 / −.0755 / +.0023 / −.1385 / +.0488 | **unchanged** |
| Closed-solid signed volume | 49/49 positive | **56/56 positive** (0 non-positive) |
| Non-rest pose dispatch / determinism | OK / IDENTICAL | **OK / IDENTICAL** |

Contrast contract unchanged: skin linear lum `.2972`, eyeWhite `.6994`,
eyeIris `.0009`, lip `.0291` → iris/skin `335×`, white/skin `2.35×`,
white/iris `789×`. Material slots 25/26/27 unchanged.

## Compile result

`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -c src/scene/figure.cpp -o /tmp/opencode/w18_figure.o`
→ **exit 0, zero warnings**.
`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc /tmp/opencode/w18_figure_harness.cpp src/scene/figure.cpp src/render/geometry.cpp -o /tmp/opencode/w18_figure_harness`
→ **exit 0, zero warnings**.
`world.cpp` compile-check → **exit 0** (only pre-existing `core/image.hpp`
indentation warnings). No GL/game run.

## Contract changes other agents must know

- `buildFigure` returns **56 parts with sword / 52 without** (v17: 49/45).
  New parts: `eyeCatch` (mat 25), `frontVest` (coatMat 9), `shoulderYoke`
  (coatMat 9), `bootTopTrimL/R` and `bootTrimL/R` (coatMat 9).
  `faceDetail` switched from mat 11 to hairMat 13; `lapels` switched from
  coatMat 9 to darkMat 11 (lighter slate trim around the near-black front
  vest). All existing named pivots and animation channels unchanged.
- No new material slots required; mats 25/26/27 stay as in v17.
- Companion (`buildFigure(10,11,...,21,false)`) builds identically with the
  same face/hair/detail geometry and 52 parts; no separate companion variant.

## Risks / deferred

- The white catchlight is 0.58×0.60 px per eye at the 190px courtyard hero
  height (8 subpixels at 4× SS); it reads cleanly in close-up/zoom but is
  sub-pixel in the 768×432 wide shot, where the enlarged sclera + round iris
  carry the eye read.
- Final firelit color read still needs a GL render; the CPU preview uses an
  approximate warm fire point light and world.cpp tints, so exact tone-mapped
  charcoal warmth should be confirmed visually by the coordinator.
