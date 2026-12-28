#include "scene/figure.hpp"

#include <array>
#include <initializer_list>
#include <utility>
#include <vector>

/* Figure-local space: origin at ground under the pelvis, +Y up, front = -Z
 * (boots toe -Z, backpack +Z), height ~1.72m. Every part's geometry is built
 * relative to its own pivot (FigurePart::pivot, in figure space); poseFigure
 * supplies the world matrix, so a part-local point v lands at
 * pivot + R*v in figure space.
 *
 * Proportions (slim tailored heroine, ~52% legs): hip pivot y=0.88, knee 0.46,
 * head ellipsoid r=0.115 scaled (0.92,1.05,0.95) centred y~1.601 (top ~1.722),
 * shoulder pivots x=+/-0.195. Facing -Z with +Y up, the figure's left is -X
 * (forward x up = +X = right), so the wind, hair locks and forked red scarf
 * sweep toward +X/-Z (screen LEFT at courtyard yaw 2.85).
 *
 * Joint sign conventions (all joint rotations are about +X):
 *   Rx(+a) maps (0,-1,0) -> (0,-cos a,-sin a): a downward-pointing limb
 *   swings FORWARD (-Z). So legSwing/armSwing > 0 = limb forward, and
 *   elbowL/elbowR > 0 flexes the forearm forward.
 *   kneeL/kneeR share the axis: > 0 swings the shin forward
 *   (hyperextension), so knee FLEXION is a NEGATIVE angle.
 *   scarfSway > 0 droops the tail further down; < 0 lifts it.
 *   Elbow/knee angles are relative to their parent joint; arm/leg swings
 *   are absolute in figure space. Yaw: front dir = (-sin yaw, 0, -cos yaw).
 *
 * v17 anime-heroine face + detail rebuild: replaces the old eye-zone ban with
 * real facial construction (sculpted cranium/jaw/cheeks/ears, sclera + iris +
 * upper/lower lashes + angled brows, nose bridge/tip, lips, chin plane) using
 * the World material contract (25 eyeWhite, 26 eyeIris, 27 lip).
 *
 * v18 Ref1 fidelity pass: 7 angled tapered bangs sweep across the forehead
 * from an off-centre part instead of a flat horizontal shelf, with a long
 * pointed side lock framing one cheek; larger sclera + rounder iris + mat25
 * white catchlight dot and softly arched brows make the eyes expressive at
 * 190px. A near-black (coatMat) front vest/zipper panel, dark lapel edges
 * and dark shoulder yoke replace warm fire-lit slate across the front chest
 * and abdomen, with restrained leather/brass trim. Split coat tails and the
 * 4 thin behind/side cloak drapes narrow so two distinct thigh-high boots
 * read clearly; the red scarf gains a soft wrapped neck fold and two thin
 * tapered wind-streaming ribbons. Sole 0.0000, height 1.70-1.74, zero
 * hair-vs-eye occlusion, contrapposto rest pose and determinism preserved.
 */

