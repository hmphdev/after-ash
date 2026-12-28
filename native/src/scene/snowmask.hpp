#pragma once
#include "core/image.hpp"
#include <vector>

namespace aa {

/* SnowMask: CPU-only world-space snow stamp mask (no GL). Boot prints and
   scrape trails are stamped into two float density buffers covering a
   coverageMeters x coverageMeters square centred on (originX, originZ);
   the snow/ground shaders will sample image() by world XZ so stamps conform
   to terrain and read as true grooves in the surface. This module only owns
   the CPU buffers + the lazily rebuilt Image; texture upload / shader
   uniforms are wired by the renderer later.

   Buffers: dep_[iy*res+ix] = depression density 0..1, rim_[] = pushed-up
   snow rim density 0..peak (0.45 prints, 0.15 scrapes). Both start at 0.
   Texel (ix,iy) centre world = origin - coverage/2 + (i+0.5)*texel,
   texel = coverage/res. Stamps sample texel centres and clip to the grid.

   Image format (ONE format, chosen): RGBA8 = (dep*255, rim*255, 0, 255).
   R = depression density, G = rim density, B unused (0), A = 255 always.
   The shader tints: e.g. mix albedo toward the footprint depression colour
   (62,84,118) by R*0.62 (darkens + blues), then mix toward the bright rim
   colour (210,222,236) by G*0.18 (print G peaks at 0.45 ~0.08 effective;
   scrape G peaks at 0.15 ~0.03, depression-dominant so trails read dark).

   Row convention: Image row 0 is the SOUTH edge (iy=0, z = originZ -
   coverage/2), rows increase toward +Z; px(ix,iy) matches worldToUV:
   u = (x-originX)/coverage + 0.5, v = (z-originZ)/coverage + 0.5, with
   v=0 at the south edge, so texel ix = floor(u*res), iy = floor(v*res).
   FLIP WARNING for the wiring agent: uploadTexture (render/renderer.cpp)
   flips image rows before upload (flipped[y] = rgba[h-1-y]), so Image
   row 0 lands at GL v=1, NOT v=0. A shader sampling worldToUV v directly
   would read the mask mirrored in Z. Sample vec2(u, 1.0-v), or pre-flip
   in the uploader. (This corrects the draft note "flips so v matches".)

   Shader wiring expectation (next round, not implemented here): bind
   image() as uSnowMask (linear, clamp) plus uniforms uMaskOrigin (vec2:
   originX, originZ) and uMaskCoverage (float); guard uv outside [0,1)
   to a no-op sample, and apply only to snow/ground materials.

   Dirty semantics (mirrors FootprintTrail::mesh()): stamps/decay/
   recenter/clear set dirty() when they change a cell by > ~1e-6
   (decay: accumulated > 0.004 since the last rebuild, see update()).
   image() rebuilds its cache when stale and CLEARS dirty(); clearDirty()
   also clears it without rebuilding (upload loop may use either:
   if (dirty()) upload(image());). Note image() is the upload trigger --
   peeking via image() consumes the dirty flag. */
struct SnowMask {
  static constexpr float kTau = 45.f; /* decay time constant, seconds */

  void init(float coverageMeters = 14.f, int res = 256); /* res x res texels, coverage square centred origin (0,0) */
  void clear(); /* zero both buffers (origin/coverage/res kept), marks dirty */

  float originX() const { return originX_; }
  float originZ() const { return originZ_; }
  float coverage() const { return coverage_; }
  int res() const { return res_; }

  /* world XZ -> mask UV (0..1); false if outside [origin-coverage/2,
     origin+coverage/2) on either axis (half-open: u==1 is outside). */
  bool worldToUV(float x, float z, float& u, float& v) const;

  /* Stamp one boot print: ellipse pair (forefoot+heel) aligned yaw,
     front = (-sin yaw, -cos yaw). side -1/1 shifts the print centre along
     right = (cos yaw, -sin yaw) by side*0.11 (same lateral as footprints).
     Shapes (metres, in (side, along) frame about the shifted centre):
     forefoot centre along +0.07, radii (0.055 side, 0.10 along); heel
     centre along -0.09, radii (0.045 side, 0.07 along) -- total length
     ~0.33 m, matching the 0.14x0.34 m footprint quad. Depression: 1 for
     normalized ellipse distance d<=0.6, smoothstep to 0 at d=1.15. Rim:
     ring for d in (1.15,1.6), sin^2 profile peaking 0.45 mid-ring. */
  void stampPrint(float x, float z, float yaw, int side);

  /* Scrape trail: capsule from (x0,z0) to (x1,z1), width w metres.
     Depression-dominant (v7 white-ribbon fix): depression by normalized
     distance dist/(w/2): 1 at <=0.95, smoothstep to 0 at 1.05. Rim: thin
     sin^2 ring on normalized (1.05, 1.3] peaking 0.15 (was 0.6 in a fixed
     0.05 m band, which read as a bright ribbon at screenshot scale). */
  void stampScrape(float x0, float z0, float x1, float z1, float width);

  /* Decay stamps (snow fills back): density *= exp(-dt/kTau) on both
     buffers. Marks dirty once the accumulated max change since the last
     image rebuild exceeds 0.004, so slow decay is not lost to the epsilon
     (a single tiny dt may not dirty). dt<=0 is a no-op. */
  void update(float dt);

  /* Recenter mask origin near (x,z): target snapped to the texel grid
     relative to the current origin (integer texel steps), buffers shifted
     by whole texels with zero fill (content leaving coverage is lost,
     world texel centres stay aligned). Returns false if already snapped
     there. Caller guidance: recenter when the hero drifts past roughly
     coverage/4 from the origin. */
  bool recenter(float x, float z);

  bool dirty() const { return dirty_; }
  void clearDirty() { dirty_ = false; }

  const Image& image() const; /* lazily rebuilt when stale (clears dirty); see format above */

private:
  void touchChanged();
  void rebuildImage() const;
  /* Inclusive texel index range covering a world rect, clamped to the grid.
     Returns false (empty range) if the rect misses coverage entirely. */
  bool texelRange(float minX, float maxX, float minZ, float maxZ,
                  int& x0, int& x1, int& y0, int& y1) const;

  float coverage_ = 14.f;
  int res_ = 0; /* 0 until init() */
  float originX_ = 0.f, originZ_ = 0.f;
  std::vector<float> dep_, rim_;
  mutable bool dirty_ = false; /* mutable: cleared by const image() rebuild */
  mutable bool imgStale_ = true;
  mutable Image img_;
  mutable float pendingDelta_ = 0.f; /* accumulated decay since last image rebuild */
};

} // namespace aa
