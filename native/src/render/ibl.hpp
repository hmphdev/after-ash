#pragma once
#include "core/math.hpp"
#include <string>

namespace aa {

/* Procedural night-sky image-based lighting, GLES 3.00.
   Generates a 64^2-per-face cubemap of the After Ash night palette, then
   GGX-importance-prefilters it into a compact cubeUV/PMREM-style 2D atlas
   (3 x 2 cube faces per roughness level, 5 levels stacked vertically,
   96 x 320 RGBA8 with gamma-2.0 encoding for dark-sky precision).

   Sampling needs ONE bilinear texture fetch (two at a fractional roughness
   level) and NO DFG LUT: the split-sum DFG terms (dfgA, dfgB) come from
   Karis' analytic GGX approximation. GLSL adapted from three.js r180
   cube_uv_reflection_fragment.glsl.js + envmap_physical_pars_fragment.glsl.js
   (MIT), prefilter from glTF-Sample-Renderer ibl_filtering.frag (Apache-2.0)
   and Godot 3.x cubemap_filter.glsl (MIT). See NOTICES-LIGHTING.md.

   Integration (3 calls):
     aa::IblEnv ibl;
     ibl.init(&err);                       // builds the atlas once at startup
     ibl.bindUniforms(progSolid);          // after glUseProgram(progSolid)
     // splice ibl.glslChunk() into kSolidFS / kSolidFSMobile and call
     // getIBLIrradiance(worldN), getIBLRadiance(worldV, worldN, rough),
     // getIBLDfg(NoV, rough) in the ambient/IBL branch.
     ibl.shutdown();

   Shader uniform contract for glslChunk() (all set by bindUniforms()):
     uniform highp sampler2D uIblEnvMap;  // envTexture(), bound to unit envUnit() (default 0)
     uniform mediump float uIblIntensity; // linear multiplier, default 1.0
     uniform mediump float uIblYaw;       // env rotation around world Y (radians), default 0.0
   The chunk expects WORLD-SPACE normal and viewDir (viewDir = normalize(camPos - worldPos)).
   If the lit shader uses unit 0 for something else, call setEnvUnit(n) before
   bindUniforms(), or bind the sampler manually to any unit.
*/
struct IblEnv {
  bool init(std::string* err = nullptr);
  void shutdown();
  bool ready() const { return envTex_ != 0; }

  unsigned envTexture() const { return envTex_; }
  static const char* glslChunk();

  /* Sets uIblEnvMap (sampler unit), uIblIntensity and uIblYaw on `prog`.
     Does NOT call glUseProgram (caller does). Sampler unit is envUnit(). */
  void bindUniforms(unsigned prog);

  void setEnvUnit(int unit) { envUnit_ = unit; }
  int envUnit() const { return envUnit_; }
  void setIntensity(float intensity) { intensity_ = intensity; }
  float intensity() const { return intensity_; }
  void setYaw(float yawRad) { yaw_ = yawRad; }
  void setMoonDir(const Vec3& dir) { moonDir_ = dir.normalized(); }
  void setFireDir(const Vec3& dir) { fireDir_ = dir.normalized(); }

  /* Atlas geometry (also compiled into glslChunk()). */
  static constexpr int kFaceSize = 32;
  static constexpr int kLevels = 5;
  static constexpr int kAtlasW = 3 * kFaceSize;
  static constexpr int kAtlasH = 2 * kFaceSize * kLevels;

 private:
  unsigned envTex_ = 0;
  int envUnit_ = 0;
  float intensity_ = 1.0f;
  float yaw_ = 0.0f;
  Vec3 moonDir_{0.42f, 0.72f, 0.28f};
  Vec3 fireDir_{0.0f, 0.0f, -1.0f};
};

} // namespace aa
