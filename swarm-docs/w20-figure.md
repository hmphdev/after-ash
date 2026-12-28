# w20-figure — Gameplay-distance heroine readability pass (round 20)

Worktree `/tmp/opencode/wt/w12-figure`, branch `w12-figure` (based on master
`21bbba7`). Only `native/src/scene/figure.cpp` changed (+393 / −300);
`figure.hpp`, materials, world and renderer untouched. Compile-check targets
`/tmp/opencode/w20_figure.o` (zero warnings), harness
`/tmp/opencode/w20_figure_harness.cpp` → `/tmp/opencode/w20_figure_harness`
(updated DISPATCH expectation: all five sword parts ride `elbowL`), plus numeric
sword-visibility and head/silhouette CPU previews. No GL/game run.

## Diagnosis

`v19_court.jpg` / `v19_hero_close.jpg` (~60×165 px hero at x435–495 y190–355)
showed an orange/brown rectangular mannequin with a flat hair cap, a bright
flat face and no readable sword. `p3_heroine.jpg` / `ref1.jpg` show a slender
dark-haired charcoal-coated heroine with a diagonal windswept fringe, pale face
with dark expressive eyes, flared split coat tails, thigh-high strapped boots,
two thin left-streaming red scarf ribbons, and a slender dark iron sword held
in the screen-right hand angled down-right (~38° from vertical, ~0.4× hero
height) with a brass crossguard.

The prior agent's interrupted draft already moved the sword, slimmed the
torso/sleeves, extended split tails, lowered the neck scarf and enlarged the
eyes, but left three regressions: height 1.7488 (>1.74), `hairVsEye=1`, and a
dropped right-elbow dispatch branch (`elbowRMat` unused warning; right cuff/
glove/fingers did not follow elbow animation).

## Exact changes (`native/src/scene/figure.cpp`)

| Area | v20 change from master (v18) |
|---|---|
| **Sword (parts 15, dispatch)** | Moved from `elbRP`/`elbowRMat` to `elbLP`/`elbowLMat` (screen-right side, left hand); `swordSpace()` pre-rotates rest geometry by `Rz(-.58)*Rx(-.55)*Rx(.10)` and offsets `{0,-.29,0}`. New tapered `swordBlade` (`darkMat` 11, `.038→.002 m` ribbon, ~.69 m) + `swordEdge` (`metalMat` 18 thin glint) + `swordGuard` (brass, `.132 m` crossguard with upturned quillons) + `swordFitting` (brass pommel/collar) + `swordGrip` (leather + torus wrap). Screen projection: x[497.5,554.2] y[280.0,346.1], 84.5 px long, 38.6° from vertical; blade+edge 100% unoccluded by body (mutual overlap only), guard 98% visible. Restored `elbowR` / `cuffR` / `gloveR` / `fingersR` dispatch to `elbowRMat`. |
| **Torso + silhouette** | Hourglass taper (chest `.150` → waist `.106`), slim sleeves (`arm` `.051→.046`, `elbow` `.039→.035`), constant `Rz(±.09)` sleeve abduction; belt/pouches/frontVest/lapels correspondingly narrowed. `skirt` rebuilt as 4 split tapered panels + 1 long wind-raked back panel, with flared curved side hems reaching figure y≈.37 (below knee) and open leg gap; `cloak` reduced from 4 to 3 pointed wind-raked drapes. |
| **Hair (part 10, mat13)** | Crown/back mass shifted back and lowered (`r .114, {0,.100,.066}, {1.02,1.05,.96}`) + compact tilted crown; **4 pointed crown tufts** with staggered narrow peaks (figure top 1.7368), **3 diagonal fringe locks** descending across the upper forehead behind the proud brow plane, **5 staggered diagonal bangs**, **4 extra tapered cheek/shoulder locks** at `|x|>=.092`, longer cheek-framing lock on −X and stronger swept wind locks; all central samples above eyeBox and zero hair-vs-eye occlusion. |
| **Face + eyes (parts 9b–9e)** | Slimmer oval cranium (`x .86→.82`, `y 1.07→1.02`), V jaw `.078→.068 / .030→.021`, smaller chin and cheekbones; sclera `.030×.020` → `.036×.023`, round iris `.0068` → `.0092`, enlarged catchlight `.0028` → `.0036`, bolder upper/lower lashes and angled arched brows; `scarfWrap` lowered below chin (`y −.056 / −.074 / −.090`) so the mouth/jaw read. |
| **Pose / contract** | `idleLift`, all pivots, contrapposto bias, scarf ribbon geometry and material slots 25/26/27 unchanged; `figure.hpp` unchanged. |

