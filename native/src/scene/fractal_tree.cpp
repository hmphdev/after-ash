/* Fractal branching conifers + CPU alpha-cutout foliage atlases for After Ash.
 *
 * Ported / adapted from MIT-licensed sources (see THIRD_PARTY_NOTICES.md):
 *  - markaren/threepp TreeTextures.hpp: CutoutCanvas, lobe(), dilateRGB(),
 *    makeNeedleFrondTile() -> snow-laden folded needle spray atlas.
 *  - markaren/threepp TreeGenerator.hpp: Frond folded card, hash-based card
 *    decimation, conifer whorl profile, golden-angle azimuth 2.399963f.
 *  - dgreenheck/ez-tree tree.js: #meshLeaf crossed quads, LOD detail budget.
 *  - ashfall-native (author's own prior project) engine/fractal_tree.cpp:
 *    golden-angle 2.39996, geotropism +0.18Y, lenRatio .66-.74, radRatio
 *    .55-.60, 3-tier LOD, 4-tri drooping conifer boughs, per-node hash Rng.
 */

#include "scene/fractal_tree.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace aa {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kTwoPi = 6.28318530f;
constexpr float kGolden = 2.39996f;

/* ── Cutout canvas with alpha-edge RGB dilation (threepp TreeTextures.hpp) ── */
inline float lobe(float x, float e) {
  return std::pow(std::max(std::sin(kPi * clampf(x, 0.f, 1.f)), 0.f), e);
}

inline uint8_t toByte(float v) {
  return (uint8_t)clampf(std::lround(v * 255.f), 0, 255);
}

inline float hash2(int x, int y, uint64_t seed) {
  uint64_t h = (uint64_t)(uint32_t)x * 374761393u +
               (uint64_t)(uint32_t)y * 668265263u + seed * 1274126177u;
  h = (h ^ (h >> 13)) * 1274126177u;
  h = h ^ (h >> 16);
  return (float)(h & 0xffffffu) / (float)0xffffff;
}

/* Push opaque colour outward into transparent texels before upload; alpha is
   untouched. Prevents bilinear/mip filtering from pulling RGB=0 across the
   cutout silhouette (threepp detail::dilateRGB). */
void dilateRGB(std::vector<float>& rgb, std::vector<char>& filled,
               int size, int passes) {
  auto around = [size](int px, auto&& visit) {
    const int x = px % size, y = px / size;
    for (int ny = std::max(0, y - 1); ny <= std::min(size - 1, y + 1); ++ny)
      for (int nx = std::max(0, x - 1); nx <= std::min(size - 1, x + 1); ++nx)
        visit(ny * size + nx);
  };
  std::vector<int> rim, next;
  std::vector<char> queued(filled.size(), 0);
  for (int px = 0; px < size * size; ++px) {
    if (filled[(size_t)px]) continue;
    bool beside = false;
    around(px, [&](int q) { beside |= filled[(size_t)q] != 0; });
    if (!beside) continue;
    rim.push_back(px);
    queued[(size_t)px] = 1;
  }
  for (int p = 0; p < passes && !rim.empty(); ++p) {
    next.clear();
    for (const int px : rim) {
      float sum[3] = {0, 0, 0};
      float w = 0.f;
      around(px, [&](int q) {
        if (!filled[(size_t)q]) return;
        for (int k = 0; k < 3; ++k) sum[k] += rgb[(size_t)q * 3 + k];
        w += 1.f;
      });
      if (w > 0.f) {
        for (int k = 0; k < 3; ++k) rgb[(size_t)px * 3 + k] = sum[k] / w;
        filled[(size_t)px] = 1;
      }
      around(px, [&](int q) {
        if (!filled[(size_t)q] || queued[(size_t)q]) return;
        queued[(size_t)q] = 1;
        next.push_back(q);
      });
    }
    rim.swap(next);
  }
}

struct CutoutCanvas {
  int size;
  std::vector<float> rgb, alpha;
  std::vector<char> filled;

  explicit CutoutCanvas(int s)
      : size(s), rgb((size_t)s * s * 3, 0.f),
        alpha((size_t)s * s, 0.f), filled((size_t)s * s, 0) {}

