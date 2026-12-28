#include "scene/footprints.hpp"

#include <cmath>

namespace aa {
namespace {

constexpr float kHalfW = 0.07f;     /* boot quad half-width (0.14 m wide) */
constexpr float kHalfL = 0.17f;     /* boot quad half-length (0.34 m long) */
constexpr float kLatOffset = 0.11f; /* lateral foot offset from figure axis */
constexpr float kFwdBias = 0.03f;   /* forward bias along facing from groundPos */
constexpr float kLift = 0.03f;      /* flat/seeded-null lift above surface (anti z-fight) */
constexpr float kLiftGround = 0.02f; /* per-corner groundY lift when conforming to slope */

/* Figure facing basis (figure.cpp): front/right from yaw. */
Vec3 frontOf(float yaw) { return {-std::sin(yaw), 0.f, -std::cos(yaw)}; }
Vec3 rightOf(float yaw) { return {std::cos(yaw), 0.f, -std::sin(yaw)}; }

/* smoothstep on [0,1] */
float sstep(float t) {
  t = clampf(t, 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}

/* Normalized ellipse coordinate: 0 at center, 1 on the rim. */
float ellipseD(float u, float v, float cu, float cv, float ru, float rv) {
  const float du = (u - cu) / ru;
  const float dv = (v - cv) / rv;
  return std::sqrt(du * du + dv * dv);
}

} // namespace

FootprintTrail::FootprintTrail() : tex_(makeTexture()) {}

void FootprintTrail::pushPrint(const Vec3& center, float yaw, float born) {
  while ((int)prints_.size() >= kMaxPrints) prints_.pop_front(); /* drop oldest */
  Print p;
  p.center = center;
  p.yaw = yaw;
  p.born = born;
  prints_.push_back(p);
  dirty_ = true;
}

void FootprintTrail::clear() {
  prints_.clear();
  dirty_ = true; /* per API: clear always dirties (mesh becomes empty) */
}

void FootprintTrail::spawn(const Vec3& groundPos, float yaw, int side, float now) {
  const float s = (side < 0) ? -1.f : 1.f;
  const Vec3 c = groundPos + rightOf(yaw) * (s * kLatOffset) + frontOf(yaw) * kFwdBias;
  pushPrint({c.x, groundPos.y + kLift, c.z}, yaw, now);
}

void FootprintTrail::seedBehind(const Vec3& groundPos, float yaw, int count, float spacing,
                                int firstSide, float now,
                                const std::function<float(float,float)>* groundY) {
  if (count <= 0) return;
  const Vec3 fwd = frontOf(yaw);
  const Vec3 rgt = rightOf(yaw);
  const float first = (firstSide < 0) ? -1.f : 1.f;
  /* Append oldest first so spawn order (and FIFO eviction) stays
     chronological: i=count-1 is the oldest/farthest print. */
  for (int i = count - 1; i >= 0; --i) {
    const float s = ((i % 2) == 0) ? first : -first;
    const Vec3 base = groundPos - fwd * (spacing * (float)i) + rgt * (s * kLatOffset) + fwd * kFwdBias;
    Print p;
    p.yaw = yaw;
    p.born = now;
    if (groundY) {
      /* Sample each quad-corner XZ through groundY (+0.02 lift) so the
         seeded quad conforms to sloped/noisy crest ground instead of
         sinking a flat quad (center == groundY at base). Corner order
         matches rebuild(): heel-left, heel-right, toe-right, toe-left. */
      const Vec3 offs[4] = {
        base - fwd * kHalfL - rgt * kHalfW,
        base - fwd * kHalfL + rgt * kHalfW,
        base + fwd * kHalfL + rgt * kHalfW,
        base + fwd * kHalfL - rgt * kHalfW,
      };
      p.center = {base.x, (*groundY)(base.x, base.z) + kLiftGround, base.z};
      for (int k = 0; k < 4; ++k)
        p.cornerY[k] = (*groundY)(offs[k].x, offs[k].z) + kLiftGround;
      p.followGround = true;
    } else {
      p.center = {base.x, groundPos.y + kLift, base.z};
      for (int k = 0; k < 4; ++k) p.cornerY[k] = p.center.y;
      p.followGround = false;
    }
    while ((int)prints_.size() >= kMaxPrints) prints_.pop_front(); /* FIFO, as pushPrint */
    prints_.push_back(p);
    dirty_ = true;
  }
}

void FootprintTrail::update(float now) {
  /* Cull every expired print (order preserved); dirty only if culled. */
  const size_t before = prints_.size();
  for (auto it = prints_.begin(); it != prints_.end();) {
    if ((now - it->born) > kLifetime)
      it = prints_.erase(it);
    else
      ++it;
  }
  if (prints_.size() != before) dirty_ = true;
}

const Mesh& FootprintTrail::mesh() {
  if (dirty_) rebuild();
  return mesh_;
}

void FootprintTrail::rebuild() {
  mesh_ = Mesh{};
  const Vec3 n{0.f, 1.f, 0.f};
  mesh_.pos.reserve(prints_.size() * 4);
  mesh_.nrm.reserve(prints_.size() * 4);
  mesh_.uv.reserve(prints_.size() * 4);
  mesh_.idx.reserve(prints_.size() * 6);
  for (const Print& p : prints_) {
    const Vec3 fwd = frontOf(p.yaw);
    const Vec3 rgt = rightOf(p.yaw);
    const uint32_t base = (uint32_t)mesh_.pos.size();
    /* Corner order: heel-left, heel-right, toe-right, toe-left.
       UV: heel v=0, toe v=1; u sweeps left->right across the quad. */
    Vec3 corners[4] = {
      p.center - fwd * kHalfL - rgt * kHalfW, /* heel, u=0 */
      p.center - fwd * kHalfL + rgt * kHalfW,  /* heel, u=1 */
      p.center + fwd * kHalfL + rgt * kHalfW,  /* toe,  u=1 */
      p.center + fwd * kHalfL - rgt * kHalfW,  /* toe,  u=0 */
    };
    if (p.followGround) {
      for (int k = 0; k < 4; ++k) corners[k].y = p.cornerY[k];
    }
    const Vec2 uvs[4] = {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}};
    for (int i = 0; i < 4; ++i) {
      mesh_.pos.push_back(corners[i]);
      mesh_.nrm.push_back(n);
      mesh_.uv.push_back(uvs[i]);
    }
    mesh_.idx.push_back(base + 0);
    mesh_.idx.push_back(base + 1);
    mesh_.idx.push_back(base + 2);
    mesh_.idx.push_back(base + 0);
    mesh_.idx.push_back(base + 2);
    mesh_.idx.push_back(base + 3);
  }
  dirty_ = false;
}

/* 128x192 RGBA, Image row 0 = toe (top), deterministic per-pixel function.
   Depression = union of forefoot/heel/toebar ellipses; per-pixel min
   normalized distance d drives a smoothfalloff: dark blue depression
   core (alpha up to ~230) inside d<1, plus a bright pushed-snow rim in
   a wider band just outside d in (1.0, 1.28] for distance contrast.
   Left/right symmetric by construction. */
Image FootprintTrail::makeTexture() {
  const int W = 128, H = 192;
  Image img(W, H, 0, 0, 0, 0);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const float u = ((float)x + 0.5f) / (float)W;
      const float v = ((float)y + 0.5f) / (float)H; /* v=0 at toe (row 0) */
      const float dFore = ellipseD(u, v, 0.50f, 0.30f, 0.30f, 0.20f);
      const float dHeel = ellipseD(u, v, 0.50f, 0.78f, 0.24f, 0.17f);
      const float dToe  = ellipseD(u, v, 0.50f, 0.10f, 0.26f, 0.07f);
      float d = dFore;
      if (dHeel < d) d = dHeel;
      if (dToe < d) d = dToe;

      /* Depression: 1 at core -> 0 at rim (d=1). Firmer plateau so the
         dark core reads at distance-16 ridge shots. */
      const float core = sstep(1.15f - d);
      /* Bright rim: wider band just outside the depression (to 1.28),
         peaks near d~1.14, for stronger edge contrast at distance. */
      float rim = 0.f;
      if (d > 1.0f) {
        float t = (d - 1.0f) / 0.28f; /* 0 at rim -> 1 at 1.28 */
        rim = std::sin(clampf(t, 0.f, 1.f) * 3.14159265f);
        rim *= rim;
      }

      /* Alpha-composite the rim OVER the depression (rim sits outside,
         so over() keeps the ~230 core and ~115 rim peaks distinct). */
      const float aDep = core * 230.f;
      const float aRim = rim * 115.f;
      const float aTot = aDep + aRim * (1.f - aDep / 255.f);
      if (aTot < 0.5f) {
        img.set(x, y, 0, 0, 0, 0);
        continue;
      }
      /* over() color weights: dep contributes aDep/aTot, rim the rest.
         Depression core is darker/bluer than before (was 96,112,132)
         so it reads as a shadowed hollow against snow. */
      const float wDep = aDep / aTot, wRim = 1.f - wDep;
      const uint8_t r = (uint8_t)clampf(wDep * 62.f + wRim * 218.f, 0.f, 255.f);
      const uint8_t g = (uint8_t)clampf(wDep * 84.f + wRim * 230.f, 0.f, 255.f);
      const uint8_t b = (uint8_t)clampf(wDep * 118.f + wRim * 242.f, 0.f, 255.f);
      img.set(x, y, r, g, b, (uint8_t)clampf(aTot, 0.f, 255.f));
    }
  }
  return img;
}

} // namespace aa
