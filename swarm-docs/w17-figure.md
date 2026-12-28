# w17-figure — actual anime heroine head/face + clothing detail (round 17)

Worktree `/tmp/opencode/wt/w12-figure`, branch `w12-figure`. Merged master
`adf512a` first (fast-forward from `479005c`, no conflicts). Owned files only:
`native/src/scene/figure.hpp` + `native/src/scene/figure.cpp`; only `figure.cpp`
changed (314 insertions, 103 deletions), `figure.hpp` byte-identical (no
interface/ABI/pivot change). Compile-check target `/tmp/opencode/w17_figure.o`;
no-GL harness `/tmp/opencode/w17_figure_harness.cpp` →
`/tmp/opencode/w17_figure_harness`. No GL/game run.

## Diagnosis (why the hero had no eyes)

The v15c face-zone harness explicitly **forbade** geometry in the eye zone:
`figure.cpp:255-256,315-317` kept hair bottom edges `y >= .120`,
faceDetail brows at `y >= .123`, side curtains `|x| >= .064`, and asserted
`eye115=0` / `eye125` zero samples proud of the head ellipsoid. There were no
sclera, iris, lash, or lip meshes at all — just a nose cone and two tiny brow
wedges. At 190px hero height (head ~24px) the face read as a blank skin oval.
The prohibition has been deleted and replaced with actual facial construction.

## Material contract (coordinator adding to `world.cpp` in parallel)

| mat | slot | meaning |
|---|---|---|
| 25 | `eyeWhite` | off-white sclera, roughness .35 |
| 26 | `eyeIris` | very dark brown/charcoal iris + pupil + lash line + brows, roughness .7 |
| 27 | `lip` | muted dark rose mouth, roughness .8 |

Existing mats unchanged: 9 coat (hero), 10 coat (companion), 11 dark, 12 skin,
13 hair, 14 leather, 15 packH, 16 packC, 17 boot, 18 metal, 19 brass,
20 scarfH, 21 scarfC, 22 rope, 23 ice, 24 footprint.

## Files changed + exact structure (`native/src/scene/figure.cpp`)

| Section | Change |
|---|---|
| Header comment + `kEyeWhite/kEyeIris/kLip` (lines 28-48) | v17 contract documented; eye-zone ban removed. |
| `makeBuckle` (lines 114-127) | New closed 4-bar rectangular buckle frame + prong, CCW outward, reused on belt and both boot strap pairs. |
| `skirt` / `torso` / `lapels` | v15c 3-panel split coat tail, tailored dark charcoal jacket and V lapels retained unchanged. |
| `stitching` (mat 14) | Narrow leather piping tracing both lapel leaves, placket edges and front split hems. |
| `epaulettes` (mat 9) + `epauletteStuds` (mat 19) | Slanted shoulder tabs with brass studs breaking the shoulder dome. |
| `pouches` + `pouchTrim` + `buckle` | Double leather belt + **3** pouches with flap seams, hanging strap end, brass rivets, and **2 real brass buckle frames** (not solid boxes). |
| `cloak` | v15c 4 tapered wind-raked drapes retained unchanged (`x[-.164,.436] y[.444,1.416] z[.033,.295]`, aspect `.618`, shoulder half-width `.164` → hem `.436`). |
| `head` (mat 12, headPiv y=1.50) | Cranium ellipsoid `r=.115` scaled `(.92,1.05,.95)` at head-local `(0,.101,0)` (radii `.1058,.12075,.10925`; top figure `1.7234`) + tapered V jaw/chin cylinder + chin sphere + two subtle cheekbone planes + chin catchlight facet + ears at `x = ±.105` + nose bridge ribbon and tip wedge. |
| `eyeWhites` (mat 25) | Both eyes: closed thin boxes `.028 × .018 × .010 m` at `x = ±.036`, head-local `y = .115` (figure `1.615`), `z = -.105`, canted ±.20 rad about Y and ±.08 rad about Z to hug the face with an anime slant. |
| `faceDark` (mat 26) | Both irises/pupils `.012 × .013 × .004 m` inset at `z = -.1115`; thick winged upper lash/lid ribbons (~.0064 m thick); thin lower lash ribbons; distinct angled brow ribbons ~.020 m above the lash line; nostril shadows. |
| `lips` (mat 27) | Muted dark rose upper lip ribbon (`.034 m` wide) + subtle lower lip shadow box. |
| `faceDetail` (mat 11) | Outer eye-socket / sideburn frame strictly `|x| >= .070`, clear of the eye features. |
| `hair` (mat 13) + `hairTie` (mat 14) | Dense crown/back volume + forehead cap + **4 swept bangs framing the forehead above the brows** (central hair min `y=.1602`, brow top `.151`, lash top `.132`; eye occlusion 0) + **10 tapered wind-swept locks** flying LEFT (+X) + 2 cheek curtains (inner `|x| >= .079`) + 2 back locks + tied-back low braid with 3 braid swell beads and leather hair tie. |
| `scarfWrap` / `scarfTail` | v15c neck torus + knot tab plus additional wrap fold ring and front fold tab; 2 forked horizontal red tails unchanged (`dy=-.3303`, aspect `1.326`). |
| `gloveL/R` (mat 14) + `fingersL/R` (mat 12) | Fingerless leather gloves with exposed skin fingertips, dispatched on the elbow frames. |
| `swordBlade` | Dark iron blade + fuller groove strip retained; crossguard/pommel/grip unchanged. |
| `bootTopBuckleL/R`, `bootBuckleL/R` (mat 19) + heeled soles | Four brass boot strap buckles; front foot pad and rear heel block give a heeled sole. `idleLift` in `poseFigure` compensates the `-.4600` heel bottom by `-.00793` so the sole is `0.0000`. |
| `poseFigure` dispatch | New parts ride their existing parent joint frames (`glove*/fingers* → elbow*`, `bootTopBuckle* → leg*`, `bootBuckle* → knee*`). All pivots, angles and contrapposto bias unchanged except the heel compensation in `idleLift`. |

