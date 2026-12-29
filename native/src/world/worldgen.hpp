#pragma once
/* Pure seeded world generation contract — adapted from ashfall-native's
   engine/worldgen.h (one endless seeded world, pure function of seed+position,
   safe to call from any thread). No GL dependencies. */
#include "core/math.hpp"
#include <cstdint>

namespace aa {

constexpr float kChunkSize = 64.f; /* metres per streamed chunk */

/* Biome IDs. Snow is the first lookdev biome; plains/desert are prepared so
   the same PBR + material pipeline extends to other environments later. */
enum BiomeId {
  BIOME_SNOW = 0,
  BIOME_PLAINS = 1,
  BIOME_DESERT = 2,
};

struct Climate {
  float temp = 0.f;  /* -1 cold .. +1 hot */
  float moist = 0.f; /* -1 dry .. +1 wet */
  float cont = 0.f;  /* -1 sea .. +1 inland */
  float mount = 0.f; /* 0 flat .. 1 alpine */
};

/* Pure deterministic world function. Same seed + (x,z) ALWAYS gives the same
   climate, biome, height, river/trail masks and structure candidates. */
struct WorldGen {
  uint64_t seed = 12345;
  explicit WorldGen(uint64_t s = 12345) : seed(s) {}

  Climate climate(float x, float z) const;
  BiomeId biome(float x, float z) const;
  float height(float x, float z) const;    /* world-space metres, +Y up */
  Vec3 normal(float x, float z) const;     /* unit terrain normal */
  float riverMask(float x, float z) const; /* 0..1 channel, water at height 0 */
  float trailMask(float x, float z) const; /* 0..1 dirt trail ribbon */
  /* One structure candidate per 64m cell; type 0=none, 1=ruin arch,
     2=camp/fire, 3=standing stones, 4=broken wall. outPos is WORLD space. */
  bool structureAt(int cellX, int cellZ, Vec3& outPos, int& outType) const;
};

} /* namespace aa */
