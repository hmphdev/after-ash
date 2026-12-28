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
constexpr int kMatIce = 23; /* World creates materials[23] (teal ice) */

/* Crest axis A(-10,-6) -> B(8,4) in XZ, shifted parallel so it passes
   through the origin. u = normalize(B-A) = (0.874157, 0.485643) in XZ;
   v = (u.z, -u.x): s > 0 points NE (rising rocky snow slope, upper-right
   on screen from the locked SE camera), s < 0 points SW (camera side:
   hanging faceted ice cliff + abyss, below the ledge on screen).
   A' = (-10.19,-5.66), B' = (7.81,4.34); |AB| = 20.5913 m.
   Camera (world.cpp locked az .48, el .50, dist 9.4) stands at
   u=+6.89, s=-4.55, y=+4.51 relative to the pair, looking back along
   -u: the crest projects upper-left -> lower-right, with s<0 (cliff +
   abyss) BELOW the diagonal and s>0 (rocky snow slope) above/right. */
constexpr float kAx = -10.19f, kAz = -5.66f;
constexpr float kBx = 7.81f,  kBz = 4.34f;
constexpr float kSegLen = 20.5913f;

/* v20 precipice stations in the (along, s) ridge frame:
   s in [-0.50, +0.10]  narrow flat walkable snow ledge (crestH; both
                        figures at s=-0.16/-0.27 sit exactly on it);
   s > +0.10            steep rocky snow slope rising ~6.5 m, with dark
                        crags and snow bands (upper-right frame);
   s < -0.50            sheer precipice: the snow sheet plunges out of
                        sight into the abyss and the mat-23 faceted ice
                        cliff hangs directly under the s=-0.50 snow lip. */
constexpr float kLipS = -0.50f;
constexpr float kInnerS = 0.10f;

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
const Vec2 kDirV{kDirU.y, -kDirU.x};

RidgeFrame ridgeFrame(float x, float z) {
  const float dx = x - kAx, dz = z - kAz;
  const float along = dx * kDirU.x + dz * kDirU.y;
  const float s = dx * kDirV.x + dz * kDirV.y;
  return {along / kSegLen, s};
}

uint32_t latticeHash(int ix, int iz, uint32_t seed) {
  uint32_t h = seed ^ ((uint32_t)ix * 374761393u) ^ ((uint32_t)iz * 668265263u);
  h = (h ^ (h >> 13)) * 1274126177u;
  h ^= h >> 16;
  return h;
}

float latticeVal(int ix, int iz, uint32_t seed) {
  return (float)(latticeHash(ix, iz, seed) & 0xFFFFu) / 65535.f;
}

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

/* Crest-safe value noise: sealed to 0 for |s| <= 1 m (covers both figure
   spots), tapered to full amplitude by |s| = 2.5 m, negative-only outside
   so no flank bump can rival the crest line. */
float noiseHeight(float x, float z, float s, const RidgeNoise& n) {
  const float as = std::fabs(s);
  if (as <= 1.f) return 0.f;
  const float w = smoothstep01((as - 1.f) / 1.5f);
  if (w <= 0.f) return 0.f;
  const float a = valueNoise(x, z, n.ox, n.oz, n.seed, 0.22f);
  const float b = valueNoise(x, z, n.ox2, n.oz2, n.seed ^ 0x9e3779b9u, 0.22f);
  const float c = valueNoise(x, z, n.ox3, n.oz3, n.seed ^ 0x85ebca6bu, 0.83f);
  float cap = 0.18f + 0.45f * (s > 0.f ? 6.5f * smoothstep01((s - kInnerS) / 2.8f)
                                       : 5.0f * smoothstep01((kLipS - s) / 0.9f));
  cap = std::min(0.85f, cap);
  if (s < 0.f) cap *= 0.45f;
  float v = clampf(0.55f * a + 0.30f * b + 0.07f * c, -cap, cap);
  if (v > 0.f) v = 0.f;
  return w * v;
}

/* Analytic (noiseless) surface height, shared by mesh and public helpers.
   On the precipice side (s < kLipS) the snow sheet drops sheer out of the
   camera's sight, so the lower frame is dark abyss + teal ice, never a
   bright foreground snow ramp. */
constexpr float kEndT = 0.76f; /* near end of the promontory (behind pair) */

