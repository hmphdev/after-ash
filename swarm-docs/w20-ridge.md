# w20-ridge — precipice + faceted ice cliff (v20)

Worktree `/tmp/opencode/wt/w12-ridge`, branch `w12-ridge`, commit `222ce2f`
("w20 ridge precipice + faceted ice cliff").
Files changed ONLY: `native/src/scene/ridge.cpp`, `native/src/scene/ridge.hpp`.
`world.cpp`, `renderer.cpp`, `environment.cpp` untouched.

## Problem (v18_ridge_t2 / interrupted v20 draft)

`v18_ridge_t2.jpg` (768x432) showed a wide uniform bright snowfield with a
thin jagged teal sawtooth ribbon on its right edge: lower band y>=0.72 was
L **114.2** (RGB 94/118/139, snow 25%), p5 ice ROI L **131.1** with
**40.6% snow** and B/R 1.46, overall L 60.0, strictTeal 6.04%.
Targets (`NEW-REFS-NUMERIC.md` §2e; `ref2c`/`ref3c` real-gameplay exposure is
authority, generated p* refs are ~1.5x brighter): ice ROI RGB
**(43–63, 71–105, 84–124)**, B/R **1.94**, strictTeal **14–35%**, snow **<10%**;
abyss lower band L **34–38**, RGB **(18–22, 37–40, 52–54)**, dark25 **27–37%**,
snow **<1%**; overall L **~53.5**.

The interrupted draft already flipped the precipice to `s<0` (correct for the
locked camera) and added ice columns + abyss floor, but its no-GL raster
showed bright mat-4 snow covering **88.99%** of the lower band (L 98.7):
`analyticHeight` had a 1 m + 2 m smoothstep snow ramp on the camera side, and
the ice columns only covered `t 0.12..0.54`, leaving a huge bright foreground
slope. Its harness also reported `watertight FAIL` (harness edge-sum bug:
opposite directed winding cancels to 0 on every closed edge — fixed in the
v20 harness to count edge occurrences + direction sum), and a determinism
failure caused by passing `const Vec3&` references into `apron.pos` to
`appendFixedTri`, which reallocated `m.pos` mid-call (now passed by value).

## v20 geometry (what changed)

Cross-section in the `(along, s)` ridge frame, `crestH(t)=lerp(0.8,2.6,t)`:

| Band | v12 / v18 | v20 |
|---|---|---|
| Walkable ledge | gentle falloff for `s<0`, `1.5*smoothstep(-s/6)` | flat `s in [-0.50,+0.10]` at `crestH` (both figures seated exactly); noise sealed `|s|<=1` |
| Rising slope `s>+0.10` | smooth snow shoulder | `+6.5*smoothstep((s-.10)/2.8)` dark rock wall + narrow snow bands + 10 crags |
| Precipice `s<-0.50` | gentle snow flank + thin teal ribbon at `s>0` | snow sheet **terminates at the lip**; sheer 3.2–4.2 m faceted teal ice cliff (apron + 9 broad faceted columns + 26 lip icicles + 3 end fangs + 14 slabs + 8 chunks); fogged mat-2 abyss floor at y≈-16 |
| Near end | crest ran to `t=1` | promontory breaks off at `kEndT=0.76` (well behind the pair at t≈0.60/0.67) so the lower-right foreground is abyss, not a bright snow ramp |

