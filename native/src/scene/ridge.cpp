#include "scene/ridge.hpp"
#include "game/look.hpp"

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

/* w15-ridge-geo: continuous, curved precipice instead of a blunt tabletop
   promontory. Stations in the (along, s) ridge frame (all shifted by the
   long-wavelength lateral bend crestBend(along)):
   s in [lipSAt, innerSAt]  ~0.93 m walkable snow corridor (crestH);
   s up to sMaxAt           wind-carved snow shoulder with sastrugi;
   s > sMaxAt               connected dark mat-3 mountain wall with a
                            continuous 0..1 feathered snow coverage field;
   s < lipSAt               deep (9 m) faceted mat-23 ice cliff + dark rock
                            buttresses + clustered icicle curtains.
   Ridge t spans [-1.5, +2.5] (82 m) so both ends exit frame / dissolve into
   fog rather than ending in a blunt cut. */
constexpr float kLipS = look::ridgeLip;
constexpr float kInnerS = 0.48f;
constexpr float kSlopeStartS = 0.48f;
constexpr float kFarT = -1.50f;
constexpr float kEndT = 2.50f;
/* Figures stand at along ~= 12.4 m (t ~= 0.60); curvature is sealed there so
   hero/companion seating, headlamp aim and colliders stay exact. */
constexpr float kAnchorAlong = 12.4f;

float smoothstep01(float x) {
  const float c = clampf(x, 0.f, 1.f);
  return c * c * (3.f - 2.f * c);
}

float crestCurveW(float along) {
  return smoothstep01((std::fabs(along - kAnchorAlong) - 3.0f) / 10.0f);
}
/* Lateral centreline wander (+/- ~0.7 m over 20-40 m) and vertical crest
   arch (+/- ~1.0 m over 20-40 m), both zero around the figures. */
float crestBend(float along) {
  return crestCurveW(along) *
         (0.55f * std::sin(along * (2.f * kPi / 34.f) + 0.5f) +
          0.28f * std::sin(along * (2.f * kPi / 19.f) - 1.2f));
}
float crestArch(float along) {
  return crestCurveW(along) *
         (0.95f * std::sin(along * (2.f * kPi / 36.f) + 0.35f) +
          0.25f * std::sin(along * (2.f * kPi / 21.f) - 0.8f));
}
float lipSAt(float along)   { return kLipS + crestBend(along); }
float innerSAt(float along) { return kInnerS + crestBend(along); }
/* Smoothly varying ledge/shoulder width (no blunt uniform strip). */
float sMaxAt(float along) {
  return innerSAt(along) + 0.20f
       + 0.08f * std::sin(along * (2.f * kPi / 11.5f) + 0.7f)
       + 0.04f * std::sin(along * (2.f * kPi / 4.9f) - 0.5f);
}
float crestHeightAt(float along) {
  return lerpf(0.8f, 2.6f, clampf(along / kSegLen, 0.f, 1.f)) + crestArch(along);
}

/* Eight dark mat-3 rock buttresses interleaved with faceted mat-23 ice
   columns along the extended cliff (p5/p7 alternating ice/rock faces). */
struct Buttress { float t, width; };
constexpr Buttress kButtresses[] = {
    {-1.22f, 2.5f}, {-0.80f, 2.4f}, {-0.34f, 2.5f}, {0.145f, 2.5f},
    { 0.320f, 2.6f}, { 0.495f, 2.5f}, { 0.670f, 2.35f}, { 1.02f, 2.6f},
    { 1.42f, 2.5f}, { 1.88f, 2.4f}, { 2.28f, 2.5f},
};
constexpr int kButtressCount = (int)(sizeof(kButtresses) / sizeof(kButtresses[0]));
bool inButtress(float along) {
  for (int i = 0; i < kButtressCount; ++i) {
    const Buttress& b = kButtresses[i];
    if (std::fabs(along - b.t * kSegLen) < b.width * 0.5f - 0.10f) return true;
  }
  return false;
}

struct RidgeFrame { float t, s; };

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
Vec3 ridgePoint(float along, float s, float y) {
  return {kAx + kDirU.x * along + kDirV.x * s, y,
          kAz + kDirU.y * along + kDirV.y * s};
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
  float cap = 0.18f + 0.45f * (s > 0.f ? 6.5f * smoothstep01((s - kSlopeStartS) / 2.8f)
                                       : 5.0f * smoothstep01((kLipS - s) / 0.9f));
  cap = std::min(0.85f, cap);
  if (s < 0.f) cap *= 0.45f;
  float v = clampf(0.55f * a + 0.30f * b + 0.07f * c, -cap, cap);
  if (v > 0.f) v = 0.f;
  return w * v;
}

/* Analytic (noiseless) surface height, shared by mesh and public helpers.
   Wind-carved sastrugi live on the snow shoulder (outside the figure
   corridor), so ridgeSurfaceHeightAt() stays exact for walking/collision. */
