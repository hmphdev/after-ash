#pragma once
#include <string>

namespace aa {

/* HDR bloom + ACES tonemap + FXAA + atmospheric height fog, GLES 3.00.
   Sources (see swarm-docs/NOTICES-LIGHTING.md):
   - Bloom: ARM opengl-es-sdk-for-android samples/tutorials/Bloom/jni/Native.cpp
     (MIT): 1/4-res luminance bright-pass + separable 6-tap Gaussian
     (0.2270270270 / 0.3162162162 / 0.0702702703 at +/-1, +/-2, +/-3 texels),
     with a second 1/8-res scale added on desktop.
   - Tonemap: Godot 3.x drivers/gles3/shaders/tonemap.glsl tonemap_aces_fitted
     (MIT, from BakingLab ACES.hlsl) + cheap Narkowicz ACES variant.
   - FXAA: Filament filament/src/materials/antiAliasing/fxaa/fxaa.fs
     (Apache-2.0 / NVIDIA FXAA 3.11 BSD, G3D patches, ES3-hardened console path).
   - Fog: Filament shaders/src/surface_fog.fs (Apache-2.0, closed-form
     Beer-Lambert height fog) + Godot 3.x scene.glsl height fog (MIT)
     + three.js r180 Sky.js (MIT, analytic Rayleigh/Mie night horizon glow).

   Integration (3 calls + splice two chunks):
     aa::PostFx fx;
     fx.init(&err);
     unsigned outTex = fx.render(sceneTex, w, h, exposure, bloomStrength,
                                 fxaaStrength, time);  // final FBO ready to blit
     fx.shutdown();
   Splice fx.acesChunk() and fx.fogChunk() into kSolidFS / kSolidFSMobile
   (after precision declarations). They are prefixed (aa*) and do not redefine
   PI or any Renderer symbol.

   `sceneTex` contract:
     By default linear HDR (RGBA8 or RGBA16F): bright-pass threshold is applied
     to `sceneTex * exposure`, then everything is exposure-scaled, ACES-fitted
     tonemapped and sRGB-encoded into an RGBA8 LDR target, then FXAA runs on
     that display-space target (correct for FXAA 3.11).
     Call setInputIsDisplay(true) if the scene is already ACES+sRGB encoded
     (as in the stock After Ash renderer): the bright-pass uses the raw 0.9
     threshold, bloom is added in display space, and ACES/sRGB are skipped.
   Optional HDR bloom targets (GL_RGBA16F) are enabled when
   GL_EXT_color_buffer_float is present and setHdrEnabled(true); otherwise
   RGBA8 is used (no desktop-only extensions required).
*/
struct PostFx {
  bool init(std::string* err = nullptr);
  void shutdown();
  bool ready() const { return progComposite_ != 0 && progFxaa_ != 0; }

  /* Full post chain. Returns final display-ready RGBA8 texture id (or 0 on
     failure). `finalFbo()` is bound to that texture for glBlitFramebuffer.
     exposure: linear exposure multiplier (ignored when inputIsDisplay).
     bloomStrength: additive bloom weight (0 = off).
     fxaaStrength: 0 = off, 1 = full FXAA console blend.
     time: animation phase used only for 1/255 debanding dither.
     Restores all modified GL state (FBO, viewport, active texture, program,
     VAO, blend/depth/cull/scissor). */
  unsigned render(unsigned sceneTex, int w, int h, float exposure,
                  float bloomStrength, float fxaaStrength, float time);

  unsigned finalTexture() const { return final_.tex; }
  unsigned finalFbo() const { return final_.fbo; }

  static const char* fogChunk();
  static const char* acesChunk();

  void setInputIsDisplay(bool v) { inputIsDisplay_ = v; }
  bool inputIsDisplay() const { return inputIsDisplay_; }
  void setHdrEnabled(bool v) { wantHdr_ = v; }
  bool hdrActive() const { return hdr_; }
  void setBrightThreshold(float v) { brightThreshold_ = v; }

 private:
  struct Target { unsigned tex = 0, fbo = 0; int w = 0, h = 0; };
  bool makeTarget(Target& t, int w, int h, bool hdr, std::string* err);
  void freeTarget(Target& t);
  bool resize(int w, int h, std::string* err);

  unsigned progBright_ = 0, progBrightDisplay_ = 0, progBlur_ = 0;
  unsigned progComposite_ = 0, progCompositeDisplay_ = 0, progDown_ = 0, progFxaa_ = 0;
  unsigned vao_ = 0;
  Target bloomA_, bloomB_, bloomQ_, bloomQ2_, ldr_, final_;
  bool inputIsDisplay_ = false;
  bool wantHdr_ = true;
  bool hdr_ = false;
  float brightThreshold_ = 0.9f;
};

} // namespace aa
