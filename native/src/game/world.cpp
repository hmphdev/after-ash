#include "game/world.hpp"
#include "scene/ridge.hpp"
#include "core/rng.hpp"
#include <cmath>
#include <algorithm>
#include <functional>

namespace aa {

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
  ridgeMode = ridge;
  W=w; H=h; seed=seed_;
  if(!gl.create(w,h)){
    if(err) *err = "HeadlessGL create failed (EGL surfaceless unavailable?)";
    return false;
  }
  if(!renderer.init(err)) return false;

  tex = generateProceduralTextures(seed);
  /* Snow mask init before materials/rng use (init consumes no rng, so the
     per-seed draws below are unchanged). Origin starts at world origin;
     stepAndDraw recenters it on the hero as he moves. */
  snowMask.init(14.f, 256);

  Rng rng(seed ^ 0xA25B);

  /* environment (materials ids 0..8 per environment.hpp contract) */
  env = ridgeMode ? buildRidge(rng) : buildEnvironment(rng);
  materials.assign(9, Material{});
  auto tex3 = [&](unsigned t){ return t; };
  (void)tex3;
  unsigned gMap=uploadTexture(tex.ground.albedo,true), gN=uploadTexture(tex.ground.normal,false), gR=uploadTexture(tex.ground.roughness,false);
  unsigned sMap=uploadTexture(tex.stone.albedo,true), sN=uploadTexture(tex.stone.normal,false), sR=uploadTexture(tex.stone.roughness,false);
  unsigned rMap=uploadTexture(tex.rock.albedo,true), rN=uploadTexture(tex.rock.normal,false), rR=uploadTexture(tex.rock.roughness,false);
  unsigned snowMap=uploadTexture(tex.snow.albedo,true), snowN=uploadTexture(tex.snow.normal,false), snowR=uploadTexture(tex.snow.roughness,false);
  unsigned wMap=uploadTexture(tex.wood,true);
  unsigned bMap=uploadTexture(tex.banner,true);
  unsigned fMap=uploadTexture(tex.flame,true);
  unsigned glMap=uploadTexture(tex.glow,true);
  flameTexId = fMap; glowTexId = glMap; /* drawFlames/drawParticles use these, never statics */
  streakTexId = uploadTexture(tex.streak, true);
  /* (texture ids kept alive for program lifetime — engine-lite v1 leaks on shutdown by design) */

