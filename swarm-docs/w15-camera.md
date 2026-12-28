# w15-camera — exact landscape (768x432) camera constants for courtyard + ridge

Agent: `w15-camera` · text-only numeric task (no image reads, no source edits).
Deliverables: `swarm-docs/r15_cam_patch.txt` (unified diff, `git apply --check` verified against master `4d5c6d1`), this report.
Harness source/binary: `/tmp/opencode/w15_cam_harness.cpp`, `/tmp/opencode/w15_cam_harness_final` (compiled against current master `environment.cpp`, `figure.cpp`, `ridge.cpp`, `geometry.cpp`).

---

## 1. Exact math replicated by the no-GL harness

`CameraRig::place` (`native/src/game/world.cpp:11-21`) + `Mat4::lookAt` / `Mat4::perspective` (`native/src/core/math.hpp:58-83`):

```
tgt  = courtyard: (hero.x + bx*(fire.x - hero.x), by, hero.z + bx*(fire.z - hero.z))
       ridge:     (0.7*hero.x + 0.3*comp.x, ridgeSurfaceHeightAt(tgtX,tgtZ)+1.0,
                   0.7*hero.z + 0.3*comp.z)
d    = dist * (1 + sin(t*0.21)*0.012)          // "gentle breathe"; evaluated at t=6
eye  = tgt + (sin(az)*cos(el), sin(el), cos(az)*cos(el)) * d
f    = normalize(tgt - eye);  s = normalize(cross(f, {0,1,0}));  u = cross(s,f)
view = [ s.x u.x -f.x 0 ; s.y u.y -f.y 0 ; s.z u.z -f.z 0 ; -s·eye u·eye f·eye 1 ]  (column-major)
proj = perspective(fovY, W/H, 0.1, 220):  m[0]=cot(fovY/2)/(W/H), m[5]=cot(fovY/2)
clip = proj * view * [x,y,z,1];  NDC = clip.xyz / clip.w
norm screen (top-left origin):  nx = (NDC.x + 1)/2,  ny = (1 - NDC.y)/2
```

Real geometry used (not proxies):
- Hero + companion: `buildFigure(9,11,12,13,14,15,17,18,19,20,true)` + `poseFigure` transformed every vertex of every part (height **1.7281 m**, sole 0.0000). Courtyard `heroPos=(0.55,0,0.5)`, `heroYaw=2.85`, idle pose `bobY=sin(6*1.4)*.008`, `scarfSway=-.1`; ridge `heroPos=(0.55,1.879,0.5)`, `companionPos=(1.730,1.997,1.156)`, `yaw=1.06`.
- Fire: `env.firePos = (-0.55, 0, 1.75)`; flame centre proxy `(-0.55, 0.65, 1.75)` (mid of the v14 flame sprites at y .54-.76); brazier `mat7` item 94 real mesh; ground contact `(-0.55,0,1.75)`.
- Arches (`environment.cpp:357-465`, order LEFT / RIGHT / MAIN): `(-4.5, ay=-0.040, -7.0, yaw .28, h 2.5, scale 1.12)`, `(3.4, -0.002, -7.8, -.30, 2.5, 1.10)`, `(-1.05, 0.116, -6.3, .15, 2.2, 1.06)`; `colX=2.25`, `rise=1.55`, dark lintel `mat2` above springing+rise; all mesh vertices of `mat1` (voussoirs/columns) and `mat2` (lintels/spandrels/stubs) projected.
- Ridge: `buildRidge(rng)` (`ridge.hpp` crest `u=(.874,.486)`, `v=(.486,-.874)`, `ridgeSurfaceHeightAt`, `ridgeCrestHeightAt`, real `mat4`/`mat23` meshes).

### Harness validation against v13 portrait (360x720, aspect 0.5, t=6)

`az .22 / el .55 / dist 10.2 / fovY 47° / bx .30 / by 1.05` →
`tgt=(0.2200,1.0500,0.8750)`, `eye=(2.1394,6.4423,9.4581)`, `camRight=(.976,0,-.218)`, `camUp=(-.114,.853,-.510)` (bit-consistent with the proof in `world.cpp:855-859`).
Hero norm bbox `x[.5173,.6758] y[.4140,.5883]` → **0.1743 · 720 = 125.5 px = 17.43% of frame height**, matching the verified v13 portrait ~17.4%. Harness is calibrated.

