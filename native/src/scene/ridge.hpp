#pragma once
#include "scene/environment.hpp"
#include "core/rng.hpp"

namespace aa {

/* Deathzone snow precipice (IG Ref 2 / Ref 3, refs p5 / p7 / p10),
   w15-ridge-geo rebuild for the high-angle "/" diagonal camera
   (az -1.40, el 0.70, dist 13.0 in 4:5 portrait):
   crest axis A'(-10.19,-5.66) -> B'(7.81,4.34), |AB| = 20.5913 m;
   u = (0.874,0.486), v = (0.486,-0.874); s > 0 rises into the rocky mountain
   wall, s < 0 is the faceted ice precipice + abyss.
   Long-wavelength curvature (lateral bend +/- ~0.7 m, vertical arch +/- ~1 m
   over 20-40 m) is sealed around the figure corridor (along ~= 12.4 m) so
   figure seating / walking collision stay exact. Ridge t spans [-1.5, +2.5]
   (82 m) so both ends leave the frame / dissolve into fog.
   Walkable snow band ~0.93 m wide [lipSAt, innerSAt] with a narrow wind-
   carved sastrugi shoulder to sMaxAt; the mountain wall uses a continuous
   0..1 feathered snow coverage field (~12-20% wall coverage, >=2-cell soft
   transition, blended rock<->snow normals) instead of a binary 0/1 mask.
   The ice cliff drops ~9 m with 8 polygonal facet rings, 5x4x5 faceted ice
   columns with crack seams, clustered 0.6-3 m icicle curtains and 11 dark
   rock buttresses; the stepped canyon floor sits at -30..-45 m with 2-3
   terrace shelves; 4 receding ridge/plateau bands (~30/60/110/180 m) with
   faint broken-arch/pier silhouettes step lighter toward fogColor.
   Items (15, exact mat order 4 4 23 23 3 3 3 3 3 2 2 23 2 3 4 unchanged):
     [0] ridge-frame curved snow ledge + sastrugi shoulder mat 4,
     [1] cornice snow ledge mat 4 (shares lipYAt with the ice apron),
     [2] deep 8-ring polygonal ice apron mat 23,
     [3] merged ice slabs mat 23 (14 rng slots unchanged),
     [4..8] rocks mat 3 (colliders r*1.05; 5 colliders unchanged),
     [9..10] layered distant ridge/plateau bands + broken piers mat 2,
     [11] faceted hanging ice cliff + clustered icicles + ice chunks mat 23,
     [12] stepped dark canyon floor mat 2,
     [13] connected layered dark mountain wall + 11 rock buttresses +
          scattered shoulder stones mat 3,
     [14] continuous feathered snow coverage on the exact wall grid mat 4.
   firePos is {0,0,0} (unused; World treats the headlamp separately).
   No colliders on the slope. All generation deterministic from seed.
   MATERIAL 23 (id unchanged) — World builds materials[23] (teal ice). */
Environment buildRidge(Rng& rng);

/* Noiseless analytic heights (exact on the mesh inside the walkable band,
   which covers figure placement near the origin). World places figures and
   the lamp anchor at ridgeSurfaceHeightAt(x, z). */
float ridgeCrestHeightAt(float x, float z);
float ridgeSurfaceHeightAt(float x, float z);

} // namespace aa