  float margin() const { return 1.2f / (float)size; }

  template<class Shade>
  void paint(float u0, float v0, float u1, float v1, Shade&& shade) {
    const float S = (float)size;
    const int last = size - 1;
    const int x0 = std::max(0, (int)std::floor(std::min(u0, u1) * S) - 1);
    const int y0 = std::max(0, (int)std::floor(std::min(v0, v1) * S) - 1);
    const int x1 = std::min(last, (int)std::ceil(std::max(u0, u1) * S) + 1);
    const int y1 = std::min(last, (int)std::ceil(std::max(v0, v1) * S) + 1);
    for (int y = y0; y <= y1; ++y) {
      for (int x = x0; x <= x1; ++x) {
        float c[3] = {0, 0, 0};
        const float cov = shade(((float)x + .5f) / S, ((float)y + .5f) / S, c);
        if (cov <= 0.f) continue;
        const size_t pi = (size_t)y * size + x;
        for (int k = 0; k < 3; ++k) rgb[pi * 3 + k] = c[k];
        alpha[pi] = std::max(alpha[pi], std::min(cov, 1.f));
        filled[pi] = 1;
      }
    }
  }

  /* Antialiased tapered capsule (twigs, needles, grass blades). */
  void stroke(float ax, float ay, float bx, float by, float ha, float hb,
              const float col[3]) {
    const float ex = bx - ax, ey = by - ay;
    const float len2 = ex * ex + ey * ey;
    if (len2 < 1e-9f) return;
    const float aa = margin(), pad = std::max(ha, hb) + aa;
    paint(std::min(ax, bx) - pad, std::min(ay, by) - pad,
          std::max(ax, bx) + pad, std::max(ay, by) + pad,
          [&](float u, float v, float c[3]) {
            const float t = clampf(((u - ax) * ex + (v - ay) * ey) / len2, 0.f, 1.f);
            const float dx = u - (ax + ex * t), dy = v - (ay + ey * t);
            c[0] = col[0]; c[1] = col[1]; c[2] = col[2];
            return clampf((ha + (hb - ha) * t - std::sqrt(dx * dx + dy * dy)) / aa + .5f, 0.f, 1.f);
          });
  }

  void finish(Image& out) const {
    std::vector<float> c = rgb;
    std::vector<char> f = filled;
    dilateRGB(c, f, size, 6);
    out.resize(size, size, 0, 0, 0, 0);
    for (size_t pi = 0; pi < alpha.size(); ++pi) {
      out.rgba[pi * 4 + 0] = toByte(c[pi * 3 + 0]);
      out.rgba[pi * 4 + 1] = toByte(c[pi * 3 + 1]);
      out.rgba[pi * 4 + 2] = toByte(c[pi * 3 + 2]);
      out.rgba[pi * 4 + 3] = toByte(alpha[pi]);
    }
  }
};

/* 2x2 variant grid: each cell painted in local [0,1] with a 1 px inset. */
Image paintAtlas(int cellSize, uint64_t seed,
                 void (*paintCell)(CutoutCanvas&, int, uint64_t)) {
  Image img(cellSize * 2, cellSize * 2, 0, 0, 0, 0);
  for (int cy = 0; cy < 2; ++cy) {
    for (int cx = 0; cx < 2; ++cx) {
      const int variant = cy * 2 + cx;
      CutoutCanvas cv(cellSize);
      paintCell(cv, variant, seed + (uint64_t)variant * 7919u);
      Image tile;
      cv.finish(tile);
      const int ox = cx * cellSize, oy = cy * cellSize;
      for (int y = 0; y < cellSize; ++y)
        for (int x = 0; x < cellSize; ++x)
          for (int k = 0; k < 4; ++k)
            img.rgba[((size_t)(oy + y) * img.w + ox + x) * 4 + k] =
                tile.rgba[((size_t)y * cellSize + x) * 4 + k];
    }
  }
  return img;
}

