#include "render/geometry.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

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
