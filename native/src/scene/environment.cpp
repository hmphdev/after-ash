#include "scene/environment.hpp"
#include "scene/fractal_tree.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace aa {
namespace {

constexpr float kPi = 3.14159265f;
const Vec3 kOne{1.f, 1.f, 1.f};

/* Material ids (order fixed by environment.hpp / World::init). */
constexpr int kMatGround = 0;
constexpr int kMatStone = 1;
constexpr int kMatStoneDark = 2;
constexpr int kMatRock = 3;
constexpr int kMatSnow = 4;
constexpr int kMatWood = 5;
constexpr int kMatWoodDark = 6;
constexpr int kMatIron = 7;
constexpr int kMatBanner = 8;
/* kMatSnowPatch (24) lives in scene/environment.hpp as the shared slot
   contract with World::init / Renderer — no duplicate definition here
   (an aa::anonymous-namespace duplicate would make lookup ambiguous). */

void addItem(Environment& env, Mesh mesh, const Vec3& pos, const Vec3& euler,
             const Vec3& scale, int materialId, bool castShadow = true) {
  DrawItem item;
  item.mesh = std::move(mesh);
  item.pos = pos;
  item.euler = euler;
  item.scale = scale;
  item.materialId = materialId;
  item.castShadow = castShadow;
  env.items.push_back(std::move(item));
}

/* World point of a palisade/arch-local point under yaw (and uniform scale). */
Vec3 localToWorld(const Vec3& origin, float yaw, float scale, const Vec3& local) {
  return Mat4::fromTRS(origin, {0, yaw, 0}, {scale, scale, scale}).transformPoint(local);
}

/* Push `src` into `parts` with per-part jitter (pos/rot/scale), in the
   caller's local space. Draw order is fixed: 9 rng draws (3 pos, 3 rot,
   3 scale). */
void pushPart(std::vector<Mesh>& parts, const Mesh& src, const Vec3& pos,
              const Vec3& euler, const Vec3& scale, Rng& rng, float jitP,
              float jitR, float jitS) {
  Vec3 jpos{pos.x + rng.range(-jitP, jitP), pos.y + rng.range(-jitP, jitP) * .6f,
            pos.z + rng.range(-jitP, jitP)};
  Vec3 jeul{euler.x + rng.range(-jitR, jitR), euler.y + rng.range(-jitR, jitR),
            euler.z + rng.range(-jitR, jitR)};
  Vec3 jscl{scale.x * rng.range(1.f - jitS, 1.f + jitS),
            scale.y * rng.range(1.f - jitS, 1.f + jitS),
            scale.z * rng.range(1.f - jitS, 1.f + jitS)};
  parts.push_back(transformed(src, jpos, jeul, jscl));
}

/* w16 weathered masonry helpers: LOCAL Rng only (zero main-stream draws),
   so replacing plain boxes/cylinders with chipped ashlar cannot shift any
   downstream collider, item or banner placement. */
uint64_t stoneSeed(float a, float b, float c, int k) {
  const uint32_t ia = (uint32_t)std::lround(a * 1000.f + 100000.f);
  const uint32_t ib = (uint32_t)std::lround(b * 1000.f + 100000.f);
  const uint32_t ic = (uint32_t)std::lround(c * 1000.f + 100000.f);
  uint64_t h = 0xACED3000ull ^ ((uint64_t)ia * 374761393u)
             ^ ((uint64_t)ib * 668265263u) ^ ((uint64_t)ic * 2246822519u)
             ^ ((uint64_t)(uint32_t)k * 3266489917u);
  h = (h ^ (h >> 13)) * 1274126177ull;
  return h ^ (h >> 16);
}
Mesh chippedBlock(float w, float h, float d, float a, float b, float c,
                  int k, int chips = 9) {
  Rng lr(stoneSeed(a, b, c, k));
  return makeChippedAshlar(lr, w, h, d, chips);
}
Mesh chippedDrum(float rT, float rB, float h, int seg, float a, float b,
                 float c, int k) {
  Mesh base = makeCylinder(rT, rB, h, seg);
  return chipFacets(base, stoneSeed(a, b, c, k), .055f);
}
/* Runs makeRock on the caller's Rng (identical draw count/order) and adds
   deterministic chipped cleavage facets with zero extra Rng draws. */
Mesh chippedRock(float r, Rng& rng, float x, float z, int k,
                 float flattenY = .68f, float amount = .045f) {
  return chipFacets(makeRock(r, rng, flattenY), stoneSeed(x, z, r, k), amount);
}

/* Ashlar column appended to `parts` in arch-local space: base block,
   stacked faceted drums, then a capital block (intact) or a jagged
   broken top with a tilted fragment (broken). Column floor is y=0.
   Returns the local top height (capital top, or fragment top when
   broken) and optionally reports a snow-cap centre on that top.
   (For broken columns the reported top is the nominal fragment top;
   the cap is sunk relative to that nominal height, so on the jagged
   fragment it may sit partly inside the tilted block.) */
float appendAshlarColumn(std::vector<Mesh>& parts, float colX, float h,
                         Rng& rng, bool broken, float breakDrop,
                         Vec3* capSnow) {
  /* v12: massive Ref-1 piers (~1.4x v11 drum/base/capital widths, ~1.3x
     drum mesh height). DELIBERATELY keeps drumH/floorY/capH and every
     rng draw count/order identical to v11 so the main stream -- and all
     downstream world rng -- stays bit-identical. */
  const float drumH = .55f;
  const float floorY = .42f; /* top of base block */
  const float capH = .34f;

  pushPart(parts, chippedBlock(1.72f, .56f, 1.58f, colX, h, 0.f, 1, 10),
           {colX, .28f, 0}, {0, 0, 0}, {1, 1, 1}, rng, .02f, .04f, .06f);

  float topTarget = broken ? (h - breakDrop) : h;
  float drumSpan = topTarget - (broken ? .31f : capH) - floorY;
  int drums = std::max(1, (int)std::lround(drumSpan / drumH));
  float actualTop = floorY + drums * drumH;
  float rCol = rng.range(.64f, .72f);

  for (int i = 0; i < drums; ++i) {
    float rT = rCol * rng.range(.94f, 1.02f);
    float rB = rCol * rng.range(.94f, 1.02f);
    Vec3 pos{colX, floorY + drumH * (i + .5f), 0};
    Vec3 eul{0, rng.range(0.f, kPi), 0};
    if (broken && i >= drums - 2) {
      /* jagged broken top: upper drums shift off-axis progressively */
      float k = (float)(i - (drums - 2)) + 1.f; /* 1 or 2 */
      pos.x += rng.range(-.08f, .13f) * k;
      pos.z += rng.range(-.08f, .08f) * k;
      eul.x += rng.range(-.12f, .12f) * k;
      eul.z += rng.range(-.15f, .15f) * k;
    }
    pushPart(parts, chippedDrum(rT, rB, drumH * 1.30f, 10,
                                colX, h, (float)i, 2 + i),
             pos, eul, {1, 1, 1}, rng, .015f, .03f, .05f);
  }

  float topY;
  if (!broken) {
    pushPart(parts, chippedBlock(1.66f, .46f, 1.52f, colX, h, 1.f, 20, 10),
             {colX, actualTop + capH * .5f, 0}, {0, 0, 0}, {1, 1, 1},
             rng, .02f, .04f, .06f);
    topY = actualTop + .40f;
  } else {
    float fragW = rng.range(.80f, 1.10f);
    pushPart(parts, chippedBlock(fragW, .46f, fragW * .9f,
                                 colX, h, fragW, 21, 11),
             {colX + rng.range(-.10f, .18f), actualTop + .19f,
              rng.range(-.10f, .10f)},
             {rng.range(-.15f, .15f), rng.range(0.f, kPi), rng.range(-.22f, .22f)},
             {1, 1, 1}, rng, .03f, .05f, .1f);
    topY = actualTop + .42f;
  }
  if (capSnow) *capSnow = {colX, topY, 0};
  return topY;
}

/* Segmented XY cloth (facing +Z, centered) so the game loop can ripple
   interior vertices; makeQuad() has only corners.
   v14: Ref-1 tattered swallowtail hem — the top edge (v=1) stays exactly
   straight at y=+h/2 so the recorded banner topPos remains consistent with
   the cloth, while the bottom edge rises into a central V-notch with
   jagged per-column fray and frayed/tapered outer edges. The hem lift is
   blended by (1-v) across rows, so dy/dv = h - hem > 0 everywhere and no
   triangles fold or degenerate. Fixed fray table => zero rng draws. */
Mesh makeBannerCloth(float w, float h, int cols, int rows) {
  Mesh m;
  m.pos.reserve((size_t)(cols + 1) * (rows + 1));
  m.nrm.reserve((size_t)(cols + 1) * (rows + 1));
  m.uv.reserve((size_t)(cols + 1) * (rows + 1));
  static const float fray[9] = {.00f, .06f, .02f, .10f, .03f,
                                .12f, .02f, .07f, .00f};
  for (int iy = 0; iy <= rows; ++iy) {
    float v = (float)iy / (float)rows; /* 0 bottom .. 1 top */
    float droop = 1.f - v;
    for (int ix = 0; ix <= cols; ++ix) {
      float u = (float)ix / (float)cols;
      float notch = std::max(0.f, 1.f - std::fabs(u - .5f) * 3.2f);
      float hem = (.26f * notch + fray[ix % 9]) * h;
      float side = 1.f - (.10f + .05f * std::sin(v * 17.f)) * droop * droop;
      float x = (u - .5f) * w * side;
      float y = (v - .5f) * h + hem * droop;
      float z = (.055f * std::sin(u * 9.f + v * 5.f)
               + .022f * std::sin(u * 17.f - v * 3.f)) * droop;
      m.pos.push_back({x, y, z});
      m.nrm.push_back({0, 0, 1});
      m.uv.push_back({u, v});
    }
  }
  for (int iy = 0; iy < rows; ++iy) {
    for (int ix = 0; ix < cols; ++ix) {
      uint32_t a = (uint32_t)(iy * (cols + 1) + ix);
      uint32_t b = a + 1;
      uint32_t c = a + (uint32_t)(cols + 1);
      uint32_t d = c + 1;
      m.idx.push_back(a); m.idx.push_back(b); m.idx.push_back(c);
      m.idx.push_back(b); m.idx.push_back(d); m.idx.push_back(c);
    }
  }
  return m;
}

/* w16 dry-grass tuft: finer, sparser winter stalks — 9 slender curved blades
   (2-segment tapered triangular prisms with a drooping wind bend) instead of
   v20's 6 thick spider-like brown cone spikes. Root radius ~4-6mm tapering to
   a point, varying heights .55-1.15x h and outward tilt .22-.70 rad, with the
   blade tips bent downwind (+X/-Z). Local Rng only. */
Mesh makeGrassTuft(Rng& rng, float h, float spread) {
  std::vector<Mesh> blades;
  blades.reserve(9);
  const float az0 = rng.range(0.f, 2.f * kPi);
  for (int i = 0; i < 9; ++i) {
    const float a = az0 + (float)i / 9.f * 2.f * kPi + rng.range(-.28f, .28f);
    const float bh = h * rng.range(.52f, 1.12f);
    const float tilt = rng.range(.22f, .68f);
    const float rad = .0055f * rng.range(.75f, 1.30f);
    const Vec3 dir{std::cos(a) * std::sin(tilt), std::cos(tilt),
                   std::sin(a) * std::sin(tilt)};
    const Vec3 eul{std::asin(clampf(dir.z, -1.f, 1.f)), a,
                   -std::atan2(dir.x, dir.y)};
    const float off = spread * rng.range(.03f, .30f);
    const Vec3 foot{std::cos(a) * off, -.015f, std::sin(a) * off};
    /* Two tapered segments per blade with a slight downwind lean at the tip. */
    const Vec3 mid = foot + dir * (bh * .55f);
    const Vec3 tip = mid + (dir + Vec3{.18f, -.22f, -.08f}).normalized() * (bh * .48f);
    auto seg = [&](const Vec3& p0, const Vec3& p1, float r0, float r1) {
      const Vec3 d = p1 - p0;
      const float len = d.length();
      const Vec3 dn = d / len;
      const Vec3 right = Vec3{-dn.z, 0.f, dn.x};
      const Vec3 rr = (right.length() > 1e-4f) ? right.normalized() : Vec3{1.f, 0.f, 0.f};
      const Vec3 fwd = rr.cross(dn).normalized();
      Mesh m;
      constexpr int S = 3;
      Vec3 q0[S], q1[S];
      for (int k = 0; k < S; ++k) {
        const float th = 2.f * kPi * (float)k / (float)S;
        const Vec3 radv = rr * (std::cos(th) * r0) + fwd * (std::sin(th) * r0 * .55f);
        const Vec3 rad1 = rr * (std::cos(th) * r1) + fwd * (std::sin(th) * r1 * .55f);
        q0[k] = p0 + radv; q1[k] = p1 + rad1;
      }
      auto tri = [&](const Vec3& va, const Vec3& vb, const Vec3& vc) {
        const Vec3 n = (vb - va).cross(vc - va);
        if (n.length() < 1e-9f) return;
        const Vec3 nn = n.normalized();
        const uint32_t b = (uint32_t)m.pos.size();
        for (const Vec3& v : {va, vb, vc}) {
          m.pos.push_back(v); m.nrm.push_back(nn); m.uv.push_back({0.f, 0.f});
        }
        m.idx.push_back(b); m.idx.push_back(b + 1); m.idx.push_back(b + 2);
      };
      for (int k = 0; k < S; ++k) {
        const int j = (k + 1) % S;
        tri(q0[k], q0[j], q1[k]);
        tri(q0[j], q1[j], q1[k]);
      }
      return m;
    };
    blades.push_back(seg(foot, mid, rad, rad * .62f));
    blades.push_back(seg(mid, tip, rad * .62f, .0004f));
  }
  return merged(blades);
}

/* v25: tall, narrow draped cloth with deep vertical folds, weathered
   stains, a soft rounded irregular hem and a gently sagging top edge.
   The 24x16 grid carries warped sinusoidal + low-frequency-noise pleats
   in X/Z (with smooth accumulated normals) so firelight breaks the cream
   face into irregular vertical light/shadow bands instead of even strips.
   UVs sample the clean outer strips of tex.banner (u 0.01..0.23 and
   0.76..0.98, v 0.25..0.97), avoiding both the dark central sigil circle
   and the zero-alpha sawtooth bottom tears while keeping the woven fold
   shading, water drips and weather stains. Hem = 3 rounded tear bays +
   2 shallow rounded fray bays, all with smooth cosine shoulders; the two
   pole attachment corners stay at y=+h/2 while the top edge sags in a
   shallow catenary with small varied notches between them, so topPos error
   remains 0.0000 and dy/dv = h - 1.6*hem - 5*topDrop > 0.
   Local Rng only. */
Mesh makeSoftTatteredBanner(Rng& rng, float w, float h) {
  constexpr int kCols = 24, kRows = 16;
  struct Tear { float c, hw, d, pow; };
  Tear tears[7];
  for (int i = 0; i < 3; ++i) {
    tears[i] = {rng.range(.12f, .88f), rng.range(.060f, .125f),
                rng.range(.095f, .185f), rng.range(1.10f, 1.65f)};
  }
  for (int i = 3; i < 7; ++i) {
    tears[i] = {rng.range(.10f, .90f), rng.range(.018f, .040f),
                rng.range(.075f, .155f), rng.range(1.50f, 2.40f)};
  }
  const float pA = rng.range(0.f, kPi * 2.f);
  const float pB = rng.range(0.f, kPi * 2.f);
  const float liftL = rng.range(.020f, .048f);
  const float liftR = rng.range(.020f, .048f);

  /* Slight asymmetric catenary sag between the two pole attachment rings
     plus 3 small varied top-edge notches (all interior, so corners stay
     exactly pinned at y=+h/2). */
  const float sag = h * rng.range(.028f, .042f);
  const float sagSkew = rng.range(-.22f, .22f);
  struct Notch { float c, hw, d; };
  Notch notches[3];
  for (int i = 0; i < 3; ++i) {
    notches[i] = {rng.range(.20f, .80f), rng.range(.040f, .075f),
                  h * rng.range(.006f, .015f)};
  }
  auto topDropAt = [&](float u) {
    float drop = sag * std::pow(std::max(0.f, std::sin(u * kPi)), 1.35f)
               * (1.f + sagSkew * (u - .5f));
    for (const Notch& n : notches) {
      const float q = std::fabs(u - n.c) / n.hw;
      if (q < 1.f) drop += n.d * std::pow(.5f + .5f * std::cos(q * kPi), 1.5f);
    }
    return drop;
  };

  /* Deep vertical drape: ~2.3-3.6 pleats across the width, with warped
     u-phase and smoothed per-column noise/amplitude so neither fold
     spacing nor fold depth is mechanically periodic. */
  const float folds = rng.range(1.55f, 2.25f);
  const float fPhase = rng.range(0.f, kPi * 2.f);
  const float fPhase2 = rng.range(0.f, kPi * 2.f);
  const float wPhase = rng.range(0.f, kPi * 2.f);
  const float warpA = rng.range(.030f, .060f);
  /* w16: deep irregular vertical drape folds (~1.6x v25) so firelight breaks
     the cream cloth into pronounced light/shadow pleats instead of a flat
     striped sheet. */
  const float foldAmp = w * rng.range(.062f, .085f);
  float colNoise[kCols + 1], smoothNoise[kCols + 1];
  float colAmp[kCols + 1], smoothAmp[kCols + 1];
  for (int ix = 0; ix <= kCols; ++ix) {
    colNoise[ix] = rng.range(-1.f, 1.f);
    colAmp[ix] = rng.range(.72f, 1.28f);
  }
  for (int ix = 0; ix <= kCols; ++ix) {
    const int a = std::max(0, ix - 1), b = std::min(kCols, ix + 1);
    smoothNoise[ix] = (colNoise[a] + 2.f * colNoise[ix] + colNoise[b]) * .25f;
    smoothAmp[ix] = (colAmp[a] + 2.f * colAmp[ix] + colAmp[b]) * .25f;
  }

  auto hemAt = [&](float u) {
    float lift = .018f + .012f * std::sin(u * 7.3f + pA)
                       + .008f * std::sin(u * 15.1f + pB);
    lift += liftL * std::pow(std::max(0.f, 1.f - u / .14f), 2.f);
    lift += liftR * std::pow(std::max(0.f, 1.f - (1.f - u) / .14f), 2.f);
    for (const Tear& t : tears) {
      float q = std::fabs(u - t.c) / t.hw;
      if (q < 1.f) {
        float shoulder = std::pow(.5f + .5f * std::cos(q * kPi), t.pow);
        lift += t.d * shoulder;
      }
    }
    return std::min(lift, .265f) * h;
  };

  Mesh m;
  const int stride = kCols + 1;
  m.pos.reserve((size_t)stride * (kRows + 1));
  m.nrm.reserve(m.pos.capacity());
  m.uv.reserve(m.pos.capacity());
  m.idx.reserve((size_t)kCols * kRows * 6);
  for (int iy = 0; iy <= kRows; ++iy) {
    float v = (float)iy / (float)kRows;
    float hang = 1.f - v;
    float pleatEnv = .30f + .70f * hang; /* gathered at bar, deep at hem */
    for (int ix = 0; ix <= kCols; ++ix) {
      float u = (float)ix / (float)kCols;
      float uw = u + warpA * std::sin(u * kPi * 2.f + wPhase)
                   + .018f * std::sin(u * kPi * 4.f + fPhase2);
      float ang = uw * folds * kPi * 2.f + fPhase
                + .35f * std::sin(v * 3.2f + fPhase2);
      float pleat = std::sin(ang)
                  + .24f * std::sin(2.f * ang + fPhase2 - v * 2.1f)
                  - .10f * std::fabs(std::sin(ang * .5f + fPhase2))
                  + .32f * smoothNoise[ix];
      float amp = foldAmp * smoothAmp[ix]
                * (.88f + .12f * std::sin(u * 5.1f + fPhase));
      float x = (u - .5f) * w * (1.f - .075f * std::cos(ang))
              + .045f * w * hang * hang * std::sin(v * 5.0f + fPhase2);
      float y = (v - .5f) * h + hemAt(u) * std::pow(hang, 1.6f)
              - topDropAt(u) * std::pow(v, 5.f);
      float z = amp * pleatEnv * pleat;
      m.pos.push_back({x, y, z});
      /* Continuous wrap through 1.0->0.0 at the centre column keeps both
         half-strips clean (no dark sigil, no black torn triangles). */
      float ut = (ix <= kCols / 2)
               ? (.76f + .22f * (2.f * u))
               : (.01f + .22f * (2.f * (u - .5f)));
      m.nrm.push_back({0, 0, 1});
      m.uv.push_back({ut, .25f + .72f * v});
    }
  }
  for (int iy = 0; iy < kRows; ++iy) {
    for (int ix = 0; ix < kCols; ++ix) {
      uint32_t a = (uint32_t)(iy * stride + ix);
      uint32_t b = a + 1;
      uint32_t c = a + (uint32_t)stride;
      uint32_t d = c + 1;
      m.idx.push_back(a); m.idx.push_back(b); m.idx.push_back(c);
      m.idx.push_back(b); m.idx.push_back(d); m.idx.push_back(c);
    }
  }
  /* Centre the pinned attachment corners (max-y row) on local (0,+h/2,0)
     so the recorded banner topPos matches the cloth top to 0.0000 m. */
  float maxY = -1e9f;
  for (const Vec3& p : m.pos) maxY = std::max(maxY, p.y);
  Vec3 topSum{0, 0, 0};
  int nTop = 0;
  for (const Vec3& p : m.pos) {
    if (std::fabs(p.y - maxY) < 1e-5f) { topSum += p; ++nTop; }
  }
  topSum = topSum / (float)std::max(1, nTop);
  for (Vec3& p : m.pos) { p.x -= topSum.x; p.z -= topSum.z; }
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
    float l = acc[i].length();
    m.nrm[i] = (l > 1e-9f) ? acc[i] / l : Vec3{0, 0, 1};
  }
  return m;
}

