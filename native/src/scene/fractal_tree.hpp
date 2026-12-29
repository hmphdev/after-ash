#pragma once
#include "core/image.hpp"
#include "core/math.hpp"
#include "core/rng.hpp"
#include "render/geometry.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace aa {

/* Foliage instance layout: 8 floats per instance, two vec4 attributes with
   divisor 1 in FoliageSystem:
     posScale  = (x, y, z, height)
     tintPhase = (width, yaw, tint, phase)
   Shared by grass tufts, dry weeds and conifer needle/bough cards. */
struct FoliageInstance {
  Vec3 pos{0, 0, 0};
  float height = 0.25f;
  float width = 0.20f;
  float yaw = 0.f;
  float tint = 0.5f;  /* 0 = cool/shadow, 1 = warm/frosted */
  float phase = 0.f;  /* 0..1 wind/atlas variant phase */
};

inline void pushFoliageInstance(std::vector<float>& dst, const FoliageInstance& i) {
  dst.push_back(i.pos.x); dst.push_back(i.pos.y); dst.push_back(i.pos.z);
  dst.push_back(i.height);
  dst.push_back(i.width); dst.push_back(i.yaw); dst.push_back(i.tint);
  dst.push_back(i.phase);
}
inline void pushFoliageInstance(std::vector<float>& dst, Vec3 pos,
                                float height, float width, float yaw,
                                float tint, float phase) {
  pushFoliageInstance(dst, FoliageInstance{pos, height, width, yaw, tint, phase});
}

constexpr int kFractalTreeTiers = 3;

/* Deterministic fractal branching conifer, replacing the stacked snow cones.
   Tier 0 = full recursion, tier 1 = truncated growth with compensated boughs,
   tier 2 = far silhouette. All tiers share the same per-node Rng substreams,
   so the same node has the same draws at every tier and only its subtree
   truncates (author's phone-proven fractal_tree.cpp scheme).
   `bark` -> mat5/mat6 (wood bark), `snow` -> mat4 (cool snow load baked on
   upward-facing bough faces), `needleCards` -> FoliageSystem::Needles
   instances in local tree space (add tree pos/yaw before upload). */
struct FractalTreeSet {
  std::array<Mesh, kFractalTreeTiers> bark{};
  std::array<Mesh, kFractalTreeTiers> snow{};
  std::array<std::vector<float>, kFractalTreeTiers> needleCards{};
};

FractalTreeSet generateFractalTree(Rng& rng, float height);

/* CPU RGBA alpha-cutout atlases (2x2 variants, alpha-edge RGB dilation).
   Row 0 is v=0 (base of tuft/needle spray), so they upload directly with
   GL_UNPACK_FLIP_Y_WEBGL=false / no row flip. Colours are dilated into
   transparent texels so bilinear filtering + fwidth alpha never bleed a
   black fringe into the cutout. */
Image makeNeedleCutoutAtlas(uint64_t seed = 1337);
Image makeGrassCutoutAtlas(uint64_t seed = 7331);

} // namespace aa