namespace aa {
namespace {
constexpr float kPi = 3.14159265f;
/* World material slots appended after 0..24 (see world.cpp). */
constexpr int kEyeWhite = 25;
constexpr int kEyeIris  = 26;
constexpr int kLip      = 27;
const Vec3 kZero{0.f, 0.f, 0.f};
const Vec3 kOne{1.f, 1.f, 1.f};
const Vec3 kAxisX{1.f, 0.f, 0.f};
const Vec3 kAxisY{0.f, 1.f, 0.f};

/* axis 0 = X width (downward drapes), 1 = Y width (horizontal locks/scarf) */
struct RibStation {
  Vec3 c; float hw; float ht; int axis;
  RibStation(float x, float y, float z, float w, float t, int a)
      : c{x, y, z}, hw(w), ht(t), axis(a) {}
};

/* Closed, flat-shaded faceted ribbon/loft. `u` is the desired width axis
 * (orthogonalised against the local centerline tangent T); thickness axis
 * V = T x U. Ring order [+U+V, +U-V, -U-V, -U+V] with side quads (a,d,c,b)
 * and caps (-T at start, +T at end) gives CCW outward winding for ANY
 * progression direction: downward drapes, horizontal scarf tails,
 * eyelashes/brows/lips and wind-swept hair locks share this builder. */
Mesh makeRibbon(std::initializer_list<RibStation> st) {
  Mesh m;
  const int n = (int)st.size();
  std::array<std::array<Vec3, 4>, 16> ring{};
  const RibStation* s = st.begin();
  auto addTri = [&](const Vec3& a, const Vec3& b, const Vec3& c) {
    Vec3 nn = (b - a).cross(c - a).normalized();
    uint32_t b0 = (uint32_t)m.pos.size();
    m.pos.push_back(a); m.pos.push_back(b); m.pos.push_back(c);
    m.nrm.push_back(nn); m.nrm.push_back(nn); m.nrm.push_back(nn);
    m.uv.push_back({0.f, 0.f}); m.uv.push_back({1.f, 0.f}); m.uv.push_back({.5f, 1.f});
    m.idx.push_back(b0); m.idx.push_back(b0 + 1); m.idx.push_back(b0 + 2);
  };
  for (int i = 0; i < n; ++i) {
    Vec3 T = (i == 0) ? (s[1].c - s[0].c)
           : (i == n - 1) ? (s[n - 1].c - s[n - 2].c)
           : (s[i + 1].c - s[i - 1].c);
    T = T.normalized();
    Vec3 uDir = (s[i].axis == 0) ? kAxisX : kAxisY;
    Vec3 U = uDir - T * uDir.dot(T);
    if (U.length() < 1e-5f) U = kAxisX - T * T.x;
    U = U.normalized();
    Vec3 V = T.cross(U);
    const float w = s[i].hw, t = s[i].ht;
    ring[(size_t)i] = { s[i].c + U * w + V * t,
                        s[i].c + U * w - V * t,
                        s[i].c - U * w - V * t,
                        s[i].c - U * w + V * t };
  }
  addTri(ring[0][0], ring[0][1], ring[0][2]);
  addTri(ring[0][0], ring[0][2], ring[0][3]);
  for (int i = 0; i < n - 1; ++i) {
    for (int k = 0; k < 4; ++k) {
      const int k1 = (k + 1) & 3;
      const Vec3& a = ring[(size_t)i][(size_t)k];
      const Vec3& b = ring[(size_t)i][(size_t)k1];
      const Vec3& c = ring[(size_t)(i + 1)][(size_t)k1];
      const Vec3& d = ring[(size_t)(i + 1)][(size_t)k];
      addTri(a, d, c); addTri(a, c, b);
    }
  }
  addTri(ring[(size_t)(n - 1)][0], ring[(size_t)(n - 1)][2], ring[(size_t)(n - 1)][1]);
  addTri(ring[(size_t)(n - 1)][0], ring[(size_t)(n - 1)][3], ring[(size_t)(n - 1)][2]);
  return m;
}

/* Closed rectangular buckle frame (4 bars + central prong) centered at origin,
 * facing -Z. Used for the double belt and the thigh-high boot straps. */
Mesh makeBuckle(float w, float h, float d, float bar) {
  auto P = [](const Mesh& m, const Vec3& pos) { return transformed(m, pos, kZero, kOne); };
  return merged({
      P(makeBox(w, bar, d), {0.f, (h - bar) * .5f, 0.f}),
      P(makeBox(w, bar, d), {0.f, -(h - bar) * .5f, 0.f}),
      P(makeBox(bar, h, d), {-(w - bar) * .5f, 0.f, 0.f}),
      P(makeBox(bar, h, d), {(w - bar) * .5f, 0.f, 0.f}),
      P(makeBox(w * .55f, bar * .7f, d * .6f), {0.f, 0.f, -d * .2f})});
}
} // namespace

Figure buildFigure(int coatMat, int darkMat, int skinMat, int hairMat, int leatherMat,
                   int packMat, int bootMat, int metalMat, int brassMat, int scarfMat,
                   bool withSword) {
  Figure f;
  auto add = [&f](const char* name, Mesh mesh, int mat, const Vec3& pivot) {
    int idx = (int)f.parts.size();
    f.parts.push_back(FigurePart{std::string(name), std::move(mesh), mat, pivot});
    return idx;
  };
  auto P = [&](const Mesh& m, const Vec3& pos) { return transformed(m, pos, kZero, kOne); };
  auto PE = [&](const Mesh& m, const Vec3& pos, const Vec3& eul) { return transformed(m, pos, eul, kOne); };
  auto PES = [&](const Mesh& m, const Vec3& pos, const Vec3& eul, const Vec3& scl) {
    return transformed(m, pos, eul, scl);
  };

  /* Shared pivots (figure space). Legs: hip 0.88, knee 0.46, sole 0.00
   * with the leg straight. */
  const Vec3 torsoPiv{0.f, 0.98f, 0.f};
  const Vec3 packPiv{0.f, 1.02f, 0.f};
  const Vec3 headPiv{0.f, 1.50f, 0.f};
  const Vec3 armLP{-0.195f, 1.40f, 0.f}, armRP{0.195f, 1.40f, 0.f};
  const Vec3 elbLP{-0.195f, 1.145f, 0.f}, elbRP{0.195f, 1.145f, 0.f};
  const Vec3 legLP{-0.082f, 0.88f, 0.f}, legRP{0.082f, 0.88f, 0.f};
  const Vec3 kneeLP{-.082f, 0.46f, 0.f}, kneeRP{0.082f, 0.46f, 0.f};

  /* 1. Split coat tail (darkMat): three slim tapered panels with a wide open
   * front split showing both thigh-high boots and the asymmetric stance.
   * Narrow at waist (y .04 local / 1.02 figure), short mid-thigh hems
   * (y -.31 local / .67 figure) instead of an A-line dress flare. */
  add("skirt", merged({
      makeRibbon({{-.098f, .045f, -.075f, .026f, .010f, 0},
                  {-.112f, -.10f, -.082f, .032f, .009f, 0},
                  {-.125f, -.24f, -.090f, .039f, .007f, 0},
                  {-.108f, -.30f, -.080f, .028f, .005f, 0}}),
      makeRibbon({{.098f, .045f, -.075f, .026f, .010f, 0},
                  {.114f, -.10f, -.082f, .033f, .009f, 0},
                  {.135f, -.25f, -.090f, .040f, .007f, 0},
                  {.148f, -.29f, -.080f, .028f, .005f, 0}}),
      makeRibbon({{-.010f, .045f, .105f, .062f, .010f, 0},
                  {.020f, -.11f, .120f, .076f, .009f, 0},
                  {.055f, -.25f, .132f, .090f, .007f, 0},
                  {.075f, -.32f, .138f, .062f, .005f, 0}})}),
      darkMat, torsoPiv);

  /* 2. Tailored dark charcoal jacket body (darkMat): tapered elliptical
   * chest and waist, shoulder dome + caps, high collar. Dominant dark
   * luminance band across the torso ROI. */
  add("torso", merged({
      PES(makeCylinder(.150f, .118f, .36f, 14), {0.f, .22f, 0.f}, kZero, {1.14f, 1.f, .78f}),
      PES(makeCylinder(.118f, .126f, .18f, 14), {0.f, -.03f, 0.f}, kZero, {1.16f, 1.f, .80f}),
      PES(makeSphere(.148f, 14, 10), {0.f, .39f, 0.f}, kZero, {1.16f, .45f, .78f}),
      PES(makeSphere(.056f, 10, 8), {-.130f, .405f, 0.f}, kZero, {.90f, .80f, .95f}),
      PES(makeSphere(.056f, 10, 8), {.130f, .405f, 0.f}, kZero, {.90f, .80f, .95f}),
      PES(makeCylinder(.088f, .064f, .075f, 12), {0.f, .44f, 0.f}, kZero, {1.08f, 1.f, .88f})}),
      darkMat, torsoPiv);

  /* 3. Near-black (coatMat) tailored front vest + zipper panel: covers the
   * fire-facing chest and abdomen so the heroine reads dark charcoal instead
   * of warm tan, with a narrow central zipper seam. coatMat is ~3x darker in
   * linear albedo than darkMat; mat11 stays the dominant torso trim/body. */
  add("frontVest", merged({
      makeRibbon({{0.f, .392f, -.098f, .078f, .008f, 0},
                  {0.f, .300f, -.116f, .072f, .008f, 0},
                  {0.f, .190f, -.118f, .060f, .008f, 0},
                  {0.f, .080f, -.101f, .052f, .008f, 0},
                  {0.f, -.040f, -.100f, .048f, .007f, 0}}),
      PE(makeBox(.008f, .38f, .006f), {0.f, .175f, -.128f}, {-.05f, 0.f, 0.f})}),
      coatMat, torsoPiv);

  /* 3a. Lighter slate lapel leaves + front V + placket (darkMat): two broad
   * tapered lapels framing the near-black vest V, a slim central placket and
   * short front skirt continuation; darkMat trim against the coatMat panel. */
  add("lapels", merged({
      makeRibbon({{-.112f, .400f, -.102f, .032f, .011f, 1},
                  {-.078f, .315f, -.118f, .028f, .010f, 1},
                  {-.032f, .205f, -.121f, .016f, .008f, 1},
                  {-.010f, .175f, -.115f, .005f, .005f, 1}}),
      makeRibbon({{.112f, .400f, -.102f, .032f, .011f, 1},
                  {.078f, .315f, -.118f, .028f, .010f, 1},
                  {.032f, .205f, -.121f, .016f, .008f, 1},
                  {.010f, .175f, -.115f, .005f, .005f, 1}}),
      PE(makeBox(.036f, .19f, .012f), {0.f, .060f, -.108f}, {-.05f, 0.f, 0.f}),
      PE(makeBox(.030f, .15f, .010f), {0.f, -.14f, -.112f}, {.12f, 0.f, 0.f})}),
      darkMat, torsoPiv);

  /* 3b. Dark shoulder yoke (coatMat): sloped dark strips along both shoulder
   * fronts so the upper torso reads near-black under warm firelight. */
  add("shoulderYoke", merged({
      makeRibbon({{-.155f, .420f, -.060f, .018f, .008f, 1},
                  {-.090f, .432f, -.085f, .020f, .008f, 1},
                  {-.020f, .422f, -.095f, .010f, .006f, 1}}),
      makeRibbon({{.155f, .420f, -.060f, .018f, .008f, 1},
                  {.090f, .432f, -.085f, .020f, .008f, 1},
                  {.020f, .422f, -.095f, .010f, .006f, 1}})}),
      coatMat, torsoPiv);

  /* 3c. Restrained stitched lapel/placket edging (leatherMat): hairline warm
   * piping traces both lapel leaves and the zipper; no long skirt streaks. */
  add("stitching", merged({
      makeRibbon({{-.145f, .405f, -.098f, .0016f, .0016f, 1},
                  {-.110f, .315f, -.124f, .0016f, .0016f, 1},
                  {-.052f, .205f, -.126f, .0015f, .0014f, 1},
                  {-.018f, .175f, -.118f, .0012f, .0012f, 1}}),
      makeRibbon({{.145f, .405f, -.098f, .0016f, .0016f, 1},
                  {.110f, .315f, -.124f, .0016f, .0016f, 1},
                  {.052f, .205f, -.126f, .0015f, .0014f, 1},
                  {.018f, .175f, -.118f, .0012f, .0012f, 1}}),
      PE(makeBox(.0018f, .18f, .0020f), {-.020f, .060f, -.115f}, {-.05f, 0.f, 0.f}),
      PE(makeBox(.0018f, .18f, .0020f), {.020f, .060f, -.115f}, {-.05f, 0.f, 0.f})}),
      leatherMat, torsoPiv);

  /* 3d. Shoulder epaulettes (coatMat) with brass studs: slanted shoulder
   * tabs that break the shoulder dome and read as tailored uniform. */
  add("epaulettes", merged({
      PE(makeBox(.082f, .018f, .070f), {-.175f, .432f, -.008f}, {0.f, .12f, -.26f}),
      PE(makeBox(.082f, .018f, .070f), {.175f, .432f, -.008f}, {0.f, -.12f, .26f}),
      PE(makeBox(.060f, .010f, .058f), {-.190f, .444f, .002f}, {0.f, .12f, -.26f}),
      PE(makeBox(.060f, .010f, .058f), {.190f, .444f, .002f}, {0.f, -.12f, .26f})}),
      coatMat, torsoPiv);
  add("epauletteStuds", merged({
      P(makeSphere(.009f, 8, 6), {-.164f, .448f, -.025f}),
      P(makeSphere(.009f, 8, 6), {.164f, .448f, -.025f})}),
      brassMat, torsoPiv);

  /* 4. Dark waistband + keepers (darkMat, elliptical torus lies in XZ). */
  add("belt", merged({
      PES(makeTorus(.116f, .023f, 16, 6), {0.f, .048f, 0.f}, kZero, {1.08f, 1.f, .78f}),
      PE(makeBox(.036f, .14f, .016f), {-.095f, -.008f, -.095f}, {0.f, .22f, 0.f}),
      PE(makeBox(.036f, .14f, .016f), {.095f, -.008f, -.095f}, {0.f, -.22f, 0.f})}),
      darkMat, torsoPiv);

  /* 5. Slim double leather belt straps + THREE strapped hip pouches
   * (leatherMat): restrained warm accents against the near-black front. */
  add("pouches", merged({
      P(makeBox(.205f, .018f, .012f), {0.f, .072f, -.106f}),
      P(makeBox(.210f, .018f, .012f), {0.f, .012f, -.104f}),
      P(makeBox(.058f, .078f, .042f), {-.138f, .008f, -.005f}),
      P(makeBox(.058f, .078f, .042f), {.138f, .008f, -.005f}),
      PE(makeBox(.050f, .016f, .046f), {-.138f, .046f, -.008f}, {.08f, 0.f, 0.f}),
      PE(makeBox(.050f, .016f, .046f), {.138f, .046f, -.008f}, {.08f, 0.f, 0.f}),
      P(makeBox(.042f, .058f, .034f), {-.104f, -.006f, -.090f}),
      PE(makeBox(.038f, .014f, .038f), {-.104f, .022f, -.092f}, {.10f, 0.f, 0.f}),
      /* short hanging strap end below the double belt */
      PE(makeBox(.016f, .062f, .010f), {.062f, .014f, -.108f}, {0.f, 0.f, -.14f})}),
      leatherMat, torsoPiv);

  /* 5b. Pouch flap seam piping + belt rivets (brassMat), small and restrained. */
  add("pouchTrim", merged({
      P(makeBox(.048f, .0028f, .003f), {-.138f, .038f, -.029f}),
      P(makeBox(.048f, .0028f, .003f), {.138f, .038f, -.029f}),
      P(makeBox(.036f, .0028f, .003f), {-.104f, .014f, -.109f}),
      P(makeSphere(.0045f, 6, 5), {-.138f, .039f, -.031f}),
      P(makeSphere(.0045f, 6, 5), {.138f, .039f, -.031f}),
      P(makeSphere(.0045f, 6, 5), {-.104f, .015f, -.111f})}),
      brassMat, torsoPiv);

  /* 6. Two real brass buckle frames on the double belt. */
  add("buckle", merged({
      P(makeBuckle(.044f, .028f, .012f, .005f), {0.f, .072f, -.117f}),
      P(makeBuckle(.044f, .028f, .012f, .005f), {0.f, .012f, -.115f})}),
      brassMat, torsoPiv);

  /* 7. Slim bedroll / field satchel at +Z (packMat), tucked close to the
   * back under the cloak drapes, no big blocky box silhouette. */
  add("pack", merged({
      PES(makeCylinder(.052f, .052f, .25f, 10), {0.f, .28f, .145f}, {0.f, 0.f, kPi / 2}, kOne),
      PES(makeSphere(.095f, 10, 8), {0.f, .09f, .155f}, kZero, {1.15f, 1.35f, .55f}),
      PE(makeBox(.13f, .10f, .016f), {0.f, .12f, .205f}, {.10f, 0.f, 0.f})}),
      packMat, packPiv);

  add("canteen", merged({
      P(makeCylinder(.030f, .034f, .095f, 10), {.185f, -.06f, .11f}),
      P(makeCylinder(.012f, .012f, .024f, 8), {.185f, -.005f, .11f})}),
      metalMat, packPiv);

  /* 8. Cloak: FOUR thin tapered wind-raked drape panels (darkMat), kept
   * behind and to the side (z >= .11) so the waist stays fitted and both
   * legs/boots read clearly. Each ribbon is ~40% narrower than v17, with
   * distinct hem heights and a +X (screen LEFT) wind drift; never a board. */
  add("cloak", merged({
      PE(makeBox(.24f, .036f, .075f), {0.f, .410f, .100f}, {-.10f, 0.f, 0.f}),
      makeRibbon({{-.095f, .410f, .120f, .022f, .008f, 0},
                  {-.055f, .180f, .165f, .030f, .007f, 0},
                  {.000f, -.140f, .215f, .038f, .006f, 0},
                  {.050f, -.460f, .245f, .028f, .004f, 0}}),
      makeRibbon({{-.015f, .410f, .128f, .024f, .008f, 0},
                  {.035f, .160f, .190f, .032f, .007f, 0},
                  {.105f, -.180f, .245f, .040f, .006f, 0},
                  {.175f, -.510f, .290f, .038f, .004f, 0}}),
      makeRibbon({{.070f, .405f, .130f, .020f, .008f, 0},
                  {.125f, .150f, .200f, .026f, .007f, 0},
                  {.195f, -.150f, .250f, .032f, .006f, 0},
                  {.255f, -.440f, .275f, .024f, .004f, 0}}),
      makeRibbon({{-.120f, .400f, .110f, .014f, .007f, 0},
                  {-.085f, .140f, .145f, .020f, .006f, 0},
                  {-.025f, -.120f, .180f, .024f, .005f, 0},
                  {.025f, -.350f, .200f, .016f, .004f, 0}})}),
      darkMat, torsoPiv);

  /* ---- HEAD & FACE (head-local, headPiv y=1.50, face front -Z) ----
   * Cranium ellipsoid r=.115 scaled (.92,1.05,.95): rx=.1058, ry=.12075,
   * rz=.10925, centre y=.101 -> top figure y 1.7218. At eye height local
   * y=.115, x=+/-.036 the face front is z ~ -.102, so all eye features are
   * seated at z <= -.105 (proud of the face by 3..13mm). */
  add("head", merged({
      /* neck + stand collar (the collar ring itself is coatMat below) */
      P(makeCylinder(.042f, .052f, .16f, 10), {0.f, -.03f, 0.f}),
      /* cranium */
      PES(makeSphere(.115f, 16, 12), {0.f, .101f, 0.f}, kZero, {.92f, 1.05f, .95f}),
      /* tapered V jaw / chin mass */
      PES(makeCylinder(.088f, .040f, .115f, 12), {0.f, .012f, -.012f}, kZero, {1.00f, 1.f, .90f}),
      PES(makeSphere(.040f, 10, 8), {0.f, -.028f, -.032f}, kZero, {1.02f, .72f, 1.15f}),
      /* subtle cheekbone planes */
      PES(makeSphere(.032f, 10, 8), {-.060f, .060f, -.058f}, kZero, {1.15f, .75f, .55f}),
      PES(makeSphere(.032f, 10, 8), {.060f, .060f, -.058f}, kZero, {1.15f, .75f, .55f}),
      /* chin highlight facet (slightly up-tilted catchlight plane) */
      PE(makeBox(.032f, .014f, .008f), {0.f, -.010f, -.078f}, {.32f, 0.f, 0.f}),
      /* ears at x +/- .105 with slight outward cant */
      PES(makeSphere(.028f, 8, 6), {-.104f, .078f, .008f}, {0.f, -.18f, 0.f}, {.42f, 1.12f, .65f}),
      PES(makeSphere(.028f, 8, 6), {.104f, .078f, .008f}, {0.f, .18f, 0.f}, {.42f, 1.12f, .65f}),
      /* nose bridge + small tip wedge */
      makeRibbon({{0.f, .114f, -.107f, .0055f, .006f, 0},
                  {0.f, .095f, -.111f, .0050f, .007f, 0},
                  {0.f, .079f, -.118f, .0085f, .009f, 0}}),
      PES(makeSphere(.011f, 8, 6), {0.f, .076f, -.117f}, kZero, {1.0f, .72f, .90f})}),
      skinMat, headPiv);

  /* 9b. Eye whites (mat25): larger .030 x .020m sclera on each side,
   * seated proud of the face at x +/- .036, y .1145 (figure 1.6145) so a
   * clear white field surrounds the dark iris at 190px hero height. */
  add("eyeWhites", merged({
      PE(makeBox(.030f, .020f, .010f), {-.036f, .1145f, -.1065f}, {0.f, -.18f, -.06f}),
      PE(makeBox(.030f, .020f, .010f), {.036f, .1145f, -.1065f}, {0.f, .18f, .06f})}),
      kEyeWhite, headPiv);

  /* 9c. Dark face features (mat26): rounder .011 x .012m iris inset on each
   * sclera, slim winged upper lash + fine lower lash, softly arched rounded
   * brows with a slight outward tilt, and tiny nostril shadows. */
  add("faceDark", merged({
      /* rounded irises (dark ellipsoid, proud of the sclera) */
      PES(makeSphere(.0068f, 8, 6), {-.0365f, .1130f, -.1120f}, kZero, {.88f, .98f, .42f}),
      PES(makeSphere(.0068f, 8, 6), {.0365f, .1130f, -.1120f}, kZero, {.88f, .98f, .42f}),
      /* upper lash / lid line: inner -> outer, thin and winged upward */
      makeRibbon({{-.018f, .1245f, -.1125f, .0016f, .0026f, 1},
                  {-.036f, .1265f, -.1145f, .0022f, .0028f, 1},
                  {-.052f, .1285f, -.1095f, .0018f, .0024f, 1},
                  {-.060f, .1310f, -.1020f, .0006f, .0014f, 1}}),
      makeRibbon({{.018f, .1245f, -.1125f, .0016f, .0026f, 1},
                  {.036f, .1265f, -.1145f, .0022f, .0028f, 1},
                  {.052f, .1285f, -.1095f, .0018f, .0024f, 1},
                  {.060f, .1310f, -.1020f, .0006f, .0014f, 1}}),
      /* lower lash line */
      makeRibbon({{-.020f, .1038f, -.1095f, .0008f, .0018f, 1},
                  {-.036f, .1030f, -.1115f, .0011f, .0020f, 1},
                  {-.050f, .1042f, -.1065f, .0008f, .0016f, 1}}),
      makeRibbon({{.020f, .1038f, -.1095f, .0008f, .0018f, 1},
                  {.036f, .1030f, -.1115f, .0011f, .0020f, 1},
                  {.050f, .1042f, -.1065f, .0008f, .0016f, 1}}),
      /* softly arched rounded brows (~.020m above the lash line) */
      makeRibbon({{-.015f, .1415f, -.1005f, .0014f, .0022f, 1},
                  {-.030f, .1460f, -.0985f, .0024f, .0026f, 1},
                  {-.046f, .1470f, -.0945f, .0026f, .0026f, 1},
                  {-.058f, .1445f, -.0895f, .0018f, .0022f, 1},
                  {-.064f, .1405f, -.0850f, .0007f, .0014f, 1}}),
      makeRibbon({{.015f, .1415f, -.1005f, .0014f, .0022f, 1},
                  {.030f, .1460f, -.0985f, .0024f, .0026f, 1},
                  {.046f, .1470f, -.0945f, .0026f, .0026f, 1},
                  {.058f, .1445f, -.0895f, .0018f, .0022f, 1},
                  {.064f, .1405f, -.0850f, .0007f, .0014f, 1}}),
      /* tiny nostril shadows under the nose tip */
      P(makeBox(.005f, .003f, .003f), {-.007f, .071f, -.112f}),
      P(makeBox(.005f, .003f, .003f), {.007f, .071f, -.112f})}),
      kEyeIris, headPiv);

  /* 9c2. Eye catchlights (mat25): tiny white glint dot on the upper-inner
   * quadrant of each iris, proud of the iris face so it survives depth. */
  add("eyeCatch", merged({
      PES(makeSphere(.0028f, 6, 5), {-.0338f, .1160f, -.1148f}, kZero, {1.f, 1.f, .55f}),
      PES(makeSphere(.0028f, 6, 5), {.0338f, .1160f, -.1148f}, kZero, {1.f, 1.f, .55f})}),
      kEyeWhite, headPiv);

  /* 9d. Lips (mat27): muted dark rose mouth line + subtle lower lip
   * shadow, seated proud of the lower-face ellipsoid. */
  add("lips", merged({
      makeRibbon({{-.017f, .050f, -.097f, .0014f, .0022f, 1},
                  {-.006f, .0475f, -.101f, .0024f, .0028f, 1},
                  {.006f, .0475f, -.101f, .0024f, .0028f, 1},
                  {.017f, .050f, -.097f, .0014f, .0022f, 1}}),
      P(makeBox(.018f, .003f, .003f), {0.f, .040f, -.099f})}),
      kLip, headPiv);

  /* 9e. Tapered dark sideburn strands (hairMat): strictly outside
   * |x| >= .076 so the eye features are never overlapped or framed by
   * slate-blue cheek blocks. */
  add("faceDetail", merged({
      makeRibbon({{-.084f, .142f, -.062f, .007f, .006f, 0},
                  {-.088f, .082f, -.068f, .006f, .005f, 0},
                  {-.086f, .018f, -.064f, .003f, .004f, 0},
                  {-.079f, -.040f, -.052f, .0012f, .002f, 0}}),
      makeRibbon({{.084f, .142f, -.062f, .007f, .006f, 0},
                  {.088f, .082f, -.068f, .006f, .005f, 0},
                  {.086f, .018f, -.064f, .003f, .004f, 0},
                  {.079f, -.040f, -.052f, .0012f, .002f, 0}})}),
      hairMat, headPiv);

  /* 10. Hair (hairMat): dense dark crown/back volume, a tilted parted cap,
   * and 7 angled tapered bangs sweeping from an off-centre part across the
   * forehead with one long pointed lock framing the +X cheek (all central
   * samples stay above the brows/eyeBox so eye occlusion is 0), plus 10
   * tapered wind-swept locks flying LEFT (+X), two outer cheek curtains
   * (inner |x| >= .079), two dense back locks, and a tied-back low braid.
   * Ribbon stations use axis=1 (vertical width) for horizontal locks/bangs
   * and axis=0 (X width) for downward curtains; all CCW outward. */
  add("hair", merged({
      /* dense crown + back hair mass (dark mat13, never wood/brown) */
      PES(makeSphere(.114f, 14, 12), {0.f, .103f, .058f}, kZero, {1.02f, 1.04f, 1.00f}),
      /* raised parted tilted crown cap: bottom y >= .174, so the staggered
       * bang tips alone define the diagonal fringe edge (no flat shelf) */
      PES(makeSphere(.101f, 12, 8), {-.012f, .205f, -.024f}, {0.f, 0.f, -.10f}, {1.00f, .30f, .70f}),
      /* 7 angled tapered bangs sweeping from right to left (figure +X) */
      makeRibbon({{-.055f, .208f, -.060f, .012f, .009f, 1},
                  {-.015f, .195f, -.094f, .014f, .008f, 1},
                  {.015f, .180f, -.100f, .010f, .007f, 1},
                  {.045f, .165f, -.094f, .007f, .006f, 1},
                  {.062f, .156f, -.084f, .0015f, .003f, 1}}),
      makeRibbon({{-.070f, .202f, -.055f, .013f, .009f, 1},
                  {-.025f, .194f, -.092f, .015f, .008f, 1},
                  {.020f, .180f, -.102f, .010f, .007f, 1},
                  {.060f, .162f, -.094f, .007f, .006f, 1},
                  {.084f, .132f, -.078f, .0015f, .003f, 1}}),
      /* long pointed side bang angling down past the +X cheek */
      makeRibbon({{-.080f, .196f, -.045f, .014f, .010f, 1},
                  {-.030f, .186f, -.088f, .015f, .009f, 1},
                  {.030f, .170f, -.100f, .011f, .008f, 1},
                  {.080f, .146f, -.088f, .007f, .006f, 1},
                  {.108f, .108f, -.068f, .004f, .005f, 1},
                  {.124f, .078f, -.052f, .0012f, .0025f, 1}}),
      makeRibbon({{-.045f, .214f, -.040f, .013f, .009f, 1},
                  {.005f, .205f, -.086f, .014f, .008f, 1},
                  {.055f, .184f, -.096f, .010f, .007f, 1},
                  {.096f, .152f, -.078f, .005f, .005f, 1},
                  {.118f, .132f, -.064f, .0012f, .003f, 1}}),
      makeRibbon({{-.035f, .190f, -.080f, .009f, .007f, 1},
                  {.005f, .182f, -.102f, .010f, .007f, 1},
                  {.035f, .168f, -.104f, .007f, .006f, 1},
                  {.058f, .154f, -.096f, .004f, .004f, 1},
                  {.070f, .146f, -.088f, .0012f, .0025f, 1}}),
      /* short -X (screen-right) framing lock, raised for asymmetric part */
      makeRibbon({{.010f, .208f, -.070f, .011f, .008f, 1},
                  {-.035f, .198f, -.098f, .012f, .007f, 1},
                  {-.070f, .184f, -.090f, .008f, .006f, 1},
                  {-.092f, .168f, -.072f, .0015f, .003f, 1}}),
      makeRibbon({{-.065f, .214f, -.010f, .015f, .010f, 1},
                  {.010f, .212f, -.030f, .016f, .009f, 1},
                  {.080f, .198f, -.040f, .012f, .008f, 1},
                  {.140f, .172f, -.030f, .006f, .005f, 1},
                  {.175f, .150f, -.020f, .0015f, .003f, 1}}),
      /* 10 tapered wind-swept locks toward +X */
      makeRibbon({{-.075f, .196f, -.030f, .020f, .012f, 1},
                  {.000f, .198f, -.055f, .022f, .011f, 1},
                  {.075f, .191f, -.045f, .016f, .009f, 1},
                  {.135f, .176f, -.025f, .004f, .004f, 1}}),
      makeRibbon({{-.060f, .182f, -.062f, .016f, .012f, 1},
                  {.010f, .184f, -.080f, .018f, .010f, 1},
                  {.075f, .178f, -.065f, .013f, .009f, 1},
                  {.125f, .162f, -.040f, .004f, .004f, 1}}),
      makeRibbon({{-.090f, .168f, -.040f, .018f, .013f, 1},
                  {-.020f, .180f, -.072f, .017f, .011f, 1},
                  {.045f, .176f, -.068f, .012f, .009f, 1},
                  {.100f, .160f, -.045f, .004f, .004f, 1}}),
      makeRibbon({{.078f, .178f, -.035f, .020f, .013f, 1},
                  {.140f, .168f, -.015f, .018f, .011f, 1},
                  {.200f, .145f, .010f, .012f, .008f, 1},
                  {.235f, .125f, .030f, .004f, .004f, 1}}),
      makeRibbon({{-.020f, .202f, .045f, .020f, .014f, 1},
                  {.060f, .200f, .050f, .020f, .012f, 1},
                  {.130f, .190f, .068f, .014f, .009f, 1},
                  {.175f, .172f, .085f, .004f, .004f, 1}}),
      makeRibbon({{.082f, .098f, -.035f, .018f, .014f, 1},
                  {.140f, .072f, -.020f, .016f, .011f, 1},
                  {.195f, .042f, .005f, .010f, .008f, 1},
                  {.220f, .022f, .020f, .003f, .003f, 1}}),
      makeRibbon({{-.092f, .098f, -.032f, .018f, .014f, 1},
                  {-.100f, .032f, -.038f, .016f, .011f, 1},
                  {-.092f, -.045f, -.022f, .011f, .008f, 1},
                  {-.075f, -.110f, -.005f, .003f, .003f, 1}}),
      makeRibbon({{.040f, .126f, .090f, .020f, .014f, 1},
                  {.115f, .101f, .105f, .018f, .012f, 1},
                  {.180f, .071f, .120f, .011f, .008f, 1},
                  {.215f, .051f, .132f, .003f, .003f, 1}}),
      makeRibbon({{-.105f, .160f, -.018f, .012f, .010f, 1},
                  {-.040f, .178f, -.048f, .013f, .009f, 1},
                  {.030f, .175f, -.052f, .010f, .008f, 1},
                  {.085f, .158f, -.035f, .003f, .003f, 1}}),
      makeRibbon({{-.095f, .058f, -.010f, .016f, .012f, 1},
                  {-.105f, -.008f, -.005f, .014f, .010f, 1},
                  {-.095f, -.078f, .015f, .009f, .007f, 1},
                  {-.075f, -.128f, .030f, .003f, .003f, 1}}),
      /* two cheek-framing curtains, inner |x| >= .079 */
      makeRibbon({{.100f, .125f, -.035f, .021f, .014f, 0},
                  {.104f, .020f, -.040f, .021f, .013f, 0},
                  {.098f, -.080f, -.028f, .015f, .010f, 0},
                  {.088f, -.165f, -.005f, .004f, .006f, 0}}),
      makeRibbon({{-.100f, .125f, -.035f, .021f, .014f, 0},
                  {-.104f, .020f, -.040f, .021f, .013f, 0},
                  {-.098f, -.080f, -.028f, .015f, .010f, 0},
                  {-.088f, -.165f, -.005f, .004f, .006f, 0}}),
      /* dense back locks descending behind the neck */
      makeRibbon({{-.060f, .115f, .095f, .045f, .015f, 0},
                  {-.050f, .005f, .115f, .055f, .014f, 0},
                  {-.030f, -.120f, .128f, .038f, .011f, 0},
                  {-.010f, -.190f, .132f, .006f, .006f, 0}}),
      makeRibbon({{.055f, .115f, .095f, .045f, .015f, 0},
                  {.070f, .000f, .115f, .052f, .014f, 0},
                  {.090f, -.125f, .130f, .036f, .011f, 0},
                  {.105f, -.185f, .135f, .006f, .006f, 0}}),
      /* tied-back low braid sweeping LEFT (+X), with braided swell beads */
      makeRibbon({{.012f, .058f, .105f, .022f, .016f, 1},
                  {.075f, .032f, .125f, .026f, .015f, 1},
                  {.145f, -.004f, .140f, .022f, .013f, 1},
                  {.210f, -.044f, .148f, .014f, .010f, 1},
                  {.255f, -.074f, .145f, .004f, .005f, 1}}),
      PES(makeSphere(.022f, 8, 6), {.058f, .038f, .120f}, kZero, {1.15f, .85f, .90f}),
      PES(makeSphere(.021f, 8, 6), {.112f, .014f, .133f}, kZero, {1.15f, .85f, .90f}),
      PES(makeSphere(.018f, 8, 6), {.176f, -.024f, .144f}, kZero, {1.15f, .85f, .90f})}),
      hairMat, headPiv);
  add("hairTie", P(makeTorus(.024f, .006f, 10, 5), {.022f, .050f, .112f}),
      leatherMat, headPiv);

  /* 11. Hood: small open shoulder-cape cone BEHIND the neck (coatMat),
   * tilted back so the whole cone stays at z >= -0.045 (face plane ~-.109). */
  add("hood", PE(makeCone(.16f, .20f, 12, true), {0.f, .07f, .14f}, {.45f, 0.f, 0.f}),
      coatMat, headPiv);

  /* 12. Soft wrapped red scarf (scarfMat): three overlapping tilted neck
   * wrap rings + a tapered front fold (no blocky bowtie knot); streaming
   * tails start inside the wrap with ~0 joint gap. */
  add("scarfWrap", merged({
      PES(makeTorus(.096f, .030f, 16, 6), {0.f, -.038f, -.025f}, {.16f, 0.f, 0.f}, {1.06f, 1.f, .85f}),
      PES(makeTorus(.092f, .022f, 14, 5), {0.f, -.058f, -.022f}, {.24f, -.04f, 0.f}, {1.04f, 1.f, .84f}),
      PES(makeTorus(.088f, .014f, 14, 5), {0.f, -.078f, -.020f}, {.30f, .04f, 0.f}, {1.03f, 1.f, .82f}),
      makeRibbon({{-.055f, -.048f, -.092f, .014f, .008f, 1},
                  {-.010f, -.062f, -.100f, .018f, .008f, 1},
                  {.035f, -.072f, -.096f, .012f, .007f, 1},
                  {.060f, -.064f, -.088f, .003f, .004f, 1}}),
      PE(makeBox(.044f, .022f, .014f), {-.028f, -.064f, -.094f}, {.10f, -.08f, -.06f})}),
      scarfMat, headPiv);

  /* 13. Two thin tapered wind-streaming red ribbons (scarfMat), ~40% slimmer
   * than v17 and pointed at the tips, flying LEFT (figure +X -> screen left
   * at courtyard yaw 2.85). Upper tail nearly horizontal (.415m reach),
   * lower tail forks down to dy = -.326; roots sit inside scarfWrap. */
  const Vec3 scarfPiv{0.075f, 1.462f, -0.025f};
  f.scarfTail = add("scarfTail", merged({
      makeRibbon({{.000f, -.020f, .000f, .031f, .008f, 1},
                  {.115f, -.036f, -.035f, .029f, .008f, 1},
                  {.255f, -.044f, -.075f, .025f, .006f, 1},
                  {.385f, -.058f, -.100f, .014f, .004f, 1},
                  {.415f, -.062f, -.108f, .003f, .0025f, 1}}),
      makeRibbon({{.010f, -.036f, .005f, .029f, .008f, 1},
                  {.105f, -.105f, -.035f, .027f, .008f, 1},
                  {.225f, -.205f, -.080f, .023f, .006f, 1},
                  {.335f, -.310f, -.115f, .012f, .004f, 1},
                  {.360f, -.326f, -.125f, .003f, .0025f, 1}})}),
      scarfMat, scarfPiv);

  /* 14. Arms: tapered dark charcoal upper sleeves + coatMat forearm
   * outer tone, small shoulder caps, dark gauntlet cuffs. */
  auto armMesh = [&] {
    return merged({
        P(makeCylinder(.051f, .041f, .27f, 12), {0.f, -.135f, 0.f}),
        PES(makeSphere(.060f, 12, 10), {0.f, .002f, 0.f}, kZero, {.90f, .78f, .98f})});
  };
  auto elbowMesh = [&] {
    return merged({
        P(makeCylinder(.039f, .032f, .24f, 12), {0.f, -.12f, 0.f}),
        PES(makeSphere(.044f, 10, 8), {0.f, -.005f, 0.f}, kZero, {.95f, .90f, .95f}),
        PES(makeSphere(.040f, 10, 8), {0.f, -.258f, 0.f}, kZero, {.85f, 1.18f, .90f})});
  };
  f.armL = add("armL", armMesh(), darkMat, armLP);
  f.armR = add("armR", armMesh(), darkMat, armRP);
  f.elbowL = add("elbowL", elbowMesh(), coatMat, elbLP);
  f.elbowR = add("elbowR", elbowMesh(), coatMat, elbRP);

  auto cuffMesh = [&] {
    return merged({
        P(makeTorus(.039f, .011f, 12, 6), {0.f, -.205f, 0.f}),
        P(makeCylinder(.040f, .037f, .095f, 12), {0.f, -.215f, 0.f})});
  };
  add("cuffL", cuffMesh(), darkMat, elbLP);
  add("cuffR", cuffMesh(), darkMat, elbRP);

  /* 14b. Fingerless leather gloves + wrist strap + knuckle guard and
   * exposed skin fingertips/thumb (elbow frame). */
  auto gloveMesh = [&] {
    return merged({
        P(makeCylinder(.035f, .029f, .068f, 10), {0.f, -.268f, 0.f}),
        P(makeBox(.052f, .028f, .026f), {0.f, -.305f, -.006f}),
        P(makeTorus(.034f, .006f, 10, 5), {0.f, -.242f, 0.f}),
        PE(makeBox(.052f, .012f, .008f), {0.f, -.296f, -.021f}, {.16f, 0.f, 0.f}),
        PE(makeBox(.026f, .012f, .009f), {0.f, -.283f, -.030f}, {.25f, 0.f, 0.f})});
  };
  auto fingerMesh = [&] {
    return merged({
        P(makeBox(.044f, .024f, .022f), {0.f, -.330f, -.008f}),
        P(makeBox(.012f, .030f, .016f), {-.026f, -.322f, -.010f}),
        P(makeBox(.010f, .018f, .014f), {.024f, -.320f, -.012f})});
  };
  add("gloveL", gloveMesh(), leatherMat, elbLP);
  add("gloveR", gloveMesh(), leatherMat, elbRP);
  add("fingersL", fingerMesh(), skinMat, elbLP);
  add("fingersR", fingerMesh(), skinMat, elbRP);

  /* 15. Slender dark iron sword (darkMat blade + guard, leather grip,
   * brass pommel/guard band), angled naturally down at the right side.
   * Blade width .050m, total blade length ~.75m, tip stays above ground. */
  if (withSword) {
    add("swordBlade", merged({
            PE(makeBox(.050f, .62f, .014f), {0.f, -.66f, -.045f}, {.20f, 0.f, 0.f}),
            PES(makeCone(.025f, .13f, 4), {0.f, -1.035f, -.093f}, {kPi + .20f, 0.f, 0.f}, {1.f, 1.f, .45f}),
            PE(makeBox(.006f, .52f, .004f), {0.f, -.66f, -.053f}, {.20f, 0.f, 0.f})}),
        darkMat, elbRP);
    add("swordFitting", merged({
            PE(makeBox(.095f, .018f, .026f), {0.f, -.318f, -.015f}, {.10f, 0.f, 0.f}),
            P(makeSphere(.022f, 10, 8), {0.f, -.200f, -.004f})}),
        brassMat, elbRP);
    add("swordGuard", merged({
            PE(makeBox(.185f, .022f, .030f), {0.f, -.332f, -.018f}, {.10f, 0.f, 0.f}),
            PE(makeBox(.020f, .046f, .020f), {-.088f, -.332f, -.018f}, {.10f, 0.f, 0.f}),
            PE(makeBox(.020f, .046f, .020f), {.088f, -.332f, -.018f}, {.10f, 0.f, 0.f})}),
        darkMat, elbRP);
    add("swordGrip", PE(makeCylinder(.014f, .014f, .110f, 10), {0.f, -.265f, -.006f}, {.10f, 0.f, 0.f}),
        leatherMat, elbRP);
  }

  /* 16. Legs + thigh-high boots: dark cloth thigh/shin, thigh-high boot
   * upper on the hip pivot (bootTopL/R) and lower boot/foot on the knee
   * pivot. Straps + brass buckles + heeled soles. Sole bottom is exactly
   * 0.0000 with the leg straight. */
  auto thighMesh = [&] { return PES(makeCylinder(.060f, .047f, .42f, 12), {0.f, -.21f, 0.f}, kZero, {1.f, 1.f, .92f}); };
  auto shinMesh = [&] {
    return merged({
        P(makeCylinder(.046f, .033f, .36f, 12), {0.f, -.19f, 0.f}),
        PES(makeSphere(.047f, 12, 10), {0.f, -.01f, 0.f}, kZero, {1.f, .85f, .95f})});
  };
  auto bootTopMesh = [&] {
    return merged({
        P(makeCylinder(.058f, .049f, .35f, 12), {0.f, -.185f, .002f}),
        P(makeTorus(.055f, .010f, 12, 6), {0.f, -.055f, .002f}),
        P(makeBox(.018f, .034f, .010f), {0.f, -.072f, -.052f})});
  };
  auto bootMesh = [&] {
    return merged({
        P(makeCylinder(.046f, .036f, .37f, 12), {0.f, -.215f, 0.f}),
        PES(makeSphere(.040f, 12, 10), {0.f, -.40f, -.008f}, kZero, {.92f, .80f, 1.15f}),
        P(makeBox(.070f, .055f, .225f), {0.f, -.4225f, -.045f}),
        PES(makeSphere(.038f, 10, 8), {0.f, -.43f, -.135f}, kZero, {.98f, .62f, 1.f}),
        /* heeled sole: front pad (y=-.4500) and raised arch +
           rear heel block (y=-.4600 bottom) so the sole sits at 0.0000 */
        P(makeBox(.074f, .020f, .160f), {0.f, -.4400f, -.065f}),
        P(makeBox(.062f, .060f, .055f), {0.f, -.4300f, .058f}),
        P(makeTorus(.049f, .010f, 14, 6), {0.f, -.048f, 0.f}),
        P(makeBox(.018f, .036f, .010f), {0.f, -.066f, -.050f})});
  };
  /* Near-black front seam + angled straps (coatMat) break up the warm-lit
   * boot column so the two thigh-high boots read as separate silhouettes. */
  auto bootTopTrim = [&] {
    return merged({
        makeRibbon({{0.f, -.030f, -.058f, .005f, .003f, 0},
                    {0.f, -.150f, -.055f, .005f, .003f, 0},
                    {0.f, -.330f, -.048f, .004f, .003f, 0}}),
        PE(makeBox(.108f, .012f, .008f), {0.f, -.175f, -.050f}, {0.f, .06f, .10f})});
  };
  auto bootTrim = [&] {
    return merged({
        makeRibbon({{0.f, -.030f, -.050f, .0045f, .003f, 0},
                    {0.f, -.210f, -.044f, .0045f, .003f, 0},
                    {0.f, -.390f, -.046f, .0035f, .003f, 0}}),
        PE(makeBox(.088f, .011f, .008f), {0.f, -.165f, -.045f}, {0.f, .05f, -.10f})});
  };
  auto bootTopBuckle = [&] {
    return P(makeBuckle(.026f, .020f, .009f, .004f), {0.f, -.072f, -.060f});
  };
  auto bootBuckle = [&] {
    return P(makeBuckle(.026f, .020f, .009f, .004f), {0.f, -.066f, -.057f});
  };
  f.legL = add("legL", thighMesh(), darkMat, legLP);
  f.legR = add("legR", thighMesh(), darkMat, legRP);
  add("bootTopL", bootTopMesh(), bootMat, legLP);
  add("bootTopR", bootTopMesh(), bootMat, legRP);
  add("bootTopTrimL", bootTopTrim(), coatMat, legLP);
  add("bootTopTrimR", bootTopTrim(), coatMat, legRP);
  add("bootTopBuckleL", bootTopBuckle(), brassMat, legLP);
  add("bootTopBuckleR", bootTopBuckle(), brassMat, legRP);
  f.kneeL = add("kneeL", shinMesh(), darkMat, kneeLP);
  f.kneeR = add("kneeR", shinMesh(), darkMat, kneeRP);
  add("bootL", bootMesh(), bootMat, kneeLP);
  add("bootR", bootMesh(), bootMat, kneeRP);
  add("bootTrimL", bootTrim(), coatMat, kneeLP);
  add("bootTrimR", bootTrim(), coatMat, kneeRP);
  add("bootBuckleL", bootBuckle(), brassMat, kneeLP);
  add("bootBuckleR", bootBuckle(), brassMat, kneeRP);

  return f;
}

std::vector<Mat4> poseFigure(const Figure& f, const Vec3& origin, float yaw, const Pose& p) {
  const int n = (int)f.parts.size();
  std::vector<Mat4> out((size_t)n, Mat4::identity());
  if (n == 0) return out;

  /* Contrapposto rest bias (v15): the heroine is never a symmetric T-pose.
   * Weight on the planted right leg (Rx -.06), left leg forward +.12 with
   * knee flex -.10, left arm forward +.18 with elbow .55, upper body yaw
   * twist +.12 and shoulder roll +.045 about the waist pivot. The root lift
   * compensates the backward-tilted right sole's front corner
   * (.16*sin(.06) - .88*(1-cos(.06))) so the right sole lands at 0.0000. */
  constexpr float kIdleLegR = -.06f;
  constexpr float kIdleTwist = .12f;
  constexpr float kIdleTilt = .045f;
  /* v17: +.00793 compensates the lowered heel block (sole bottom at
     boot-local -.4600 rather than the v15c -.4475) so the planted right
     heel lands at exactly 0.0000. */
  const float idleLift = -0.16f * std::sin(kIdleLegR) - 0.88f * (1.f - std::cos(kIdleLegR)) - 0.00793f;

  Vec3 o = origin;
  o.y += p.bobY + idleLift;
  const Mat4 base = Mat4::fromTRS(o, Vec3(0.f, yaw, 0.f), Vec3(1.f, 1.f, 1.f));
  auto T = [](const Vec3& v) { return Mat4::fromTRS(v, Vec3(0, 0, 0), Vec3(1, 1, 1)); };
  auto Rx = [](float a) { return Mat4::fromTRS(Vec3(0, 0, 0), Vec3(a, 0, 0), Vec3(1, 1, 1)); };
  auto Ry = [](float a) { return Mat4::fromTRS(Vec3(0, 0, 0), Vec3(0, a, 0), Vec3(1, 1, 1)); };
  auto Rz = [](float a) { return Mat4::fromTRS(Vec3(0, 0, 0), Vec3(0, 0, a), Vec3(1, 1, 1)); };
  auto piv = [&](int idx, const Vec3& fb) {
    return (idx >= 0 && idx < n) ? f.parts[(size_t)idx].pivot : fb;
  };
  const Vec3 waist{0.f, .98f, 0.f};
  const Mat4 upper = T(waist) * Ry(kIdleTwist) * Rz(kIdleTilt) * T(-waist);

  const Vec3 armLP = piv(f.armL, Vec3(-.195f, 1.40f, 0.f));
  const Vec3 armRP = piv(f.armR, Vec3(.195f, 1.40f, 0.f));
  const Vec3 elbLP = piv(f.elbowL, Vec3(-.195f, 1.145f, 0.f));
  const Vec3 elbRP = piv(f.elbowR, Vec3(.195f, 1.145f, 0.f));
  const Vec3 legLP = piv(f.legL, Vec3(-.082f, .88f, 0.f));
  const Vec3 legRP = piv(f.legR, Vec3(.082f, .88f, 0.f));
  const Vec3 kneeLP = piv(f.kneeL, Vec3(-.082f, .46f, 0.f));
  const Vec3 kneeRP = piv(f.kneeR, Vec3(.082f, .46f, 0.f));

  /* Geometry is pivot-relative, so a joint frame is base*T(pivot)*Rx(angle);
   * a child joint appends T(childPivot-parentPivot)*Rx(childAngle).
   * Upper-body parts (incl. arms) ride `upper` for the contrapposto twist;
   * hips/legs stay on `base`, giving a hip/shoulder counter-twist. */
  const Mat4 armLMat = base * upper * T(armLP) * Rx(p.armSwingL + .18f);
  const Mat4 armRMat = base * upper * T(armRP) * Rx(p.armSwingR - .04f);
  const Mat4 elbowLMat = armLMat * T(elbLP - armLP) * Rx(p.elbowL + .37f);
  const Mat4 elbowRMat = armRMat * T(elbRP - armRP) * Rx(p.elbowR + .02f);
  const Mat4 legLMat = base * T(legLP) * Rx(p.legSwingL + .12f);
  const Mat4 legRMat = base * T(legRP) * Rx(p.legSwingR + kIdleLegR);
  const Mat4 kneeLMat = legLMat * T(kneeLP - legLP) * Rx(p.kneeL - .10f);
  const Mat4 kneeRMat = legRMat * T(kneeRP - legRP) * Rx(p.kneeR);
  const Mat4 scarfTailMat = base * upper * T(piv(f.scarfTail, Vec3(.075f, 1.462f, -.025f))) * Rx(p.scarfSway);

  for (int i = 0; i < n; ++i) {
    const FigurePart& part = f.parts[(size_t)i];
    const std::string& nm = part.name;
    Mat4& dst = out[(size_t)i];
    if (nm == "armL") dst = armLMat;
    else if (nm == "armR") dst = armRMat;
    else if (nm == "elbowL" || nm == "cuffL" || nm == "gloveL" || nm == "fingersL") dst = elbowLMat;
    else if (nm == "elbowR" || nm == "cuffR" || nm == "gloveR" || nm == "fingersR") dst = elbowRMat;
    else if (nm == "swordBlade" || nm == "swordFitting" || nm == "swordGuard" || nm == "swordGrip")
      dst = elbowRMat; /* sword rides the right-elbow frame unchanged */
    else if (nm == "legL" || nm == "bootTopL" || nm == "bootTopTrimL" || nm == "bootTopBuckleL") dst = legLMat;
    else if (nm == "legR" || nm == "bootTopR" || nm == "bootTopTrimR" || nm == "bootTopBuckleR") dst = legRMat;
    else if (nm == "kneeL" || nm == "bootL" || nm == "bootTrimL" || nm == "bootBuckleL") dst = kneeLMat;
    else if (nm == "kneeR" || nm == "bootR" || nm == "bootTrimR" || nm == "bootBuckleR") dst = kneeRMat;
    else if (nm == "scarfTail") dst = scarfTailMat;
    else dst = base * upper * T(part.pivot); /* upper-body static in figure space */
  }
  return out;
}

} // namespace aa
