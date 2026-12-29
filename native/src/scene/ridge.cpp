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

/* v23 precipice stations in the (along, s) ridge frame:
   s in [-0.50, +0.56]  broad flat walkable snow ledge (1.06 m) + snowy
                        shoulder to sMaxAt (~0.72 +/- 0.10) at crestH;
                        both figures at s=-0.16/-0.27 sit exactly on it;
   s > sMaxAt           connected layered dark mat-3 mountain wall with 4
                        stepped angular rock faces + 4 embedded rock ribs,
                        rising off the top/right frame; mat-4 snow shelves
                        climb from the ledge shoulder up the wall (p5);
   s < -0.50            sheer precipice: the snow sheet terminates at the
                        s=-0.50 lip, the mat-23 faceted ice apron shares
                        that exact lip edge, and dark mat-3 rock buttresses
                        interrupt the teal cliff face.
   The far end of the snow sheet is cut at kFarT = -0.035 so the upper-left
   stays dark sky + rocky slope rather than a giant smooth white slab. */
constexpr float kLipS = -0.50f;
constexpr float kInnerS = 0.56f;
constexpr float kSlopeStartS = 0.56f;
constexpr float kFarT = -0.035f;
constexpr float kEndT = 0.73f; /* near end of the promontory (behind pair) */

/* Four dark mat-3 rock buttresses interleaved with five faceted mat-23 ice
   columns along the cliff (p5/p7 alternating ice/rock faces). Both the ice
   apron and the ice columns yield to these stations, so dark rock faces
   replace teal rather than hiding behind it. */