/* ── Needle spray tile (threepp makeNeedleFrondTile + cool snow frosting) ── */
void paintNeedleCell(CutoutCanvas& cv, int, uint64_t seed) {
  Rng rng(seed);
  const float bow = rng.range(-.05f, .05f);
  const float width = .44f + .08f * rng.f01();
  const float rake = .80f + .18f * rng.f01();
  const float snowAmt = rng.range(.28f, .52f);
  auto axisU = [&](float t) { return .5f + bow * std::sin(t * kPi); };
  const float wood[3] = {.24f, .18f, .13f};
  const float needle[3] = {.10f, .17f, .14f};
  const float snow[3] = {.58f, .68f, .82f};

  auto clothe = [&](float bx, float by, float dx, float dy, float length,
                    float bend, float tint, float frost) {
    const int n = std::max(3, (int)(length / .0095f));
    for (int i = 0; i <= n; ++i) {
      const float t = (float)i / (float)n;
      const float b = bend * t * t;
      const float px = bx + dx * length * t - dy * b;
      const float py = by + dy * length * t + dx * b;
      for (const float side : {-1.f, 1.f}) {
        const float a = (.95f - .45f * t) * (.85f + .3f * rng.f01()) * side;
        const float ca = std::cos(a), sa = std::sin(a);
        const float nx = dx * ca - dy * sa, ny = dx * sa + dy * ca;
        const float l = .042f * (1.f - .30f * t) * (.75f + .5f * rng.f01());
        const float sh = tint * (.74f + .46f * rng.f01());
        /* Cool snow tint baked onto upward-facing needle faces. */
        const float sn = frost * snowAmt * (.35f + .65f * t)
                       * (side * ny > 0.f ? 1.f : .35f);
        float c[3];
        for (int k = 0; k < 3; ++k)
          c[k] = lerpf(needle[k] * sh + .012f * t * t, snow[k], sn);
        cv.stroke(px, py, px + nx * l, py + ny * l, .0032f, .0012f, c);
      }
    }
  };

  /* w16: denser 18-pair needle spray with delicate snow-frosted tips and
     softer antialiased alpha edges (256px cells) so conifer silhouettes read
     as layered boughs rather than sparse dark wedges. */
  constexpr int pairs = 18;
  for (int i = 0; i < pairs; ++i) {
    for (const float side : {-1.f, 1.f}) {
      const float t = ((float)i + .25f + .5f * rng.f01()) / (float)pairs;
      const float by = .02f + .90f * t;
      const float a = rake * (.88f + .24f * rng.f01()) * side;
      const float profile = std::pow(1.f - t, .80f) * std::min(1.f, .62f + t * 3.2f);
      const float length = std::max(.05f, width * profile * (.80f + .35f * rng.f01()));
      const float dx = std::sin(a), dy = std::cos(a);
      const float tint = .80f + .34f * rng.f01();
      const float frost = rng.range(.15f, 1.f);
      cv.stroke(axisU(t), by, axisU(t) + dx * length, by + dy * length,
                .0035f, .0012f, wood);
      clothe(axisU(t), by, dx, dy, length, side * .03f * rng.f01(), tint, frost);
    }
  }
  for (int i = 0; i < 8; ++i) {
    const float t0 = (float)i / 8.f, t1 = (float)(i + 1) / 8.f;
    cv.stroke(axisU(t0), .94f * t0, axisU(t1), .94f * t1,
              .0075f * (1.f - .75f * t0), .0075f * (1.f - .75f * t1), wood);
  }
  clothe(axisU(0.f), .01f, 0.f, 1.f, .95f, 0.f, 1.f, .55f);
}