  /* Tints are LINEAR multipliers on the (already srgb-decoded) textures.
     Untextured cloth tints below are linear too: lin = sRGB^2.2. */
  auto L = [](float r,float g,float b){ return Vec3{std::pow(r,2.2f), std::pow(g,2.2f), std::pow(b,2.2f)}; };
  /* 0 ground */
  materials[0].map=gMap; materials[0].normal=gN; materials[0].rough=gR;
  materials[0].hasMap=materials[0].hasNormal=materials[0].hasRough=true;
  materials[0].albedoTint={0.27f,0.33f,0.43f}; materials[0].normalScale=.38f;
  /* 1 stone */
  materials[1].map=sMap; materials[1].normal=sN; materials[1].rough=sR;
  materials[1].hasMap=materials[1].hasNormal=materials[1].hasRough=true;
  materials[1].albedoTint={0.40f,0.45f,0.54f}; materials[1].normalScale=1.1f;
  /* 2 stoneDark */
  materials[2]=materials[1]; materials[2].albedoTint={0.24f,0.28f,0.36f}; materials[2].normalScale=.8f;
  /* 3 rock */
  materials[3].map=rMap; materials[3].normal=rN; materials[3].rough=rR;
  materials[3].hasMap=materials[3].hasNormal=materials[3].hasRough=true;
  materials[3].albedoTint={0.34f,0.39f,0.47f};
  /* 4 snow: procedural PBR (courtyard drifts/caps + ridge slope item0) */
  materials[4].map=snowMap; materials[4].normal=snowN; materials[4].rough=snowR;
  materials[4].hasMap=materials[4].hasNormal=materials[4].hasRough=true;
  /* raw linear, NOT L(): snow albedo already decodes ~(0.65,0.72,0.83) linear */
  materials[4].albedoTint={0.85f,0.90f,1.0f}; materials[4].normalScale=1.0f;
  materials[4].metallic=0.f; materials[4].snowSparkle=1.0f;
  /* 5 wood */
  materials[5].map=wMap; materials[5].hasMap=true; materials[5].albedoTint=L(0.45f,0.38f,0.30f); materials[5].roughness=.95f;
  /* 6 woodDark */
  materials[6]=materials[5]; materials[6].albedoTint=L(0.30f,0.25f,0.20f);
  /* 7 iron */
  materials[7].albedoTint=L(0.24f,0.27f,0.31f); materials[7].roughness=.5f; materials[7].metallic=.8f;
  /* 8 banner */
  materials[8].map=bMap; materials[8].hasMap=true; materials[8].doubleSide=true;
  materials[8].albedoTint={0.26f,0.30f,0.38f}; materials[8].roughness=.95f;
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
  materials.push_back(clothMat(L(0.22f,0.26f,0.32f), .88f)); /* 9 hero coat */
  materials.push_back(clothMat(L(0.50f,0.39f,0.20f), .9f));   /* 10 comp coat (muted ochre) */
  materials.push_back(clothMat(L(0.16f,0.18f,0.22f), .9f));   /* 11 dark cloth */
  { Material m; m.albedoTint=L(0.72f,0.54f,0.40f); m.roughness=.68f; materials.push_back(m); } /* 12 skin */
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
  /* 23 teal ice (ridge wall; unconditional — courtyard never references it) */
  { Material m; m.albedoTint={0.050f,0.190f,0.290f}; m.roughness=.42f; m.metallic=0.f; m.doubleSide=true; m.iceSheen=1.0f; materials.push_back(m); }
  /* footprint decal: opacity must stay <0.999 so drawSolid takes the
     SRC_ALPHA/ONE_MINUS_SRC_ALPHA branch (renderer.cpp) — at 1.0 blending
     is disabled and transparent texels (RGB 0) would draw as black quads. */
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
     where exponential fog (density ~0.042) mostly hides the swap, and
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
  snow.reserve(2400);
  /* Layer split is index-derived (i%5>=3 => far, 40%) so NO extra rng draws:
     emberDat/scatter downstream keep their per-seed values. Far specks are
     smaller and fall at 0.55x (drift speed scaled in advance()). */
  for(int i=0;i<2400;i++){
    bool far = (i%5 >= 3);
    SnowP sp;
    sp.p = {rng.range(-26,26), rng.range(0,18), rng.range(-26,26)};
    sp.vy = rng.range(.7f,1.9f); sp.vx = rng.range(.15f,.6f); sp.phase = rng.range(0,6.28f);
    sp.size = far ? 0.022f : 0.05f;
    sp.fallScale = far ? 0.55f : 1.0f;
    snow.push_back(sp);
  }
  emberDat.clear();
  for(int i=0;i<110;i++) emberDat.push_back({rng.f01(), rng.range(.25f,.6f), rng.range(-.25f,.25f), rng.range(0,6.28f)});

  lights.moonIntensity = 1.2f;
  lights.ambientIntensity = 0.66f;
  lights.skyAmbient = {0.032f, 0.051f, 0.083f};
  lights.fogColor = {0.014f, 0.026f, 0.044f};
  lights.points[0].color = {1.0f, 0.48f, 0.15f}; lights.points[0].range=6.5f;
  lights.points[0].pos={env.firePos.x,.75f,env.firePos.z};
  lights.pointCount=1;
  if(ridgeMode){
    /* Ridge pair walks AWAY from the SE camera along the crest (-u):
       hero leads at its default spot (on the crest line, s~-0.17),
       companion trails 1.35m behind along +u (same s, nearer camera).
       Pos/yaw MUST be set before Y seating + footprint seeding below. */
    const float ru_x = 0.874f, ru_z = 0.486f; /* crest axis u (ridge.hpp) */
    heroYaw = 1.06f;      /* front=(-sin yaw,-cos yaw)=-u: away from cam */
    companionYaw = heroYaw;
    companionPos = {heroPos.x + ru_x*1.35f, 0.f, heroPos.z + ru_z*1.35f};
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
    cam.az = 0.62f;
    cam.el = 0.64f;
    cam.dist = 12.8f;
    lights.points[0].intensity = 0.f;
  }
  simTime=0;
  return true;
}