float analyticHeight(float, float, const RidgeFrame& f) {
  const float crest = lerpf(0.8f, 2.6f, clampf(f.t, 0.f, 1.f));
  if (f.s > kInnerS)
    return crest + 6.5f * smoothstep01((f.s - kInnerS) / 2.8f);
  if (f.s < kLipS) {
    const float d = kLipS - f.s;
    return crest - 5.0f * smoothstep01(d / 0.85f)
                 - 34.0f * smoothstep01((d - 0.85f) / 1.4f);
  }
  return crest;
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

/* ---- deterministic edge / facet helpers (no Rng draws) ---- */

float corniceRoughS(float s, float along) {
  const float w = smoothstep01((kInnerS - s) / 0.30f);
  return w * 0.05f * std::sin(s * (2.f * kPi / 1.4f) +
                              along * (2.f * kPi / 7.0f) + 0.3f);
}
float corniceLipDelta(float along) {
  const float und = 0.16f * std::sin(along * (2.f * kPi / 3.5f) + 0.7f) +
                    0.06f * std::sin(along * (2.f * kPi / 1.6f) + 2.1f);
  const float sc = 0.5f + 0.5f * std::sin(along * (2.f * kPi / 2.6f) + 1.3f);
  return und - 0.14f * sc * sc;
}
float corniceDelta(float s, float along) {
  return corniceRoughS(s, along) +
         smoothstep01((kLipS + 0.40f - s) / 0.40f) * corniceLipDelta(along);
}
float hash01(int i, int k) {
  return (float)(latticeHash(i, k, 0x51a2c3d4u) & 0xFFFFu) / 65535.f;
}

/* Flat-shaded triangle with EXPLICIT CCW winding (no orientation heuristic). */
/* Vertices are passed BY VALUE: push_back may reallocate m.pos, so binding
   references to existing mesh vertices would dangle mid-function. */
void appendFixedTri(Mesh& m, Vec3 a, Vec3 b, Vec3 c) {
  Vec3 n = (b - a).cross(c - a);
  const float l = n.length();
  if (l < 1e-8f) return;
  n = n / l;
  const uint32_t base = (uint32_t)m.pos.size();
  m.pos.push_back(a); m.pos.push_back(b); m.pos.push_back(c);
  m.nrm.push_back(n); m.nrm.push_back(n); m.nrm.push_back(n);
  m.uv.push_back({0.f, 0.f}); m.uv.push_back({1.f, 0.f}); m.uv.push_back({0.5f, 1.f});
  m.idx.push_back(base); m.idx.push_back(base + 1u); m.idx.push_back(base + 2u);
}

/* Quad with normal (p10-p00) x (p01-p00); two CCW triangles, split on an
   alternating diagonal so adjacent quads read as broad angular facets. */
void addQuad(Mesh& m, Vec3 p00, Vec3 p10,
             Vec3 p11, Vec3 p01, bool flipDiag = false) {
  if (!flipDiag) {
    appendFixedTri(m, p00, p10, p11);
    appendFixedTri(m, p00, p11, p01);
  } else {
    appendFixedTri(m, p00, p10, p01);
    appendFixedTri(m, p10, p11, p01);
  }
}

/* Watertight faceted ice prism hanging DOWN from the snow lip: four
   polygonal rings (top buried under the cornice, mid levels broad and
   splayed toward the camera, bottom tucked in) plus pointed icicle teeth.
   Every face has explicit CCW outward winding around the solid (basis
   u x v = +Y), so each geometric edge is shared by exactly two triangles
   with opposite directed winding. Alternating facet diagonals give broad
   planar teal faces and internal crack seams. */
void appendIceColumn(Mesh& m, const Vec3& uDir, const Vec3& vDir,
                     float along0, float s0, float y0,
                     float len, float thick, float depth,
                     int seed, int nTeeth) {
  constexpr int kN = 3;   /* along-crest samples (broad planar facets) */
  constexpr int kM = 3;   /* thickness samples (j=0: camera face) */
  constexpr int kY = 3;   /* vertical rings (k=0 top .. k=2 bottom) */
  Vec3 P[kY][kN][kM];
  const float jitterA = (hash01(seed, 101) - 0.5f) * 0.28f;
  const float jitterS = (hash01(seed, 103) - 0.5f) * 0.16f;
  for (int i = 0; i < kN; ++i) {
    const float fa = (float)i / (float)(kN - 1);
    const float edgeJag = (i == 0 || i == kN - 1) ? 0.f
      : 0.28f * (hash01(seed + i * 7, 107) - 0.5f);
    const float a = along0 + (fa - 0.5f) * len + edgeJag + jitterA;
    for (int j = 0; j < kM; ++j) {
      const float fs = (float)j / (float)(kM - 1);
      const float s = std::min(kLipS + 0.06f,
                               s0 + (fs - 0.5f) * thick + jitterS);
      const float r = hash01(seed + i * 13 + j * 3, 109);
      const float rMid = hash01(seed + i * 17 + j * 5, 113);
      const float h[3] = {
        y0 - 0.10f - 0.22f * r,
        y0 - depth * (0.48f + 0.14f * r),
        y0 - depth * (0.86f + 0.18f * rMid)
      };
      /* Descend and splay toward -v (camera), so the broad angular faces
         tilt upward toward the elevated camera and catch moonlight. */
      const float ss[3] = {
        s,
        s - (0.70f - fs) * 0.38f - 0.18f * (r - 0.5f),
        s - (0.70f - fs) * 0.46f - 0.14f * (rMid - 0.5f)
      };
      const float aa[3] = {
        a,
        a + 0.28f * (r - 0.5f),
        a + 0.30f * (rMid - 0.5f)
      };
      for (int k = 0; k < kY; ++k)
        P[k][i][j] = {kAx + kDirU.x * aa[k] + kDirV.x * ss[k], h[k],
                      kAz + kDirU.y * aa[k] + kDirV.y * ss[k]};
    }
  }
  /* Top cap (+Y: u x v = +Y), bottom cap (-Y). */
  for (int i = 0; i < kN - 1; ++i) for (int j = 0; j < kM - 1; ++j) {
    addQuad(m, P[0][i][j], P[0][i + 1][j], P[0][i + 1][j + 1], P[0][i][j + 1]);
    addQuad(m, P[kY-1][i][j], P[kY-1][i][j + 1],
            P[kY-1][i + 1][j + 1], P[kY-1][i + 1][j]);
  }
  /* Camera-facing wall j=0 (-v: down x u = -v) and far wall j=kM-1 (+v). */
  for (int k = 0; k < kY - 1; ++k) for (int i = 0; i < kN - 1; ++i) {
    addQuad(m, P[k][i][0], P[k + 1][i][0], P[k + 1][i + 1][0], P[k][i + 1][0],
            ((i + k) & 1) != 0);
    addQuad(m, P[k][i][kM - 1], P[k][i + 1][kM - 1],
            P[k + 1][i + 1][kM - 1], P[k + 1][i][kM - 1]);
  }
  /* End walls i=0 (-u: v x down = -u) and i=kN-1 (+u). */
  for (int k = 0; k < kY - 1; ++k) for (int j = 0; j < kM - 1; ++j) {
    addQuad(m, P[k][0][j], P[k][0][j + 1], P[k + 1][0][j + 1], P[k + 1][0][j]);
    addQuad(m, P[k][kN - 1][j], P[k + 1][kN - 1][j],
            P[k + 1][kN - 1][j + 1], P[k][kN - 1][j + 1]);
  }

  /* Long icicle teeth hanging from the lower camera-facing lip. */
  for (int k = 0; k < nTeeth; ++k) {
    const float fi = 0.08f + 0.84f * ((float)k + 0.5f) / (float)nTeeth;
    const int i = std::min(kN - 2, (int)(fi * (kN - 1)));
    const float frac = fi * (kN - 1) - (float)i;
    Vec3 lip = P[kY-1][i][0] + (P[kY-1][i + 1][0] - P[kY-1][i][0]) * frac;
    const float r0 = hash01(seed + k * 17, 131), r1 = hash01(seed + k * 17, 137);
    const float h = 0.60f + 1.25f * r0 * r0;
    const float w = 0.18f + 0.24f * r1;
    const Vec3 apex = lip + Vec3{0.f, -h, 0.f}
                    + uDir * (0.12f * (r0 - 0.5f)) + vDir * (-0.10f - 0.18f * r1);
    Vec3 ring[3];
    ring[0] = lip - uDir * (w * 0.5f);
    ring[1] = lip + uDir * (w * 0.5f);
    ring[2] = lip - vDir * (w * 0.65f) + Vec3{0.f, -0.12f, 0.f};
    appendFixedTri(m, ring[0], ring[2], ring[1]);
    appendFixedTri(m, ring[0], ring[1], apex);
    appendFixedTri(m, ring[1], ring[2], apex);
    appendFixedTri(m, ring[2], ring[0], apex);
  }
}

/* Flat-shaded triangle appended to a Mesh; `upOnly` forces +Y winding,
   otherwise `outwardRef` is a point INSIDE the solid and the normal is
   oriented away from it. */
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

/* A closed faceted ice shard (used for overhang chunks); watertight CCW. */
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
  noise.ox3 = rng.range(-40.f, 40.f);
  noise.oz3 = rng.range(-40.f, 40.f);

  /* ---- slope grid: x[-18,18], z[-16,12] step 0.5 (73x57 verts) ---- */
  constexpr float kMinX = -18.f, kStepX = 0.5f;
  constexpr float kMinZ = -16.f, kStepZ = 28.f / 56.f;
  constexpr int kNX = 73, kNZ = 57;
  const auto gridX = [&](int i) { return kMinX + (float)i * kStepX; };
  const auto gridZ = [&](int j) { return kMinZ + (float)j * kStepZ; };
  {
    std::vector<float> h((size_t)kNX * kNZ);
    for (int j = 0; j < kNZ; ++j)
      for (int i = 0; i < kNX; ++i)
        h[(size_t)j * kNX + i] = surfaceHeight(gridX(i), gridZ(j), noise);
    Mesh slope;
    slope.pos.reserve((size_t)kNX * kNZ);
    slope.nrm.reserve((size_t)kNX * kNZ);
    slope.uv.reserve((size_t)kNX * kNZ);
    for (int j = 0; j < kNZ; ++j)
      for (int i = 0; i < kNX; ++i) {
        const float x = gridX(i), z = gridZ(j), y = h[(size_t)j * kNX + i];
        const float hL = h[(size_t)j * kNX + std::max(0, i - 1)];
        const float hR = h[(size_t)j * kNX + std::min(kNX - 1, i + 1)];
        const float hD = h[(size_t)std::max(0, j - 1) * kNX + i];
        const float hU = h[(size_t)std::min(kNZ - 1, j + 1) * kNX + i];
        Vec3 n{-(hR - hL) / ((std::min(kNX - 1, i + 1) - std::max(0, i - 1)) * kStepX),
               1.f,
               -(hU - hD) / ((std::min(kNZ - 1, j + 1) - std::max(0, j - 1)) * kStepZ)};
        n = n.normalized();
        slope.pos.push_back({x, y, z});
        slope.nrm.push_back(n);
        slope.uv.push_back({x / 3.f, z / 3.f});
      }
    slope.idx.reserve((size_t)(kNX - 1) * (kNZ - 1) * 6);
    for (int j = 0; j < kNZ - 1; ++j)
      for (int i = 0; i < kNX - 1; ++i) {
        /* The snow sheet covers ONLY the walkable ledge + rising slope:
           past kEndT the promontory breaks off, and for s < kLipS the
           faceted mat-23 ice cliff is the entire precipice face. This
           keeps bright snow out of the lower abyss band. */
        const float cx = 0.25f * (gridX(i) + gridX(i + 1) + gridX(i) + gridX(i + 1));
        const float cz = 0.25f * (gridZ(j) + gridZ(j) + gridZ(j + 1) + gridZ(j + 1));
        const RidgeFrame cf = ridgeFrame(cx, cz);
        if (cf.t > kEndT + 0.005f || cf.s < kLipS - 0.02f) continue;
        const uint32_t a = (uint32_t)(j * kNX + i);
        const uint32_t b = a + 1u;
        const uint32_t c = a + (uint32_t)kNX;
        const uint32_t d = c + 1u;
        slope.idx.push_back(a); slope.idx.push_back(c); slope.idx.push_back(b);
        slope.idx.push_back(b); slope.idx.push_back(c); slope.idx.push_back(d);
      }
    addItem(env, std::move(slope), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatSnow, false);
  }

  /* ---- cornice: narrow bright snow ledge along the full crest (mat 4) ---- */
  {
    constexpr int kNS = 7;
    constexpr int kNT = 65;
    constexpr float kOff = 0.045f;
    Mesh lip;
    lip.pos.reserve((size_t)kNS * kNT);
    lip.nrm.reserve((size_t)kNS * kNT);
    lip.uv.reserve((size_t)kNS * kNT);
    const float eps = 0.25f;
    for (int it = 0; it < kNT; ++it) {
      const float t = -0.03f + (kEndT + 0.03f) * (float)it / (float)(kNT - 1);
      const float along = t * kSegLen;
      for (int is = 0; is < kNS; ++is) {
        const float s = kLipS + (kInnerS - kLipS) * (float)is / (float)(kNS - 1);
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float h0 = ridgeCrestHeightAt(px, pz);
        const float hx1 = ridgeCrestHeightAt(px + eps, pz);
        const float hx0 = ridgeCrestHeightAt(px - eps, pz);
        const float hz1 = ridgeCrestHeightAt(px, pz + eps);
        const float hz0 = ridgeCrestHeightAt(px, pz - eps);
        Vec3 n{-(hx1 - hx0) / (2.f * eps), 1.f, -(hz1 - hz0) / (2.f * eps)};
        const float l = n.length();
        n = l > 1e-9f ? n / l : Vec3{0.f, 1.f, 0.f};
        const float d = corniceDelta(s, along);
        lip.pos.push_back({px + n.x * kOff, h0 + n.y * kOff + d, pz + n.z * kOff});
        lip.nrm.push_back(n);
        lip.uv.push_back({along / 3.f, s / 1.f});
      }
    }
    lip.idx.reserve((size_t)(kNT - 1) * (kNS - 1) * 6);
    for (int it = 0; it < kNT - 1; ++it)
      for (int is = 0; is < kNS - 1; ++is) {
        const uint32_t a = (uint32_t)(it * kNS + is);
        const uint32_t b = a + 1u;
        const uint32_t c = a + (uint32_t)kNS;
        const uint32_t d = c + 1u;
        lip.idx.push_back(a); lip.idx.push_back(c); lip.idx.push_back(b);
        lip.idx.push_back(b); lip.idx.push_back(c); lip.idx.push_back(d);
      }
    addItem(env, std::move(lip), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatSnow, false);
  }

  /* ---- ice apron: continuous flat-faceted teal curtain under the lip ---
     Covers the full crest length so no bright snow shows between columns.
     Normal faces -v (camera) and +Y, catching moon + ice sheen. */
  {
    constexpr int kNT = 65;
    constexpr int kNH = 5;
    Mesh apron;
    apron.pos.reserve((size_t)kNT * kNH);
    apron.nrm.reserve((size_t)kNT * kNH);
    apron.uv.reserve((size_t)kNT * kNH);
    for (int it = 0; it < kNT; ++it) {
      const float t = -0.03f + (kEndT + 0.03f) * (float)it / (float)(kNT - 1);
      const float along = t * kSegLen;
      const float y0 = lerpf(0.8f, 2.6f, clampf(t, 0.f, 1.f)) + 0.045f
                     + corniceDelta(kLipS, along);
      const float jag = 0.45f * (hash01(it, 211) - 0.5f);
      for (int ih = 0; ih < kNH; ++ih) {
        const float fh = (float)ih / (float)(kNH - 1);
        const float s = kLipS + 0.02f - (1.05f + jag) * fh;
        const float y = y0 - (3.7f + 0.6f * jag) * fh
                      - 0.16f * std::sin(along * 2.1f + fh * 3.7f) * fh;
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        apron.pos.push_back({px, y, pz});
        apron.nrm.push_back({-kDirV.x * 0.9f, 0.44f, -kDirV.y * 0.9f});
        apron.uv.push_back({along / 2.5f, fh * 2.f});
      }
    }
    for (int it = 0; it < kNT - 1; ++it)
      for (int ih = 0; ih < kNH - 1; ++ih) {
        const uint32_t a = (uint32_t)(it * kNH + ih);
        const uint32_t b = a + 1u;
        const uint32_t c = a + (uint32_t)kNH;
        const uint32_t d = c + 1u;
        /* (top,bottom) x (along) => +Y -v, toward camera. */
        addQuad(apron, apron.pos[a], apron.pos[b], apron.pos[d], apron.pos[c],
                ((it + ih) & 1) != 0);
      }
    addItem(env, std::move(apron), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatIce, false);
  }

  /* ---- ice slabs: broad planar fins embedded in the cliff face ------
     Same 14 rng slots/order as v11-v12; centres sit BELOW the snow lip. */
  {
    std::vector<Mesh> parts;
    parts.reserve(16);
    constexpr int kSlabs = 14;
    for (int i = 0; i < kSlabs; ++i) {
      const float t = 0.04f + (kEndT - 0.08f) * ((float)i / (float)(kSlabs - 1)) +
                      rng.range(-0.013f, 0.013f);
      const float s = rng.range(-1.75f, -1.30f);
      const float along = t * kSegLen;
      const float px = kAx + kDirU.x * along + kDirV.x * s;
      const float pz = kAz + kDirU.y * along + kDirV.y * s;
      /* Seat slabs on the hanging cliff (NOT on the plunged snow sheet). */
      const float py = lerpf(0.8f, 2.6f, clampf(t, 0.f, 1.f))
                     + 0.045f + corniceDelta(kLipS, along) - 1.65f;
      const float yaw = std::atan2(-kDirU.y, kDirU.x) + rng.range(-0.22f, 0.22f);
      const float tilt = rng.range(0.30f, 0.75f);
      const float w = rng.range(0.75f, 1.15f);
      const float hgt = rng.range(1.2f, 1.8f);
      const float th = 0.18f;
      const Vec3 eul{tilt, yaw, rng.range(-0.08f, 0.08f)};
      const Mat4 m = Mat4::fromTRS({0.f, 0.f, 0.f}, eul, {1.f, 1.f, 1.f});
      Vec3 centre{px, py, pz};
      /* Keep every corner at s <= -0.42 so the walking ledge is clear. */
      {
        const Vec3 ex = m.transformPoint({1.f, 0.f, 0.f});
        const Vec3 ey = m.transformPoint({0.f, 1.f, 0.f});
        const Vec3 ez = m.transformPoint({0.f, 0.f, 1.f});
        float maxS = -1e9f;
        for (int ix = -1; ix <= 1; ix += 2)
          for (int iy = -1; iy <= 1; iy += 2)
            for (int iz = -1; iz <= 1; iz += 2) {
              const Vec3 q = centre + ex * (ix * w * 0.5f) + ey * (iy * hgt * 0.5f) +
                             ez * (iz * th * 0.5f);
              maxS = std::max(maxS, (q.x - kAx) * kDirV.x + (q.z - kAz) * kDirV.y);
            }
        if (maxS > -0.42f) {
          const float d = maxS + 0.42f;
          centre.x -= kDirV.x * d;
          centre.z -= kDirV.y * d;
        }
      }
      parts.push_back(transformed(makeBox(w, hgt, th), centre, eul, {1.f, 1.f, 1.f}));
    }
    addItem(env, merged(parts), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatIce, false);
  }

  /* ---- rocks near the crest (mat 3, colliders r*1.05) -------------
     First 5 rock rng slots/positions/colliders are byte-identical to v12. */
  {
    struct RockDef { float tx, tz, r, yaw; };
    const RockDef defs[] = {
        {0.35f, -3.2f, 0.75f, 0.7f},
        {0.85f, -2.4f, 0.9f,  2.1f},
        {0.30f,  2.0f, 0.55f, 4.0f},
        {0.68f, -3.4f, 0.6f,  1.2f},
        {0.15f, -4.5f, 0.5f,  5.3f},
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
      const float baseY = surfaceHeight(sp.x, sp.z, noise) - 3.f;
      std::vector<Mesh> parts;
      parts.push_back(transformed(makeBox(sp.w, sp.h, sp.w * 0.8f),
                                  {0.f, sp.h * 0.5f, 0.f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}));
      parts.push_back(transformed(makeCone(sp.w * 0.45f, sp.h * 0.35f, 6),
                                  {0.f, sp.h + sp.h * 0.17f, 0.f}, {0.f, 0.f, 0.f}, {1.f, 1.f, 1.f}));
      addItem(env, merged(parts), {sp.x, baseY, sp.z}, {0.f, sp.yaw, 0.f},
              {1.f, 1.f, 1.f}, kMatStoneDark, false);
    }
  }

  /* ---- v20: thick faceted teal ice cliff hanging under the ledge ----
     ONE mat-23 DrawItem (item 11); zero Rng draws, so figure seating and
     all 5 colliders are invariant. All geometry sits at s <= -0.38:
       (a) 14 broad angular planar ice columns spanning the entire crest
           (t -.02..1.02, depth 4.4..5.8 m) with alternating diagonals,
           internal crack seams and 3-5 icicle teeth each;
       (b) 26 long downward icicle teeth along the snow lip;
       (c) 5 overhang chunks near the lip. */
  {
    Mesh extra;
    const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
    const Vec3 vDir{kDirV.x, 0.f, kDirV.y};
    const auto crestAt = [&](float along) {
      return lerpf(0.8f, 2.6f, clampf(along / kSegLen, 0.f, 1.f));
    };
    const auto lipYAt = [&](float s, float along) {
      return crestAt(along) + 0.045f + corniceDelta(s, along);
    };
    /* (a) 14 broad faceted hanging ice columns across the visible crest */
    {
      Mesh cliff;
      constexpr int kCols = 9;
      for (int i = 0; i < kCols; ++i) {
        const float r0 = hash01(i, 3), r1 = hash01(i, 11), r2 = hash01(i, 19);
        const float r3 = hash01(i, 29);
        const float t = -0.02f + (kEndT + 0.02f) * ((float)i + 0.5f) / (float)kCols;
        const float along = t * kSegLen;
        const float s = -0.92f - 0.22f * r1;
        const float y0 = lipYAt(kLipS, along) - 0.10f;
        const float len = kSegLen * (1.24f / (float)kCols) * (1.00f + 0.16f * r0);
        const float thick = 1.10f + 0.45f * r2;
        const float depth = 3.2f + 1.0f * r3;
        const int nTeeth = 3 + (i % 3);
        appendIceColumn(cliff, uDir, vDir, along, s, y0,
                        len, thick, depth, i * 11 + 7, nTeeth);
      }
      appendMesh(extra, cliff);
    }

    /* (b) long downward icicle teeth along the snow lip */
    {
      Mesh teeth;
      constexpr int kTeeth = 26;
      for (int i = 0; i < kTeeth; ++i) {
        const float r0 = hash01(i, 3), r1 = hash01(i, 11), r2 = hash01(i, 19);
        const float r3 = hash01(i, 29), r4 = hash01(i, 37), r5 = hash01(i, 43);
        const float t = -0.01f + (kEndT + 0.01f) * ((float)i + 0.5f) / (float)kTeeth +
                        (r0 - 0.5f) * 0.010f;
        const float along = t * kSegLen;
        const float s = kLipS - 0.06f - 0.20f * r1;
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float hgt = 0.70f + 1.45f * r2;
        const float w = 0.16f + 0.22f * r3;
        const float d = 0.18f + 0.18f * r4;
        const float lean = -(0.10f + 0.22f * r5);
        const float skew = (hash01(i, 53) - 0.5f) * 0.24f;
        const float baseY = lipYAt(s, along) - 0.08f;
        const Vec3 apex = {px + vDir.x * (hgt * lean) + uDir.x * (hgt * skew),
                           baseY - hgt,
                           pz + vDir.y * (hgt * lean) + uDir.y * (hgt * skew)};
        Vec3 ring[3];
        ring[0] = {px - uDir.x * (w * 0.5f), baseY, pz - uDir.y * (w * 0.5f)};
        ring[1] = {px + uDir.x * (w * 0.5f), baseY, pz + uDir.y * (w * 0.5f)};
        ring[2] = {px - vDir.x * (d * 0.6f), baseY - 0.12f,
                   pz - vDir.y * (d * 0.6f)};
        appendFixedTri(teeth, ring[0], ring[2], ring[1]);
        appendFixedTri(teeth, ring[0], ring[1], apex);
        appendFixedTri(teeth, ring[1], ring[2], apex);
        appendFixedTri(teeth, ring[2], ring[0], apex);
      }
      /* Three ragged icicle fangs at the broken near end of the cliff */
      for (int i = 0; i < 3; ++i) {
        const float along = (kEndT + 0.028f - 0.012f * (float)i) * kSegLen;
        const float s = -0.90f - 0.28f * (float)i;
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float baseY = lipYAt(kLipS, along) - 0.20f - 0.15f * (float)i;
        const float hgt = 2.8f + 0.7f * hash01(i + 300, 7);
        const float w = 0.35f + 0.18f * hash01(i + 300, 13);
        const Vec3 apex{px + uDir.x * (0.25f * (hash01(i + 300, 19) - 0.5f))
                        + vDir.x * (-0.25f), baseY - hgt,
                        pz + uDir.y * (0.25f * (hash01(i + 300, 19) - 0.5f))
                        + vDir.y * (-0.25f)};
        Vec3 ring[3];
        ring[0] = {px - uDir.x * (w * 0.5f), baseY, pz - uDir.y * (w * 0.5f)};
        ring[1] = {px + uDir.x * (w * 0.5f), baseY, pz + uDir.y * (w * 0.5f)};
        ring[2] = {px - vDir.x * (w * 0.7f), baseY - 0.18f,
                   pz - vDir.y * (w * 0.7f)};
        appendFixedTri(teeth, ring[0], ring[2], ring[1]);
        appendFixedTri(teeth, ring[0], ring[1], apex);
        appendFixedTri(teeth, ring[1], ring[2], apex);
        appendFixedTri(teeth, ring[2], ring[0], apex);
      }
      appendMesh(extra, teeth);
    }

    /* (c) 5 small overhang chunks with irregular angles along the lip */
    {
      Mesh chunks;
      const float ct[5] = {0.10f, 0.26f, 0.42f, 0.58f, 0.74f};
      const float cs[5] = {-0.64f, -0.74f, -0.68f, -0.80f, -0.70f};
      for (int i = 0; i < 5; ++i) {
        const float along = ct[i] * kSegLen;
        const float s = cs[i];
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float r0 = hash01(i + 100, 7), r1 = hash01(i + 100, 17);
        const float baseY = lipYAt(kLipS, along) - 0.28f;
        appendShard(chunks, {px, baseY, pz}, uDir, vDir,
                    0.28f + 0.22f * r0, 0.22f + 0.16f * r1,
                    0.30f + 0.26f * r1, -(0.35f + 0.30f * r0),
                    (r0 - 0.5f) * 0.55f);
      }
      /* Jagged broken near end of the ice promontory (hides the flat cut) */
      for (int i = 0; i < 3; ++i) {
        const float t = kEndT - 0.025f + 0.020f * (float)i;
        const float along = t * kSegLen;
        const float s = -0.95f - 0.28f * hash01(i + 200, 5);
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float r0 = hash01(i + 200, 7), r1 = hash01(i + 200, 17);
        const float baseY = lipYAt(kLipS, along) - (1.0f + 0.8f * r0);
        appendShard(chunks, {px, baseY, pz}, uDir, vDir,
                    0.36f + 0.24f * r0, 0.28f + 0.20f * r1,
                    0.90f + 0.80f * r1, -(0.30f + 0.35f * r0),
                    (r1 - 0.5f) * 0.50f);
      }
      appendMesh(extra, chunks);
    }
    addItem(env, std::move(extra), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatIce, false);
  }

  /* ---- dark navy abyss floor (mat 2, fogged) ----------------------
     Broad broken dark-stone floor ~16 m below the ledge; fills the lower
     band with fogged navy rather than near-black empty sky or bright snow. */
  {
    Mesh abyss;
    constexpr int kNX = 25, kNZ = 25;
    abyss.pos.reserve((size_t)kNX * kNZ);
    abyss.nrm.reserve((size_t)kNX * kNZ);
    abyss.uv.reserve((size_t)kNX * kNZ);
    for (int j = 0; j < kNZ; ++j) {
      const float z = -48.f + 96.f * (float)j / (float)(kNZ - 1);
      for (int i = 0; i < kNX; ++i) {
        const float x = -48.f + 96.f * (float)i / (float)(kNZ - 1);
        const float y = -16.f + 1.4f * (hash01(i, j + 71) - 0.5f);
        abyss.pos.push_back({x, y, z});
        abyss.nrm.push_back({0.f, 1.f, 0.f});
        abyss.uv.push_back({x / 6.f, z / 6.f});
      }
    }
    abyss.idx.reserve((size_t)(kNX - 1) * (kNZ - 1) * 6);
    for (int j = 0; j < kNZ - 1; ++j)
      for (int i = 0; i < kNX - 1; ++i) {
        const uint32_t a = (uint32_t)(j * kNX + i);
        const uint32_t b = a + 1u;
        const uint32_t c = a + (uint32_t)kNX;
        const uint32_t d = c + 1u;
        abyss.idx.push_back(a); abyss.idx.push_back(c); abyss.idx.push_back(b);
        abyss.idx.push_back(b); abyss.idx.push_back(c); abyss.idx.push_back(d);
      }
    addItem(env, std::move(abyss), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatStoneDark, false);
  }

  /* ---- rocky wall + crags on the rising upper-right slope (mat 3) ---
     Drawn AFTER every original stream so noise/figures/colliders are
     byte-identical; one dedicated mat-3 DrawItem (item 13) with identity
     TRS and no colliders. Offset stays <= 0.32 m so snow caps at +0.58 m
     sit cleanly above with no poke-through. */
  {
    Mesh rockSlope;
    {
      Mesh wall;
      constexpr int kNT = 33, kNS = 9;
      const auto corner = [&](int it, int is) -> Vec3 {
        /* Rock wall continues past the promontory end to cover the cut
           edge of the rising snow slope at frame-right. */
        const float t = -0.03f + 0.93f * (float)it / (float)(kNT - 1);
        const float along = t * kSegLen;
        const float s = 0.12f + (5.0f - 0.12f) * (float)is / (float)(kNS - 1);
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float h = surfaceHeight(px, pz, noise)
                      + 0.10f + 0.22f * hash01(it, is + 31);
        return {px, h, pz};
      };
      for (int it = 0; it < kNT - 1; ++it)
        for (int is = 0; is < kNS - 1; ++is) {
          const Vec3 p0 = corner(it, is), p1 = corner(it, is + 1);
          const Vec3 p2 = corner(it + 1, is), p3 = corner(it + 1, is + 1);
          appendFixedTri(wall, p0, p2, p1);
          appendFixedTri(wall, p1, p2, p3);
        }
      appendMesh(rockSlope, wall);
    }
    /* Broken rocky crags on the rising slope (no colliders) */
    struct Crag { float tx, tz, r, yaw; };
    const Crag crags[] = {
        {0.14f, 1.9f, 0.85f, 3.1f},
        {0.34f, 2.6f, 1.10f, 1.4f},
        {0.54f, 1.8f, 0.95f, 4.7f},
        {0.74f, 2.3f, 1.20f, 2.6f},
        {0.90f, 1.6f, 0.80f, 1.9f},
        {0.28f, 1.5f, 0.70f, 5.1f},
        {0.48f, 3.3f, 1.35f, 0.9f},
        {0.22f, 3.8f, 1.10f, 2.2f},
        {0.66f, 3.1f, 1.20f, 0.5f},
        {0.84f, 2.0f, 0.90f, 4.1f},
    };
    for (const Crag& c : crags) {
      const float along = c.tx * kSegLen;
      const float px = kAx + kDirU.x * along + kDirV.x * c.tz;
      const float pz = kAz + kDirU.y * along + kDirV.y * c.tz;
      const float py = surfaceHeight(px, pz, noise);
      const float yaw = c.yaw + rng.range(0.f, kPi);
      Mesh crag = transformed(makeRock(c.r, rng),
                              {px, py + c.r * 0.10f, pz}, {0.f, yaw, 0.f},
                              {1.f, 1.f, 1.f});
      appendMesh(rockSlope, crag);
    }
    addItem(env, std::move(rockSlope), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatRock, false);
  }

  /* ---- snow bands on the rocky upper-right slope (mat 4) -----------
     Clean continuous snow drifts sitting >= 0.15 m above the dark rock
     wall; gives p5's snow-dusted dark rocky slope. */
  {
    Mesh caps;
    struct Cap { float t0, t1, s0, s1; };
    const Cap bands[] = {
        {-0.02f, kEndT, 0.12f, 0.42f},
        { 0.02f, kEndT - 0.02f, 1.85f, 2.30f},
        { 0.08f, kEndT - 0.04f, 3.45f, 3.85f},
    };
    for (const Cap& b : bands) {
      constexpr int kNA = 29, kNS = 4;
      const uint32_t base = (uint32_t)caps.pos.size();
      for (int ia = 0; ia < kNA; ++ia) {
        const float t = b.t0 + (b.t1 - b.t0) * (float)ia / (float)(kNA - 1);
        const float along = t * kSegLen;
        for (int is = 0; is < kNS; ++is) {
          const float ss = b.s0 + (b.s1 - b.s0) * (float)is / (float)(kNS - 1);
          const float px = kAx + kDirU.x * along + kDirV.x * ss;
          const float pz = kAz + kDirU.y * along + kDirV.y * ss;
          const float h = surfaceHeight(px, pz, noise) + 0.58f
                        + 0.10f * std::sin(along * 1.7f + ss * 2.3f);
          caps.pos.push_back({px, h, pz});
          caps.nrm.push_back({0.f, 1.f, 0.f});
          caps.uv.push_back({px / 3.f, pz / 3.f});
        }
      }
      for (int ia = 0; ia < kNA - 1; ++ia)
        for (int is = 0; is < kNS - 1; ++is) {
          const uint32_t a = base + (uint32_t)(ia * kNS + is);
          const uint32_t bb = a + 1u;
          const uint32_t c = a + (uint32_t)kNS;
          const uint32_t d = c + 1u;
          caps.idx.push_back(a); caps.idx.push_back(c); caps.idx.push_back(bb);
          caps.idx.push_back(bb); caps.idx.push_back(c); caps.idx.push_back(d);
        }
    }
    addItem(env, std::move(caps), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatSnow, false);
  }
  return env;
}

} // namespace aa