/* ── Dry winter grass / weed tile (threepp CutoutCanvas::stroke) ───────── */
void paintGrassCell(CutoutCanvas& cv, int variant, uint64_t seed) {
  Rng rng(seed);
  const bool weed = variant >= 2;
  const float straw[3] = {.32f, .26f, .16f};
  const float dark[3]  = {.20f, .18f, .14f};
  const float frost[3] = {.60f, .68f, .78f};
  if (!weed) {
    /* w16 finer, sparser winter grass blades (narrower strokes, more frost) */
    const int blades = 10 + rng.irange(0, 3);
    const float az0 = rng.range(0.f, kTwoPi);
    for (int i = 0; i < blades; ++i) {
      const float a = az0 + kGolden * (float)i + rng.range(-.18f, .18f);
      const float reach = rng.range(.20f, .48f);
      const float h = rng.range(.52f, .96f);
      const float bend = rng.range(.08f, .24f);
      const float baseU = .5f + rng.range(-.07f, .07f);
      const float baseV = rng.range(.01f, .04f);
      const float tint = rng.range(.72f, 1.25f);
      const float snowK = rng.range(.10f, .45f);
      float px = baseU, py = baseV;
      for (int s = 0; s < 4; ++s) {
        const float t1 = (float)(s + 1) / 4.f;
        const float nx = baseU + std::cos(a) * reach * t1 + bend * t1 * t1 * (std::cos(a) > 0.f ? 1.f : -1.f);
        const float ny = baseV + h * t1;
        float c[3];
        for (int k = 0; k < 3; ++k)
          c[k] = lerpf(straw[k] * tint * (.85f + .25f * t1), frost[k], snowK * (1.f - t1));
        cv.stroke(px, py, nx, ny, .010f * (1.f - .45f * (float)s / 4.f),
                  .010f * (1.f - .45f * (float)(s + 1) / 4.f), c);
        px = nx; py = ny;
      }
    }
  } else {
    /* Slender forked dry weed with sparse seed heads. */
    const float lean = rng.range(-.18f, .18f);
    const float h = rng.range(.80f, .95f);
    float px = .5f, py = .02f;
    for (int s = 0; s < 5; ++s) {
      const float t0 = (float)s / 5.f, t1 = (float)(s + 1) / 5.f;
      const float nx = .5f + lean * t1 + .04f * std::sin(t1 * 5.f);
      const float ny = .02f + h * t1;
      cv.stroke(px, py, nx, ny, .013f * (1.f - .6f * t0),
                .013f * (1.f - .6f * t1), dark);
      if (s >= 1 && s <= 3) {
        const float side = (s & 1) ? 1.f : -1.f;
        const float ang = side * rng.range(.55f, 1.05f);
        const float bl = rng.range(.14f, .26f);
        const float ex = nx + std::sin(ang) * bl;
        const float ey = ny + std::cos(ang) * bl;
        cv.stroke(nx, ny, ex, ey, .008f, .003f, straw);
        cv.stroke(ex, ey, ex + std::sin(ang) * .035f, ey + std::cos(ang) * .035f,
                  .012f, .004f, frost);
      }
      px = nx; py = ny;
    }
    cv.stroke(px, py, px + lean * .1f, std::min(.98f, py + .06f),
              .011f, .002f, straw);
  }
}

/* ── Solid geometry helpers (bark skeleton + snow load on upward faces) ── */
void appendTri(Mesh& m, Vec3 a, Vec3 b, Vec3 c, Vec3 n,
               Vec2 ua, Vec2 ub, Vec2 uc) {
  const uint32_t base = (uint32_t)m.pos.size();
  m.pos.push_back(a); m.pos.push_back(b); m.pos.push_back(c);
  m.nrm.push_back(n); m.nrm.push_back(n); m.nrm.push_back(n);
  m.uv.push_back(ua); m.uv.push_back(ub); m.uv.push_back(uc);
  m.idx.push_back(base); m.idx.push_back(base + 1); m.idx.push_back(base + 2);
}

Vec3 tiltDir(Vec3 dir, float angle, float azimuth) {
  Vec3 ref = std::fabs(dir.y) < .95f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
  Vec3 u = dir.cross(ref).normalized();
  Vec3 v = dir.cross(u);
  Vec3 side = u * std::cos(azimuth) + v * std::sin(azimuth);
  return (dir * std::cos(angle) + side * std::sin(angle)).normalized();
}