void World::shutdown(){
  for(auto& g: gpuEnv) g.release();
  for(auto& g: gpuEnvLod) g.release();
  gpuEnvLod.clear();
  for(auto& g: gpuHero) g.release();
  for(auto& g: gpuCompanion) g.release();
  quadMesh.release(); discMesh.release(); ropeMesh.release();
  footprintGpu.release();
  releaseTexture(snowMaskTex);
  renderer.setSnowMask(0, 0.f, 0.f, 14.f); /* maskValid off before renderer shutdown */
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
  /* companion: ridge follow (trails 1.35m behind hero, prints trail) else
     idle-turn toward hero (same yaw convention as movement) */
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
  } else {
    float ty = std::atan2(-(heroPos.x-companionPos.x), -(heroPos.z-companionPos.z));
    companionYaw = approachAngle(companionYaw, ty, dt*.6f);
  }
  /* snow fall (used even without draw so probes match) */
  float g = gust;
  for(auto& p : snow){
    /* far layer (fallScale 0.55) falls slower and drifts at 0.6x wind speed;
       sway terms keep their full amplitude (they are not wind-driven). */
    float windScale = (p.fallScale < 0.99f) ? 0.6f : 1.0f;
    p.p.x += (p.vx*(.7f+g*2.2f)*windScale + std::sin(simTime*1.3f+p.phase)*.25f)*dt;
    p.p.y -= p.vy*p.fallScale*dt*(1.f+g*.25f);
    p.p.z += std::cos(simTime*.9f+p.phase)*.18f*dt;
    if(p.p.y < 0){ p.p.y = 16.f + std::fmod(p.phase*7.3f,3.f); p.p.x = heroPos.x + std::sin(p.phase*13.7f)*24.f; p.p.z = heroPos.z + std::cos(p.phase*9.1f)*24.f; }
    if(p.p.x > heroPos.x+28.f) p.p.x -= 56.f;
  }
  (void)h;
}

void World::drawFlames(float t, float flick, float g){
  Mat4 I = Mat4::identity();
  struct FL{ float s; uint32_t col; float op; float y; };
  /* tint colors as linear-ish RGB (renderer sprite shader takes vec3 tint) */
  /* v9: pale tints are luminance multipliers on the gradient-baked flame
     texture (color lives in the texture now); pow2.2 conversion below kept. */
  FL defs[4] = {
    {0.62f, 0xfff2e2u, .20f, .54f},
    {0.40f, 0xffffffu, .26f, .62f},
    {0.28f, 0xfff6e8u, .24f, .70f},
    {0.12f, 0xffffffu, .12f, .76f},
  };
  if(!flameTexId) flameTexId = uploadTexture(tex.flame, true); /* member, set in init */
  for(int i=0;i<4;i++){
    float ph = (float)i*1.7f;
    float sc = defs[i].s * (1.f + std::sin(t*9.f+ph)*.18f + flick*.1f - g*.1f);
    Vec3 c = Vec3{env.firePos.x + std::sin(t*7.f+ph)*.02f, defs[i].y + std::sin(t*7.f+ph)*.03f, env.firePos.z};
    /* hex is sRGB: convert to linear so the additive sprite doesn't blow out */
    auto lin = [](float v){ return std::pow(v, 2.2f); };
    Vec3 tint{
      lin(((defs[i].col>>16)&255)/255.f),
      lin(((defs[i].col>>8)&255)/255.f),
      lin((defs[i].col&255)/255.f)
    };
    renderer.drawSprite(quadMesh, c, sc, sc*1.45f, tint, defs[i].op, flameTexId);
  }
  /* ember pool glow on ground */
  if(!glowTexId) glowTexId = uploadTexture(tex.glow, true); /* member, set in init */
  Mat4 gm = Mat4::fromTRS({env.firePos.x, .03f, env.firePos.z}, { -3.14159265f/2.f,0,0 }, {0.9f,0.9f,0.9f});
  Material em; em.map=glowTexId; em.hasMap=true; em.additive=true; em.opacity=.07f + flick*.025f + warm*.06f;
  em.albedoTint={1.f,.54f,.19f};
  renderer.drawSolid(discMesh, gm, em);
  (void)I;
}

