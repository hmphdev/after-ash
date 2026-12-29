#pragma once
#include "core/math.hpp"
#include "core/rng.hpp"
#include <initializer_list>
#include <vector>
#include <cstdint>

namespace aa {

struct Mesh {
  std::vector<Vec3> pos;
  std::vector<Vec3> nrm;
  std::vector<Vec2> uv;
  std::vector<uint32_t> idx;
  bool empty() const { return pos.empty() || idx.empty(); }
};

/* All primitives centered at origin, +Y up, CCW front faces, UVs 0..1. */
Mesh makeBox(float w, float h, float d);
Mesh makeCylinder(float rTop, float rBottom, float h, int seg, bool openEnded=false);
Mesh makeSphere(float r, int wSeg, int hSeg);
Mesh makeCone(float r, float h, int seg, bool openEnded=false);
Mesh makeTorus(float R, float r, int radSeg, int tubSeg);
Mesh makePlane(float w, float d);            /* XZ plane facing +Y, centered */
Mesh makeDisc(float r, int seg);             /* XZ disc facing +Y */
Mesh makeQuad();                             /* XY unit quad facing +Z, -0.5..0.5 */
/* Icosahedron with coherent per-direction displacement (duplicated verts
   MUST move together by direction hash or the mesh tears into shards). */
Mesh makeRock(float r, Rng& rng, float flattenY=0.68f);

/* New gritty primitives (additive only; no existing RNG streams disturbed).
   All closed solids are convex, flat-shaded, CCW outward, UVs in 0..1. */
/* Irregular beveled/chipped slab (ice tooth or rubble), w x h x d, centered;
   segs = number of random chip/bevel planes (clamped 2..16). */
Mesh makeShatteredSlab(Rng& rng, float w, float h, float d, int segs);
Mesh makeShatteredSlab(float w, float h, float d, int segs, Rng& rng);
/* XY cloth strip facing +Z (centered, doubleSide-friendly), jagged hem and
   gentle pinned-top wind wave; UV u across width, v 0 bottom..1 top. */
Mesh makeTatteredBanner(Rng& rng, float w, float h);
Mesh makeTatteredBanner(float w, float h, Rng& rng);
/* Sharper, larger-facet fractured rock drop-in for makeRock: convex
   icosahedron cut by random cleavage planes + flat underside. */
Mesh makeShardRock(Rng& rng, float r, float flattenY=0.68f);
Mesh makeShardRock(float r, Rng& rng, float flattenY=0.68f);
/* Weathered chipped ashlar block: a box cut by deterministic corner/bevel
   fracture planes while keeping broad flat top/bottom bearing faces, with
   world-planar UVs matching makeBox. Convex, closed, CCW outward, flat shaded.
   All randomness comes from the local `rng` (caller's stream only if passed). */
Mesh makeChippedAshlar(Rng& rng, float w, float h, float d, int chips=10);
Mesh makeChippedAshlar(float w, float h, float d, Rng& rng, int chips=10);
/* Deterministic watertight facet chipping of an existing triangle mesh with
   ZERO Rng draws (so a caller's main Rng stream stays bit-identical). Splits
   every shared edge at a position-hash-jittered midpoint and nudges that
   midpoint along the adjacent face normals; shared edges get identical
   midpoints, so the solid never tears. `amount` is a fraction of edge length. */
Mesh chipFacets(const Mesh& src, uint64_t seed, float amount=0.055f);
/* Tapered cloth ribbon for flowing scarf tails / drapes: stations describe
   (x, y, z, halfWidth, halfThickness) along the drape in XY with a Z wave.
   Smooth accumulated normals, UV u across width, v along the strip. */
struct ClothStation { float x, y, z, hw, thick; };
Mesh makeClothStrip(std::initializer_list<ClothStation> st);
/* Reusable snow-cornice / icicle detail for ledges and cliff lips (local Rng
   only, no main-stream draws):
   `makeIcicleCluster` builds `count` tapered irregular icicles hanging down
   from y=0 across [-width/2,+width/2] (tips down to -drop), CCW watertight.
   `makeCorniceSlab` builds a thin chipped snow overhang, w x d x h, centred. */
Mesh makeIcicleCluster(Rng& rng, float width, float drop, int count);
Mesh makeCorniceSlab(Rng& rng, float w, float d, float h);
/* Weathered snow-laden conifer: two matching closed-solid meshes at origin,
   base at y=0, +Y up, CCW outward flat/faceted normals, UVs 0..1.
   `bark` -> mat5/mat6 (wood grain); `snow` -> mat4 (full snow PBR).
   All randomness derives from a local Rng seeded off `rng` (1 caller draw).
   Combined triangle count <= 6000. */
struct SnowTreeMesh { Mesh bark; Mesh snow; };
SnowTreeMesh makeSnowTree(Rng& rng, float height);

void appendMesh(Mesh& dst, const Mesh& src); /* concat, indices offset */
Mesh transformed(const Mesh& src, const Vec3& pos, const Vec3& eulerRad, const Vec3& scale);
Mesh merged(const std::vector<Mesh>& parts);

} // namespace aa
