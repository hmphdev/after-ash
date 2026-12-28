#pragma once
#include "scene/environment.hpp"
#include "core/rng.hpp"

namespace aa {

/* Deathzone snow ridge (IG Ref 2 / Ref 3): a narrow snow crest running
   diagonally NW-SE through the origin, a gentle dark slope on the
   camera-left foreground side (s < 0) and a steep exposed-ice wall
   falling away to frame-right (s > 0) for a camera south of the ridge
   looking north. Wind-blown snow / figures / lamp are World-side.
   Crest axis: endpoints A(-10,-6) -> B(8,4) in XZ, shifted parallel by
   the signed perpendicular offset of the origin so the axis passes
   exactly through (0,0) (A'(-10.19,-5.66), B'(7.81,4.34), |AB| = 20.59 m).
   For a world point p: t = dot(p-A', u)/|AB| along the crest,
   s = dot(p-A', v) signed lateral distance, u = normalize(B-A),
   v = (u.z, -u.x) in XZ (perpendiculars of a NW-SE axis are NE/SW;
   this sign puts the steep s>0 side to frame-right, per Ref 2).
   Analytic cross-section (v5 revision): crestH unchanged, falloffs
   tightened so the crest reads as a defined line from the south
   camera (el 0.75, dist 16):
     crestH(t) = lerp(0.8, 2.6, clamp(t,0,1))         (A' -> B')
     falloff(s) = s>=0 ? 7 * smoothstep(s/2.6)        (ice wall face)
                       : 1.5 * smoothstep(-s/6.0)     (gentle slope)
     h = crestH(t) - falloff(s) + crestSafeNoise
   Value noise now reaches up to (but not across) the approach band:
   its taper is 0 for |s| <= 1 m and reaches 1 by |s| = 2.5 m, the
   amplitude is capped by the local analytic falloff plus a small base
   (crest-distance penalty), and noise is negative-only outside the
   sealed band, so the mesh height is still a strict local maximum
   across s at s = 0 for every t (see noiseHeight in ridge.cpp).
   v6 revision: slope still rendered smooth/featureless blue in
   lamp-off with the 41x32 @ ~0.9 m grid (too coarse to catch the
   octaves at grazing moonlight), so the sheet is densified to
   73x57 @ 0.5 m and the flanks gain a fine third octave (~1.2 m,
   amplitude 0.07; total cap 0.85, still negative-only outside the
   sealed band). The sealed band stays purely analytic, so heights
   there (figures, origin) are unchanged vs v5.
   v7 revision (ice strip + slabs geometry only): the v6 slabs read as
   huge flat cyan planks leaning across frame-right (tops upslope of
   their bases, clearances to ~4.8 m above the local analytic slope,
   some verts at s < 0 across the crest), dwarfing the figures, and the
   ice band starting at s = 0.25 stole the snow crest edge. Strip now
   spans s in [0.6, 3.2]; slabs are smaller (w 0.45..0.85, h 1.5..3.0,
   th 0.16), placed lower on the wall (s 1.2..2.7) and more upright
   (tilt 0.35..0.85, i.e. fins hugging the wall). Crest/sealed band,
   slope grid/noise and rocks are unchanged.
   v8 revision (ice strip + slabs geometry only): with the along-crest
   camera the v7 ice wall was a faint dark edge and the slabs nearly
   invisible, so the geometry meets the new compromised camera halfway
   (larger azimuth, brighter mat 23): strip spans s in [0.45, 3.0]
   (11 cols @ 0.255, same +.035 offset, 49 t-rows) and slabs grow back
   up (w 0.55..0.95, h 2.0..3.4, th 0.18, s 1.0..2.6, tilt 0.45..0.95,
   same count and rng slots/order). Crest/sealed band, slope
   grid/noise and rocks are unchanged; seating heights invariant.
   v9 revision (cornice lip + strip/slab tuning): the v9 shot showed
   frame-right as a dark navy void -- strip/slabs too dark/far to
   read, no bright crest edge separating snow slope from ice drop.
   A snow cornice band (s in [-0.20, 0.45], 49x5, mat 4) now runs
   along the crest at analytic crest height +0.03 (noise-free shelf,
   finite-diff crest normal ~+Y), silhouetting the edge over the
   drop; the ice strip starts at s = 0.35 (tucks under the shelf;
   ~0.35 m separation on the shoulder, no z-fight) and slabs grow
   (w 0.65..1.05, h 2.2..3.6, s 0.85..2.45, tilt unchanged). Slope/
   noise/rocks/colliders/seating invariant (cornice draws no Rng).
   v11 revision (geometry/visibility only): with cam az .62/el .64
   the eye sits on the s<0 snow side, so the s>0 ice wall is behind
   the crest; v10's cornice shelf occluded ~94% of the already small
   ice band (227 visible ice px at t=2). Cornice widens to s in
   [-0.20, 0.55] (49x7) at crestH+0.045 (bright snow lip); strip
   spans s in [0.30, 2.0] with 14 s-columns (>=0.28 m below the
   shelf across the overlap, no z-fight); slabs move up to s
   0.55..2.0 and grow (w 0.75..1.15, h 2.6..4.0, tilt 0.30..0.75,
   same +upslope lean so the -Z face's +Y normal catches the teal
   sheen), centred 0.55*hgt above the shoulder and slid along +v
   only as needed to keep every corner at s >= 0.02. Rng slots and
   slope/noise/rocks/spires/colliders/seating stay invariant.
   v12 revision (teal ice cliff / jagged lip, geometry only):
   - cornice (item 1) keeps its s in [-0.20, 0.55] shelf at crestH+.045
     but gains deterministic along-t outer-lip undulation (0.25 m peak,
     within 0.12..0.28), a squared-sine scalloped droop (0.16 m, within
     0.12..0.25), and s-coordinate sine roughening (0.06 m, within
     0.04..0.08), tapered to 0 at s=-0.20; all tri Ny > 0 (min 0.60).
   - ONE new mat-23 DrawItem (item 11; items 11 -> 12, items 0..10
     unchanged in order/material): a fractured ice shelf with flat
     upward-facing facets (Ny > 0) spanning s in [0.25, 1.30] over
     t in [0.05, 0.95] with a tapered outer wing to s = 1.95 for
     t <= 0.35, lifted >= 0.20 m above the undulating cornice lip and
     >= 0.15 m above the strip (no z-fight); 16 faceted ice teeth
     along the lip (s 0.20..0.64, h 0.35..1.10, w 0.18..0.45,
     leaning downslope +s) plus 4 small overhang ice chunks with
     irregular angles. Zero Rng draws in the new item, so the entire
     slope/noise/rocks/spires/collider stream and seating are invariant.
   - latticeHash products are now unsigned (identical mod-2^32 bit
     pattern, removes signed-overflow UB that let GCC -O2 elide loop
     bounds in hash01).
   ridgeSurfaceHeightAt remains the analytic (noiseless) height and is
   exact for |s| <= 1 m, which covers both default figure positions
   (hero s = -0.17, companion s = -0.28 at t ~ 0.53..0.60). Heights
   there changed
   slightly vs v4 (gentle-slope shoulder is a little lower): hero
   (0.55,0.5) 1.882 -> 1.879 m (-2.9 mm), companion (-0.85,-0.15)
   1.746 -> 1.738 m (-7.8 mm), origin (0,0) 1.8189 m unchanged.
   Items (12): [0] slope grid mat 4 (castShadow=false; keep at index 0:
   World's draw loop never frustum-culls item 0, and its drawing reads
   item 0 as "the ground"; its mat-3/4 distance-LOD must NOT swap this
   item for a sphere in ridge mode),
   [1] cornice snow lip mat 4 (v12: s in [-0.20, 0.55] shelf at crestH
   +.045, roughened/undulating outer lip), [2] ice strip band mat 23
   (v11: s in [0.30, 2.0], 14 cols, tucked under the cornice edge),
   [3] merged ice slabs mat 23 (14 slabs; unchanged from v11),
   [4..8] rocks mat 3
   (colliders r*1.05; all shrunk to r <= 0.9 and moved off the crest
   walking line / camera foreground), [9..10] spires mat 2,
   [11] v12 fractured ice shelf + 16 teeth + 4 overhang chunks mat 23.
   Exact mat order: 4 4 23 23 3 3 3 3 3 2 2 23.
   firePos is {0,0,0} (unused; World treats the headlamp separately).
   No colliders on the slope.

   MATERIAL 23 (NEW id) — REQUIRED World integration before ridge mode:
   World::init currently builds materials.size() == 23 (ids 0..8 env,
   9..22 figures/rope). Append one teal-ice Material as index 23
   (e.g. linear teal albedoTint, roughness ~0.35; doubleSide=true
   recommended). Until materials.size() > 23 the mat-23 items are
   skipped harmlessly by the draw loop's bounds check; the snow slope,
   rocks and spires still draw. */
Environment buildRidge(Rng& rng);

/* Noiseless analytic heights (exact on the mesh for |s| <= 1 m, which
   covers figure placement near the origin). World places figures and
   the lamp anchor at ridgeSurfaceHeightAt(x, z). */
float ridgeCrestHeightAt(float x, float z);
float ridgeSurfaceHeightAt(float x, float z);

} // namespace aa