void World::drawLampCones(float t){
  /* Volumetric headlamp cones: additive glow billboards stepped along each
     lamp dir (pos/dir mirror the spots in stepAndDraw exactly, incl. the
     -0.22 hero / -0.38 companion tilts). figPos.y is already surface-
     seated in ridge mode, so lamp height (1.58 above it) is correct in
     both scenes. Glow sprites are billboards, so the beam reads from any
     camera angle; opacity decays exp(-t/3.2) while size grows linearly,
     approximating a scattering cone. */
  if(!glowTexId) glowTexId = uploadTexture(tex.glow, true); /* member, set in init */
  if(!lampOn) return;
  const int STEPS = 7;
  /* hero cone (5.2m): v11 drastically cuts additive stacking — per-step
     opacity .016*exp(-d/3.2) with 7 smaller sprites so the beam reads as a
     soft warm haze ahead of the hero instead of a clipped white blob. */
  {
    Vec3 facing{-std::sin(heroYaw), 0, -std::cos(heroYaw)};
    Vec3 lampPos = heroPos + facing*.18f + Vec3{0, 1.58f, 0};
    Vec3 dir = (facing + Vec3{0, -.22f, 0}).normalized();
    Vec3 tint{1.0f, 0.78f, 0.42f};
    for(int s=0;s<STEPS;s++){
      float d = 0.8f + (5.2f-0.8f) * (float)s/(float)(STEPS-1);
      Vec3 c = lampPos + dir*d;
      float size = 0.22f + d*0.20f;
      float op = .016f * std::exp(-d/3.2f);
      op *= 0.92f + 0.08f*std::sin(t*23.f + (float)s);
      renderer.drawSprite(quadMesh, c, size, size*0.85f, tint, op, glowTexId);
    }
  }
  /* companion cone (3.8m, dimmer, no flicker) */
  {
    Vec3 facing{-std::sin(companionYaw), 0, -std::cos(companionYaw)};
    Vec3 lampPos = companionPos + facing*.18f + Vec3{0, 1.58f, 0};
    Vec3 dir = (facing + Vec3{0, -.38f, 0}).normalized();
    Vec3 tint{1.0f, 0.72f, 0.40f};
    for(int s=0;s<STEPS;s++){
      float d = 0.7f + (3.8f-0.7f) * (float)s/(float)(STEPS-1);
      Vec3 c = lampPos + dir*d;
      float size = 0.18f + d*0.16f;
      float op = .010f * std::exp(-d/3.2f);
      renderer.drawSprite(quadMesh, c, size, size*0.85f, tint, op, glowTexId);
    }
  }
}

