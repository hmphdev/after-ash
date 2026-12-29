#pragma once
/* Chunk ring cache: owns built Chunk objects around the player, builds a
   limited number per frame, reports added/removed keys for GPU upload/evict.
   Pure CPU — the GL thread (World) uploads GpuMeshes from added chunks. */
#include "world/chunk.hpp"
#include <map>
#include <vector>

namespace aa {

struct ChunkKey {
  int cx = 0, cz = 0;
  bool operator<(const ChunkKey& o) const {
    return cx != o.cx ? cx < o.cx : cz < o.cz;
  }
};

class ChunkCache {
public:
  void init(WorldGen g, int radiusChunks = 3);
  void shutdown();
  /* Call each frame: queues nearest missing chunks (up to buildBudget),
     evicts chunks outside radius+1, fills added()/removed(). */
  void update(float playerX, float playerZ, int buildBudget = 1);
  const Chunk* get(int cx, int cz) const;
  const std::vector<ChunkKey>& added() const { return added_; }
  const std::vector<ChunkKey>& removed() const { return removed_; }
  const WorldGen& gen() const { return gen_; }
  int radius() const { return radius_; }

private:
  WorldGen gen_;
  int radius_ = 3;
  std::map<ChunkKey, Chunk> chunks_;
  std::vector<ChunkKey> added_, removed_;
};

} /* namespace aa */