/* Open 6-sided tapered branch tube, CCW outward. */
void appendSegment(Mesh& m, Vec3 a, Vec3 b, float r0, float r1) {
  const Vec3 d = b - a;
  const float len = d.length();
  if (len < 1e-4f) return;
  const Vec3 dir = d / len;
  const Vec3 ref = std::fabs(dir.y) < .95f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
  const Vec3 u = dir.cross(ref).normalized();
  const Vec3 v = dir.cross(u).normalized();
  constexpr int S = 6;
  Vec3 p0[S], p1[S], n0[S], n1[S];
  for (int j = 0; j < S; ++j) {
    const float ang = kTwoPi * (float)j / (float)S;
    Vec3 rad = u * std::cos(ang) + v * std::sin(ang);
    p0[j] = a + rad * r0; p1[j] = b + rad * r1;
    n0[j] = n1[j] = rad;
  }
  for (int j = 0; j < S; ++j) {
    const int k = (j + 1) % S;
    /* Ensure CCW outward normal by testing against the radial direction. */
    Vec3 n = (p1[j] - p0[j]).cross(p0[k] - p0[j]).normalized();
    Vec2 uv0{(float)j / S, 0.f}, uv1{(float)(j + 1) / S, 0.f};
    Vec2 uv2{(float)(j + 1) / S, 1.f}, uv3{(float)j / S, 1.f};
    if (n.dot(n0[j] + n0[k]) < 0.f) {
      appendTri(m, p0[j], p0[k], p1[k], -n, uv0, uv1, uv2);
      appendTri(m, p0[j], p1[k], p1[j], -n, uv0, uv2, uv3);
    } else {
      appendTri(m, p0[j], p1[k], p0[k], n, uv0, uv2, uv1);
      appendTri(m, p0[j], p1[j], p1[k], n, uv0, uv3, uv2);
    }
  }
}

void appendUpTri(Mesh& m, Vec3 a, Vec3 b, Vec3 c,
                 Vec2 ua, Vec2 ub, Vec2 uc) {
  Vec3 n = (b - a).cross(c - a).normalized();
  if (n.y < 0.f) {
    std::swap(b, c); std::swap(ub, uc); n = -n;
  }
  appendTri(m, a, b, c, n, ua, ub, uc);
}

void appendDownTri(Mesh& m, Vec3 a, Vec3 b, Vec3 c,
                   Vec2 ua, Vec2 ub, Vec2 uc) {
  Vec3 n = (b - a).cross(c - a).normalized();
  if (n.y > 0.f) {
    std::swap(b, c); std::swap(ub, uc); n = -n;
  }
  appendTri(m, a, b, c, n, ua, ub, uc);
}

/* One folded drooping conifer bough (author's 4-tri V card + underside skin
   + narrow snow load strip on the upward wings). `snowLoad` selects whether
   the upper face carries cool snow PBR (mat 4) or stays dark needle (mat 6). */
