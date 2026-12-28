#include "scene/ridge.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace aa {
namespace {

constexpr float kPi = 3.14159265f;
constexpr int kMatStoneDark = 2;
constexpr int kMatRock = 3;
constexpr int kMatSnow = 4;
constexpr int kMatIce = 23; /* NEW: World must create materials[23] (teal ice) */

/* Crest axis A(-10,-6) -> B(8,4) in XZ, shifted parallel so it passes
   through the origin. u = normalize(B-A) = (0.87386, 0.48626) in XZ;
   v = (u.z, -u.x): s > 0 points NE (steep side -> frame-right from a
   south camera, per Ref 2). A' = A + v*dot(0-A, v) = (-10.19,-5.66),
   B' = B + v*dot(0-B, v) = (7.81,4.34); |AB| = 20.5913 m. */
constexpr float kAx = -10.19f, kAz = -5.66f;
constexpr float kBx = 7.81f,  kBz = 4.34f;
constexpr float kSegLen = 20.5913f;

struct RidgeFrame { float t, s; };

float smoothstep01(float x) {
  const float c = clampf(x, 0.f, 1.f);
  return c * c * (3.f - 2.f * c);
}

Vec2 normalize2(float x, float z) {
  const float l = std::sqrt(x * x + z * z);
  return l > 1e-9f ? Vec2{x / l, z / l} : Vec2{1.f, 0.f};
}

const Vec2 kDirU = normalize2(kBx - kAx, kBz - kAz);
/* v = (u.z, -u.x): s>0 -> NE (ice wall, frame-right from south). */
const Vec2 kDirV{kDirU.y, -kDirU.x};

RidgeFrame ridgeFrame(float x, float z) {
  const float dx = x - kAx, dz = z - kAz;
  const float along = dx * kDirU.x + dz * kDirU.y;
  const float s = dx * kDirV.x + dz * kDirV.y;
  return {along / kSegLen, s};
}

/* Deterministic 2D value noise: integer lattice hash of (ix, iz,
   octaveSeed) with smooth (cubic) interpolation. latticeHash draws
   nothing from Rng; the grid is seeded by the caller's rng draws. */
uint32_t latticeHash(int ix, int iz, uint32_t seed) {
  /* Unsigned products: (uint32_t)ix * C wraps mod 2^32 identically to the
     historical signed-wrap result, but without signed-overflow UB (which
     let GCC -O2 elide loop bounds in callers such as hash01). */
  uint32_t h = seed ^ ((uint32_t)ix * 374761393u) ^ ((uint32_t)iz * 668265263u);
  h = (h ^ (h >> 13)) * 1274126177u;
  h ^= h >> 16;
  return h;
}

float latticeVal(int ix, int iz, uint32_t seed) {
  return (float)(latticeHash(ix, iz, seed) & 0xFFFFu) / 65535.f;
}

/* Value noise; `freq` is the lattice frequency (cells per metre):
   coarse octaves use 0.22 (~4.5 m cells), the v6 fine octave 0.83
   (~1.2 m cells). Range ~-1..1. Rng-perturbed: the lattice
   coordinates are offset by two rng draws (ox, oz) so the same seed
   reproduces identical fields. */
float valueNoise(float x, float z, float ox, float oz, uint32_t seed, float freq) {
  const float gx = (x + ox) * freq;
  const float gz = (z + oz) * freq;
  const int ix = (int)std::floor(gx), iz = (int)std::floor(gz);
  const float fx = gx - (float)ix, fz = gz - (float)iz;
  const float sx = smoothstep01(fx), sz = smoothstep01(fz);
  const float v00 = latticeVal(ix, iz, seed), v10 = latticeVal(ix + 1, iz, seed);
  const float v01 = latticeVal(ix, iz + 1, seed), v11 = latticeVal(ix + 1, iz + 1, seed);
  const float top = v00 + (v10 - v00) * sx;
  const float bot = v01 + (v11 - v01) * sx;
  return (top + (bot - top) * sz) * 2.f - 1.f;
}

struct RidgeNoise {
  float ox = 0.f, oz = 0.f, ox2 = 0.f, oz2 = 0.f, ox3 = 0.f, oz3 = 0.f;
  uint32_t seed = 0;
};

/* Cross-section falloff below the crest (shared by the mesh build
   and the noise cap below). v5 tightened vs v4 (ice wall 3.5 -> 2.6 m,
   gentle slope 14 -> 6 m) so the crest reads as a defined line and
   the SE wall is a steep, near-vertical face from the south camera. */
float crestFalloff(float s) {
  return (s >= 0.f) ? 7.f * smoothstep01(s / 2.6f)
                    : 1.5f * smoothstep01(-s / 6.f);
}

/* Crest-safe value noise (three octaves). Sealed to exactly 0 for
   |s| <= 1 m (covers both default figure spots, s = -0.17/-0.28, so
   ridgeSurfaceHeightAt seats them exactly on the mesh), then tapered
   to full amplitude by |s| = 2.5 m so the flanks gain form in the
   moon/lamp light up to the crest approach. The cap keeps the crest
   a strict local maximum across s at s = 0 (verified in the v6 harness
   at t = .1...9 against the analytic surface):
   h(s,t) <= crestH(t) - falloff(s) with equality only in the sealed
   band, so no flank noise can poke through the crest line at any
   station. The penalty is negative-only on the ice face (cap scaled
   0.45x) so positive noise cannot bulge off the wall either.

   v6 relief changes (slope still rendered smooth/featureless blue in
   lamp-off with the coarse 0.9 m grid + low-amplitude octaves at
   grazing moonlight, so the flanks need shorter-wavelength relief):
   - a fine octave (0.83 cells/m, ~1.2 m wavelength, weight 0.07)
     joins the two coarse octaves (0.22/m, ~4.5 m) -- max |fine| contribution
     is the 0.07 weight itself (each octave spans ~[-1,1]);
   - cap raised 0.70 -> 0.85 (before the 0.45x ice-face scale);
   - every octave shares the same |s| taper (0 at <=1 m, full by
     2.5 m) and the same hard negative-only clamp outside the sealed
     band, so the crest invariant and the sealed band are untouched.
   Ice-wall face (|s| in [0.3,2.6], s > 0) deliberately stays
   negative-only: positive bumps there were rejected for v6 to
   protect the crest invariant (a raised ice-shoulder point could
   rival the crest height at a downhill-along-t station). Reported
   for the record, not applied. */
float noiseHeight(float x, float z, float s, const RidgeNoise& n) {
  const float as = std::fabs(s);
  if (as <= 1.f) return 0.f;
  const float w = smoothstep01((as - 1.f) / 1.5f);
  if (w <= 0.f) return 0.f;
  const float a = valueNoise(x, z, n.ox, n.oz, n.seed, 0.22f);
  const float b = valueNoise(x, z, n.ox2, n.oz2, n.seed ^ 0x9e3779b9u, 0.22f);
  const float c = valueNoise(x, z, n.ox3, n.oz3, n.seed ^ 0x85ebca6bu, 0.83f);
  float cap = 0.18f + 0.45f * crestFalloff(s);
  cap = std::min(0.85f, cap);
  if (s > 0.f) cap *= 0.45f;
  float v = clampf(0.55f * a + 0.30f * b + 0.07f * c, -cap, cap);
  /* Outer skirt is negative-only: noise can roughen the flanks down
     (gullies/shadow form) but never raise them toward the crest line
     from outside the sealed analytic band. */
  if (v > 0.f) v = 0.f;
  return w * v;
}

/* Analytic (noiseless) surface height. Shared by the mesh build and
   the public helpers so World placement matches the mesh exactly. */
float analyticHeight(float x, float z, const RidgeFrame& f) {
  const float crest = lerpf(0.8f, 2.6f, clampf(f.t, 0.f, 1.f));
  return crest - crestFalloff(f.s);
}

float surfaceHeight(float x, float z, const RidgeNoise& n) {
  const RidgeFrame f = ridgeFrame(x, z);
  return analyticHeight(x, z, f) + noiseHeight(x, z, f.s, n);
}

void addItem(Environment& env, Mesh mesh, const Vec3& pos, const Vec3& euler,
             const Vec3& scale, int materialId, bool castShadow) {
  DrawItem item;
  item.mesh = std::move(mesh);
  item.pos = pos;
  item.euler = euler;
  item.scale = scale;
  item.materialId = materialId;
  item.castShadow = castShadow;
  env.items.push_back(std::move(item));
}

/* ---- v12 deterministic edge shapes (no Rng draws anywhere here) ----
   Cornice: s-coordinate sine roughening (0.04..0.06 m, tapered to 0 at
   the inner edge s = -0.20 so the lip never sinks into the slope) plus
   along-t outer-lip undulation (0.25 m peak amplitude, within 0.12..0.28)
   and a squared-sine scalloped droop (up to 0.16 m, within 0.12..0.25). */
float corniceRoughS(float s, float along) {
  const float w = smoothstep01((s + 0.20f) / 0.30f);
  return w * 0.06f * std::sin(s * (2.f * kPi / 1.4f) +
                              along * (2.f * kPi / 7.0f) + 0.3f);
}
float corniceLipDelta(float along) {
  const float und = 0.18f * std::sin(along * (2.f * kPi / 3.5f) + 0.7f) +
                    0.07f * std::sin(along * (2.f * kPi / 1.6f) + 2.1f);
  const float sc = 0.5f + 0.5f * std::sin(along * (2.f * kPi / 2.6f) + 1.3f);
  return und - 0.16f * sc * sc;
}
float corniceDelta(float s, float along) {
  return corniceRoughS(s, along) +
         smoothstep01((s - 0.15f) / 0.40f) * corniceLipDelta(along);
}

/* v12 fractured ice shelf: outer edge tapers from s = 1.90 near the
   camera-facing mid-crest (t <= 0.35, where the elevated camera sees the
   broad teal ice cliff below the lip) back to s = 1.30 toward the far NW
   end (t >= 0.75), matching the [0.25, 1.30] near-crest patch band.
   In the cornice overlap (s <= 0.55) the shelf stays 0.60..0.68 m above
   crestH (and >= 0.20 m above the actual undulating cornice lip); past
   the lip it steps down to 0.25 m at the outer edge, so upward-
   facing facets catch moonlight and iceSheen over the drop. */
float shelfOuterS(float t) {
  return 1.95f - 0.65f * smoothstep01((t - 0.35f) / 0.40f);
}
float shelfLift(float s, float s1) {
  if (s <= 0.55f)
    return 0.680f - 0.080f * clampf((s - 0.25f) / 0.30f, 0.f, 1.f);
  return 0.600f - 0.350f * clampf((s - 0.55f) / (s1 - 0.55f), 0.f, 1.f);
}
float shelfJag(float along, float s) {
  const float w = smoothstep01((s - 0.55f) / 0.35f);
  return 0.03f * std::sin(along * (2.f * kPi / 1.3f) + s * 3.1f) +
         w * (0.11f * std::sin(along * (2.f * kPi / 3.1f) + 1.2f) +
              0.06f * std::sin(along * (2.f * kPi / 1.7f) + s * 2.4f));
}
float shelfHeight(float crest, float s, float s1, float along, float lipY) {
  const float h = crest + shelfLift(s, s1) + shelfJag(along, s);
  return (s <= 0.55f) ? std::max(h, lipY + 0.20f) : h;
}
float hash01(int i, int k) {
  return (float)(latticeHash(i, k, 0x51a2c3d4u) & 0xFFFFu) / 65535.f;
}

/* Flat-shaded triangle appended to a Mesh; `upOnly` forces +Y winding
   (used for the fractured shelf facets), otherwise `outwardRef` orients
   the normal away from a shard's centroid. */
void appendFlatTri(Mesh& m, const Vec3& a0, Vec3 b, Vec3 c,
                   const Vec3& outwardRef, bool upOnly) {
  Vec3 a = a0;
  Vec3 n = (b - a).cross(c - a);
  const float l = n.length();
  if (l < 1e-8f) return;
  n = n / l;
  if (upOnly) {
    if (n.y <= 0.f) { std::swap(b, c); n = -n; }
  } else {
    const Vec3 mid = (a + b + c) * (1.f / 3.f);
    if (n.dot(mid - outwardRef) < 0.f) { std::swap(b, c); n = -n; }
  }
  const uint32_t base = (uint32_t)m.pos.size();
  m.pos.push_back(a); m.pos.push_back(b); m.pos.push_back(c);
  m.nrm.push_back(n); m.nrm.push_back(n); m.nrm.push_back(n);
  m.uv.push_back({0.f, 0.f}); m.uv.push_back({1.f, 0.f}); m.uv.push_back({0.5f, 1.f});
  m.idx.push_back(base); m.idx.push_back(base + 1u); m.idx.push_back(base + 2u);
}

/* A single faceted ice shard: buried base quad, tapered shoulder quad,
   and a two-point apex ridge. `lean` tips the shard toward +v (downslope
   s > 0), `skew` tilts it along the crest (u). All faces are flat-shaded
   with outward normals so iceSheen's fresnel varies facet to facet. */
void appendShard(Mesh& m, const Vec3& base, const Vec3& uDir, const Vec3& vDir,
                 float w, float d, float h, float lean, float skew) {
  const Vec3 up = (Vec3{0.f, 1.f, 0.f} + vDir * lean + uDir * skew).normalized();
  const Vec3 uu = (uDir - up * uDir.dot(up)).normalized();
  const Vec3 vv = (vDir - up * vDir.dot(up)).normalized();
  const Vec3 centre = base + up * (h * 0.45f);
  const Vec3 sunk = base - Vec3{0.f, 0.06f, 0.f};
  Vec3 b[4], q[4];
  b[0] = sunk - uu * (w * 0.5f) - vv * (d * 0.5f);
  b[1] = sunk + uu * (w * 0.5f) - vv * (d * 0.5f);
  b[2] = sunk + uu * (w * 0.5f) + vv * (d * 0.5f);
  b[3] = sunk - uu * (w * 0.5f) + vv * (d * 0.5f);
  const Vec3 qC = base + up * (h * 0.62f);
  q[0] = qC - uu * (w * 0.34f) - vv * (d * 0.30f);
  q[1] = qC + uu * (w * 0.34f) - vv * (d * 0.30f);
  q[2] = qC + uu * (w * 0.34f) + vv * (d * 0.30f);
  q[3] = qC - uu * (w * 0.34f) + vv * (d * 0.30f);
  const Vec3 tC = base + up * h;
  const Vec3 t[2] = {tC - uu * (w * 0.08f), tC + uu * (w * 0.08f)};
  for (int i = 0; i < 4; ++i) {
    const int j = (i + 1) & 3;
    appendFlatTri(m, b[i], b[j], q[j], centre, false);
    appendFlatTri(m, b[i], q[j], q[i], centre, false);
  }
  appendFlatTri(m, q[0], q[1], t[1], centre, false);
  appendFlatTri(m, q[0], t[1], t[0], centre, false);
  appendFlatTri(m, q[1], q[2], t[1], centre, false);
  appendFlatTri(m, q[2], q[3], t[0], centre, false);
  appendFlatTri(m, q[2], t[0], t[1], centre, false);
  appendFlatTri(m, q[3], q[0], t[0], centre, false);
  appendFlatTri(m, b[0], b[1], b[2], centre, false);
  appendFlatTri(m, b[0], b[2], b[3], centre, false);
}

} /* namespace */

