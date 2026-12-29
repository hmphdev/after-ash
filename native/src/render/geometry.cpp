#include "render/geometry.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

namespace aa {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kTwoPi = 2.0f * kPi;

// World-space UV tile sizes: metres of geometry spanned by one texture
// tile (UV span 1.0). Textures upload with REPEAT wrap, so UVs > 1 tile
// correctly; this keeps texel density roughly world-consistent instead
// of stretching a single 0..1 tile over every primitive.
constexpr float kStoneWoodTile = 1.8f;  // stone/wood: ~1.8m per brick/block tile
constexpr float kGroundTile = 6.0f;     // ground dirt/grass: repeat every 6m
constexpr float kRockTile = 2.5f;       // rock/sphere: every 2.5m of arc

uint32_t pushVert(Mesh& m, const Vec3& p, const Vec3& n, const Vec2& uv) {
  m.pos.push_back(p);
  m.nrm.push_back(n);
  m.uv.push_back(uv);
  return static_cast<uint32_t>(m.pos.size() - 1);
}

void pushTri(Mesh& m, uint32_t a, uint32_t b, uint32_t c) {
  m.idx.push_back(a);
  m.idx.push_back(b);
  m.idx.push_back(c);
}

// Skip zero-area triangles (duplicated pole/apex vertices coincide).
void pushTriChecked(Mesh& m, uint32_t a, uint32_t b, uint32_t c) {
  auto same = [](const Vec3& p, const Vec3& q) {
    return p.x == q.x && p.y == q.y && p.z == q.z;
  };
  if (same(m.pos[a], m.pos[b]) || same(m.pos[b], m.pos[c]) || same(m.pos[a], m.pos[c]))
    return;
  pushTri(m, a, b, c);
}

}  // namespace

Mesh makeBox(float w, float h, float d) {
  Mesh m;
  const float hw = w * 0.5f, hh = h * 0.5f, hd = d * 0.5f;
  auto halfAlong = [&](const Vec3& axis) {
    return std::fabs(axis.x) > 0.5f ? hw : (std::fabs(axis.y) > 0.5f ? hh : hd);
  };
  struct FaceDef { Vec3 n; Vec3 u; };
  const FaceDef faces[] = {
    {{0, 0, 1}, {1, 0, 0}},    // +Z
    {{0, 0, -1}, {-1, 0, 0}},  // -Z
    {{1, 0, 0}, {0, 0, -1}},   // +X
    {{-1, 0, 0}, {0, 0, 1}},   // -X
    {{0, 1, 0}, {1, 0, 0}},    // +Y
    {{0, -1, 0}, {1, 0, 0}},   // -Y
  };
  // Corners CCW seen from outside: BL, BR, TR, TL.
  const float su[] = {-1.f, 1.f, 1.f, -1.f};
  const float sv[] = {-1.f, -1.f, 1.f, 1.f};
  for (const FaceDef& f : faces) {
    const Vec3 v = f.n.cross(f.u);  // u x v == n
    const Vec3 center = f.n * halfAlong(f.n);
    const float hu = halfAlong(f.u), hv = halfAlong(v);
    uint32_t base = static_cast<uint32_t>(m.pos.size());
    for (int i = 0; i < 4; ++i) {
      Vec3 p = center + f.u * (su[i] * hu) + v * (sv[i] * hv);
      // Per-face world-planar UV (span = faceDim / T) so stone/wood brick
      // density is independent of box size. Same corner order as before.
      const Vec2 uv{(su[i] * hu) / kStoneWoodTile, (sv[i] * hv) / kStoneWoodTile};
      pushVert(m, p, f.n, uv);
    }
    pushTri(m, base + 0, base + 1, base + 2);
    pushTri(m, base + 0, base + 2, base + 3);
  }
  return m;
}

Mesh makeCylinder(float rTop, float rBottom, float h, int seg, bool openEnded) {
  Mesh m;
  seg = std::max(seg, 1);
  const float hh = h * 0.5f;
  const float slope = (h != 0.0f) ? (rTop - rBottom) / h : 0.0f;  // dr/dy
  const int cols = seg + 1;
  // World-scale side UV: u wraps by mid-circumference/T (seam column
  // i==seg lands at u == full wrap, same position as i==0), v by height.
  const float rMid = 0.5f * (rTop + rBottom);
  const float sideWrap = kTwoPi * rMid / kStoneWoodTile;
  // Side rows: bottom then top, duplicated seam column for UV wrap.
  for (int i = 0; i < cols; ++i) {
    const float th = kTwoPi * static_cast<float>(i) / static_cast<float>(seg);
    const float c = std::cos(th), s = std::sin(th);
    const Vec3 n = Vec3{c, -slope, s}.normalized();
    const float t = static_cast<float>(i) / static_cast<float>(seg);
    const float u = t * sideWrap;
    const float vBot = (-hh) / kStoneWoodTile;
    const float vTop = (-hh + h) / kStoneWoodTile;
    pushVert(m, {c * rBottom, -hh, s * rBottom}, n, {u, vBot});
    pushVert(m, {c * rTop, hh, s * rTop}, n, {u, vTop});
  }
  for (int i = 0; i < seg; ++i) {
    // Verts are interleaved (bottom, top) per column.
    const uint32_t b0 = static_cast<uint32_t>(2 * i);
    const uint32_t t0 = b0 + 1;
    const uint32_t b1 = b0 + 2;
    const uint32_t t1 = b0 + 3;
    pushTriChecked(m, b0, t0, b1);
    pushTriChecked(m, b1, t0, t1);
  }
  (void)cols;

  auto addCap = [&](float r, float y, bool top) {
    const Vec3 n{0, top ? 1.0f : -1.0f, 0};
    // Planar cap UV in world units (same scheme as disc/ground) so the cap
    // texel density matches the side; 0.5 offset keeps former centre UV.
    const uint32_t center = pushVert(m, {0, y, 0}, n, {0.5f, 0.5f});
    std::vector<uint32_t> rim;
    rim.reserve(static_cast<size_t>(seg));
    for (int i = 0; i < seg; ++i) {
      const float th = kTwoPi * static_cast<float>(i) / static_cast<float>(seg);
      const float c = std::cos(th), s = std::sin(th);
      const Vec3 p{c * r, y, s * r};
      const Vec2 uv{0.5f + p.x / kStoneWoodTile, 0.5f - p.z / kStoneWoodTile};
      rim.push_back(pushVert(m, p, n, uv));
    }
    for (int i = 0; i < seg; ++i) {
      const uint32_t cur = rim[static_cast<size_t>(i)];
      const uint32_t nxt = rim[static_cast<size_t>((i + 1) % seg)];
      if (top) pushTri(m, center, nxt, cur);   // +Y
      else     pushTri(m, center, cur, nxt);   // -Y
    }
  };
  if (!openEnded) {
    if (rTop > 1e-6f) addCap(rTop, hh, true);
    if (rBottom > 1e-6f) addCap(rBottom, -hh, false);
  }
  return m;
}

Mesh makeSphere(float r, int wSeg, int hSeg) {
  Mesh m;
  wSeg = std::max(wSeg, 1);
  hSeg = std::max(hSeg, 1);
  const int cols = wSeg + 1;
  for (int iy = 0; iy <= hSeg; ++iy) {
    const float phi = kPi * static_cast<float>(iy) / static_cast<float>(hSeg);
    const float sp = std::sin(phi), cp = std::cos(phi);
    for (int ix = 0; ix <= wSeg; ++ix) {
      const float th = kTwoPi * static_cast<float>(ix) / static_cast<float>(wSeg);
      const Vec3 dir{sp * std::cos(th), cp, sp * std::sin(th)};
      // Arc-length UV: full longitude wrap = 2πr/T tiles (seam column on
      // both ends), pole-to-pole = πr/T tiles. Equator-true density.
      const float lon01 = static_cast<float>(ix) / static_cast<float>(wSeg);
      const float lat01 = 1.0f - static_cast<float>(iy) / static_cast<float>(hSeg);
      const float u = lon01 * (kTwoPi * r / kRockTile);
      const float v = lat01 * (kPi * r / kRockTile);
      pushVert(m, dir * r, dir, {u, v});
    }
  }
  for (int iy = 0; iy < hSeg; ++iy) {
    for (int ix = 0; ix < wSeg; ++ix) {
      const uint32_t a = static_cast<uint32_t>(iy * cols + ix);
      const uint32_t b = a + 1;
      const uint32_t c = a + static_cast<uint32_t>(cols);
      const uint32_t d = c + 1;
      if (iy == 0) {
        pushTriChecked(m, a, d, c);  // top pole fan (a coincides with pole)
      } else if (iy == hSeg - 1) {
        pushTriChecked(m, a, b, c);  // bottom pole fan (c coincides with pole)
      } else {
        pushTriChecked(m, a, b, c);
        pushTriChecked(m, b, d, c);
      }
    }
  }
  return m;
}

Mesh makeCone(float r, float h, int seg, bool openEnded) {
  return makeCylinder(0.0f, r, h, seg, openEnded);
}

