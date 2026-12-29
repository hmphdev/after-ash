#pragma once
#include "core/image.hpp"
#include "core/math.hpp"
#include <cstddef>
#include <string>
#include <vector>

namespace aa {

/* Lighting snapshot mirrored to FoliageSystem::setLighting by World; no
   dependency on Renderer internals. Defaults match the locked lookdev rig. */
struct FoliageLighting {
  Vec3 moonDir{0.42f, 0.72f, 0.28f};
  Vec3 moonColor{0.32f, 0.42f, 0.58f};
  float moonIntensity = 1.35f;
  Vec3 skyAmbient{0.050f, 0.075f, 0.115f};
  Vec3 groundAmbient{0.010f, 0.012f, 0.018f};
  float ambientIntensity = 1.0f;
  Vec3 fogColor{0.010f, 0.019f, 0.034f};
  float fogDensity = 0.042f;
  float exposure = 1.25f;
  Vec3 firePos{-0.55f, 0.75f, 1.75f};
  Vec3 fireColor{1.0f, 0.48f, 0.15f};
  float fireIntensity = 0.f;
  float fireRange = 13.f;
  float maxDistance = 26.f;
};

/* Self-contained GLES 3.00 GPU-instanced alpha-cutout foliage.
   One shared crossed-quad card VBO/IBO, one static instance VBO per kind
   (vec4 posScale + vec4 tintPhase with divisor 1), one draw call per kind.
   Alpha masking discards ONLY inside these 3 programs; opaque scene programs
   keep early-Z / FPK. */
struct FoliageSystem {
  enum Kind : int { Grass = 0, Weed = 1, Needles = 2, KindCount = 3 };

  bool init(std::string* err = nullptr);
  void shutdown();

  void setLighting(const FoliageLighting& lighting) { lighting_ = lighting; }
  /* 8 floats per instance: x,y,z,height, width,yaw,tint,phase.
     Static upload; call again to replace all instances of a kind. */
  void upload(Kind kind, const std::vector<float>& instances);
  void uploadInstances(Kind kind, const std::vector<float>& instances) {
    upload(kind, instances);
  }
  std::size_t instanceCount(Kind kind) const {
    return (kind >= 0 && kind < KindCount) ? counts_[kind] : 0;
  }
  /* Call after renderer.beginFrame/clear and opaque scene draws.
     Saves/restores GL state so it never perturbs the renderer. */
  void draw(const Mat4& viewProj, const Vec3& camPos, float windTime, float gust);

  bool ready() const { return prog_[0] != 0; }

private:
  unsigned prog_[KindCount] = {};
  unsigned vao_[KindCount] = {};
  unsigned instVbo_[KindCount] = {};
  unsigned atlas_[KindCount] = {};
  unsigned cardVbo_ = 0, cardIbo_ = 0;
  std::size_t counts_[KindCount] = {};
  FoliageLighting lighting_;
  bool init_ = false;
#ifdef __ANDROID__
  /* w15-perf: cache uniform locations once per program (3 x 20 lookups
     per frame otherwise). */
  struct Locs {
    int atlas=-1, viewProj=-1, windTime=-1, gust=-1, windScale=-1;
    int camPos=-1, moonDir=-1, moonColor=-1, moonIntensity=-1;
    int skyAmbient=-1, groundAmbient=-1, ambientIntensity=-1;
    int fogColor=-1, fogDensity=-1, exposure=-1;
    int firePos=-1, fireColor=-1, fireIntensity=-1, fireRange=-1, maxDist=-1;
  } locs_[KindCount];
#endif

  bool buildProgram(Kind kind, std::string* err);
  void buildCardGeometry();
  unsigned uploadCutout(const Image& img) const;
};

} // namespace aa
