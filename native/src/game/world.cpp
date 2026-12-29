#include "game/world.hpp"
#include "render/foliage.hpp"
#include "scene/ridge.hpp"
#include "core/rng.hpp"
#include <cmath>
#include <algorithm>
#include <functional>
#ifdef __ANDROID__
#include <cstdlib>
#if __has_include(<sys/system_properties.h>)
#include <sys/system_properties.h>
#else
/* Host-side syntax-check stubs may omit the NDK property header. */
extern "C" int __system_property_get(const char*, char*);
#endif
#endif

namespace aa {

/* w14-wire: GPU-instanced alpha-cutout foliage (grass/weed/needles), owned by
   world.cpp so it shares the World lifetime without exposing GL types in
   world.hpp. Three static instance VBOs -> 3 instanced draws per frame. */
namespace { aa::FoliageSystem gFoliage; }

#ifdef __ANDROID__
/* w13-sprites: Android (Adreno 610 / SD665) particle + shadow budgets.
   Every drawSprite/drawSpriteRoll costs ~7-8 uniform uploads, so per-draw
   driver submission dominates over pixel count (320x180 still cost 66 ms).
   Caps below keep the scene recognizably After Ash (fire, snow, lamp cone,
   heroine, banners) while cutting sprite submits by >=3x. Desktop paths stay
   byte-identical to the original constants. */
namespace {
struct AndroidShadowGate {
  int frame = 0;
  Vec3 lastHero{1e9f, 1e9f, 1e9f};
  void reset(){ frame = 0; lastHero = {1e9f, 1e9f, 1e9f}; }
  /* Shadow depth maps are world-aligned on the hero; the camera's gentle
     breathe does not invalidate them. Redraw on frame 1, when the hero
     moves >0.15m (shadowVP recentring + pose change), and every 6th frame
     as a safety refresh (w16-mobile-pack: 4 -> 6, ~17% fewer moon depth
     passes when standing still; movement threshold unchanged). */
  bool due(const Vec3& heroPos){
    bool doPass = (frame == 0);
    if(!doPass){
      Vec3 d = heroPos - lastHero;
      doPass = (d.dot(d) > 0.15f*0.15f) || ((frame % 6) == 0);
    }
    if(doPass) lastHero = heroPos;
    ++frame;
    return doPass;
  }
};
AndroidShadowGate gAndroidShadowGate;

/* w13-fxrate: fire and snow/ember animation used to run ~2x slow at the old
   10 fps build (0.05 s dt clamp). Now that wall-clock dt is frame-rate
   independent, slow ONLY the FX clock back to that feel; locomotion,
   walkPhase, camera and gust stay at real time. Tunable via
   `adb shell setprop debug.afterash.fx_rate 0.45` (clamp 0.15..1.5). */
constexpr float kAndroidFxRate = 0.45f;
float fxRateFromProp() {
  char buf[128] = {0};
  if (__system_property_get("debug.afterash.fx_rate", buf) > 0) {
    char* end = nullptr;
    float r = std::strtof(buf, &end);
    if (end && end != buf && *end == '\0' && r >= 0.15f && r <= 1.5f)
      return r;
  }
  return kAndroidFxRate;
}
/* w14-fire: calm the 60 fps Android fire pulse. Scopes only oscillating
   flame/light terms, never the base intensity, warm bounce or gust response.
   `adb shell setprop debug.afterash.fire_flicker 0.25` (clamp 0..1; 0=steady). */
constexpr float kAndroidFireFlicker = 0.25f;
float fireFlickerFromProp() {
  char buf[128] = {0};
  if (__system_property_get("debug.afterash.fire_flicker", buf) > 0) {
    char* end = nullptr;
    float f = std::strtof(buf, &end);
    if (end && end != buf && *end == '\0' && f >= 0.f && f <= 1.f)
      return f;
  }
  return kAndroidFireFlicker;
}
float gFireFlicker = kAndroidFireFlicker;
}
#else
constexpr float fxRateFromProp() { return 1.0f; }
constexpr float gFireFlicker = 1.0f;
#endif

/* v18 god-ray source projection: map a world point to GL screen UV
   ((0,0) = bottom-left) using the frame's vp = proj*view. Mat4::transformPoint
   divides by clip.w, so reject points on/behind the near plane first; also
   reject UVs far outside the viewport so off-screen sources never originate
   shafts from a wild coordinate. */
static bool projectGodRayUv(const Mat4& vp, const Vec3& p, float& u, float& v){
  float clipW = vp.m[3]*p.x + vp.m[7]*p.y + vp.m[11]*p.z + vp.m[15];
  if(clipW <= 0.01f) return false;
  Vec3 ndc = vp.transformPoint(p);
  u = ndc.x*0.5f + 0.5f;
  v = ndc.y*0.5f + 0.5f;
  return u >= -0.2f && u <= 1.2f && v >= -0.2f && v <= 1.2f;
}

/* ---------- camera rig (locked values: docs/LOOKDEV.md) ---------- */
void CameraRig::place(const Vec3& target, float t, Mat4& view, Mat4& proj, float aspect) const {
  (void)t;
  float wob = 1.0f; /* breathing sway added by world via tiny dist modulation if wanted */
  Vec3 eye(
    target.x + std::sin(az)*std::cos(el)*dist*wob,
    target.y + std::sin(el)*dist*wob,
    target.z + std::cos(az)*std::cos(el)*dist*wob
  );
  view = Mat4::lookAt(eye, target, Vec3{0,1,0});
  proj = Mat4::perspective(fovY, aspect, 0.1f, 220.f);
}

bool World::init(int w, int h, uint64_t seed_, std::string* err, bool ridge) {
#ifdef __ANDROID__
  gAndroidShadowGate.reset();
#endif
  ridgeMode = ridge;
  W=w; H=h; seed=seed_;
  if(!gl.create(w,h)){
    if(err) *err = "HeadlessGL create failed (EGL surfaceless unavailable?)";
    return false;
  }
  if(!renderer.init(err)) return false;
  /* v16 aurora: subtle drifting green/teal/violet curtain in dark sky pixels
     (kPostFS, gated to lum<~0.18 so snow/fire/hero stay untouched); both
     courtyard and ridge are night scenes. Set to 0.f to disable. */
  renderer.setAurora(0.75f);
  /* v18 god rays default to the warm courtyard fire tint; strength stays 0
     until stepAndDraw projects the active light source for the frame. */
  renderer.setGodRayTint({1.f, 0.62f, 0.30f});
  /* w15-instagram-look: 2.6 -> 1.4 so additive headlamp haze and blizzard
     dashes survive sprite vFogFade = exp(-(fogDensity*scale*dist)^2) at the
     13m ridge camera while Beer-Lambert height fog still depth-fades rock. */
  if(ridgeMode) renderer.fogDensityScale *= 1.4f;

  tex = generateProceduralTextures(seed);
  /* Snow mask init before materials/rng use (init consumes no rng, so the
     per-seed draws below are unchanged). Origin starts at world origin;
     stepAndDraw recenters it on the hero as he moves. */
  snowMask.init(14.f, 256);

  Rng rng(seed ^ 0xA25B);

  /* environment (materials ids 0..8 per environment.hpp contract) */
  env = ridgeMode ? buildRidge(rng) : buildEnvironment(rng);
  /* w14-wire: upload static foliage instance buffers from Environment/Ridge. */
  if(!gFoliage.init(err)) return false;
  gFoliage.upload(FoliageSystem::Grass,   env.grassInstances);
  gFoliage.upload(FoliageSystem::Weed,    env.weedInstances);
  gFoliage.upload(FoliageSystem::Needles, env.needleInstances);
  materials.assign(9, Material{});
  auto tex3 = [&](unsigned t){ return t; };
  (void)tex3;
  unsigned gMap=uploadTexture(tex.ground.albedo,true), gN=uploadTexture(tex.ground.normal,false), gR=uploadTexture(tex.ground.roughness,false);
  unsigned sMap=uploadTexture(tex.stone.albedo,true), sN=uploadTexture(tex.stone.normal,false), sR=uploadTexture(tex.stone.roughness,false);
  unsigned rMap=uploadTexture(tex.rock.albedo,true), rN=uploadTexture(tex.rock.normal,false), rR=uploadTexture(tex.rock.roughness,false);
  unsigned snowMap=uploadTexture(tex.snow.albedo,true), snowN=uploadTexture(tex.snow.normal,false), snowR=uploadTexture(tex.snow.roughness,false);
  unsigned wMap=uploadTexture(tex.wood,true);
  woodNormalTex = uploadTexture(tex.woodNormal, false); /* linear 256 bark normal */
  woodRoughTex  = uploadTexture(tex.woodRough,  false); /* linear 256 bark roughness */
  unsigned bMap=uploadTexture(tex.banner,true);
  unsigned bN=uploadTexture(tex.bannerNormal,false), bR=uploadTexture(tex.bannerRough,false);
  unsigned fMap=uploadTexture(tex.flame,true);
  unsigned glMap=uploadTexture(tex.glow,true);
  flameTexId = fMap; glowTexId = glMap; /* drawFlames/drawParticles use these, never statics */
  streakTexId = uploadTexture(tex.streak, true);
  /* v15 linear height maps (R = height, dark = recessed mortar/seams/grain).
     Uploaded srgb=false; owned by World and released in shutdown. */
  stoneHeightTex = uploadTexture(tex.stoneHeight, false);
  groundHeightTex = uploadTexture(tex.groundHeight, false);
  woodHeightTex = uploadTexture(tex.woodHeight, false);
  renderer.setHeightMap(stoneHeightTex); /* default uHeightMap on unit 5 */
  /* (other texture ids kept alive for program lifetime — engine-lite v1 leaks on shutdown by design) */

  /* Tints are LINEAR multipliers on the (already srgb-decoded) textures.
     Untextured cloth tints below are linear too: lin = sRGB^2.2. */
  auto L = [](float r,float g,float b){ return Vec3{std::pow(r,2.2f), std::pow(g,2.2f), std::pow(b,2.2f)}; };
  /* 0 ground */
  materials[0].map=gMap; materials[0].normal=gN; materials[0].rough=gR;
  materials[0].hasMap=materials[0].hasNormal=materials[0].hasRough=true;
  /* w14-pbr: neutral charcoal flagstone (hypbr bluestone_flagstone albedo is
     already cool slate; old blue-heavy tint is gone so joints read by relief
     and crevice AO rather than flat navy paint). */
  materials[0].albedoTint={0.52f,0.50f,0.56f}; materials[0].normalScale=.75f;
  materials[0].hasHeight=true; materials[0].height=groundHeightTex; materials[0].parallaxScale=0.016f;
  /* 1 stone: hypbr basalt_ashlar_block (neutral charcoal-grey, chipped edges,
     deep mortar) with a near-neutral moon tint so the block value/hue drift
     shows instead of uniform blue. */
  materials[1].map=sMap; materials[1].normal=sN; materials[1].rough=sR;
  materials[1].hasMap=materials[1].hasNormal=materials[1].hasRough=true;
  materials[1].albedoTint=ridgeMode ? Vec3{0.80f,0.80f,0.86f} : Vec3{0.68f,0.68f,0.73f}; materials[1].normalScale=1.35f;
  materials[1].hasHeight=true; materials[1].height=stoneHeightTex; materials[1].parallaxScale=0.032f;
  /* 2 stoneDark */
  materials[2]=materials[1]; materials[2].albedoTint=ridgeMode ? Vec3{0.46f,0.46f,0.50f} : Vec3{0.39f,0.39f,0.43f}; materials[2].normalScale=1.0f;
  materials[2].hasHeight=true; materials[2].height=stoneHeightTex; materials[2].parallaxScale=0.032f;
  /* 3 rock: groundHeight's irregular seams/pebbles read better on boulders
     than stoneHeight's rectangular ashlar courses. */
  materials[3].map=rMap; materials[3].normal=rN; materials[3].rough=rR;
  materials[3].hasMap=materials[3].hasNormal=materials[3].hasRough=true;
  /* w14-pbr: de-blue courtyard boulders to match the neutral masonry. */
  materials[3].albedoTint=ridgeMode ? Vec3{0.90f,0.96f,1.05f} : Vec3{0.36f,0.37f,0.40f};
  materials[3].hasHeight=true; materials[3].height=groundHeightTex; materials[3].parallaxScale=0.018f;
  /* mat 4 snow, 7 iron, 8 banner and all figure materials below:
     hasHeight=false, parallaxScale=0.f (default) — woodHeightTex is uploaded
     for future use, and the uniform branch skips both height taps at 0. */
  /* 4 snow: procedural PBR (courtyard drifts/caps + ridge slope item0) */
  materials[4].map=snowMap; materials[4].normal=snowN; materials[4].rough=snowR;
  materials[4].hasMap=materials[4].hasNormal=materials[4].hasRough=true;
  /* raw linear, NOT L(): snow albedo already decodes ~(0.65,0.72,0.83) linear */
  materials[4].albedoTint=ridgeMode ? Vec3{0.78f,0.82f,0.90f} : Vec3{0.85f,0.90f,1.0f}; materials[4].normalScale=1.0f;
  materials[4].metallic=0.f; materials[4].snowSparkle=1.0f;
  /* 5 wood — bark/rough-hewn timber (snow-tree bark halves use mat 5/6 too).
     v15c: raw LINEAR bark tints (1.6-2.8x brighter in linear than the old
     L(.45,.38,.30)/L(.30,.25,.20) = (.173,.119,.071)/(.070,.048,.029)) so
     the snow-tree trunks/boughs read against the dark moonlit background.
     Bark normal + rough PBR bindings are kept intact below. */
  materials[5].map=wMap; materials[5].normal=woodNormalTex; materials[5].rough=woodRoughTex;
  materials[5].hasMap=materials[5].hasNormal=materials[5].hasRough=true;
  materials[5].albedoTint={0.28f,0.24f,0.20f}; materials[5].normalScale=0.8f;
  /* 6 woodDark — inherits albedo + bark normal + rough ids from materials[5] */
  materials[6]=materials[5]; materials[6].albedoTint={0.20f,0.17f,0.14f};
  /* 7 iron */
  materials[7].albedoTint=L(0.24f,0.27f,0.31f); materials[7].roughness=.5f; materials[7].metallic=.8f;
  /* 8 banner — w24 cream fire-lit cloth. albedoTint is a RAW LINEAR multiplier
     on tex.banner (#5c4f3c ~ (0.104,0.075,0.040) linear); the blue-leaning
     linear tint compensates fire's {1,.48,.15} orange and the neutralised
     courtyard moon so cloth reads warm cream (p2 RGB ~152/119/88, L~124,
     R/B~1.73) in firelight while moon-shadowed folds stay dark rather than
     glowing. Courtyard-only: ridge never uses mat 8. */
  materials[8].map=bMap; materials[8].hasMap=true; materials[8].doubleSide=true;
  /* w14-pbr: hypbr natural_linen_plain brings weave + grime; retint from the
     dark seeded #5c4f3c cloth to the same fire-lit cream target. */
  materials[8].normal=bN; materials[8].rough=bR;
  materials[8].hasNormal=materials[8].hasRough=true; materials[8].normalScale=.15f;
  materials[8].albedoTint={0.72f,0.78f,0.98f}; materials[8].roughness=.95f;
  materials[8].fineWeave=true; /* w14-wire: mirror-tile clean strip 4x3 -> fine cloth */
  /* Snow-mask opt-in: only snow-dusted ground (0) and snow (4) sample the
     world print/scrape mask; shade materials stay untouched. */
  materials[0].useSnowMask=true;
  materials[4].useSnowMask=true;
  /* First mask upload (blank grid); re-uploads are throttled in
     stepAndDraw and replace the id via replaceTexture (no leak). */
  replaceTexture(snowMaskTex, snowMask.image(), false);

  /* figure materials appended after env 0..8:
     9 coat(hero) 10 coat(comp) 11 dark 12 skin 13 hair 14 leather 15 packH 16 packC
     17 boot 18 metal 19 brass 20 scarfH(red) 21 scarfC 22 rope */
  unsigned clothNid = uploadTexture(tex.clothNormal,false);
  auto clothMat = [&](Vec3 tint, float rough){
    Material m; m.albedoTint=tint; m.roughness=rough; m.normal=clothNid; m.hasNormal=true; m.normalScale=.45f; return m;
  };
  /* v19: hero coat darkened again (v16 L(.10,.11,.14) -> L(.055,.065,.085))
     so the close fire range 5.2 / base 7.2 reads charcoal rather than tan.
     mat 11 is the dominant coat body/trim in buildFigure(9,11,...): darken it
     in the courtyard too (L(.16,.18,.22) -> L(.08,.09,.11)) while leaving the
     ridge scene's mat 11 byte-identical to v18. Skin cooled/desaturated
     (L(.58,.43,.32) -> L(.52,.44,.40)); w24 rewarms skin to L(.47,.44,.58)
     so tightFace B/R lands ~0.93 (p3 0.89) under the neutralised moon.
     mat 20 scarf stays vivid red and
     mat 13 hair stays near-black. */
  materials.push_back(clothMat(L(0.055f,0.065f,0.085f), .88f)); /* 9 hero coat */
  materials.push_back(clothMat(L(0.40f,0.31f,0.16f), .9f));     /* 10 comp coat (muted ochre) */
  materials.push_back(clothMat(ridgeMode ? L(0.16f,0.18f,0.22f) : L(0.08f,0.09f,0.11f), .9f)); /* 11 dark cloth */
  { Material m; m.albedoTint=L(0.50f,0.44f,0.52f); m.roughness=.68f; materials.push_back(m); } /* 12 skin: w25 rewarm for tightFace B/R ~0.94 */
  materials.push_back(clothMat(L(0.10f,0.08f,0.06f), .95f));  /* 13 hair */
  materials.push_back(clothMat(L(0.29f,0.20f,0.13f), .72f));  /* 14 leather */
  materials.push_back(clothMat(L(0.28f,0.23f,0.16f), .92f));  /* 15 pack hero */
  materials.push_back(clothMat(L(0.34f,0.29f,0.20f), .92f));  /* 16 pack comp */
  materials.push_back(clothMat(L(0.13f,0.10f,0.07f), .8f));   /* 17 boot */
  { Material m; m.albedoTint=L(0.73f,0.77f,0.83f); m.roughness=.28f; m.metallic=.9f; materials.push_back(m); } /* 18 metal */
  { Material m; m.albedoTint=L(0.54f,0.44f,0.23f); m.roughness=.45f; m.metallic=.8f; materials.push_back(m); } /* 19 brass */
  materials.push_back(clothMat(L(0.62f,0.12f,0.14f), .85f));  /* 20 scarf hero red */
  materials.push_back(clothMat(L(0.22f,0.25f,0.30f), .85f));  /* 21 scarf comp */
  /* coats/scarves are open shells (skirt/drape): render from all sides */
  materials[9].doubleSide = true; materials[10].doubleSide = true;
  materials[20].doubleSide = true; materials[21].doubleSide = true;
  /* 22 rope: solid tan segments (drawRope), appended after scarfC */
  { Material m; m.albedoTint=L(0.46f,0.35f,0.18f); m.roughness=.9f; materials.push_back(m); }
  /* 23 teal ice (ridge wall; unconditional — courtyard never references it).
     v12: procedural ice PBR from ProceduralTextures (iceAlbedo/iceNormal/
     iceRough, 256x256 — w12-assets contract). The locked albedoTint and
     iceSheen=1.0 contract stay unchanged. */
  {
    unsigned iMap=uploadTexture(tex.iceAlbedo,true), iN=uploadTexture(tex.iceNormal,false), iR=uploadTexture(tex.iceRough,false);
    Material m; m.map=iMap; m.normal=iN; m.rough=iR;
    m.hasMap=m.hasNormal=m.hasRough=true;
    /* v12 cyan recalibration: iceAlbedo has G/B ~0.791 (blue-dominant);
       tint G/B ~1.29 -> linear G/B ~1.02 so ice reads strict cyan
       (G>1.25R, B>1.4R, G>0.85B) instead of pure blue. */
    m.albedoTint=ridgeMode ? Vec3{0.028f,0.150f,0.122f} : Vec3{0.042f,0.265f,0.205f}; m.normalScale=1.6f;
    m.roughness=.22f; m.metallic=0.f; m.doubleSide=true; m.iceSheen=1.0f;
    materials.push_back(m);
  }
  /* 24 cold soft-edged ground snow patches (v16, courtyard): clone mat 4
     (snowMap/snowN/snowR + useSnowMask + snowSparkle), then override with
     the w16-render softEdge/coldMix contract so patches stay cold blue-slate
     with feathered edges (no double-darkening from raw linear tint × coldMix).
     mat 4 stays bright for ridge slope item 0 and snow-tree loads. */
  materials.push_back(materials[4]);
  materials[24].albedoTint = {0.72f, 0.78f, 0.90f};
  materials[24].snowSparkle = 0.35f;
  materials[24].hasHeight = false; materials[24].parallaxScale = 0.f;
  materials[24].softEdge = true;
  materials[24].coldMix = 0.75f;
  materials[24].softFeather = 0.30f;
  materials[24].softPlanar = false; /* makeRock spherical UVs on drifts/caps */
  /* v16 detailed face materials (exact indices 25/26/27 consumed by the
     figure agent's buildFigure eye/lash/brow/lip parts); no textures, no rng. */
  { Material m; m.albedoTint=L(0.86f,0.86f,0.84f); m.roughness=0.35f; materials.push_back(m); } /* 25 eyeWhite */
  { Material m; m.albedoTint=L(0.035f,0.030f,0.035f); m.roughness=0.7f; materials.push_back(m); } /* 26 eyeIris / lash / brow */
  { Material m; m.albedoTint=L(0.34f,0.16f,0.16f); m.roughness=0.8f; materials.push_back(m); } /* 27 lip */
  /* footprint decal (unused by draws — prints render through the snow mask):
     kept last so indices 0..27 stay fixed; opacity must stay <0.999 so
     drawSolid takes the SRC_ALPHA/ONE_MINUS_SRC_ALPHA branch (renderer.cpp) —
     at 1.0 blending is disabled and transparent texels (RGB 0) would draw as
     black quads. */
  {
    Material m;
    m.map = uploadTexture(footprints.texture(), true);
    m.hasMap = true; m.opacity = 0.99f;
    m.albedoTint = {1.f, 1.f, 1.f}; m.roughness = 1.0f; m.doubleSide = false;
    materials.push_back(m);
    footprintMatId = (int)materials.size() - 1;
  }

  heroFigure = buildFigure(9,11,12,13,14,15,17,18,19,20,true);
  companionFigure = buildFigure(10,11,12,13,14,16,17,18,19,21,false);

  gpuEnv.clear();
  for(auto& it : env.items) gpuEnv.push_back(uploadMesh(it.mesh));
  /* Distance-LOD variants (parallel to gpuEnv). Only decorative rocks
     (mat 3) and snow drifts (mat 4) get one; other items stay invalid.
     Rock: low sphere scaled (1,0.68,1) approximates the flattened rock
     silhouette; drift: low-seg sphere. Both are used only beyond 22m
     where exponential fog (density ~0.045 base in v13) mostly hides the swap, and
     the choice is purely camera-distance so shots stay reproducible. */
  gpuEnvLod.clear();
  for(size_t i=0;i<env.items.size();i++){
    auto& it = env.items[i];
    GpuMesh lod;
    if(i!=0 && (it.materialId==3||it.materialId==4) && gpuEnv[i].valid() && gpuEnv[i].boundRadius <= 8.f){
      /* Radius from the hi-res bounds so the silhouette roughly matches. */
      float r = (i<gpuEnv.size() && gpuEnv[i].boundRadius>0.f) ? gpuEnv[i].boundRadius : 1.f;
      Mesh low;
      if(it.materialId==3) low = transformed(makeSphere(r*0.95f, 7, 5), {0,0,0}, {0,0,0}, {1.f,.68f,1.f});
      else                 low = makeSphere(r*.9f, 7, 5);
      /* The hi-res item's own scale (drift squash) is applied by the
         shared model matrix at draw time, so the LOD mesh stays unit-
         squashed here; rock flatten is baked above. */
      lod = uploadMesh(low);
    }
    gpuEnvLod.push_back(lod);
  }
  gpuHero.clear(); for(auto& p : heroFigure.parts) gpuHero.push_back(uploadMesh(p.mesh));
  gpuCompanion.clear(); for(auto& p : companionFigure.parts) gpuCompanion.push_back(uploadMesh(p.mesh));
  quadMesh = uploadMesh(makeQuad());
  discMesh = uploadMesh(makeDisc(1.5f, 24));
  ropeMesh = uploadMesh(makeBox(1.f, 1.f, 1.f)); /* unit box scaled per rope segment */

  /* particles init */
  snow.clear();
  /* v23: ridge-only 6600 snow particles (v21 4800, v20 2400); the extra
     indices draw from a dedicated sub-RNG so the first 2400 draws and
     emberDat downstream stay byte-identical, and courtyard keeps 2400. */
#ifdef __ANDROID__
  /* w13-sprites: 2400 -> 600 (courtyard), 6600 -> 1400 (ridge). The
     (i<2400)?rng:extraRng selection is kept below so desktop rng order is
     untouched; on Android every index is <2400 and draws from rng. */
  const int snowCount = ridgeMode ? 1400 : 600;
  const int coneCount = 120;
  const int emberCount = 40;
#else
  const int snowCount = ridgeMode ? 22000 : 2400;
  const int coneCount = ridgeMode ? 700 : 420;
  const int emberCount = 110;
#endif
  snow.reserve(snowCount);
  /* Layer split is index-derived (i%5>=3 => far, 40%) so NO extra rng draws:
     emberDat/scatter downstream keep their per-seed values. Far specks are
     smaller and fall at 0.55x (drift speed scaled in advance()). */
  Rng extraRng(seed ^ 0x5EEDB10Aull);
  for(int i=0;i<snowCount;i++){
    Rng& rr = (i < 2400) ? rng : extraRng;
    bool far = (i%5 >= 3);
    SnowP sp;
    sp.p = {rr.range(-26,26), rr.range(0,18), rr.range(-26,26)};
    sp.vy = rr.range(.7f,1.9f); sp.vx = rr.range(.15f,.6f); sp.phase = rr.range(0,6.28f);
    sp.size = far ? 0.022f : 0.05f;
    sp.fallScale = far ? 0.55f : 1.0f;
    snow.push_back(sp);
  }
  /* Dedicated cone snow: v14 420 particles (was 300), positions/velocities
     from a sin-hash of the index (deterministic, NO rng draws so emberDat
     keeps its v11 per-seed values). advance() wraps them into the 7x7x5m
     box ahead of the hero; drawParticles draws them before capped layers. */
  coneSnow.clear();
  for(int i=1;i<=coneCount;i++){
    float fi = (float)i;
    float h1 = std::fmod(std::abs(std::sin(fi*12.9898f)*43758.5453f), 1.f);
    float h2 = std::fmod(std::abs(std::sin(fi*78.233f)*12543.21f), 1.f);
    float h3 = std::fmod(std::abs(std::sin(fi*37.719f)*24634.6345f), 1.f);
    SnowP sp;
    sp.p = {(h1*2.f-1.f)*3.5f, h2*5.f, (h3*2.f-1.f)*3.5f};
    sp.vy = .7f + h1*1.2f;
    sp.vx = .15f + h2*.45f;
    sp.phase = h3*6.28f;
    sp.size = .05f;
    sp.fallScale = 1.f;
    coneSnow.push_back(sp);
  }
  emberDat.clear();
  for(int i=0;i<emberCount;i++) emberDat.push_back({rng.f01(), rng.range(.25f,.6f), rng.range(-.25f,.25f), rng.range(0,6.28f)});

  /* w24: ridge moon/ambient trimmed 1.05/0.82 -> 0.90/0.70 (v21 0.65/0.55)
     so the bright snow wall and ice5 settle toward p5 without touching the
     courtyard. When the headlamp is on, stepAndDraw dims these again so
     the warm beam owns bright pixels and clips less. */
  lights.moonIntensity = ridgeMode ? 0.30f : 1.2f;
  /* v13 (w13-world): lift crushed blacks while keeping v12's neutral dark
     slate cast. ambientIntensity .66 -> .82, moonColor/skyAmbient +~21%,
     groundAmbient x1.5 from v12's halved floor; fogColor unchanged so sky
     stays ~sRGB(13,19,29). Goal ridge %<12 ~2-6% / p10 15-18 and
     courtyard p10 14-18 / %<12 3-6%. */
  lights.ambientIntensity = ridgeMode ? 0.45f : 0.82f;
  lights.moonColor = ridgeMode ? Vec3{0.46f, 0.52f, 0.61f} : Vec3{0.52f, 0.52f, 0.54f};
  lights.skyAmbient = ridgeMode ? Vec3{0.027f, 0.034f, 0.046f} : Vec3{0.032f, 0.033f, 0.036f};
  lights.groundAmbient = ridgeMode ? Vec3{0.0075f, 0.009f, 0.012f} : Vec3{0.0085f, 0.0095f, 0.011f};
  lights.fogColor = {0.0075f, 0.0105f, 0.016f}; /* ridge default; courtyard overridden in stepAndDraw */
  /* Fire slot 0: v14 range 6.8 -> 5.2 (and base intensity 6.5 -> 7.2 in
     stepAndDraw) so the amber pool concentrates around the brazier while
     outer ground fades back to blue-slate; flame tint untouched. */
  lights.points[0].color = {1.0f, 0.48f, 0.15f}; lights.points[0].range=3.8f;
  lights.points[0].pos={env.firePos.x,.75f,env.firePos.z};
  /* v14 slot 1: low warm bounce tightened 3.8 -> 2.0m (intensity 1.2 kept
     in stepAndDraw), still flicker-synced and courtyard-only. */
  lights.points[1].color = {1.0f, 0.40f, 0.10f}; lights.points[1].range=2.0f;
  /* v14 slot 3: hero-headlamp warm point fill (ridge lampOn only). Snow
     albedo is blue-dominant, so the spot alone reads cold even with a warm
     tint; a short-range warm point at the lamp lifts the near snow into
     warm-white (R/B >= 1.05 at L>170). Unused in courtyard (pointCount 2). */
  lights.points[3].color = {1.0f, 0.66f, 0.32f}; lights.points[3].range=24.f;
  lampOn = ridgeMode; /* ridge headlamp ON by default; courtyard OFF */
  lights.points[1].pos={env.firePos.x, .22f, env.firePos.z};
  lights.pointCount=1;
  if(ridgeMode){
    /* Ridge pair walks AWAY from the SE camera along the crest (-u):
       hero leads at its default spot (on the crest line, s~-0.17),
       companion trails 1.35m behind along +u (same s, nearer camera).
       Pos/yaw MUST be set before Y seating + footprint seeding below. */
    const float ru_x = 0.874f, ru_z = 0.486f; /* crest axis u (ridge.hpp) */
    heroYaw = -2.08f;     /* front=(-sin yaw,-cos yaw)=+u: walks into the beam */
    companionYaw = heroYaw;
    companionPos = {heroPos.x - ru_x*1.35f, 0.f, heroPos.z - ru_z*1.35f};
    heroPos.y = ridgeSurfaceHeightAt(heroPos.x, heroPos.z);
    companionPos.y = ridgeSurfaceHeightAt(companionPos.x, companionPos.z);
    /* mid-walk ridge shot: pre-seed dotted tracks behind the roped pair,
       prints seated on the ridge surface (groundY fn outlives both calls) */
    std::function<float(float,float)> ridgeGroundY =
      [](float x, float z){ return ridgeSurfaceHeightAt(x, z); };
    footprints.seedBehind(heroPos, heroYaw, 14, 0.55f, -1, 0.f, &ridgeGroundY);
    footprints.seedBehind(companionPos, companionYaw, 14, 0.55f, +1, 0.f, &ridgeGroundY);
    /* Mask tracks behind the pair (the mesh above is no longer drawn —
       prints render through the snow mask in the shader): stamp 14 prints
       per figure walking back along -front at the same 0.55m stride,
       sides mirroring seedBehind's firstSide (hero -1, companion +1).
       XZ only — figure seating Y is irrelevant to the mask. */
    {
      auto stampTrail = [&](const Vec3& figPos, float yaw, int firstSide){
        const float fx = -std::sin(yaw), fz = -std::cos(yaw); /* front */
        for(int k=0;k<14;k++){
          const float dist = (float)(k+1)*0.55f;
          const int side = (k%2==0) ? firstSide : -firstSide;
          snowMask.stampPrint(figPos.x - fx*dist, figPos.z - fz*dist, yaw, side);
        }
      };
      stampTrail(heroPos, heroYaw, -1);
      stampTrail(companionPos, companionYaw, +1);
    }
    /* v9 compromise (was az 1.02/el .66/dist 12, crest too vertical-narrow):
       az .62 keeps the eye SE of the crest but less aligned with +u, so the
       crest recedes diagonally and more of the s>0 ice face shows.
       Proofs: camRight=(cos .62,0,-sin .62)=(.814,0,-.581); dot with
       v=(.486,-.874) = .903 > 0 (ice s>0 stays frame-right);
       forwardXZ=(-sin .62,-cos .62)=(-.581,-.814); dot with -u=(-.874,-.486)
       = .903 > .75 (view still recedes along the crest). */
    /* w15-instagram-look: flip the ledge from "\" to "/" diagonal with the
       eye NW of the crest (az -1.40, el .70, dist 13.0) so the pair reads
       ~11.5% of frame height in 4:5 portrait and ~50% of the frame is dark
       void, matching ref2/ref3. */
    cam.az = -1.40f;
    cam.el = 0.70f;
    cam.dist = 13.0f;
    lights.points[0].intensity = 0.f;
  }
  simTime=0;
  return true;
}

void World::shutdown(){
#ifdef __ANDROID__
  gAndroidShadowGate.reset();
#endif
  for(auto& g: gpuEnv) g.release();
  for(auto& g: gpuEnvLod) g.release();
  gpuEnvLod.clear();
  for(auto& g: gpuHero) g.release();
  for(auto& g: gpuCompanion) g.release();
  quadMesh.release(); discMesh.release(); ropeMesh.release();
  footprintGpu.release();
  releaseTexture(snowMaskTex);
  releaseTexture(stoneHeightTex);
  releaseTexture(groundHeightTex);
  releaseTexture(woodHeightTex);
  releaseTexture(woodNormalTex);
  releaseTexture(woodRoughTex);
  renderer.setSnowMask(0, 0.f, 0.f, 14.f); /* maskValid off before renderer shutdown */
  renderer.setHeightMap(0);                /* default height off before renderer shutdown */
  gFoliage.shutdown();
  renderer.shutdown();
  flameTexId = glowTexId = streakTexId = 0; /* avoid stale ids if init() is called again */
  gl.destroy();
}

float World::updateGust(float dt, float t){
  gustTimer -= dt;
  /* deterministic-ish: use sin hash of t so probes are reproducible without rng state */
  if(gustTimer<=0){
    gustTimer = 3.f + std::fmod(std::abs(std::sin(t*12.9898f)*43758.5453f), 5.f);
    float h = std::fmod(std::abs(std::sin(t*78.233f)*12543.21f), 1.f);
    gustTarget = h<.45f ? .7f + h*2.f : h*.25f;
  }
  gust += (gustTarget-gust)*std::min(1.f, dt*1.4f);
  float s = std::sin(t*.7f)*.12f + std::sin(t*2.3f)*.05f;
  return std::max(0.f, gust+s);
}

static Pose poseForWalk(float phase, float speedNorm, float bobT){
  Pose p;
  float amp = std::min(1.f, speedNorm);
  float s = std::sin(phase)*.5f*amp;
  p.legSwingL = s; p.legSwingR = -s;
  /* figure.cpp convention: knee FLEXION is NEGATIVE (shin folds back) */
  p.kneeL = -(std::max(0.f,-std::sin(phase))*.7f*amp + .04f);
  p.kneeR = -(std::max(0.f, std::sin(phase))*.7f*amp + .04f);
  p.armSwingL = -s*.75f; p.armSwingR = s*.75f;
  p.elbowL = .18f + std::max(0.f, std::sin(phase))*.25f*amp;
  p.elbowR = .18f + std::max(0.f,-std::sin(phase))*.25f*amp;
  p.bobY = std::abs(std::sin(phase))*.035f*amp + std::sin(bobT*1.4f)*.008f;
  p.scarfSway = -.1f;
  return p;
}

void World::updateFigurePoses(float dt){
  (void)dt;
  /* hero pose set in stepAndDraw via walkPhase; companion idles */
}

void World::applyScript(const ScriptState& s, float dt){
  if(dt<=0) return;
  /* Scrape trail baseline: XZ before this step's move + clamp/colliders. */
  const float prevX = heroPos.x, prevZ = heroPos.z;
  Vec3 wish = s.moveDir * std::min(1.f, s.moveMag);
  float sp = wish.length();
  /* walkAmp damps the pose to rest when idle (else it freezes mid-stride) */
  float ampTarget = sp > 0.01f ? std::min(1.f, sp) : 0.f;
  walkAmp += (ampTarget - walkAmp) * std::min(1.f, dt*8.f);
  if(sp > 0.01f){
    Vec3 dir = wish / sp;
    float speed = 3.1f * sp * (1.f - std::min(.45f, gust*.18f));
    heroPos += dir * (speed*dt);
    /* figure.cpp: front = (-sin yaw, 0, -cos yaw) => yaw = atan2(-dx, -dz) */
    float target = std::atan2(-dir.x, -dir.z);
    heroYaw = approachAngle(heroYaw, target, dt*10.f);
    walkPhase += dt*7.5f;
    /* footprint cadence: one alternating print per 0.55m of intended travel
       (speed*dt, before bounds/collider clamps — acceptable simplification) */
    footAccum += speed*dt;
    while(footAccum >= 0.55f){
      footprints.spawn(heroPos, heroYaw, footSide, simTime);
      snowMask.stampPrint(heroPos.x, heroPos.z, heroYaw, footSide); /* before side toggle */
      footSide = -footSide;
      footAccum -= 0.55f;
    }
  }
  heroPos.x = clampf(heroPos.x, -11.5f, 11.5f);
  heroPos.z = clampf(heroPos.z, -11.5f, 11.5f);
  for(auto& c : env.colliders){
    float dx=heroPos.x-c.x, dz=heroPos.z-c.z, rr=c.r+.32f, d2=dx*dx+dz*dz;
    if(d2 < rr*rr && d2>1e-6f){ float d=std::sqrt(d2); heroPos.x=c.x+dx/d*rr; heroPos.z=c.z+dz/d*rr; }
  }
  if(ridgeMode){
    heroPos.y = ridgeSurfaceHeightAt(heroPos.x, heroPos.z);
    companionPos.y = ridgeSurfaceHeightAt(companionPos.x, companionPos.z);
  }
  /* continuous scrape between last step's resolved XZ and this step's
     (after clamp+colliders); width 0.24m ~ boot width */
  {
    const float dx = heroPos.x - prevX, dz = heroPos.z - prevZ;
    if(std::sqrt(dx*dx + dz*dz) > 0.01f)
      snowMask.stampScrape(prevX, prevZ, heroPos.x, heroPos.z, 0.24f);
  }
  lampOn = s.lampOn;
  warm = s.warm;
}

void World::advance(float dt){
  const float h = 1.f/120.f;
  simTime += dt;
  snowMask.update(dt); /* tau=45s decay: marks dirty once >0.004 accumulated */
  footprints.update(simTime); /* cull prints older than kLifetime (dirties only on cull) */
  /* gust update once per advance using simTime base */
  updateGust(dt, simTime);
  /* companion: ridge follow only (trails 1.35m behind hero, prints trail).
     v15c: courtyard (Ref1) has ONE heroine — no companion simulation,
     draw, shadow caster, lamp spot/cone or rope when !ridgeMode. */
  if(ridgeMode){
    float fhx = -std::sin(heroYaw), fhz = -std::cos(heroYaw);
    float ax = heroPos.x - fhx*1.35f;
    float az = heroPos.z - fhz*1.35f;
    float dx = ax - companionPos.x;
    float dz = az - companionPos.z;
    float dist = std::sqrt(dx*dx + dz*dz);
    float step = std::min(dist, 3.1f*dt);
    if(dist > 0.02f){
      float dirX = dx / dist;
      float dirZ = dz / dist;
      companionPos.x += dirX * step;
      companionPos.z += dirZ * step;
      companionYaw = approachAngle(companionYaw, std::atan2(-dirX, -dirZ), dt*5.f);
      compFootAccum += step;
      while(compFootAccum >= 0.55f){
        snowMask.stampPrint(companionPos.x, companionPos.z, companionYaw, compFootSide);
        footprints.spawn(companionPos, companionYaw, compFootSide, simTime);
        compFootSide = -compFootSide;
        compFootAccum -= 0.55f;
      }
    }
    companionPos.y = ridgeSurfaceHeightAt(companionPos.x, companionPos.z);
  }
  /* snow fall (used even without draw so probes match). v12: wrap boxes are
     recentred on the hero (±10m XZ, y 0..10) so flakes keep filling the
     visible area, and the 300 dedicated cone particles wrap into a 7x7x5m
     box 2.6m ahead of the hero (inside the headlamp cone). */
  float g = gust;
  const float fxRate = fxRateFromProp();
  const float fxDt = dt * fxRate;
  const float fxTime = simTime * fxRate;
  Vec3 facingW{-std::sin(heroYaw), 0.f, -std::cos(heroYaw)};
  Vec3 coneAnchor = heroPos + facingW*2.6f;
  auto stepSnow = [&](SnowP& p, float windScale, float cx, float cz, float hx, float hz, float yLo, float yHi){
    /* far layer (fallScale 0.55) falls slower and drifts at 0.6x wind speed;
       sway terms keep their full amplitude (they are not wind-driven). */
    p.p.x += (p.vx*(.7f+g*2.2f)*windScale + std::sin(fxTime*1.3f+p.phase)*.25f)*fxDt;
    p.p.y -= p.vy*p.fallScale*fxDt*(1.f+g*.25f);
    p.p.z += std::cos(fxTime*.9f+p.phase)*.18f*fxDt;
    if(p.p.y < yLo){
      p.p.y = yHi - std::fmod(p.phase*7.3f, yHi-yLo);
      p.p.x = cx + std::sin(p.phase*13.7f)*hx;
      p.p.z = cz + std::cos(p.phase*9.1f)*hz;
    }
    while(p.p.x > cx+hx) p.p.x -= 2.f*hx;
    while(p.p.x < cx-hx) p.p.x += 2.f*hx;
    while(p.p.z > cz+hz) p.p.z -= 2.f*hz;
    while(p.p.z < cz-hz) p.p.z += 2.f*hz;
  };
  for(auto& p : snow) stepSnow(p, (p.fallScale < 0.99f) ? 0.6f : 1.0f, heroPos.x, heroPos.z, 10.f, 10.f, heroPos.y, heroPos.y+10.f);
  for(auto& p : coneSnow) stepSnow(p, 1.0f, coneAnchor.x, coneAnchor.z, 3.5f, 3.5f, heroPos.y, heroPos.y+5.f);
  (void)h;
}

void World::drawFlames(float t, float flick, float g){
  /* t is the FX clock (simTime * fxRate), so all t*... flicker frequencies
     below run at the tuned fire rate without touching the world clock. */
  /* v13: outer/mid HDR tints scaled x0.85 (v12 2.4..3.4 -> 2.05..2.90)
     and the gust-leaning tongues x0.85 to stop bloom flooding the lower
     frame; core + hot-core tongue tints stay at v12 levels so the visible
     flame core keeps >=220 sRGB over >=300px. Sizes/opacities kept. */
  /* v16: brazier/timber basket shrinks ~0.65x in environment.cpp, so the
     flame sprite centers are lowered .54-.76 -> .37-.52 (same sizes/tints/
     opacities) to burst above the smaller basket rim instead of floating. */
  struct FL{ float s; Vec3 tint; float op; float y; };
  FL defs[4] = {
    {0.62f, {2.05f,0.89f,0.26f}, .70f, .37f},
    {0.40f, {2.55f,1.28f,0.38f}, .80f, .42f},
    {0.28f, {2.90f,1.53f,0.51f}, .85f, .48f},
    {0.12f, {3.60f,2.00f,0.70f}, .95f, .52f},
  };
  if(!flameTexId) flameTexId = uploadTexture(tex.flame, true); /* member, set in init */
#ifdef __ANDROID__
  const int nMain=2, nCore=1, nLick=1;
#else
  const int nMain=4, nCore=2, nLick=2;
#endif
  for(int i=0;i<nMain;i++){
    float ph = (float)i*1.7f;
    float sc = defs[i].s * (1.f + std::sin(t*9.f+ph)*.18f*gFireFlicker + flick*.1f*gFireFlicker - g*.1f);
    Vec3 c = Vec3{env.firePos.x + std::sin(t*7.f+ph)*.02f*gFireFlicker, defs[i].y + std::sin(t*7.f+ph)*.03f*gFireFlicker, env.firePos.z};
    renderer.drawSprite(quadMesh, c, sc, sc*1.45f, defs[i].tint, defs[i].op, flameTexId);
  }
  /* 2 hot-core tongues (0.12-0.22m): extra HDR punch for a >=300px >=220 core */
  for(int i=0;i<nCore;i++){
    float ph = 5.3f + (float)i*2.1f;
    float sc = (i==0 ? .22f : .12f) * (1.f + std::sin(t*11.f+ph)*.20f*gFireFlicker + flick*.12f*gFireFlicker);
    Vec3 c{ env.firePos.x + std::sin(t*8.f+ph)*.035f*gFireFlicker,
            .46f + (float)i*.055f + std::sin(t*9.f+ph)*.025f*gFireFlicker,
            env.firePos.z + std::cos(t*7.f+ph)*.03f*gFireFlicker };
    renderer.drawSprite(quadMesh, c, sc, sc*1.60f, {3.8f,2.20f,.85f}, .95f, flameTexId);
  }
  /* 2 gust-leaning licking tongues: roll toward projected wind (+X/-Z, down) */
  {
    Vec3 windXZ = Vec3{1.0f, 0.f, -0.35f}.normalized();
    Vec3 wind3{windXZ.x, -.45f, windXZ.z};
    float leanRoll = std::atan2(wind3.dot(camUp), wind3.dot(camRight)) * (0.35f + g*.45f);
    for(int i=0;i<nLick;i++){
      float ph = 3.1f + (float)i*2.7f;
      float sc = (.30f + .12f*std::sin(t*8.f+ph)*gFireFlicker) * (1.f + g*.25f);
      Vec3 c{ env.firePos.x + .06f + std::sin(t*9.f+ph)*.04f*gFireFlicker + g*.10f,
              .48f + .04f*(float)i + std::cos(t*10.f+ph)*.03f*gFireFlicker,
              env.firePos.z + std::cos(t*6.f+ph)*.04f*gFireFlicker };
      renderer.drawSpriteRoll(quadMesh, c, sc*.75f, sc*1.35f, {2.38f,1.15f,.32f}, .80f - g*.12f, flameTexId, leanRoll);
    }
  }
  /* v13 ember pool glow on ground: inner r .45m op .20 (v12 .55/.28),
     outer r 1.4m op .07 (v12 1.9/.12) — discMesh radius 1.5m =>
     scale .30 / .9333. Tints kept so the inner core stays amber. */
  if(!glowTexId) glowTexId = uploadTexture(tex.glow, true); /* member, set in init */
  Mat4 gmIn = Mat4::fromTRS({env.firePos.x, .03f, env.firePos.z}, { -3.14159265f/2.f,0,0 }, {.30f,.30f,.30f});
  Material em; em.map=glowTexId; em.hasMap=true; em.additive=true;
  em.opacity = .20f + flick*.035f*gFireFlicker + warm*.06f;
  em.albedoTint = {2.2f,.95f,.28f};
  renderer.drawSolid(discMesh, gmIn, em);
  Mat4 gmOut = Mat4::fromTRS({env.firePos.x, .025f, env.firePos.z}, { -3.14159265f/2.f,0,0 }, {.9333f,.9333f,.9333f});
  em.opacity = .07f + flick*.02f*gFireFlicker + warm*.03f;
  em.albedoTint = {1.8f,.62f,.16f};
  renderer.drawSolid(discMesh, gmOut, em);
}

void World::drawLampCones(float t){
  /* Volumetric headlamp cones: additive glow billboards stepped along each
     lamp dir (pos/dir mirror the spots in stepAndDraw exactly, incl. the
     -0.22 hero / -0.38 companion tilts). figPos.y is already surface-
     seated in ridge mode, so lamp height (1.58 above it) is correct in
     both scenes. Glow sprites are billboards, so the beam reads from any
     camera angle; opacity decays exp(-t/3.2) while size grows linearly,
     approximating a scattering cone. v14: warm volumetric tint toward ref2
     (hero {1,.72,.38}, companion {1,.68,.34}); per-step opacity/size and
     the v12 total additive budget (~0.08335) are unchanged, so no blowout. */
  if(!glowTexId) glowTexId = uploadTexture(tex.glow, true); /* member, set in init */
  if(!lampOn) return;
#ifdef __ANDROID__
  /* w13-sprites: fewer additive glow billboards with matched energy budget */
  const int STEPS = 4, CSTEPS = 3;
#else
  const int STEPS = 7, CSTEPS = 7;
#endif
  /* hero cone (5.2m): v11 drastically cuts additive stacking — per-step
     opacity .016*exp(-d/3.2) with 7 smaller sprites so the beam reads as a
     soft warm haze ahead of the hero instead of a clipped white blob.
     v12: .0135*exp(-d/3.2)*(1.40-0.70*u) -> sum ~0.0473 (v11 .0486). */
  {
    Vec3 facing{-std::sin(heroYaw), 0, -std::cos(heroYaw)};
    Vec3 lampPos = heroPos + facing*.18f + Vec3{0, 1.58f, 0};
    Vec3 dir = (facing + Vec3{0, -.85f, 0}).normalized();
    for(int s=0;s<STEPS;s++){
      float d = 0.4f + (5.0f-0.4f) * (float)s/(float)(STEPS-1);
      float u = (float)s/(float)(STEPS-1);
      Vec3 c = lampPos + dir*d;
      /* w15-instagram-look: broad soft warm haze over a 5.0m throw so the
         focused beam reads like ref2's billowing oasis instead of a hard slab. */
      float size = 1.10f + d*0.90f;
      float coreW = 1.10f - 0.28f*u;
      float op = .055f * std::exp(-d/2.8f) * coreW;
      op *= 0.92f + 0.08f*std::sin(t*23.f + (float)s);
#ifdef __ANDROID__
      op *= 1.75f; /* 7/4: preserve total additive haze */
#endif
      Vec3 tint{1.0f, 0.73f, 0.40f};
      renderer.drawSprite(quadMesh, c, size, size*0.85f, tint, op, glowTexId);
    }
  }
  /* companion cone (3.8m, dimmer, no flicker) — ridge only (v15c courtyard
     hides companion entirely):
     v12: .0093*exp(-d/3.2)*(1.30-0.60*u) -> sum ~0.0360 (v11 .0364). */
  if(ridgeMode){
    Vec3 facing{-std::sin(companionYaw), 0, -std::cos(companionYaw)};
    Vec3 lampPos = companionPos + facing*.18f + Vec3{0, 1.58f, 0};
    Vec3 dir = (facing + Vec3{0, -.38f, 0}).normalized();
    for(int s=0;s<CSTEPS;s++){
      float d = 0.7f + (3.8f-0.7f) * (float)s/(float)(CSTEPS-1);
      float u = (float)s/(float)(CSTEPS-1);
      Vec3 c = lampPos + dir*d;
      float size = 0.15f + d*0.18f;
      float coreW = 1.30f - 0.60f*u;
      float op = .014f * 0.85f * std::exp(-d/3.6f) * coreW;
#ifdef __ANDROID__
      op *= 7.f/3.f; /* preserve total additive haze */
#endif
      Vec3 tint{1.0f, 0.70f, 0.36f};
      renderer.drawSprite(quadMesh, c, size, size*0.85f, tint, op, glowTexId);
    }
  }
}

void World::drawParticles(float t, float g){
  /* t is the FX clock (simTime * fxRate): ember life and turbulence slow with
     the fire; snow streak/particle tinting below uses only positions/lights. */
  /* Two-speed wind-driven snow, tinted by LOCAL light (CPU, per particle):
     - FAR layer (fallScale .55, size .022): slow dim specks that sit in the
       exponential fog — constant cool tint, they never ignite.
     - NEAR layer (size .05): round flakes + a stretched-streak subset.
       Outside any warm light they stay moonlit-dim so the dark sky stays
       dark; inside the hero lamp cone / brazier pool they ignite.
     Streaks: elongated quads (sizeX>>sizeY) rolled by drawSpriteRoll so
     the long axis follows the projected wind — roll = atan2(wind3.U,
     wind3.R) against this frame's camRight/camUp (extracted from the
     view matrix in stepAndDraw). wind3 = {windXZ.x, -0.45, windXZ.y}
     with windXZ = normalize(1.0, -0.35): matching advance()'s +X drift
     (plus a slight -Z), with -0.45 vertical (v12, was -0.18) so falling streaks tilt
     DOWN-screen along their (falling) motion — U carries +Y, so a
     negative roll angle tips +X toward -U, i.e. downward on screen.
     Because the roll is per-camera, the same world wind projects to a
     shallow diagonal in the courtyard cam and a steep one in the ridge
     cam (see stepAndDraw for the numeric proof values). */
  if(!glowTexId) glowTexId = uploadTexture(tex.glow, true); /* member, set in init */
  if(!streakTexId) streakTexId = uploadTexture(tex.streak, true); /* member, set in init */

  /* mirror of the stepAndDraw hero spot (slot 0): same pos/dir math so
     tinting matches the lit cone on the ground. heroPos.y is the ridge
     surface height in ridge mode (hero already seated) — correct here. */
  Vec3 facing{-std::sin(heroYaw), 0, -std::cos(heroYaw)};
  Vec3 lampPos = heroPos + facing*.18f + Vec3{0, 1.58f, 0};
  Vec3 lampDir = (facing + Vec3{0, -.70f, 0}).normalized();
  Vec3 fireC{env.firePos.x, .42f, env.firePos.z};

  /* Streak roll, once per call, from this frame's camera basis (set in
     stepAndDraw after CameraRig::place). windXZ = normalize(1.0, -0.35):
     dominant +X drift with a slight -Z, matching advance()'s snow motion
     (vx*(.7+g*2.2) along +X; z sway is a small cosine, no net -Z drift —
     the -0.35 term is the shared world-wind convention). wind3 adds
     -0.45 vertical (v12, was -0.18): falling streaks tilt downwind/down-screen
     along their motion, so the long axis tips toward -U (negative roll).
     Proof values: courtyard cam roll = -18.0deg at az .22/el .55,
     ridge cam roll = -45.3deg at az .62/el .64 with v14 wind3.y=-1.0
     (v13 was -28.8deg at wind3.y=-0.45); ref2/ref3 dashes sit at 40-50deg. */
  float streakRoll = 0.f, streakRollShallow = 0.f;
  {
    Vec3 windXZ = Vec3{1.0f, 0.f, -0.35f}.normalized();
    Vec3 wind3{windXZ.x, -0.55f, windXZ.z};
    streakRoll = std::atan2(wind3.dot(camUp), wind3.dot(camRight));
    /* v21: a slightly shallower subset plus +/-7deg per-particle
       roll jitter breaks the mechanical parallel look; under the 4:5 ridge
       cam both layers land at ~37-45deg like ref2/ref3. */
    Vec3 wind3s{windXZ.x, -0.62f, windXZ.z};
    streakRollShallow = std::atan2(wind3s.dot(camUp), wind3s.dot(camRight));
  }
  auto streakRollFor = [&](int idx)->float{
    float base = ((idx % 2) == 0) ? streakRollShallow : streakRoll;
    return base + std::sin(idx*12.9898f + 1.7f) * 0.122f;
  };
#ifdef __ANDROID__
  /* w13-sprites: proportional Android submit caps (~370 courtyard / ~580
     ridge max vs ~1000-1400 / up to 3500). Cheap behind-camera + range cull
     trims off-screen flakes before the ~7-8 uniform uploads per drawSprite. */
  /* w15-perf: cancel ~140 per-sprite uniform+draw calls in the courtyard
     (each drawSprite is 7 glUniform* + a draw) — the profile floor is CPU
     submit-bound, not fill-bound. Ridge keeps denser blizzard streaks. */
  const int kConeRoundCap = 20, kConeStreakCap = 20;
  const int kFarCap = 24, kRoundCap = 30;
  const int kStreakCap = ridgeMode ? 240 : 60;
  const Vec3 camFwd = -(camRight.cross(camUp));
  /* w16-mobile-pack: range cull 26m -> 22m; flakes beyond 22m are sub-pixel
     and fog-faded at the 768x432 FBO, so look is unchanged. */
  auto visibleParticle = [&](const Vec3& p)->bool{
    Vec3 dv = p - camEye;
    return dv.dot(camFwd) > 0.1f && dv.dot(dv) < 22.f*22.f;
  };
#else
  const int kConeRoundCap = 160, kConeStreakCap = ridgeMode ? 220 : 170;
  const int kFarCap = 220, kRoundCap = ridgeMode ? 220 : 210;
  const int kStreakCap = ridgeMode ? 7500 : 580;
#endif

  /* v21 budget + w25 dash trim: dedicated cone layer (round<=160 + streak<=170) drawn
     FIRST, then far 220 + near round 180 + ridge streaks<=2800 (courtyard
     stays 580), near-lens culled at 4.5m so dense blizzard dashes do not
     balloon into blotches. Caps are checked before each draw so a layer can
     never starve the streaks that matter most. */
  int coneRoundN=0, coneStreakN=0;
  int farN=0, roundN=0, streakN=0;
  /* Dedicated cone snow (300 particles wrapped into the lamp's 7x7x5m
     box by advance()): drawn BEFORE capped general layers so particles
     that ignite inside the beam are never starved by low indices. */
  if(lampOn){
    for(size_t i=0;i<coneSnow.size();i++){
      const SnowP& p = coneSnow[i];
      if(p.p.y < heroPos.y || p.p.y > heroPos.y+5.f) continue;
#ifdef __ANDROID__
      if(!visibleParticle(p.p)) continue;
#endif
      Vec3 toP = p.p - lampPos;
      float d = toP.length();
      if(d<20.f && d>1e-4f && toP.normalized().dot(lampDir) > 0.55f){
        Vec3 tint{1.25f,0.84f,0.42f};
        if(coneRoundN<kConeRoundCap){
          renderer.drawSprite(quadMesh, p.p, p.size, p.size, tint, 0.42f, glowTexId);
          coneRoundN++;
        }
        if((i%2)==0 && coneStreakN<kConeStreakCap){
          float sx = (.10f + g*.10f);
          renderer.drawSpriteRoll(quadMesh, p.p, sx, .038f, tint, 0.92f, streakTexId, streakRollFor((int)i));
          coneStreakN++;
        }
      }
    }
  }
  for(size_t i=0;i<snow.size();i++){
    const SnowP& p = snow[i];
    if(p.p.y<0||p.p.y>18) continue;
#ifdef __ANDROID__
    if(!visibleParticle(p.p)) continue;
#endif
    bool isFar = p.fallScale < 0.99f;
    if(isFar){
      if(farN>=kFarCap) continue;
      /* shader fog fade (density .045+g*.032) does the depth dimming */
      renderer.drawSprite(quadMesh, p.p, p.size, p.size, (ridgeMode && lampOn) ? Vec3{0.80f,0.70f,0.58f} : Vec3{0.52f,0.58f,0.68f}, .20f, glowTexId);
      farN++;
      continue;
    }
    /* near layer: classify local light */
    bool inCone = false;
    if(lampOn){
      Vec3 toP = p.p - lampPos;
      float d = toP.length();
      if(d<20.f && d>1e-4f && toP.normalized().dot(lampDir) > 0.55f) inCone = true;
    }
    bool nearFire = false;
    if(!ridgeMode){
      Vec3 fd = p.p - fireC;
      if(fd.length() < 6.5f) nearFire = true;
    }
    Vec3 tint; float roundOp, streakOp;
    if(inCone){ tint={1.25f,0.84f,0.42f}; roundOp=0.42f; streakOp=0.72f; }
    else if(nearFire){ tint={1.f,.62f,.26f}; roundOp=.36f; streakOp=.58f; }
    else { tint=(ridgeMode && lampOn) ? Vec3{0.88f,0.92f,1.0f} : Vec3{.60f,.74f,.95f}; roundOp=.40f; streakOp=ridgeMode?(lampOn?1.55f:1.25f):.60f; }
    /* round near flake: roll 0 (square-ish quad, rotation invisible) */
    if(roundN<kRoundCap){
      renderer.drawSprite(quadMesh, p.p, p.size, p.size, tint, roundOp, glowTexId);
      roundN++;
    }
    /* streak subset: ridge takes every other near particle over the full
       y<18 wrap band (cap 1700, near-lens cull 5.5m) with varied sx/sy and
       jittered shallow+diagonal rolls; courtyard keeps the v14 v20 budget. */
    if(ridgeMode ? ((i%2)==0 && p.p.y<18.f && streakN<kStreakCap && (p.p-camEye).length()>5.5f)
                 : ((i%3)==0 && p.p.y<16.f && streakN<kStreakCap)){
      float sx = ridgeMode ? (0.10f + g*0.10f) * (0.65f + 0.55f * (float)(i & 15) / 15.f)
                           : (0.25f + g*0.26f);
      float sy = ridgeMode ? 0.038f : 0.062f;
      renderer.drawSpriteRoll(quadMesh, p.p, sx, sy, tint, streakOp, streakTexId, streakRollFor((int)i));
      streakN++;
    }
  }
  if(!ridgeMode){
    for(size_t i=0;i<emberDat.size();i++){
      auto& d = emberDat[i];
      float life = std::fmod(t*d.speed + d.sway, 1.f);
      float rise = life*3.1f;
      /* v12 per-ember upward turbulence: sin(t + index) so the
         plume reads organic instead of a uniform column (no rng draws). */
      const float idx = (float)i;
      float turbX = std::sin(t*1.1f + idx*2.399f) * (.10f + .22f*life);
      float turbZ = std::cos(t*0.9f + idx*1.731f) * (.10f + .22f*life);
      float turbY = std::sin(t*1.7f + idx*0.913f) * .05f;
      Vec3 c{
        env.firePos.x + std::sin(d.sway+t*1.5f)*.12f + d.drift*life + g*life*2.4f + turbX,
        .38f + rise + turbY,
        env.firePos.z + std::cos(d.sway+t*1.2f)*.12f + g*life*.9f + turbZ
      };
      renderer.drawSprite(quadMesh, c, .055f, .055f, {2.0f,.65f,.15f}, .65f-g*.10f, glowTexId);
    }
  }
}

void World::drawRope(){
  /* v15c: Ref1 courtyard has NO companion and NO rope — ridge only. */
  if(!ridgeMode) return;
  /* rope as solid thin boxes (unit cube scaled per segment): visible from
     all sides, unlike the old flat quads which vanished edge-on. */
  if(!ropeMesh.valid() || materials.size()<=22) return;
  Vec3 a = heroPos + Vec3{0,1.05f,0};
  Vec3 b = companionPos + Vec3{0,1.05f,0};
  float d = (b-a).length();
#ifdef __ANDROID__
  const int SEG=10;
#else
  const int SEG=20;
#endif
  Vec3 prev=a;
  for(int i=1;i<=SEG;i++){
    float u=(float)i/SEG;
    float sag = std::sin(u*3.14159265f)*(.15f+d*.04f);
    float sway = std::sin(simTime*2.1f+u*5.f)*.05f*std::sin(u*3.14159265f);
    Vec3 cur{ a.x+(b.x-a.x)*u, a.y+(b.y-a.y)*u - sag, a.z+(b.z-a.z)*u + sway };
    Vec3 mid=(prev+cur)*.5f;
    Vec3 dir=(cur-prev); float len=dir.length(); if(len<1e-5f){ prev=cur; continue; }
    dir=dir/len;
    float yaw = std::atan2(dir.x, dir.z);
    float pitchX = -std::asin(clampf(dir.y, -1.f, 1.f));
    Mat4 m = Mat4::fromTRS(mid, {pitchX, yaw, 0}, {.028f, .028f, len*1.2f});
    renderer.drawSolid(ropeMesh, m, materials[22]);
    prev=cur;
  }
}

void World::stepAndDraw(float dt){
  if(dt<=0) dt = 1.f/60.f;
#ifdef __ANDROID__
  /* w13-sprites: up to 6 advance() calls at 50ms dt was pure CPU overhead
     (snow drift is linear in dt). One step for dt>=1/60, at most two below. */
  const float sub = (dt >= 1.f/60.f) ? dt : (1.f/120.f);
#else
  const float sub = 1.f/120.f;
#endif
  float remaining = dt;
  while(remaining > 1e-6f){
    float h = std::min(sub, remaining);
    advance(h);
    remaining -= h;
  }
  float t = simTime;
  float g = gust;
  const float fxT = t * fxRateFromProp(); /* fire/particle FX clock only */
#ifdef __ANDROID__
  gFireFlicker = fireFlickerFromProp();
  /* w14-fire: slow 2-sine organic breath (strobe fix also needs a static
     fire light below, so the 1-tap 16-bit fire shadow compare never snaps). */
  float flick = std::sin(fxT*3.1f)*.65f + std::sin(fxT*5.7f+1.7f)*.35f;
#else
  float flick = std::sin(fxT*11.3f)*.5f + std::sin(fxT*23.7f+1.7f)*.3f + std::sin(fxT*5.1f)*.2f;
#endif
  /* fire light slot 0: static position on Android — w13-sprites caches the
     shadow depth passes behind AndroidShadowGate, so a jittering light against
     a 256^2 1-tap 16-bit sampler2DShadow makes the radial palisade fan pop
     on/off discontinuously. Desktop keeps its original jitter. */
#ifdef __ANDROID__
  lights.points[0].pos = {env.firePos.x, .75f, env.firePos.z};
#else
  lights.points[0].pos = {env.firePos.x + std::sin(fxT*7.f)*.03f, .75f+flick*.02f, env.firePos.z + std::cos(fxT*6.f)*.03f};
#endif
  /* w15-instagram-look: fire range 5.2 -> 3.8 (init), base 7.2 -> 5.0
     (cap 6.5) so the amber pool concentrates at the brazier while the outer
     courtyard ground fades back to blue-slate; flame core tints unchanged. */
  lights.points[0].intensity = std::min(6.5f, std::max(1.f, 5.0f + flick*(1.4f*gFireFlicker) - g*1.4f + warm*1.6f));
  if(ridgeMode) lights.points[0].intensity = 0.f;
  /* v13 slot 1: low warm bounce tightened 3.5 -> 1.2 (flick .9 -> .3,
     gust .8 -> .3, warm 1.1 -> .4; range 3.8), flicker-synced */
  if(!ridgeMode){
    lights.points[1].intensity = std::max(.6f, 1.2f + flick*(0.3f*gFireFlicker) - g*0.3f + warm*0.4f);
  }
  /* w25: ridge fog trimmed {0.018,.026,.040} to hold lower-band L ~38 with
     the lifted rock tint; courtyard fog B .058->.068 and sky B .042->.048
     restore a soft blue-grey arch haze with global B/R ~1.12. Under the
     headlamp, exposure +0.14 shifts energy into mid-cone fill without
     increasing the clipped core. v24 ridge notes:
     fogColor {0.0205,.029,.0445}) so the lower band stays L~37 with <3% snow
     while trimmed ridge moon/ambient/snow/rock tints hold ice near p5.
     Courtyard fog/sky are pulled back ({0.014,.029,.058} /
     {0.012,.025,.042}) to kill the global blue overshoot; the separate
     courtyard arch-mist spot below restores archFog B/R ~1.26 locally.
     With the headlamp on, cold moon/ambient are dimmed so the warm cone
     owns bright pixels instead of clipping the snow. */
  lights.fogDensity = (ridgeMode ? .055f : .038f) + g*.025f;
  lights.fogColor = ridgeMode ? Vec3{0.025f, 0.030f, 0.040f}
                              : Vec3{0.014f, 0.024f, 0.038f};
  lights.exposure = 1.38f - std::min(.14f, g*.07f) + ((ridgeMode && lampOn) ? 0.02f : 0.f);
  if(ridgeMode && lampOn){ lights.moonIntensity *= 0.40f; lights.ambientIntensity *= 0.58f; }

  /* Headlamp spots (hero slot 0, companion slot 1) — set BEFORE beginFrame.
     w25 widens hero spot (.56-.26 -> .30-.01 at range 42, peak 2.02->1.30)
     and companion spot (.62-.32 -> .40-.10, 0.25->0.45), pushing warm fill
     points[3] ahead to 7.0m (0.07->0.55, range 14->34) so the cone sweeps
     the snow shelf broadly with clipped CC <100 px and cone R/B ~1.22.
     v24 notes:
     widening the cone (.62-.32 -> .56-.26) and warming the tint; together
     with the trimmed ridge snow/particle tints this keeps cone bright170
     R/B ~1.18 and largest clipped CC ~77 px (v23 206 px). */
  lights.pointCount = (ridgeMode && lampOn) ? 4 : (ridgeMode ? 1 : 3);
  if(lampOn){
    Vec3 facing{-std::sin(heroYaw),0,-std::cos(heroYaw)};
    lights.spots[0].pos = heroPos + facing*.18f + Vec3{0,1.58f,0};
    lights.spots[0].dir = (facing + Vec3{0,-.85f,0}).normalized();
    /* v21: warmer cream beam (blue cut) spread over a wider, flatter cone
       so bright>170 R/B rises to ~1.18 without a huge clipped core. */
    /* w15-instagram-look: focused 40-65deg beam (cos .92/.80) at 3.4,
       range 20m so the warm pool sits in front of the pair without flooding
       the entire snow wall. */
    lights.spots[0].color={1.f,.72f,.36f}; lights.spots[0].intensity=5.2f; lights.spots[0].range=8.0f;
    lights.spots[0].cosInner=.995f; lights.spots[0].cosOuter=.93f;
    /* v15c: companion spot/cone belong only to the ridge scene. */
    if(ridgeMode){
      Vec3 facingC{-std::sin(companionYaw),0,-std::cos(companionYaw)};
      lights.spots[1].pos = companionPos + facingC*.18f + Vec3{0,1.58f,0};
      lights.spots[1].dir = (facingC + Vec3{0,-.38f,0}).normalized();
      lights.spots[1].color={1.f,.72f,.36f}; lights.spots[1].intensity=0.45f; lights.spots[1].range=24.f;
      lights.spots[1].cosInner=.55f; lights.spots[1].cosOuter=.20f;
      lights.spotCount=2;
    } else lights.spotCount=1;
    if(ridgeMode){
      /* Mid-cone fill at 4.5m ahead, range 24m: warms the focused pool. */
      lights.points[3].pos = heroPos + facing*2.0f + Vec3{0,1.8f,0};
      lights.points[3].color = {1.f,.66f,.32f};
      lights.points[3].intensity = 0.90f;
      lights.points[3].range = 8.f;
    }
  } else if(!ridgeMode){
    /* w25: broad, low-saturation blue-grey arch haze aimed into the fogged
       arches (3x wider cone, 3x range, ~92% dimmer than v24's blue spot). */
    lights.spots[0].pos = {0.f,4.5f,-2.4f};
    lights.spots[0].dir = {0.f,-0.15f,-1.f};
    lights.spots[0].color = {0.17f,0.29f,1.0f};
    lights.spots[0].intensity = 1.10f;
    lights.spots[0].range = 45.f;
    lights.spots[0].cosInner = .25f;
    lights.spots[0].cosOuter = .02f;
    lights.spotCount = 1;
  } else lights.spotCount=0;
  /* v19 courtyard-only subtle cool moonlight rim/fill (point slot 2, unused
     by fire/headlamp): placed on the heroine's moon-facing shaded side so the
     dark charcoal coat and pale skin pick up slate-blue instead of pure fire
     orange. w24 trims intensity .80 -> .55 and desaturates the tint as part
     of pulling back the global blue cast; fire slot 0 range/intensity and
     moon directional light stay untouched. */
  if(!ridgeMode){
    lights.points[2].pos = heroPos + Vec3{0.85f, 1.40f, 0.55f};
    lights.points[2].color = {0.50f, 0.66f, 0.95f};
    lights.points[2].intensity = 0.55f;
    lights.points[2].range = 2.5f;
  }

  /* Snow mask upkeep, before any main-pass draws this frame: recenter on
     the hero once he drifts >3.5m from the mask origin (whole-texel shift,
     world texel centres unchanged so no visible pop), then re-upload the
     256x256 grid at most every 0.15s while dirty (decay alone would dirty
     most frames once prints exist). image() clears dirty on rebuild, and
     replaceTexture deletes the old id so uploads don't leak. */
  {
    const float dx = heroPos.x - snowMask.originX(), dz = heroPos.z - snowMask.originZ();
    if(std::sqrt(dx*dx + dz*dz) > 3.5f) snowMask.recenter(heroPos.x, heroPos.z);
    if(snowMask.dirty() && simTime - lastMaskUpload >= 0.15f){
      if(replaceTexture(snowMaskTex, snowMask.image(), false)) lastMaskUpload = simTime;
    }
    renderer.setSnowMask(snowMaskTex, snowMask.originX(), snowMask.originZ(), snowMask.coverage());
  }

  /* Figure matrices computed ONCE, reused by the shadow pass and the
     main pass below (previously computed inline in the draw loop). */
  Pose hp = poseForWalk(walkPhase, walkAmp, t);
  auto hm = poseFigure(heroFigure, heroPos, heroYaw, hp);
#ifdef __ANDROID__
  /* Companion is never drawn in courtyard; skip all of its part matrices. */
  std::vector<Mat4> cm;
  if(ridgeMode){
    Pose cp;
    cp.bobY = std::sin(t*1.4f+2.f)*.008f;
    cp.scarfSway = -.1f + std::sin(t*2.2f)*.08f;
    cm = poseFigure(companionFigure, companionPos, companionYaw, cp);
  }
  const bool shadowDue = gAndroidShadowGate.due(heroPos);
#else
  Pose cp;
  cp.bobY = std::sin(t*1.4f+2.f)*.008f;
  cp.scarfSway = -.1f + std::sin(t*2.2f)*.08f;
  auto cm = poseFigure(companionFigure, companionPos, companionYaw, cp);
#endif

  gl.bind();
  /* --- fire shadow pass (point slot 0, v15) ---
     Single 2D wide-angle perspective depth map straight down from the fire
     light (158deg, near .06, far 9) captures crossed timbers and brazier
     ribs for Ref1's sharp radial shadow fan. Uses renderer's separate fire
     depth target with its own saved viewport/FBO, so the moon pass below is
     undisturbed. Courtyard only (ridge mode sets points[0].intensity=0).
     Runs BEFORE beginFrame/clear; needs no camera state. */
  /* w14-fire: on Android run the fire shadow pass every frame despite the
     cached moon pass (256^2 depth is cheap). The static fire light gives a
     constant fireVP, so the radial shadow fan never snaps with gate cadence,
     while the moving heroine's fire shadow stays in sync each frame. */
  if(!ridgeMode && lights.pointCount > 0 && lights.points[0].intensity > 0.f){
    Vec3 eye = lights.points[0].pos;
    Vec3 target{env.firePos.x, 0.f, env.firePos.z};
    Mat4 fireVP = Mat4::perspective(158.f*3.14159265f/180.f, 1.f, 0.06f, 9.f)
                * Mat4::lookAt(eye, target, Vec3{0,0,1});
    if(renderer.beginFireShadowPass(fireVP)){
      for(size_t i=0;i<env.items.size();i++){
        auto& it = env.items[i];
        if(!it.castShadow || i>=gpuEnv.size() || !gpuEnv[i].valid()) continue;
#ifdef __ANDROID__
        /* w15-perf: fire shadow perspective far=9m — cull casters whose
           bounding sphere cannot reach the light's depth frustum. */
        {
          float s = std::max(std::fabs(it.scale.x),
                    std::max(std::fabs(it.scale.y), std::fabs(it.scale.z)));
          float r = gpuEnv[i].boundRadius * s;
          Vec3 d = it.pos - eye;
          if(d.dot(d) > (9.5f + r) * (9.5f + r)) continue;
        }
#endif
        Mat4 m = Mat4::fromTRS(it.pos, it.euler, it.scale);
        renderer.drawDepth(gpuEnv[i], m);
      }
      for(size_t i=0;i<hm.size() && i<gpuHero.size();i++)
        if(gpuHero[i].valid()) renderer.drawDepth(gpuHero[i], hm[i]);
      if(ridgeMode)
        for(size_t i=0;i<cm.size() && i<gpuCompanion.size();i++)
          if(gpuCompanion[i].valid()) renderer.drawDepth(gpuCompanion[i], cm[i]);
      renderer.endFireShadowPass();
    }
  }

  /* --- shadow pass (moon directional, PCF in progSolid) ---
     Ortho box centered on the hero, eye 40m toward the moon. Runs BEFORE
     beginFrame/clear: it needs no camera state (beginFrame uploads the
     shadow uniforms read from renderer state), and it suspends/restores
     the main viewport + FBO binding internally. DRAW ORDER CHANGE: this
     pass is new and first; it renders only casters (env castShadow items
     + all figure parts) into the depth target and never touches the main
     framebuffer, so the visible draw order below is unchanged. */
  {
    Vec3 center = heroPos;
    Vec3 moonDir = lights.moonDir.normalized();
    Vec3 eye = center + moonDir * 40.f;
    Mat4 shadowView = Mat4::lookAt(eye, center, Vec3{0,1,0});
    Mat4 shadowProj = Mat4::ortho(-17.f, 17.f, -17.f, 17.f, 5.f, 90.f);
    Mat4 shadowVP = shadowProj * shadowView;
#ifdef __ANDROID__
    if(shadowDue && renderer.beginShadowPass(shadowVP)){
#else
    if(renderer.beginShadowPass(shadowVP)){
#endif
      for(size_t i=0;i<env.items.size();i++){
        auto& it = env.items[i];
        if(!it.castShadow || i>=gpuEnv.size() || !gpuEnv[i].valid()) continue;
#ifdef __ANDROID__
        /* w15-perf: moon ortho box is +/-17m around the hero; cull casters
           outside a conservative 24m + bounding-radius sphere. */
        {
          float s = std::max(std::fabs(it.scale.x),
                    std::max(std::fabs(it.scale.y), std::fabs(it.scale.z)));
          float r = gpuEnv[i].boundRadius * s;
          Vec3 d = it.pos - center;
          if(d.dot(d) > (24.f + r) * (24.f + r)) continue;
        }
#endif
        Mat4 m = Mat4::fromTRS(it.pos, it.euler, it.scale);
        renderer.drawDepth(gpuEnv[i], m);
      }
      for(size_t i=0;i<hm.size() && i<gpuHero.size();i++)
        if(gpuHero[i].valid()) renderer.drawDepth(gpuHero[i], hm[i]);
      if(ridgeMode)
        for(size_t i=0;i<cm.size() && i<gpuCompanion.size();i++)
          if(gpuCompanion[i].valid()) renderer.drawDepth(gpuCompanion[i], cm[i]);
      renderer.endShadowPass();
    }
  }

  renderer.setViewport(W,H);
  /* w25: courtyard sky clear B .042->.048 for blue-grey arch openings;
     ridge keeps all-zero sky clear so clear == fogColor (no bright
     sky/geometry seam); courtyard sky clear is blue-grey (upper B/R ~3.1)
     so the global navy cast drops while arch mist stays blue. */
  renderer.setSkyClearColor(ridgeMode ? Vec3{0,0,0} : Vec3{0.012f,0.022f,0.038f});
  renderer.clear({lights.fogColor.x, lights.fogColor.y, lights.fogColor.z}, lights.exposure);
  Mat4 view, proj;
  /* bias target toward the fire so hero+fire both sit in frame (Ref 1) */
  Vec3 tgt;
  if(ridgeMode){
    float tgtX = heroPos.x*0.7f + companionPos.x*0.3f;
    float tgtZ = heroPos.z*0.7f + companionPos.z*0.3f;
    /* w15-instagram-look: shift aim (-1.25, +0.60, +1.90)m so the pair lands
       lower-left (hero feet ~0.37/0.50, companion ~0.27/0.57 in 4:5) and the
       bright cone + ice wall own the upper-right diagonal. */
    tgt = Vec3{tgtX - 1.25f, ridgeSurfaceHeightAt(tgtX, tgtZ)+1.60f, tgtZ + 1.90f};
  } else {
    tgt = Vec3{heroPos.x + (env.firePos.x-heroPos.x)*.83f, 1.30f, heroPos.z + (env.firePos.z-heroPos.z)*.83f};
  }
  /* gentle breathe */
  CameraRig c = cam;
  c.dist = cam.dist * (1.f + std::sin(t*.21f)*.012f);
  c.place(tgt, t, view, proj, (float)W/(float)H);
  /* Camera basis for this frame's streak roll (drawParticles). place()
     builds view via Mat4::lookAt (eye/target/up) whose layout in core/
     math.hpp is column-major with VISIBLE s/u/-f rows packed as:
     s (camRight) = {m[0],m[4],m[8]}, u (camUp) = {m[1],m[5],m[9]}.
     Extracting straight from place()'s return value picks up the exact
     breathe-modulated dist for free — no eye recomputation needed.
     Numeric proof (standalone replica of place+lookAt): courtyard cam
     (az .22, el .55) -> camRight=(.976,0,-.218) == (cos az,0,-sin az)
     exactly, camUp=(-.114,.852,-.510), R.U=0, |R|=|U|=1, up.y>0;
     ridge cam (az .62, el .64) -> camRight=(.814,0,-.581) likewise,
     camUp=(-.347,.802,-.486). Both right-handed: forward=-{m[2],m[6],m[10]}. */
  camRight = Vec3{view.m[0], view.m[4], view.m[8]}.normalized();
  camUp = Vec3{view.m[1], view.m[5], view.m[9]}.normalized();
  Mat4 vp = proj * view;
  /* v18 god rays: cheap half-res radial shafts from the active light source.
     Pure CPU state (no GL calls) consumed by renderer.drawPost() below;
     computed here so it uses this frame's exact breathe-modulated camera. */
  {
    Vec3 src{0.f, 0.f, 0.f};
    float strength = 0.f;
    Vec3 tint = ridgeMode ? Vec3{1.f, 0.82f, 0.55f} : Vec3{1.f, 0.62f, 0.30f};
    if(!ridgeMode){
      /* Courtyard fire (light slot 0 at ~y .75): raise the shaft origin .10
         to the visible flame's upper core so rays fan out through the arch. */
      src = lights.points[0].pos + Vec3{0.f, 0.10f, 0.f};
      strength = 0.80f;
    } else if(lampOn){
      /* Ridge headlamp: same world position as lights.spots[0].pos above. */
      Vec3 facing{-std::sin(heroYaw), 0.f, -std::cos(heroYaw)};
      src = heroPos + facing*0.18f + Vec3{0.f, 1.58f, 0.f};
      strength = 0.45f;
    }
    renderer.setGodRayTint(tint);
    if(strength > 0.f){
      float u = 0.5f, v = 0.7f;
      if(projectGodRayUv(vp, src, u, v)){
        renderer.setGodRayScreenPos(u, v);
        renderer.setGodRays(strength);
      } else renderer.setGodRays(0.f);
    } else renderer.setGodRays(0.f);
  }
  renderer.beginFrame(vp, lights);
  /* Camera world position for culling/LOD distance (same eye c.place uses). */
  Vec3 camPos = camEye = tgt + Vec3{std::sin(c.az)*std::cos(c.el)*c.dist,
                                   std::sin(c.el)*c.dist,
                                   std::cos(c.az)*std::cos(c.el)*c.dist};

  /* environment (frustum-cull + distance LOD; ground passes cull as usual) */
  for(size_t i=0;i<env.items.size();i++){
    auto& it = env.items[i];
    if(it.materialId<0||it.materialId>=(int)materials.size()) continue;
    if(i>=gpuEnv.size() || !gpuEnv[i].valid()) continue;
    Mat4 m = Mat4::fromTRS(it.pos, it.euler, it.scale);
    /* Frustum culling skipped for the huge ground plane (its sphere
       always passes anyway) — kept simple and explicit. */
    if(i!=0 && !renderer.frustumVisible(gpuEnv[i], m)) continue;
    const GpuMesh* gm = &gpuEnv[i];
    /* LOD: purely camera-distance (>22m), deterministic per frame. */
    if(i<gpuEnvLod.size() && gpuEnvLod[i].valid()){
      Vec3 d = it.pos - camPos;
      if(d.length() > 22.f) gm = &gpuEnvLod[i];
    }
    renderer.drawSolid(*gm, m, materials[it.materialId]);
  }
  /* Footprint quads are NO LONGER drawn: prints now render through the
     world snow mask in progSolid (materials 0/4), which conforms to the
     terrain and follows the hero. FootprintTrail spawn/seed/cull calls stay
     (they own the 0.55m cadence + side alternation); the footprintGpu mesh
     and its decal material are kept but intentionally unused here. */
  /* figures (matrices hm/cm computed above, shared with shadow pass) */
  {
    for(size_t i=0;i<heroFigure.parts.size() && i<gpuHero.size();i++){
      int mid = heroFigure.parts[i].material;
      if(mid<0||mid>=(int)materials.size()||!gpuHero[i].valid()) continue;
      renderer.drawSolid(gpuHero[i], hm[i], materials[mid]);
    }
    if(ridgeMode)
      for(size_t i=0;i<companionFigure.parts.size() && i<gpuCompanion.size();i++){
        int mid = companionFigure.parts[i].material;
        if(mid<0||mid>=(int)materials.size()||!gpuCompanion[i].valid()) continue;
        renderer.drawSolid(gpuCompanion[i], cm[i], materials[mid]);
      }
  }
  drawRope();
  /* w14-wire: half-res GTAO from the scene depth texture, after all opaque
     solids so ambient occlusion sees the full scene and before alpha-cutout
     foliage / additive sprites. Disabled cleanly when debug.afterash.ao=0. */
  renderer.applyAo(gl.depthTex, W, H);
  /* w14-wire: 3 instanced alpha-cutout draws after opaque solids (depth-tested,
     depth-written), before additive flames/particles and post; full GL state
     save/restore inside FoliageSystem::draw. */
  {
    FoliageLighting fl;
    fl.moonDir = lights.moonDir; fl.moonColor = lights.moonColor;
    fl.moonIntensity = lights.moonIntensity;
    fl.skyAmbient = lights.skyAmbient; fl.groundAmbient = lights.groundAmbient;
    fl.ambientIntensity = lights.ambientIntensity;
    fl.fogColor = lights.fogColor; fl.fogDensity = lights.fogDensity;
    fl.exposure = lights.exposure;
    if(lights.pointCount > 0){
      fl.firePos = lights.points[0].pos;
      fl.fireColor = lights.points[0].color;
      fl.fireIntensity = lights.points[0].intensity;
      fl.fireRange = lights.points[0].range;
    }
    gFoliage.setLighting(fl);
    gFoliage.draw(vp, camPos, t, 1.f);
  }
  drawLampCones(t);
  if(!ridgeMode) drawFlames(fxT, flick, g);
  drawParticles(fxT, g);
  /* post (display-space vignette+grain) — after ALL scene draws,
     before renderToImage capture; never in the shadow pass */
  renderer.drawPost(simTime, .48f, .030f);
}

Image World::renderToImage(){ return gl.capture(); }

} // namespace aa