Mesh makeTorus(float R, float r, int radSeg, int tubSeg) {
  Mesh m;
  radSeg = std::max(radSeg, 1);
  tubSeg = std::max(tubSeg, 1);
  const int cols = radSeg + 1;
  for (int i = 0; i <= tubSeg; ++i) {
    const float u = kTwoPi * static_cast<float>(i) / static_cast<float>(tubSeg);
    const float cu = std::cos(u), su = std::sin(u);
    for (int j = 0; j <= radSeg; ++j) {
      const float v = kTwoPi * static_cast<float>(j) / static_cast<float>(radSeg);
      const float cv = std::cos(v), sv = std::sin(v);
      const float ring = R + r * cv;
      const Vec3 p{ring * cu, r * sv, ring * su};
      const Vec3 n{cv * cu, sv, cv * su};
      // Arc-length UV: U wraps the main ring (2πR/T tiles), V wraps the
      // tube (2πr/T tiles). Seam rows/columns land on the full wrap.
      const float U = (static_cast<float>(i) / static_cast<float>(tubSeg)) *
                      (kTwoPi * R / kStoneWoodTile);
      const float V = (static_cast<float>(j) / static_cast<float>(radSeg)) *
                      (kTwoPi * r / kStoneWoodTile);
      pushVert(m, p, n, {U, V});
    }
  }
  for (int i = 0; i < tubSeg; ++i) {
    for (int j = 0; j < radSeg; ++j) {
      const uint32_t a = static_cast<uint32_t>(i * cols + j);
      const uint32_t b = a + static_cast<uint32_t>(cols);
      const uint32_t c = a + 1;
      const uint32_t d = b + 1;
      pushTri(m, a, c, b);
      pushTri(m, b, c, d);
    }
  }
  return m;
}

Mesh makePlane(float w, float d) {
  Mesh m;
  const Vec3 n{0, 1, 0};
  // Plane UVs in ground tiles: one tile per kGroundTile metres across the
  // span (90m plane => 15 tiles). Formula keeps the 0..1 corner mapping,
  // scaled: (0.5 + x/w) * (w/T), (0.5 - z/d) * (d/T) — v grows toward -Z.
  auto planeUV = [&](float x, float z) {
    return Vec2{(0.5f + (w != 0.0f ? x / w : 0.0f)) * (w / kGroundTile),
                (0.5f - (d != 0.0f ? z / d : 0.0f)) * (d / kGroundTile)};
  };
  pushVert(m, {-w * 0.5f, 0, d * 0.5f}, n, planeUV(-w * 0.5f, d * 0.5f));
  pushVert(m, {w * 0.5f, 0, d * 0.5f}, n, planeUV(w * 0.5f, d * 0.5f));
  pushVert(m, {w * 0.5f, 0, -d * 0.5f}, n, planeUV(w * 0.5f, -d * 0.5f));
  pushVert(m, {-w * 0.5f, 0, -d * 0.5f}, n, planeUV(-w * 0.5f, -d * 0.5f));
  pushTri(m, 0, 1, 2);
  pushTri(m, 0, 2, 3);
  return m;
}

Mesh makeDisc(float r, int seg) {
  Mesh m;
  seg = std::max(seg, 1);
  const Vec3 n{0, 1, 0};
  pushVert(m, {0, 0, 0}, n, {0.5f, 0.5f});
  for (int i = 0; i < seg; ++i) {
    const float th = kTwoPi * static_cast<float>(i) / static_cast<float>(seg);
    const float c = std::cos(th), s = std::sin(th);
    // Planar from local x/z on the ground tile (matches makePlane), so a
    // disc laid on the ground tiles seamlessly with it. v grows toward -Z.
    const Vec2 uv{0.5f + (r * c) / kGroundTile, 0.5f - (r * s) / kGroundTile};
    pushVert(m, {r * c, 0, r * s}, n, uv);
  }
  for (int i = 0; i < seg; ++i) {
    const uint32_t cur = 1u + static_cast<uint32_t>(i);
    const uint32_t nxt = 1u + static_cast<uint32_t>((i + 1) % seg);
    pushTri(m, 0, nxt, cur);  // +Y
  }
  return m;
}

Mesh makeQuad() {
  Mesh m;
  const Vec3 n{0, 0, 1};
  pushVert(m, {-0.5f, -0.5f, 0}, n, {0, 0});
  pushVert(m, {0.5f, -0.5f, 0}, n, {1, 0});
  pushVert(m, {0.5f, 0.5f, 0}, n, {1, 1});
  pushVert(m, {-0.5f, 0.5f, 0}, n, {0, 1});
  pushTri(m, 0, 1, 2);
  pushTri(m, 0, 2, 3);
  return m;
}

