#pragma once
#include <cstdint>

namespace aa {

/* splitmix64 stream — deterministic across platforms for given seed.
   All procedural generation must draw from an Rng seeded explicitly;
   never std::rand / time-based seeds (breaks shot reproducibility). */
struct Rng {
  uint64_t s = 0;
  explicit Rng(uint64_t seed = 0) : s(seed) {}
  void seed(uint64_t v){ s = v; }
  uint64_t next64(){
    uint64_t z = (s += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z>>30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z>>27)) * 0x94d049bb133111ebull;
    return z ^ (z>>31);
  }
  uint32_t next32(){ return (uint32_t)(next64()>>32); }
  float f01(){ return (float)((next64()>>11) * (1.0/9007199254740992.0)); }
  float range(float a, float b){ return a + (b-a)*f01(); }
  int irange(int a, int b){ return a + (int)(next64() % (uint64_t)(b-a+1)); }
  bool chance(float p){ return f01() < p; }
  float sign(){ return chance(.5f) ? -1.f : 1.f; }
};

} // namespace aa
