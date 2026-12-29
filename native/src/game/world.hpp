#pragma once
#include "core/math.hpp"
#include "core/rng.hpp"
#include "platform/headless_gl.hpp"
#include "assets/procedural_textures.hpp"
#include "render/renderer.hpp"
#include "scene/environment.hpp"
#include "scene/figure.hpp"
#include "scene/footprints.hpp"
#include "scene/snowmask.hpp"
#include <vector>
#include <string>

namespace aa {

struct CameraRig {
  float az = -0.45f;     /* azimuth, rad (3/4 across the ruined courtyard) */
  float el = 0.45f;      /* elevation ~26deg (high oblique, reveals ground depth) */
  float dist = 8.5f;     /* landscape 768x432: wide ruin establishing shot */
  float fovY = 46.f * 3.14159265f/180.f;
  void place(const Vec3& target, float t, Mat4& view, Mat4& proj, float aspect) const;
};

struct ScriptState {
  Vec3 moveDir{0,0,0};   /* world XZ wish dir, normalized or zero */
  float moveMag = 0;     /* 0..1 */
  bool lampOn = false;
  float warm = 0;        /* 0..1 hold near fire */
  float holdTime = 0;    /* seconds remaining for this command block */
};

/* Owns the whole scene + stepping. renderShot(t) advances simulation
   deterministically (fixed dt substeps) and draws one frame. */
struct World {
  HeadlessGL gl;
  Renderer renderer;
  ProceduralTextures tex;
  Environment env;
  Figure heroFigure, companionFigure;
  std::vector<Material> materials;
  std::vector<GpuMesh> gpuEnv;      /* per DrawItem */
  /* Parallel to gpuEnv: low-res variants for decorative rocks (mat 3) and
     snow drifts (mat 4) only; invalid (vao==0) for other items. Chosen per
     frame purely by camera distance (>22m), so shots stay reproducible. */
  std::vector<GpuMesh> gpuEnvLod;
  std::vector<GpuMesh> gpuHero, gpuCompanion; /* per FigurePart */
  GpuMesh quadMesh, discMesh, groundMesh, ropeMesh;
  /* footprint trail: GPU mesh is re-uploaded whenever FootprintTrail dirties */
  FootprintTrail footprints;
  GpuMesh footprintGpu;
  int footprintMatId = -1;
  float footAccum = 0.f; /* metres walked since last hero print (stride 0.55m) */
  int footSide = -1;     /* next hero foot: -1 left / +1 right, alternates */
  float compFootAccum = 0.f; /* metres walked since last companion print (ridge follow, stride 0.55m) */
  int compFootSide = -1;     /* next companion foot: -1 left / +1 right, alternates */
  /* World snow mask: CPU density grid rendered into albedo by progSolid
     (materials 0 ground + 4 snow opt in via useSnowMask). Uploaded to
     snowMaskTex at most every 0.15s when dirty; recentered near the hero. */
  SnowMask snowMask;
  unsigned snowMaskTex = 0;
  float lastMaskUpload = -10.f;
  Vec3 heroPos{0.55f, 0, 0.5f};
  float heroYaw = 2.85f; /* 3/4 front to camera (camera az 0.22 south) */
  Vec3 companionPos{-0.85f, 0, -0.15f}; /* behind-left of hero */
  float companionYaw = 2.2f;
  float walkPhase = 0;
  float gust = 0, gustTarget = 0, gustTimer = 0;
  Lights lights;
  CameraRig cam;
  int W = 360, H = 720;
  uint64_t seed = 12345;
  bool lampOn = true; /* ridge defaults to lamp ON; init clears for courtyard */
  bool ridgeMode = false;
  float warm = 0;
  /* particles */
  /* size/fallScale derive from the particle index at init (see world.cpp):
     near layer 0.05/1.0, far layer 0.022/0.55 — no extra rng draws. */
  struct SnowP { Vec3 p; float vy, vx, phase; float size=0.05f; float fallScale=1.f; };
  std::vector<SnowP> snow;
  /* Dedicated headlamp-cone blizzard particles (420 in v14, was 300):
     positions/velocities derived from a sin-hash of the index at init (no
     rng draws, so emberDat keeps its v11 per-seed values). advance() re-wraps
     them into a 7x7x5m box 2.6m ahead of the hero each frame, and
     drawParticles draws them BEFORE the capped general layers so cone snow
     never starves under the far/round/streak caps. */
  std::vector<SnowP> coneSnow;
  struct EmberP { float life, speed, drift, sway; };
  std::vector<EmberP> emberDat;
  unsigned emberVBO = 0, snowVBO = 0, streakVBO = 0;
  unsigned flameTexId = 0, glowTexId = 0, streakTexId = 0; /* set in init, cleared in shutdown */
  /* v15 linear height maps (owned by World, released in shutdown): default
     height for stone/rock and parallax on stone/ground/rock. */
  unsigned stoneHeightTex = 0, groundHeightTex = 0, woodHeightTex = 0;
  /* v15 bark PBR maps (linear, owned by World, released in shutdown): mat 5/6. */
  unsigned woodNormalTex = 0, woodRoughTex = 0;
  float walkAmp = 0; /* 0 idle .. 1 walking; damps pose swings to rest */
  float simTime = 0;

  bool init(int w, int h, uint64_t seed_, std::string* err=nullptr, bool ridge=false);
  void shutdown();
  /* advance dt seconds (substepped 1/120) and draw */
  void stepAndDraw(float dt);
  /* advance without drawing (for scripted moves between shots) */
  void advance(float dt);
  void applyScript(const ScriptState& s, float dt);
  Image renderToImage(); /* capture current FBO */
private:
  /* Camera right/up for the current frame, extracted from the view matrix
     in stepAndDraw right after CameraRig::place (see world.cpp). Consumed
     by drawParticles to roll wind-blown streaks along the projected wind.
     Defaults are axis-aligned so a draw with no prior place() stays sane. */
  Vec3 camRight{1.f, 0.f, 0.f};
  Vec3 camUp{0.f, 1.f, 0.f};
  /* Camera eye for the current frame (set alongside camPos in stepAndDraw);
     drawParticles culls extreme near-lens snow streaks with it. */
  Vec3 camEye{0.f, 0.f, 0.f};
  void updateFigurePoses(float dt);
  float updateGust(float dt, float t);
  void drawFlames(float t, float flick, float g);
  void drawParticles(float t, float g);
  /* Volumetric headlamp cones (hero+companion, lampOn only): additive
     glow billboards stepped along each lamp dir. Runs after figure/rope
     draws, before flames/particles, in both scenes. */
  void drawLampCones(float t);
  void drawRope();
};

} // namespace aa