/* ---- v12 deterministic ground relief (no rng stream use) ----
   Hash value noise + 3-octave FBM, wind-aligned sastrugi and slight
   berms around the fire, main rocks and arch feet. Blended smoothly to
   ZERO within 1.5m of the fire, the hero origin and the hero's north
   path point so the walkable courtyard and firePos (-.55,0,1.75) stay
   exactly at y=0. Ground mesh is a 96x96 grid over 40x40m (~.417m
   spacing), UV tile 6m, analytic central-difference normals. */
float hashNoise(int ix, int iz) {
  uint32_t h = (uint32_t)ix * 374761393u + (uint32_t)iz * 668265263u +
               0x9E3779B9u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return (float)((h ^ (h >> 16)) & 0xFFFFFFu) / 8388607.5f - 1.f;
}
float sstep(float t) { t = clampf(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
float valueNoise(float x, float z) {
  int ix = (int)std::floor(x), iz = (int)std::floor(z);
  float fx = sstep(x - ix), fz = sstep(z - iz);
  return lerpf(lerpf(hashNoise(ix, iz), hashNoise(ix + 1, iz), fx),
               lerpf(hashNoise(ix, iz + 1), hashNoise(ix + 1, iz + 1), fx), fz);
}
float groundHeight(float x, float z) {
  float n = .58f * valueNoise(x * .26f + 11.3f, z * .26f - 4.7f)
          + .28f * valueNoise(x * .61f - 3.1f,  z * .61f + 9.2f)
          + .14f * valueNoise(x * 1.35f + 5.4f, z * 1.35f + 2.8f);
  float h = .40f * n;
  /* wind-aligned sastrugi: wind along (.86,.51), crests along w = const */
  float w = x * .51f - z * .86f;
  h += .068f * std::sin(w * 2.7f + .55f * valueNoise(x * .4f, z * .4f))
     + .024f * std::sin(w * 5.9f + .80f * valueNoise(x * .9f + 3.f, z * .9f));
  /* slight raised berms: fire rim, big rocks, arch feet */
  float df = std::hypot(x + .55f, z - 1.75f);
  h += .075f * std::exp(-(df - 1.9f) * (df - 1.9f) / (2.f * .55f * .55f));
  static const float bigRocks[9][3] = {
      {-6.4f, -4.2f, 1.35f}, {6.1f, -4.4f, 1.2f},  {5.4f, -2.4f, 1.2f},
      {-6.2f, -1.2f, 1.3f},  {-3.4f, -5.4f, 0.7f}, {3.2f, -5.2f, 0.5f},
      {-0.6f, -5.4f, 0.9f},  {7.8f, -1.6f, 1.55f}, {-7.2f, -2.0f, 1.5f},
  };
  for (int i = 0; i < 9; ++i) {
    float dx = x - bigRocks[i][0], dz = z - bigRocks[i][1];
    float s2 = 2.f * (bigRocks[i][2] * .85f) * (bigRocks[i][2] * .85f);
    h += .065f * std::exp(-(dx * dx + dz * dz) / s2);
  }
  static const float archFeet[6][2] = {
      {-6.92f, -6.30f}, {-2.08f, -7.70f}, {1.04f, -8.53f},
      {5.76f, -7.07f},  {-3.41f, -5.94f}, {1.31f, -6.66f},
  };
  for (int i = 0; i < 6; ++i) {
    float dx = x - archFeet[i][0], dz = z - archFeet[i][1];
    h += .070f * std::exp(-(dx * dx + dz * dz) / (2.f * .95f * .95f));
  }
  /* flat walkable zone around fire, hero origin and hero north path */
  float dh = std::hypot(x - .55f, z - .5f);
  float dp = std::hypot(x - .60f, z + 2.0f);
  float dmin = std::min(df, std::min(dh, dp));
  return h * sstep((dmin - 1.5f) / 1.3f);
}
Mesh makeGroundRelief(int N, float span) {
  Mesh m;
  const int side = N + 1;
  m.pos.reserve((size_t)side * side);
  m.nrm.reserve((size_t)side * side);
  m.uv.reserve((size_t)side * side);
  m.idx.reserve((size_t)N * N * 6);
  const float step = span / (float)N, half = span * .5f;
  const float eps = .10f;
  for (int iz = 0; iz <= N; ++iz) {
    float z = -half + iz * step;
    for (int ix = 0; ix <= N; ++ix) {
      float x = -half + ix * step;
      m.pos.push_back({x, groundHeight(x, z), z});
      float dhx = (groundHeight(x + eps, z) - groundHeight(x - eps, z)) / (2.f * eps);
      float dhz = (groundHeight(x, z + eps) - groundHeight(x, z - eps)) / (2.f * eps);
      m.nrm.push_back(Vec3{-dhx, 1.f, -dhz}.normalized());
      /* same tile phase as the v11 makePlane(90,90): 6m per tile */
      m.uv.push_back({x / 6.f + 7.5f, -z / 6.f + 7.5f});
    }
  }
  for (int iz = 0; iz < N; ++iz) {
    for (int ix = 0; ix < N; ++ix) {
      uint32_t a = (uint32_t)(iz * side + ix), b = a + 1;
      uint32_t d = a + (uint32_t)side, c = d + 1;
      m.idx.push_back(a); m.idx.push_back(c); m.idx.push_back(b); /* +Y */
      m.idx.push_back(a); m.idx.push_back(d); m.idx.push_back(c);
    }
  }
  return m;
}

} // namespace

Environment buildEnvironment(Rng& rng) {
  Environment env;
  const Vec3 fire = env.firePos; /* (-0.55, 0, 1.75) */

  /* ---- ground ---- (item 0, keep first)
     v12: 96x96 relief grid over 40x40m (~.417m spacing, 6m UV tile,
     6m phase matching the old makePlane(90,90)), deterministic 3-octave
     FBM + sastrugi + berms, flat within 1.5m of fire/hero/path. */
  addItem(env, makeGroundRelief(96, 40.f), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
          kMatGround, false);

  /* ---- scattered rocks ---- */
  {
    struct Rock { float x, z, r; };
    const Rock rocks[] = {
        {-6.4f, -4.2f, 1.35f}, {6.1f, -4.4f, 1.2f}, {5.4f, -2.4f, 1.2f},
        {-6.2f, -1.2f, 1.3f}, {-3.4f, -5.4f, 0.7f}, {3.2f, -5.2f, 0.5f},
        {-0.6f, -5.4f, 0.9f}, {7.8f, -1.6f, 1.55f}, {-7.2f, -2.0f, 1.5f},
    };
    for (const Rock& rk : rocks) {
      float yaw = rng.range(0.f, 2.f * kPi);
      addItem(env, chippedRock(rk.r, rng, rk.x, rk.z, 1, .68f, .055f),
              {rk.x, rk.r * .28f + groundHeight(rk.x, rk.z), rk.z},
              {0, yaw, 0}, {1, 1, 1}, kMatRock);
      env.colliders.push_back({rk.x, rk.z, rk.r * 1.05f});
    }
    /* snow settled on two rock tops (items follow the rocks): flattened
       rock meshes y-scaled .14 (was .18) (earlier squashed spheres read
       as bright UFO discs). Seated lower (see below) so only ~.02-.04m
       stands proud of the host top (host rock top ~r*1.0 in Y before
       its +.28r seating). Same count (2) and same 4 rng draws (ang,
       off, size, yaw) as the sphere caps, so downstream draws are
       bit-identical. */
    const int capRocks[] = {3, 4};
    for (int c = 0; c < 2; ++c) {
      const Rock& rk = rocks[capRocks[c]];
      float ang = rng.range(0.f, 2.f * kPi);
      float off = rk.r * rng.range(.2f, .32f);
      float cr = rk.r * rng.range(.4f, .5f) * .75f;
      /* cap mesh top is ~+.68*cr (makeRock flattenY) before the .14
         y-scale -> ~.095*cr above cap centre (displacement .78-1.18x
         spreads the crest .08-.11*cr, and the host surface under the
         offset footprint sits ~.1*rk.r below the host apex). Seat
         centre at rk.r*.874 - .10*cr (host sits at rk.r*.28; .02 lower
         than before) so the crest lands ~.02-.04m proud of the local
         host surface (was .02-.06); the harness measures proud vs the
         highest host vertex in the footprint and vs the design
         crest-minus-host-surface. Displacement uses a LOCAL rng
         seeded from cr so the main stream (and every downstream item)
         stays bit-identical to the sphere-cap draws. */
      Vec3 w{rk.x + std::cos(ang) * off,
             rk.r * .874f - .10f * cr - .015f + groundHeight(rk.x, rk.z),
             rk.z + std::sin(ang) * off};
      Rng capRng(0xACED0101ull + (uint64_t)c * 977ull +
                 (uint64_t)std::lround(cr * 10000.f));
      Mesh cap = chipFacets(makeRock(cr, capRng),
                            stoneSeed(rk.x, rk.z, cr, 2), .025f);
      /* v16: cold, feathered snow-patch material + .015m deeper seat so
         these dusted rock-top caps blend into the night-lit stone. */
      addItem(env, cap, w, {0, rng.range(0.f, kPi), 0}, {1, .14f, 1},
              kMatSnowPatch, false);
    }
  }

  /* ---- snow drifts ----
     v11: the old makeSphere(...18,12) drifts read as smooth hard-edged
     WHITE ELLIPSES from the elevated courtyard/court-trail cameras: drift
     slot 4 at (2.9,-4.6) projected to NDC x .909..1.466, y .197..300
     (y~265 in the court shot) and x .802..1.510, y -.158..004 (y~375 on
     the trail walk), clipping the right frame edge as a glossy white
     semi-ellipse. Every drift is now an irregular faceted snow patch
     (flattened makeRock, local Rng per slot): same low height, small
     footprint, angular broken silhouette instead of a smooth disc.
     The old loop consumed zero main-stream rng draws, so local Rng
     seeding keeps all downstream items bit-identical. Slot 4 is also
     shrunk (.72x) and nudged +.45x/-.15z so its faceted edge stays out
     of the frame (or at most a small angular sliver) in both cameras. */
  {
    struct Drift { float x, z, r; };
    const Drift drifts[] = {
        {-4.9f, -2.4f, 1.0f}, {4.4f, -2.8f, 0.8f}, {6.2f, -1.8f, 0.9f},
        {-5.6f, -0.6f, 0.85f}, {2.9f, -4.6f, 0.7f},
        /* three more, tucked against rock bases and the wall stub */
        {-6.6f, -4.0f, 0.9f}, {5.9f, -3.1f, 0.75f}, {-4.6f, -3.2f, 0.7f},
    };
    for (int i = 0; i < 8; ++i) {
      const Drift& d = drifts[i];
      float rr = d.r * ((i == 4) ? .72f : .90f);
      float dx = (i == 4) ? .45f : 0.f;
      float dz = (i == 4) ? -.15f : 0.f;
      Rng patchRng(0xACED0300ull + (uint64_t)i * 977ull +
                   (uint64_t)std::lround(d.r * 10000.f));
      /* v16: flatten .22 -> .16 and sink .015m so the drifts read as
         dusted snow patches rather than thick bright mounds, now on the
         cold soft-edged mat-24 slot. */
      addItem(env, chipFacets(makeRock(rr, patchRng),
                              stoneSeed(d.x, d.z, rr, 3), .025f),
              {d.x + dx, .005f + groundHeight(d.x + dx, d.z + dz), d.z + dz},
              {0, 0, 0}, {1.25f, .16f, 1.f}, kMatSnowPatch, false);
    }
  }

  /* ---- ruined arches: ashlar voussoir rings over stacked-drum columns.
     One merged stone item (mat 1) per arch, one merged stoneDark item
     (mat 2: fallen stub + chunk, plus the fallen apex piece on the
     truncated arch), thin snow slabs/discs on column tops and two
     crown voussoirs, and mat-3 rubble rocks at the feet. Colliders stay
     at the column feet with r ~ 0.8*scale. */
  {
    struct Arch {
      float x, z, yaw, h, scale;
      int brokenSide;   /* -1 left column broken, +1 right column broken */
      bool gapRight;    /* ring truncated before the crown (fallen apex) */
    };
    /* v12 Ref-1 composition: three enlarged/thickened arches (scale
       .85-.90 -> 1.06-1.12, colX 2.1 -> 2.25, rise 1.32 -> 1.55,
       voussoir bw/bh/bd ~1.45-1.5x). Springing heights h stay at their
       v11 values (2.5/2.5/2.2) so drum counts and every main rng draw
       stay bit-identical to v11. Exact courtyard-camera NDC spans
       (harness): LEFT x[-1.83,+.17] y[.41,1.18], MAIN x[-.89,+1.08]
       y[.34,1.06], RIGHT x[+.41,+2.56] y[.28,1.15]; MAIN crown y 1.04
       sits just at the top edge while both flanking rings extend above
       it, and no column intrudes on hero (NDC x .10..31, y -.16..16)
       or the brazier (x -.85..-.04, y -.39..-.05). */
    const Arch arches[] = {
        {-4.5f, -7.0f, .28f, 2.5f, 1.12f, -1, false},
        {3.4f, -7.8f, -.30f, 2.5f, 1.10f, 1, true},
        {-1.05f, -6.3f, .15f, 2.2f, 1.06f, 1, false},
    };
    const float colX = 2.25f;
    for (const Arch& a : arches) {
      std::vector<Mesh> parts;
      std::vector<Mesh> darkParts;
      parts.reserve(36);
      darkParts.reserve(6);

      float drop = rng.range(.7f, 1.05f);
      Vec3 capSnowL{0, 0, 0}, capSnowR{0, 0, 0};
      float topL = appendAshlarColumn(parts, -colX, a.h, rng, a.brokenSide < 0,
                                      drop, &capSnowL);
      float topR = appendAshlarColumn(parts, colX, a.h, rng, a.brokenSide > 0,
                                      drop, &capSnowR);
      float brokenTop = (a.brokenSide < 0) ? topL : topR;

      /* arch ring: voussoir stones along a semicircle, jittered. On the
         truncated arch the ring stops before the crown; on arches with a
         broken column the end stone slips down onto the broken top. */
      const float R = colX;
      const float springY = a.h;
      const int nV = 11;
      const float rise = 1.55f; /* v12: 1.32 -> 1.55 (taller, heavier ring) */
      const float gapStart = a.gapRight ? .62f : 1.01f;
      /* voussoir geometry (pre-jitter) per ring index, kept so the crown
         snow caps can sit on the actual block top, aligned to it */
      struct Vou { float bw, bh, bd; Vec3 pos; float theta; };
      std::vector<Vou> vous(nV);
      for (int i = 0; i < nV; ++i) {
        float t = (float)i / (float)(nV - 1);
        if (t > gapStart) continue;
        float ang = kPi * (1.f - t); /* pi..0, left spring to right spring */
        float bw = rng.range(1.42f, 1.62f);
        float bh = rng.range(.72f, .86f);
        float bd = rng.range(1.28f, 1.48f);
        Vec3 pos{std::cos(ang) * R, springY + std::sin(ang) * rise, 0};
        float theta = ang - kPi / 2.f;
        Vec3 eul{0, rng.range(-.05f, .05f), theta};
        bool brokenEnd = (a.brokenSide < 0 && i == 0) ||
                         (a.brokenSide > 0 && i == nV - 1);
        if (brokenEnd) {
          pos.y = std::min(pos.y, brokenTop + bh * .42f);
          eul.z += (a.brokenSide < 0 ? -1.f : 1.f) * rng.range(.15f, .28f);
          theta = eul.z;
        }
        vous[i] = {bw, bh, bd, pos, theta};
        /* w16 chipped ashlar voussoir with mortar-bevel edges (local Rng:
           zero extra main-stream draws, exact pushPart jitter preserved). */
        pushPart(parts, chippedBlock(bw, bh, bd, a.x, (float)i, bw, 30 + i, 10),
                 pos, eul, {1, 1, 1}, rng, .035f, .035f, .08f);
      }
      /* fallen apex chunk near the gap (stoneDark) */
      if (a.gapRight) {
        float ang = kPi * (1.f - .72f);
        pushPart(darkParts, chippedBlock(1.55f, .78f, 1.35f, a.x, 1.f, ang, 40, 11),
                 {std::cos(ang) * R + .25f,
                  springY + std::sin(ang) * rise - .15f, .25f},
                 {0, 0, ang - kPi / 2.f}, {1, 1, 1}, rng, .05f, .05f, .07f);
      }

      /* stoneDark stub + fallen chunk at the foot of the broken column */
      {
        float stubX = (float)a.brokenSide * colX;
        pushPart(darkParts, chippedDrum(.62f, .70f, .86f, 10, a.x, stubX, .62f, 41),
                 {stubX, .43f, .62f}, {0, rng.range(0.f, kPi), 0},
                 {1, 1, 1}, rng, .04f, .05f, .05f);
        pushPart(darkParts, chippedBlock(1.75f, .74f, 1.28f, a.x, stubX, 1.10f, 42, 11),
                 {stubX + rng.range(-.3f, .5f), .37f, 1.10f},
                 {rng.range(-.12f, .12f), rng.range(-.5f, .5f),
                  rng.range(-.12f, .12f)},
                 {1, 1, 1}, rng, .05f, .06f, .08f);
      }
      /* v19 dark broken lintel + spandrel masonry (stoneDark mat2) above
         the arch ring: Ref-1 needs misty blue-grey depth through the arch
         openings, so the old 6-block near-continuous lintel band is broken
         into 3 ragged blocks with wide sky/fog gaps. Keeps the heavy upper
         silhouette without walling off the openings. Appended to darkParts
         with a LOCAL rng: zero main-stream draws, zero extra items. */
      {
        Rng lintRng(0xACED0600ull + (uint64_t)std::lround(a.x * 100.f + 1000.f));
        float spanW = 2.f * (colX + 1.05f);
        const int raggedSlots[3] = {0, 4, 7};
        for (int ki = 0; ki < 3; ++ki) {
          int k = raggedSlots[ki];
          float bx = -spanW * .5f + (k + .5f) * (spanW / 8.f);
          float bh2 = lintRng.range(.62f, 1.10f);
          float by = springY + rise - .10f + bh2 * .5f;
          const float bw2 = spanW / 8.f * lintRng.range(.72f, 1.02f);
          const float bd2 = lintRng.range(.95f, 1.25f);
          darkParts.push_back(transformed(
              chippedBlock(bw2, bh2, bd2, a.x, bx, by, 50 + ki, 10),
              {bx + lintRng.range(-.10f, .10f), by, -.32f},
              {0, lintRng.range(-.08f, .08f), lintRng.range(-.13f, .13f)},
              {1, 1, 1}));
        }
        /* dark spandrel haunch blocks bridging ring shoulders to lintel */
        for (float sx : {-1.f, 1.f}) {
          float bx = sx * (colX * .80f);
          float by = springY + rise * .45f;
          const float bw3 = lintRng.range(.85f, 1.10f);
          const float bh3 = lintRng.range(.60f, .85f);
          darkParts.push_back(transformed(
              chippedBlock(bw3, bh3, 1.10f, a.x, bx, by, 60 + (int)sx, 9),
              {bx, by, -.28f},
              {0, lintRng.range(-.08f, .08f), sx * lintRng.range(.04f, .14f)},
              {1, 1, 1}));
        }
      }

      /* seat whole arch on the relief (sink .06m so neither foot floats) */
      float ay = groundHeight(a.x, a.z) - .06f;
      addItem(env, merged(parts), {a.x, ay, a.z}, {0, a.yaw, 0},
              {a.scale, a.scale, a.scale}, kMatStone);
      addItem(env, merged(darkParts), {a.x, ay, a.z}, {0, a.yaw, 0},
              {a.scale, a.scale, a.scale}, kMatStoneDark);

      /* snow caps: column tops + two mid-crown voussoirs (rng-picked).
         Thin slabs/discs seated on the host's top face (v8 redesign:
         squashed spheres read as bright UFO discs even when seated;
         v9 caps still read as bright white patches, so footprints and
         thickness shrink again). Crown caps are thin BOX slabs
         following each selected voussoir's top: size (bw*.28, .05,
         bd*.42) with the centre sunk .016 into the block top, exact
         block-tangent orientation (the Ry+Rz extraction below) plus a
         per-cap yaw jitter +-+.06 about the block normal and an
         along-tangent offset +-.08*bw. Column caps are thin CYLINDER
         discs (rTop=rBot= .29*(cr/.475), h=.05, seg 10) sunk .018 into
         the drum/capital top.
         Only voussoirs whose top faces upward-ish are eligible:
         the block top normal after Rz(theta) is (-sin theta,
         cos theta, 0), so the candidate filter keeps blocks with
         cos(theta)>.3 (top tilts up, not sideways/down) and
         |sin(theta)|<.95 (not a spring stone standing on edge);
         in practice the t in [.15,.88] window already excludes the
         spring stones. The same count (2 per arch) is picked by the
         same irange draws as before.
         rng draws keep the old sequence: two irange picks, then per
         cap one size range() and one range() in the same slots. The
         size draw scales the slab/disc footprint +-10%; the second
         draw is split: crown caps reuse it for the along-tangent
         offset, column caps consume it unused (discs are
         yaw-symmetric), so the total draw count per arch is
         unchanged and rubble/wall/palisade/scatter stay
         bit-identical. Yaw jitter is derived from the size draw
         (no extra draw): yawJ = (cr-.475)/.075*.06, within +-+.06.
         Host blocks are pushPart-jittered after their top points are
         taken, so measured proud varies ~+-.02m around design. */
      {
        struct CapSpec {
          Vec3 top;     /* host top-face centre, arch-local */
          float baseS;  /* nominal footprint scale (crown: bw; column: drumR) */
          float bw, bd; /* crown block footprint (0 for columns) */
          bool crown;
          float theta;  /* block tilt about arch-local Z (0 upright) */
        };
        std::vector<CapSpec> specs;
        specs.push_back({capSnowL, .52f, 0.f, 0.f, false, 0.f});
        specs.push_back({capSnowR, .52f, 0.f, 0.f, false, 0.f});
        std::vector<int> cand;
        for (int i = 0; i < nV; ++i) {
          float t = (float)i / (float)(nV - 1);
          if (t > gapStart || t < .15f || t > .88f) continue;
          /* upward-facing top only: block top normal (-sin,cos,0) must
             have cos(theta)>.3 (top tilts up, not sideways/down) and
             |sin(theta)|<.95 (not a spring stone standing on edge) */
          float th = vous[i].theta;
          if (std::cos(th) <= .3f || std::fabs(std::sin(th)) >= .95f) continue;
          cand.push_back(i);
        }
        /* CapSpec for crown picks is filled in below, in the per-cap
           loop, so the along-tangent offset draw lands in the same
           slot the old yaw draw occupied (count preserved). */
        std::vector<int> picks;
        if (cand.size() >= 2) {
          int i0 = rng.irange(0, (int)cand.size() - 1);
          int i1 = rng.irange(0, (int)cand.size() - 1);
          if (i1 == i0) i1 = (i1 + 1) % (int)cand.size();
          picks = {cand[i0], cand[i1]};
          for (int vi : picks) {
            const Vou& v = vous[vi];
            specs.push_back({{0, 0, 0}, v.bw, v.bw, v.bd, true, v.theta});
          }
        }
        for (size_t si = 0; si < specs.size(); ++si) {
          CapSpec& sp = specs[si];
          /* two draws per cap, same slots as the old (size, yaw) pair */
          float cr = rng.range(.4f, .55f);
          float j2 = rng.range(0.f, kPi);
          float kSize = .9f + .2f * (cr - .4f) / .15f;     /* .9..1.1 */
          float yawJ = (cr - .475f) / .075f * .06f;        /* +-+.06 */
          Mesh capMesh;
          float sink;
          if (sp.crown) {
            const Vou& v = vous[picks[si - 2]];
            /* second draw reused: along-tangent centre offset
               +-+.08*bw (was +-+.15*bw for the sphere centres) */
            float along = (j2 / kPi * 2.f - 1.f) * .08f * v.bw;
            float cs0 = std::cos(v.theta), sn0 = std::sin(v.theta);
            sp.top = {v.pos.x + along * cs0 - sn0 * v.bh * .5f,
                      v.pos.y + along * sn0 + cs0 * v.bh * .5f, 0};
            /* w16 chipped snow overhang instead of a flat box slab */
            Rng capRng(stoneSeed(a.x, v.bw, cr, 71));
            capMesh = makeCorniceSlab(capRng, v.bw * .28f * kSize,
                                      v.bd * .42f * kSize, .052f);
            /* centre sunk .016 into the block top: slab top stands
               .05*.5-.016 = .009 above the nominal top face;
               measured proud vs the jittered host lands ~.01-.03
               (target band; host pushPart jitter spreads it) */
            sink = .016f;
          } else {
            /* .29*(cr/.475) (was .36*(cr/.475), drumR .5 -> .29),
               +-16% from the size draw: rr .24-.34 fits both the
               capital block (1.2 wide) and the broken fragment
               (.55-.8 wide) without overhang */
            float rr = .29f * (cr / .475f);
            /* w16 irregular chipped snow settling on the capital ledge */
            Rng capRng(stoneSeed(a.x, sp.top.x, cr, 72));
            capMesh = makeCorniceSlab(capRng, rr * 2.0f, rr * 1.85f, .052f);
            /* centre sunk .018 into the drum top: disc top stands
               .05*.5-.018 = .007 above the nominal top; measured
               proud vs the jittered host lands ~.01-.03 */
            sink = .018f;
          }
          float cs = std::cos(sp.theta), sn = std::sin(sp.theta);
          Vec3 upL{-sn, cs, 0};
          float lift = -sink;
          Vec3 ctrL{sp.top.x + upL.x * lift, sp.top.y + upL.y * lift, 0};
          Vec3 w = localToWorld({a.x, ay, a.z}, a.yaw, a.scale, ctrL);
          /* cap euler: Ry(archYaw)*Rz(theta+yawJ about block normal),
             exactly the voussoir box's world rotation plus the yaw
             jitter (its local Rz is applied first, the arch yaw
             carries it). Mat4::fromTRS is Rz*Ry*Rx, so this triple is
             NOT the same rotation: extract the exact ZYX triple of
             Ry(yaw)*Rz(theta)*Ry(yawJ) instead. For columns
             (theta=0) this reduces to Ry(archYaw+yawJ). */
          float cyaw = std::cos(a.yaw), syaw = std::sin(a.yaw);
          float cj = std::cos(yawJ), sj = std::sin(yawJ);
          /* R = Ry(psi) * Rz(theta) * Ry(yawJ), rows:
             Rz*Ry = [cs*cj, -sn, cs*sj; sn*cj, cs, sn*sj; -sj, 0, cj]
             R row0 = cyaw*row0' + syaw*row2'
                    = [cyaw*cs*cj - syaw*sj, -cyaw*sn, cyaw*cs*sj + syaw*cj]
             R row1 = row1' = [sn*cj, cs, sn*sj]
             R row2 = -syaw*row0' + cyaw*row2'
                    = [-syaw*cs*cj - cyaw*sj, syaw*sn, -syaw*cs*sj + cyaw*cj]
             ZYX extraction below reads r00,r10,r20,r21,r22 of this R
             (theta=0,yawJ=0 reduces to the old Ry(psi) triple). */
          float r00 = cyaw * cs * cj - syaw * sj;
          float r10 = sn * cj;
          float r20 = -syaw * cs * cj - cyaw * sj;
          float r21 = syaw * sn;
          float r22 = cyaw * cj - syaw * cs * sj;
          Vec3 eul{std::atan2(r21, r22), std::asin(clampf(-r20, -1.f, 1.f)),
                   std::atan2(r10, r00)};
          /* v16: courtyards caps share the cold feathered mat-24 snow
             slot (only elevated snow-tree loads stay on bright mat 4).
             Cap thickness is already .05m sunk .016/.018 into the host,
             so no extra y-flattening is applied here. */
          addItem(env, capMesh, w, eul, {a.scale, a.scale, a.scale},
                  kMatSnowPatch, false);
        }
      }

      /* rubble rocks at both column feet (mat3, small, no colliders) */
      for (float cx : {-colX, colX}) {
        for (int i = 0; i < 2; ++i) {
          float rr = rng.range(.25f, .5f);
          Vec3 lw{cx + rng.range(-.8f, .8f), rr * .3f, rng.range(.6f, 1.3f)};
          Vec3 w = localToWorld({a.x, ay, a.z}, a.yaw, a.scale, lw);
          w.y += groundHeight(w.x, w.z) - groundHeight(a.x, a.z);
          addItem(env, chippedRock(rr, rng, w.x, w.z, 4, .68f, .045f), w,
                  {0, rng.range(0.f, 2.f * kPi), 0}, {1, 1, 1}, kMatRock);
        }
      }

      for (float footX : {-colX, colX}) {
        Vec3 w = localToWorld({a.x, 0, a.z}, a.yaw, a.scale, {footX, 0, 0});
        env.colliders.push_back({w.x, w.z, .82f * a.scale});
      }
    }
  }

  /* ---- broken wall stub (two stepped rows) ---- */
  {
    std::vector<Mesh> parts;
    parts.reserve(9);
    for (int i = 0; i < 5; ++i) {
      parts.push_back(transformed(chippedBlock(1.05f, .62f, .7f, -5.9f, (float)i, 0.f, 80 + i, 9),
                                  {i * 1.05f - 2.1f, .31f + (i == 4 ? .35f : 0.f), 0},
                                  {0, rng.range(-.06f, .06f), 0}, {1, 1, 1}));
    }
    for (int i = 0; i < 4; ++i) {
      parts.push_back(transformed(chippedBlock(1.0f, .6f, .68f, -5.9f, (float)i, 1.f, 90 + i, 9),
                                  {i * 1.02f - 1.6f, .92f, 0},
                                  {0, rng.range(-.08f, .08f), 0}, {1, 1, 1}));
    }
    addItem(env, merged(parts), {-5.9f, groundHeight(-5.9f, -2.4f), -2.4f},
            {0, .85f, 0}, {1, 1, 1}, kMatStone);
    env.colliders.push_back({-5.9f, -2.4f, 1.9f});
  }

  /* ---- palisades + banners ---- */
  {
    struct Palisade { float x, z, yaw; };
    const Palisade palisades[] = {{-2.8f, -1.0f, .7f}, {-1.3f, -2.6f, .2f}};
    for (const Palisade& p : palisades) {
      std::vector<Mesh> stakes;
      std::vector<Mesh> darkWood;
      stakes.reserve(9);
      darkWood.reserve(14);
      for (int i = 0; i < 9; ++i) {
        /* v19: thicker, taller, more irregular pickets (same 4 main rng draws
           in the same order so every downstream collider stays bit-identical). */
        float h = rng.range(1.50f, 2.20f);
        float lx = (i - 4) * .34f + .055f * std::sin(i * 2.1f + p.x);
        float tilt = rng.range(-.28f, .28f);
        float yawJ = rng.range(-.08f, .08f);
        stakes.push_back(transformed(makeCylinder(.09f, .13f, h, 6),
                                     {lx, h / 2.f, 0}, {0, yawJ, tilt}, {1, 1, 1}));
        darkWood.push_back(transformed(makeCone(.105f, .28f, 6),
                                       {lx, h + .13f, 0}, {0, yawJ, tilt}, {1, 1, 1}));
      }
      /* rail + banner pole/crossbar (dark wood) */
      darkWood.push_back(transformed(makeCylinder(.05f, .05f, 3.f, 6),
                                     {0, .8f, 0}, {0, 0, kPi / 2.f}, {1, 1, 1}));
      darkWood.push_back(transformed(makeCylinder(.04f, .05f, 2.1f, 6),
                                     {-1.5f, 1.05f, 0}, {0, 0, 0}, {1, 1, 1}));
      darkWood.push_back(transformed(makeCylinder(.03f, .03f, .95f, 6),
                                     {-1.5f, 1.95f, 0}, {0, 0, kPi / 2.f}, {1, 1, 1}));
      /* leaning broken stake + fallen cross-rail on the ground */
      {
        float lh = rng.range(.9f, 1.2f);
        float leanX = rng.range(-.2f, -.08f);
        float leanZ = rng.range(.35f, .5f);
        Vec3 ctr{1.15f, lh * .42f, .28f};
        Vec3 eul{leanX, 0, leanZ};
        darkWood.push_back(transformed(makeCylinder(.04f, .07f, lh, 6), ctr, eul,
                                       {1, 1, 1}));
        Vec3 dir = Mat4::fromTRS({0, 0, 0}, eul, {1, 1, 1}).transformPoint({0, 1, 0});
        darkWood.push_back(transformed(makeCone(.055f, .2f, 6),
                                       ctr + dir * (lh * .5f + .08f), eul, {1, 1, 1}));
        darkWood.push_back(transformed(makeCylinder(.045f, .045f, 2.6f, 6),
                                       {rng.range(-.3f, .3f), .06f, .62f},
                                       {kPi / 2.f, rng.range(0.f, .4f),
                                        rng.range(-.06f, .06f)}, {1, 1, 1}));
      }
      Vec3 origin{p.x, groundHeight(p.x, p.z), p.z};
      addItem(env, merged(stakes), origin, {0, p.yaw, 0}, {1, 1, 1}, kMatWood);
      addItem(env, merged(darkWood), origin, {0, p.yaw, 0}, {1, 1, 1}, kMatWoodDark);

      int clothIndex = (int)env.items.size();
      Mesh cloth = transformed(makeBannerCloth(.85f, 1.25f, 8, 10),
                               {-1.5f, 1.35f, .06f}, {0, 0, 0}, {1, 1, 1});
      addItem(env, cloth, origin, {0, p.yaw, 0}, {1, 1, 1}, kMatBanner);
      /* cloth top edge hangs at the crossbar (y~1.95) — keep the
         recorded topPos exactly consistent with the cloth item. */
      Vec3 top = localToWorld(origin, p.yaw, 1.f, {-1.5f, 1.975f, .06f});
      env.banners.push_back({clothIndex, top});
      env.colliders.push_back({p.x, p.z, 1.6f});
    }
  }

  /* ---- ground scatter: pebbles/stones (mat3, deterministic, denser
     near fire/arch feet, sparse far) + cart-wheel/plank debris ---- */
  {
    struct Scatter { float x, z, r; };
    Scatter stones[25];
    int n = 0;
    /* near-fire stones (just outside the campfire ring) */
    for (int i = 0; i < 12; ++i) {
      float a = rng.range(0.f, 2.f * kPi);
      float d = rng.range(1.25f, 3.2f);
      float r = rng.range(.09f, .3f);
      stones[n++] = {fire.x + std::cos(a) * d, fire.z + std::sin(a) * d * .8f, r};
    }
    /* arch-foot stones along the ruined-arch row */
    for (int i = 0; i < 8; ++i) {
      stones[n++] = {rng.range(-5.f, 5.f), rng.range(-6.2f, -3.4f),
                     rng.range(.1f, .28f)};
    }
    /* sparse far stones */
    for (int i = 0; i < 5; ++i) {
      stones[n++] = {rng.range(-9.f, 9.f), rng.range(-9.f, 1.f),
                     rng.range(.12f, .3f)};
    }
    /* keep every stone out of the fire ring (no rng draws) */
    for (int i = 0; i < n; ++i) {
      float dx = stones[i].x - fire.x, dz = stones[i].z - fire.z;
      float len = std::sqrt(dx * dx + dz * dz);
      if (len < 1.15f) {
        if (len < 1e-4f) { stones[i].x = fire.x + 1.15f; stones[i].z = fire.z; }
        else {
          stones[i].x = fire.x + dx / len * 1.15f;
          stones[i].z = fire.z + dz / len * 1.15f;
        }
      }
    }
    /* largest four by radius get colliders, deterministically */
    struct IdxR { int idx; float r; };
    IdxR byR[25];
    for (int i = 0; i < n; ++i) byR[i] = {i, stones[i].r};
    std::sort(byR, byR + n, [](const IdxR& a, const IdxR& b) { return a.r > b.r; });
    bool hasCol[25] = {};
    for (int i = 0; i < 4 && i < n; ++i) hasCol[byR[i].idx] = true;

    for (int i = 0; i < n; ++i) {
      const Scatter& s = stones[i];
      float yaw = rng.range(0.f, 2.f * kPi);
      addItem(env, chippedRock(s.r, rng, s.x, s.z, 5, .68f, .038f),
              {s.x, s.r * .3f + groundHeight(s.x, s.z), s.z}, {0, yaw, 0},
              {1, 1, 1}, kMatRock);
      if (hasCol[i]) env.colliders.push_back({s.x, s.z, s.r * 1.3f});
    }

    /* broken cart-wheel leaning by the palisade + scattered planks */
    {
      const Vec3 wheelPos{-4.0f, .48f + groundHeight(-4.0f, -.9f), -.9f};
      addItem(env, makeTorus(.46f, .055f, 10, 16), wheelPos,
              {rng.range(1.15f, 1.35f), rng.range(-.4f, .4f), 0}, {1, 1, 1},
              kMatWoodDark);
      env.colliders.push_back({wheelPos.x, wheelPos.z, .55f});
      std::vector<Mesh> planks;
      planks.reserve(5);
      for (int i = 0; i < 5; ++i) {
        float lx = rng.range(-1.1f, 1.1f);
        float lz = rng.range(-.4f, .7f);
        float len = rng.range(1.1f, 1.8f);
        planks.push_back(transformed(makeBox(len, .06f, .24f),
                                     {lx, .05f, lz},
                                     {0, rng.range(0.f, kPi),
                                      rng.range(-.03f, .03f)}, {1, 1, 1}));
      }
      addItem(env, merged(planks),
              {-4.4f, .03f + groundHeight(-4.4f, -1.4f), -1.4f}, {0, .6f, 0},
              {1, 1, 1}, kMatWoodDark);
    }
  }

  /* ---- campfire (v16: Ref-1 small open iron basket, .65x around firePos) ----
     firePos stays EXACT (-.55,0,1.75); main-stream rng draw count/order is
     identical to v11 (ring stone r/yaw, logs a+off, no new main draws).
     The close v16 camera made the v14 basket dominate the foreground, so
     the ring, crossed logs and iron tripod/basket are uniformly scaled
     .65x about firePos (item transforms only — meshes/rng stay identical,
     all castShadow=true for the radial fire-shadow fan, collider r=1.05
     unchanged). World::drawFlames sprite heights should drop to ~.36-.51m. */
  {
    constexpr float kBrazierScale = .65f;
    for (int i = 0; i < 9; ++i) {
      float a = (float)i / 9.f * 2.f * kPi;
      float r = rng.range(.20f, .30f);
      float yaw = rng.range(0.f, 2.f * kPi);
      float rx = fire.x + std::cos(a) * .64f * kBrazierScale;
      float rz = fire.z + std::sin(a) * .64f * kBrazierScale;
      addItem(env, chippedRock(r, rng, rx, rz, 6, .68f, .035f),
              {rx, .13f * kBrazierScale + groundHeight(rx, rz), rz},
              {0, yaw, 0},
              {kBrazierScale, kBrazierScale, kBrazierScale}, kMatRock);
    }
    /* charred firewood resting on the open iron grate (merged, dark wood).
       Same 4 main-stream rng draws as v11 (a, x, z, tilt); w16 lifts the logs
       onto the grate at y .36 so they are visible between the open ribs. */
    {
      std::vector<Mesh> logs;
      logs.reserve(7);
      for (int i = 0; i < 4; ++i) {
        float a = rng.range(0.f, 6.3f);
        float lx = rng.range(-.10f, .10f), lz = rng.range(-.10f, .10f);
        float tilt = rng.range(-.3f, .3f);
        logs.push_back(transformed(makeCylinder(.050f, .064f, .56f, 6),
                                   {lx, .38f + (float)i * .018f, lz},
                                   {kPi / 2.f + tilt, a, 0}, {1, 1, 1}));
        /* splintered charred end + bark knot (local Rng, no main draws) */
        Rng lr(0xACED5001ull + (uint64_t)i * 977ull);
        const Vec3 dir{std::cos(a) * std::sin(kPi / 2.f + tilt),
                       std::cos(kPi / 2.f + tilt),
                       std::sin(a) * std::sin(kPi / 2.f + tilt)};
        logs.push_back(transformed(makeShardRock(lr, .055f, .65f),
                                   {lx + dir.x * .28f, .38f + (float)i * .018f + dir.y * .28f,
                                    lz + dir.z * .28f}, {0, lr.range(0.f, kPi), 0},
                                   {1, 1, 1}));
      }
      /* w16 three charred split log ends protruding on the camera-facing (+Z)
         rim: silhouette dark against the flame sprites so the basket reads as
         a real open wood fire rather than an illuminated yellow box. */
      for (int i = 0; i < 3; ++i) {
        Rng lr(0xACED5009ull + (uint64_t)i * 977ull);
        const float a = -.55f + .55f * (float)i;
        logs.push_back(transformed(makeCylinder(.034f, .048f, .32f, 6),
                                   {std::sin(a) * .19f, .44f + .04f * (float)i, .20f},
                                   {1.15f + lr.range(-.12f, .12f), a,
                                    lr.range(-.15f, .15f)}, kOne));
      }
      addItem(env, merged(logs), {fire.x, groundHeight(fire.x, fire.z), fire.z},
              {0, 0, 0},
              {kBrazierScale, kBrazierScale, kBrazierScale}, kMatWoodDark);
    }
    /* w16 OPEN iron brazier: replaces v14's opaque frustum bowl (which caught
       the fire point light as a flat glowing yellow box) with a dark open
       bottom grate, 8 curved flared ribs and 3 slim hoops, so the charred
       logs, coal bed and layered flame sprites all read through the cage and
       the ribs still cast the long radial fire-shadow fan. Same 3-leg tripod
       and .65x scale around firePos; local Rng only for rib irregularity. */
    {
      std::vector<Mesh> iron;
      iron.reserve(28);
      for (int i = 0; i < 3; ++i) {
        float a = (float)i / 3.f * 2.f * kPi + .4f;
        iron.push_back(transformed(makeCylinder(.016f, .022f, 1.08f, 5),
                                   {std::cos(a) * .48f, .56f, std::sin(a) * .48f},
                                   {-std::sin(a) * .48f, 0, std::cos(a) * .48f},
                                   {1, 1, 1}));
        iron.push_back(transformed(makeBox(.075f, .018f, .055f),
                                   {std::cos(a) * .50f, .025f, std::sin(a) * .50f},
                                   {0, a, 0}, {1, 1, 1}));
      }
      iron.push_back(transformed(makeSphere(.032f, 8, 6), {0, 1.12f, 0},
                                 {0, 0, 0}, {1, 1, 1}));
      /* open bottom grate: outer ring + 4 crossing bars (y .31) */
      iron.push_back(transformed(makeTorus(.21f, .018f, 6, 10),
                                 {0, .31f, 0}, {0, 0, 0}, {1, 1, 1}));
      for (int i = 0; i < 4; ++i) {
        iron.push_back(transformed(makeBox(.42f, .016f, .020f),
                                   {0, .31f, 0}, {0, (float)i * kPi / 4.f, 0},
                                   {1, 1, 1}));
      }
      /* 4 slim hoops: lower / grate / belly / upper rim */
      iron.push_back(transformed(makeTorus(.225f, .022f, 6, 10),
                                 {0, .36f, 0}, {0, 0, 0}, {1, 1, 1}));
      iron.push_back(transformed(makeTorus(.258f, .018f, 6, 10),
                                 {0, .49f, 0}, {0, 0, 0}, {1, 1, 1}));
      iron.push_back(transformed(makeTorus(.290f, .025f, 6, 12),
                                 {0, .62f, 0}, {0, 0, 0}, {1, 1, 1}));
      iron.push_back(transformed(makeTorus(.330f, .022f, 6, 12),
                                 {0, .86f, 0}, {0, 0, 0}, {1, 1, 1}));
      /* 10 two-stage flared curved ribs with rivets and curled finials;
         the denser front lattice breaks the additive flame core into layered
         tongues while casting sharp radial fire shadows. */
      for (int i = 0; i < 10; ++i) {
        float a = (float)i / 10.f * 2.f * kPi + .18f;
        float c = std::cos(a), s = std::sin(a);
        const Vec3 p0{c * .215f, .32f, s * .215f};
        const Vec3 p1{c * .290f, .62f, s * .290f};
        const Vec3 p2{c * .330f, .86f, s * .330f};
        auto strut = [&](const Vec3& q0, const Vec3& q1, float r0, float r1) {
          const Vec3 d = q1 - q0;
          const float len = d.length();
          const Vec3 dn = d / len;
          iron.push_back(transformed(makeCylinder(r0, r1, len, 5),
                                     (q0 + q1) * .5f,
                                     {std::asin(clampf(dn.z, -1.f, 1.f)), 0,
                                      -std::atan2(dn.x, dn.y)}, {1, 1, 1}));
        };
        strut(p0, p1, .020f, .022f);
        strut(p1, p2, .022f, .016f);
        iron.push_back(transformed(makeSphere(.020f, 6, 5), p2 + Vec3{0, .025f, 0},
                                   {0, 0, 0}, {1, 1.15f, 1}));
        iron.push_back(transformed(makeSphere(.013f, 6, 5), p1, {0, 0, 0}, kOne));
      }
      /* w16 diagonal cross-lattice on the camera-facing (+Z) basket half:
         breaks the saturated additive flame core into dark-framed cells so
         the brazier reads as an open iron cage over coals/logs, not a flat
         glowing yellow box, while keeping all ribs shadow-casting. */
      for (int i = 0; i < 4; ++i) {
        const float xl = -.24f + (float)i * .16f;
        const float a0 = std::asin(clampf(xl / .31f, -1.f, 1.f));
        const Vec3 q0{std::sin(a0) * .245f, .36f, std::cos(a0) * .245f};
        const Vec3 q1{std::sin(a0 + .38f) * .315f, .82f,
                      std::cos(a0 + .38f) * .315f};
        const Vec3 d = (q1 - q0).normalized();
        iron.push_back(transformed(makeCylinder(.010f, .012f, (q1 - q0).length(), 5),
                                   (q0 + q1) * .5f,
                                   {std::asin(clampf(d.z, -1.f, 1.f)), 0,
                                    -std::atan2(d.x, d.y)}, kOne));
      }
      addItem(env, merged(iron), {fire.x, groundHeight(fire.x, fire.z), fire.z},
              {0, 0, 0},
              {kBrazierScale, kBrazierScale, kBrazierScale}, kMatIron);
    }
    /* w16 ember / coal bed: faceted ember nuggets (mat19 warm metallic,
       catching the fire point light) across the open grate, biased toward
       the camera-facing front so glowing coals read below and between the
       layered additive flame tongues drawn by World::drawFlames. */
    {
      std::vector<Mesh> coals;
      coals.reserve(22);
      Rng cr(0xACED5201ull);
      for (int i = 0; i < 20; ++i) {
        /* half the embers sit on the camera-facing (+Z) front of the grate
           so they stay visible in front of the additive flame billboards */
        const float a = (i < 10) ? cr.range(.25f, kPi - .25f)
                                 : cr.range(0.f, 2.f * kPi);
        const float d = cr.range(.04f, .21f);
        const float r = cr.range(.020f, .046f);
        coals.push_back(transformed(makeShardRock(cr, r, .55f),
                                    {std::cos(a) * d, .34f + cr.range(0.f, .11f),
                                     std::sin(a) * d},
                                    {0, cr.range(0.f, kPi), 0}, {1, 1, 1}));
      }
      addItem(env, merged(coals), {fire.x, groundHeight(fire.x, fire.z), fire.z},
              {0, 0, 0},
              {kBrazierScale, kBrazierScale, kBrazierScale}, 19, false);
    }
    env.colliders.push_back({fire.x, fire.z, 1.05f});
  }

  /* ---- distant ruin silhouettes (keep far+dark, vary heights) ----
     v20: all remaining flat 5-8m wide rectangular backing walls are gone.
     v19 already dropped si=2 (the flat box filling the middle arch); now the
     other far silhouettes are broken stacks of NARROW ashlar piers (1.0-1.5m
     wide, 2-3 piers per ruin with wide open gaps) so the world's luminous
     blue-grey fog reads through both arch openings instead of being backed by
     a near-black slab. Local Rng per silhouette: zero main-stream draws. */
  {
    struct Silhouette { float x, z, w, h, yaw; int piers; };
    const Silhouette sils[] = {
        {-13.f, -14.f, 5.f, 7.f, .4f, 2},  {11.f, -15.f, 6.f, 9.f, -.3f, 3},
        {1.f, -18.f, 8.f, 5.f, .1f, 0},    {-16.f, -6.f, 4.f, 5.f, .9f, 2},
        {15.f, -9.f, 5.f, 7.f, .5f, 2},
        /* tall broken tower, top-right of frame, tilted broken crown */
        {12.5f, -13.f, 2.6f, 9.5f, -.2f, 1},
    };
    for (int si = 0; si < 6; ++si) {
      if (si == 2) continue; /* replaced by broken pier fragments below */
      const Silhouette& s = sils[si];
      Rng sr(0xACED0C80ull + (uint64_t)si * 977ull);
      std::vector<Mesh> parts;
      parts.reserve(14);
      for (int pi = 0; pi < s.piers; ++pi) {
        float px = s.piers == 1 ? 0.f
                 : (pi - (s.piers - 1) * .5f) * (s.w / (float)s.piers);
        float ph = s.h * (pi == 0 ? 1.f : sr.range(.55f, .90f));
        float pw = (s.piers == 1 ? s.w * .52f : s.w * .22f) * sr.range(.85f, 1.12f);
        int drums = std::max(2, (int)std::lround(ph / 2.1f));
        float dh = ph / (float)drums;
        for (int d = 0; d < drums; ++d) {
          float sway = (d / (float)drums) * sr.range(-.22f, .22f) * ph / s.h;
          parts.push_back(transformed(
              makeBox(pw * sr.range(.86f, 1.06f), dh * sr.range(.88f, 1.04f),
                      pw * sr.range(.85f, 1.15f)),
              {px + sway, (d + .5f) * dh, sr.range(-.18f, .18f)},
              {sr.range(-.04f, .04f), sr.range(-.12f, .12f),
               sr.range(-.06f, .06f)}, {1, 1, 1}));
        }
        /* tilted broken crown stub */
        parts.push_back(transformed(
            makeBox(pw * .78f, dh * .45f, pw * .9f),
            {px + sr.range(-.18f, .18f), ph + dh * .18f, 0},
            {sr.range(-.10f, .10f), sr.range(0.f, kPi),
             sr.range(-.18f, .18f)}, {1, 1, 1}));
      }
      addItem(env, merged(parts), {s.x, groundHeight(s.x, s.z), s.z},
              {0, s.yaw, 0}, {1, 1, 1}, kMatStoneDark, false);
    }
    /* v19: 3 irregular broken pier fragments / fallen voussoir columns at
       varied depths behind the arches, merged into ONE dark mat2 item whose
       vertices are baked in world space (pos=0) so culling stays valid.
       Local Rng only (zero main-stream draws), no colliders, castShadow off.
       Narrow footprints leave wide misty gaps through both arch openings. */
    {
      Rng pr(0xACED0C01ull);
      std::vector<Mesh> parts;
      struct Frag { float x, z, h, w, tilt; int drums; };
      const Frag frags[3] = {
          {-3.25f, -11.8f, 3.35f, .92f,  .07f, 4},
          { 0.75f, -15.2f, 2.65f, .78f, -.10f, 3},
          {-0.95f, -18.4f, 2.20f, .68f,  .06f, 2},
      };
      for (int fi = 0; fi < 3; ++fi) {
        const Frag& f = frags[fi];
        float gy = groundHeight(f.x, f.z);
        for (int d = 0; d < f.drums; ++d) {
          float bw = f.w * pr.range(.78f, 1.06f);
          float bh = f.h / f.drums * pr.range(.85f, 1.12f);
          float by = gy + (d + .5f) * (f.h / f.drums);
          float sway = f.tilt * by;
          parts.push_back(transformed(
              makeBox(bw, bh, bw * pr.range(.78f, 1.02f)),
              {f.x + sway + pr.range(-.09f, .09f), by,
               f.z + pr.range(-.09f, .09f)},
              {pr.range(-.06f, .06f), pr.range(-.25f, .25f),
               f.tilt + pr.range(-.12f, .12f)}, {1, 1, 1}));
        }
        /* tilted broken voussoir chunk fallen beside the pier foot */
        float vr = f.w * pr.range(.38f, .52f);
        parts.push_back(transformed(
            makeBox(vr * 1.5f, vr * .72f, vr * 1.15f),
            {f.x + pr.range(-.85f, .85f), gy + vr * .34f,
             f.z + pr.range(.35f, .85f)},
            {pr.range(-.14f, .14f), pr.range(0.f, kPi),
             pr.range(-.30f, .30f)}, {1, 1, 1}));
      }
      /* 2 fallen tilted voussoir columns lying in the arch openings:
         short ashlar drums rolled out of line at varied depths (p1_arch_depth),
         narrow enough to keep the luminous fog between arch planes visible. */
      struct Fallen { float x, z, yaw, r; int drums; };
      const Fallen fallen[2] = {
          {-2.05f, -12.6f,  .55f, .42f, 4},
          { 0.15f, -16.4f, -.40f, .34f, 3},
      };
      for (int fi = 0; fi < 2; ++fi) {
        const Fallen& f = fallen[fi];
        float gy = groundHeight(f.x, f.z);
        Vec3 axis{std::sin(f.yaw), .06f, std::cos(f.yaw)};
        for (int d = 0; d < f.drums; ++d) {
          float along = (d - (f.drums - 1) * .5f) * (f.r * 1.55f);
          Vec3 ctr{f.x + axis.x * along + pr.range(-.05f, .05f),
                   gy + f.r * .72f + pr.range(-.02f, .03f),
                   f.z + axis.z * along + pr.range(-.05f, .05f)};
          parts.push_back(transformed(
              makeCylinder(f.r * pr.range(.85f, 1.05f),
                           f.r * pr.range(.92f, 1.12f), f.r * 1.30f, 8),
              ctr, {kPi * .5f + pr.range(-.08f, .08f), f.yaw,
                    pr.range(-.10f, .10f)}, {1, 1, 1}));
        }
      }
      addItem(env, merged(parts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
              kMatStoneDark, false);
    }
  }

  /* ---- foreground framing (south, z>3.5 was empty) ----
     4 rocks (mat3, r .5-.95, collider r*1.05) + 2 snow drifts (mat4),
     placed at the very END of the builder (after the silhouettes) so
     no earlier item index, banner index or rng draw moves: appending
     here vs. inside the scatter section is the only hash-safe spot,
     since scatter draws feed the campfire after it. Rock y = r*.28
     follows the main-rock convention above.
     Projection (exact courtyard camera replica: az .22, el .55,
     dist 10.2, fovY 47deg, aspect .5, target = hero+(fire-hero)*.3
     at y 1.05 = (.22,1.05,.875), eye (2.12,6.38,9.36)):
     the old |x| in [2.8,6.5], z in [4.5,6.8] draws all project far
     outside the frame (NDC x -4.4..+3.2, y down to -1.8) because the
     eye sits at z 9.36 looking north-west-down: foreground ground
     enters the frame only in a narrow wedge. On the LEFT, no point
     with |x|>=2.2 and z>=3.5 reaches |NDC x|<=.98 at any z (the
     left-frame foreground wedge tops out near x=-1.4, inside the
     centre path), so left items cannot frame the bottom-left corner
     without blocking the path -- both left slots keep the old
     off-frame ranges (visible only as the bottom-left rock edge at
     some seeds) and the tuned right wedge carries the in-frame
     framing. Tuned slots (rock 1, rock 3, drift 0) were moved out
     after v9 (right wedge x[.9-shifted], z[.5-shifted]; right rocks
     r x.8; right drift faceted mound cr=dr*.65) so no centre sits
     inside the frame (grid-checked incl. breathe extremes; centres
     NDC x +1.29..+1.57, visible slivers only). A displaced rock mesh
     (max 1.18x r) can overhang inward ~1m at the extreme, which the
     harness reports as bboxes.
     Fire distance: nearest corner (3.1,4.45) vs fire (-.55,1.75) =
     4.54m >= 3.5 by construction (drifts carry no collider).
     Draw count and order are unchanged (r, x, z, yaw per rock; size,
     x, z per drift): only the ranges of the tuned draws moved. */
  {
    /* slot plan (draw order): L-far, R-shiftedA, L-far, R-shiftedB.
       v9 verdict: the tuned right wedge still filled the bottom-right
       corner (centres inside frame, bbox 31-55% of frame width under
       the exact camera replica). The two right rocks now also shift
       +.9 x / +.5 z (same move as the right drift below) and shrink
       r x.8, so every centre projects outside the frame and only a
       sliver enters (grid-checked incl. breathe extremes; centres
       NDC x +1.29..+1.57). Sub-boxes stay disjoint
       (A: x[3.1,3.28] z[4.45,4.75]; B: x[3.28,3.45] z[4.75,5.05]) so
       the rocks cannot coincide. Left slots keep the off-frame
       ranges. Fire distance: nearest corner (3.1,4.45) vs fire
       (-.55,1.75) = 4.54m >= 3.5 by construction. */
    const float fgSign[4] = {-1.f, 1.f, -1.f, 1.f}; /* L R L R */
    const bool fgTuned[4] = {false, true, false, true};
    for (int i = 0; i < 4; ++i) {
      float r = rng.range(.5f, .95f);
      if (fgTuned[i]) r *= .8f; /* right rocks shrink x.8 (see above) */
      float ax, z;
      if (!fgTuned[i]) {
        ax = rng.range(2.8f, 6.5f);
        z = rng.range(4.5f, 6.8f);
      } else if (i == 1) {
        ax = rng.range(3.1f, 3.28f);
        z = rng.range(4.45f, 4.75f);
      } else {
        ax = rng.range(3.28f, 3.45f);
        z = rng.range(4.75f, 5.05f);
      }
      float x = fgSign[i] * ax;
      float yaw = rng.range(0.f, 2.f * kPi);
      addItem(env, chippedRock(r, rng, x, z, 7, .68f, .055f),
              {x, r * .28f + groundHeight(x, z), z}, {0, yaw, 0},
              {1, 1, 1}, kMatRock);
      env.colliders.push_back({x, z, r * 1.05f});
    }
    /* drift slots: R-tuned, L-far. Irregular faceted mounds (makeRock,
       not squashed spheres, which read as hard-edged white discs):
       scale (1.35,.30,1.05), centre sunk into the ground plane. makeRock
       local y spans [-.25cr, ~.68cr*1.18] (flattenY .68, displacement
       .78-1.18) -> scaled top ~(-.10..+.24)cr about centre; at centre
       y=-.10cr the crest stands only ~.04-.13m proud over the cr range
       (harness-measured), so seat at y=0 instead: crest ~.09-.22m
       proud and minY < 0 for every draw. Right drift is shrunk x0.65
       and pushed +.9 in x / +.5 in z (its ranges below) so only a
       sliver enters the bottom-right frame; left keeps its position.
       Displacement uses a LOCAL rng (same pattern as the rock-top caps
       above: constant base + slot*977 + lround(cr*10000), base
       0xACED0201 distinct from the caps' 0xACED0101), so the main rng
       stream -- and every item built from it -- is unchanged; the three
       draws per drift (size, x, z) keep their order/slots. */
    const float fgDriftSign[2] = {1.f, -1.f}; /* R L */
    for (int i = 0; i < 2; ++i) {
      float dr = rng.range(.7f, 1.1f);
      /* v11: the right faceted mound still left a bright white crescent
         at the bottom-right corner (y~690); shrink cr .65->.50 and push
         its slot +.25x / +.22z so only a small faceted corner hint
         remains. Same draw order/count, main rng stream unchanged. */
      float cr = (i == 0) ? dr * .50f : dr;
      float ax = (i == 0) ? rng.range(3.35f, 3.62f) : rng.range(2.8f, 6.5f);
      float x = fgDriftSign[i] * ax;
      float z = (i == 0) ? rng.range(4.72f, 5.25f) : rng.range(4.3f, 6.8f);
      Rng driftRng(0xACED0201ull + (uint64_t)i * 977ull +
                   (uint64_t)std::lround(cr * 10000.f));
      Mesh drift = makeRock(cr, driftRng);
      /* v16: flatten .30 -> .18, sink .015m, cold feathered mat 24. */
      addItem(env, drift, {x, groundHeight(x, z) - .015f, z}, {0, 0, 0},
              {1.35f, .18f, 1.05f}, kMatSnowPatch, false);
    }
  }

  /* ---- ground break-up: 12 small faceted stones/debris/crust chunks in
     the visible courtyard mid/foreground, merged into 5 appended items
     (107 -> 112 items; colliders stay 28). Every draw here uses a LOCAL
     Rng with a fixed seed so the main stream -- and hence all earlier
     items, banner indices and colliders -- stays bit-identical. Chunk
     vertices are baked in world space (item pos = 0) so the renderer's
     bounding-sphere cull remains valid.
     v12 URGENT snow-sticker fix: v11's 12 white mat4 chips (clusters 3
     and 4) read as FLAT WHITE STICKERS on the ground. Clusters 0,1,2,4
     are dark faceted rubble (mat3); v13 converts cluster 3's last 2
     sunken snow crust chips to dark mat3 rock too, so ALL 12 chips are
     faceted rock and no bright white ground stickers remain in the
     right midground. Cluster 4 (nearest the fire) stays dark rock,
     clearing the warm light pool. All parts sit on groundHeight. */
  {
    struct Chunk { float x, z, r; };
    struct Cluster { int mat; int n; Chunk c[3]; };
    const Cluster clusters[5] = {
        {kMatRock, 3, {{1.55f, -.75f, .16f}, {1.95f, -1.55f, .13f},
                       {1.15f, -2.15f, .18f}}},
        {kMatRock, 2, {{.35f, -1.35f, .14f}, {-.45f, -2.25f, .17f},
                       {0, 0, 0}}},
        {kMatRock, 3, {{-1.25f, -.55f, .15f}, {-1.35f, -1.55f, .12f},
                       {-.75f, -3.15f, .19f}}},
        {kMatRock, 2, {{1.75f, -3.05f, .14f * .70f},
                       {1.05f, -3.75f, .13f * .70f}, {0, 0, 0}}},
        {kMatRock, 2, {{1.35f, 1.05f, .12f}, {.65f, 2.35f, .13f},
                       {0, 0, 0}}},
    };
    Rng scatterRng(0xACED0401ull);
    for (int ci = 0; ci < 5; ++ci) {
      const Cluster& cl = clusters[ci];
      std::vector<Mesh> parts;
      parts.reserve(cl.n);
      for (int k = 0; k < cl.n; ++k) {
        const Chunk& ch = cl.c[k];
        float yaw = scatterRng.range(0.f, 2.f * kPi);
        /* v13: no cluster uses kMatSnow any more (dead snow crust branch
           kept verbatim for exact compiler/rng invariance of items 107-109).
           rock: local min=-.25r, max~.80r, y=+.20r sinks -.05r. */
        Vec3 scl = (cl.mat == kMatSnow) ? Vec3{1.1f, .22f, .95f}
                                        : Vec3{1.f, 1.f, 1.f};
        float y = groundHeight(ch.x, ch.z) +
                  ((cl.mat == kMatSnow) ? -.005f : ch.r * .20f);
        parts.push_back(transformed(chippedRock(ch.r, scatterRng, ch.x, ch.z, 8),
                                    {ch.x, y, ch.z}, {0, yaw, 0}, scl));
      }
      addItem(env, merged(parts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
              cl.mat, false);
    }
  }

  /* ---- v12/v13 Ref-1 dark upper-frame framing silhouettes + dense
     ground rubble / dark masonry shards / dark shard clusters ----
     ALL draws here use LOCAL Rng seeds (0xACED07xx..0xACED09xx), so the
     main rng stream, all existing item indices, banner indices and the
     28 baseline colliders stay bit-identical; only appended items and
     4 extra colliders are added (112 -> 132 items, 28 -> 32 colliders).
     v13 replaces the flat brown rectangular box chips and woodDark
     cone "stick" tufts with smaller, deeper-seated faceted dark shard
     rocks (makeRock, local Rng), so no flat brown boards/sticks remain.
     Nothing is placed in the hero corridor (x -.1..1.1, z -1.8..1.2)
     or within 1.2m of the fire; all z>3.5 items sit at x>=3.0
     (fire distance >=4.5m). */
  {
    /* closer dark broken pier, upper-left frame (NDC x ~-.9..-.7,
       y ~.33..1.05) */
    {
      Rng pr(0xACED0701ull);
      std::vector<Mesh> parts;
      float h0 = groundHeight(-3.5f, -4.5f) - .06f;
      for (int i = 0; i < 6; ++i) {
        float by = .35f + i * .68f;
        float bw = pr.range(.88f, 1.04f), bd = pr.range(.88f, 1.04f);
        parts.push_back(transformed(chippedBlock(bw, .72f, bd, -3.5f, by, bw, 100 + i, 9),
                                    {pr.range(-.06f, .06f), by, pr.range(-.06f, .06f)},
                                    {0, pr.range(-.05f, .05f), pr.range(-.04f, .04f)},
                                    {1, 1, 1}));
      }
      /* jagged broken cap */
      parts.push_back(transformed(chippedBlock(.85f, .55f, .85f, -3.5f, 4.42f, 0.f, 110, 11),
                                  {pr.range(-.25f, .15f), 4.42f, 0},
                                  {pr.range(-.10f, .10f), pr.range(0.f, kPi),
                                   pr.range(-.16f, .16f)}, {1, 1, 1}));
      addItem(env, merged(parts), {-3.5f, h0, -4.5f}, {0, .12f, 0},
              {1, 1, 1}, kMatStoneDark);
      env.colliders.push_back({-3.5f, -4.5f, .95f});
    }
    /* closer dark broken pier, upper-right frame edge (NDC x ~.85..1.02) */
    {
      Rng pr(0xACED0702ull);
      std::vector<Mesh> parts;
      float h0 = groundHeight(1.9f, -5.2f) - .06f;
      for (int i = 0; i < 5; ++i) {
        const float bw = pr.range(.86f, 1.02f), bd = pr.range(.86f, 1.02f);
        parts.push_back(transformed(chippedBlock(bw, .72f, bd, 1.9f, (float)i, bw, 120 + i, 9),
                                    {pr.range(-.06f, .06f), .35f + i * .68f, 0},
                                    {0, pr.range(-.06f, .06f), pr.range(-.05f, .05f)},
                                    {1, 1, 1}));
      }
      parts.push_back(transformed(chippedBlock(.78f, .60f, .82f, 1.9f, 3.82f, 0.f, 130, 11),
                                  {pr.range(-.15f, .25f), 3.82f, 0},
                                  {pr.range(-.12f, .12f), pr.range(0.f, kPi),
                                   pr.range(-.18f, .18f)}, {1, 1, 1}));
      addItem(env, merged(parts), {1.9f, h0, -5.2f}, {0, -.10f, 0},
              {1, 1, 1}, kMatStoneDark);
      env.colliders.push_back({1.9f, -5.2f, .95f});
    }
    /* v20 dark broken lintel / ruined wall band behind the arches:
       2 narrow ragged blocks (v19 had 3, the old wall had 9) with a wide
       central sky gap so the two receding arch openings show misty blue-grey
       depth rather than a dark horizontal band. */
    {
      Rng lr(0xACED0703ull);
      std::vector<Mesh> parts;
      float h0 = groundHeight(0.f, -9.1f);
      const int ragged[2] = {1, 10};
      for (int ri = 0; ri < 2; ++ri) {
        int i = ragged[ri];
        float bw = lr.range(.80f, 1.05f);
        float bh = lr.range(.85f, 1.25f);
        float bx = -6.1f + (i + .5f) * 1.12f;
        parts.push_back(transformed(makeBox(bw, bh, lr.range(.90f, 1.20f)),
                                    {bx, 3.55f + bh * .5f, lr.range(-.18f, .18f)},
                                    {0, lr.range(-.07f, .07f), lr.range(-.10f, .10f)},
                                    {1, 1, 1}));
      }
      addItem(env, merged(parts), {0, h0, -9.1f}, {0, 0, 0},
              {1, 1, 1}, kMatStoneDark, false);
    }

    /* 10 rubble / broken-masonry chip clusters (6 mat3 faceted rock
       piles + 4 mat2 angular masonry chips) in the visible midground
       and lower foreground; no main rng draws. */
    struct Spot { float x, z, r; int mat; bool col; };
    const Spot spots[10] = {
        {-2.20f, -1.20f, .26f, kMatRock, true},
        {-1.80f, -2.80f, .24f, kMatRock, false},
        {-.90f, -2.50f, .20f, kMatRock, false},
        {1.30f, -2.90f, .25f, kMatRock, false},
        {2.20f, -2.20f, .22f, kMatRock, false},
        {1.90f, .60f, .24f, kMatRock, false},
        {-1.90f, .80f, .23f, kMatRock, false},
        {.30f, 2.80f, .18f, kMatRock, false},
        {2.20f, 2.60f, .28f, kMatStoneDark, true},
        {-2.80f, -3.60f, .26f, kMatStoneDark, false},
    };
    Rng rubbleRng(0xACED0801ull);
    for (int si = 0; si < 10; ++si) {
      const Spot& s = spots[si];
      std::vector<Mesh> parts;
      int nParts = 3;
      for (int k = 0; k < nParts; ++k) {
        float a = rubbleRng.range(0.f, 2.f * kPi);
        float d = (k == 0) ? 0.f : rubbleRng.range(.18f, .48f);
        float px = s.x + std::cos(a) * d, pz = s.z + std::sin(a) * d;
        float gy = groundHeight(px, pz);
        float rr = s.r * rubbleRng.range(.45f, 1.f);
        if (s.mat == kMatRock) {
          parts.push_back(transformed(makeShardRock(rubbleRng, rr),
                                      {px, gy + rr * .22f, pz},
                                      {0, rubbleRng.range(0.f, kPi), 0},
                                      {1, 1, 1}));
        } else {
          /* v13: irregular dark masonry SHARD instead of a flat
             rectangular box/board: makeRock with local Rng, radius
             ~35% smaller (rr*.65), y-scale .85 and centre sunk
             -sr*.06 so the shard base is ~-.05m and proud <=.11m
             (old flat box: up to .56m wide, proud ~.20m). */
          float sr = rr * .65f;
          parts.push_back(transformed(makeShardRock(rubbleRng, sr),
                                      {px, gy - sr * .06f, pz},
                                      {0, rubbleRng.range(0.f, kPi), 0},
                                      {1.15f, .85f, .90f}));
        }
      }
      addItem(env, merged(parts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
              s.mat, false);
      if (s.col) env.colliders.push_back({s.x, s.z, s.r * 1.35f});
    }

    /* 7 dark ground shard clusters (v13: replaces the 7 mat6 woodDark
       dry-grass "stick" tufts near rocks, palisade and foreground edges).
       3 small irregular faceted dark rocks (makeRock, local Rng) per
       spot: radius s.r*.65 (~35% smaller than the old .26-.32m tuft
       footprint / .20-.40m blade height), sunken to gy - sr*.06
       (old cone base gy-.02; new base ~-.05m, proud <=.12m, ~50%+
       deeper seating). Material kMatRock so no brown sticks remain. */
    const Spot tufts[7] = {
        {-2.45f, -1.55f, .30f, kMatRock, false},
        {-1.10f, -3.10f, .28f, kMatRock, false},
        {1.65f, -1.10f, .26f, kMatRock, false},
        {2.45f, -1.60f, .30f, kMatRock, false},
        {-2.30f, 1.25f, .28f, kMatRock, false},
        {1.85f, 2.10f, .32f, kMatRock, false},
        {-1.15f, 3.10f, .30f, kMatRock, false},
    };
    Rng tuftRng(0xACED0901ull);
    for (int ti = 0; ti < 7; ++ti) {
      const Spot& s = tufts[ti];
      std::vector<Mesh> shards;
      shards.reserve(3);
      float gy = groundHeight(s.x, s.z);
      for (int k = 0; k < 3; ++k) {
        float a = tuftRng.range(0.f, 2.f * kPi);
        float d = (k == 0) ? 0.f : tuftRng.range(.03f, .08f);
        float ox = std::cos(a) * d, oz = std::sin(a) * d;
        float oy = groundHeight(s.x + ox, s.z + oz) - gy;
        float rr = s.r * .65f * tuftRng.range(.55f, 1.f);
        /* local offsets (item pos carries the spot origin) */
        shards.push_back(transformed(makeShardRock(tuftRng, rr),
                                     {ox, oy - rr * .06f, oz},
                                     {0, tuftRng.range(0.f, kPi), 0},
                                     {1.05f, .85f, .90f}));
      }
      addItem(env, merged(shards), {s.x, gy, s.z}, {0, 0, 0}, {1, 1, 1},
              kMatRock, false);
    }
  }

  /* ---- v14 Ref-1 ground texture: 30 SMALL dark rubble chips / pebbles /
     cracked flagstone fragments (r .06-.12m) across the visible mid and
     foreground warm pool, especially around the fire ring, palisade base
     and arch-foot approach. Breaks up the smooth FBM ground albedo in the
     amber light without adding colliders or main-stream rng draws: every
     chip uses a LOCAL Rng seeded from its index (0xACED0A01 + i*977).
     Faceted makeRock only (no boxes, no smooth spheres), flattened and
     seated on groundHeight so every chip is sunk below the local relief.
     No chip sits in the hero corridor (x -.1..1.1, z -1.8..1.2) or inside
     .95m of the fire centre; z>3.5 stays untouched. */
  {
    struct Chip { float x, z, r; int mat; };
    const Chip chips[30] = {
        /* fire ring / warm pool (12) */
        {-1.55f,  1.30f, .09f, kMatRock},     {-1.45f,  2.30f, .11f, kMatRock},
        {-.95f,  2.70f, .08f, kMatStoneDark}, {-.15f,  2.75f, .10f, kMatRock},
        { .35f,  2.15f, .12f, kMatRock},      { .95f,  2.65f, .09f, kMatStoneDark},
        {1.30f,  1.85f, .11f, kMatRock},      { .55f,  1.45f, .07f, kMatRock},
        {-1.85f, 1.75f, .10f, kMatStoneDark}, {-.30f,  3.05f, .08f, kMatRock},
        {-1.20f, 3.15f, .12f, kMatRock},      {1.45f,  2.95f, .07f, kMatRock},
        /* palisade base / left midground (8) */
        {-2.15f, -.35f, .11f, kMatRock},      {-2.35f,  .35f, .09f, kMatStoneDark},
        {-1.85f, -.65f, .07f, kMatRock},      {-2.55f, -1.35f, .12f, kMatRock},
        {-1.65f, -1.75f, .10f, kMatStoneDark},{-2.05f, -2.35f, .08f, kMatRock},
        {-1.05f, -2.95f, .11f, kMatRock},     {-.65f,  -2.20f, .07f, kMatRock},
        /* arch-foot approach / back midground (10) */
        {-2.80f, -3.40f, .10f, kMatStoneDark},{-1.95f, -3.75f, .09f, kMatRock},
        {-.85f,  -3.95f, .12f, kMatRock},     { .15f,  -3.45f, .08f, kMatRock},
        {1.05f,  -3.85f, .11f, kMatStoneDark},{1.75f,  -3.30f, .07f, kMatRock},
        {2.05f,  -2.55f, .10f, kMatRock},     {2.30f,  -.35f, .09f, kMatStoneDark},
        {1.85f,   .45f, .12f, kMatRock},      {1.55f,   1.10f, .06f, kMatRock},
    };
    for (int i = 0; i < 30; ++i) {
      const Chip& c = chips[i];
      Rng chipRng(0xACED0A01ull + (uint64_t)i * 977ull);
      const Vec3 scl = (c.mat == kMatStoneDark)
                           ? Vec3{1.12f, .65f, .88f}
                           : Vec3{1.00f, .72f, .95f};
      const float gy = groundHeight(c.x, c.z);
      const float y = gy + c.r * ((c.mat == kMatStoneDark) ? .05f : .06f);
      addItem(env, makeRock(c.r, chipRng), {c.x, y, c.z},
              {0, chipRng.range(0.f, kPi), 0}, scl, c.mat, false);
    }
  }

  /* ---- w14 fractal branching conifers (2 DrawItems per tree: bark + snow)
     Replaces the stacked snow cones with deterministic recursive branching
     conifers (golden angle, geotropism, 3-tier LOD, folded drooping boughs
     with cool snow tint baked on upward-facing faces). Same item slot count,
     same bark/snow material ids, same two frame-edge positions, same local
     Rng per tree (0xACED0B01 + i*977), zero main-stream draws, no new
     colliders. Also publishes folded bough card instances for FoliageSystem. */
  {
    struct Tree { float x, z, h; int barkMat; };
    const Tree trees[2] = {
        {-6.0f, -5.6f, 3.7f, kMatWood},      /* far left frame edge */
        { 7.6f, -5.4f, 3.8f, kMatWoodDark},  /* far right frame edge */
    };
    for (int i = 0; i < 2; ++i) {
      const Tree& t = trees[i];
      Rng treeRng(0xACED0B01ull + (uint64_t)i * 977ull);
      FractalTreeSet tree = generateFractalTree(treeRng, t.h);
      const float yaw = treeRng.range(0.f, 2.f * kPi);
      const Vec3 pos{t.x, groundHeight(t.x, t.z) - .10f, t.z};
      addItem(env, std::move(tree.bark[0]), pos, {0, yaw, 0}, {1, 1, 1},
              t.barkMat, true);
      addItem(env, std::move(tree.snow[0]), pos, {0, yaw, 0}, {1, 1, 1},
              kMatSnow, true);
      /* Transform local bough cards into world space for one instanced
         needle-card draw call; tier 0 cards only (closest / highest detail). */
      const Mat4 xf = Mat4::fromTRS(pos, {0, yaw, 0}, {1, 1, 1});
      const std::vector<float>& cards = tree.needleCards[0];
      for (size_t k = 0; k + 7 < cards.size(); k += 8) {
        const Vec3 wp = xf.transformPoint({cards[k], cards[k + 1], cards[k + 2]});
        pushFoliageInstance(env.needleInstances,
            {wp, cards[k + 3], cards[k + 4], cards[k + 5] + yaw,
             cards[k + 6], cards[k + 7]});
      }
    }
  }

  /* ---- v20 in-frame tattered banner poles + flanking fire timber ----
     Purely additive at the END of buildEnvironment: every mesh uses a LOCAL
     Rng (0xACED0Dxx / 0xACED0Exx), so the main rng stream, all baseline
     items, all 32 colliders, firePos and the two original banners stay
     bit-identical. No new colliders.
     Three tall poles with deep-folded, rounded-hem cloth (mat8) hang from
     slender crossbars IN FRONT of / ABOVE the palisade pickets, clear of
     both misty arch openings and of hero/fire. v23 narrowed each cloth
     ~20-22% and added deep vertical drape folds, clean weathered-strip UVs
     (no dark sigil rings, no sawtooth tears) and irregular rounded hems;
     v24 widens the draped cloth ~18% while keeping those folds and hems so
     cream warm-cloth coverage approaches p2 without becoming a flat sheet,
     and holds the left arch mist visible above/behind the left banner. */
  {
    struct Pole { float x, z, topY, w, h, yaw; };
    /* w16: narrow tall pennants spaced apart with staggered heights so the
       three cloths never merge into a single beige wall (p2_fire_banners),
       while the cloth folds/frayed hems stay clearly readable. */
    const Pole poles[3] = {
        {-1.68f, -0.85f, 2.62f, .660f, 1.50f,  .22f},
        {-0.86f, -1.25f, 2.86f, .710f, 1.68f,  .14f},
        {-0.04f, -1.72f, 2.48f, .620f, 1.38f,  .08f},
    };
    Rng poleRng(0xACED0D01ull);
    std::vector<Mesh> wood;
    wood.reserve(12);
    for (int i = 0; i < 3; ++i) {
      const Pole& p = poles[i];
      float gy = groundHeight(p.x, p.z);
      float poleH = p.topY + .22f;
      wood.push_back(transformed(makeCylinder(.048f, .062f, poleH, 6),
                                 {p.x, gy + poleH * .5f - .06f, p.z},
                                 {0, 0, poleRng.range(-.03f, .03f)}, {1, 1, 1}));
      wood.push_back(transformed(makeCone(.068f, .20f, 6),
                                 {p.x, gy + poleH - .04f, p.z},
                                 {0, 0, 0}, {1, 1, 1}));
      wood.push_back(transformed(makeCylinder(.032f, .036f, p.w + .20f, 6),
                                 {p.x, gy + p.topY - .02f, p.z},
                                 {0, p.yaw, kPi / 2.f}, {1, 1, 1}));
      /* diagonal guy strut bracing the pole against wind, seated BEHIND the
         cloth so it never cuts across the cream banner face */
      Vec3 foot{p.x + std::cos(p.yaw - 2.3f) * .38f, gy - .03f,
                p.z + std::sin(p.yaw - 2.3f) * .38f};
      Vec3 head{p.x, gy + p.topY * .62f, p.z};
      Vec3 d = (head - foot).normalized();
      float len = (head - foot).length();
      wood.push_back(transformed(makeCylinder(.026f, .032f, len, 5),
                                 (foot + head) * .5f,
                                 {std::asin(clampf(d.z, -1.f, 1.f)), 0,
                                  -std::atan2(d.x, d.y)}, {1, 1, 1}));
    }
    addItem(env, merged(wood), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
            kMatWoodDark, true);

    for (int i = 0; i < 3; ++i) {
      const Pole& p = poles[i];
      Rng clothRng(0xACED0E01ull + (uint64_t)i * 977ull);
      /* hang cloth .15m in front of its pole so the wind wave never lets the
         shaft poke through the cream fabric (topPos uses the same offset). */
      Vec3 off{std::sin(p.yaw) * .15f, 0, std::cos(p.yaw) * .15f};
      Mesh cloth = transformed(makeSoftTatteredBanner(clothRng, p.w, p.h),
                               {p.x + off.x, groundHeight(p.x, p.z) + p.topY - p.h * .5f,
                                p.z + off.z},
                               {0, p.yaw, 0}, {1, 1, 1});
      int idx = (int)env.items.size();
      addItem(env, std::move(cloth), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
              kMatBanner, true);
      env.banners.push_back({idx,
          {p.x + off.x, groundHeight(p.x, p.z) + p.topY, p.z + off.z}});
    }

    /* v20: 8 sharpened leaning timbers (~.65x radius/length vs v19) split
       into TWO FLANKING X piles (4 logs each) leaning inward from left and
       right but stopping ~.85m short of firePos. The iron basket and its
       flame column stay completely unobstructed from the courtyard camera,
       while all 8 shafts cast the long sharp radial fire-shadow fan.
       Two separate DrawItems so each cluster's projected bbox can be checked
       against the brazier/flame bbox. Local Rng only, no colliders. */
    Rng logRng(0xACED0D51ull);
    struct LogSpec { float fx, fz, hx, hz, hy; };
    /* w16: 3 crossed X pairs per side (6 shafts) with slight bow, varied
       thickness and sharpened heads — closer to p2_fire_banners' dense
       leaning timber lattice while keeping the brazier/flame column clear. */
    const LogSpec logs[6] = {
        {1.42f,  .58f, .88f, -.22f, .64f}, /* front foot -> back inward head */
        {1.38f, -.52f, .90f,  .42f, .70f}, /* back foot -> front inward head (X) */
        {1.62f,  .06f, .94f, -.36f, .80f}, /* outer foot -> tall inward head */
        {1.28f,  .80f, .86f,  .12f, .56f}, /* near foot -> low inward head */
        {1.54f,  .34f, .92f,  .02f, .74f}, /* mid pair, forward lean */
        {1.48f, -.18f, .90f, -.06f, .60f}, /* mid pair, crossing brace */
    };
    for (int side = 0; side < 2; ++side) {
      const float sgn = side == 0 ? -1.f : 1.f;
      const float extra = (side == 1) ? .06f : 0.f; /* keep hero boot clear */
      std::vector<Mesh> braces;
      braces.reserve(28);
      for (int li = 0; li < 6; ++li) {
        const LogSpec& p = logs[li];
        Vec3 foot{fire.x + sgn * (p.fx + extra),
                  groundHeight(fire.x + sgn * p.fx, fire.z + p.fz) - .03f,
                  fire.z + p.fz};
        Vec3 head{fire.x + sgn * (p.hx + extra + logRng.range(-.03f, .03f)),
                  p.hy + logRng.range(-.04f, .05f),
                  fire.z + p.hz + logRng.range(-.04f, .04f)};
        Vec3 d = (head - foot).normalized();
        Vec3 eul{std::asin(clampf(d.z, -1.f, 1.f)), 0, -std::atan2(d.x, d.y)};
        float r0 = logRng.range(.036f, .049f);
        /* two tapered segments with a slight bow at mid-height */
        const Vec3 bow{logRng.range(-.025f, .025f),
                       logRng.range(-.02f, .02f),
                       logRng.range(-.025f, .025f)};
        const Vec3 mid = foot + (head - foot) * .52f + bow;
        auto seg = [&](const Vec3& q0, const Vec3& q1, float ra, float rb) {
          const Vec3 dd = (q1 - q0).normalized();
          const Vec3 ee{std::asin(clampf(dd.z, -1.f, 1.f)), 0,
                        -std::atan2(dd.x, dd.y)};
          return transformed(makeCylinder(ra, rb, (q1 - q0).length(), 6),
                             (q0 + q1) * .5f, ee, kOne);
        };
        braces.push_back(seg(foot, mid, r0, r0 * .92f));
        braces.push_back(seg(mid, head, r0 * .92f, .70f * r0));
        braces.push_back(transformed(makeCone(.70f * r0, .18f, 6),
                                     head + d * .07f, eul, kOne));
        /* chipped bark knot / split stub halfway up the shaft */
        Rng kr(0xACED5301ull + (uint64_t)(side * 16 + li) * 977ull);
        braces.push_back(transformed(makeShardRock(kr, r0 * .85f, .55f),
                                     mid, {0, kr.range(0.f, kPi), 0},
                                     {1.15f, 1.35f, 1.05f}));
      }
      /* two short lash bars binding the X crossings (p2_fire_banners) */
      for (int b = 0; b < 2; ++b) {
        braces.push_back(transformed(
            makeCylinder(.020f, .024f, .44f, 5),
            {fire.x + sgn * (1.15f + extra), .35f + b * .10f,
             fire.z + .06f - b * .24f},
            {kPi / 2.f + logRng.range(-.06f, .06f),
             logRng.range(-.10f, .10f), 0}, kOne));
      }
      addItem(env, merged(braces), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
              kMatWoodDark, true);
    }
  }

  /* ---- v20 ground craft: dry grass tufts, fine dark pebbles, cracked
     flagstone slabs and seam grooves near the fire / arch-foot approach.
     ALL local Rng seeds, zero main-stream draws, zero new colliders; items
     are world-baked (pos=0) and merged by material to stay within budget.
     Nothing enters the hero corridor or the fire ring. */
  {
    struct Spot { float x, z, h, spread; int mat; };
    const Spot tufts[28] = {
        /* dark ochre/charcoal stalks around fire and palisade (mat6) */
        {-1.72f,  1.15f, .26f, .14f, kMatWoodDark},
        {-1.85f,  2.15f, .30f, .16f, kMatWoodDark},
        {-1.32f,  2.85f, .24f, .13f, kMatWoodDark},
        {-.40f,   3.15f, .28f, .15f, kMatWoodDark},
        { .75f,   2.35f, .25f, .14f, kMatWoodDark},
        { 1.35f,  1.55f, .30f, .16f, kMatWoodDark},
        { 1.90f,   .75f, .27f, .14f, kMatWoodDark},
        {-2.45f,   .45f, .28f, .15f, kMatWoodDark},
        {-2.60f,  -.45f, .24f, .13f, kMatWoodDark},
        {-1.95f,  -1.15f, .30f, .16f, kMatWoodDark},
        {-1.25f,  -2.35f, .26f, .14f, kMatWoodDark},
        {-.45f,   -3.15f, .28f, .15f, kMatWoodDark},
        { .55f,   -3.35f, .25f, .14f, kMatWoodDark},
        { 1.55f,  -2.65f, .29f, .15f, kMatWoodDark},
        { 2.35f,  -1.45f, .26f, .14f, kMatWoodDark},
        { 2.05f,   -.15f, .24f, .13f, kMatWoodDark},
        {-2.95f,  -2.65f, .27f, .14f, kMatWoodDark},
        {-3.15f,  -1.65f, .25f, .14f, kMatWoodDark},
        {-2.10f,  -3.85f, .30f, .16f, kMatWoodDark},
        { 1.85f,  -4.05f, .26f, .14f, kMatWoodDark},
        /* warmer dry stalks catching the fire edge (mat5) */
        {-1.50f,  1.90f, .23f, .12f, kMatWood},
        {-.95f,   3.00f, .25f, .13f, kMatWood},
        { 1.15f,  2.75f, .22f, .12f, kMatWood},
        { 1.55f,   .35f, .24f, .13f, kMatWood},
        {-2.20f,   .95f, .26f, .14f, kMatWood},
        {-2.35f,  -1.95f, .24f, .13f, kMatWood},
        { .85f,   -2.95f, .23f, .12f, kMatWood},
        { 2.45f,   .45f, .25f, .13f, kMatWood},
    };
    for (int pass = 0; pass < 2; ++pass) {
      const int mat = (pass == 0) ? kMatWoodDark : kMatWood;
      std::vector<Mesh> tuftParts;
      tuftParts.reserve(24 * 5);
      for (int i = 0; i < 28; ++i) {
        const Spot& s = tufts[i];
        if (s.mat != mat) continue;
        Rng gr(0xACED1001ull + (uint64_t)i * 977ull);
        Mesh tuft = makeGrassTuft(gr, s.h, s.spread);
        tuftParts.push_back(transformed(tuft,
            {s.x, groundHeight(s.x, s.z), s.z}, {0, gr.range(0.f, kPi), 0},
            {1, 1, 1}));
      }
      addItem(env, merged(tuftParts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
              mat, true);
    }

    /* 18 fine dark pebble chips (r .025-.055m) around the fire ring and
       arch-foot approach, one merged mat3 item, local Rng per chip. */
    {
      const float peb[18][3] = {
          {-1.25f, 1.55f, .044f}, {-1.38f, 2.45f, .038f},
          {-.75f,  2.55f, .030f}, {-.10f,  2.40f, .046f},
          { .50f,  1.85f, .036f}, { 1.05f, 2.15f, .042f},
          {-1.62f,  .75f, .035f}, {-2.05f, 1.85f, .048f},
          {-2.30f,  .15f, .032f}, {-2.05f,-.85f, .040f},
          {-1.55f,-1.95f, .036f}, {-.80f, -2.85f, .045f},
          { .15f, -3.05f, .034f}, { 1.05f,-2.45f, .042f},
          { 1.70f, -1.35f, .038f}, { 2.15f,  .25f, .032f},
          {-2.65f,-3.15f, .046f}, { 1.40f, -3.65f, .040f},
      };
      std::vector<Mesh> pebParts;
      pebParts.reserve(18);
      for (int i = 0; i < 18; ++i) {
        Rng pr(0xACED1101ull + (uint64_t)i * 977ull);
        const float r = peb[i][2];
        pebParts.push_back(transformed(
            makeRock(r, pr), {peb[i][0], groundHeight(peb[i][0], peb[i][1]) + r * .08f,
                              peb[i][1]},
            {0, pr.range(0.f, kPi), 0}, {1.15f, .55f, .95f}));
      }
      addItem(env, merged(pebParts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
              kMatRock, false);
    }

    /* 6 shallow cracked flagstone slabs (mat1) + 8 hairline seam grooves
       (mat2) around the fire pool, using makeShatteredSlab's chipped bevels
       seated on the existing 96x96 relief for subtle height parallax. */
    {
      const float slabs[6][3] = {
          {-1.55f, 2.35f, .44f}, {-.35f, 2.85f, .50f},
          { .95f,  2.05f, .42f}, { 1.35f,  .85f, .46f},
          {-2.05f,  .95f, .40f}, { .35f,  3.25f, .38f},
      };
      std::vector<Mesh> slabParts;
      slabParts.reserve(6);
      for (int i = 0; i < 6; ++i) {
        Rng sr(0xACED1201ull + (uint64_t)i * 977ull);
        float w = slabs[i][2] * sr.range(.82f, 1.16f);
        float d = slabs[i][2] * sr.range(.70f, 1.05f);
        slabParts.push_back(transformed(
            makeShatteredSlab(sr, w, .028f, d, 6),
            {slabs[i][0], groundHeight(slabs[i][0], slabs[i][1]) - .008f,
             slabs[i][1]},
            {0, sr.range(0.f, kPi), 0}, {1, 1, 1}));
      }
      addItem(env, merged(slabParts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
              kMatStone, false);

      const float seams[8][4] = { /* x, z, length, yaw */
          {-1.10f, 2.55f, .42f,  .35f}, { .25f, 2.55f, .48f, -.55f},
          { 1.10f, 1.45f, .38f,  .80f}, { 1.55f,  .20f, .44f, -.25f},
          {-1.80f, 1.45f, .40f, -1.10f}, {-2.35f,  .40f, .36f,  .45f},
          {-.60f,  3.35f, .44f,  .15f}, { .85f,  3.05f, .40f, -1.25f},
      };
      std::vector<Mesh> seamParts;
      seamParts.reserve(8);
      for (int i = 0; i < 8; ++i) {
        Rng scr(0xACED1301ull + (uint64_t)i * 977ull);
        seamParts.push_back(transformed(
            makeBox(seams[i][2], .014f, .022f),
            {seams[i][0], groundHeight(seams[i][0], seams[i][1]) - .004f,
             seams[i][1]},
            {0, seams[i][3] + scr.range(-.12f, .12f), 0}, {1, 1, 1}));
      }
      addItem(env, merged(seamParts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
              kMatStoneDark, false);
    }
  }

  /* ---- v23/v25 ground craft: cold snow caught in flagstone crevices, extra
     dark pebble chips and dry grass tufts in the cool blue shadow areas.
     Purely additive at the END of buildEnvironment: local Rng seeds only,
     3 merged world-baked items, zero colliders and castShadow=false so the
     32 colliders, radial fire-shadow fan and warm pool stay unchanged. */
  {
    /* 38 thin feathered mat24 snow slivers along the flagstone seams around
       the fire perimeter and the arch-base approach (p4_ground / ref1).
       v25 adds 22 more cool-shadow seam slivers (indices 16..37) outside
       the radial warm fire pool; each follows a flagstone joint so the
       camera reads bright cold snow caught in cracks rather than a smooth
       warm-tan slab. */
    struct Crev { float x, z, len, wid, yaw; };
    const Crev crev[38] = {
        {-1.42f,  1.10f, .34f, .060f, 1.22f}, {-1.05f,   .95f, .26f, .052f, 1.37f},
        {  .30f,  2.05f, .36f, .062f, 1.02f}, {  .78f,  1.78f, .26f, .052f, 1.18f},
        { 1.18f,  1.52f, .30f, .058f,  .80f}, { 1.62f,   .12f, .32f, .058f, -.25f},
        {-1.72f,  1.52f, .30f, .058f, -1.10f}, {-2.01f,  1.02f, .26f, .052f, -1.10f},
        {-2.44f,   .34f, .28f, .056f,  .45f}, { 1.18f,  -.82f, .34f, .060f, 1.40f},
        {-1.25f,  -.85f, .32f, .058f, 1.65f}, {  .35f,  -1.45f, .30f, .056f, 1.25f},
        {-2.15f, -2.80f, .46f, .072f,  .35f}, {-3.05f, -3.90f, .42f, .068f, -.45f},
        {  .85f, -3.55f, .44f, .070f,  .70f}, { 1.85f, -4.40f, .40f, .064f, -.30f},
        /* v25: fire-perimeter cool seams, left + right shadowed flagstones */
        {-1.85f,  1.95f, .34f, .052f, 1.10f}, {-1.95f,  2.35f, .30f, .050f, 1.35f},
        {-2.25f,  1.55f, .32f, .054f,  .85f}, {-2.55f,  1.15f, .30f, .052f, 1.20f},
        {-2.80f,   .55f, .32f, .054f,  .40f}, { 1.35f,  2.25f, .32f, .052f, 1.05f},
        { 1.75f,  1.65f, .34f, .054f,  .75f}, { 2.05f,  1.05f, .30f, .050f, 1.25f},
        { 2.30f,   .45f, .32f, .054f, -.35f}, { 1.95f,  -.45f, .30f, .052f, 1.35f},
        { 2.45f,  -.85f, .32f, .054f,  .55f}, {-1.85f,  -.25f, .32f, .052f, 1.30f},
        {-2.35f,  -.65f, .34f, .054f,  .90f}, {-2.85f, -1.05f, .32f, .052f, 1.50f},
        {-3.15f, -2.35f, .40f, .060f,  .55f}, {-2.65f, -3.35f, .42f, .062f, 1.15f},
        /* v25: arch-foot approach seams at the three column bases */
        {-3.45f, -4.75f, .46f, .064f,  .35f}, { 2.85f, -2.25f, .38f, .058f, 1.25f},
        {-2.34f, -6.38f, .44f, .060f,  .28f}, { 1.18f, -6.00f, .44f, .060f,  .15f},
        {-3.45f, -1.75f, .38f, .058f, 1.10f}, { 2.90f, -1.35f, .40f, .060f,  .45f},
    };
    std::vector<Mesh> snowParts;
    snowParts.reserve(38);
    for (int i = 0; i < 38; ++i) {
      Rng sr(0xACED1401ull + (uint64_t)i * 977ull);
      snowParts.push_back(transformed(
          makeRock(1.f, sr),
          {crev[i].x, groundHeight(crev[i].x, crev[i].z) + .018f, crev[i].z},
          {0, crev[i].yaw + sr.range(-.10f, .10f), 0},
          {crev[i].len * .5f, .048f, crev[i].wid * .5f}));
    }
    addItem(env, merged(snowParts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
            kMatSnowPatch, false);

    /* 16 small dark pebble chips in the cool shadowed flagstones, clustered
       along the new snow seams around the fire perimeter and arch approach. */
    const float peb[16][3] = {
        {-2.75f, -2.25f, .034f}, {-2.25f, -3.35f, .040f},
        {-1.65f, -3.75f, .032f}, {-3.35f, -3.15f, .046f},
        { 1.25f, -3.85f, .038f}, { 2.05f, -3.25f, .042f},
        { 2.65f, -1.85f, .036f}, {-2.85f,  2.95f, .040f},
        { 2.35f,  2.65f, .036f}, {  .15f, -4.25f, .034f},
        {-1.75f,  2.05f, .032f}, { 1.55f,  1.85f, .036f},
        {-2.65f,   .90f, .038f}, { 2.55f,   .70f, .034f},
        {-2.55f, -2.65f, .040f}, { 1.95f, -3.15f, .036f},
    };
    std::vector<Mesh> pebParts;
    pebParts.reserve(16);
    for (int i = 0; i < 16; ++i) {
      Rng pr(0xACED1501ull + (uint64_t)i * 977ull);
      const float r = peb[i][2];
      pebParts.push_back(transformed(
          makeRock(r, pr), {peb[i][0], groundHeight(peb[i][0], peb[i][1]) + r * .08f,
                            peb[i][1]},
          {0, pr.range(0.f, kPi), 0}, {1.15f, .55f, .95f}));
    }
    addItem(env, merged(pebParts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
            kMatRock, false);

    /* 8 dry grass tufts along the cool blue shadow edges (mat6). */
    const float tuft[8][4] = {
        {-2.85f, -2.95f, .26f, .14f}, {-3.40f, -2.15f, .24f, .13f},
        {-2.35f, -4.25f, .27f, .14f}, {-1.35f, -4.45f, .25f, .13f},
        { 1.95f, -3.75f, .26f, .14f}, { 2.65f, -2.45f, .24f, .13f},
        { 2.55f,  1.85f, .25f, .13f}, {-2.65f,  2.45f, .24f, .13f},
    };
    std::vector<Mesh> tuftParts;
    tuftParts.reserve(8 * 6);
    for (int i = 0; i < 8; ++i) {
      Rng gr(0xACED1601ull + (uint64_t)i * 977ull);
      tuftParts.push_back(transformed(
          makeGrassTuft(gr, tuft[i][2], tuft[i][3]),
          {tuft[i][0], groundHeight(tuft[i][0], tuft[i][1]), tuft[i][1]},
          {0, gr.range(0.f, kPi), 0}, {1, 1, 1}));
    }
    addItem(env, merged(tuftParts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
            kMatWoodDark, false);
  }

  /* ---- w14 GPU-instanced dry winter grass + weeds (additive only) ----
     Deterministic placement near stones, wall/arch bases and courtyard road
     edges, following p2/p4/p8's sparse brittle tan stalks in the snow seams.
     LOCAL Rng streams only; zero main-stream draws, zero new items/colliders.
     One draw call per kind via FoliageSystem (Grass / Weed). */
  {
    struct Spot { float x, z, h, w; };
    const Spot spots[] = {
      /* fire perimeter + palisade foot (p2 / p4) */
      {-1.72f, 1.15f, .30f, .22f}, {-1.85f, 2.15f, .34f, .24f},
      {-1.32f, 2.85f, .27f, .20f}, {-.40f,  3.15f, .31f, .22f},
      { .75f,  2.35f, .28f, .20f}, { 1.35f, 1.55f, .33f, .23f},
      { 1.90f,  .75f, .30f, .21f}, {-2.45f,  .45f, .31f, .22f},
      {-2.60f, -.45f, .27f, .20f}, {-1.95f, -1.15f, .33f, .23f},
      {-1.25f, -2.35f, .29f, .21f}, {-.45f, -3.15f, .31f, .22f},
      { .55f, -3.35f, .28f, .20f}, { 1.55f, -2.65f, .32f, .23f},
      { 2.35f, -1.45f, .29f, .21f}, { 2.05f,  -.15f, .27f, .19f},
      {-2.95f, -2.65f, .30f, .22f}, {-3.15f, -1.65f, .28f, .20f},
      {-2.10f, -3.85f, .33f, .24f}, { 1.85f, -4.05f, .29f, .21f},
      {-1.50f,  1.90f, .26f, .19f}, {-.95f,  3.00f, .28f, .20f},
      { 1.15f,  2.75f, .25f, .18f}, { 1.55f,  .35f, .27f, .20f},
      {-2.20f,   .95f, .29f, .21f}, {-2.35f, -1.95f, .27f, .19f},
      { .85f,  -2.95f, .26f, .19f}, { 2.45f,  .45f, .28f, .20f},
      /* cool blue shadow seams (v25) */
      {-2.85f, -2.95f, .29f, .21f}, {-3.40f, -2.15f, .27f, .20f},
      {-2.35f, -4.25f, .30f, .22f}, {-1.35f, -4.45f, .28f, .20f},
      { 1.95f, -3.75f, .29f, .21f}, { 2.65f, -2.45f, .27f, .19f},
      { 2.55f,  1.85f, .28f, .20f}, {-2.65f,  2.45f, .27f, .19f},
      /* arch-foot / wall-base rubble edges */
      {-3.45f, -4.75f, .34f, .24f}, { 2.85f, -2.25f, .32f, .22f},
      {-2.34f, -6.38f, .36f, .25f}, { 1.18f, -6.00f, .34f, .24f},
      {-3.45f, -1.75f, .30f, .21f}, { 2.90f, -1.35f, .31f, .22f},
      {-4.20f, -5.40f, .35f, .25f}, { 3.60f, -4.90f, .33f, .23f},
      {-4.85f, -3.20f, .32f, .23f}, { 4.30f, -2.80f, .30f, .21f},
    };
    const int nSpots = (int)(sizeof(spots) / sizeof(spots[0]));
    const float fireX = env.firePos.x, fireZ = env.firePos.z;
    for (int i = 0; i < nSpots; ++i) {
      Rng fr(0xACED2001ull + (uint64_t)i * 977ull);
      const Spot& s = spots[i];
      const bool weed = (i % 5 == 3);
      const int n = weed ? 2 : (3 + (i % 2));
      for (int j = 0; j < n; ++j) {
        const float r = fr.range(.02f, .26f);
        const float a = fr.range(0.f, 2.f * kPi);
        const float x = s.x + std::cos(a) * r;
        const float z = s.z + std::sin(a) * r;
        const float dFire = std::hypot(x - fireX, z - fireZ);
        const float tint = clampf(1.f - dFire / 4.2f, 0.f, 1.f) * fr.range(.75f, 1.f);
        FoliageInstance fi;
        fi.pos = {x, groundHeight(x, z) - .015f, z};
        fi.height = s.h * fr.range(.70f, 1.22f);
        fi.width = s.w * fr.range(.72f, 1.18f);
        fi.yaw = fr.range(0.f, 2.f * kPi);
        fi.tint = tint;
        fi.phase = fr.f01();
        pushFoliageInstance(weed ? env.weedInstances : env.grassInstances, fi);
      }
    }
    /* Sparse dry stalks along both courtyard road edges (p8), clear of the
       central hero corridor and the fire ring. */
    for (int side = 0; side < 2; ++side) {
      for (int i = 0; i < 18; ++i) {
        Rng rr(0xACED2101ull + (uint64_t)(side * 64 + i) * 977ull);
        const float z = -6.6f + (float)i * .48f + rr.range(-.18f, .18f);
        const float x = (side == 0 ? -1.f : 1.f) *
                        rr.range(3.55f, 5.35f);
        const bool weed = (i % 6 == 2);
        FoliageInstance fi;
        fi.pos = {x, groundHeight(x, z) - .015f, z};
        fi.height = rr.range(.22f, .40f);
        fi.width = rr.range(.16f, .28f);
        fi.yaw = rr.range(0.f, 2.f * kPi);
        fi.tint = rr.range(.05f, .35f);
        fi.phase = rr.f01();
        pushFoliageInstance(weed ? env.weedInstances : env.grassInstances, fi);
      }
    }
  }

  /* ---- w16 snow settled on fractured rock caps (appended last: zero item
     index / collider / main-stream Rng changes; local Rng only, mat24 cold
     soft-edged snow). Four chipped overhang caps sit on prominent courtyard
     boulders, breaking their dark faceted tops with settled snow ledges. ---- */
  {
    const float capRocks[4][3] = {
        {-6.4f, -4.2f, 1.35f}, {6.1f, -4.4f, 1.20f},
        {-6.2f, -1.2f, 1.30f}, {7.8f, -1.6f, 1.55f},
    };
    std::vector<Mesh> caps;
    caps.reserve(4);
    for (int i = 0; i < 4; ++i) {
      const float rx = capRocks[i][0], rz = capRocks[i][1], rr = capRocks[i][2];
      Rng sr(0xACED6001ull + (uint64_t)i * 977ull);
      const float a = sr.range(0.f, 2.f * kPi);
      const float off = rr * sr.range(.12f, .28f);
      const float cr = rr * sr.range(.34f, .46f);
      Vec3 w{rx + std::cos(a) * off,
             rr * .86f - .10f * cr + groundHeight(rx, rz),
             rz + std::sin(a) * off};
      Mesh cap = makeCorniceSlab(sr, cr * 1.45f, cr * 1.25f, .075f);
      caps.push_back(transformed(cap, w, {0, sr.range(0.f, kPi), 0},
                                 {1, 1, 1}));
    }
    addItem(env, merged(caps), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
            kMatSnowPatch, false);
  }

  return env;
}

} // namespace aa