## Verification harness (exact v16 landscape courtyard camera)

`/tmp/opencode/w17_figure_harness.cpp` replaces the old eye-ban harness:
`az = -0.18, el = -0.14, dist = 3.6, fovY = 46°, 768×432`,
`tgt = hero + (fire - hero)*.83` = `(-.3630, 1.30, 1.5375)`,
hero at `(0.55,0,0.5)`, `yaw = 2.85`, `poseFigure(..., Pose{})`.
It projects every feature vertex with `Mat4::perspective * Mat4::lookAt`, and
runs a 4× supersampled z-buffer over the head ROI for occlusion/visibility.

### Face feature pixel bboxes (head `24.48 × 35.51 px`)

| Feature | Left bbox `[x0,x1] × [y0,y1]` (px) | L `w×h` | R `w×h` | Material |
|---|---|---:|---:|---|
| `eyeWhites` sclera | `[463.6,466.8] × [197.8,200.0]` | **3.20 × 2.29 px** | **3.43 × 2.53 px** | 25 |
| brow (`faceDark` y .136-.160) | `[465.68,470.63] × [195.33,196.29]` | **4.94 × 0.97 px** | **5.32 × 1.37 px** | 26 |
| upper lash / lid (`y .121-.134`) | `[466.26,470.52] × [197.09,197.98]` | **4.26 × 0.89 px** | **4.61 × 1.21 px** | 26 |
| iris / pupil (`y .103-.122`) | `[466.31,469.62] × [197.87,200.02]` | **3.31 × 2.16 px** | **3.59 × 2.04 px** | 26 |
| lower lash (`y .098-.108`) | `[466.41,469.62] × [199.42,200.07]` | **3.21 × 0.65 px** | **3.31 × 0.71 px** | 26 |
| nose bridge + tip | `[463.04,465.42] × [198.44,203.45]` | **2.38 × 5.01 px** | — | 12 |
| upper lip line | `[461.90,465.79] × [205.44,206.23]` | **3.89 × 0.80 px** | — | 27 |
| lower lip shadow | `[462.82,464.82] × [206.51,206.97]` | **2.00 × 0.46 px** | — | 27 |
| `lips` combined | `[461.90,465.79] × [205.44,206.97]` | **3.89 × 1.53 px** | — | 27 |
| nostril hint | `[464.58,465.19] × [203.04,203.44]` | 0.60 × 0.40 px | 0.60 × 0.40 px | 26 |

Aggregate `faceDark` bbox `[457.10,470.63] × [194.77,203.44]` = `13.53 × 8.67 px`
(L `6.04 × 8.11`, R `6.57 × 8.60`); `faceDetail` (outer sockets/sideburns)
`[453.73,473.11] × [198.41,215.22]` = `19.38 × 16.81 px`.

### Contrast, visibility, and hair-vs-eye occlusion