void World::drawParticles(float t, float g){
  (void)t;
  /* Two-speed wind-driven snow, tinted by LOCAL light (CPU, per particle):
     - FAR layer (fallScale .55, size .022): slow dim specks that sit in the
       exponential fog — constant cool tint, they never ignite.
     - NEAR layer (size .05): round flakes + a stretched-streak subset.
       Outside any warm light they stay moonlit-dim so the dark sky stays
       dark; inside the hero lamp cone / brazier pool they ignite.
     Streaks: elongated quads (sizeX>>sizeY) rolled by drawSpriteRoll so
     the long axis follows the projected wind — roll = atan2(wind3.U,
     wind3.R) against this frame's camRight/camUp (extracted from the
     view matrix in stepAndDraw). wind3 = {windXZ.x, -0.18, windXZ.y}
     with windXZ = normalize(1.0, -0.35): matching advance()'s +X drift
     (plus a slight -Z), with -0.18 vertical so falling streaks tilt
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
  Vec3 lampDir = (facing + Vec3{0, -.22f, 0}).normalized();
  Vec3 fireC{env.firePos.x, .6f, env.firePos.z};

  /* Streak roll, once per call, from this frame's camera basis (set in
     stepAndDraw after CameraRig::place). windXZ = normalize(1.0, -0.35):
     dominant +X drift with a slight -Z, matching advance()'s snow motion
     (vx*(.7+g*2.2) along +X; z sway is a small cosine, no net -Z drift —
     the -0.35 term is the shared world-wind convention). wind3 adds
     -0.18 vertical: falling streaks tilt downwind/down-screen along
     their motion, so the long axis tips toward -U (negative roll).
     Proof values: courtyard cam roll = -5.3deg (unchanged), ridge cam roll
     = -18.0deg at az .62/el .64 (was -34.3deg at az 1.02/el .66). */
  float streakRoll = 0.f;
  {
    Vec3 windXZ = Vec3{1.0f, 0.f, -0.35f}.normalized();
    Vec3 wind3{windXZ.x, -0.18f, windXZ.z};
    streakRoll = std::atan2(wind3.dot(camUp), wind3.dot(camRight));
  }

  /* budget: far 170 + near round 150 + streaks 110 = 430 max calls
     (drawSprite + drawSpriteRoll; embers <=110 more, ridge-gated). Caps
     are checked before each draw so a layer can never starve the
     streaks that matter most. */
  int farN=0, roundN=0, streakN=0;
  for(size_t i=0;i<snow.size();i++){
    const SnowP& p = snow[i];
    if(p.p.y<0||p.p.y>18) continue;
    bool isFar = p.fallScale < 0.99f;
    if(isFar){
      if(farN>=170) continue;
      /* shader fog fade (density .048+g*.032) does the depth dimming */
      renderer.drawSprite(quadMesh, p.p, p.size, p.size, {0.45f,0.55f,0.72f}, .16f, glowTexId);
      farN++;
      continue;
    }
    /* near layer: classify local light */
    bool inCone = false;
    if(lampOn){
      Vec3 toP = p.p - lampPos;
      float d = toP.length();
      if(d<20.f && d>1e-4f && toP.normalized().dot(lampDir) > 0.68f) inCone = true;
    }
    bool nearFire = false;
    if(!ridgeMode){
      Vec3 fd = p.p - fireC;
      if(fd.length() < 6.5f) nearFire = true;
    }
    Vec3 tint; float roundOp, streakOp;
    if(inCone){ tint={1.f,.96f,.88f}; roundOp=.55f; streakOp=.95f; }
    else if(nearFire){ tint={1.f,.62f,.26f}; roundOp=.45f; streakOp=.80f; }
    else { tint={0.38f,0.46f,0.60f}; roundOp=.30f; streakOp=.25f; }
    /* round near flake: roll 0 (square-ish quad, rotation invisible) */
    if(roundN<150){
      renderer.drawSprite(quadMesh, p.p, p.size, p.size, tint, roundOp, glowTexId);
      roundN++;
    }
    /* streak subset (v9, unmissable): i%4==0 & near & y<14 => ~360 candidates
       before the y-filter/cap (3 of every 20 indices are near-layer multiples
       of 4); cap 110 is the hard bound.
       Length grows with gust: (0.42+g*0.45) ~0.42 calm .. ~0.87 at g=1. */
    if((i%4)==0 && p.p.y<14.f && streakN<110){
      float sx = 0.42f + g*0.45f;
      renderer.drawSpriteRoll(quadMesh, p.p, sx, 0.030f, tint, streakOp, streakTexId, streakRoll);
      streakN++;
    }
  }
  if(!ridgeMode){
    for(size_t i=0;i<emberDat.size();i++){
      auto& d = emberDat[i];
      float life = std::fmod(simTime*d.speed + d.sway, 1.f);
      float rise = life*3.1f;
      Vec3 c{
        env.firePos.x + std::sin(d.sway+simTime*1.5f)*.12f + d.drift*life + g*life*2.4f,
        .55f + rise,
        env.firePos.z + std::cos(d.sway+simTime*1.2f)*.12f + g*life*.9f
      };
      renderer.drawSprite(quadMesh, c, .038f, .038f, {1.f,.42f,.10f}, .42f-g*.08f, glowTexId);
    }
  }
}