float ridgeCrestHeightAt(float x, float z) {
  const RidgeFrame f = ridgeFrame(x, z);
  return lerpf(0.8f, 2.6f, clampf(f.t, 0.f, 1.f));
}

float ridgeSurfaceHeightAt(float x, float z) {
  return analyticHeight(x, z, ridgeFrame(x, z));
}

Environment buildRidge(Rng& rng) {
  Environment env;
  env.firePos = {0.f, 0.f, 0.f}; /* unused by the ridge (lamp is World's) */

  /* ---- noise seeding: exactly 7 rng draws, fixed order ---- */
  RidgeNoise noise;
  noise.ox = rng.range(-40.f, 40.f);
  noise.oz = rng.range(-40.f, 40.f);
  noise.ox2 = rng.range(-40.f, 40.f);
  noise.oz2 = rng.range(-40.f, 40.f);
  noise.seed = rng.next32();
  /* v6 fine-octave offsets drawn last, so the five v5 draws above (and
     thus both coarse fields) stay identical for a given caller seed. */
  noise.ox3 = rng.range(-40.f, 40.f);
  noise.oz3 = rng.range(-40.f, 40.f);

  /* ---- slope grid: x[-18,18] step 0.5 (73 verts), z[-16,12] step
     28/56 = 0.5 (57 verts). v6 densified from 41x32 @ ~0.9 m so the
     relief octave reads; coverage unchanged (36 x 28 m). --------- */
  constexpr float kMinX = -18.f, kStepX = 0.5f; /* 72 steps -> max x = 18 */
  constexpr float kMinZ = -16.f, kStepZ = 28.f / 56.f; /* 56 steps -> max z = 12 */
  constexpr int kNX = 73, kNZ = 57;
  const auto gridX = [&](int i) { return kMinX + (float)i * kStepX; };
  const auto gridZ = [&](int j) { return kMinZ + (float)j * kStepZ; };

  Mesh slope;
  {
    std::vector<float> h((size_t)kNX * kNZ);
    for (int j = 0; j < kNZ; ++j)
      for (int i = 0; i < kNX; ++i) {
        const float x = gridX(i), z = gridZ(j);
        h[(size_t)j * kNX + i] = surfaceHeight(x, z, noise);
      }
    slope.pos.reserve((size_t)kNX * kNZ);
    slope.nrm.reserve((size_t)kNX * kNZ);
    slope.uv.reserve((size_t)kNX * kNZ);
    for (int j = 0; j < kNZ; ++j) {
      for (int i = 0; i < kNX; ++i) {
        const float x = gridX(i), z = gridZ(j);
        const float hl = h[(size_t)j * kNX + std::max(0, i - 1)];
        const float hr = h[(size_t)j * kNX + std::min(kNX - 1, i + 1)];
        const float hd = h[(size_t)std::max(0, j - 1) * kNX + i];
        const float hu = h[(size_t)std::min(kNZ - 1, j + 1) * kNX + i];
        const float dxs = (i == 0 || i == kNX - 1) ? kStepX : 2.f * kStepX;
        const float dzs = (j == 0 || j == kNZ - 1) ? kStepZ : 2.f * kStepZ;
        const float dhdx = (hr - hl) / dxs;
        const float dhdz = (hu - hd) / dzs;
        Vec3 n{-dhdx, 1.f, -dhdz};
        const float l = n.length();
        n = l > 1e-9f ? n / l : Vec3{0.f, 1.f, 0.f};
        slope.pos.push_back({x, h[(size_t)j * kNX + i], z});
        slope.nrm.push_back(n);
        slope.uv.push_back({x / 3.f, z / 3.f});
      }
    }
    slope.idx.reserve((size_t)(kNX - 1) * (kNZ - 1) * 6);
    for (int j = 0; j < kNZ - 1; ++j) {
      for (int i = 0; i < kNX - 1; ++i) {
        const uint32_t a = (uint32_t)(j * kNX + i);
        const uint32_t b = a + 1u;
        const uint32_t c = a + (uint32_t)kNX;
        const uint32_t d = c + 1u;
        /* (a,c,b)(b,c,d): +Y geometric normal, CCW front under RH
           view (GL_CCW), matching makePlane. */
        slope.idx.push_back(a); slope.idx.push_back(c); slope.idx.push_back(b);
        slope.idx.push_back(b); slope.idx.push_back(c); slope.idx.push_back(d);
      }
    }
  }
  addItem(env, std::move(slope), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
          {1.f, 1.f, 1.f}, kMatSnow, false);

  /* ---- cornice: bright snow lip along the crest (v11) --------------
     Band s in [-0.20, +0.55], 49 t-rows x 7 s-cols, mat 4. Heights are
     the ANALYTIC CREST height (s-independent, noise-free sealed band):
     a flat shelf at crestH+0.045, so the lip silhouettes the crest
     edge over the ice drop instead of hugging the falling shoulder.
     (A surface-hugging band would sit only ~5 mm above the strip in
     the overlap and read as more slope; the shelf separates from the
     strip start by the shoulder drop, >= 0.28 m across the overlap
     s in [0.30, 0.55] -- no z-fight.) Offset is along the finite-diff
     normal of the crest surface (gentle: d(crestH)/ds_along =
     1.8/20.59 ~= 0.087, so the normal is within ~5 deg of +Y). Draws
     no Rng, so every later stream position is unchanged. */
  {
    constexpr int kNS = 7;    /* s samples -0.20 .. 0.55 step 0.125 */
    constexpr int kNT = 49;   /* t samples along the crest */
    constexpr float kOff = 0.045f;
    Mesh lip;
    lip.pos.reserve((size_t)kNS * kNT);
    lip.nrm.reserve((size_t)kNS * kNT);
    lip.uv.reserve((size_t)kNS * kNT);
    const float eps = 0.25f;
    for (int it = 0; it < kNT; ++it) {
      const float t = (float)it / (float)(kNT - 1);          /* 0..1 */
      const float along = t * kSegLen;
      for (int is = 0; is < kNS; ++is) {
        const float s = -0.20f + (0.55f - (-0.20f)) * (float)is / (float)(kNS - 1);
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        /* Shelf heights: analytic CREST height only (s-independent,
           noise-free). The finite-diff normal is therefore within
           ~5 deg of +Y (d crestH/d along = 1.8/20.59 ~= 0.087). */
        const float h0 = ridgeCrestHeightAt(px, pz);
        const float hx1 = ridgeCrestHeightAt(px + eps, pz);
        const float hx0 = ridgeCrestHeightAt(px - eps, pz);
        const float hz1 = ridgeCrestHeightAt(px, pz + eps);
        const float hz0 = ridgeCrestHeightAt(px, pz - eps);
        Vec3 n{-(hx1 - hx0) / (2.f * eps), 1.f, -(hz1 - hz0) / (2.f * eps)};
        const float l = n.length();
        n = l > 1e-9f ? n / l : Vec3{0.f, 1.f, 0.f};
        /* v12: deterministic s-sine roughness + along-t outer-lip
           undulation/droop; zero at the inner edge, Ny stays > 0. */
        const float d = corniceDelta(s, along);
        lip.pos.push_back({px + n.x * kOff, h0 + n.y * kOff + d, pz + n.z * kOff});
        lip.nrm.push_back(n);
        lip.uv.push_back({px / 3.f, pz / 3.f});
      }
    }
    lip.idx.reserve((size_t)(kNT - 1) * (kNS - 1) * 6);
    for (int it = 0; it < kNT - 1; ++it) {
      for (int is = 0; is < kNS - 1; ++is) {
        const uint32_t a = (uint32_t)(it * kNS + is);
        const uint32_t b = a + 1u;
        const uint32_t c = a + (uint32_t)kNS;
        const uint32_t d = c + 1u;
        /* (a,c,b)(b,c,d): +Y geometric normal, CCW front -- same as strip. */
        lip.idx.push_back(a); lip.idx.push_back(c); lip.idx.push_back(b);
        lip.idx.push_back(b); lip.idx.push_back(c); lip.idx.push_back(d);
      }
    }
    addItem(env, std::move(lip), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatSnow, false);
  }

  /* ---- ice strip: grid band along the crest, s in [0.30, 2.0] -----
     v11: start pulled from 0.35 to 0.30 and outer edge from 3.0 to
     2.0, so the near-crest ice face is prominent in frame-right and
     denser (14 s-columns over 1.70 m, step 0.131, x 49 t-rows).
     No z-fight: the shelf is at crestH+0.045 while the strip at
     s=0.30 is the shoulder surface (+0.035 normal offset) ~0.26 m
     below crestH, so the bands are >= 0.28 m apart throughout the
     overlap s in [0.30, 0.55]. */
  {
    constexpr int kNS = 14;   /* s samples 0.30 .. 2.0 step 1.70/13 */
    constexpr int kNT = 49;   /* t samples along the crest */
    Mesh strip;
    strip.pos.reserve((size_t)kNS * kNT);
    strip.nrm.reserve((size_t)kNS * kNT);
    strip.uv.reserve((size_t)kNS * kNT);
    /* Heights and (outward) normals sampled from the (densified-sheet)
       surface via the same height function, offset 0.035 along the
       normal so the strip clears the finer 0.5 m slope grid without
       z-fighting. */
    const float eps = 0.25f;
    for (int it = 0; it < kNT; ++it) {
      const float t = (float)it / (float)(kNT - 1);          /* 0..1 */
      const float along = t * kSegLen;
      for (int is = 0; is < kNS; ++is) {
        const float s = 0.30f + (2.0f - 0.30f) * (float)is / (float)(kNS - 1); /* 0.30..2.0 */
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float h0 = surfaceHeight(px, pz, noise);
        const float hx1 = surfaceHeight(px + eps, pz, noise);
        const float hx0 = surfaceHeight(px - eps, pz, noise);
        const float hz1 = surfaceHeight(px, pz + eps, noise);
        const float hz0 = surfaceHeight(px, pz - eps, noise);
        Vec3 n{-(hx1 - hx0) / (2.f * eps), 1.f, -(hz1 - hz0) / (2.f * eps)};
        const float l = n.length();
        n = l > 1e-9f ? n / l : Vec3{0.f, 1.f, 0.f};
        strip.pos.push_back({px + n.x * 0.035f, h0 + n.y * 0.035f, pz + n.z * 0.035f});
        strip.nrm.push_back(n);
        strip.uv.push_back({px / 3.f, pz / 3.f});
      }
    }
    strip.idx.reserve((size_t)(kNT - 1) * (kNS - 1) * 6);
    for (int it = 0; it < kNT - 1; ++it) {
      for (int is = 0; is < kNS - 1; ++is) {
        const uint32_t a = (uint32_t)(it * kNS + is);
        const uint32_t b = a + 1u;
        const uint32_t c = a + (uint32_t)kNS;
        const uint32_t d = c + 1u;
        /* Order (a,c,b)(b,c,d) gives a +Y geometric normal — CCW front
           under the RH view (GL_CCW) — matching makePlane and the slope. */
        strip.idx.push_back(a); strip.idx.push_back(c); strip.idx.push_back(b);
        strip.idx.push_back(b); strip.idx.push_back(c); strip.idx.push_back(d);
      }
    }
    addItem(env, std::move(strip), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatIce, false);
  }

  /* ---- ice slabs: thin boxes tilted onto the steep face ----------
     v11: the ridge camera (az .62/el .64) sits on the s < 0 snow side,
     so the s > 0 ice wall lies behind the crest; v10's small, low fins
     were almost entirely occluded by the near shoulder and the snow
     cornice shelf (227 visible ice px at t=2). Slabs now sit close to
     the crest (s 0.55..2.0), taller and wider (w 0.75..1.15,
     h 2.6..4.0, th 0.18) with gentler tilt 0.30..0.75 so their
     upward-normal -Z faces and tops catch the teal ice sheen and
     silhouette above the crest into frame-right. Their centres sit
     0.55*hgt above the local surface, and each box is slid along +v
     just enough to keep every corner at s >= 0.02 (no crest crossing
     at any seed). Rng draw order/count per slab unchanged (t jitter,
     s, yaw jitter, tilt, w, h, roll), so the pattern still maps 1:1
     onto v10/v9/v8/v7/v6. */
  {
    std::vector<Mesh> parts;
    parts.reserve(16);
    constexpr int kSlabs = 14;
    for (int i = 0; i < kSlabs; ++i) {
      /* along-crest t spread over the visible mid-crest, jittered */
      const float t = 0.15f + 0.70f * ((float)i / (float)(kSlabs - 1)) +
                      rng.range(-0.013f, 0.013f);
      const float s = rng.range(0.55f, 2.0f);
      const float along = t * kSegLen;
      const float px = kAx + kDirU.x * along + kDirV.x * s;
      const float pz = kAz + kDirU.y * along + kDirV.y * s;
      const float py = surfaceHeight(px, pz, noise);
      const float yaw = std::atan2(-kDirU.y, kDirU.x) + rng.range(-0.22f, 0.22f);
      const float tilt = rng.range(0.30f, 0.75f); /* upslope lean (-s) */
      const float w = rng.range(0.75f, 1.15f);
      const float hgt = rng.range(2.6f, 4.0f);
      const float th = 0.18f;
      /* Euler (pitch=tilt about local X after yaw): the large -Z face
         has +Y normal sin(tilt) and faces the s<0 camera, so it reads
         as an upward/teal-lit ice facet. Lift the centre above the
         local shoulder so the top rises past the crest silhouette. */
      const Vec3 eul{tilt, yaw, rng.range(-0.08f, 0.08f)};
      const Mat4 m = Mat4::fromTRS({0.f, 0.f, 0.f}, eul, {1.f, 1.f, 1.f});
      Vec3 centre{px, py + hgt * 0.55f, pz};
      {
        const Vec3 ex = m.transformPoint({1.f, 0.f, 0.f});
        const Vec3 ey = m.transformPoint({0.f, 1.f, 0.f});
        const Vec3 ez = m.transformPoint({0.f, 0.f, 1.f});
        float minS = 1e9f;
        for (int ix = -1; ix <= 1; ix += 2)
          for (int iy = -1; iy <= 1; iy += 2)
            for (int iz = -1; iz <= 1; iz += 2) {
              const Vec3 q = centre + ex * (ix * w * 0.5f) + ey * (iy * hgt * 0.5f) +
                             ez * (iz * th * 0.5f);
              minS = std::min(minS, (q.x - kAx) * kDirV.x + (q.z - kAz) * kDirV.y);
            }
        if (minS < 0.02f) {
          const float d = 0.02f - minS;
          centre.x += kDirV.x * d;
          centre.z += kDirV.y * d;
        }
      }
      parts.push_back(transformed(makeBox(w, hgt, th), centre, eul, {1.f, 1.f, 1.f}));
    }
    addItem(env, merged(parts), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatIce, false);
  }

  /* ---- rocks near the crest (mat 3, colliders r*1.05) ------------- */
  {
    struct RockDef { float tx, tz, r, yaw; };
    /* Positions in (t along crest, s lateral). v5: all shrunk
       (r <= 0.9) and pushed off the crest walking line (|s| >= 2.4)
       and out of the camera foreground near the figures, so they read
       as flank boulders rather than dark blobs; y comes from the
       surface so rocks sit half-buried. */
    const RockDef defs[] = {
        {0.35f, -3.2f, 0.75f, 0.7f},  /* NW gentle flank, clear of figures */
        {0.85f, -2.4f, 0.9f,  2.1f},  /* far SE flank beyond the figures */
        {0.30f,  2.0f, 0.55f, 4.0f},  /* on the ice face shoulder */
        {0.68f, -3.4f, 0.6f,  1.2f},  /* mid gentle flank, behind figures */
        {0.15f, -4.5f, 0.5f,  5.3f},  /* small, far NW flank */
    };
    for (const RockDef& d : defs) {
      const float along = d.tx * kSegLen;
      const float px = kAx + kDirU.x * along + kDirV.x * d.tz;
      const float pz = kAz + kDirU.y * along + kDirV.y * d.tz;
      const float py = surfaceHeight(px, pz, noise);
      const float yaw = d.yaw + rng.range(0.f, kPi);
      addItem(env, makeRock(d.r, rng), {px, py + d.r * 0.10f, pz}, {0.f, yaw, 0.f},
              {1.f, 1.f, 1.f}, kMatRock, true);
      env.colliders.push_back({px, pz, d.r * 1.05f});
    }
  }

  /* ---- distant dark spires (mat 2, no shadow) ---------------------- */
  {
    struct Spire { float x, z, w, h, yaw; };
    const Spire defs[] = {
        {-12.f, -10.f, 1.6f, 9.f, 0.4f},
        {-15.f,  -4.f, 1.3f, 7.f, 1.1f},
    };
    for (const Spire& sp : defs) {
      const float baseY = surfaceHeight(sp.x, sp.z, noise) - 3.f; /* buried */
      std::vector<Mesh> parts;
      parts.push_back(transformed(makeBox(sp.w, sp.h, sp.w * 0.8f),
                                  {0.f, sp.h * 0.5f, 0.f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}));
      parts.push_back(transformed(makeCone(sp.w * 0.45f, sp.h * 0.35f, 6),
                                  {0.f, sp.h + sp.h * 0.17f, 0.f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}));
      addItem(env, merged(parts), {sp.x, baseY, sp.z}, {0.f, sp.yaw, 0.f},
              {1.f, 1.f, 1.f}, kMatStoneDark, false);
    }
  }

  /* ---- v12: fractured ice shelf + crest teeth + overhang chunks ----
     ONE new mat-23 DrawItem (items 11 -> 12); zero Rng draws, so the
     entire noise/rock/spire/collider stream and all seating heights are
     invariant. All geometry sits at s >= 0.20 (well past the sealed
     |s| <= 1 walking band's figure positions at s = -0.17 / -0.28), so
     it never occludes hero or companion (depth-tested behind them).
       (a) fractured shelf: s in [0.25, 1.30] with a tapered outer wing
           to s = 1.95 near t <= 0.35, flat upward-facing facets
           (Ny > 0) lifted >= 0.20 m above the undulating cornice lip and
           >= 0.15 m above the ice strip; moonlit teal facets overhang
           the drop into frame-right / lower-right.
       (b) 16 faceted ice teeth along the crest lip (s 0.20..0.65,
           h 0.35..1.10, w 0.18..0.45), leaning toward +s so their tips
           silhouette against the dark navy void.
       (c) 4 small overhang ice chunks with irregular angles near the
           lip (mat 23). */
  {
    Mesh extra;
    const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
    const Vec3 vDir{kDirV.x, 0.f, kDirV.y};
    constexpr float kShelfS0 = 0.25f;
    const auto crestAt = [&](float along) {
      return lerpf(0.8f, 2.6f, clampf(along / kSegLen, 0.f, 1.f));
    };
    const auto lipYAt = [&](float s, float along) {
      return crestAt(along) + 0.045f + corniceDelta(s, along);
    };
    const auto shelfYAt = [&](float s, float t, float along) {
      return shelfHeight(crestAt(along), s, shelfOuterS(t), along, lipYAt(s, along));
    };
    /* (a) fractured ice shelf */
    {
      constexpr int kNS = 9;    /* s .25 .. shelfOuterS(t) */
      constexpr int kNT = 57;   /* t rows along the crest */
      Mesh shelf;
      shelf.pos.reserve((size_t)(kNT - 1) * (kNS - 1) * 6);
      shelf.nrm.reserve((size_t)(kNT - 1) * (kNS - 1) * 6);
      shelf.uv.reserve((size_t)(kNT - 1) * (kNS - 1) * 6);
      shelf.idx.reserve((size_t)(kNT - 1) * (kNS - 1) * 6);
      const auto corner = [&](int it, int is) -> Vec3 {
        const float t = 0.050f + 0.900f * (float)it / (float)(kNT - 1);
        const float along = t * kSegLen;
        const float s = kShelfS0 + (shelfOuterS(t) - kShelfS0) * (float)is / (float)(kNS - 1);
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        return {px, shelfYAt(s, t, along), pz};
      };
      for (int it = 0; it < kNT - 1; ++it) {
        for (int is = 0; is < kNS - 1; ++is) {
          const Vec3 a = corner(it, is), b = corner(it, is + 1);
          const Vec3 c = corner(it + 1, is), d = corner(it + 1, is + 1);
          appendFlatTri(shelf, a, c, b, Vec3{0.f, 0.f, 0.f}, true);
          appendFlatTri(shelf, b, c, d, Vec3{0.f, 0.f, 0.f}, true);
        }
      }
      appendMesh(extra, shelf);
    }

    /* (b) jagged ice teeth along the crest lip: 16 faceted shards */
    {
      Mesh teeth;
      constexpr int kTeeth = 16;
      for (int i = 0; i < kTeeth; ++i) {
        const float r0 = hash01(i, 3), r1 = hash01(i, 11), r2 = hash01(i, 19);
        const float r3 = hash01(i, 29), r4 = hash01(i, 37), r5 = hash01(i, 43);
        const float t = 0.14f + 0.76f * ((float)i + 0.5f) / (float)kTeeth +
                        (r0 - 0.5f) * 0.014f;
        const float along = t * kSegLen;
        const float s = 0.20f + 0.44f * r1;             /* 0.20 .. 0.64 */
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float hgt = 0.35f + 0.75f * r2;           /* 0.35 .. 1.10 m */
        const float w = 0.18f + 0.27f * r3;             /* 0.18 .. 0.45 m */
        const float d = 0.16f + 0.14f * r4;
        const float lean = 0.12f + 0.18f * r5;          /* downslope (+s) */
        const float skew = (hash01(i, 53) - 0.5f) * 0.26f;
        /* Near shards sit on the snow lip; outer shards rise from the
           fractured ice shelf so every tip clears the shelf silhouette. */
        const float baseY = (s <= 0.30f) ? lipYAt(s, along) : shelfYAt(s, t, along);
        appendShard(teeth, {px, baseY, pz}, uDir, vDir, w, d, hgt, lean, skew);
      }
      appendMesh(extra, teeth);
    }

    /* (c) 4 small overhang chunks with irregular angles along the lip */
    {
      Mesh chunks;
      const float ct[4] = {0.24f, 0.43f, 0.63f, 0.80f};
      const float cs[4] = {0.54f, 0.68f, 0.62f, 0.84f};
      for (int i = 0; i < 4; ++i) {
        const float along = ct[i] * kSegLen;
        const float s = cs[i];
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float r0 = hash01(i + 100, 7), r1 = hash01(i + 100, 17);
        const float baseY = shelfYAt(s, ct[i], along) - 0.08f;
        appendShard(chunks, {px, baseY, pz}, uDir, vDir,
                    0.28f + 0.20f * r0, 0.22f + 0.14f * r1,
                    0.24f + 0.22f * r1, 0.35f + 0.30f * r0,
                    (r0 - 0.5f) * 0.60f);
      }
      appendMesh(extra, chunks);
    }
    addItem(env, std::move(extra), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatIce, false);
  }
  return env;
}

} // namespace aa
