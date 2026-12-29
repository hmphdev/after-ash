#pragma once
/* One streamed 64m chunk of the endless world. Reuses After Ash's existing
   Mesh/DrawItem/Collider and material IDs (0 ground, 1 stone, 2 stoneDark,
   3 rock, 4 snow, 5 wood, 8 banner, 23 ice, 24 snow patch). */
#include "world/worldgen.hpp"
#include "scene/environment.hpp"
#include <vector>

namespace aa {

struct Chunk {
  int cx = 0, cz = 0; /* chunk indices; world origin = (cx*64, cz*64) */
  int lod = 0;        /* 0 = near/full, 1 = far/skyline */
  std::vector<DrawItem> items;  /* WORLD-space positions (pos already added) */
  std::vector<Collider> colliders; /* WORLD-space x,z,r */
  /* GPU-instanced foliage arrays, same 8-float/instance format as Environment */
  std::vector<float> grassInstances, weedInstances, needleInstances;
  Vec3 campfire{0, 0, 0};
  bool hasCampfire = false;
};

/* Deterministic, thread-safe pure builders — no GL calls. */
Chunk buildChunkTerrain(const WorldGen& gen, int cx, int cz, int lod);
void  addChunkStructures(const WorldGen& gen, Chunk& chunk);
void  addChunkScatter(const WorldGen& gen, Chunk& chunk);

/* Convenience: full chunk (terrain + structures + scatter). */
inline Chunk buildChunk(const WorldGen& gen, int cx, int cz, int lod) {
  Chunk c = buildChunkTerrain(gen, cx, cz, lod);
  if (lod == 0) {
    addChunkStructures(gen, c);
    addChunkScatter(gen, c);
  }
  return c;
}

} /* namespace aa */