void appendBough(Mesh& bark, Mesh& snow, std::vector<float>& cards,
                 Vec3 base, Vec3 dir, float len, float wid,
                 float droopMax, float snowLoad, float phase) {
  Vec3 h{dir.x, 0.f, dir.z};
  if (h.length() < 1e-4f) h = Vec3{1, 0, 0};
  const Vec3 flat = h.normalized();
  const Vec3 side = Vec3{0, 1, 0}.cross(flat).normalized();
  const float droop = std::min(droopMax, .32f * len);
  auto corner = [&](float t, float s, float snowBand = 1.f) {
    const float wh = wid * .5f * snowBand *
                     (.42f + .58f * std::sin(kPi * std::min(1.f, .14f + t)));
    const float tip = (s > 0.f ? 1.f : -1.f) * .26f * wh;
    return base + flat * (len * t) + side * (wh * s) +
           Vec3{0, -droop * t * t + tip, 0};
  };
  const float ts[3] = {0.f, .55f, 1.f};
  const Vec2 uvs[3] = {{0, 0}, {.55f, 0}, {1, 0}};
  for (const float s : {-1.f, 1.f}) {
    for (int k = 0; k < 2; ++k) {
      const Vec3 a = corner(ts[k], 0.f), b = corner(ts[k], s);
      const Vec3 c = corner(ts[k + 1], 0.f), d = corner(ts[k + 1], s);
      /* Top needle face (mat6) + underside skin (mat6) so culling never
         reveals a hole when viewed from below. */
      appendUpTri(bark, a, b, c, uvs[k], uvs[k], uvs[k + 1]);
      appendUpTri(bark, b, d, c, uvs[k], uvs[k + 1], uvs[k + 1]);
      appendDownTri(bark, c, b, a, uvs[k + 1], uvs[k], uvs[k]);
      appendDownTri(bark, c, d, b, uvs[k + 1], uvs[k + 1], uvs[k]);
      /* Cool snow tint baked on upward-facing bough faces (mat4 snow PBR). */
      if (snowLoad > .12f) {
        const Vec3 sa = corner(ts[k], 0.f, .78f) + Vec3{0, .006f, 0};
        const Vec3 sb = corner(ts[k], s, .78f) + Vec3{0, .006f, 0};
        const Vec3 sc = corner(ts[k + 1], 0.f, .78f) + Vec3{0, .006f, 0};
        const Vec3 sd = corner(ts[k + 1], s, .78f) + Vec3{0, .010f, 0};
        appendUpTri(snow, sa, sb, sc, uvs[k], uvs[k], uvs[k + 1]);
        appendUpTri(snow, sb, sd, sc, uvs[k], uvs[k + 1], uvs[k + 1]);
      }
    }
  }
  /* w16 two clustered needle-card instances per bough (crossed/offset spray)
     with independent snow-frost and wind phase; both ride the single
     GPU-instanced FoliageSystem::Needles draw call. */
  const float yaw = std::atan2(flat.z, flat.x);
  pushFoliageInstance(cards, {base.x, base.y, base.z},
                      len, wid, yaw, snowLoad, phase);
  pushFoliageInstance(cards,
                      {base.x + flat.x * len * .18f, base.y + .035f,
                       base.z + flat.z * len * .18f},
                      len * .82f, wid * .86f, yaw + .34f,
                      clampf(snowLoad * .82f + .12f, 0.f, 1.f),
                      std::fmod(phase + .37f, 1.f));
}

/* Per-node deterministic substream (author's mixPath). */
inline uint64_t mixPath(uint64_t h) {
  h ^= h >> 16; h *= 0x7feb352dull; h ^= h >> 15;
  h *= 0x846ca68bull; h ^= h >> 16;
  return h;
}

