#pragma once
#include "core/math.hpp"
#include "core/rng.hpp"
#include "render/geometry.hpp"
#include "render/renderer.hpp"
#include "scene/fractal_tree.hpp"
#include <vector>

namespace aa {

/* v16 material slot contract with World::init / Renderer:
   24 = cold soft-edged ground snow patch (cold ambient multiply +
   dithered feathered alpha edge). Courtyard snow drifts/caps use this;
   elevated snow-tree snow loads stay on kMatSnow = 4. */
constexpr int kMatSnowPatch = 24;

struct DrawItem {
  Mesh mesh;
  Vec3 pos{0,0,0};
  Vec3 euler{0,0,0};
  Vec3 scale{1,1,1};
  /* materialId indexes World::materials */
  int materialId = -1;
  bool castShadow = true;
};

struct Collider { float x=0, z=0, r=0; };

struct Environment {
  std::vector<DrawItem> items;
  std::vector<Collider> colliders;
  Vec3 firePos{-0.55f, 0, 1.75f};
  /* banners: cloth meshes animated in game loop (vertex ripple) */
  struct Banner { int itemIndex=-1; Vec3 topPos{0,0,0}; };
  std::vector<Banner> banners;
  /* GPU-instanced foliage placement (8 floats/instance, see FoliageInstance
     in scene/fractal_tree.hpp). Additive data only: items, banners, colliders
     and material ids are unchanged so World needs minimal wiring. */
  std::vector<float> grassInstances;
  std::vector<float> weedInstances;
  std::vector<float> needleInstances;
};

/* Builds the Ref-1 courtyard: ground, rocks+drifts, 3 broken arches,
   wall stub, palisade+banners, campfire (ring/logs/tripod), distant
   silhouettes. Material ids are assigned by the builder in this order:
   0 ground, 1 stone, 2 stoneDark, 3 rock, 4 snow, 5 wood, 6 woodDark,
   7 iron, 8 banner; 24 kMatSnowPatch (cold soft-edged ground snow
   patch). World::init creates the matching Material array. */
Environment buildEnvironment(Rng& rng);

} // namespace aa