Mesh makeRock(float r, Rng& rng, float flattenY) {
  const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
  const Vec3 raw[12] = {
    {-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0},
    {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t},
    {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1},
  };
  Vec3 unit[12];
  for (int i = 0; i < 12; ++i) unit[i] = raw[i].normalized();

  int faces[20][3] = {
    {0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11},
    {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
    {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9},
    {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1},
  };
  // Guarantee outward winding regardless of table convention.
  for (auto& f : faces) {
    const Vec3& a = unit[f[0]];
    const Vec3& b = unit[f[1]];
    const Vec3& c = unit[f[2]];
    if ((b - a).cross(c - a).dot(a + b + c) < 0.0f) std::swap(f[1], f[2]);
  }

  // Subdivide once (detail 1), expanded per-face like the source geometry.
  std::vector<Vec3> base;
  base.reserve(240);
  auto mid = [&](int i, int j) { return (unit[i] + unit[j]).normalized(); };
  for (const auto& f : faces) {
    const Vec3 a = unit[f[0]], b = unit[f[1]], c = unit[f[2]];
    const Vec3 ab = mid(f[0], f[1]), bc = mid(f[1], f[2]), ca = mid(f[2], f[0]);
    const Vec3 tris[4][3] = {{a, ab, ca}, {b, bc, ab}, {c, ca, bc}, {ab, bc, ca}};
    for (const auto& tri : tris)
      for (const Vec3& v : tri) base.push_back(v * r);
  }

  // Displace by quantized normalized direction so duplicated verts of the
  // same direction share one scale and the mesh cannot tear.
  using Key = std::array<long long, 3>;
  auto keyOf = [](const Vec3& d) {
    return Key{std::llround(d.x * 1000.0f), std::llround(d.y * 1000.0f),
               std::llround(d.z * 1000.0f)};
  };
  Mesh m;
  const size_t nv = base.size();
  m.pos.resize(nv);
  m.nrm.assign(nv, Vec3{});
  m.uv.resize(nv);
  m.idx.reserve(nv);
  std::map<Key, float> displace;
  for (size_t i = 0; i < nv; ++i) {
    const Vec3 dir = base[i].normalized();
    const Key key = keyOf(dir);
    auto it = displace.find(key);
    if (it == displace.end()) it = displace.emplace(key, rng.range(0.78f, 1.18f)).first;
    Vec3 p = dir * (r * it->second);
    p.y = std::max(p.y * flattenY, -r * 0.25f);
    m.pos[i] = p;
    // Direction-spherical UV (existing scheme) scaled by (3,2): the old
    // 0..1 spherical tile stretched one rock texture over the whole rock.
    // x3/x2 approximates the 2.5m rock tile at typical rock radii
    // (2πr/2.5 ≈ 3 near r≈1.2m). Pure function of the direction => verts
    // duplicated at the same direction keep identical UVs (no tearing).
    const float u = (0.5f + std::atan2(dir.z, dir.x) / kTwoPi) * 3.0f;
    const float v = (0.5f + std::asin(clampf(dir.y, -1.0f, 1.0f)) / kPi) * 2.0f;
    m.uv[i] = {u, v};
    m.idx.push_back(static_cast<uint32_t>(i));
  }

  // Flat normals: verts are expanded per face, so all three verts of a
  // triangle share that triangle's geometric face normal (faceted rock).
  for (size_t f = 0; f + 2 < nv; f += 3) {
    const Vec3 fn =
        (m.pos[f + 1] - m.pos[f]).cross(m.pos[f + 2] - m.pos[f]).normalized();
    m.nrm[f] = fn;
    m.nrm[f + 1] = fn;
    m.nrm[f + 2] = fn;
  }
  return m;
}

namespace {  // convex half-space chipping helpers for the new primitives

struct ClipPlane { Vec3 n; float d; };  // keep dot(n, p) <= d

inline Vec3 scale3(const Vec3& v, float sx, float sy, float sz) {
  return {v.x * sx, v.y * sy, v.z * sz};
}

bool nearPt(const Vec3& a, const Vec3& b, float tol) {
  return (a - b).length() <= tol;
}

// Sutherland-Hodgman clip of one CCW-outward convex face polygon.
std::vector<Vec3> clipFace(const std::vector<Vec3>& poly, const ClipPlane& pl) {
  std::vector<Vec3> out;
  out.reserve(poly.size() + 2);
  const int n = static_cast<int>(poly.size());
  for (int i = 0; i < n; ++i) {
    const Vec3& A = poly[i];
    const Vec3& B = poly[static_cast<size_t>((i + 1) % n)];
    const float da = pl.n.dot(A) - pl.d;
    const float db = pl.n.dot(B) - pl.d;
    const bool inA = da <= 1e-6f;
    const bool inB = db <= 1e-6f;
    if (inA) out.push_back(A);
    if (inA != inB) {
      const float den = da - db;
      const float t = (std::fabs(den) > 1e-12f) ? clampf(da / den, 0.0f, 1.0f) : 0.0f;
      out.push_back(A + (B - A) * t);
    }
  }
  std::vector<Vec3> clean;
  for (const Vec3& p : out)
    if (clean.empty() || !nearPt(clean.back(), p, 1e-5f)) clean.push_back(p);
  if (clean.size() > 1 && nearPt(clean.front(), clean.back(), 1e-5f)) clean.pop_back();
  return clean;
}

// Clip a convex polyhedron (list of CCW-outward face polygons) and add the
// newly exposed flat cap polygon. Since every plane keeps the origin inside
// (d > 0), the result stays non-empty, convex and outward-wound.
void clipPolyhedron(std::vector<std::vector<Vec3>>& faces, const ClipPlane& pl) {
  const float tol = 1e-5f * std::max(1.0f, std::fabs(pl.d));
  std::vector<std::vector<Vec3>> next;
  std::vector<Vec3> onPlane;
  for (const auto& f : faces) {
    auto cf = clipFace(f, pl);
    if (cf.size() >= 3) next.push_back(cf);
    for (const Vec3& p : cf)
      if (std::fabs(pl.n.dot(p) - pl.d) <= tol) onPlane.push_back(p);
  }
  std::vector<Vec3> ring;
  for (const Vec3& p : onPlane) {
    bool dup = false;
    for (const Vec3& q : ring)
      if (nearPt(p, q, tol)) { dup = true; break; }
    if (!dup) ring.push_back(p);
  }
  if (ring.size() >= 3) {
    Vec3 ctr{0, 0, 0};
    for (const Vec3& p : ring) ctr += p;
    ctr = ctr / static_cast<float>(ring.size());
    // u x v == pl.n, so increasing atan2 angle is CCW seen from outside.
    const Vec3 helper = (std::fabs(pl.n.y) < 0.9f) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    const Vec3 u = (helper - pl.n * pl.n.dot(helper)).normalized();
    const Vec3 v = pl.n.cross(u);
    std::sort(ring.begin(), ring.end(), [&](const Vec3& a, const Vec3& b) {
      return std::atan2((a - ctr).dot(v), (a - ctr).dot(u)) <
             std::atan2((b - ctr).dot(v), (b - ctr).dot(u));
    });
    next.push_back(ring);
  }
  if (!next.empty()) faces.swap(next);
}

float supportOf(const std::vector<std::vector<Vec3>>& faces, const Vec3& n) {
  float best = -1e30f;
  for (const auto& f : faces)
    for (const Vec3& p : f) best = std::max(best, n.dot(p));
  return best;
}

Vec3 randDir(Rng& rng) {
  const float z = rng.range(-1.0f, 1.0f);
  const float th = rng.range(0.0f, kTwoPi);
  const float r = std::sqrt(std::max(0.0f, 1.0f - z * z));
  return {r * std::cos(th), z, r * std::sin(th)};
}

std::vector<std::vector<Vec3>> boxFaces(float w, float h, float d) {
  const float hw = w * 0.5f, hh = h * 0.5f, hd = d * 0.5f;
  auto halfAlong = [&](const Vec3& a) {
    return std::fabs(a.x) * hw + std::fabs(a.y) * hh + std::fabs(a.z) * hd;
  };
  struct FaceDef { Vec3 n; Vec3 u; };
  const FaceDef defs[] = {
    {{0, 0, 1}, {1, 0, 0}}, {{0, 0, -1}, {-1, 0, 0}},
    {{1, 0, 0}, {0, 0, -1}}, {{-1, 0, 0}, {0, 0, 1}},
    {{0, 1, 0}, {1, 0, 0}}, {{0, -1, 0}, {1, 0, 0}},
  };
  const float su[] = {-1.f, 1.f, 1.f, -1.f};
  const float sv[] = {-1.f, -1.f, 1.f, 1.f};
  std::vector<std::vector<Vec3>> faces;
  faces.reserve(6);
  for (const FaceDef& f : defs) {
    const Vec3 v = f.n.cross(f.u);
    const Vec3 center = f.n * halfAlong(f.n);
    const float hu = halfAlong(f.u), hv = halfAlong(v);
    std::vector<Vec3> poly;
    for (int i = 0; i < 4; ++i)
      poly.push_back(center + f.u * (su[i] * hu) + v * (sv[i] * hv));
    faces.push_back(poly);
  }
  return faces;
}

std::vector<std::vector<Vec3>> icoFaces(float r, float sx, float sy, float sz) {
  const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;
  const Vec3 raw[12] = {
    {-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0},
    {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t},
    {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1},
  };
  Vec3 unit[12];
  for (int i = 0; i < 12; ++i) unit[i] = scale3(raw[i].normalized(), sx, sy, sz) * r;
  int tri[20][3] = {
    {0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11},
    {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
    {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9},
    {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1},
  };
  std::vector<std::vector<Vec3>> faces;
  faces.reserve(20);
  for (auto& f : tri) {
    const Vec3& a = unit[f[0]];
    const Vec3& b = unit[f[1]];
    const Vec3& c = unit[f[2]];
    if ((b - a).cross(c - a).dot(a + b + c) < 0.0f) std::swap(f[1], f[2]);
    faces.push_back({unit[f[0]], unit[f[1]], unit[f[2]]});
  }
  return faces;
}

enum class UVKind { Planar, Spherical };

// Fan-triangulate convex faces with crisp flat normals and duplicated verts.
Mesh emitPolyhedron(const std::vector<std::vector<Vec3>>& faces, UVKind kind,
                    float w, float h, float d) {
  Mesh m;
  const float iw = 1.0f / std::max(w, 1e-4f);
  const float ih = 1.0f / std::max(h, 1e-4f);
  const float id = 1.0f / std::max(d, 1e-4f);
  for (auto face : faces) {
    if (face.size() < 3) continue;
    Vec3 ctr{0, 0, 0};
    for (const Vec3& p : face) ctr += p;
    ctr = ctr / static_cast<float>(face.size());
    Vec3 fn{0, 0, 0};
    for (size_t i = 0; i < face.size(); ++i)
      fn += (face[i] - ctr).cross(face[(i + 1) % face.size()] - ctr);
    if (fn.length() < 1e-9f) continue;
    fn = fn.normalized();
    if (fn.dot(ctr) < 0.0f) { std::reverse(face.begin(), face.end()); fn = -fn; }
    const uint32_t base = static_cast<uint32_t>(m.pos.size());
    for (const Vec3& p : face) {
      Vec2 uv;
      if (kind == UVKind::Spherical) {
        const Vec3 dir = p.normalized();
        uv = {0.5f + std::atan2(dir.z, dir.x) / kTwoPi,
              0.5f + std::asin(clampf(dir.y, -1.0f, 1.0f)) / kPi};
      } else {
        const float ax = std::fabs(fn.x), ay = std::fabs(fn.y), az = std::fabs(fn.z);
        if (ay >= ax && ay >= az)
          uv = {clampf(0.5f + p.x * iw, 0.0f, 1.0f), clampf(0.5f + p.z * id, 0.0f, 1.0f)};
        else if (ax >= az)
          uv = {clampf(0.5f + p.z * id, 0.0f, 1.0f), clampf(0.5f + p.y * ih, 0.0f, 1.0f)};
        else
          uv = {clampf(0.5f + p.x * iw, 0.0f, 1.0f), clampf(0.5f + p.y * ih, 0.0f, 1.0f)};
      }
      pushVert(m, p, fn, uv);
    }
    for (size_t i = 1; i + 1 < face.size(); ++i)
      pushTri(m, base, base + static_cast<uint32_t>(i), base + static_cast<uint32_t>(i) + 1);
  }
  return m;
}

}  // namespace

Mesh makeShatteredSlab(Rng& rng, float w, float h, float d, int segs) {
  w = std::fmax(std::fabs(w), 1e-3f);
  h = std::fmax(std::fabs(h), 1e-3f);
  d = std::fmax(std::fabs(d), 1e-3f);
  segs = std::max(2, std::min(16, segs));
  auto faces = boxFaces(w, h, d);
  for (int i = 0; i < segs; ++i) {
    Vec3 n;
    float frac;
    if (i == 0 && segs >= 5) {
      // angled fracture plane across the broad face: splits it into
      // inconsistent facets instead of leaving a pristine box top.
      n = Vec3{rng.range(-0.7f, 0.7f), rng.range(0.75f, 1.0f),
               rng.range(-0.7f, 0.7f)}.normalized();
      frac = rng.range(0.72f, 0.90f);
    } else if (i < std::min(segs, 4)) {
      // chipped corners / vertical edges
      n = Vec3{rng.sign() * rng.range(0.55f, 1.0f), rng.range(-0.45f, 0.45f),
               rng.sign() * rng.range(0.55f, 1.0f)}.normalized();
      frac = rng.range(0.58f, 0.88f);
    } else if (i < std::min(segs, 8)) {
      // beveled rims with inconsistent slope per facet
      n = Vec3{rng.range(-1.0f, 1.0f), rng.sign() * rng.range(0.45f, 0.95f),
               rng.range(-1.0f, 1.0f)}.normalized();
      frac = rng.range(0.68f, 0.90f);
    } else {
      n = randDir(rng);
      frac = rng.range(0.66f, 0.90f);
    }
    const float sup = supportOf(faces, n);
    if (sup < 1e-5f) continue;
    clipPolyhedron(faces, {n, sup * frac});
  }
  // Mostly flat underside so slabs seat cleanly in rubble / snow.
  clipPolyhedron(faces, {{0, -1, 0}, h * 0.5f * rng.range(0.92f, 1.0f)});
  return emitPolyhedron(faces, UVKind::Planar, w, h, d);
}

Mesh makeShatteredSlab(float w, float h, float d, int segs, Rng& rng) {
  return makeShatteredSlab(rng, w, h, d, segs);
}

Mesh makeTatteredBanner(Rng& rng, float w, float h) {
  w = std::fmax(std::fabs(w), 1e-3f);
  h = std::fmax(std::fabs(h), 1e-3f);
  constexpr int kCols = 8, kRows = 10;
  const float waveAmp = std::min(w, h) * 0.085f;
  const float waveFreq = rng.range(1.15f, 2.1f);
  const float phase = rng.range(0.0f, kTwoPi);
  const float phase2 = rng.range(0.0f, kTwoPi);
  float tatter[kCols + 1];
  for (int ix = 0; ix <= kCols; ++ix) {
    // Alternating deep tears and shallow teeth along the bottom hem.
    const float tear = (ix % 2 == 0) ? rng.range(0.02f, 0.09f) : rng.range(0.11f, 0.27f);
    tatter[ix] = h * tear;
  }
  Mesh m;
  m.pos.reserve(static_cast<size_t>((kCols + 1) * (kRows + 1)));
  m.nrm.reserve(m.pos.capacity());
  m.uv.reserve(m.pos.capacity());
  m.idx.reserve(static_cast<size_t>(kCols * kRows * 6));
  for (int iy = 0; iy <= kRows; ++iy) {
    const float v = static_cast<float>(iy) / static_cast<float>(kRows);
    const float hang = 1.0f - v;  // 0 at pinned top, 1 at loose hem
    for (int ix = 0; ix <= kCols; ++ix) {
      const float u = static_cast<float>(ix) / static_cast<float>(kCols);
      float x = (u - 0.5f) * w;
      // Hem cut rises toward the torn column, decaying smoothly so rows
      // never invert (dy/dv >= h - 1.5 * 0.27h > 0).
      const float y = (v - 0.5f) * h + tatter[ix] * std::pow(hang, 1.5f);
      if (ix == 0) x += w * 0.025f * std::sin(v * 9.0f + phase) * hang;
      if (ix == kCols) x -= w * 0.025f * std::sin(v * 7.0f + phase2) * hang;
      const float z = waveAmp * hang *
          (0.7f * std::sin(u * waveFreq * kPi + v * 2.2f + phase) +
           0.3f * std::sin(u * waveFreq * kTwoPi - v * 3.1f + phase2));
      pushVert(m, {x, y, z}, {0, 0, 1}, {u, v});
    }
  }
  const int stride = kCols + 1;
  for (int iy = 0; iy < kRows; ++iy) {
    for (int ix = 0; ix < kCols; ++ix) {
      const uint32_t a = static_cast<uint32_t>(iy * stride + ix);
      const uint32_t b = a + 1;
      const uint32_t c = a + static_cast<uint32_t>(stride);
      const uint32_t d = c + 1;
      pushTri(m, a, b, c);  // CCW front (+Z)
      pushTri(m, b, d, c);
    }
  }
  // Smooth cloth normals accumulated from the wind-waved quads.
  std::vector<Vec3> acc(m.pos.size(), Vec3{0, 0, 0});
  for (size_t i = 0; i + 2 < m.idx.size(); i += 3) {
    const Vec3& p0 = m.pos[m.idx[i]];
    const Vec3& p1 = m.pos[m.idx[i + 1]];
    const Vec3& p2 = m.pos[m.idx[i + 2]];
    const Vec3 fn = (p1 - p0).cross(p2 - p0);
    acc[m.idx[i]] += fn;
    acc[m.idx[i + 1]] += fn;
    acc[m.idx[i + 2]] += fn;
  }
  for (size_t i = 0; i < m.nrm.size(); ++i) {
    const float l = acc[i].length();
    m.nrm[i] = (l > 1e-9f) ? acc[i] / l : Vec3{0, 0, 1};
  }
  return m;
}

Mesh makeTatteredBanner(float w, float h, Rng& rng) {
  return makeTatteredBanner(rng, w, h);
}

Mesh makeShardRock(Rng& rng, float r, float flattenY) {
  r = std::fmax(std::fabs(r), 1e-3f);
  flattenY = clampf(flattenY, 0.15f, 2.0f);
  const float sx = rng.range(0.88f, 1.24f);
  const float sy = flattenY * rng.range(0.86f, 1.06f);
  const float sz = rng.range(0.88f, 1.24f);
  auto faces = icoFaces(r, sx, sy, sz);
  const int cuts = rng.irange(4, 7);
  for (int i = 0; i < cuts; ++i) {
    const Vec3 n = randDir(rng);
    const float sup = supportOf(faces, n);
    if (sup < 1e-5f) continue;
    clipPolyhedron(faces, {n, sup * rng.range(0.66f, 0.90f)});
  }
  // Crisp flat underside, analogous to makeRock's bottom clamp.
  clipPolyhedron(faces, {{0, -1, 0}, r * 0.28f});
  return emitPolyhedron(faces, UVKind::Spherical, 2.0f * r, 2.0f * r, 2.0f * r);
}

Mesh makeShardRock(float r, Rng& rng, float flattenY) {
  return makeShardRock(rng, r, flattenY);
}

/* ---- w16 modular high-detail helpers (additive; existing APIs unchanged) ---- */

Mesh makeChippedAshlar(Rng& rng, float w, float h, float d, int chips) {
  w = std::fmax(std::fabs(w), 1e-3f);
  h = std::fmax(std::fabs(h), 1e-3f);
  d = std::fmax(std::fabs(d), 1e-3f);
  chips = std::max(2, std::min(16, chips));
  auto faces = boxFaces(w, h, d);
  /* Corner chips: oblique planes knocking off individual block corners while
     leaving the broad top/bottom bearing faces mostly intact for stacking. */
  const int corners = std::min(chips, 6);
  for (int i = 0; i < corners; ++i) {
    const Vec3 n = Vec3{rng.sign() * rng.range(.55f, 1.0f),
                        rng.sign() * rng.range(.25f, .70f),
                        rng.sign() * rng.range(.55f, 1.0f)}.normalized();
    const float sup = supportOf(faces, n);
    if (sup > 1e-5f) clipPolyhedron(faces, {n, sup * rng.range(.80f, .94f)});
  }
  /* Rim bevels: shallow edge planes make ashlar joints read as chipped stone
     rather than razor-sharp CG boxes; one fracture plane breaks a broad face. */
  const int bevels = std::max(0, chips - corners);
  for (int i = 0; i < bevels; ++i) {
    Vec3 n = (i % 3 == 0)
        ? Vec3{rng.range(-1.f, 1.f), rng.sign() * rng.range(.65f, 1.f),
               rng.range(-1.f, 1.f)}.normalized()
        : randDir(rng);
    const float sup = supportOf(faces, n);
    if (sup > 1e-5f) clipPolyhedron(faces, {n, sup * rng.range(.84f, .97f)});
  }
  /* Emit with makeBox's world-scale planar UVs so stone texel density matches
     the surrounding ashlar instead of stretching one tile per block. */
  Mesh m;
  for (auto face : faces) {
    if (face.size() < 3) continue;
    Vec3 ctr{0, 0, 0};
    for (const Vec3& p : face) ctr += p;
    ctr = ctr / static_cast<float>(face.size());
    Vec3 fn{0, 0, 0};
    for (size_t i = 0; i < face.size(); ++i)
      fn += (face[i] - ctr).cross(face[(i + 1) % face.size()] - ctr);
    if (fn.length() < 1e-9f) continue;
    fn = fn.normalized();
    if (fn.dot(ctr) < 0.f) { std::reverse(face.begin(), face.end()); fn = -fn; }
    const uint32_t base = static_cast<uint32_t>(m.pos.size());
    for (const Vec3& p : face) {
      Vec2 uv;
      const float ax = std::fabs(fn.x), ay = std::fabs(fn.y), az = std::fabs(fn.z);
      if (ay >= ax && ay >= az) uv = {p.x / kStoneWoodTile, p.z / kStoneWoodTile};
      else if (ax >= az)        uv = {p.z / kStoneWoodTile, p.y / kStoneWoodTile};
      else                      uv = {p.x / kStoneWoodTile, p.y / kStoneWoodTile};
      pushVert(m, p, fn, uv);
    }
    for (size_t i = 1; i + 1 < face.size(); ++i)
      pushTri(m, base, base + static_cast<uint32_t>(i),
              base + static_cast<uint32_t>(i) + 1);
  }
  return m;
}

Mesh makeChippedAshlar(float w, float h, float d, Rng& rng, int chips) {
  return makeChippedAshlar(rng, w, h, d, chips);
}

Mesh chipFacets(const Mesh& src, uint64_t seed, float amount) {
  Mesh m;
  if (src.pos.size() < 3 || src.idx.size() < 3) return src;
  /* Hash every undirected edge by its quantized endpoint coordinates, so two
     triangles sharing an edge compute the exact same chipped midpoint. */
  auto keyOf = [](const Vec3& p) {
    return std::array<long long, 3>{
        std::llround(p.x * 10000.f), std::llround(p.y * 10000.f),
        std::llround(p.z * 10000.f)};
  };
  auto hashKey = [&](const std::array<long long, 6>& k, uint32_t salt) {
    uint64_t h = seed ^ (salt * 0x9E3779B97F4A7C15ull);
    for (long long v : k) {
      h ^= (uint64_t)v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
    }
    h ^= h >> 16; h *= 0x7feb352dull; h ^= h >> 15;
    return (float)(h & 0xffffffu) / (float)0xffffff;
  };
  struct EdgeRec { Vec3 a, b, nrm; };
  std::map<std::array<long long, 6>, EdgeRec> edges;
  const size_t nt = src.idx.size() / 3;
  for (size_t t = 0; t < nt; ++t) {
    const Vec3 p[3] = {src.pos[src.idx[t * 3]], src.pos[src.idx[t * 3 + 1]],
                       src.pos[src.idx[t * 3 + 2]]};
    const Vec3 fn = (p[1] - p[0]).cross(p[2] - p[0]);
    if (fn.length() < 1e-9f) continue;
    const Vec3 n = fn.normalized();
    for (int e = 0; e < 3; ++e) {
      auto ka = keyOf(p[e]), kb = keyOf(p[(e + 1) % 3]);
      if (kb < ka) std::swap(ka, kb);
      std::array<long long, 6> k{ka[0], ka[1], ka[2], kb[0], kb[1], kb[2]};
      auto it = edges.find(k);
      if (it == edges.end())
        edges.emplace(k, EdgeRec{p[e], p[(e + 1) % 3], n});
      else
        it->second.nrm += n;
    }
  }
  std::map<std::array<long long, 6>, Vec3> mid;
  for (const auto& kv : edges) {
    const EdgeRec& e = kv.second;
    const float l = (e.b - e.a).length();
    const float t = .34f + .32f * hashKey(kv.first, 17);
    Vec3 n = e.nrm;
    if (n.length() < 1e-6f) n = (e.a + e.b).normalized();
    else n = n.normalized();
    const float bulge = (hashKey(kv.first, 53) - .45f) * amount * l;
    mid[kv.first] = e.a + (e.b - e.a) * t + n * bulge;
  }
  m.pos.reserve(src.pos.size() * 2);
  m.nrm.reserve(m.pos.size());
  m.uv.reserve(m.pos.size());
  m.idx.reserve(src.idx.size() * 2);
  auto emitTri = [&](const Vec3& a, const Vec3& b, const Vec3& c,
                     const Vec2& ua, const Vec2& ub, const Vec2& uc) {
    const Vec3 fn = (b - a).cross(c - a);
    if (fn.length() < 1e-9f) return;
    const Vec3 n = fn.normalized();
    const uint32_t base = static_cast<uint32_t>(m.pos.size());
    pushVert(m, a, n, ua); pushVert(m, b, n, ub); pushVert(m, c, n, uc);
    pushTri(m, base, base + 1, base + 2);
  };
  for (size_t t = 0; t < nt; ++t) {
    const uint32_t i0 = src.idx[t * 3], i1 = src.idx[t * 3 + 1],
                   i2 = src.idx[t * 3 + 2];
    const Vec3 p[3] = {src.pos[i0], src.pos[i1], src.pos[i2]};
    const Vec2 u[3] = {src.uv[i0], src.uv[i1], src.uv[i2]};
    int e = 0;
    float best = -1.f;
    for (int k = 0; k < 3; ++k) {
      const float l = (p[(k + 1) % 3] - p[k]).length();
      if (l > best) { best = l; e = k; }
    }
    int j = (e + 1) % 3, q = (e + 2) % 3;
    auto ka = keyOf(p[e]), kb = keyOf(p[j]);
    if (kb < ka) std::swap(ka, kb);
    const std::array<long long, 6> key{ka[0], ka[1], ka[2], kb[0], kb[1], kb[2]};
    auto it = mid.find(key);
    if (it == mid.end()) { emitTri(p[0], p[1], p[2], u[0], u[1], u[2]); continue; }
    const Vec3& pm = it->second;
    const Vec2 um = (u[e] + u[j]) * .5f;
    emitTri(p[e], pm, p[q], u[e], um, u[q]);
    emitTri(pm, p[j], p[q], um, u[j], u[q]);
  }
  return m;
}

Mesh makeClothStrip(std::initializer_list<ClothStation> st) {
  Mesh m;
  const int n = static_cast<int>(st.size());
  if (n < 2) return m;
  const ClothStation* s = st.begin();
  std::array<std::array<Vec3, 4>, 32> ring{};
  auto ctrOf = [](const ClothStation& q) { return Vec3{q.x, q.y, q.z}; };
  for (int i = 0; i < n && i < 32; ++i) {
    const Vec3 T = (i == 0) ? (ctrOf(s[1]) - ctrOf(s[0]))
                  : (i == n - 1) ? (ctrOf(s[n - 1]) - ctrOf(s[n - 2]))
                  : (ctrOf(s[i + 1]) - ctrOf(s[i - 1]));
    /* Width axis lies in the drape plane, perpendicular to the tangent. */
    Vec3 U{-T.y, T.x, 0.f};
    if (U.length() < 1e-5f) U = Vec3{1.f, 0.f, 0.f};
    U = U.normalized();
    const Vec3 V = T.normalized().cross(U);
    const Vec3 c = ctrOf(s[i]);
    ring[(size_t)i] = {c + U * s[i].hw + V * s[i].thick,
                       c + U * s[i].hw - V * s[i].thick,
                       c - U * s[i].hw - V * s[i].thick,
                       c - U * s[i].hw + V * s[i].thick};
  }
  auto emitTri = [&](const Vec3& a, const Vec3& b, const Vec3& c,
                     const Vec2& ua, const Vec2& ub, const Vec2& uc) {
    const Vec3 fn = (b - a).cross(c - a);
    if (fn.length() < 1e-9f) return;
    const Vec3 n = fn.normalized();
    const uint32_t base = static_cast<uint32_t>(m.pos.size());
    pushVert(m, a, n, ua); pushVert(m, b, n, ub); pushVert(m, c, n, uc);
    pushTri(m, base, base + 1, base + 2);
  };
  const float vStep = 1.f / static_cast<float>(n - 1);
  emitTri(ring[0][0], ring[0][1], ring[0][2], {0, 0}, {1, 0}, {1, vStep});
  emitTri(ring[0][0], ring[0][2], ring[0][3], {0, 0}, {1, vStep}, {0, vStep});
  for (int i = 0; i < n - 1; ++i) {
    const float v0 = (float)i * vStep, v1 = (float)(i + 1) * vStep;
    for (int k = 0; k < 4; ++k) {
      const int k1 = (k + 1) & 3;
      const Vec3& a = ring[(size_t)i][(size_t)k];
      const Vec3& b = ring[(size_t)i][(size_t)k1];
      const Vec3& c = ring[(size_t)(i + 1)][(size_t)k1];
      const Vec3& d = ring[(size_t)(i + 1)][(size_t)k];
      emitTri(a, d, c, {0, v0}, {0, v1}, {1, v1});
      emitTri(a, c, b, {0, v0}, {1, v1}, {1, v0});
    }
  }
  emitTri(ring[(size_t)(n - 1)][0], ring[(size_t)(n - 1)][2],
          ring[(size_t)(n - 1)][1], {0, 1}, {1, 1}, {1, 1 - vStep});
  emitTri(ring[(size_t)(n - 1)][0], ring[(size_t)(n - 1)][3],
          ring[(size_t)(n - 1)][2], {0, 1}, {0, 1 - vStep}, {1, 1});
  return m;
}

Mesh makeIcicleCluster(Rng& rng, float width, float drop, int count) {
  Mesh m;
  count = std::max(1, std::min(48, count));
  width = std::fmax(width, .05f);
  drop = std::fmax(drop, .05f);
  auto emit = [&](const Vec3& a, const Vec3& b, const Vec3& c) {
    const Vec3 fn = (b - a).cross(c - a);
    if (fn.length() < 1e-9f) return;
    const Vec3 n = fn.normalized();
    const uint32_t base = static_cast<uint32_t>(m.pos.size());
    pushVert(m, a, n, {0, 0}); pushVert(m, b, n, {1, 0}); pushVert(m, c, n, {.5f, 1});
    pushTri(m, base, base + 1, base + 2);
  };
  for (int i = 0; i < count; ++i) {
    const float u = ((float)i + .5f + rng.range(-.30f, .30f)) / (float)count;
    const Vec3 ctr{(u - .5f) * width, rng.range(-.03f, .02f),
                   rng.range(-.045f, .045f)};
    const float h = drop * rng.range(.28f, 1.0f) * (1.f - .35f * std::fabs(u - .5f));
    const float r = std::min(width / (float)count, .10f) * rng.range(.55f, 1.05f);
    const Vec3 lean{rng.range(-.18f, .18f) * h, -h, rng.range(-.14f, .14f) * h};
    constexpr int S = 5;
    Vec3 top[S], mid[S];
    for (int j = 0; j < S; ++j) {
      const float a = kTwoPi * (float)j / (float)S + rng.range(-.08f, .08f);
      const float c = std::cos(a), s = std::sin(a);
      top[j] = ctr + Vec3{c * r, 0.f, s * r};
      mid[j] = ctr + lean * .48f + Vec3{c * r * .52f, 0.f, s * r * .52f};
    }
    const Vec3 tip = ctr + lean;
    for (int j = 0; j < S; ++j) {
      const int k = (j + 1) % S;
      /* CCW outward around a downward-hanging cone (u x v == -Y). */
      emit(top[j], top[k], mid[k]);
      emit(top[j], mid[k], mid[j]);
      emit(mid[j], mid[k], tip);
    }
    for (int j = 1; j + 1 < S; ++j)
      emit(top[0], top[j + 1], top[j]); /* +Y top cap */
  }
  return m;
}

Mesh makeCorniceSlab(Rng& rng, float w, float d, float h) {
  return makeShatteredSlab(rng, w, h, d, 9);
}

namespace {  // snow-laden conifer helpers (additive; local Rng only)

constexpr float kBarkGrainTile = 1.20f;  // ~1.2m per wood grain tile
constexpr float kSnowDriftTile = 1.60f;  // ~1.6m per snow wind-streak tile

// Right-handed cross-section frame for a tube running along `axis`:
// u x v == -axis, matching makeCylinder's (cos th * u + sin th * v) ring
// ordering and (b0, t0, b1) outward CCW winding.
struct TubeFrame { Vec3 u, v; };

TubeFrame tubeFrame(const Vec3& axis) {
  const Vec3 helper = (std::fabs(axis.y) < 0.9f) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
  const Vec3 v = (helper - axis * axis.dot(helper)).normalized();
  const Vec3 u = axis.cross(v).normalized();
  return {u, v};
}

// Flat-shaded outward CCW facet with matching geometric normal and UVs.
void emitFacet(Mesh& m, const Vec3& a, const Vec3& b, const Vec3& c,
               const Vec2& uva, const Vec2& uvb, const Vec2& uvc) {
  const Vec3 fn = (b - a).cross(c - a);
  const float len = fn.length();
  if (len < 1e-9f) return;
  const Vec3 n = fn / len;
  const uint32_t base = static_cast<uint32_t>(m.pos.size());
  pushVert(m, a, n, uva);
  pushVert(m, b, n, uvb);
  pushVert(m, c, n, uvc);
  pushTri(m, base, base + 1, base + 2);
}

/* Closed faceted tube from rings[si][j] (M angles, increasing theta from u
   toward v, u x v == -axis). UVs normalized into 0..1 with aspect-correct
   per-solid tiling; uvAlongU swaps the axes so snow wind streaks run along
   a bough instead of across it. */
void addTubeSolid(Mesh& m, const std::vector<std::vector<Vec3>>& rings,
                  const TubeFrame& frame, float uTile, float vTile,
                  bool uvAlongU = false) {
  const int S = static_cast<int>(rings.size());
  if (S < 2) return;
  const int M = static_cast<int>(rings[0].size());
  if (M < 3) return;
  const float tileU = clampf(uTile, 0.18f, 1.0f);
  const float tileV = clampf(vTile, 0.18f, 1.0f);
  auto uvOf = [&](float around, float along) -> Vec2 {
    return uvAlongU ? Vec2{along, around} : Vec2{around, along};
  };
  for (int si = 0; si + 1 < S; ++si) {
    const float a0 = static_cast<float>(si) / static_cast<float>(S - 1) * tileV;
    const float a1 = static_cast<float>(si + 1) / static_cast<float>(S - 1) * tileV;
    for (int j = 0; j < M; ++j) {
      const int jn = (j + 1) % M;
      const float w0 = static_cast<float>(j) / static_cast<float>(M) * tileU;
      const float w1 = static_cast<float>(j + 1) / static_cast<float>(M) * tileU;
      const Vec3& a = rings[static_cast<size_t>(si)][static_cast<size_t>(j)];
      const Vec3& b = rings[static_cast<size_t>(si)][static_cast<size_t>(jn)];
      const Vec3& c = rings[static_cast<size_t>(si + 1)][static_cast<size_t>(jn)];
      const Vec3& d = rings[static_cast<size_t>(si + 1)][static_cast<size_t>(j)];
      emitFacet(m, a, d, b, uvOf(w0, a0), uvOf(w0, a1), uvOf(w1, a0));
      emitFacet(m, b, d, c, uvOf(w1, a0), uvOf(w0, a1), uvOf(w1, a1));
    }
  }
  auto addCap = [&](const std::vector<Vec3>& ring, bool farEnd) {
    Vec3 ctr{0, 0, 0};
    for (const Vec3& p : ring) ctr += p;
    ctr = ctr / static_cast<float>(ring.size());
    float maxR = 1e-4f;
    for (const Vec3& p : ring) {
      const Vec3 d = p - ctr;
      maxR = std::max(maxR, std::fabs(d.dot(frame.u)));
      maxR = std::max(maxR, std::fabs(d.dot(frame.v)));
    }
    const float ct = clampf(maxR / kSnowDriftTile, 0.18f, 0.55f);
    auto capUV = [&](const Vec3& p) {
      const Vec3 d = p - ctr;
      return uvOf(clampf(0.5f + d.dot(frame.u) / (2.f * maxR) * ct, 0.f, 1.f),
                  clampf(0.5f + d.dot(frame.v) / (2.f * maxR) * ct, 0.f, 1.f));
    };
    const Vec2 centerUV = uvOf(0.5f * ct, 0.5f * ct);
    for (int j = 0; j < M; ++j) {
      const Vec3& p0 = ring[static_cast<size_t>(j)];
      const Vec3& p1 = ring[static_cast<size_t>((j + 1) % M)];
      if (farEnd) emitFacet(m, ctr, p1, p0, centerUV, capUV(p1), capUV(p0));
      else        emitFacet(m, ctr, p0, p1, centerUV, capUV(p0), capUV(p1));
    }
  };
  addCap(rings.front(), false);  // outward -axis
  addCap(rings.back(), true);    // outward +axis
}

// Elliptical/asymmetric ring: +v is the dome side (snow top), -v flattened
// underside; `jit[j]` adds faceted lumpiness without tearing the tube.
std::vector<Vec3> tubeRing(const Vec3& ctr, const TubeFrame& fr,
                           float ru, float rvUp, float rvDown,
                           const float* jit, int M) {
  std::vector<Vec3> ring;
  ring.reserve(static_cast<size_t>(M));
  for (int j = 0; j < M; ++j) {
    const float th = kTwoPi * static_cast<float>(j) / static_cast<float>(M);
    const float cs = std::cos(th), sn = std::sin(th);
    const float k = jit ? jit[j] : 1.0f;
    const float rv = (sn >= 0.f) ? rvUp : rvDown;
    ring.push_back(ctr + fr.u * (cs * ru * k) + fr.v * (sn * rv * k));
  }
  return ring;
}

// Small squat faceted snow pillow / clump (closed, CCW, lumpy), oriented in
// world space with elliptical rx/rz footprint and height h.
void addSnowClump(Mesh& m, const Vec3& ctr, float rx, float rz, float h, Rng& rng) {
  constexpr int M = 4;
  const TubeFrame fr{{1, 0, 0}, {0, 0, 1}};  // u x v == -Y (vertical tube)
  float jit[M];
  for (int j = 0; j < M; ++j) jit[j] = rng.range(0.82f, 1.18f);
  const float yy[3] = {-0.35f, 0.10f, 0.82f};
  const float rr[3] = {0.72f, 1.00f, 0.24f};
  std::vector<std::vector<Vec3>> rings;
  rings.reserve(3);
  for (int s = 0; s < 3; ++s)
    rings.push_back(tubeRing(ctr + Vec3{0, h * yy[s], 0}, fr,
                             rx * rr[s], rz * rr[s], rz * rr[s], jit, M));
  addTubeSolid(m, rings, fr, clampf((rx + rz) / kSnowDriftTile, 0.22f, 0.65f),
               clampf(h / kSnowDriftTile, 0.22f, 0.65f), true);
}

/* v20 organic tilted/drooping snow clump: a closed 5-sided faceted solid
   with asymmetric radii, lumpy jitter and a bent/drooping axis, so adjacent
   clumps merge into irregular snow loads instead of uniform horizontal tier
   plates. Watertight CCW via addTubeSolid; UVs 0..1; positive volume. */
void addSnowClumpTilted(Mesh& m, const Vec3& ctr, const Vec3& axis,
                        float rU, float rUp, float rDown, float len, Rng& rng) {
  constexpr int M = 5;
  const Vec3 ax = axis.normalized();
  const TubeFrame fr = tubeFrame(ax);
  float jit[M];
  for (int j = 0; j < M; ++j) jit[j] = rng.range(.78f, 1.22f);
  const float st[3] = {-0.45f, 0.05f, 0.48f};
  const float sc[3] = {.70f, 1.00f, .40f};
  const float bend = rng.range(-.28f, .28f) * len;
  std::vector<std::vector<Vec3>> rings;
  rings.reserve(3);
  for (int s = 0; s < 3; ++s) {
    const Vec3 c = ctr + ax * (st[s] * len) + Vec3{0, -bend * st[s] * st[s], 0};
    const float k = sc[s] * rng.range(.86f, 1.14f);
    rings.push_back(tubeRing(c, fr, rU * k, rUp * k, rDown * k, jit, M));
  }
  addTubeSolid(m, rings, fr,
               clampf((rU + rUp) / kSnowDriftTile, .22f, .65f),
               clampf(len / kSnowDriftTile, .22f, .65f), true);
}

}  // namespace

SnowTreeMesh makeSnowTree(Rng& rng, float height) {
  const float H = std::fmax(height, 0.5f);
  /* One draw from the caller's Rng seeds a private local stream, so no
     shared environment Rng state is disturbed beyond that single seed. */
  Rng tr(rng.next64() ^ 0x5E0A1E5C0FFEEull ^
         (static_cast<uint64_t>(std::llround(H * 1000.f)) * 0x9E3779B97F4A7C15ull));

  SnowTreeMesh out;
  out.bark.pos.reserve(3200);
  out.bark.idx.reserve(9000);
  out.snow.pos.reserve(4800);
  out.snow.idx.reserve(13000);

  /* Wind direction biases sweep, bough length and snow drift placement. */
  const float windAng = tr.range(0.f, kTwoPi);
  const Vec3 windDir{std::cos(windAng), 0.f, std::sin(windAng)};
  const float leanX = tr.range(-.045f, .045f) * H;
  const float leanZ = tr.range(-.040f, .040f) * H;
  const float swayX = tr.range(-.028f, .028f) * H;
  const float swayZ = tr.range(-.025f, .025f) * H;

  /* Slightly crooked, wind-swept trunk spine (t = 0..1 of height). */
  auto spineAt = [&](float t) {
    Vec3 p{leanX * t + swayX * std::sin(t * kPi),
           (t * 1.02f - .02f) * H,
           leanZ * t + swayZ * std::sin(t * kPi)};
    return p + windDir * (.018f * H * t * t);
  };
  auto spineTan = [&](float t) {
    const float e = .012f;
    return (spineAt(std::min(1.f, t + e)) -
            spineAt(std::max(0.f, t - e))).normalized();
  };
  /* Flared root collar tapering to a thin crooked leader (~1.3x heavier
     than v15b so dark bark gaps stay visible against the fuller v19 snow). */
  auto trunkR = [&](float t) {
    const float flare = .090f * H * std::exp(-t * 15.f);
    const float body = .052f * H * std::pow(std::max(0.f, 1.f - t * .92f), 1.28f);
    return std::max(flare + body, .0080f * H);
  };

  /* ---- trunk (7-sided faceted solid, fluted bark, closed top/bottom) ---- */
  {
    constexpr int M = 7;
    const float yf[10] = {0.f, .055f, .13f, .225f, .34f, .465f,
                          .595f, .725f, .855f, .995f};
    float flute[M];
    for (int j = 0; j < M; ++j) flute[j] = tr.range(.86f, 1.14f);
    std::vector<std::vector<Vec3>> rings;
    rings.reserve(10);
    for (int s = 0; s < 10; ++s) {
      const float t = yf[s];
      const TubeFrame fr = tubeFrame(spineTan(t));
      const float r = trunkR(t) * tr.range(.96f, 1.04f);
      float jit[M];
      for (int j = 0; j < M; ++j) jit[j] = flute[j];
      rings.push_back(tubeRing(spineAt(t), fr, r, r, r, jit, M));
    }
    const TubeFrame fr0 = tubeFrame(spineTan(.5f));
    addTubeSolid(out.bark, rings, fr0,
                 clampf(kTwoPi * trunkR(.35f) / kBarkGrainTile, .35f, 1.f),
                 clampf(H / kBarkGrainTile, .75f, 1.f));
  }

  /* ---- flared root buttresses (5 tapered spurs sunk into the relief) ---- */
  {
    constexpr int M = 5;
    const float az0 = tr.range(0.f, kTwoPi);
    for (int k = 0; k < 5; ++k) {
      const float a = az0 + (float)k / 5.f * kTwoPi + tr.range(-.22f, .22f);
      const Vec3 d{std::cos(a), 0.f, std::sin(a)};
      const float reach = H * tr.range(.072f, .098f);
      const float r0 = H * tr.range(.025f, .036f);
      const Vec3 p0 = d * (H * .018f) + Vec3{0, H * .055f, 0};
      const Vec3 p1 = d * (reach * .58f) + Vec3{0, H * .010f, 0};
      const Vec3 p2 = d * reach + Vec3{0, -H * .032f, 0};
      const Vec3 axis = (p2 - p0).normalized();
      const TubeFrame fr = tubeFrame(axis);
      const float rads[3] = {r0, r0 * .62f, r0 * .16f};
      const Vec3 ctrs[3] = {p0, p1, p2};
      std::vector<std::vector<Vec3>> rings;
      rings.reserve(3);
      float jit[M];
      for (int j = 0; j < M; ++j) jit[j] = tr.range(.88f, 1.12f);
      for (int s = 0; s < 3; ++s)
        rings.push_back(tubeRing(ctrs[s], fr, rads[s], rads[s] * .85f,
                                 rads[s] * .85f, jit, M));
      addTubeSolid(out.bark, rings, fr,
                   clampf(reach / kBarkGrainTile, .22f, .65f),
                   clampf(reach / kBarkGrainTile, .22f, .65f));
    }
  }

  /* ---- irregular tiers of drooping boughs + sculpted snow loads ---- */
  const int tiers = tr.irange(5, 6);
  for (int ti = 0; ti < tiers; ++ti) {
    const float frac = static_cast<float>(ti) / static_cast<float>(tiers - 1);
    const float tH = clampf(lerpf(.205f, .855f, frac) + tr.range(-.022f, .022f),
                            .16f, .90f);
    const int nBough = static_cast<int>(std::lround(lerpf(7.0f, 3.6f, frac)));
    const float tierAz = tr.range(0.f, kTwoPi);
    const float trunkAt = trunkR(tH);
    for (int bi = 0; bi < nBough; ++bi) {
      /* broken/missing boughs break the Christmas-tree symmetry */
      if (ti < tiers - 1 && tr.chance(.08f)) continue;
      float az = tierAz + (float)bi / (float)nBough * kTwoPi + tr.range(-.30f, .30f);
      const Vec3 dir{std::cos(az), 0.f, std::sin(az)};
      const float windAlign = .5f + .5f * dir.dot(windDir);
      const float len = H * lerpf(.31f, .105f, frac) *
                        tr.range(.76f, 1.24f) * (.88f + .24f * windAlign);
      const float pitch0 = tr.range(-.10f, .13f);
      const float droop = len * tr.range(lerpf(.24f, .34f, frac),
                                        lerpf(.44f, .30f, frac));
      const Vec3 side{-dir.z, 0.f, dir.x};
      const float sweep = tr.range(-.05f, .12f) + .08f * windAlign;
      const Vec3 root = spineAt(tH) + dir * (trunkAt * .45f) +
                        Vec3{0, H * .006f, 0};
      auto boughPt = [&](float s) {
        return root + dir * (len * s) +
               side * (len * sweep * s * s) +
               Vec3{0, pitch0 * len * s - droop * s * s, 0};
      };
      auto boughTan = [&](float s) {
        const float e = .02f;
        return (boughPt(std::min(1.f, s + e)) -
                boughPt(std::max(0.f, s - e))).normalized();
      };
      const float r0 = H * lerpf(.032f, .020f, frac) * tr.range(.82f, 1.18f);
      auto boughRu = [&](float s) { return r0 * std::pow(std::max(.04f, 1.f - s * .88f), 1.1f); };
      /* bark bough: 4 stations, 5 sides, flattened elliptical cross-section */
      {
        constexpr int M = 5;
        const float bs[4] = {0.f, .42f, .76f, 1.f};
        std::vector<std::vector<Vec3>> rings;
        rings.reserve(4);
        float jit[M];
        for (int j = 0; j < M; ++j) jit[j] = tr.range(.86f, 1.14f);
        for (int s = 0; s < 4; ++s) {
          const float r = boughRu(bs[s]);
          const TubeFrame fr = tubeFrame(boughTan(bs[s]));
          rings.push_back(tubeRing(boughPt(bs[s]), fr, r, r * .66f, r * .66f, jit, M));
        }
        addTubeSolid(out.bark, rings, tubeFrame(boughTan(.5f)),
                     clampf(len / kBarkGrainTile, .30f, 1.f),
                     clampf(r0 * kTwoPi / kBarkGrainTile, .20f, .50f));
      }

      /* occasional forked twig for a ragged, windswept crown */
      if (frac < .78f && tr.chance(.28f)) {
        constexpr int M = 4;
        const float sFork = tr.range(.38f, .66f);
        const float fSign = tr.sign();
        const Vec3 forkDir = (dir * .55f + side * (fSign * tr.range(.65f, 1.05f)) +
                              Vec3{0, -tr.range(.05f, .22f), 0}).normalized();
        const float fLen = len * tr.range(.28f, .48f);
        const Vec3 f0 = boughPt(sFork);
        const TubeFrame fr = tubeFrame(forkDir);
        const float fr0 = boughRu(sFork) * .62f;
        std::vector<std::vector<Vec3>> rings;
        rings.reserve(3);
        float jit[M];
        for (int j = 0; j < M; ++j) jit[j] = tr.range(.88f, 1.12f);
        const Vec3 fc[3] = {f0 - forkDir * (fr0 * .4f),
                            f0 + forkDir * (fLen * .55f),
                            f0 + forkDir * fLen + Vec3{0, -fLen * .10f, 0}};
        const float rr[3] = {fr0, fr0 * .55f, fr0 * .14f};
        for (int s = 0; s < 3; ++s)
          rings.push_back(tubeRing(fc[s], fr, rr[s], rr[s] * .72f, rr[s] * .72f, jit, M));
        addTubeSolid(out.bark, rings, fr,
                     clampf(fLen / kBarkGrainTile, .20f, .60f), .22f);
        /* thick snow cap on the fork */
        const float capT = H * .026f * tr.range(.82f, 1.16f);
        float sjit[5];
        for (int j = 0; j < 5; ++j) sjit[j] = tr.range(.86f, 1.14f);
        std::vector<std::vector<Vec3>> srings;
        srings.reserve(3);
        for (int s = 0; s < 3; ++s) {
          const float u = .15f + .82f * static_cast<float>(s) / 2.f;
          const Vec3 c = f0 + forkDir * (fLen * u) + Vec3{0, capT * .55f, 0};
          const float w = capT * (s == 1 ? 1.55f : .70f);
          srings.push_back(tubeRing(c, fr, w, capT * (s == 1 ? 1.15f : .55f),
                                    capT * .26f, sjit, 5));
        }
        addTubeSolid(out.snow, srings, fr, .28f,
                     clampf(fLen / kSnowDriftTile, .25f, .75f), true);
      }

      /* ---- irregular sculpted snow load sitting ON TOP of the bough ----
         v20: narrower, more variable width/droop than v19's broad plate-like
         caps, with ~22% wind-scoured thin or bare boughs so dark bark gaps
         break the white silhouette. */
      {
        constexpr int M = 5;
        const float sc[4] = {.06f, .34f, .72f, 1.02f};
        const float thickShape[4] = {.40f, 1.05f, .92f, .28f};
        const float scour = tr.chance(.14f);
        const float thin = scour ? tr.range(.35f, .60f)
                                 : tr.range(.78f, 1.28f);
        const float thick = H * lerpf(.058f, .036f, frac) *
                            tr.range(.72f, 1.32f) * thin;
        const float droopMul = tr.range(.42f, .78f);
        const float broadMul = tr.range(.72f, 1.18f);
        float jit[M];
        for (int j = 0; j < M; ++j) jit[j] = tr.range(.80f, 1.20f);
        std::vector<std::vector<Vec3>> rings;
        rings.reserve(4);
        for (int s = 0; s < 4; ++s) {
          const float u = std::min(sc[s], 1.f);
          const Vec3 c = boughPt(sc[s]);
          const TubeFrame fr = tubeFrame(boughTan(u));
          const float rb = boughRu(u);
          const float th = thick * thickShape[s];
          const float rvDown = th * droopMul;
          /* bottom of the snow cap overlaps the top of the bark bough */
          const Vec3 ctr = c + fr.v * (rb * .62f + rvDown * .85f);
          const float broad = 2.45f * broadMul * (.72f + .52f * std::sin(kPi * u));
          rings.push_back(tubeRing(ctr, fr, rb * broad + H * .002f,
                                   th, rvDown, jit, M));
        }
        addTubeSolid(out.snow, rings, tubeFrame(boughTan(.5f)),
                     clampf(len / kSnowDriftTile, .35f, 1.f), .42f, true);
      }

      /* thick snow clump wedged in the trunk/bough crotch */
      {
        const float cs = H * lerpf(.046f, .029f, frac) * tr.range(.85f, 1.18f);
        const Vec3 c = spineAt(tH) + dir * (trunkAt * .78f) +
                       Vec3{0, trunkAt * .62f + cs * .15f, 0};
        addSnowClump(out.snow, c, cs * 1.40f, cs * 1.20f, cs * 1.35f, tr);
      }
      /* drooping snow blob at the branch tip */
      {
        const float ts = H * lerpf(.036f, .023f, frac) * tr.range(.85f, 1.18f);
        const Vec3 tip = boughPt(.99f);
        const TubeFrame fr = tubeFrame(boughTan(.98f));
        const Vec3 c = tip + fr.v * (boughRu(.99f) * .60f + ts * .18f) +
                       dir * (ts * .35f) + Vec3{0, -ts * .12f, 0};
        addSnowClump(out.snow, c, ts * 1.40f, ts * 1.10f, ts * 1.20f, tr);
      }
    }
    /* v20: organic overlapping tilted/drooping snow clumps replace the
       uniform tier plate; each clump has its own tilt, droop and asymmetry,
       and occasional skips leave dark bark gaps between clumps. */
    {
      const int nClump = std::max(2, (int)std::lround(lerpf(4.6f, 2.6f, frac)));
      const float tierR = H * lerpf(.255f, .135f, frac);
      const Vec3 sp = spineAt(tH);
      for (int ci = 0; ci < nClump; ++ci) {
        if (tr.chance(.12f)) continue; /* deliberate dark bark gap */
        const float a = tierAz + (float)ci / (float)nClump * kTwoPi +
                        tr.range(-.42f, .42f);
        const Vec3 dir{std::cos(a), 0.f, std::sin(a)};
        const Vec3 side{-dir.z, 0.f, dir.x};
        const float reach = tierR * tr.range(.58f, 1.18f);
        const float droop = H * lerpf(.052f, .030f, frac) * tr.range(.55f, 1.45f);
        const Vec3 c{sp.x + dir.x * reach * .68f,
                     sp.y + H * lerpf(.026f, .018f, frac) +
                         tr.range(-.022f, .032f) * H - droop * .25f,
                     sp.z + dir.z * reach * .68f};
        const Vec3 axis = (dir * tr.range(.65f, 1.00f) +
                           Vec3{0, -tr.range(.35f, .95f), 0} +
                           side * tr.range(-.38f, .38f)).normalized();
        const float ru = H * lerpf(.100f, .056f, frac) * tr.range(.72f, 1.28f);
        const float rUp = H * lerpf(.046f, .028f, frac) * tr.range(.70f, 1.30f);
        const float rDn = rUp * tr.range(.55f, 1.15f);
        const float ln = H * lerpf(.100f, .060f, frac) * tr.range(.75f, 1.30f);
        addSnowClumpTilted(out.snow, c, axis, ru, rUp, rDn, ln, tr);
      }
    }
  }

  /* ---- snow mantle wrapping the crooked upper trunk/leader ---- */
  {
    constexpr int M = 6;
    float jit[M];
    for (int j = 0; j < M; ++j) jit[j] = tr.range(.74f, 1.26f);
    std::vector<std::vector<Vec3>> rings;
    rings.reserve(5);
    const float st[5] = {.60f, .73f, .86f, .965f, 1.025f};
    const float rs[5] = {1.00f, 1.25f, 1.30f, .95f, .16f};
    for (int s = 0; s < 5; ++s) {
      const float t = std::min(st[s], 1.f);
      const TubeFrame fr = tubeFrame(spineTan(t));
      const Vec3 c = spineAt(t) + Vec3{0, (st[s] - t) * H, 0};
      const float r = (trunkR(t) * 1.45f + H * .030f) * rs[s];
      rings.push_back(tubeRing(c, fr, r, r, r, jit, M));
    }
    addTubeSolid(out.snow, rings, tubeFrame(spineTan(.85f)), .38f, .50f, true);
  }
  for (int k = 0; k < 2; ++k) {
    const float t = k == 0 ? tr.range(.42f, .58f) : tr.range(.64f, .78f);
    const float cs = H * tr.range(.022f, .030f);
    const Vec3 c = spineAt(t) + windDir * (trunkR(t) * .85f) +
                   Vec3{0, trunkR(t) * .65f, 0};
    addSnowClump(out.snow, c, cs * 1.35f, cs * 1.15f, cs * 1.25f, tr);
  }

  return out;
}

void appendMesh(Mesh& dst, const Mesh& src) {
  const uint32_t offset = static_cast<uint32_t>(dst.pos.size());
  dst.pos.insert(dst.pos.end(), src.pos.begin(), src.pos.end());
  dst.nrm.insert(dst.nrm.end(), src.nrm.begin(), src.nrm.end());
  dst.uv.insert(dst.uv.end(), src.uv.begin(), src.uv.end());
  dst.idx.reserve(dst.idx.size() + src.idx.size());
  for (uint32_t i : src.idx) dst.idx.push_back(i + offset);
}

Mesh transformed(const Mesh& src, const Vec3& pos, const Vec3& eulerRad, const Vec3& scale) {
  Mesh out = src;
  const Mat4 mtx = Mat4::fromTRS(pos, eulerRad, scale);
  for (Vec3& p : out.pos) p = mtx.transformPoint(p);
  // Rotation-only normals: unit-normalize the 3x3 basis columns (strips
  // scale), apply, renormalize.
  Vec3 col[3] = {
    {mtx.m[0], mtx.m[1], mtx.m[2]},
    {mtx.m[4], mtx.m[5], mtx.m[6]},
    {mtx.m[8], mtx.m[9], mtx.m[10]},
  };
  for (Vec3& c : col) {
    const float l = c.length();
    c = (l > 1e-12f) ? c / l : Vec3{0, 0, 0};
  }
  for (Vec3& n : out.nrm) {
    const Vec3 rn = col[0] * n.x + col[1] * n.y + col[2] * n.z;
    n = rn.normalized();
  }
  return out;
}

Mesh merged(const std::vector<Mesh>& parts) {
  Mesh out;
  for (const Mesh& p : parts) appendMesh(out, p);
  return out;
}

}  // namespace aa
