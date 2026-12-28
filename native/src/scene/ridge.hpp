#pragma once
#include "scene/environment.hpp"
#include "core/rng.hpp"

namespace aa {

/* Deathzone snow precipice (IG Ref 2 / Ref 3, new refs p5 / p6 / p7):
   a narrow diagonal snow ledge runs NW-SE through the origin; a steep rocky
   snow slope rises on one side and a massive faceted teal ice cliff + dark
   navy abyss falls away on the other.
   Crest axis: endpoints A(-10,-6) -> B(8,4) in XZ, shifted parallel so it
   passes exactly through (0,0) (A'(-10.19,-5.66), B'(7.81,4.34),
   |AB| = 20.5913 m). For a world point p:
     t = dot(p-A', u)/|AB| along the crest, u = normalize(B-A) = (0.874,0.486);
     s = dot(p-A', v), v = (u.z,-u.x) = (0.486,-0.874).
   v20 precipice stations (s):
     [-0.50, +0.10]  flat walkable snow ledge at crestH(t) = lerp(0.8,2.6,t);
                     both figures (s=-0.161/-0.273) seat exactly on it;
     s > +0.10       steep rocky snow slope rising ~6.5 m (dark crags and
                     narrow snow bands, upper-right on screen);
     s < -0.50       sheer precipice: the snow sheet stops at the s=-0.50
                     lip, the mat-23 faceted ice cliff (apron + 9 broad
                     faceted columns + lip/end icicles + slabs) hangs 3.2-4.2 m
                     below it, and a fogged mat-2 abyss floor sits ~16 m down.
   The near end of the promontory is broken off at t = 0.76 (well behind
   the pair, who walk along -u from t ~= 0.60), so the lower-right foreground
   reads as dark abyss instead of a bright snow ramp.
   With the locked ridge camera (world.cpp az .48, el .50, dist 9.4) the eye
   stands on the s<0 precipice side looking back along -u: the ledge projects
   upper-left -> lower-right, with the ice cliff + abyss BELOW the diagonal
   and the rocky snow slope upper-right. See w20-ridge.md for the world.cpp
   camera knob (az ~1.35 with the precipice sign flipped) that mirrors this
   into p5's exact "/" diagonal.
   Crest-safe value noise (three octaves: 0.22/m, 0.22/m, 0.83/m) is sealed
   to 0 for |s| <= 1 m, tapered to full amplitude by |s| = 2.5 m and
   negative-only outside, so the analytic crest is exact near the figures.
   Items (15):
     [0] snow ledge + rising slope mat 4 (castShadow=false; keep at index 0:
         World's draw loop never frustum-culls item 0 and its distance-LOD
         must NOT swap this item for a sphere in ridge mode),
     [1] cornice snow ledge mat 4 (s[-.50,.10], t[-.03,.76], roughened lip),
     [2] continuous flat-faceted ice apron mat 23 (under the lip, t[-.03,.76]),
     [3] merged ice slabs mat 23 (14 broad fins on the cliff face),
     [4..8] rocks mat 3 (colliders r*1.05; unchanged from v12),
     [9..10] spires mat 2,
     [11] faceted hanging ice cliff + icicle teeth + chunks mat 23 (watertight
          CCW solids; s <= -0.229, never enters the walking corridor),
     [12] dark navy abyss floor mat 2 (y ~= -16, 96x96 m),
     [13] rocky wall + 10 crags mat 3 (upper-right rising slope),
     [14] narrow snow bands mat 4 (snow-dusted rock slope).
   Exact mat order: 4 4 23 23 3 3 3 3 3 2 2 23 2 3 4.
   firePos is {0,0,0} (unused; World treats the headlamp separately).
   No colliders on the slope.
   Zero Rng draws added before items 9/10: the 7 noise draws, 14 slab slots,
   5 rock slots and 2 spires keep the v12 stream, so all 5 colliders are
   byte-identical to v12. Figure seating changes by +3.5 mm (hero) /
   +9.5 mm (companion) vs v12 because the flat ledge no longer has the
   gentle-slope shoulder falloff at s=-0.16/-0.27.

   MATERIAL 23 (NEW id) — REQUIRED World integration before ridge mode:
   World::init builds materials[23] (teal ice) with ProceduralTextures
   iceAlbedo/iceNormal/iceRough, doubleSide=true, iceSheen=1.0.
   w20-ridge.md lists the recommended world.cpp lighting/color knobs. */
Environment buildRidge(Rng& rng);

/* Noiseless analytic heights (exact on the mesh for |s| <= 1 m, which
   covers figure placement near the origin). World places figures and
   the lamp anchor at ridgeSurfaceHeightAt(x, z). */
float ridgeCrestHeightAt(float x, float z);
float ridgeSurfaceHeightAt(float x, float z);

} // namespace aa