float analyticHeight(float, float, const RidgeFrame& f) {
  const float along = f.t * kSegLen;
  const float crest = crestHeightAt(along);
  const float lip = lipSAt(along), inner = innerSAt(along);
  if (f.s > inner) {
    const float sa = smoothstep01((f.s - inner) / 0.22f);
    const float sastrugi = 0.028f * std::sin(along * 2.15f + f.s * 1.75f)
                         + 0.014f * std::sin(along * 4.3f - f.s * 3.1f);
    return crest + 6.5f * smoothstep01((f.s - inner) / 3.2f) + sa * sastrugi;
  }
  if (f.s < lip) {
    const float d = lip - f.s;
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
  const float w = smoothstep01((innerSAt(along) - s) / 0.30f);
  return w * 0.025f * std::sin(s * (2.f * kPi / 1.8f) +
                               along * (2.f * kPi / 9.0f) + 0.3f);
}
float corniceLipDelta(float along) {
  const float und = 0.12f * std::sin(along * (2.f * kPi / 5.5f) + 0.7f) +
                    0.04f * std::sin(along * (2.f * kPi / 2.4f) + 2.1f);
  const float sc = 0.5f + 0.5f * std::sin(along * (2.f * kPi / 4.2f) + 1.3f);
  return std::max(-0.02f, und - 0.08f * sc * sc + 0.04f);
}
float corniceDelta(float s, float along) {
  return corniceRoughS(s, along) +
         smoothstep01((lipSAt(along) + 0.42f - s) / 0.42f) * corniceLipDelta(along);
}
/* Single shared snow-lip height: the cornice lip edge and the ice apron
   top edge evaluate this exact function, so they meet continuously with a
   2 cm overlap instead of a dark gap/seam. */
float lipYAt(float along) {
  return crestHeightAt(along) + 0.045f + corniceDelta(lipSAt(along), along);
}
/* Shared offset of the connected layered dark mountain wall above the
   analytic slope: buried under the snow edge, then rising smoothly into rock. */
float wallRiseAt(float along, float s) {
  const float edge = sMaxAt(along);
  const float w = smoothstep01((s - (edge - 0.02f)) / 0.35f);
  const float g = smoothstep01((s - (edge + 0.10f)) / 0.55f);
  return -0.24f + 0.68f * w
       + g * 0.16f * smoothstep01(
           (std::sin(along * 0.48f + s * 0.52f) + 0.35f) / 1.35f);
}
/* Broad, softly feathered rock terraces up the mountain wall (no sharp
   sawtooth ridges); snow settles on the gentler benches. */
float terraceStep(float along, float s) {
  const float ph = 0.30f * std::sin(along * 0.28f + 0.4f)
                 + 0.14f * std::sin(along * 0.67f - 0.9f);
  const float ss = s - crestBend(along);
  return 0.42f * smoothstep01((ss - (1.05f + ph)) / 0.70f)
       + 0.55f * smoothstep01((ss - (1.85f - 0.7f * ph)) / 0.80f)
       + 0.60f * smoothstep01((ss - (2.85f + 0.6f * ph)) / 0.90f)
       + 0.65f * smoothstep01((ss - (3.95f - 0.5f * ph)) / 1.00f);
}
/* Base mountain-wall surface shared by the mat-3 rock wall and the mat-4
   snow shelves, so every snow drift is seated on the rock (never floating). */
float wallBaseY(float px, float pz, float along, float s, const RidgeNoise& n) {
  return surfaceHeight(px, pz, n) + wallRiseAt(along, s) + terraceStep(along, s);
}
float hash01(int i, int k) {
  return (float)(latticeHash(i, k, 0x51a2c3d4u) & 0xFFFFu) / 65535.f;
}

/* Flat-shaded triangle with EXPLICIT CCW winding (no orientation heuristic). */
/* Vertices are passed BY VALUE: push_back may reallocate m.pos, so binding
   references to existing mesh vertices would dangle mid-function. */
/* Same CCW triangle, but with an explicit shading normal (used to give the
   mat-3 mountain strata and mat-4 wind drifts 2-3 distinct moon-facing facet
   tones without changing winding or breaking watertightness). */
void appendFixedTri(Mesh& m, Vec3 a, Vec3 b, Vec3 c, Vec3 n) {
  const float l = n.length();
  if (l < 1e-8f) return;
  n = n / l;
  const uint32_t base = (uint32_t)m.pos.size();
  m.pos.push_back(a); m.pos.push_back(b); m.pos.push_back(c);
  m.nrm.push_back(n); m.nrm.push_back(n); m.nrm.push_back(n);
  m.uv.push_back({0.f, 0.f}); m.uv.push_back({1.f, 0.f}); m.uv.push_back({0.5f, 1.f});
  m.idx.push_back(base); m.idx.push_back(base + 1u); m.idx.push_back(base + 2u);
}
void appendFixedTri(Mesh& m, Vec3 a, Vec3 b, Vec3 c) {
  Vec3 n = (b - a).cross(c - a);
  const float l = n.length();
  if (l < 1e-8f) return;
  appendFixedTri(m, a, b, c, n / l);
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

/* Per-facet tone variation: nudge a flat normal slightly along (u,v,up) by a
   deterministic hash so adjoining polygonal ice/rock planes catch different
   amounts of moonlight without changing winding or watertightness. */
Vec3 facetTone(const Vec3& ng, const Vec3& uDir, const Vec3& vDir,
               int a, int b, int c, float amp) {
  const float r1 = hash01(a * 31 + b * 17 + c * 7, 419) - 0.5f;
  const float r2 = hash01(a * 13 + b * 23 + c * 11, 421) - 0.5f;
  return (ng + uDir * (amp * r1) + vDir * (amp * r2)
            + Vec3{0.f, amp * 0.55f * (r1 + r2), 0.f}).normalized();
}
void addQuadToned(Mesh& m, Vec3 p00, Vec3 p10, Vec3 p11, Vec3 p01,
                  bool flipDiag, const Vec3& uDir, const Vec3& vDir,
                  int a, int b, int c, float amp) {
  if (!flipDiag) {
    Vec3 n0 = (p10 - p00).cross(p11 - p00);
    Vec3 n1 = (p11 - p00).cross(p01 - p00);
    if (n0.length() > 1e-8f) appendFixedTri(m, p00, p10, p11, facetTone(n0.normalized(), uDir, vDir, a, b, c, amp));
    if (n1.length() > 1e-8f) appendFixedTri(m, p00, p11, p01, facetTone(n1.normalized(), uDir, vDir, a, b, c + 1, amp));
  } else {
    Vec3 n0 = (p10 - p00).cross(p01 - p00);
    Vec3 n1 = (p10 - p01).cross(p11 - p01);
    if (n0.length() > 1e-8f) appendFixedTri(m, p00, p10, p01, facetTone(n0.normalized(), uDir, vDir, a, b, c, amp));
    if (n1.length() > 1e-8f) appendFixedTri(m, p10, p11, p01, facetTone(n1.normalized(), uDir, vDir, a, b, c + 1, amp));
  }
}
/* Thin moon-catching hairline along a polygonal facet diagonal (p7 ice cracks).
   Offset 1.8 cm toward the camera so it never z-fights with the facet. */
void appendCrackLine(Mesh& m, const Vec3& a, const Vec3& b,
                     const Vec3& uDir, const Vec3& vDir, float width) {
  const Vec3 off = vDir * -0.018f;
  const Vec3 p0 = a + off - uDir * (width * 0.5f);
  const Vec3 p1 = a + off + uDir * (width * 0.5f);
  const Vec3 q0 = b + off - uDir * (width * 0.5f);
  const Vec3 q1 = b + off + uDir * (width * 0.5f);
  const Vec3 n = (-vDir + Vec3{0.f, 0.65f, 0.f} + uDir * 0.35f).normalized();
  appendFixedTri(m, p0, q0, q1, n);
  appendFixedTri(m, p0, q1, p1, n);
}

/* Watertight faceted ice prism hanging DOWN from the snow lip: 5 polygonal
   rings / 4x4 lateral facets (deep cliff, p7), per-facet tone variation and
   hairline crack seams plus pointed icicle teeth. Every face has explicit CCW
   outward winding around the solid (basis u x v = +Y). */
void appendIceColumn(Mesh& m, const Vec3& uDir, const Vec3& vDir,
                     float along0, float s0, float y0,
                     float len, float thick, float depth,
                     int seed, int nTeeth) {
  constexpr int kN = 4;   /* along-crest samples */
  constexpr int kM = 4;   /* thickness samples (j=0: camera face) */
  constexpr int kY = 5;   /* vertical rings (k=0 top .. kY-1 bottom) */
  Vec3 P[kY][kN][kM];
  const float jitterA = (hash01(seed, 101) - 0.5f) * 0.14f;
  const float jitterS = (hash01(seed, 103) - 0.5f) * 0.08f;
  for (int i = 0; i < kN; ++i) {
    const float fa = (float)i / (float)(kN - 1);
    const float edgeJag = (i == 0 || i == kN - 1) ? 0.f
      : 0.10f * (hash01(seed + i * 7, 107) - 0.5f);
    const float a = along0 + (fa - 0.5f) * len + edgeJag + jitterA;
    for (int j = 0; j < kM; ++j) {
      const float fs = (float)j / (float)(kM - 1);
      const float s = std::min(lipSAt(a) + 0.04f,
                               s0 + (fs - 0.5f) * thick + jitterS);
      const float r = hash01(seed + i * 13 + j * 3, 109);
      const float rMid = hash01(seed + i * 17 + j * 5, 113);
      for (int k = 0; k < kY; ++k) {
        const float fk = (float)k / (float)(kY - 1);
        const float rk = hash01(seed + i * 19 + j * 7 + k * 11, 127);
        const float h = y0 - 0.10f - depth * fk
                        - 0.20f * fk * (rk - 0.5f);
        /* Descend and splay toward -v (camera), so the broad angular faces
           tilt upward toward the elevated camera and catch moonlight. */
        const float ss = s - (0.80f - fs) * (0.35f + 0.85f * fk)
                           - 0.08f * fk * (r - 0.5f);
        const float aa = a + 0.10f * fk * (rMid - 0.5f);
        P[k][i][j] = {kAx + kDirU.x * aa + kDirV.x * ss, h,
                      kAz + kDirU.y * aa + kDirV.y * ss};
      }
    }
  }
  /* Top cap (+Y: u x v = +Y), bottom cap (-Y). */
  for (int i = 0; i < kN - 1; ++i) for (int j = 0; j < kM - 1; ++j) {
    addQuadToned(m, P[0][i][j], P[0][i + 1][j], P[0][i + 1][j + 1], P[0][i][j + 1],
                 false, uDir, vDir, seed + i, j, 0, 0.10f);
    addQuadToned(m, P[kY-1][i][j], P[kY-1][i][j + 1],
                 P[kY-1][i + 1][j + 1], P[kY-1][i + 1][j],
                 false, uDir, vDir, seed + i, j, 9, 0.10f);
  }
  /* Camera-facing wall j=0 (-v: down x u = -v) and far wall j=kM-1 (+v). */
  for (int k = 0; k < kY - 1; ++k) for (int i = 0; i < kN - 1; ++i) {
    addQuadToned(m, P[k][i][0], P[k + 1][i][0], P[k + 1][i + 1][0], P[k][i + 1][0],
                 ((i + k) & 1) != 0, uDir, vDir, seed + i, k, 1, 0.42f);
    addQuadToned(m, P[k][i][kM - 1], P[k][i + 1][kM - 1],
                 P[k + 1][i + 1][kM - 1], P[k + 1][i][kM - 1],
                 false, uDir, vDir, seed + i, k, 2, 0.30f);
    /* Crack seam on roughly half of the broad front facets. */
    if (hash01(seed + i * 7 + k * 13, 433) > 0.48f)
      appendCrackLine(m, P[k][i][0], P[k + 1][i + 1][0], uDir, vDir, 0.022f);
  }
  /* End walls i=0 (-u: v x down = -u) and i=kN-1 (+u). */
  for (int k = 0; k < kY - 1; ++k) for (int j = 0; j < kM - 1; ++j) {
    addQuadToned(m, P[k][0][j], P[k][0][j + 1], P[k + 1][0][j + 1], P[k + 1][0][j],
                 false, uDir, vDir, seed + j, k, 3, 0.32f);
    addQuadToned(m, P[k][kN - 1][j], P[k + 1][kN - 1][j],
                 P[k + 1][kN - 1][j + 1], P[k][kN - 1][j + 1],
                 false, uDir, vDir, seed + j, k, 4, 0.32f);
  }

  /* Long icicle teeth hanging from the lower camera-facing lip. */
  for (int k = 0; k < nTeeth; ++k) {
    const float fi = 0.08f + 0.84f * ((float)k + 0.5f) / (float)nTeeth;
    const int i = std::min(kN - 2, (int)(fi * (kN - 1)));
    const float frac = fi * (kN - 1) - (float)i;
    Vec3 lip = P[kY-1][i][0] + (P[kY-1][i + 1][0] - P[kY-1][i][0]) * frac;
    const float r0 = hash01(seed + k * 17, 131), r1 = hash01(seed + k * 17, 137);
    const float h = 0.85f + 1.95f * r0 * r0;
    const float w = 0.16f + 0.22f * r1;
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

/* Watertight CCW faceted dark-rock buttress that REPLACES a section of the
   teal ice apron/cliff. Its top edge uses the exact shared lip height and
   tucks under the snow overhang; it descends with the apron's splay while
   jutting slightly toward -v, so angular mat-3 rock faces interrupt the
   saturated teal slab with no floating caps or dark seams (p5/p7 split). */
void appendRockButtress(Mesh& m, const Vec3& uDir, const Vec3& vDir,
                        float along0, float s0, float y0,
                        float len, float thick, float depth, int seed) {
  constexpr int kN = 4, kM = 3, kY = 6;
  Vec3 P[kY][kN][kM];
  for (int i = 0; i < kN; ++i) {
    const float fa = (float)i / (float)(kN - 1);
    const float edgeJag = (i == 0 || i == kN - 1) ? 0.f
      : 0.16f * (hash01(seed + i * 7, 107) - 0.5f);
    const float a = along0 + (fa - 0.5f) * len + edgeJag;
    for (int j = 0; j < kM; ++j) {
      /* fs=0: camera-facing rock front; fs=1: rear edge tucked under lip. */
      const float fs = (float)j / (float)(kM - 1);
      const float sTop = s0 + thick * fs + crestBend(a);
      const float sBot = sTop - (0.85f + 0.35f * fs);
      const float yTop = y0 - 0.52f * (1.f - fs);
      for (int k = 0; k < kY; ++k) {
        const float fk = (float)k / (float)(kY - 1);
        const float r = hash01(seed + i * 13 + j * 3 + k * 17, 109);
        const float s = sTop + (sBot - sTop) * fk
                        - (k > 0 ? 0.26f * fk * (1.f - fs) * (0.4f + r) : 0.f);
        const float aa = a + (k > 0 ? 0.11f * fk * (r - 0.5f) : 0.f);
        const float h = yTop - depth * fk
                        - 0.14f * std::sin(along0 * 1.1f + fk * 3.7f) * fk
                        - 0.10f * fk * r;
        P[k][i][j] = {kAx + kDirU.x * aa + kDirV.x * s, h,
                      kAz + kDirU.y * aa + kDirV.y * s};
      }
    }
  }
  for (int i = 0; i < kN - 1; ++i) for (int j = 0; j < kM - 1; ++j) {
    addQuadToned(m, P[0][i][j], P[0][i + 1][j], P[0][i + 1][j + 1], P[0][i][j + 1],
                 false, uDir, vDir, seed + i, j, 0, 0.14f);
    addQuadToned(m, P[kY-1][i][j], P[kY-1][i][j + 1],
                 P[kY-1][i + 1][j + 1], P[kY-1][i + 1][j],
                 false, uDir, vDir, seed + i, j, 9, 0.14f);
  }
  for (int k = 0; k < kY - 1; ++k) for (int i = 0; i < kN - 1; ++i) {
    addQuadToned(m, P[k][i][0], P[k + 1][i][0], P[k + 1][i + 1][0], P[k][i + 1][0],
                 ((i + k) & 1) != 0, uDir, vDir, seed + i, k, 1, 0.28f);
    addQuadToned(m, P[k][i][kM - 1], P[k][i + 1][kM - 1],
                 P[k + 1][i + 1][kM - 1], P[k + 1][i][kM - 1],
                 false, uDir, vDir, seed + i, k, 2, 0.22f);
  }
  for (int k = 0; k < kY - 1; ++k) for (int j = 0; j < kM - 1; ++j) {
    addQuadToned(m, P[k][0][j], P[k][0][j + 1], P[k + 1][0][j + 1], P[k + 1][0][j],
                 false, uDir, vDir, seed + j, k, 3, 0.22f);
    addQuadToned(m, P[k][kN - 1][j], P[k + 1][kN - 1][j],
                 P[k + 1][kN - 1][j + 1], P[k][kN - 1][j + 1],
                 false, uDir, vDir, seed + j, k, 4, 0.22f);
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

/* Shared (t,s) vertex grid for the connected mat-3 mountain wall AND its
   mat-4 feathered snow coverage. Both items evaluate the EXACT same
   wallVertex() so snow can never be buried under a coarser rock triangulation
   nor float above it. Grid spans the extended ridge (t -1.35..2.35). */
constexpr float kWallT0 = -1.35f, kWallT1 = 2.35f;
constexpr int kWallNT = 149, kWallNS = 31;
constexpr int kWallCT = kWallNT - 1, kWallCS = kWallNS - 1;
constexpr float kWallSSpan = 6.20f;

Vec3 wallVertex(int it, int is, const RidgeNoise& noise) {
  const float t = kWallT0 + (kWallT1 - kWallT0) * (float)it / (float)(kWallNT - 1);
  const float along = t * kSegLen;
  const float s = sMaxAt(along) - 0.24f
                + kWallSSpan * (float)is / (float)(kWallNS - 1);
  /* Small in-plane jitter (<=0.25 cell) keeps polygonal rock facets without
     the giant bright sawtooth wall; shared by rock and snow, zero at seam. */
  const float jw = smoothstep01(((float)is - 1.5f) / 3.0f);
  const float dt = (kWallT1 - kWallT0) * kSegLen / (float)(kWallNT - 1);
  const float ds = kWallSSpan / (float)(kWallNS - 1);
  const float alongJ = along + (hash01(it + 17, is + 41) - 0.5f) * 0.46f * dt * jw;
  const float sJ = s + (hash01(it + 53, is + 23) - 0.5f) * 0.46f * ds * jw;
  const float px = kAx + kDirU.x * alongJ + kDirV.x * sJ;
  const float pz = kAz + kDirU.y * alongJ + kDirV.y * sJ;
  float h = wallBaseY(px, pz, alongJ, sJ, noise);
  h += (hash01(it, is + 31) - 0.5f) * 0.04f * jw;
  return {px, h, pz};
}

/* Continuous 0..1 feathered snow coverage field on the wall grid (12-20%
   coverage, >=2-cell soft transition, no binary 0/1 mask, no sawtooth). */
struct SnowRibbon {
  float it0, it1;       /* along-crest span in grid cells */
  float is0, is1;       /* up-slope centre at the two ends (diagonal contour) */
  float halfW;          /* half-width in cells */
  float waveAmp, waveCycle, wavePhase;
};
constexpr SnowRibbon kRibbons[3] = {
  {  6.f, 142.f, 2.5f,  6.5f, 1.70f, 1.20f, 1.35f, 0.40f},
  { 22.f, 136.f, 9.0f, 13.5f, 1.55f, 1.00f, 1.10f, 2.10f},
  { 50.f, 145.f,15.5f, 19.5f, 1.40f, 0.90f, 1.25f, 4.05f},
};
struct SnowOutcrop { float cit, cis, rt, rs, shear; };
constexpr SnowOutcrop kOutcrops[6] = {
  { 28.f,  7.5f, 16.f, 3.2f,  0.40f},
  { 58.f, 11.0f, 15.f, 3.0f, -0.35f},
  { 88.f,  8.0f, 14.f, 2.8f,  0.30f},
  {108.f, 15.5f, 16.f, 3.2f, -0.40f},
  {122.f,  6.5f, 13.f, 2.6f,  0.45f},
  { 42.f, 16.0f, 14.f, 3.0f,  0.35f},
};
constexpr float kSnowFeather = 2.5f; /* cells (~0.5 m) of soft blend */

float ribbonField(const SnowRibbon& r, float it, float is) {
  const float u = (it - r.it0) / (r.it1 - r.it0);
  if (u < -0.05f || u > 1.05f) return -1e3f;
  const float taper = smoothstep01(u / 0.14f) * smoothstep01((1.f - u) / 0.18f);
  const float centre = lerpf(r.is0, r.is1, u)
                     + r.waveAmp * std::sin(u * r.waveCycle * 2.f * kPi + r.wavePhase)
                     + 0.45f * std::sin(u * 5.3f + r.wavePhase * 1.7f);
  const float w = r.halfW * (0.25f + 0.75f * taper);
  return (w - std::fabs(is - centre)
          + 0.30f * std::sin(it * 0.31f + r.wavePhase)) / kSnowFeather;
}

float snowCoverageAt(int it, int is) {
  const float fi = (float)it, fs = (float)is;
  const float shoulderHi = 4.3f + 1.1f * std::sin(fi * 0.055f + 0.4f)
                                + 0.5f * std::sin(fi * 0.125f - 1.0f);
  float field = fs < 0.4f ? -1.f : (shoulderHi - fs) / kSnowFeather;
  for (const SnowRibbon& r : kRibbons)
    field = std::max(field, ribbonField(r, fi, fs));
  for (const SnowOutcrop& o : kOutcrops) {
    const float di = (fi - o.cit) / o.rt;
    const float dj = (fs - o.cis) / o.rs;
    const float u = di + o.shear * dj;
    const float shape = 0.85f * std::fabs(u) + 0.95f * std::fabs(dj)
                      + 0.25f * std::fabs(u - dj);
    field -= 1.25f * smoothstep01((1.0f - shape) / 0.35f);
  }
  const float env = smoothstep01((fi - 3.f) / 5.f)
                  * smoothstep01(((float)kWallCT - 3.f - fi) / 5.f)
                  * smoothstep01(((float)kWallCS - 4.f - fs) / 4.f);
  return smoothstep01(field) * env;
}

/* Low-frequency smoothed rock strata normal: uBias 0.10..0.85, lift
   0.10..0.55 (was 2.80/1.45 with 4x3 hash blocks -> bright zigzag wall).
   Snow coverage blends the rock normal smoothly toward driftNormal. */
Vec3 strataNormal(const Vec3& ng, int it, int is) {
  const float bandF = 0.5f + 0.5f * std::sin(
      is * 0.34f + it * 0.055f + 0.60f * std::sin(it * 0.045f - 0.6f));
  const float b = smoothstep01(bandF);
  const float lowFade = smoothstep01(((float)is - 3.f) / 8.f);
  const float jitter = 0.06f * (hash01(it, is + 211) - 0.5f);
  const float uBias = (0.10f + (1.00f - 0.10f) * b) * lowFade + jitter;
  const float lift  = (0.10f + (0.65f - 0.10f) * b) * lowFade;
  const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
  return (ng + uDir * uBias + Vec3{0.f, lift, 0.f}).normalized();
}

/* Wind-swept snow facet normal: upward + gentle moonward tilt, softly blended
   with the rock strata normal by continuous coverage (no hard white edge). */
Vec3 driftNormal(const Vec3& ng, int it, int is) {
  const float tone = 0.5f + 0.5f * std::sin(
      is * 0.28f + it * 0.065f + 0.6f * std::sin(it * 0.05f + 1.4f));
  const float f = hash01(it * 3 + 17, is * 5 + 29) - 0.5f;
  const float g = hash01(it + 71, is + 43) - 0.5f;
  const float uBias = -0.10f + 0.42f * tone;
  const float yBias =  0.42f + 0.18f * tone;
  const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
  const Vec3 vDir{kDirV.x, 0.f, kDirV.y};
  return (Vec3{0.f, yBias, 0.f} + ng * 0.45f
          + uDir * (uBias + 0.08f * f)
          + vDir * (0.08f * g)).normalized();
}
Vec3 wallShadeNormal(const Vec3& ng, int it, int is, float cov) {
  return (strataNormal(ng, it, is) * (1.f - cov) +
          driftNormal(ng, it, is) * cov).normalized();
}
/* Snow material has much higher albedo than rock, so to get a genuinely
   continuous rock->snow feather the snow layer's shading normal starts turned
   away from the moon at low coverage (matching dark rock) and tilts moonward
   as coverage climbs through the >=2-cell transition. */
Vec3 snowCoverNormal(const Vec3& ng, int it, int is, float cov) {
  const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
  const Vec3 dark = (ng - uDir * 0.58f - Vec3{0.f, 0.42f, 0.f}).normalized();
  const Vec3 bright = driftNormal(ng, it, is);
  const float k = smoothstep01((cov - 0.05f) / 0.80f);
  return (dark * (1.f - k) + bright * k).normalized();
}

} /* namespace */

float ridgeCrestHeightAt(float x, float z) {
  const RidgeFrame f = ridgeFrame(x, z);
  return crestHeightAt(f.t * kSegLen);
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

  /* ---- ridge-frame snow sheet: narrow curved walkable ledge + shoulder --
     Continuous t span [-1.5, 2.5] so both ends exit frame / dissolve into
     fog; sastrugi undulations on the shoulder; all CCW +Y, no Rng draws. */
  {
    constexpr int kNT = 145, kNS = 9;
    Mesh slope;
    slope.pos.reserve((size_t)kNT * kNS);
    slope.nrm.reserve((size_t)kNT * kNS);
    slope.uv.reserve((size_t)kNT * kNS);
    const float eps = 0.10f;
    for (int it = 0; it < kNT; ++it) {
      const float t = kFarT + (kEndT + 0.005f - kFarT) * (float)it / (float)(kNT - 1);
      const float along = t * kSegLen;
      const float endFade = smoothstep01((t - kFarT) / 0.22f)
                          * smoothstep01((kEndT - t) / 0.22f);
      const float lip = lipSAt(along);
      const float sMax = lip + (sMaxAt(along) - lip) * (0.35f + 0.65f * endFade);
      for (int is = 0; is < kNS; ++is) {
        const float s = lip + (sMax - lip) * (float)is / (float)(kNS - 1);
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float y = surfaceHeight(px, pz, noise);
        const float hx1 = surfaceHeight(px + eps, pz, noise);
        const float hx0 = surfaceHeight(px - eps, pz, noise);
        const float hz1 = surfaceHeight(px, pz + eps, noise);
        const float hz0 = surfaceHeight(px, pz - eps, noise);
        Vec3 n{-(hx1 - hx0) / (2.f * eps), 1.f, -(hz1 - hz0) / (2.f * eps)};
        n = n.normalized();
        slope.pos.push_back({px, y, pz});
        slope.nrm.push_back(n);
        slope.uv.push_back({along / 3.f, s / 1.f});
      }
    }
    slope.idx.reserve((size_t)(kNT - 1) * (kNS - 1) * 6);
    for (int it = 0; it < kNT - 1; ++it)
      for (int is = 0; is < kNS - 1; ++is) {
        const uint32_t a = (uint32_t)(it * kNS + is);
        const uint32_t b = a + 1u;
        const uint32_t c = a + (uint32_t)kNS;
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
    constexpr int kNT = 145;
    constexpr float kOff = 0.045f;
    Mesh lip;
    lip.pos.reserve((size_t)kNS * kNT);
    lip.nrm.reserve((size_t)kNS * kNT);
    lip.uv.reserve((size_t)kNS * kNT);
    const float eps = 0.25f;
    for (int it = 0; it < kNT; ++it) {
      const float t = kFarT + (kEndT - kFarT) * (float)it / (float)(kNT - 1);
      const float along = t * kSegLen;
      const float lipS = lipSAt(along), innerS = innerSAt(along);
      for (int is = 0; is < kNS; ++is) {
        const float s = lipS + (innerS - lipS) * (float)is / (float)(kNS - 1);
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

  /* ---- ice apron: deep (9 m) polygonal faceted teal cliff under the lip --
     8 facet rings with flat-shaded per-facet tone variation and crack seams;
     segmented around kButtresses so dark rock faces interrupt the teal.
     Top edge shares the exact cornice lip height with a 2 cm overlap. */
  {
    constexpr int kNT = 145, kNH = 8;
    Mesh apron;
    const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
    const Vec3 vDir{kDirV.x, 0.f, kDirV.y};
    std::vector<Vec3> P((size_t)kNT * kNH);
    for (int it = 0; it < kNT; ++it) {
      const float t = kFarT + (kEndT - kFarT) * (float)it / (float)(kNT - 1);
      const float along = t * kSegLen;
      const float y0 = lipYAt(along) - 0.02f;
      const float jag = 0.55f * std::sin(along * 0.62f + 0.8f)
                      + 0.28f * std::sin(along * 1.45f - 0.5f);
      for (int ih = 0; ih < kNH; ++ih) {
        const float fh = (float)ih / (float)(kNH - 1);
        const float r = hash01(it + ih * 13, 211) - 0.5f;
        const float s = lipSAt(along) + 0.04f
                      - (2.75f + 0.35f * jag + 0.22f * r) * fh;
        const float y = y0 - (8.9f + 0.9f * jag) * fh
                      - 0.22f * std::sin(along * 0.85f + fh * 3.7f) * fh;
        P[(size_t)it * kNH + ih] = {
          kAx + kDirU.x * along + kDirV.x * s, y,
          kAz + kDirU.y * along + kDirV.y * s};
      }
    }
    for (int it = 0; it < kNT - 1; ++it) {
      const float midAlong = (kFarT + (kEndT - kFarT) *
          ((float)it + 0.5f) / (float)(kNT - 1)) * kSegLen;
      if (inButtress(midAlong)) continue;
      for (int ih = 0; ih < kNH - 1; ++ih) {
        const Vec3 p00 = P[(size_t)it * kNH + ih];
        const Vec3 p01 = P[(size_t)it * kNH + ih + 1];
        const Vec3 p10 = P[(size_t)(it + 1) * kNH + ih];
        const Vec3 p11 = P[(size_t)(it + 1) * kNH + ih + 1];
        /* (top,bottom) x (along) => +Y -v, toward camera. */
        const bool flip = ((it + ih) & 1) != 0;
        addQuadToned(apron, p00, p01, p11, p10, flip, uDir, vDir,
                     it, ih, 7, 0.44f);
        if (hash01(it * 7 + ih * 13, 439) > 0.72f)
          appendCrackLine(apron, flip ? p00 : p01, flip ? p11 : p10,
                          uDir, vDir, 0.026f);
      }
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
      const float t = kFarT + 0.25f + (kEndT - kFarT - 0.50f) *
                      ((float)i / (float)(kSlabs - 1)) + rng.range(-0.013f, 0.013f);
      const float s = rng.range(-3.10f, -2.20f);
      const float along = t * kSegLen;
      const float px = kAx + kDirU.x * along + kDirV.x * s;
      const float pz = kAz + kDirU.y * along + kDirV.y * s;
      /* Seat slabs on the deep hanging cliff (NOT on the plunged snow sheet). */
      const float py = lipYAt(along) - 3.4f;
      const float yaw = std::atan2(-kDirU.y, kDirU.x) + rng.range(-0.22f, 0.22f);
      const float tilt = rng.range(0.30f, 0.75f);
      const float w = rng.range(0.85f, 1.35f);
      const float hgt = rng.range(1.8f, 2.8f);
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
        const float safeS = lipSAt(along) - 0.42f;
        if (maxS > safeS) {
          const float d = maxS - safeS;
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

  /* ---- layered distant world depth (items 9 & 10, mat 2, no shadow) --
     4 receding ridge/plateau bands at ~30/60/110/180 m across the abyss plus
     faint broken-arch/pier silhouettes; each tier steps lighter toward
     fogColor through Beer-Lambert fog + moon-facing facets. Deterministic
     hash01-only geometry (zero main Rng draws), no lore/text. */
  {
    auto appendBand = [](Mesh& out, float sBase, float sWave, float yCrest,
                         float yAmp, float a0, float a1, int nSeg, int bandId) {
      const Vec3 ud{kDirU.x, 0.f, kDirU.y};
      const Vec3 vd{kDirV.x, 0.f, kDirV.y};
      const float footY = yCrest - 34.f;
      Vec3 prevTop, prevBot;
      for (int i = 0; i <= nSeg; ++i) {
        const float u = (float)i / (float)nSeg;
        const float along = lerpf(a0, a1, u);
        const float s = sBase + sWave * std::sin(along * 0.045f + bandId * 1.3f)
                             + 0.35f * sWave * std::sin(along * 0.115f - bandId);
        /* Mesas: broad flat tops with steeper broken shoulders. */
        const float raw = 0.60f * std::sin(along * 0.040f + bandId * 0.9f)
                        + 0.28f * std::sin(along * 0.095f - bandId * 1.1f)
                        + 0.12f * std::sin(along * 0.21f + bandId);
        const float crest = yCrest + yAmp * (0.65f * raw + 0.35f * smoothstep01((raw + 0.6f) / 1.2f));
        const Vec3 top = ridgePoint(along, s, crest);
        const Vec3 bot = ridgePoint(along, s, footY - 6.f * std::sin(along * 0.07f + bandId));
        if (i > 0) {
          const float tone = (hash01(i + bandId * 71, 911) - 0.5f) * 0.22f;
          const Vec3 faceN = (Vec3{0.f, 0.80f + 0.04f * bandId, 0.f}
                              + ud * (0.36f + tone) - vd * 0.20f).normalized();
          /* CCW facing -v (the abyss/camera side); mat 2 is single-sided. */
          appendFixedTri(out, prevTop, bot, top, faceN);
          appendFixedTri(out, prevTop, prevBot, bot, faceN);
        }
        prevTop = top; prevBot = bot;
      }
    };
    auto appendPierGroup = [](Mesh& out, float along, float s, float baseY,
                              float scale, int seed) {
      const Vec3 p = ridgePoint(along, s, baseY);
      const float yaw = std::atan2(-kDirU.y, kDirU.x);
      const float h1 = (1.7f + 1.3f * hash01(seed, 701)) * scale;
      const float h2 = (1.2f + 1.4f * hash01(seed, 709)) * scale;
      const float w = (0.42f + 0.24f * hash01(seed, 719)) * scale;
      const float span = (1.5f + 1.2f * hash01(seed, 727)) * scale;
      /* Two broken piers + a short surviving lintel fragment (open arch). */
      appendMesh(out, transformed(makeBox(w, h1, w),
          p + Vec3{kDirU.x * -span * 0.5f, h1 * 0.5f, kDirU.y * -span * 0.5f},
          {0.f, yaw, 0.f}, {1.f, 1.f, 1.f}));
      appendMesh(out, transformed(makeBox(w, h2, w),
          p + Vec3{kDirU.x * span * 0.5f, h2 * 0.5f, kDirU.y * span * 0.5f},
          {0.f, yaw, 0.f}, {1.f, 1.f, 1.f}));
      if (hash01(seed, 733) > 0.3f)
        appendMesh(out, transformed(makeBox(span * 0.95f, w * 0.9f, w),
            p + Vec3{0.f, h1 - w * 0.35f, 0.f}, {0.f, yaw, 0.f}, {1.f, 1.f, 1.f}));
    };
    /* Item 9: near/mid canyon shelves and broken piers (~30 m and ~60 m). */
    {
      Mesh nearBands;
      appendBand(nearBands, -5.2f, 1.5f,  -9.0f, 3.0f, -24.f, 36.f, 64, 0);
      appendBand(nearBands, -10.5f, 2.8f, -7.5f, 4.0f, -30.f, 48.f, 70, 5);
      appendBand(nearBands, -22.0f, 4.5f, -12.5f, 5.2f, -38.f, 62.f, 76, 1);
      /* Faint broken-arch/pier silhouettes on the two near shelf tiers. */
      const float pT[4] = {-9.0f, -2.0f, 8.0f, 19.0f};
      const float pS[4] = {-4.6f, -5.2f, -4.5f, -5.0f};
      for (int i = 0; i < 4; ++i)
        appendPierGroup(nearBands, pT[i], pS[i], -11.8f,
                        0.85f + 0.45f * hash01(i + 41, 743), i * 17 + 3);
      const float qT[3] = {-14.f, 4.f, 24.f};
      for (int i = 0; i < 3; ++i)
        appendPierGroup(nearBands, qT[i], -18.0f, -14.0f,
                        1.25f + 0.55f * hash01(i + 61, 751), i * 23 + 53);
      addItem(env, std::move(nearBands), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
              {1.f, 1.f, 1.f}, kMatStoneDark, false);
    }
    /* Item 10: far receding plateau bands (~110 m and ~180 m) + a snow-side
       background ridge so the world continues beyond the near mountain wall. */
    {
      Mesh farBands;
      appendBand(farBands, -48.0f, 9.0f, -9.0f, 8.0f, -70.f, 105.f, 80, 2);
      appendBand(farBands, -96.0f, 16.0f, -4.0f, 11.0f, -120.f, 165.f, 90, 3);
      appendBand(farBands,  14.0f, 3.5f, 13.0f, 5.5f, -36.f, 62.f, 64, 4);
      appendPierGroup(farBands, 12.f, -48.0f, -9.5f, 2.3f, 91);
      addItem(env, std::move(farBands), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
              {1.f, 1.f, 1.f}, kMatStoneDark, false);
    }
  }

  /* ---- deep faceted teal ice cliff hanging under the ledge -----------
     ONE mat-23 DrawItem (item 11); zero Rng draws, so figure seating and
     all 5 colliders are invariant. All geometry sits at s <= lipSAt - 0.04:
       (a) polygonal 5x4x5 ice columns interleaved with the rock buttresses;
       (b) clustered 0.6-3 m icicle curtains (not uniform teeth);
       (c) scattered overhang ice chunks along the full ledge length. */
  {
    Mesh extra;
    const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
    const Vec3 vDir{kDirV.x, 0.f, kDirV.y};
    /* (a) faceted hanging ice columns between consecutive rock buttresses */
    {
      Mesh cliff;
      for (int i = 0; i < kButtressCount - 1; ++i) {
        const float r1 = hash01(i, 11), r2 = hash01(i, 19);
        const float r3 = hash01(i, 29);
        const float t = 0.5f * (kButtresses[i].t + kButtresses[i + 1].t);
        const float along = t * kSegLen;
        const float gap = (kButtresses[i + 1].t - kButtresses[i].t) * kSegLen;
        const float s = lipSAt(along) - 1.30f - 0.22f * r1;
        const float y0 = lipYAt(along) - 0.10f;
        const float len = clampf(gap - 0.5f * (kButtresses[i].width +
                             kButtresses[i + 1].width) + 0.55f, 1.8f, 4.2f);
        const float thick = 1.45f + 0.45f * r2;
        const float depth = 7.6f + 1.8f * r3;
        const int nTeeth = 3 + (i % 3);
        appendIceColumn(cliff, uDir, vDir, along, s, y0,
                        len, thick, depth, i * 11 + 7, nTeeth);
      }
      appendMesh(extra, cliff);
    }

    /* (b) clustered icicle curtains: dense short teeth + occasional long fangs */
    {
      Mesh teeth;
      constexpr int kClusters = 11;
      int gi = 0;
      for (int c = 0; c < kClusters; ++c) {
        const float tc = kFarT + 0.16f + (kEndT - kFarT - 0.32f) *
                         ((float)c + 0.35f + 0.3f * hash01(c, 601)) / (float)kClusters;
        const float span = (1.0f + 1.6f * hash01(c, 607)) / kSegLen;
        const int n = 7 + (int)(7.f * hash01(c, 613));
        for (int k = 0; k < n; ++k, ++gi) {
          const float r0 = hash01(gi, 3), r1 = hash01(gi, 11), r2 = hash01(gi, 19);
          const float r3 = hash01(gi, 29), r4 = hash01(gi, 37), r5 = hash01(gi, 43);
          const float t = tc + (r0 - 0.5f) * span;
          const float along = t * kSegLen;
          const float s = lipSAt(along) - 0.05f - 0.28f * r1;
          const Vec3 base = ridgePoint(along, s, lipYAt(along) - 0.06f);
          const bool fang = r2 > 0.82f;
          const float hgt = fang ? (1.8f + 1.2f * r3) : (0.60f + 1.25f * r2 * r2);
          const float w = (fang ? 0.24f : 0.10f) + 0.18f * r3;
          const float d = 0.14f + 0.16f * r4;
          const float lean = -(0.08f + 0.22f * r5);
          const float skew = (hash01(gi, 53) - 0.5f) * 0.22f;
          const Vec3 apex = base + Vec3{0.f, -hgt, 0.f}
                          + uDir * (hgt * skew) + vDir * (hgt * lean);
          Vec3 ring[3];
          ring[0] = base - uDir * (w * 0.5f);
          ring[1] = base + uDir * (w * 0.5f);
          ring[2] = base - vDir * (d * 0.6f) + Vec3{0.f, -0.10f, 0.f};
          appendFixedTri(teeth, ring[0], ring[2], ring[1]);
          appendFixedTri(teeth, ring[0], ring[1], apex);
          appendFixedTri(teeth, ring[1], ring[2], apex);
          appendFixedTri(teeth, ring[2], ring[0], apex);
        }
      }
      appendMesh(extra, teeth);
    }

    /* (c) scattered ice chunks along the lip and on the snow shoulder */
    {
      Mesh chunks;
      for (int i = 0; i < 34; ++i) {
        const float r0 = hash01(i + 100, 7), r1 = hash01(i + 100, 17);
        const float r2 = hash01(i + 100, 23);
        const float t = kFarT + 0.08f + (kEndT - kFarT - 0.16f) * r0;
        const float along = t * kSegLen;
        const bool onShoulder = (i % 5 == 0);
        const float s = onShoulder ? (sMaxAt(along) + 0.10f + 0.35f * r1)
                                  : (lipSAt(along) - 0.18f - 0.65f * r1);
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        const float baseY = onShoulder ? (surfaceHeight(px, pz, noise) + 0.01f)
                                       : (lipYAt(along) - 0.25f - 1.1f * r2);
        appendShard(chunks, {px, baseY, pz}, uDir, vDir,
                    0.18f + 0.26f * r0, 0.16f + 0.22f * r1,
                    0.20f + 0.40f * r2, -(0.25f + 0.35f * r0),
                    (r1 - 0.5f) * 0.55f);
      }
      appendMesh(extra, chunks);
    }
    addItem(env, std::move(extra), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatIce, false);
  }

  /* ---- stepped dark canyon floor (mat 2, fogged) -------------------
     30-45 m below the ledge with 2-3 terrace shelves; fixes the latent
     kNZ-1 stride bug in the x coordinate. */
  {
    Mesh abyss;
    constexpr int kNX = 65, kNZ = 65;
    abyss.pos.reserve((size_t)kNX * kNZ);
    abyss.nrm.reserve((size_t)kNX * kNZ);
    abyss.uv.reserve((size_t)kNX * kNZ);
    auto canyonY = [](float x, float z) {
      const RidgeFrame f = ridgeFrame(x, z);
      const float d = lipSAt(f.t * kSegLen) - f.s; /* >0 on abyss side */
      float y = -30.0f
              - 7.0f * smoothstep01((d - 1.0f) / 3.0f)
              - 5.0f * smoothstep01((d - 6.0f) / 4.0f)
              + 4.0f * smoothstep01((d - 15.0f) / 4.0f)
              + 4.0f * smoothstep01((d - 25.0f) / 6.0f)
              + 3.0f * smoothstep01((d - 42.0f) / 9.0f);
      /* Two crisp terrace risers between broad flat shelves. */
      y += 1.1f * smoothstep01((d - 9.5f) / 1.2f)
         - 1.1f * smoothstep01((d - 11.5f) / 1.2f)
         + 1.0f * smoothstep01((d - 20.0f) / 1.5f)
         - 1.0f * smoothstep01((d - 22.5f) / 1.5f);
      y += 1.6f * valueNoise(x, z, 11.f, -7.f, 0x2a91c37bu, 0.065f);
      return y;
    };
    const float eps = 0.9f;
    for (int j = 0; j < kNZ; ++j) {
      const float z = -90.f + 180.f * (float)j / (float)(kNZ - 1);
      for (int i = 0; i < kNX; ++i) {
        const float x = -90.f + 180.f * (float)i / (float)(kNX - 1);
        const float y = canyonY(x, z);
        Vec3 n{-(canyonY(x + eps, z) - canyonY(x - eps, z)) / (2.f * eps),
               1.f,
               -(canyonY(x, z + eps) - canyonY(x, z - eps)) / (2.f * eps)};
        abyss.pos.push_back({x, y, z});
        abyss.nrm.push_back(n.normalized());
        abyss.uv.push_back({x / 8.f, z / 8.f});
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

  /* ---- connected layered dark mountain wall, rock ribs + buttresses ----
     Replaces v21's 10 isolated snow-capped crags (which read as floating
     blobs against the near-black mat-3 wall). One continuous terraced mat-3
     mountain slope rises from right behind the snow shoulder and continues
     off the top/right frame edge: 4 angular stepped rock faces (flat-shaded
     CCW facets with deterministic jitter) + 4 embedded angular rock ribs
     buried 0.55 m into the slope, plus the 4 watertight cliff buttresses. */
  {
    Mesh rockSlope;
    const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
    const Vec3 vDir{kDirV.x, 0.f, kDirV.y};
    {
      Mesh wall;
      for (int it = 0; it < kWallCT; ++it)
        for (int is = 0; is < kWallCS; ++is) {
          const Vec3 p0 = wallVertex(it, is, noise);
          const Vec3 p1 = wallVertex(it, is + 1, noise);
          const Vec3 p2 = wallVertex(it + 1, is, noise);
          const Vec3 p3 = wallVertex(it + 1, is + 1, noise);
          const Vec3 n0 = (p2 - p0).cross(p1 - p0).normalized();
          const Vec3 n1 = (p2 - p1).cross(p3 - p1).normalized();
          const float cov = snowCoverageAt(it, is);
          appendFixedTri(wall, p0, p2, p1, wallShadeNormal(n0, it, is, 0.35f * cov));
          appendFixedTri(wall, p1, p2, p3, wallShadeNormal(n1, it, is, 0.35f * cov));
        }
      appendMesh(rockSlope, wall);
    }
    /* Angular mat-3 rock ribs along the extended mountain wall (no colliders,
       watertight CCW shards with bases buried 0.55 m into the slope). */
    for (int i = 0; i < 8; ++i) {
      const float t = -1.10f + 0.45f * (float)i;
      const float along = t * kSegLen;
      const float s = 1.30f + 0.45f * (float)(i & 1) + crestBend(along);
      const float px = kAx + kDirU.x * along + kDirV.x * s;
      const float pz = kAz + kDirU.y * along + kDirV.y * s;
      const float baseY = wallBaseY(px, pz, along, s, noise) - 0.55f;
      const float r0 = hash01(i + 510, 7), r1 = hash01(i + 510, 17);
      appendShard(rockSlope, {px, baseY, pz}, uDir, vDir,
                  0.95f + 0.55f * r0, 0.75f + 0.35f * r1,
                  1.10f + 0.60f * r1, 0.18f, (r0 - 0.5f) * 0.25f);
    }
    /* Deep dark mat-3 buttresses sharing the snow-lip edge and replacing
       sections of the teal apron/columns (zero Rng draws). */
    for (int i = 0; i < kButtressCount; ++i) {
      const float along = kButtresses[i].t * kSegLen;
      appendRockButtress(rockSlope, uDir, vDir, along,
                         lipSAt(along) - 2.25f, lipYAt(along) - 0.06f,
                         kButtresses[i].width + 0.30f, 2.30f,
                         8.6f + 0.9f * hash01(i + 400, 7), i * 23 + 17);
    }
    /* Deterministic scattered stones/brittle rock chunks along the full ledge
       shoulder (never in the walkable corridor), local Rng only. */
    for (int i = 0; i < 32; ++i) {
      Rng sr(0x5A1E1001ull + (uint64_t)i * 131ull);
      const float t = kFarT + 0.10f + (kEndT - kFarT - 0.20f) * sr.f01();
      const float along = t * kSegLen;
      const float s = sMaxAt(along) + 0.08f + 0.65f * sr.f01();
      const float px = kAx + kDirU.x * along + kDirV.x * s;
      const float pz = kAz + kDirU.y * along + kDirV.y * s;
      const float baseY = surfaceHeight(px, pz, noise) - 0.02f;
      appendShard(rockSlope, {px, baseY, pz}, uDir, vDir,
                  sr.range(.16f, .46f), sr.range(.14f, .38f),
                  sr.range(.14f, .42f), sr.range(.08f, .28f),
                  sr.range(-.30f, .30f));
    }
    addItem(env, std::move(rockSlope), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatRock, false);
  }

  /* ---- continuous feathered snow coverage on the mountain wall (mat 4) --
     Replaces the binary 84x36 snow mask with a smooth 0..1 coverage field.
     Indexed shared-vertex mesh: corner coverage drives both the tiny rock
     clearance and the vertex normal, so the GPU interpolates a genuinely
     continuous >=2-cell rock->snow feather (no triangle zigzag). */
  {
    Mesh shelves;
    std::vector<int> vmap((size_t)kWallNT * kWallNS, -1);
    auto vertexAt = [&](int it, int is) -> uint32_t {
      const int key = it * kWallNS + is;
      if (vmap[key] >= 0) return (uint32_t)vmap[key];
      const Vec3 p0 = wallVertex(it, is, noise);
      const Vec3 pL = wallVertex(std::max(0, it - 1), is, noise);
      const Vec3 pR = wallVertex(std::min(kWallCT, it + 1), is, noise);
      const Vec3 pD = wallVertex(it, std::max(0, is - 1), noise);
      const Vec3 pU = wallVertex(it, std::min(kWallCS, is + 1), noise);
      const Vec3 ng = (pR - pL).cross(pU - pD).normalized();
      const float cov = snowCoverageAt(it, is);
      Vec3 p = p0;
      p.y += 0.010f + 0.028f * cov;
      const uint32_t id = (uint32_t)shelves.pos.size();
      shelves.pos.push_back(p);
      shelves.nrm.push_back(snowCoverNormal(ng, it, is, cov));
      shelves.uv.push_back({(float)it * 0.5f, (float)is * 0.5f});
      vmap[key] = (int)id;
      return id;
    };
    for (int it = 0; it < kWallCT; ++it)
      for (int is = 0; is < kWallCS; ++is) {
        const float c00 = snowCoverageAt(it, is);
        const float c10 = snowCoverageAt(it + 1, is);
        const float c01 = snowCoverageAt(it, is + 1);
        const float c11 = snowCoverageAt(it + 1, is + 1);
        if (std::max(std::max(c00, c10), std::max(c01, c11)) <= 0.01f) continue;
        const uint32_t a = vertexAt(it, is);
        const uint32_t b = vertexAt(it, is + 1);
        const uint32_t c = vertexAt(it + 1, is);
        const uint32_t d = vertexAt(it + 1, is + 1);
        shelves.idx.push_back(a); shelves.idx.push_back(c); shelves.idx.push_back(b);
        shelves.idx.push_back(b); shelves.idx.push_back(c); shelves.idx.push_back(d);
      }
    addItem(env, std::move(shelves), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatSnow, false);
  }

  /* ---- sparse winter grass / dry weeds along the full ledge shoulder ----
     Additive instance placement only: local Rng streams, zero main-stream
     draws, zero new items or colliders. Hugs the snow/rock seam on the rising
     slope (s > sMaxAt) and scattered stones, clear of the walkable corridor
     (lipSAt <= s <= innerSAt). */
  {
    for (int i = 0; i < 120; ++i) {
      Rng gr(0xACED3001ull + (uint64_t)i * 977ull);
      const float t = kFarT + 0.10f + (kEndT - kFarT - 0.20f) * gr.f01();
      const float along = t * kSegLen;
      const float s = sMaxAt(along) + gr.range(0.04f, 1.15f);
      const float x = kAx + kDirU.x * along + kDirV.x * s;
      const float z = kAz + kDirU.y * along + kDirV.y * s;
      const bool weed = (i % 6 == 4);
      const int n = weed ? 2 : 3;
      for (int j = 0; j < n; ++j) {
        const float r = gr.range(.01f, .16f);
        const float a = gr.range(0.f, 2.f * kPi);
        const float px = x + std::cos(a) * r;
        const float pz = z + std::sin(a) * r;
        FoliageInstance fi;
        fi.pos = {px, surfaceHeight(px, pz, noise) - .012f, pz};
        fi.height = gr.range(.18f, .34f);
        fi.width = gr.range(.14f, .24f);
        fi.yaw = gr.range(0.f, kPi);
        fi.tint = gr.range(.02f, .28f);
        fi.phase = gr.f01();
        pushFoliageInstance(weed ? env.weedInstances : env.grassInstances, fi);
      }
    }
    /* Brittle stalks tucked against scattered shoulder stones along the
       full ledge (never in the walkable corridor). */
    for (int i = 0; i < 24; ++i) {
      Rng rr(0xACED3101ull + (uint64_t)i * 977ull);
      const float t = kFarT + 0.12f + (kEndT - kFarT - 0.24f) * rr.f01();
      const float along = t * kSegLen;
      const float s = sMaxAt(along) + rr.range(0.15f, 0.70f);
      const float x = kAx + kDirU.x * along + kDirV.x * s;
      const float z = kAz + kDirU.y * along + kDirV.y * s;
      for (int j = 0; j < 3; ++j) {
        const float a = rr.range(0.f, 2.f * kPi);
        const float r = rr.range(.12f, .48f);
        const float px = x + std::cos(a) * r;
        const float pz = z + std::sin(a) * r;
        FoliageInstance fi;
        fi.pos = {px, surfaceHeight(px, pz, noise) - .012f, pz};
        fi.height = rr.range(.18f, .36f);
        fi.width = rr.range(.13f, .22f);
        fi.yaw = rr.range(0.f, kPi);
        fi.tint = rr.range(.05f, .30f);
        fi.phase = rr.f01();
        pushFoliageInstance(env.grassInstances, fi);
      }
    }
  }
  return env;
}

} // namespace aa
