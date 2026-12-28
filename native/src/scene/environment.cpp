#include "scene/environment.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace aa {
namespace {

constexpr float kPi = 3.14159265f;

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
  const float drumH = .55f;
  const float floorY = .42f; /* top of base block */
  const float capH = .34f;

  pushPart(parts, makeBox(1.25f, .42f, 1.15f),
           {colX, .21f, 0}, {0, 0, 0}, {1, 1, 1}, rng, .02f, .04f, .06f);

  float topTarget = broken ? (h - breakDrop) : h;
  float drumSpan = topTarget - (broken ? .31f : capH) - floorY;
  int drums = std::max(1, (int)std::lround(drumSpan / drumH));
  float actualTop = floorY + drums * drumH;
  float rCol = rng.range(.46f, .52f);

  for (int i = 0; i < drums; ++i) {
    float rT = rCol * rng.range(.94f, 1.02f);
    float rB = rCol * rng.range(.94f, 1.02f);
    Vec3 pos{colX, floorY + drumH * (i + .5f), 0};
    Vec3 eul{0, rng.range(0.f, kPi), 0};
    if (broken && i >= drums - 2) {
      /* jagged broken top: upper drums shift off-axis progressively */
      float k = (float)(i - (drums - 2)) + 1.f; /* 1 or 2 */
      pos.x += rng.range(-.06f, .1f) * k;
      pos.z += rng.range(-.06f, .06f) * k;
      eul.x += rng.range(-.12f, .12f) * k;
      eul.z += rng.range(-.15f, .15f) * k;
    }
    pushPart(parts, makeCylinder(rT, rB, drumH * 1.04f, 10), pos, eul,
             {1, 1, 1}, rng, .015f, .03f, .05f);
  }

  float topY;
  if (!broken) {
    pushPart(parts, makeBox(1.2f, capH, 1.1f),
             {colX, actualTop + capH * .5f, 0}, {0, 0, 0}, {1, 1, 1},
             rng, .02f, .04f, .06f);
    topY = actualTop + capH;
  } else {
    float fragW = rng.range(.55f, .8f);
    pushPart(parts, makeBox(fragW, .34f, fragW * .9f),
             {colX + rng.range(-.08f, .14f), actualTop + .14f,
              rng.range(-.08f, .08f)},
             {rng.range(-.15f, .15f), rng.range(0.f, kPi), rng.range(-.22f, .22f)},
             {1, 1, 1}, rng, .03f, .05f, .1f);
    topY = actualTop + .31f;
  }
  if (capSnow) *capSnow = {colX, topY, 0};
  return topY;
}

/* Segmented XY cloth (facing +Z, centered) so the game loop can ripple
   interior vertices; makeQuad() has only corners. */
