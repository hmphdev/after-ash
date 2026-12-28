# w21-figure — Thin heroine scarf into two pointed streaming ribbons (round 21)

Worktree `/tmp/opencode/wt/w12-figure`, branch `w12-figure` (merged latest master
`36590f2` with `--no-ff` before editing). Only `native/src/scene/figure.cpp`
changed (+17 / −14); `figure.hpp`, materials, world and renderer untouched.
Compile-check `/tmp/opencode/w21_figure.o` (zero warnings), no-GL figure harness
`/tmp/opencode/w20_figure_harness.cpp` run before/after, plus CPU raster scarf
preview and sword-visibility diagnostic. No GL/game run.

## Diagnosis

`v20_court.jpg` / `v20_hero_close.jpg` showed the red scarf as a single thick
flat red wedge/flag streaming left (mat20): the two tails had root half-widths
`.031 / .029 m` (full width ~.062 / .058 m ≈ 8–9 px at 768×432), stayed broad
along their spans (`.025 / .023 m` mid-span), and forked from nearly the same
root point (`y = -.020 / -.036`), so the near-neck gap was only ~2 px and
closed under gameplay rasterization. `p3_heroine.jpg` / `ref1.jpg` show a soft
3-ring neck wrap plus **two thin pointed crimson ribbons** with an S-wave,
varied length/droop, and an unmistakable dark gap between them.

## Exact changes (`native/src/scene/figure.cpp`, section 13 `scarfTail`)

- Both ribbons' `hw` reduced ~45–50% (upper `.031→.017`, `.029→.016`,
  `.025→.013`, `.014→.009`, tip `.003→.0015`; lower `.029→.016`, `.027→.015`,
  `.023→.012`, `.012→.009`, new `.005`, tip `.003→.0015`), thickness `ht`
  reduced `.008→.005` / `.006→.004` / `.004→.003`, tips tapered to true
  points.
- Roots separated vertically: upper root moved up to `y = -.008` (top edge
  still `+0.009`, preserving the scarf screen-up extent), lower root moved down
  to `y = -.060` (inside the lowest `scarfWrap` ring). Both stay embedded in
  the unchanged 3-ring neck wrap with ~0 joint gap.
- Upper tail given a gentle S-wave (`y -.008 → -.032 → -.024 → -.042 → -.060`)
  and kept its `.415 m` left reach; lower tail given a staggered wavy droop
  (6 stations, `y -.060 → -.112 → -.192 → -.242 → -.306 → -.328`, fewer
  stations near the tip for a distinct pointed flick) with longer/shorter
  varied length (`.360 m` reach) and `dy = -.3292`.
- `scarfWrap`, pivot `{0.075, 1.462, -0.025}`, `scarfSway` dispatch, and vivid
  red `mat20` (`L(.62,.12,.14)` in `world.cpp`) unchanged.

CPU raster scarf crop at 768×432 equivalence: mid-span ribbon thickness
`6.2 / 6.8 px → 3.4 / 3.8 px` (~45% thinner), dark gap at the same x grows
`3.6 px → 8.0 px` (and `12.1 → 16.8 px` further left); two clean pointed
ribbons with a continuous dark gap, no wedge.

## Verification (no-GL harness, exact before → after)

Same v16 landscape courtyard camera: az −.18, el −.14, dist 3.6, fovY 46°,
768×432. Before = worktree at merged `36590f2` (v20 baseline), after = w21.

| Metric | Before (v20) | After (w21) |
|---|---:|---:|
| Parts (withSword / withoutSword) | 57 / 52 | **57 / 52** |
| Total faces (`scarfTail` faces) | 11396 (72) | **11404 (80)** |
| `darkMat` (11) parts / faces | 14 / 2836 | **14 / 2836** |
| TORSO `darkAreaXY` / darkAreaShare | 0.9942 / 72.6% | **0.9942 / 72.6%** |
| **Visible torso ROI** (2× SS) dark% | 74.0% | **74.3%** (≥65%) |
| Height: sole / top / height | −0.0000 / 1.7368 / 1.7368 | **unchanged** (1.70–1.74) |
| `ZONE HAIR_ONLY` eyeBox / central | 0 / 0 | **0 / 0** |
| `OCCLUSION` eyePx / hairVsEye | 611 / 0 | **611 / 0** |
| Visible eyeWhite / eyeIris / catchlight (4× SS) | 216 / 335 / 13 | **216 / 335 / 13** |
| Scarf `dy` | −0.3286 | **−0.3292** (~−.33) |
| Scarf bbox screenRight / screenUp | [0.1603,0.5828] / [1.2175,1.5210] | **[0.1607,0.5814] / [1.2171,1.5185]** |
| Scarf screen aspect | 1.393 | **1.396** (~1.39) |
| Scarf heroRelative screenRight min | −0.4704 | **−0.4699** (~−.47) |
| Sword visibility (4× SS) | blade 84.5 px, 82.8% visible | **unchanged** (84.5 px, 38.6°) |
| Stance Δ shoulderY / kneeZ / kneeY | −.0175 / −.0755 / +.0023 | **unchanged** |
| Non-rest pose dispatch | OK | **OK** |
| Determinism | IDENTICAL | **IDENTICAL** |
| Closed-solid signed volume | 57/57 positive, 0 non-positive | **57/57 positive, 0 non-positive** (total .09475) |

`VISIBLE_FACE` hair/dark counts shift slightly (8602/8663 → 8793/9353) only
because the thinner tails expose previously covered background/hair pixels;
all face, eye and occlusion gates are literally unchanged.

## Compile

`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/figure.cpp -o /tmp/opencode/w21_figure.o`
→ exit 0, zero warnings.