struct Buttress { float t, width; };
constexpr Buttress kButtresses[4] = {
    {0.145f, 2.50f}, {0.320f, 2.60f}, {0.495f, 2.50f}, {0.670f, 2.35f},
};
bool inButtress(float along) {
  for (const Buttress& b : kButtresses)
    if (std::fabs(along - b.t * kSegLen) < b.width * 0.5f - 0.10f) return true;
  return false;
}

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
  float cap = 0.18f + 0.45f * (s > 0.f ? 6.5f * smoothstep01((s - kSlopeStartS) / 2.8f)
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
float analyticHeight(float, float, const RidgeFrame& f) {
  const float crest = lerpf(0.8f, 2.6f, clampf(f.t, 0.f, 1.f));
  if (f.s > kSlopeStartS)
    return crest + 6.5f * smoothstep01((f.s - kSlopeStartS) / 2.8f);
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
  return w * 0.035f * std::sin(s * (2.f * kPi / 1.4f) +
                               along * (2.f * kPi / 7.0f) + 0.3f);
}
float corniceLipDelta(float along) {
  const float und = 0.14f * std::sin(along * (2.f * kPi / 3.5f) + 0.7f) +
                    0.05f * std::sin(along * (2.f * kPi / 1.6f) + 2.1f);
  const float sc = 0.5f + 0.5f * std::sin(along * (2.f * kPi / 2.6f) + 1.3f);
  /* Clamped >= -0.02 so the cornice never dips below the flat snow sheet:
     one continuous bright snow surface instead of two detached ribbons. */
  return std::max(-0.02f, und - 0.12f * sc * sc + 0.05f);
}
float corniceDelta(float s, float along) {
  return corniceRoughS(s, along) +
         smoothstep01((kLipS + 0.42f - s) / 0.42f) * corniceLipDelta(along);
}
/* Single shared snow-lip height: the cornice lip edge and the ice apron
   top edge evaluate this exact function, so they meet continuously with a
   2 cm overlap instead of a dark gap/seam. */
float lipYAt(float along) {
  const float crest = lerpf(0.8f, 2.6f, clampf(along / kSegLen, 0.f, 1.f));
  return crest + 0.045f + corniceDelta(kLipS, along);
}
/* Outer snow-drift edge of the walkable ledge (shared by the snow sheet and
   the mountain wall's rise, so rock always emerges right behind the snow edge
   with neither a dark trough nor poke-through slivers). */
float sMaxAt(float along) {
  return 0.72f + 0.07f * std::sin(along * (2.f * kPi / 4.2f) + 0.6f)
               + 0.03f * std::sin(along * (2.f * kPi / 1.7f) + 1.9f);
}
/* Shared offset of the connected layered dark mountain wall above the
   analytic slope: buried 0.26 m under the snow edge, then stepping sharply up
   into rock faces immediately behind it. */
float wallRiseAt(float along, float s) {
  const float edge = sMaxAt(along);
  const float w = smoothstep01((s - (edge - 0.02f)) / 0.22f);
  const float g = smoothstep01((s - (edge + 0.04f)) / 0.24f);
  return -0.26f + 0.76f * w
       + g * 0.20f * smoothstep01(
           (std::sin(along * 1.15f + s * 0.85f) + 0.35f) / 1.35f);
}
/* Four stepped angular rock bands up the mountain wall: steep dark rock faces
   separated by gentler benches where mat-4 snow shelves settle (p5). */
float terraceStep(float along, float s) {
  const float ph = 0.24f * std::sin(along * 0.55f + 0.4f)
                 + 0.14f * std::sin(along * 1.35f - 0.9f);
  return 0.55f * smoothstep01((s - (0.98f + ph)) / 0.26f)
       + 0.75f * smoothstep01((s - (1.52f - 0.7f * ph)) / 0.30f)
       + 0.85f * smoothstep01((s - (2.22f + 0.6f * ph)) / 0.34f)
       + 0.90f * smoothstep01((s - (3.02f - 0.5f * ph)) / 0.38f);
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

/* Watertight CCW faceted dark-rock buttress that REPLACES a section of the
   teal ice apron/cliff. Its top edge uses the exact shared lip height and
   tucks under the snow overhang; it descends with the apron's splay while
   jutting slightly toward -v, so angular mat-3 rock faces interrupt the
   saturated teal slab with no floating caps or dark seams (p5/p7 split). */
void appendRockButtress(Mesh& m, const Vec3& uDir, const Vec3& vDir,
                        float along0, float s0, float y0,
                        float len, float thick, float depth, int seed) {
  (void)uDir; (void)vDir;
  constexpr int kN = 4, kM = 3, kY = 4;
  Vec3 P[kY][kN][kM];
  for (int i = 0; i < kN; ++i) {
    const float fa = (float)i / (float)(kN - 1);
    const float edgeJag = (i == 0 || i == kN - 1) ? 0.f
      : 0.26f * (hash01(seed + i * 7, 107) - 0.5f);
    const float a = along0 + (fa - 0.5f) * len + edgeJag;
    for (int j = 0; j < kM; ++j) {
      /* fs=0: camera-facing rock front (~s0, flush with the ice columns);
         fs=1: rear edge tucked under the snow lip (s0+thick = kLipS+.04).
         The top cap slopes from the shared snow-lip edge out and down to
         the front face, so the dark rock face grows continuously out of
         the ledge instead of floating in front of the ice. */
      const float fs = (float)j / (float)(kM - 1);
      const float sTop = s0 + thick * fs;
      const float sBot = sTop - (0.55f + 0.25f * fs);
      const float yTop = y0 - 0.52f * (1.f - fs);
      for (int k = 0; k < kY; ++k) {
        const float fk = (float)k / (float)(kY - 1);
        const float r = hash01(seed + i * 13 + j * 3 + k * 17, 109);
        const float s = sTop + (sBot - sTop) * fk
                        - (k > 0 ? 0.20f * fk * (1.f - fs) * (0.4f + r) : 0.f);
        const float aa = a + (k > 0 ? 0.18f * fk * (r - 0.5f) : 0.f);
        const float h = yTop - depth * fk
                        - 0.16f * std::sin(along0 * 2.1f + fk * 3.7f) * fk
                        - 0.18f * fk * r;
        P[k][i][j] = {kAx + kDirU.x * aa + kDirV.x * s, h,
                      kAz + kDirU.y * aa + kDirV.y * s};
      }
    }
  }
  for (int i = 0; i < kN - 1; ++i) for (int j = 0; j < kM - 1; ++j) {
    addQuad(m, P[0][i][j], P[0][i + 1][j], P[0][i + 1][j + 1], P[0][i][j + 1]);
    addQuad(m, P[kY-1][i][j], P[kY-1][i][j + 1],
            P[kY-1][i + 1][j + 1], P[kY-1][i + 1][j]);
  }
  for (int k = 0; k < kY - 1; ++k) for (int i = 0; i < kN - 1; ++i) {
    addQuad(m, P[k][i][0], P[k + 1][i][0], P[k + 1][i + 1][0], P[k][i + 1][0],
            ((i + k) & 1) != 0);
    addQuad(m, P[k][i][kM - 1], P[k][i + 1][kM - 1],
            P[k + 1][i + 1][kM - 1], P[k + 1][i][kM - 1]);
  }
  for (int k = 0; k < kY - 1; ++k) for (int j = 0; j < kM - 1; ++j) {
    addQuad(m, P[k][0][j], P[k][0][j + 1], P[k + 1][0][j + 1], P[k + 1][0][j]);
    addQuad(m, P[k][kN - 1][j], P[k + 1][kN - 1][j],
            P[k + 1][kN - 1][j + 1], P[k][kN - 1][j + 1]);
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
   mat-4 snow shelves. Both items evaluate the EXACT same wallVertex() so snow
   can never be buried under a coarser rock triangulation (v23's first pass
   produced detached white islands from that mismatch) nor float above it. */
constexpr int kWallNT = 85, kWallNS = 37;
constexpr int kWallCT = kWallNT - 1, kWallCS = kWallNS - 1;

Vec3 wallVertex(int it, int is, const RidgeNoise& noise) {
  const float t = -0.10f + 1.25f * (float)it / (float)(kWallNT - 1);
  const float along = t * kSegLen;
  const float s = 0.50f + (5.60f - 0.50f) * (float)is / (float)(kWallNS - 1);
  /* Deterministic in-plane jitter (<0.32 cell) skews every wall/snow quad into
     angular rock facets and wind-drift edges instead of a rigid checkerboard;
     shared by the mat-3 wall and mat-4 snow patches, zero at the ledge seam. */
  const float jw = smoothstep01((s - 0.85f) / 0.30f);
  const float dt = (1.25f / (float)(kWallNT - 1)) * kSegLen;
  const float ds = (5.60f - 0.50f) / (float)(kWallNS - 1);
  const float alongJ = along + (hash01(it + 17, is + 41) - 0.5f) * 0.62f * dt * jw;
  const float sJ = s + (hash01(it + 53, is + 23) - 0.5f) * 0.62f * ds * jw;
  const float px = kAx + kDirU.x * alongJ + kDirV.x * sJ;
  const float pz = kAz + kDirU.y * alongJ + kDirV.y * sJ;
  float h = wallBaseY(px, pz, alongJ, sJ, noise);
  /* Sharp facet jitter breaks the planar read into angular rock faces;
     zero near the snow junction so the ledge seam stays clean. */
  h += (hash01(it, is + 31) - 0.5f) * 0.10f * smoothstep01((s - 0.85f) / 0.25f);
  return {px, h, pz};
}

/* Envelope of the mountain face where wind-drifted snow may settle. The lower
   boundary climbs at high t so the mountain snow never spills into the dark
   abyss band (y >= 0.72); the upper snowline undulates with along. */
bool inSnowEnvelope(int it, int is) {
  const float t = -0.10f + 1.25f * (float)it / (float)(kWallNT - 1);
  const float along = t * kSegLen;
  const float isMinF = 1.5f * (1.0f + smoothstep01((t - 0.66f) / 0.10f)
                                    + smoothstep01((t - 0.79f) / 0.11f)
                                    + smoothstep01((t - 0.92f) / 0.12f));
  const int isMin = (int)std::lround(isMinF);
  const float ds = (5.60f - 0.50f) / (float)(kWallNS - 1);
  const float base = 1.20f + 0.45f * smoothstep01(t / 0.90f);
  const float sSnow = base
                    + 0.25f * std::sin(along * 0.85f + 0.3f)
                    + 0.12f * std::sin(along * 2.1f - 0.5f);
  const int snowRow = std::max(6, std::min(20,
      (int)std::lround((sSnow - 0.50f) / ds)));
  return is >= isMin && is <= snowRow && it >= 3 && it <= kWallCT - 3;
}

/* w25: replace v24's 49 isolated diamond tiles (regular checkerboard) with a
   continuous wind-swept snow shelf: a broad connected shoulder just above the
   ledge plus 4 elongated, diagonally drifting snow ribbons/gullies that taper
   to jagged points and connect down to the shoulder in places. Irregular dark
   mat-3 rock outcrops/crags break through the shelf, leaving ~55-70% of the
   wall as dark rock. All cells lie on the exact shared wallVertex() grid.
   Zero Rng draws (hash01-only); every ribbon uses long-wavelength waves plus
   cell-scale jag so no regular lattice/camo rhythm appears. */
struct SnowRibbon {
  float it0, it1;       /* along-crest span in grid cells */
  float is0, is1;       /* up-slope centre at the two ends (diagonal contour) */
  float halfW;          /* half-width in cells */
  float waveAmp, waveCycle, wavePhase;
};
constexpr SnowRibbon kRibbons[4] = {
  /* main wind-swept shelf hugging the shoulder and rising diagonally */
  { 6.f, 78.f,  5.4f, 10.8f, 2.70f, 1.05f, 1.35f, 0.40f},
  /* upper snow ledge sweeping across the mid wall, with a few rock outcrops */
  {18.f, 72.f, 11.6f, 15.2f, 2.20f, 0.95f, 1.10f, 2.10f},
  /* high wind drift tapering to a jagged point near the upper-right */
  {40.f, 80.f, 16.5f, 20.8f, 1.80f, 0.85f, 1.25f, 4.05f},
  /* short feeding gully linking the upper shelf back down toward the ledge */
  {56.f, 79.f,  9.8f,  6.8f, 1.50f, 0.55f, 0.90f, 5.20f},
};

/* Signed ribbon membership (>=0 inside) with tapered jagged tips and
   irregular wind-scoured edges; -1e3 outside the span. */
float ribbonField(const SnowRibbon& r, int it, int is) {
  const float u = ((float)it - r.it0) / (r.it1 - r.it0);
  if (u < -0.02f || u > 1.02f) return -1e3f;
  const float taper = smoothstep01(u / 0.14f) * smoothstep01((1.f - u) / 0.18f);
  const float centre = lerpf(r.is0, r.is1, u)
                     + r.waveAmp * std::sin(u * r.waveCycle * 2.f * kPi + r.wavePhase)
                     + 0.55f * std::sin(u * 5.3f + r.wavePhase * 1.7f);
  /* Jagged taper to a point: width pinches at both ends and undulates. */
  const float w = r.halfW * (0.18f + 0.82f * taper)
                * (0.88f + 0.24f * std::sin((float)it * 0.41f + r.wavePhase));
  const float jag = 0.72f * (hash01(it + 137, is + 79) - 0.5f);
  return w - std::fabs((float)is - centre) + jag;
}

std::vector<uint8_t> buildSnowMask() {
  std::vector<uint8_t> mask((size_t)kWallCT * kWallCS, 0);
  for (int it = 0; it < kWallCT; ++it)
    for (int is = 0; is < kWallCS; ++is) {
      if (!inSnowEnvelope(it, is)) continue;
      const float fi = (float)it, fs = (float)is;
      /* Broad connected snow shoulder directly above the walkable ledge:
         irregular accumulation edge, widening into lobes where drifts feed. */
      const float shoulderLo = 1.5f * (1.0f + smoothstep01((fi - 52.f) / 22.f)
                                            + smoothstep01((fi - 68.f) / 14.f));
      const float shoulderHi = shoulderLo + 2.6f
                             + 1.45f * std::sin(fi * 0.115f + 0.6f)
                             + 0.75f * std::sin(fi * 0.29f - 1.1f);
      float field = shoulderHi - fs + 0.70f * (hash01(it + 61, is + 37) - 0.5f);
      if (fs >= shoulderLo - 0.6f && field > 0.f) {
        mask[(size_t)it * kWallCS + is] = 1;
        continue;
      }
      for (const SnowRibbon& r : kRibbons)
        if (ribbonField(r, it, is) > 0.f) {
          mask[(size_t)it * kWallCS + is] = 1;
          break;
        }
    }
  /* Irregular dark rock outcrops / crags breaking through the snow shelf:
     low-frequency shear-elliptic windows (not a grid) keep 55-70% dark rock
     and give p5's organic rock-through-snow read. */
  /* Elongated diagonal rock ribs/crags breaking through the shelf (sheared
     ellipses aligned with the slope contour, never a square hole lattice). */
  struct Outcrop { float cit, cis, rt, rs, shear; };
  constexpr Outcrop kOutcrops[8] = {
    {19.f,  9.0f, 7.2f, 2.2f,  0.42f},
    {32.f, 13.2f, 6.4f, 1.9f, -0.35f},
    {44.f,  7.5f, 6.8f, 1.8f,  0.30f},
    {52.f, 14.6f, 7.4f, 2.3f, -0.42f},
    {63.f, 10.5f, 6.0f, 2.0f,  0.45f},
    {70.f, 17.5f, 7.0f, 2.1f, -0.28f},
    {27.f, 17.4f, 5.8f, 1.9f,  0.35f},
    {76.f,  8.5f, 5.4f, 1.8f, -0.40f},
  };
  for (int it = 0; it < kWallCT; ++it)
    for (int is = 0; is < kWallCS; ++is) {
      if (!mask[(size_t)it * kWallCS + is]) continue;
      for (const Outcrop& o : kOutcrops) {
        const float di = ((float)it - o.cit) / o.rt;
        const float dj = ((float)is - o.cis) / o.rs;
        const float u = di + o.shear * dj;
        const float shape = 0.85f * std::fabs(u) + 0.95f * std::fabs(dj)
                          + 0.25f * std::fabs(u - dj);
        const float jag = 0.45f * (hash01(it + 211, is + 103) - 0.5f);
        if (shape + jag < 1.0f) { mask[(size_t)it * kWallCS + is] = 0; break; }
      }
    }
  return mask;
}

/* 4 broad moon-grazed dark-blue-grey rock strata facet tones on the mat-3 wall:
   ~40% of faces tilt into the moon to read as mid-tone blue-grey crags
   (~RGB 35-55) while crevice facets stay deep navy. Bands follow connected
   up-slope strata rather than per-cell noise, so rock reads as layered crags
   breaking through the snow shelf instead of flat black checkerboard holes. */
Vec3 strataNormal(const Vec3& ng, int it, int is) {
  const float h = hash01(it / 4 + 7, is / 3 + 19);
  const float bandF = 0.5f + 0.5f * std::sin(
      is * 0.78f + it * 0.085f + 0.85f * std::sin(it * 0.13f - 0.6f) + h * 0.60f);
  const int band = bandF < 0.26f ? 0 : (bandF < 0.55f ? 1 : (bandF < 0.87f ? 2 : 3));
  const float bias[4] = {-0.18f, 1.15f, 2.20f, 2.80f};
  const float lift[4] = { 0.06f, 0.60f, 1.15f, 1.45f};
  const float jitter = 0.11f * (hash01(it, is + 211) - 0.5f);
  /* Keep the abyss-adjacent lowest rock rows deep navy (lower band L 34-38). */
  const float lowFade = smoothstep01(((float)is - 4.f) / 6.f);
  const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
  return (ng + uDir * ((bias[0] + (bias[band] - bias[0]) * lowFade) + jitter)
            + Vec3{0.f, lift[0] + (lift[band] - lift[0]) * lowFade, 0.f}).normalized();
}

/* Wind-swept snow facet normal: upward + gently moonward so connected drifts
   catch moonlight as bright snow (not v24's dim blue-grey tiles), with 3 broad
   wind-scoured tones plus per-facet jitter to avoid a flat white sheet. */
Vec3 driftNormal(const Vec3& ng, int it, int is) {
  const float tone = 0.5f + 0.5f * std::sin(
      is * 0.62f + it * 0.14f + 0.9f * std::sin(it * 0.11f + 1.4f));
  const float h = hash01(it / 5 + 313, is / 3 + 127);   /* broad drift tone */
  const float f = hash01(it * 3 + 17, is * 5 + 29) - 0.5f;
  const float g = hash01(it + 71, is + 43) - 0.5f;
  const float band = 0.55f * tone + 0.45f * h;
  const float uBias = -0.18f + 0.48f * band;
  const float yBias =  0.36f + 0.28f * band;
  const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
  const Vec3 vDir{kDirV.x, 0.f, kDirV.y};
  return (Vec3{0.f, yBias, 0.f} + ng * 0.40f
          + uDir * (uBias + 0.14f * f)
          + vDir * (0.12f * g)).normalized();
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

  /* ---- ridge-frame snow sheet: walkable ledge + smooth snowy shoulder --
     Uses exact (t,s) bands instead of clipped world-grid cells, so the
     inner snow boundary is a continuous natural drift edge (no staircase
     sawtooth). Cut at kFarT (removes the giant smooth white slab upper-left)
     and kEndT (promontory break-off). All CCW +Y, no Rng draws. */
  {
    constexpr int kNT = 65, kNS = 9;
    Mesh slope;
    slope.pos.reserve((size_t)kNT * kNS);
    slope.nrm.reserve((size_t)kNT * kNS);
    slope.uv.reserve((size_t)kNT * kNS);
    const float eps = 0.10f;
    for (int it = 0; it < kNT; ++it) {
      const float t = kFarT + (kEndT + 0.005f - kFarT) * (float)it / (float)(kNT - 1);
      const float along = t * kSegLen;
      const float sMax = sMaxAt(along);
      for (int is = 0; is < kNS; ++is) {
        const float s = kLipS + (sMax - kLipS) * (float)is / (float)(kNS - 1);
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
    constexpr int kNT = 65;
    constexpr float kOff = 0.045f;
    Mesh lip;
    lip.pos.reserve((size_t)kNS * kNT);
    lip.nrm.reserve((size_t)kNS * kNT);
    lip.uv.reserve((size_t)kNS * kNT);
    const float eps = 0.25f;
    for (int it = 0; it < kNT; ++it) {
      const float t = kFarT + (kEndT - kFarT) * (float)it / (float)(kNT - 1);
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

  /* ---- ice apron: flat-faceted teal curtain under the lip ------------
     Segmented around kButtresses so dark rock faces interrupt the teal;
     top edge shares the exact cornice lip height with a 2 cm overlap.
     Normal faces -v (camera) and +Y, catching moon + ice sheen. */
  {
    constexpr int kNT = 65;
    constexpr int kNH = 5;
    Mesh apron;
    apron.pos.reserve((size_t)kNT * kNH);
    apron.nrm.reserve((size_t)kNT * kNH);
    apron.uv.reserve((size_t)kNT * kNH);
    for (int it = 0; it < kNT; ++it) {
      const float t = kFarT + (kEndT - kFarT) * (float)it / (float)(kNT - 1);
      const float along = t * kSegLen;
      /* Top edge shares the exact cornice lip height and tucks 4 cm under
         the overhang, so snow and ice meet with a 2 cm overlap, no seam. */
      const float y0 = lipYAt(along) - 0.02f;
      const float jag = 0.45f * (hash01(it, 211) - 0.5f);
      for (int ih = 0; ih < kNH; ++ih) {
        const float fh = (float)ih / (float)(kNH - 1);
        const float s = kLipS + 0.04f - (1.07f + jag) * fh;
        const float y = y0 - (3.7f + 0.6f * jag) * fh
                      - 0.16f * std::sin(along * 2.1f + fh * 3.7f) * fh;
        const float px = kAx + kDirU.x * along + kDirV.x * s;
        const float pz = kAz + kDirU.y * along + kDirV.y * s;
        apron.pos.push_back({px, y, pz});
        apron.nrm.push_back({-kDirV.x * 0.9f, 0.44f, -kDirV.y * 0.9f});
        apron.uv.push_back({along / 2.5f, fh * 2.f});
      }
    }
    for (int it = 0; it < kNT - 1; ++it) {
      const float midAlong = (kFarT + (kEndT - kFarT) *
          ((float)it + 0.5f) / (float)(kNT - 1)) * kSegLen;
      if (inButtress(midAlong)) continue;
      for (int ih = 0; ih < kNH - 1; ++ih) {
        const uint32_t a = (uint32_t)(it * kNH + ih);
        const uint32_t b = a + 1u;
        const uint32_t c = a + (uint32_t)kNH;
        const uint32_t d = c + 1u;
        /* (top,bottom) x (along) => +Y -v, toward camera. */
        addQuad(apron, apron.pos[a], apron.pos[b], apron.pos[d], apron.pos[c],
                ((it + ih) & 1) != 0);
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
      const float t = 0.04f + (kEndT - 0.08f) * ((float)i / (float)(kSlabs - 1)) +
                      rng.range(-0.013f, 0.013f);
      const float s = rng.range(-1.75f, -1.30f);
      const float along = t * kSegLen;
      const float px = kAx + kDirU.x * along + kDirV.x * s;
      const float pz = kAz + kDirU.y * along + kDirV.y * s;
      /* Seat slabs on the hanging cliff (NOT on the plunged snow sheet). */
      const float py = lipYAt(along) - 1.65f;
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

  /* ---- v21: faceted teal ice cliff hanging under the ledge -----------
     ONE mat-23 DrawItem (item 11); zero Rng draws, so figure seating and
     all 5 colliders are invariant. All geometry sits at s <= -0.38:
       (a) 5 broad angular planar ice columns alternating with the 4 dark
           mat-3 rock buttresses, with icicle teeth;
       (b) 26 long downward icicle teeth along the snow lip;
       (c) 5 overhang chunks + 3 broken-end chunks near the lip. */
  {
    Mesh extra;
    const Vec3 uDir{kDirU.x, 0.f, kDirU.y};
    const Vec3 vDir{kDirV.x, 0.f, kDirV.y};
    /* (a) 5 broad faceted hanging ice columns between rock buttresses */
    {
      Mesh cliff;
      constexpr int kCols = 5;
      const float colT[kCols] = {0.040f, 0.230f, 0.410f, 0.585f, 0.752f};
      for (int i = 0; i < kCols; ++i) {
        const float r0 = hash01(i, 3), r1 = hash01(i, 11), r2 = hash01(i, 19);
        const float r3 = hash01(i, 29);
        const float t = colT[i];
        const float along = t * kSegLen;
        const float s = -0.92f - 0.22f * r1;
        const float y0 = lipYAt(along) - 0.10f;
        const float len = 2.45f * (1.00f + 0.10f * r0);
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
        const float baseY = lipYAt(along) - 0.08f;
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
        const float baseY = lipYAt(along) - 0.20f - 0.15f * (float)i;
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
        const float baseY = lipYAt(along) - 0.28f;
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
        const float baseY = lipYAt(along) - (1.0f + 0.8f * r0);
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
          appendFixedTri(wall, p0, p2, p1, strataNormal(n0, it, is));
          appendFixedTri(wall, p1, p2, p3, strataNormal(n1, it, is));
        }
      appendMesh(rockSlope, wall);
    }
    /* Four angular mat-3 rock ribs jutting out of the mountain wall (no
       colliders, watertight CCW shards with bases buried 0.55 m into the
       rock so they are unmistakably part of the connected slope). */
    struct Rib { float t, s, w, d, h, lean, skew; };
    const Rib ribs[] = {
        {0.16f, 1.18f, 1.45f, 0.95f, 1.55f, 0.20f, -0.10f},
        {0.38f, 1.65f, 1.70f, 1.10f, 1.80f, 0.18f,  0.12f},
        {0.60f, 1.25f, 1.55f, 1.00f, 1.60f, 0.22f, -0.08f},
        {0.82f, 1.70f, 1.80f, 1.15f, 1.90f, 0.16f,  0.10f},
    };
    for (const Rib& r : ribs) {
      const float along = r.t * kSegLen;
      const float px = kAx + kDirU.x * along + kDirV.x * r.s;
      const float pz = kAz + kDirU.y * along + kDirV.y * r.s;
      const float baseY = wallBaseY(px, pz, along, r.s, noise) - 0.55f;
      appendShard(rockSlope, {px, baseY, pz}, uDir, vDir,
                  r.w, r.d, r.h, r.lean, r.skew);
    }
    /* Four dark mat-3 buttresses sharing the snow-lip edge and replacing
       sections of the teal apron/columns (zero Rng draws). */
    for (int i = 0; i < 4; ++i) {
      const float along = kButtresses[i].t * kSegLen;
      appendRockButtress(rockSlope, uDir, vDir, along,
                         -1.72f, lipYAt(along) - 0.06f,
                         kButtresses[i].width + 0.30f, 1.26f,
                         3.65f + 0.35f * hash01(i + 400, 7), i * 23 + 17);
    }
    addItem(env, std::move(rockSlope), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatRock, false);
  }

  /* ---- connected wind-swept snow shelf on the mountain wall (mat 4) ----
     Broad connected shoulder above the ledge + 4 elongated diagonal snow
     ribbons/gullies with jagged tapered tips and irregular dark rock
     outcrops, built on the EXACT mat-3 wallVertex() grid (+0.040..0.065 m,
     always above the +/-5 cm rock jitter). Every quad is +Y CCW. */
  {
    const std::vector<uint8_t> snowMask = buildSnowMask();
    Mesh shelves;
    auto snowVertex = [&](int it, int is) -> Vec3 {
      Vec3 p = wallVertex(it, is, noise);
      p.y += 0.040f + 0.025f * hash01(it + 61, is + 89);
      return p;
    };
    for (int it = 0; it < kWallCT; ++it)
      for (int is = 0; is < kWallCS; ++is) {
        if (!snowMask[(size_t)it * kWallCS + is]) continue;
        const Vec3 p0 = snowVertex(it, is);
        const Vec3 p1 = snowVertex(it, is + 1);
        const Vec3 p2 = snowVertex(it + 1, is);
        const Vec3 p3 = snowVertex(it + 1, is + 1);
        const Vec3 n0 = (p2 - p0).cross(p1 - p0).normalized();
        const Vec3 n1 = (p2 - p1).cross(p3 - p1).normalized();
        appendFixedTri(shelves, p0, p2, p1, driftNormal(n0, it, is));
        appendFixedTri(shelves, p1, p2, p3, driftNormal(n1, it, is));
      }
    addItem(env, std::move(shelves), {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f},
            {1.f, 1.f, 1.f}, kMatSnow, false);
  }

  /* ---- w14 sparse winter grass / dry weeds on the snow shoulder ----
     Additive instance placement only: local Rng streams, zero main-stream
     draws, zero new items or colliders. Hugs the snow/rock seam on the rising
     slope (s > 0.56) and a few rock bases, clear of the walkable figure
     corridor (|s| <= 0.50). */
  {
    for (int i = 0; i < 46; ++i) {
      Rng gr(0xACED3001ull + (uint64_t)i * 977ull);
      const float t = gr.range(.00f, .70f);
      const float s = gr.range(.56f, 1.35f);
      const float along = t * kSegLen;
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
    /* a handful of brittle stalks tucked against the ledge-side rocks */
    const float rockT[5] = {.35f, .85f, .30f, .68f, .15f};
    const float rockS[5] = {-3.2f, -2.4f, 2.0f, -3.4f, -4.5f};
    for (int i = 0; i < 5; ++i) {
      Rng rr(0xACED3101ull + (uint64_t)i * 977ull);
      const float along = rockT[i] * kSegLen;
      const float x = kAx + kDirU.x * along + kDirV.x * rockS[i];
      const float z = kAz + kDirU.y * along + kDirV.y * rockS[i];
      for (int j = 0; j < 4; ++j) {
        const float a = rr.range(0.f, 2.f * kPi);
        const float r = rr.range(.45f, .85f);
        const float px = x + std::cos(a) * r;
        const float pz = z + std::sin(a) * r;
        FoliageInstance fi;
        fi.pos = {px, surfaceHeight(px, pz, noise) - .012f, pz};
        fi.height = rr.range(.20f, .36f);
        fi.width = rr.range(.15f, .24f);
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