Mesh makeBannerCloth(float w, float h, int cols, int rows) {
  Mesh m;
  m.pos.reserve((size_t)(cols + 1) * (rows + 1));
  m.nrm.reserve((size_t)(cols + 1) * (rows + 1));
  m.uv.reserve((size_t)(cols + 1) * (rows + 1));
  for (int iy = 0; iy <= rows; ++iy) {
    float v = (float)iy / (float)rows; /* 0 bottom .. 1 top */
    for (int ix = 0; ix <= cols; ++ix) {
      float u = (float)ix / (float)cols;
      m.pos.push_back({(u - .5f) * w, (v - .5f) * h, 0});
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

} // namespace

Environment buildEnvironment(Rng& rng) {
  Environment env;
  const Vec3 fire = env.firePos; /* (-0.55, 0, 1.75) */

  /* ---- ground ---- (item 0, keep first) */
  addItem(env, makePlane(90.f, 90.f), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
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
      addItem(env, makeRock(rk.r, rng), {rk.x, rk.r * .28f, rk.z}, {0, yaw, 0},
              {1, 1, 1}, kMatRock);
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
      Vec3 w{rk.x + std::cos(ang) * off, rk.r * .874f - .10f * cr,
             rk.z + std::sin(ang) * off};
      Rng capRng(0xACED0101ull + (uint64_t)c * 977ull +
                 (uint64_t)std::lround(cr * 10000.f));
      Mesh cap = makeRock(cr, capRng);
      addItem(env, cap, w, {0, rng.range(0.f, kPi), 0}, {1, .14f, 1},
              kMatSnow, false);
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
      addItem(env, makeRock(rr, patchRng), {d.x + dx, .02f, d.z + dz},
              {0, 0, 0}, {1.25f, .22f, 1.f}, kMatSnow, false);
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
    const Arch arches[] = {
        {-5.8f, -7.5f, .3f, 2.5f, .9f, -1, false},
        {3.4f, -7.8f, -.3f, 2.5f, .85f, 1, true},
        {-1.05f, -5.8f, .15f, 2.2f, .9f, 1, false},
    };
    const float colX = 2.1f;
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
      const float gapStart = a.gapRight ? .62f : 1.01f;
      /* voussoir geometry (pre-jitter) per ring index, kept so the crown
         snow caps can sit on the actual block top, aligned to it */
      struct Vou { float bw, bh, bd; Vec3 pos; float theta; };
      std::vector<Vou> vous(nV);
      for (int i = 0; i < nV; ++i) {
        float t = (float)i / (float)(nV - 1);
        if (t > gapStart) continue;
        float ang = kPi * (1.f - t); /* pi..0, left spring to right spring */
        float bw = rng.range(1.02f, 1.22f);
        float bh = rng.range(.5f, .62f);
        float bd = rng.range(.9f, 1.05f);
        Vec3 pos{std::cos(ang) * R, springY + std::sin(ang) * 1.32f, 0};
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
        pushPart(parts, makeBox(bw, bh, bd), pos, eul, {1, 1, 1}, rng,
                 .035f, .035f, .08f);
      }
      /* fallen apex chunk near the gap (stoneDark) */
      if (a.gapRight) {
        float ang = kPi * (1.f - .72f);
        pushPart(darkParts, makeBox(1.15f, .55f, 1.f),
                 {std::cos(ang) * R + .25f,
                  springY + std::sin(ang) * 1.32f - .15f, .25f},
                 {0, 0, ang - kPi / 2.f}, {1, 1, 1}, rng, .05f, .05f, .07f);
      }

      /* stoneDark stub + fallen chunk at the foot of the broken column */
      {
        float stubX = (float)a.brokenSide * colX;
        pushPart(darkParts, makeCylinder(.46f, .52f, .64f, 10),
                 {stubX, .32f, .55f}, {0, rng.range(0.f, kPi), 0},
                 {1, 1, 1}, rng, .04f, .05f, .05f);
        pushPart(darkParts, makeBox(1.3f, .55f, .95f),
                 {stubX + rng.range(-.3f, .5f), .28f, .95f},
                 {rng.range(-.12f, .12f), rng.range(-.5f, .5f),
                  rng.range(-.12f, .12f)},
                 {1, 1, 1}, rng, .05f, .06f, .08f);
      }

      addItem(env, merged(parts), {a.x, 0, a.z}, {0, a.yaw, 0},
              {a.scale, a.scale, a.scale}, kMatStone);
      addItem(env, merged(darkParts), {a.x, 0, a.z}, {0, a.yaw, 0},
              {a.scale, a.scale, a.scale}, kMatStoneDark);

      /* snow caps: column tops + two mid-crown voussoirs (rng-picked).
         Thin slabs/discs seated on the host's top face (v8 redesign:
         squashed spheres read as bright UFO discs even when seated;
         v9 caps still read as bright white patches, so footprints and
         thickness shrink again). Crown caps are thin BOX slabs
         following each selected voussoir's top: size (bw*.40, .05,
         bd*.55) with the centre sunk .016 into the block top, exact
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
            capMesh = makeBox(v.bw * .40f * kSize, .05f, v.bd * .55f * kSize);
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
            capMesh = makeCylinder(rr, rr, .05f, 10);
            /* centre sunk .018 into the drum top: disc top stands
               .05*.5-.018 = .007 above the nominal top; measured
               proud vs the jittered host lands ~.01-.03 */
            sink = .018f;
          }
          float cs = std::cos(sp.theta), sn = std::sin(sp.theta);
          Vec3 upL{-sn, cs, 0};
          float lift = -sink;
          Vec3 ctrL{sp.top.x + upL.x * lift, sp.top.y + upL.y * lift, 0};
          Vec3 w = localToWorld({a.x, 0, a.z}, a.yaw, a.scale, ctrL);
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
          addItem(env, capMesh, w, eul, {a.scale, a.scale, a.scale},
                  kMatSnow, false);
        }
      }

      /* rubble rocks at both column feet (mat3, small, no colliders) */
      for (float cx : {-colX, colX}) {
        for (int i = 0; i < 2; ++i) {
          float rr = rng.range(.25f, .5f);
          Vec3 lw{cx + rng.range(-.8f, .8f), rr * .3f, rng.range(.6f, 1.3f)};
          Vec3 w = localToWorld({a.x, 0, a.z}, a.yaw, a.scale, lw);
          addItem(env, makeRock(rr, rng), w, {0, rng.range(0.f, 2.f * kPi), 0},
                  {1, 1, 1}, kMatRock);
        }
      }

      for (float footX : {-colX, colX}) {
        Vec3 w = localToWorld({a.x, 0, a.z}, a.yaw, a.scale, {footX, 0, 0});
        env.colliders.push_back({w.x, w.z, .8f * a.scale});
      }
    }
  }

  /* ---- broken wall stub (two stepped rows) ---- */
  {
    std::vector<Mesh> parts;
    parts.reserve(9);
    for (int i = 0; i < 5; ++i) {
      parts.push_back(transformed(makeBox(1.05f, .62f, .7f),
                                  {i * 1.05f - 2.1f, .31f + (i == 4 ? .35f : 0.f), 0},
                                  {0, rng.range(-.06f, .06f), 0}, {1, 1, 1}));
    }
    for (int i = 0; i < 4; ++i) {
      parts.push_back(transformed(makeBox(1.0f, .6f, .68f),
                                  {i * 1.02f - 1.6f, .92f, 0},
                                  {0, rng.range(-.08f, .08f), 0}, {1, 1, 1}));
    }
    addItem(env, merged(parts), {-5.9f, 0, -2.4f}, {0, .85f, 0}, {1, 1, 1},
            kMatStone);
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
        float h = rng.range(1.25f, 1.8f); /* round-2: thicker, range kept-ish */
        float lx = (i - 4) * .34f;
        float tilt = rng.range(-.16f, .16f);
        float yawJ = rng.range(-.08f, .08f);
        stakes.push_back(transformed(makeCylinder(.06f, .09f, h, 6),
                                     {lx, h / 2.f, 0}, {0, yawJ, tilt}, {1, 1, 1}));
        darkWood.push_back(transformed(makeCone(.075f, .24f, 6),
                                       {lx, h + .11f, 0}, {0, yawJ, tilt}, {1, 1, 1}));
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
      Vec3 origin{p.x, 0, p.z};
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
      addItem(env, makeRock(s.r, rng), {s.x, s.r * .3f, s.z}, {0, yaw, 0},
              {1, 1, 1}, kMatRock);
      if (hasCol[i]) env.colliders.push_back({s.x, s.z, s.r * 1.3f});
    }

    /* broken cart-wheel leaning by the palisade + scattered planks */
    {
      const Vec3 wheelPos{-4.0f, .48f, -.9f};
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
      addItem(env, merged(planks), {-4.4f, .03f, -1.4f}, {0, .6f, 0}, {1, 1, 1},
              kMatWoodDark);
    }
  }

  /* ---- campfire ---- */
  {
    for (int i = 0; i < 9; ++i) {
      float a = (float)i / 9.f * 2.f * kPi;
      float r = rng.range(.14f, .22f);
      float yaw = rng.range(0.f, 2.f * kPi);
      addItem(env, makeRock(r, rng),
              {fire.x + std::cos(a) * .52f, .1f, fire.z + std::sin(a) * .52f},
              {0, yaw, 0}, {1, 1, 1}, kMatRock);
    }
    /* logs (merged, dark wood) */
    {
      std::vector<Mesh> logs;
      logs.reserve(4);
      for (int i = 0; i < 4; ++i) {
        float a = rng.range(0.f, 6.3f);
        logs.push_back(transformed(makeCylinder(.038f, .05f, .48f, 6),
                                   {rng.range(-.08f, .08f), .09f, rng.range(-.08f, .08f)},
                                   {kPi / 2.f + rng.range(-.3f, .3f), a, 0},
                                   {1, 1, 1}));
      }
      addItem(env, merged(logs), fire, {0, 0, 0}, {1, 1, 1}, kMatWoodDark);
    }
    /* iron tripod: 3 legs converging to a hub at y=1.02 (merged).
       Leg centres/hub height are HARDCODED (not derived from leg
       length), so shortening legs 1.05->.98 leaves leg tops at
       y~.95 (was ~.98), ~.07 below the hub centre as before; hub
       height is unchanged. Radii .010/.014 (was .015/.02) and hub
       r .032 (was .038) read as thick black sticks at v9. */
    {
      std::vector<Mesh> tripod;
      tripod.reserve(4);
      for (int i = 0; i < 3; ++i) {
        float a = (float)i / 3.f * 2.f * kPi + .4f;
        /* tilt signs chosen so leg tops lean inward toward the hub
           (JS prototype signs lean outward, away from the hub) */
        tripod.push_back(transformed(makeCylinder(.010f, .014f, .98f, 5),
                                     {std::cos(a) * .42f, .52f, std::sin(a) * .42f},
                                     {-std::sin(a) * .5f, 0, std::cos(a) * .5f},
                                     {1, 1, 1}));
      }
      tripod.push_back(transformed(makeSphere(.032f, 8, 6), {0, 1.02f, 0},
                                   {0, 0, 0}, {1, 1, 1}));
      addItem(env, merged(tripod), fire, {0, 0, 0}, {1, 1, 1}, kMatIron);
    }
    env.colliders.push_back({fire.x, fire.z, .95f});
  }

  /* ---- distant ruin silhouettes (keep far+dark, vary heights) ---- */
  {
    struct Silhouette { float x, z, w, h, yaw; };
    const Silhouette sils[] = {
        {-13.f, -14.f, 5.f, 7.f, .4f}, {11.f, -15.f, 6.f, 9.f, -.3f},
        {1.f, -18.f, 8.f, 5.f, .1f},   {-16.f, -6.f, 4.f, 5.f, .9f},
        {15.f, -9.f, 5.f, 7.f, .5f},
        /* tall broken tower, top-right of frame, tilted broken crown */
        {12.5f, -13.f, 2.6f, 9.5f, -.2f},
    };
    for (int si = 0; si < 6; ++si) {
      const Silhouette& s = sils[si];
      std::vector<Mesh> parts;
      parts.push_back(transformed(makeBox(s.w, s.h, 1.2f), {0, s.h / 2.f, 0},
                                  {0, 0, 0}, {1, 1, 1}));
      parts.push_back(transformed(makeBox(s.w * .4f, s.h * .35f, 1.3f),
                                  {0, s.h + s.h * .17f, 0}, {0, 0, 0}, {1, 1, 1}));
      if (si == 5) {
        /* broken tower crown: tilted stub shoulder */
        parts.push_back(transformed(makeBox(s.w * .7f, 1.8f, 1.6f),
                                    {s.w * .18f, s.h + .9f, 0},
                                    {0, 0, .09f}, {1, 1, 1}));
      }
      addItem(env, merged(parts), {s.x, 0, s.z}, {0, s.yaw, 0}, {1, 1, 1},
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
      addItem(env, makeRock(r, rng), {x, r * .28f, z}, {0, yaw, 0},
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
      addItem(env, drift, {x, 0.f, z}, {0, 0, 0},
              {1.35f, .30f, 1.05f}, kMatSnow, false);
    }
  }

  /* ---- ground break-up: 12 small faceted stones/debris/snow chunks in
     the visible courtyard mid/foreground, merged into 5 appended items
     (107 -> 112 items; colliders stay 28). Every draw here uses a LOCAL
     Rng with a fixed seed so the main stream -- and hence all earlier
     items, banner indices and colliders -- stays bit-identical. Chunk
     vertices are baked in world space (item pos = 0) so the renderer's
     bounding-sphere cull remains valid. */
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
        {kMatSnow, 2, {{1.75f, -3.05f, .14f}, {1.05f, -3.75f, .13f},
                       {0, 0, 0}}},
        {kMatSnow, 2, {{1.35f, 1.05f, .12f}, {.65f, 2.35f, .13f},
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
        Vec3 scl = (cl.mat == kMatSnow) ? Vec3{1.1f, .32f, .95f}
                                        : Vec3{1.f, 1.f, 1.f};
        /* seat slightly into the ground: rock local min = -.25*r,
           max ~ .80*r, so y=.20r sinks -.05r; snow chip y=.05r with
           yScale .32 sinks -.03r and stands ~.30r proud. */
        float y = ch.r * ((cl.mat == kMatSnow) ? .05f : .20f);
        parts.push_back(transformed(makeRock(ch.r, scatterRng),
                                    {ch.x, y, ch.z}, {0, yaw, 0}, scl));
      }
      addItem(env, merged(parts), {0, 0, 0}, {0, 0, 0}, {1, 1, 1},
              cl.mat, false);
    }
  }

  return env;
}

} // namespace aa