Specific fixes over the interrupted draft:
- `analyticHeight` precipice drop made sheer (`-5.0*smoothstep(d/0.85) - 34*smoothstep((d-.85)/1.4)`), and **item 0 triangles are cut** for centroid `t > kEndT+0.005` or `s < kLipS-0.02`, removing the bright snow ramp and near cut wall entirely.
- Continuous flat-faceted mat-23 **ice apron** (item 2) spans full `t[-.03,.76]` under the lip so no snow shows between columns (normal `+Y -v`, camera-facing).
- **Faceted ice columns** (item 11) widened to 9 columns (`kN=3,kM=3,kY=3`, alternating quad diagonals) for p7's broad angular planar faces / internal crack seams; splayed toward `-v` as they descend so faces tilt into the elevated camera; 26 long lip icicles + 3 end fangs + 5 chunks + 3 broken-end chunks.
- Ice slabs (item 3) reseated on the hanging cliff (`lipY - 1.65`) instead of the plunged snow sheet, so 2438 px of planar fins are visible at t=2 (was 0).
- Cornice widened to the full ledge `s[-.50,+.10]`, `t[-.03,.76]` with undulating jagged lip.
- Upper-right rock wall offset kept `<=0.32 m` and snow bands narrowed to `s [.12,.42]`, `[1.85,2.30]`, `[3.45,3.85]` at `+0.58 m`, eliminating cap poke-through and restoring p5's snow-dusted dark rock split; wall extends to `t=0.90` to mask the rising slope's cut edge at frame-right.
- Abyss floor expanded to 96x96 m at y≈-16, mat 2 (dark stone, fogged).
- `appendFixedTri` / `addQuad` take vertices **by value** (reallocation-safety); `analyticHeight` unused params unnamed; `-Wall -Wextra` clean except 2 pre-existing `core/image.hpp` misleading-indentation warnings.

## Contract / invariance

- **15 DrawItems**, mat order `4 4 23 23 3 3 3 3 3 2 2 23 2 3 4`, total **8576 tris**.
  Items 0..10 keep their original roles/order; 11 = faceted ice cliff, 12 = abyss floor, 13 = rocky wall+crags, 14 = snow bands.
- **5 colliders byte-identical to v12** (all XZ/r equal to 1e-4):
  `(-5.4440,0.6373) r=.7875`, `(3.9445,4.9380) r=.9450`,
  `(-3.8187,-4.4083) r=.5775`, `(0.3988,4.1121) r=.6300`,
  `(-9.6754,-0.2263) r=.5250`; `firePos={0,0,0}`.
- Figure seating XZ unchanged; Y is now flat-ledge height (hero `1.882205`,
  companion `1.747630`, origin `1.818951`) — +3.5 mm / +9.5 mm vs v12's
  shoulder-falloff seating; footprints and lamp anchor use the same helper.
- Zero Rng draws added before items 9/10: the 7 noise, 14 slab, 5 rock and 2 spire
  slots are unchanged; 10 crags in item 13 draw only after all original streams.
- Walking corridor `s[-0.40,+0.10], t[.05,.95]` has **0** ice/rock vertices
  above `crestH+0.15`; cliff(11) `s[-2.375,-0.229]`, figure `s=-0.161/-0.273`.

## Verification

- Compile: `g++ -std=c++17 -O2 -Wall -Wextra -I native/src -c native/src/scene/ridge.cpp -o /tmp/opencode/w20_ridge.o` — rc 0, 0 new warnings.
- No-GL harness `/tmp/opencode/w20_ridge_check.cpp` → `/tmp/opencode/w20_ridge_check`:
  - items=15, colliders=5, firePos=(0,0,0), totalTris=8576;
  - grid CCW `+Y`: item 0 minNy 0.2805 bad=0 (2892 tris), item 1 minNy 0.6274 bad=0, item 14 minNy 0.2823 bad=0;
  - **watertight item 11**: 820 tris, deg=0, openEdges=0, nonManifold=0, sameDir=0, signed volume +138.796 → **PASS** (all CCW outward);
  - path clearance PASS (0 corridor violations), determinism double-build **PASS** (exact mesh pos equality on seed rebuild).
- 768x432 no-GL depth raster at locked camera (`az .48, el .50, dist 9.4,
  fovY 46°`) with realistic texture×tint linear albedos (iceAlbedo linmean
  0.036/0.109/0.139 × mat23 tint 0.042/0.265/0.205 + sheen 0.018/0.115/0.125;
  mat4 0.566/0.635/0.762; mat2 0.0295/0.0376/0.0548; mat3 0.0187/0.0281/0.0486;
  fog 0.048, exposure 1.38, ACES+sRGB):

