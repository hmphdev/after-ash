#pragma once
#include "core/image.hpp"
#include <vector>

namespace aa {

/* SnowMask: CPU-only world-space snow stamp mask (no GL). Boot prints and
   scrape trails are stamped into two float density buffers covering a
   coverageMeters x coverageMeters square centred on (originX, originZ);
   the snow/ground shaders sample image() by world XZ so stamps conform
   to terrain and read as true grooves in the surface. This module only owns
   the CPU buffers + the lazily rebuilt Image; texture upload / shader
   uniforms are wired by the renderer.

   Buffers: dep_[iy*res+ix] = depression density 0..1, rim_[] = pushed-up
   snow rim density 0..peak (0.98 prints, 0.05 scrapes). Both start at 0.
   Texel (ix,iy) centre world = origin - coverage/2 + (i+0.5)*texel,
   texel = coverage/res. Stamps sample texel centres and clip to the grid.

   Image format (ONE format, unchanged): RGBA8 = (dep*255, rim*255, 0, 255).
   R = depression density, G = rim density, B unused (0), A = 255 always.
   progSolid (renderer.cpp:244-253) composites:
     albedo *= mix(vec3(1), vec3(0.30,0.42,0.66), dep);
     albedo  = mix(albedo, vec3(0.50,0.60,0.75), rim*0.22);
   Depression is relative/multiplicative (darkens + blues); rim is a
   restrained absolute mix (brightens dark ground, softly lifts the snow
   surround relative to the hollow). To keep boot prints legible as
   discrete sole imprints beside the continuous scrape the world stamps
   every frame:
     - print depression peaks at R=1.0 with a sharp ~0.03 m edge;
     - print rim is a thin ~0.066 m raised ridge peaking G=0.98;
     - scrape depression is capped at R=0.18 (soft shallow scuff) and
       its rim at G=0.05, so the ground scrape stays a faint backdrop
       and never merges the 0.55 m-spaced boot prints into a ribbon;
     - rim is only written where dep < 0.5, so a raised rim never
       paints inside a neighbouring boot hollow.

   Row convention: Image row 0 is the SOUTH edge (iy=0, z = originZ -
   coverage/2), rows increase toward +Z; px(ix,iy) matches worldToUV:
   u = (x-originX)/coverage + 0.5, v = (z-originZ)/coverage + 0.5, with
   v=0 at the south edge, so texel ix = floor(u*res), iy = floor(v*res).
   FLIP WARNING for the wiring agent: uploadTexture (render/renderer.cpp)
   flips image rows before upload (flipped[y] = rgba[h-1-y]), so Image
   row 0 lands at GL v=1, NOT v=0. A shader sampling worldToUV v directly
   would read the mask mirrored in Z. Sample vec2(u, 1.0-v), or pre-flip
   in the uploader. (This corrects the draft note "flips so v matches".)

   Dirty semantics (mirrors FootprintTrail::mesh()): stamps/decay/
   recenter/clear set dirty() when they change a cell by > ~1e-6
   (decay: accumulated > 0.004 since the last rebuild, see update()).
   image() rebuilds its cache when stale and CLEARS dirty(); clearDirty()
   also clears it without rebuilding (upload loop may use either:
   if (dirty()) upload(image());). Note image() is the upload trigger --
   peeking via image() consumes the dirty flag. */
struct SnowMask {
  static constexpr float kTau = 60.f; /* decay time constant, seconds (was 45) */

  void init(float coverageMeters = 14.f, int res = 256); /* res x res texels, coverage square centred origin (0,0) */
  void clear(); /* zero both buffers (origin/coverage/res kept), marks dirty */

  float originX() const { return originX_; }
  float originZ() const { return originZ_; }
  float coverage() const { return coverage_; }
  int res() const { return res_; }

  /* world XZ -> mask UV (0..1); false if outside [origin-coverage/2,
     origin+coverage/2) on either axis (half-open: u==1 is outside). */
  bool worldToUV(float x, float z, float& u, float& v) const;

  /* Stamp one boot sole: signed-distance union of three ellipses in the
     (side, along) frame about the laterally shifted centre, front =
     (-sin yaw, -cos yaw), right = (cos yaw, -sin yaw), side -1/1 shifts
     along right by side*0.11 (same lateral as footprints). Ellipses
     (centre along, side radius, along radius, metres):
       forefoot (+0.080, 0.070, 0.110), arch (-0.040, 0.042, 0.045),
       heel    (-0.120, 0.052, 0.068)
     -> ~0.37 m long, 0.14 m wide with a pinched arch between heel and
     ball, matching the 0.14x0.34 m footprint quad outline.
     Depression: 1.0 for signed distance sd<=-0.014 m, smoothstep to 0
     at sd>=+0.016 m (sharp ~0.03 m sole edge at 0.0547 m/texel).
     Rim: sin^2 ring on sd in (0.016, 0.082] m (~0.066 m wide pushed
     ridge), peak G=0.98, written only where dep < 0.5 so no rim paints
     inside a neighbouring print. Max-merge on both channels: a stamp
     never shallows existing snow work. */
  void stampPrint(float x, float z, float yaw, int side);

  /* Ground scrape: capsule from (x0,z0) to (x1,z1), nominal width w
     metres scaled by 0.72 (effective half-width 0.36*w; w=0.24 -> 0.086 m).
     Deliberately distinct from boot prints: soft depression peaking
     R=0.18 at the centreline, smoothstep to 0 at normalized 1.15, plus a
     negligible rim (G peak 0.05). World calls this every movement frame,
     so keeping it shallow prevents the trail turning into one continuous
     dark bar that swallows the discrete prints. */
  void stampScrape(float x0, float z0, float x1, float z1, float width);

  /* Decay stamps (snow fills back): density *= exp(-dt/kTau) on both
     buffers. Marks dirty once the accumulated max change since the last
     image rebuild exceeds 0.004, so slow decay is not lost to the epsilon
     (a single tiny dt may not dirty). dt<=0 is a no-op. */
  void update(float dt);

  /* Recenter mask origin near (x,z): target snapped to the texel grid
     relative to the current origin (integer texel steps), buffers shifted
     by whole texels with zero fill (content leaving coverage is lost,
     world texel centres stay aligned, so recentering introduces no seams
     or wrap artifacts). Returns false if already snapped there. Caller
     guidance: recenter when the hero drifts past roughly coverage/4 from
     the origin. */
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
