#pragma once
#include "core/math.hpp"
#include <string>

namespace aa {

/* Half-resolution horizon-based ambient occlusion (GTAO), GLES 3.00.
   Ported from the After Ash native engine kGtaoFS (horizon walk inspired by
   Jimenez et al., "Practical Real-Time Strategies for Accurate Indirect
   Occlusion" / XeGTAO), with Godot 3.x drivers/gles3/shaders/ssao.glsl LOW
   (8 taps) as design fallback. See swarm-docs/NOTICES-LIGHTING.md.

   Integration (3 calls):
     aa::GtaoPass ao;
     ao.init(&err);
     unsigned aoTex = ao.render(depthTex, invViewProj, camRight, camUp, sceneW, sceneH);
     // In the lit shader: sample aoTex with ao.aoScaleX()/aoScaleY() and
     // multiply ONLY the hemispheric ambient term (see applyChunk()/applyGtao).
     ao.shutdown();

   Output texture: GL_R8, half scene resolution (ceil(W/2) x ceil(H/2)),
   LINEAR + CLAMP_TO_EDGE, cleared to 1.0 (no occlusion) every render().
   There is no blur pass: the fixed 4-step-per-side horizon walk plus a static
   per-pixel hash angle keeps it temporally stable at 8 taps/pixel.

   Shader uniform contract for the GTAO pass (owned by GtaoPass, set in render):
     uniform sampler2D uDepth;     // unit 0, scene depth texture
     uniform highp mat4 uViewProj; // world -> clip (probe projection; inverse of invVP)
     uniform highp mat4 uInvVP;    // clip -> world
     uniform highp vec4 uParams;   // (strength, radius_m, falloff, 0)
     uniform highp vec2 uUvScale;  // (1,1) full depth texture
     uniform highp vec2 uSceneSize;// (sceneW, sceneH)
     uniform highp vec3 uCamRight; // camera right in world space
     uniform highp vec3 uCamUp;    // camera up in world space

   Lit-shader contract (see glslChunk()): declare
     uniform sampler2D uAo;        // aoTex (bind to a free unit)
     uniform highp vec2 uAoInvSize;// (aoScaleX(), aoScaleY())
   and call `aaGtaoFactor(vWorldPos, cameraPos)` around hemiAmb. */
struct GtaoPass {
  bool init(std::string* err = nullptr);
  void shutdown();
  bool ready() const { return prog_ != 0 && aoTex_ != 0; }

  /* Renders the AO pass. `depthTex` is the scene's depth texture (must be
     complete and attached to the scene FBO; sampled as a plain sampler2D).
     `invVP` is the clip-space -> world matrix corresponding to the drawn
     scene viewport. `camRight`/`camUp` are the camera basis in world space.
     Returns the AO texture id, or 0 on failure (caller keeps rendering
     unoccluded). Restores all modified GL state. */
  unsigned render(unsigned depthTex, const Mat4& invVP, const Vec3& camRight,
                  const Vec3& camUp, int sceneW, int sceneH);

  unsigned texture() const { return aoTex_; }
  unsigned fbo() const { return aoFbo_; }
  int width() const { return aoW_; }
  int height() const { return aoH_; }
  /* Multiply gl_FragCoord.xy by these to sample the half-res AO texture
     from a full-resolution lit shader. */
  float aoScaleX() const { return aoW_ > 0 ? 1.0f / float(aoW_) : 0.0f; }
  float aoScaleY() const { return aoH_ > 0 ? 1.0f / float(aoH_) : 0.0f; }

  void setRadius(float radiusMetres) { radius_ = radiusMetres; }
  void setStrength(float strength) { strength_ = strength; }
  void setFalloff(float falloff) { falloff_ = falloff; }

  /* Optional GLSL ES 3.00 helper chunk to splice into a lit fragment shader
     (after precision declarations). Uses the uniform contract above; fades
     AO out between 45 m and 60 m where a 1.2 m radius becomes sub-pixel. */
  static const char* glslChunk();

 private:
  bool resize(int aoW, int aoH, std::string* err);
  unsigned prog_ = 0;
  unsigned vao_ = 0;
  unsigned aoTex_ = 0;
  unsigned aoFbo_ = 0;
  int aoW_ = 0, aoH_ = 0;
  float radius_ = 1.2f;
  float strength_ = 0.85f;
  float falloff_ = 0.6f;
  int locDepth_ = -1, locVP_ = -1, locInvVP_ = -1, locParams_ = -1;
  int locUvScale_ = -1, locSceneSize_ = -1, locRight_ = -1, locUp_ = -1;
};

} // namespace aa