## Verification (same v16 landscape courtyard camera: az −.18, el −.14, dist 3.6, fovY 46°, 768×432)

Exact before (master `21bbba7`, same harness) → after:

| Metric | Before (v18) | After (v20) |
|---|---:|---:|
| Parts (withSword / withoutSword) | 56 / 52 | **57 / 52** (new `swordEdge`) |
| Total faces | 10928 | **11396** |
| `darkMat` (11) parts / faces | 15 / 2800 | **14 / 2836** |
| TORSO `darkAreaXY` / darkAreaShare | 1.1526 / 74.6% | **0.9942 / 72.6%** |
| **Visible torso ROI** (2× SS): dark 11 / coat 9 | 71.3% / 21.1% | **74.0% / 18.7%** (≥65%) |
| Height: sole / top / height | −0.0000 / 1.7341 / 1.7341 | **−0.0000 / 1.7368 / 1.7368** |
| `ZONE HAIR_ONLY` eyeBox / central proud | 0 / 0 | **0 / 0** |
| `OCCLUSION` eyePx / hairVsEye | 482 / 0 | **611 / 0** |
| Visible eyeWhite / eyeIris / catchlight (4× SS) | 195 / 231 / 8 | **216 / 335 / 13** |
| `eyeWhites` L / R bbox (px) | 3.37×2.45 / 3.62×2.72 | **4.04×2.80 / 4.27×3.12** |
| `iris` L / R bbox (px) | 3.29×1.93 / 3.39×1.93 | **3.38×2.07 / 3.49×2.08** |
| Scarf `dy` / screen aspect / heroRelative min | −.3286 / 1.393 / −.4704 | **unchanged** (−.3286 / 1.393 / −.4704) |
| Cloak bbox x / y / z, aspect | [−.138,.329] [.469,1.417] [.048,.274], .493 | **[−.118,.318] [.464,1.414] [.049,.262], .460** |
| Stance Δ shoulderY / kneeZ / kneeY | −.0175 / −.0755 / +.0023 | **unchanged** |
| Non-rest pose dispatch | FAIL* | **OK** |
| Determinism | IDENTICAL | **IDENTICAL** |
| Closed-solid signed volume | 56/56 positive | **57/57 positive** (0 non-positive) |

\* The updated harness checks all five sword parts against `elbowL`; v18's
sword rides `elbowR`, so its FAIL is expected under the v20 contract.

Sword visibility (separate 4× SS z-buffer over the full hero): `swordBlade`
82.8% (remaining 17.2% is its own `swordEdge` overlay), `swordEdge` 95.1%,
`swordGuard` 98.0%, `swordFitting` 77.3%, `swordGrip` 25.7% (rest gripped by
`gloveL`/`fingersL`). No body part occludes the blade.

## Compile

`g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/figure.cpp -o /tmp/opencode/w20_figure.o`
→ exit 0, zero warnings.

## Contract notes for other agents

- `buildFigure(...,true)` returns **57 parts** (+`swordEdge`, `metalMat` 18);
  companion `buildFigure(...,false)` returns **52 parts**.
- All five sword parts (`swordBlade`, `swordEdge`, `swordFitting`,
  `swordGuard`, `swordGrip`) ride the **left-elbow (`elbowLMat`)** frame;
  right-arm parts (`elbowR`, `cuffR`, `gloveR`, `fingersR`) ride `elbowRMat`.
- No new material slots, pivots or animation channels; face material contract
  25/26/27 unchanged (linear lum skin .2972, white .6994, iris .0009).