void grow(Mesh& bark, Mesh& snow, std::vector<float>& cards,
          int tier, Vec3 pos, Vec3 dir, float len, float rad,
          int depth, uint64_t nodeHash, float H, float tierGap) {
  Rng rng(nodeHash ? nodeHash : 0x9E3779B9ull);
  const Vec3 end = pos + dir * len;
  const float topR = std::max(.006f * H, rad * (depth <= 1 ? .35f : .78f));
  appendSegment(bark, pos, end, rad, topR);

  /* Equalize Rng draws across tiers: the same roll + 3 draws happen at every
     node regardless of tier, so truncating depth cannot shift the stream. */
  const float roll = rng.f01();
  const float cardSize = rng.range(.85f, 1.15f);
  const float snowLoad = rng.f01();
  const float phase = rng.f01();
  (void)roll;

  /* Drooping folded boughs off this leader/branch stretch. Terminal nodes
     carry one outward spray so no bare pointed sticks poke out of the crown.
     At low depth, fan three boughs around the branch so the far silhouette
     still carries a full whorl (threepp hash decimation + ez-tree 3-LOD). */
  const float crownT = clampf(pos.y / H, 0.f, 1.f);
  const float profile = std::pow(1.f - crownT, .85f);
  const int nBoughs = (depth == 0) ? 1 : ((depth <= 1) ? 3 : 2);
  for (int b = 0; b < nBoughs; ++b) {
    const float az = kGolden * (float)(b + 1) + phase * kTwoPi;
    const float ang = lerpf(.95f, .52f, crownT) * cardSize;
    Vec3 bdir = tiltDir(dir, ang, az);
    bdir = (bdir + Vec3{0, -lerpf(.26f, .05f, crownT), 0}).normalized();
    const Vec3 bpos = (depth == 0) ? (end - dir * (len * .10f))
                                   : (pos + dir * (len * .22f));
    const float bl = len * (depth == 0 ? 1.20f
                                      : (depth <= 1 ? 1.75f : 1.35f)) * tierGap
                   * (.45f + .65f * profile);
    const float bw = bl * .56f;
    if (hash2((int)(nodeHash & 0xffffu), b, nodeHash >> 17u) > .06f)
      appendBough(bark, snow, cards, bpos, bdir, bl, bw,
                  bl * .30f, snowLoad * (.72f + .28f * phase), phase);
  }

  if (depth <= 0) return;

  /* 4 side branches + 1 upward continuation, golden angle + geotropism. */
  constexpr float kLenR[4] = {.62f, .66f, .70f, .64f};
  constexpr float kRadR[4] = {.55f, .58f, .60f, .72f};
  for (int i = 0; i < 4; ++i) {
    const float az = kGolden * (float)(rng.next32() % 1024u) + kGolden * (float)i;
    const float ang = (.48f + .10f * (float)i) * rng.range(.78f, 1.18f)
                    * (tier == 2 ? .82f : 1.f);
    Vec3 nd = tiltDir(dir, ang, az);
    nd = (nd + Vec3{0, .18f, 0}).normalized(); /* geotropism */
    const float nl = len * kLenR[i] * rng.range(.86f, 1.14f);
    const float nr = rad * kRadR[i];
    grow(bark, snow, cards, tier, end, nd, nl, nr, depth - 1,
         mixPath(nodeHash ^ (0x5101u + (uint64_t)i * 0x9E37u)), H, tierGap);
  }
  /* Dominant monopodial leader keeps the spire narrow and conifer-shaped. */
  Vec3 cont = (dir + Vec3{rng.range(-.08f, .08f) * (1.f - depth * .2f),
                          .16f, rng.range(-.08f, .08f) * (1.f - depth * .2f)}).normalized();
  grow(bark, snow, cards, tier, end, cont, len * .92f * rng.range(.92f, 1.06f),
       rad * .72f, depth - 1, mixPath(nodeHash ^ 0xC0FFEEu), H, tierGap);
}

} // namespace

Image makeNeedleCutoutAtlas(uint64_t seed) {
  /* w16: 256px cells (512x512 2x2 atlas) for soft antialiased needle edges */
  return paintAtlas(256, seed, paintNeedleCell);
}

Image makeGrassCutoutAtlas(uint64_t seed) {
  return paintAtlas(128, seed, paintGrassCell);
}

FractalTreeSet generateFractalTree(Rng& rng, float height) {
  const float H = std::max(height, .5f);
  /* Single 64-bit seed draw from caller's Rng, then private substreams. */
  const uint64_t seed = rng.next64() ^ 0x5E0A1E5C0FFEEull;
  FractalTreeSet out;

  for (int tier = 0; tier < kFractalTreeTiers; ++tier) {
    Mesh& bark = out.bark[tier];
    Mesh& snow = out.snow[tier];
    std::vector<float>& cards = out.needleCards[tier];
    bark.pos.reserve(tier == 0 ? 2400 : 900);
    bark.idx.reserve(tier == 0 ? 7200 : 2700);
    snow.pos.reserve(tier == 0 ? 1500 : 500);
    snow.idx.reserve(tier == 0 ? 4500 : 1500);
    Rng tr(seed ^ ((uint64_t)(tier + 1) * 0x9E3779B97F4A7C15ull));
    const float leanAz = tr.range(0.f, kTwoPi);
    const float lean = tr.range(.012f, .038f) * H;
    const Vec3 start{0, -.06f * H, 0};
    const Vec3 dir{std::cos(leanAz) * lean / H, 1.f,
                   std::sin(leanAz) * lean / H};
    const float len = H * .285f;
    const float rad = H * .036f;
    const int depth = 3 - tier;         /* 3 / 2 / 1 */
    const float tierGap = 1.f + .28f * (float)tier;
    grow(bark, snow, cards, tier, start, dir.normalized(), len, rad,
         depth, 0xACED0B01ull ^ seed, H, tierGap);
  }
  return out;
}

} // namespace aa
