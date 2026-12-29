#pragma once
#include "core/math.hpp"
#include "core/image.hpp"
#include "render/geometry.hpp"
#include "render/gtao.hpp"
#include "render/ibl.hpp"
#include "render/postfx.hpp"
#include <vector>
#include <unordered_map>
#include <string>
#include <cstdint>

namespace aa {

struct Material {
  Vec3 albedoTint{1,1,1};
  float roughness = 1.f;
  float metallic = 0.f;
  float normalScale = 1.f;
  bool hasMap = false, hasNormal = false, hasRough = false;
  unsigned map = 0, normal = 0, rough = 0; /* GL texture ids (owned by TextureStore) */
  bool doubleSide = false;
  float opacity = 1.f;       /* <1 → transparent pass */
  bool additive = false;     /* transparent additive (flames/glows) */
  float snowSparkle = 0.f;   /* view-dependent snow glints: 0=off, ~1=full */
  bool useSnowMask = false;  /* sample world snow mask (prints/scrapes) into albedo */
  float iceSheen = 0.f;      /* teal grazing sheen on unlit ice wall/strip/slabs: 0=off, >0.5=on */
  /* v15 cheap height-derived depth (stone/ground only): optional per-material
     height texture + UV parallax scale. Default 0 -> existing draws unchanged.
     R channel = height (bright = proud brick, dark = recessed mortar). */
  bool hasHeight = false;
  unsigned height = 0;
  float parallaxScale = 0.f;
  /* v16 opt-in soft ground snow-patch path (courtyard drifts/caps, mat 24):
     cold ambient grounding + screen-space dithered alpha-to-coverage feather
     with depth-write ON (no sorting). softEdge=false keeps every existing
     material bit-identical (including ridge snow slope and snow-tree loads). */
  bool softEdge = false;
  float coldMix = 0.f;        /* 0..1 cold ambient tint strength; ~0.75 recommended */
  float softFeather = 0.30f;  /* feather width as fraction of patch radius (0.25..0.35) */
  bool softPlanar = false;    /* false = makeRock spherical UVs; true = planar 0..1 UVs */
  bool skin = false;
  bool fineWeave = false;     /* w14-wire: mirror-tile banner clean strip 4x3 for fine cloth */
};

/* Light rig — values are the locked lookdev constants, mirrored from the
   Three.js scene (docs/LOOKDEV.md). One directional (moon, PCF shadow map),
   hemispheric sky/ground ambient, up to 4 point lights (fire = slot 0,
   animated, single wide-angle perspective shadow map in v15), up to 2
   spotlights (headlamp cones, unshadowed). */
struct Lights {
  Vec3 moonDir{0.42f, 0.72f, 0.28f};      /* normalized, pointing FROM scene TO moon */
  Vec3 moonColor{0.32f, 0.42f, 0.58f};    /* linear */
  float moonIntensity = 1.35f;
  Vec3 skyAmbient{0.050f, 0.075f, 0.115f}; /* linear */
  Vec3 groundAmbient{0.010f, 0.012f, 0.018f};
  float ambientIntensity = 1.0f;
  struct Point { Vec3 pos{0,0,0}; Vec3 color{1,0.6,0.24}; float intensity=0; float range=13; };
  Point points[4]{};
  int pointCount = 0;
  /* Headlamp-like spotlights: warm-white cone pool on snow (Refs 2-3).
     dir is normalized in beginFrame (zero-length falls back to (0,-0.3,-1)
     normalized in the shader path — see beginFrame). cosInner/cosOuter are
     cosine of the inner/outer cone half-angles (inner > outer). */
  struct Spot { Vec3 pos{0,0,0}; Vec3 dir{0,-0.3f,-1}; Vec3 color{1,0.95f,0.85f};
                float intensity=0; float range=18.f; float cosInner=0.88f; float cosOuter=0.72f; };
  Spot spots[2]{};
  int spotCount = 0;
  float exposure = 1.25f;
  Vec3 fogColor{0.010f, 0.019f, 0.034f}; /* linear; ACES+exposure lands ~sRGB (16,24,36) */
  float fogDensity = 0.042f;
};

/* Uploads Image -> GL texture (sRGB or linear), caches by pointer identity
   is NOT allowed (images are values) — caller keeps ids in Material. */
unsigned uploadTexture(const Image& img, bool srgb);

/* Replace a texture id with a fresh upload of img: deletes the old id
   (if nonzero) and assigns the new one. Returns true on success.
   Release with releaseTexture(). Avoids leaking one texture per
   re-upload (e.g. the throttled world snow-mask uploads). */
bool replaceTexture(unsigned& texId, const Image& img, bool srgb);
void releaseTexture(unsigned& texId);

struct GpuMesh {
  unsigned vao = 0, vbo = 0, nbo = 0, uvo = 0, ibo = 0;
  uint32_t indexCount = 0;
  /* Local-space bounding sphere (bbox center / max corner distance),
     computed in uploadMesh; used by Renderer::frustumVisible. */
  Vec3 boundCenter{0,0,0};
  float boundRadius = 0.f;
  bool valid() const { return vao!=0; }
  void release();
};
GpuMesh uploadMesh(const Mesh& m);
void drawMesh(const GpuMesh& gm);

/* Single PBR forward pipeline. One program, one uniform block for lights.
   Sprites (flames/glows/fog) use billboard quads via drawInstancedBillboards
   or plain drawSprite with explicit model matrix — camera-facing handled
   in vertex shader with uCamRight/uCamUp for Points-friendly use. */
struct Renderer {
  unsigned progSolid = 0;   /* textured lit */
  unsigned progFlat = 0;    /* unlit color (silhouettes, rope, streaks) */
  unsigned progSprite = 0;  /* additive billboarded quads */
  unsigned progDepth = 0;   /* pos-only depth pass for shadow casters */
  unsigned progPost = 0;    /* fullscreen aurora+bloom+split-tone grade+vignette+grain (display-space) */
  /* Shadow map state: depth texture + FBO, size actually allocated. */
  unsigned shadowTex = 0;
  unsigned shadowFBO = 0;
  int shadowSize = 0;       /* 0 = unavailable (fallback / FBO incomplete) */
  bool shadowReady = false;
  /* Fire point-shadow state (v15): second depth target for point slot 0,
     single wide-angle perspective VP (no cube faces). */
  unsigned fireShadowTex = 0;
  unsigned fireShadowFBO = 0;
  int fireShadowSize = 0;       /* 1024, 512 fallback, 0 = unavailable */
  bool fireShadowReady = false;
  bool fireShadowCaptured = false; /* true once a beginFireShadowPass succeeded */
  Mat4 fireShadowVP = Mat4::identity();
  int fireSavedViewport[4] = {0,0,0,0};
  int fireSavedFramebuffer = 0;
  bool fireShadowActive = false;
  float cachedFireIntensity = 0.f; /* last beginFrame point[0].intensity */
  /* Optional shared height texture (unit 5) for materials with
     parallaxScale>0 but no per-material height map; owned by World. */
  unsigned heightTex = 0;
  /* Post pass state: viewport px tracked via setViewport, lazily-sized
     RGBA8 copy target + empty VAO for the gl_VertexID triangle. */
  int vpW = 0, vpH = 0;
  float solidTime = 0.f;        /* wrapped 0..64 animation phase for solid-pass dither */
  /* v17 opt-in procedural aurora borealis (post/sky stage, zero new geometry):
     0 = off (bit-identical to v16); coordinator sets ~0.5..1.0 for night sky. */
  float auroraStrength = 0.f;
  /* v18 cheap god rays: half-res screen-space radial light shafts in drawPost.
     0 = off (bit-identical to v17); coordinator sets ~0.45 (ridge lamp) ..
     0.8 (courtyard fire) and projects the light position to screen UV. */
  float godRayStrength = 0.f;
  float godRaysScale = 1.f;      /* w15-perf: Android default 0 (v18 extra) */
  float godRayScreenU = 0.5f, godRayScreenV = 0.7f; /* GL UV: (0,0)=bottom-left */
  Vec3 godRayTint{1.0f, 0.62f, 0.30f};              /* warm courtyard fire */
  unsigned progGodOcc = 0, progGodBlur = 0;
  unsigned godOccTex = 0, godOccFBO = 0;
  unsigned godBlurTex = 0, godBlurFBO = 0;
  int godW = 0, godH = 0;
  bool godRaysReady = false;    /* programs+VAO valid (init); half-res FBOs lazily allocated in drawGodRays */
  bool godRaysDisabled = false; /* FBO/program unavailable: never retry */
  unsigned postTex = 0;
#ifdef __ANDROID__
  /* Texture-backed FBO used by drawPost to blit the scene copy on Adreno
     (avoids glCopyTexSubImage2D from a tiled FBO attachment). */
  unsigned postFbo = 0;
#endif
  unsigned postVao = 0;
  int postTexW = 0, postTexH = 0;
  Mat4 shadowVP = Mat4::identity();
  /* Frustum planes from the last beginFrame (inside = dot(n,p)+d >= 0).
     frustumValid=false until beginFrame runs, so frustumVisible()==true. */
  float frustumPlanes[24] = {}; /* 6 planes * (nx,ny,nz,d) */
  bool frustumValid = false;
  Mat4 frameViewProj = Mat4::identity(); /* last beginFrame VP (planes derived from it) */
  int savedViewport[4] = {0,0,0,0};      /* main viewport suspended during shadow pass */
  int savedFramebuffer = 0;              /* caller's FBO suspended during shadow pass (restored in endShadowPass) */
  bool shadowActive = false;
  /* World snow mask texture (owned by World, NOT deleted here): bound to
     unit 4 in drawSolid for materials with useSnowMask. Invalid when
     maskTex==0 or maskCoverage<=0 -> shader gate off, black fallback bound. */
  unsigned maskTex = 0;
  float maskOriginX = 0.f, maskOriginZ = 0.f;
  float maskCoverage = 14.f;
  bool maskValid = false;
  bool init(std::string* err=nullptr);
  void shutdown();
  void setViewport(int w, int h);
  /* Publish the world snow-mask texture + world-space frame (origin =
     coverage centre in world XZ, coverage = square size in metres).
     Called by World each frame before drawing; no GL calls here. */
  void setSnowMask(unsigned tex, float originX, float originZ, float coverage);
  /* Publish a default height texture (unit 5) for parallax materials that
     do not set Material.height. No GL calls; 0 disables the default. */
  void setHeightMap(unsigned tex);
  /* Publish procedural aurora strength (0=off, ~0.5..1.0 = subtle night sky).
     No GL calls; read by drawPost() when uploading uAurora. */
  void setAurora(float strength);
  /* Publish v18 god-ray strength (0=off, ~0.45..0.9), projected light-source
     screen UV (default 0.5,0.7) and additive shaft tint (default warm fire
     {1.0,0.62,0.30}; ridge lamp may use {1.0,0.82,0.55}). No GL calls. */
  void setGodRays(float strength);
  void setGodRayScreenPos(float u, float v);
  void setGodRayTint(const Vec3& tint);
  /* v20: set an optional separate linear clear color used only by clear()
     (all-zero disables, restoring fogColor-matched sky). No GL calls. */
  void setSkyClearColor(const Vec3& color);
  void clear(const Vec3& color, float exposure = 1.25f) const;
  void beginFrame(const Mat4& viewProj, const Lights& lights);
  /* --- PCF shadow pass (moon directional light) --- */
  bool beginShadowPass(const Mat4& shadowVP_);
  void endShadowPass();
  /* --- Fire point-shadow pass (point slot 0, single 2D perspective map) ---
     Call once per frame when lights.points[0].intensity > 0 (courtyard only),
     before beginFrame (order-independent: uniforms upload on both paths).
     Reuses beginShadowPass machinery with a second 1024/512 depth target;
     drawDepth renders into whichever shadow pass is active. Non-fatal if the
     FBO is incomplete (fire shadows simply stay off). */
  bool beginFireShadowPass(const Mat4& fireVP);
  void endFireShadowPass();
  void drawDepth(const GpuMesh& gm, const Mat4& model);
  /* v23: derives per-draw uSkinShade (untextured smooth dielectric, e.g.
     figure skin) and uCoatDark (untextured cool-tinted dark cloth, e.g.
     charcoal coat) from Material properties to damp orange fire specular/
     diffuse on skin and add a cool slate-blue moon rim on the coat without
     touching textured ground, stone, banners or ridge ice. */
  void drawSolid(const GpuMesh& gm, const Mat4& model, const Material& mat);
  void drawFlat(const GpuMesh& gm, const Mat4& model, const Vec3& color);
  /* Sphere-vs-frustum test using gm bounds + model. True if no planes yet
     or the transformed bound sphere intersects (or is inside) the frustum. */
  bool frustumVisible(const GpuMesh& gm, const Mat4& model) const;
  /* Final post pass: copy the current framebuffer into an internal
     RGBA8 texture, then draw a fullscreen bloom+split-tone-grade+
     vignette+film-grain triangle back into the currently bound FBO
     (same binding, restored). Works on display values — the scene is
     already ACES-tonemapped and sRGB-encoded by the solid/flat/sprite
     shaders, so no tonemap here. No-op if the post program/texture is
     unavailable or vpW/vpH unset. Caller must setViewport() first
     (world already does). bloom is display-referred (post-tonemap)
     cheap bloom: weighted 17-tap bright-pass blur (soft outer halo)
     added with weight bloom (0 = off). Grade: softened shadow-floor toe
     + neutral shadow pedestal + blue-cast neutralization + split-tone warm
     highlights (with strictly gated warm highlight boost) / navy shadows.
      When auroraStrength>0 (setAurora), adds a subtle procedural cold
      blue-violet sky wisp gated to the uppermost dark sky
      (lum<0.20..0.30, vUv.y>0.78..0.88) first.
      When godRayStrength>0 (setGodRays) and both half-res ray programs and
      FBOs are complete, two cheap fullscreen passes build occlusion and
      14-tap radial shafts from godRayScreenU/V and drawPost adds them with
      godRayTint, gated to lum<0.45 (no extra geometry or depth prepass).
      v23: in the courtyard dark navy sky only (godRayStrength > .60 and
      b/r > 2.25..2.60), dark-sky stipple and sparse 3x2 px drifting dash
      contrast are gently raised; ground and ridge are untouched. */
  void drawPost(float time, float vignette = 0.30f, float grain = 0.045f,
                float bloom = 0.30f, float stipple = 0.020f);
  /* Internal helper called by drawPost after postTex has received the
     full-res scene copy: builds the half-res occlusion and radial-blur
     targets, restoring the caller's FBO and viewport. */
  void drawGodRays(int W, int H);
  /* Billboarded sprite: center + sizeXZ world units, yaw-locked to camera. */
  void drawSprite(const GpuMesh& quad, const Vec3& center, float sizeX, float sizeY,
                  const Vec3& tint, float opacity, unsigned tex);
  /* Rolled billboard sprite: like drawSprite, but the local quad offset is
     rotated by rollRad in the camera-right/camera-up plane before the
     camera basis is applied. Positive roll rotates +X toward +Y
     (counterclockwise in the camera-right/camera-up plane); for an
     elongated quad with sizeX >> sizeY, the long axis follows this
     rotation. drawSprite delegates here with rollRad=0. */
  void drawSpriteRoll(const GpuMesh& quad, const Vec3& center, float sizeX, float sizeY,
                      const Vec3& tint, float opacity, unsigned tex, float rollRad);
  /* v20 optional separate sky/void clear color (linear), appended last to
     preserve all existing member offsets. All-zero = off (clear uses the
     color argument, bit-identical to v19). When non-zero, only clear()
     uses this value; geometry/flat/sprite fog still uses lights.fogColor,
     so far voids through arches can be luminous blue-grey without lifting
     near/mid ground fog or the ridge dark abyss. */
  Vec3 skyClearColor{0.f, 0.f, 0.f};
  /* w14-wire: procedural night-sky IBL, half-res GTAO and bloom/FXAA chain.
     All three modules are optional (failed init simply leaves their feature
     disabled); sampler units 7 (IBL) and 8 (AO) never collide with the 0..6
     solid texture layout. applyAo() runs after solid draws, before drawPost. */
  IblEnv ibl;
  GtaoPass gtao;
  PostFx fx;
  float aoStrength = 0.f;    // set by applyAo(); 0 = AO off
  float fogStrength = 1.f;   // aaComputeFog master multiplier
  float fogDensityScale = 0.55f; // scales lights.fogDensity into Beer-Lambert 1/m
  float fogFalloff = 0.04f;  // height falloff (1/m)
  float bloomStrength = 0.f; // PostFx additive display-space bloom weight
  float fxaaStrength = 0.f;  // PostFx FXAA console blend
  float frameExposure = 1.f; // last beginFrame lights.exposure
  bool gtaoInit = false;     // GtaoPass::init succeeded (aoTex_ allocated lazily)
#ifdef __ANDROID__
  /* w15-perf: deduplicate per-draw uniform uploads on the compact mobile tier. */
  float lastNormalMat[9] = {};
  Vec3 lastTint{0,0,0};
  float lastRoughness=-1.f, lastMetallic=-1.f, lastOpacity=-1.f;
  float lastNormalScale=-1.f, lastSnowSparkle=-1.f, lastIceSheen=-1.f;
  int lastSkin=-1, lastCoatDark=-1, lastBannerEnable=-1;
#endif
  void applyAo(unsigned depthTex, int sceneW, int sceneH);
};

} // namespace aa