---

## 2. Courtyard 768x432 (aspect 1.7778)

### Why v13 portrait constants fail in landscape

Same `az .22 / el .55 / dist 10.2 / fovY 47°` at `360x720 → 768x432` keeps vertical angular size identical (hero **17.43%** = 75.3 px of 432), so the hero is 2.5x too small vs Ref1's 47.5% (205 px). Simply reducing `dist` to ~4.0 with unchanged `el=.55` blows the arch crowns off the top of the wide frame: the scan over `az∈[-.70,.40]`, `el∈[.30,.80]`, `fov∈[20°,56°]`, `dist∈[3,14]` (30 360 camera configs × 2x2 Newton solve for `bx,by`) found **0 candidates** with hero 42–48%, fire-hero dx ≤ .16W, and all three arch crown tops in `[0,.40]`. With `el ≥ .30`, every hero-OK candidate has `min arch top y0 ≤ -0.20` (crowns cropped above frame).

### The geometric solution: low eye + near tele-normal FOV

Putting `el` slightly **negative** lowers the eye (`eyeY ≈ 0.79 m`, clearance **+0.81 m** above local ground relief, so never underground) while looking slightly up from SW-of-south (`az = -0.18 rad` ≈ -10.3°). That simultaneously:
- enlarges the hero (near camera `dist 3.6 m`, `fovY 46°`) to **43.82% of 432 = 189.3 px** (Ref1 47.5% / 205 px; within 42–48% tolerance and close to the plan's 205 px),
- keeps all three arch crowns *inside* the upper half (`mat1` tops y .181/.273/.240, `mat2` dark lintel tops y .051/.203/.140, i.e. crowns near y .05–.30, matching Ref1),
- places the fire flame centre at `(.4708, .7170)` (Ref1 ~`(.47,.72)`),
- gives fire-hero horizontal delta `0.1259 W` (Ref1 .148W; ≤ .16W),
- shows two massive receding stone arches with full openings: LEFT opening `x[.064,.264] y≈.60`, MAIN `x[.287,.459] y≈.61`, RIGHT `x[.527,.675] y≈.61`, springing y .44–.50, all with misty void between columns.

Target bias `bx=.83`, `by=1.30` (replacing `.30`, `1.05`):
```
tgt = (0.55 + .83*(-1.10), 1.30, 0.5 + .83*(1.25)) = (-0.3630, 1.3000, 1.5375)
wob(t=6) = 1 + sin(1.26)*.012 = 1.011425
eye = tgt + (sin(-.18)*cos(-.14), sin(-.14), cos(-.18)*cos(-.14))*3.6*wob
    = (-1.0085, 0.7919, 5.0848)
camRight = (0.984, 0, 0.179),  camUp = (-0.025, 0.990, 0.137)
```
At `t=0` (`wob=1`): `eye=(-1.0012,0.7976,5.0447)`; hero bbox `y[.4365,.8788]` (44.22%), fire flame `(.4704,.7197)`, dx `.1271 W` — breathe drift ≤0.4% frame height, safe across all phases.

### Before / after bbox table — courtyard 768x432 (norm, top-left origin; px in 768x432)

| Element | v13 (unpatched landscape) | v15 proposed | Ref1 target |
|---|---|---|---|
| `az / el / dist / fovY` | `.22 / .55 / 10.2 / 47°` | `-.18 / -.14 / 3.6 / 46°` | — |
| `tgt` | `(.2200, 1.0500, .8750)` | `(-.3630, 1.3000, 1.5375)` | — |
| `eye` (t=6) | `(2.1394, 6.4423, 9.4581)` | `(-1.0085, 0.7919, 5.0848)` | low hero eye |
| **Hero bbox** | `x[.5049,.5494] y[.4140,.5883]` (34.2 × 75.3 px, **17.43% H**) | `x[.5591,.6343] y[.4371,.8753]` (57.8 × 189.3 px, **43.82% H**) | `x[.553,.657] y[.428,.903]` (10.4%W × 47.5%H = 205 px) |
| Hero NDC | `x[.010,.099] y[.172,-.177]` | `x[.118,.269] y[.126,-.751]` | `x[.106,.314] y[.144,-.806]` |
| **Fire flame centre** (y=.65) | `(.4387, .5809)` | `(.4708, .7170)` | `(.47, .72)` |
| Fire ground contact | `(.4407, .6402)` | `(.4700, .9586)` | warm pool tight around fire |
| Fire iron top (y=1.0) | `(.4375, .5473)` | `(.4712, .5923)` | — |
| **Fire–hero dx** (flame vs hero ctr) | `.0885 W` | **`.1259 W`** | ≤ `.16 W` (Ref1 `.148 W`) |
| Brazier `mat7` item94 | `x[.3942,.4788] y[.5240,.6654]` (65.0 × 61.1 px) | `x[.3378,.6281] y[.5171,.9835]` (223.0 × 201.5 px) | ~0.5x hero width (pending env shrink) |
| ARCH LEFT `mat1` | `x[.2602,.5251] y[-.0961,.2982]` | `x[-.1340,.3852] y[.1809,.7805]` | crown y .05-.30 |
| ARCH LEFT `mat2` dark | `x[.2077,.5355] y[-.1717,.3400]` | `x[-.1312,.3939] y[.0514,.8213]` | crown y .05-.30 |
| ARCH MAIN `mat1` | `x[.3725,.6447] y[-.0556,.3222]` | `x[.1387,.5767] y[.2399,.7540]` | crown y .05-.30 |
| ARCH MAIN `mat2` dark | `x[.3539,.6754] y[-.1104,.3597]` | `x[.1549,.6207] y[.1402,.7458]` | crown y .05-.30 |
| ARCH RIGHT `mat1` | `x[.5566,.8329] y[-.0892,.3575]` | `x[.4231,.7966] y[.2734,.7446]` | crown y .05-.30 |
| ARCH RIGHT `mat2` dark | `x[.5642,.9036] y[-.1648,.3800]` | `x[.4206,.8199] y[.2030,.7489]` | crown y .05-.30 |

Arch detail at proposed camera (analytic world landmarks → norm `(x,y)`):

| Arch | footL | footR | springL / springR | crown (spring+rise) | crownTop (+.43) | opening mid L → R |
|---|---|---|---|---|---|---|
| LEFT | `(-.0242,.7657)` | `(.3178,.7475)` | `(.4392) / (.4792)` | `(.1822,.2885)` | `(.1840,.2418)` | `(.0641,.6021) → (.2637,.6092)` |
| MAIN | `(.2190,.7446)` | `(.5100,.7343)` | `(.4792) / (.5029)` | `(.3807,.3260)` | `(.3813,.2811)` | `(.2873,.6114) → (.4586,.6157)` |
| RIGHT | `(.4791,.7359)` | `(.7300,.7391)` | `(.4986) / (.4912)` | `(.5972,.3514)` | `(.5967,.3125)` | `(.5271,.6152) → (.6754,.6138)` |

All three arch openings and crowns are visible; no column crosses the hero (`x .559-.634`) or fire (`x .471`), and the dark lintel top band sits at y .05-.20 (upper-frame silhouette). The left/right arch feet are outside/near screen edges, giving the massive receding-arch read.

---

## 3. Ridge 768x432 (aspect 1.7778)

Current ridge override in `world.cpp:305-307`: `az .62f / el .64f / dist 12.8f` (fovY inherits 47°; target `0.7*hero + 0.3*companion`, `y = ridgeSurfaceHeightAt + 1.0`). At landscape it shrinks both figures to **12.9% / 13.6% H** (56 / 59 px) — below the 20–25% target. Modest zoom-in along the same SE diagonal:
```
az = 0.48f  (from 0.62f: still SE of crest, camRight=(.887,0,-.462), dot with v=(.486,-.874)=.839>0
             so ice s>0 stays frame-right; forwardXZ=(-.462,-.887), dot with -u=(-.874,-.486)=.848>0
             so view still recedes along the crest)
el = 0.50f  (from 0.64f: lowers eye to y 7.47, exposes more of the s>0 ice/abyss face)
dist = 9.4f (from 12.8f: 1.36x closer => figures ~19%/20% each, 25% union)
fovY unchanged 47°, ridge target formula unchanged.
```
`tgt=(0.9040,2.9141,0.6968)`, `eye(t=6)=(4.7568,7.4722,8.0975)`, `camRight=(.887,0,-.462)`, `camUp=(-.221,.878,-.425)`.

### Before / after bbox table — ridge 768x432

| Element | v13 (`az .62 / el .64 / dist 12.8`) | v15 proposed (`az .48 / el .50 / dist 9.4`) |
|---|---|---|
| Hero bbox | `x[.4797,.5111] y[.4282,.5571]` (24.1 × 55.7 px, **12.89% H**) | `x[.4700,.5138] y[.4051,.5910]` (33.6 × 80.3 px, **18.59% H**) |
| Companion bbox | `x[.5089,.5435] y[.4843,.6200]` (26.6 × 58.7 px, **13.58% H**) | `x[.5216,.5718] y[.4540,.6578]` (38.6 × 88.0 px, **20.38% H**) |
| Both figures union | `x[.4797,.5435] y[.4282,.6200]` (**19.19% H**) | `x[.4700,.5718] y[.4051,.6578]` (**25.27% H**) |
| Crest line `t=-8 → +6` | `(.382,.304) → (.650,.862)` | `(.316,.358) → (.790,.939)` |
| Ice shoulder `s=2` at `t=0 / +2 / +4` | `(.551,.780) / (.588,.868) / (.632,.973)` | `(.552,.908) / (.612,1.011) / (.687,1.142)` |
| Abyss `s=5` at `t=0 / +2 / +4` | `(.633,.757) / (.673,.836) / (.721,.929)` | `(.643,.864) / (.705,.950) / (.780,1.056)` |
| Cornice `mat4` item1 | `x[.3468,.8420] y[.2332,1.1987]` | `x[.2683,1.2603] y[.2980,1.5189]` |
| Ice strip `mat23` item2 | `x[.3621,.8232] y[.2502,1.3594]` | `x[.2870,1.2282] y[.3183,1.6975]` |
| Ice shelf+teeth `mat23` item11 | `x[.3644,.8222] y[.2109,.9839]` | `x[.2898,1.1129] y[.2472,1.0973]` |

The narrow diagonal snow crest runs from upper-left `(.316,.358)` to lower-right `(.790,.939)`, with the teal ice cliff and dark chasm (`s ≥ 2` projects below the crest line, y .65–1.0+) occupying the lower/right ~40% of the frame; both figures sit inside the 20–25% band (hero 18.6%, companion 20.4%, union 25.3%) with the rope between them. If strict ≥20% per figure is required, use `dist = 8.8f` (hero ~20.0%, companion ~21.8%, union ~27.0%), still keeping the ice/abyss diagonal intact.

---

## 4. Patch file and verification

`swarm-docs/r15_cam_patch.txt` touches **only** the four `CameraRig` default lines in `native/src/game/world.hpp` (16-20), the three ridge `cam.*` lines in `native/src/game/world.cpp` (305-307), and the one courtyard target-bias line (`world.cpp:905`). Total `8 + / 8 -`, zero other lines.

```
cd /root/After-Ash
git apply --check swarm-docs/r15_cam_patch.txt   -> PATCH_CHECK_OK (against master 4d5c6d1)
git apply --stat  swarm-docs/r15_cam_patch.txt   -> 2 files changed, 8 insertions(+), 8 deletions(-)
```
Patch was **not applied** to the working tree. Verified identical to `diff -u` of `HEAD` vs patched copies in `/tmp/opencode/r15patch/`.

### Notes / risks
- Negative `el` is intentional and physically consistent: `eyeY ≈ 0.79 m` is ~0.81 m above the local ground relief, i.e. a low-angle eye that matches Ref1's heroic upward read of the arches while keeping the fire in the lower frame.
- Brazier `mat7` width will be ~29% W with this camera; the planned v15 brazier shrink (hub 1.18→.68, stone ring r .64→.42) reduces it toward Ref1's ~0.5x hero width (~4% W).
- All numbers above use `t=6` breathe unless noted; breathe variation (sin(t*.21)*.012 on dist) moves hero height ≤0.4% and fire x ≤0.001 W.
- Courtyard companion still exists in the engine but is not relevant to this camera task; removing it (Ref1 has one hero) is outside this patch's camera-only scope.