- **Dark-vs-skin contrast** (linear `sRGB^2.2` luminance of the world.cpp
  material tints): skin `.2972`, eyeWhite `.6994`, eyeIris `.0009`, lip `.0291`
  → **iris/skin = 335×**, white/skin = 2.35×, white/iris = 789×, lip/skin = 10.2×.
  Each eye therefore has a ≥3px white field framing a ≥3×2px near-black iris
  plus a ≥4×1px dark lash/brow above — ≥2px dark contrast at 190px hero height.
- **Z-buffered visible face pixels** (4× SS, head ROI 49776 subpixels):
  skin 4382, eyeWhite **118**, eyeIris **283**, lip **51**, hair 5460, dark 8914.
  All 459 eye-feature subpixels survive the depth test with **0 hidden**.
- **Hair-vs-eye occlusion count = 0** (must be 0); `ZONE HAIR_ONLY` eyeBox=0,
  central=0 (144567 barycentric samples proud of the head ellipsoid);
  central hair min `y = .1602` at `(x=.045, z=-.095)`, above brow top `.151`.
  The old eye-zone prohibition is gone: `ZONE ALL_FACE_ZONES` has
  eyeBox=14845, central=4560 proud samples — real facial geometry in the eye zone.

### Other v15c invariants

| Metric | Value |
|---|---|
| Parts (withSword / withoutSword) | **49 / 45** (v15c: 33 / 29) |
| `darkMat` parts / faces | 15 / 2792 of 9976 total faces |
| Torso-region face share `darkMat` (y .68-.46) | 46.9% by face count, **81.5% by XY area** |
| Visible torso ROI (exact v16 camera, 2× SS) | **dark 70.6%**, coat 19.6%, leather 8.5%, brass 1.3% (13201 cloth px) |
| Height / sole | **1.7234 / -0.0000** (spec 1.70-1.74, sole 0.0000 within 2µm) |
| Scarf lowest local / `dy` | `(.3561,-.3303,-.1278)` / `-0.3303` |
| Scarf bbox screenRight × screenUp | `w=.4337, h=.3270, aspect=1.326` (≥1.3) |
| Cloak bbox / taper | `aspect=.618`, shoulder half-width `.164` → hem `.436` (4 tapered drapes, not a rectangle) |
| Stance asymmetry (`Δ shoulderY`, `Δ kneeZ`, `Δ kneeY`, `Δ handZ`, `Δ handY`) | `-.0175 / -.0755 / +.0023 / -.1385 / +.0488` |
| Closed-solid signed volume | **49/49 parts > 0** (CCW outward; single-sided `darkMat` safe) |
| Non-rest pose dispatch | all new glove/finger/buckle parts match parent frames (OK) |
| Determinism (double `buildFigure`) | **IDENTICAL** (pos, idx, names, mats, pivots) |

## Compile result

`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -c src/scene/figure.cpp -o /tmp/opencode/w17_figure.o`
→ **exit 0, zero warnings**. No-GL harness compiled with zero warnings.
`native/src/game/world.cpp` compile-checks clean against `figure.cpp` (only
pre-existing `core/image.hpp` indentation warnings).

## Contract changes other agents must know

- `buildFigure` returns **49 parts with sword / 45 without** (v15c: 33/29).
  New parts: `stitching`, `epaulettes`, `epauletteStuds`, `pouchTrim`,
  `eyeWhites` (mat 25), `faceDark` (mat 26), `lips` (mat 27), `hairTie`,
  `gloveL`, `gloveR`, `fingersL`, `fingersR`, `bootTopBuckleL`,
  `bootTopBuckleR`, `bootBuckleL`, `bootBuckleR`.
- Material slots 25 (`eyeWhite`), 26 (`eyeIris`), 27 (`lip`) are required on
  `World::materials` before render; coordinator is adding them in parallel.
- All existing named pivots and animation channels (`armL/R`, `elbowL/R`,
  `legL/R`, `kneeL/R`, `scarfTail`) are unchanged; new detail parts are
  dispatched to their parent joint frames in `poseFigure`. `idleLift` gained a
  `-.00793` heel compensation (sole `0.0000`).
- The eye-zone protective ban and `eye115=0` assertion are deliberately gone;
  a harness checking for zero eye-zone geometry will now fail by design.

## Risks / deferred

- At 190px hero height each dark lash/brow is ~1px tall vertically, but 4-5px
  wide; the 3×2px iris inside the 3×2.5px white sclera supplies the main
  ≥2px dark-vs-skin contrast. Final visual read needs a GL render.
- Companion shares the same face + detail construction (simpler clothing via
  `withSword=false` and alternate coat/pack/scarf mats); no separate companion
  face variant was added.