void World::drawRope(){
  /* rope as solid thin boxes (unit cube scaled per segment): visible from
     all sides, unlike the old flat quads which vanished edge-on. */
  if(!ropeMesh.valid() || materials.size()<=22) return;
  Vec3 a = heroPos + Vec3{0,1.05f,0};
  Vec3 b = companionPos + Vec3{0,1.05f,0};
  float d = (b-a).length();
  const int SEG=20;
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
  const float sub = 1.f/120.f;
  float remaining = dt;
  while(remaining > 1e-6f){
    float h = std::min(sub, remaining);
    advance(h);
    remaining -= h;
  }
  float t = simTime;
  float g = gust;
  float flick = std::sin(t*11.3f)*.5f + std::sin(t*23.7f+1.7f)*.3f + std::sin(t*5.1f)*.2f;
  /* fire light slot 0 */
  lights.points[0].pos = {env.firePos.x + std::sin(t*7.f)*.03f, .75f+flick*.02f, env.firePos.z + std::cos(t*6.f)*.03f};
  /* v9 base 8.5 (was 7.5); flick/gust/warm coeffs scaled x1.133 proportionally.
     Blizzard round: flick coeff x1.4 -> 2.1 (1.51*1.4=2.114, rounded). */
  lights.points[0].intensity = std::max(2.f, 8.5f + flick*2.1f - g*2.36f + warm*2.83f);
  if(ridgeMode) lights.points[0].intensity = 0.f;
  lights.fogDensity = .048f + g*.032f;
  lights.exposure = 1.38f - std::min(.14f, g*.07f);

  /* headlamp spots (hero slot 0, companion slot 1) — set BEFORE
     beginFrame so they apply this frame. Spot-only (no point fill):
     pointCount stays 1 (fire slot 0) to avoid double pools. */
  lights.pointCount=1;
  if(lampOn){
    Vec3 facing{-std::sin(heroYaw),0,-std::cos(heroYaw)};
    lights.spots[0].pos = heroPos + facing*.18f + Vec3{0,1.58f,0};
    lights.spots[0].dir = (facing + Vec3{0,-.22f,0}).normalized();
    lights.spots[0].color={1.f,.96f,.88f}; lights.spots[0].intensity=13.f; lights.spots[0].range=20.f;
    lights.spots[0].cosInner=.92f; lights.spots[0].cosOuter=.84f;
    Vec3 facingC{-std::sin(companionYaw),0,-std::cos(companionYaw)};
    lights.spots[1].pos = companionPos + facingC*.18f + Vec3{0,1.58f,0};
    lights.spots[1].dir = (facingC + Vec3{0,-.38f,0}).normalized();
    lights.spots[1].color={1.f,.9f,.75f}; lights.spots[1].intensity=13.f; lights.spots[1].range=14.f;
    lights.spots[1].cosInner=.88f; lights.spots[1].cosOuter=.82f;
    lights.spotCount=2;
  } else lights.spotCount=0;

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
  Pose cp;
  cp.bobY = std::sin(t*1.4f+2.f)*.008f;
  cp.scarfSway = -.1f + std::sin(t*2.2f)*.08f;
  auto cm = poseFigure(companionFigure, companionPos, companionYaw, cp);

  gl.bind();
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
    if(renderer.beginShadowPass(shadowVP)){
      for(size_t i=0;i<env.items.size();i++){
        auto& it = env.items[i];
        if(!it.castShadow || i>=gpuEnv.size() || !gpuEnv[i].valid()) continue;
        Mat4 m = Mat4::fromTRS(it.pos, it.euler, it.scale);
        renderer.drawDepth(gpuEnv[i], m);
      }
      for(size_t i=0;i<hm.size() && i<gpuHero.size();i++)
        if(gpuHero[i].valid()) renderer.drawDepth(gpuHero[i], hm[i]);
      for(size_t i=0;i<cm.size() && i<gpuCompanion.size();i++)
        if(gpuCompanion[i].valid()) renderer.drawDepth(gpuCompanion[i], cm[i]);
      renderer.endShadowPass();
    }
  }

  renderer.setViewport(W,H);
  renderer.clear({lights.fogColor.x, lights.fogColor.y, lights.fogColor.z}, lights.exposure);
  Mat4 view, proj;
  /* bias target toward the fire so hero+fire both sit in frame (Ref 1) */
  Vec3 tgt;
  if(ridgeMode){
    float tgtX = heroPos.x*0.7f + companionPos.x*0.3f;
    float tgtZ = heroPos.z*0.7f + companionPos.z*0.3f;
    tgt = Vec3{tgtX, ridgeSurfaceHeightAt(tgtX, tgtZ)+1.0f, tgtZ};
  } else {
    tgt = Vec3{heroPos.x + (env.firePos.x-heroPos.x)*.30f, 1.05f, heroPos.z + (env.firePos.z-heroPos.z)*.30f};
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
  renderer.beginFrame(vp, lights);
  /* Camera world position for culling/LOD distance (same eye c.place uses). */
  Vec3 camPos = tgt + Vec3{std::sin(c.az)*std::cos(c.el)*c.dist,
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
    for(size_t i=0;i<companionFigure.parts.size() && i<gpuCompanion.size();i++){
      int mid = companionFigure.parts[i].material;
      if(mid<0||mid>=(int)materials.size()||!gpuCompanion[i].valid()) continue;
      renderer.drawSolid(gpuCompanion[i], cm[i], materials[mid]);
    }
  }
  drawRope();
  drawLampCones(t);
  if(!ridgeMode) drawFlames(t, flick, g);
  drawParticles(t, g);
  /* post (display-space vignette+grain) — after ALL scene draws,
     before renderToImage capture; never in the shadow pass */
  renderer.drawPost(simTime, .34f, .050f);
}

Image World::renderToImage(){ return gl.capture(); }

} // namespace aa