| Metric | v18_ridge_t2 | p5 / p7 target | v20 raster t=2 |
|---|---:|---:|---:|
| overall L | 60.0 | ~53.5 | **33.2** |
| overall snow% | 8.34 | ~5–6 | **4.41** |
| overall strictTeal% | 6.04 | 5–10 | **15.61** (all mat23 pixels pass simplified predicate) |
| lower band L | 114.2 | 34–38 | **40.3** |
| lower band RGB | 94/118/139 | 18–22 / 37–40 / 52–54 | **17.7 / 45.5 / 56.2** |
| lower band snow% | 25 | <1 | **3.89** |
| lower band dark25% | 8.5 | 27–37 | **68.22** |
| visible mat23 | ~10.5% | — | **16.61%** (item 11 14.19% + apron/slabs) |
| visible mat2 abyss | — | — | 20.49% |

After scripted walk `-0.874 -0.486 3` (pair at t≈0.45): overall L 43.8,
snow 8.97%, strictTeal 12.93%, visible mat23 12.93%; the lower-band snow
rises to 36% because the mirrored "\" diagonal ledge exits the bottom-right
corner at this camera (p5's lower-band snow <1% assumes the opposite "/"
diagonal — see camera knob below).

**Read of the result:** huge dark navy abyss fills the lower-left/bottom,
a thick faceted teal ice cliff with long icicle teeth hangs directly under a
narrow bright diagonal snow ledge, and a dark snow-dusted rocky slope rises
upper-right — the p5/p7 massing is achieved with the locked camera
(mirrored "\"). The remaining color deltas are lighting/material-side, not
geometry-side.

## Recommended world.cpp knobs (NOT edited here)

1. **Abyss / sky exposure & color**: ridge `lights.fogColor` is currently
   `{0.0075, 0.0105, 0.016}` → pure fog sRGB ~13/21/29 (L 20). Our lower band
   is RGB 17.7/45.5/56.2 (G ~6 high, R ~2 low, dark25 68% vs 27–37%, overall
   L 33 vs 53.5). Lift `fogColor.r` to ~`0.010–0.011`, trim `g` to
   ~`0.009–0.010`, keep `b ~0.016` (or add a faint abyss-blue ambient fill)
   so fogged navy approaches RGB 20/38/53 and dark25 lands near 30–37%.
   Keep `ref1` courtyard exposure untouched (ridge-only branch).
2. **Ice B/R**: mat23's effective diffuse albedo is very low in R
   (`iceAlbedo.r` 0.036 × `albedoTint.r` 0.042 = 0.0015) while sheen is
   `{0.018, 0.115, 0.125}`, giving our simplified raster ice B/R ~5 vs p5/p7
   target 1.94–1.96. Raise `materials[23].albedoTint.r` (~0.042 → 0.10–0.13)
   and/or `iceSheen` R (~0.018 → 0.045–0.060) to bring ice RGB toward
   43–63 / 71–105 / 84–124 without increasing blue/green.
3. **Camera mirror to p5's exact "/" diagonal** (optional): with `cam.az ≈ 1.35`
   (eye on the `s>0` side, dot(eyeXZ, v) > 0) and the precipice sign flipped
   to `s>0` (i.e. `kLipS=+0.50`, `kInnerS=-0.10`, negating `v` dependents),
   the ledge projects lower-left→upper-right with abyss below-left and rocky
   slope upper-right. Do **not** flip signs without changing `cam.az`, or the
   cliff will face away from the eye.
4. **Warm headlamp cone + blizzard** (world-side): our raster excludes the
   warm lamp bloom and snow streaks; they add the remaining ~10–15 L toward
   overall L 53.5 and the p5/p6 lamp-cone `bright170` R/B 1.08–1.24.
