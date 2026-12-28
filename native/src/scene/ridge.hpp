#pragma once
#include "scene/environment.hpp"
#include "core/rng.hpp"

namespace aa {

/* Deathzone snow precipice (IG Ref 2 / Ref 3, new refs p5 / p6 / p7):
   a broad diagonal snow ledge runs NW-SE through the origin; a layered dark
   rocky snow slope rises on one side and a faceted teal ice cliff broken by
   dark rock buttresses + a navy abyss falls away on the other.
   Crest axis: endpoints A(-10,-6) -> B(8,4) in XZ, shifted parallel so it
   passes exactly through (0,0) (A'(-10.19,-5.66), B'(7.81,4.34),
   |AB| = 20.5913 m). For a world point p:
     t = dot(p-A', u)/|AB| along the crest, u = normalize(B-A) = (0.874,0.486);
     s = dot(p-A', v), v = (u.z,-u.x) = (0.486,-0.874).
   v23 precipice stations (s):
     [-0.50, +0.56]  broad flat walkable snow ledge (1.06 m) at
                     crestH(t) = lerp(0.8,2.6,t); both figures
                     (s=-0.161/-0.273) seat exactly on it; smooth snowy
                     shoulder continues to s ~= 0.72 +/- 0.10
                     (ridge-frame sheet, no world-grid staircase);
     s > +0.50       CONNECTED layered dark mat-3 mountain wall (85x37 shared
                     jittered (t,s) grid, 4 stepped angular rock faces + 4
                     embedded angular rock ribs, 4 moon-tilted dark-blue-grey
                     strata facet tones with ~40% moon-grazed midtone faces)
                     rising off the top/right frame edge; a broad connected
                     mat-4 snow shoulder just above the ledge plus 4 elongated,
                     diagonally drifting snow ribbons/gullies with jagged
                     tapered tips and 8 elongated dark rock outcrops breaking
                     through (shared wall grid +0.040..0.065 m, never floating)
                     leave ~65% of the mountain face as dark textured rock
                     (p5/p7), replacing v24's 49-tile checkerboard;
     s < -0.50       sheer precipice: the snow sheet terminates at the s=-0.50
                     lip; cornice lip and mat-23 ice apron share one lip height
                     function lipYAt() with a 2 cm overlap (no black seam);
                     the ice apron and 5 faceted ice columns yield to 4 dark
                     mat-3 rock buttresses sharing the same lip edge, giving
                     p5/p7's alternating teal ice / dark rock cliff faces;
                     a fogged mat-2 abyss floor sits ~16 m down.
   Both ends of the snow sheet are cut (t in [-0.035, 0.73]), removing v20's
   giant smooth white slab in the upper-left and keeping the lower-right
   foreground dark abyss with lower-band snow < 1%.
   With the locked ridge camera (world.cpp az .48, el .50, dist 9.4) the eye
   stands on the s<0 precipice side looking back along -u: the ledge projects
   upper-left -> lower-right, with the ice/rock cliff + abyss BELOW the
   diagonal and the rocky snow slope upper-right. See w20-ridge.md for the
   world.cpp camera knob (az ~1.35 with the precipice sign flipped) that
   mirrors this into p5's exact "/" diagonal.
   Crest-safe value noise (three octaves: 0.22/m, 0.22/m, 0.83/m) is sealed
   to 0 for |s| <= 1 m, tapered to full amplitude by |s| = 2.5 m and
   negative-only outside, so the analytic crest is exact near the figures.
   Items (15, exact mat order unchanged):
     [0] ridge-frame snow ledge + snowy shoulder mat 4 (castShadow=false; keep
         at index 0: World's draw loop never frustum-culls item 0 and its
         distance-LOD must NOT swap this item for a sphere in ridge mode),
     [1] cornice snow ledge mat 4 (s[-.50,.56], t[-.035,.73], non-negative lip),
     [2] flat-faceted ice apron mat 23 (under the shared lip, segmented around
         the 4 rock buttresses),
     [3] merged ice slabs mat 23 (14 broad fins on the cliff face),
     [4..8] rocks mat 3 (colliders r*1.05; unchanged from v12),
     [9..10] spires mat 2,
     [11] faceted hanging ice cliff (5 columns + icicle teeth + chunks) mat 23
          (watertight CCW solids; s <= -0.232, never enters the corridor),
     [12] dark navy abyss floor mat 2 (y ~= -16, 96x96 m),
     [13] connected layered dark mountain wall (85x37 jittered grid, 4 moon-tilted
          dark-blue-grey strata facet tones, 4 stepped angular rock faces + 4
          embedded rock ribs) + 4 watertight CCW rock buttresses mat 3,
     [14] connected wind-swept mat-4 snow shelf (broad shoulder above the ledge
          + 4 elongated diagonal snow ribbons/gullies with jagged tapered tips
          and 8 dark rock outcrops breaking through) on the exact wallVertex()
          grid (+0.040..0.065 m above the +/-5 cm rock jitter, 4 connected
          components, varied drift facet normals; no checkerboard or floating caps).
   Exact mat order: 4 4 23 23 3 3 3 3 3 2 2 23 2 3 4.
   firePos is {0,0,0} (unused; World treats the headlamp separately).
   No colliders on the slope.
   Zero Rng draws added before items 9/10: the 7 noise draws, 14 slab slots,
   5 rock slots and 2 spires keep the v12 stream, so all 5 colliders are
   byte-identical to v12. Items 13/14 are deterministic hash01-only (the 10
   v21 crag Rng slots were removed at the end of the stream). Figure XZ and
   seating Y are unchanged from v20 (hero 1.882205, companion 1.747630,
   origin 1.818951).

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
