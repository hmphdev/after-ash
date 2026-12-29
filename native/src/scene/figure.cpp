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
 * and abdomen, with restrained leather/brass trim.
 *
 * v20 gameplay-distance readability pass (768x432, ~165px hero): the slender
 * dark iron sword moves from the screen-left (occluded +X) elbow to the
 * screen-right (-X, left-hand) elbow, angled ~38 deg down-right with a small
 * brass crossguard and a thin mat18 metal edge glint so its full silhouette
 * clears the coat and boots. Narrowed hourglass waist, slimmer sleeves with
 * subtle outward abduction, longer flared split tapered coat tails and 3 slim
 * wind-raked cloak drapes remove the rectangular mannequin block. A taller
 * tufted asymmetric hair crown with diagonal pointed bangs, cheek/shoulder
 * tapered locks and stronger wind locks plus a slimmer V jaw and enlarged
 * high-contrast eyes/brows/lashes/lower neck scarf keep the face readable
 * at 3-4px/eye.
 * v24 768x432 face-readability pass: ~20% larger mat25 sclera + catchlights
 * and mat26 irises/lashes/brows with higher dark-vs-white contrast, plus a
 * slimmer cranium and a forward-projecting tapered cone jaw/cheek plane that
 * turns the lower face into a pale V-oval instead of a square block.
 * v25 sharpens the expression: brows trimmed ~18% and tilted steeper
 * inner-to-outer, plus a slightly slimmer V jaw/cheekbone taper.
 * Sole 0.0000, height 1.70-1.74, zero hair-vs-eye occlusion, dark torso
 * >=65%, scarf aspect/dy, contrapposto rest pose and determinism preserved.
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

  /* 1. Split coat tail (darkMat): four slim tapered panels with a wide open
   * front split showing both thigh-high boots and the asymmetric stance.
   * Narrow at waist (y .04 local / 1.02 figure), long pointed side hems
   * reaching y ~.37 figure (below the knee) like p3/ref1, with clear
   * negative space between the two legs - never a rectangular dress slab. */
  add("skirt", merged({
      /* screen-right (-X) split tail, curved outward and swept slightly back */
      makeRibbon({{-.092f, .045f, -.070f, .019f, .009f, 0},
                  {-.116f, -.110f, -.062f, .025f, .008f, 0},
                  {-.148f, -.340f, -.030f, .032f, .006f, 0},
                  {-.185f, -.530f, .020f, .020f, .005f, 0},
                  {-.205f, -.610f, .045f, .003f, .0025f, 0}}),
      /* screen-left (+X, wind side) split tail, flared outward in the wind */
      makeRibbon({{.092f, .045f, -.070f, .019f, .009f, 0},
                  {.122f, -.110f, -.060f, .026f, .008f, 0},
                  {.170f, -.320f, -.020f, .034f, .006f, 0},
                  {.225f, -.510f, .040f, .021f, .005f, 0},
                  {.258f, -.605f, .080f, .003f, .0025f, 0}}),
      /* short front split under the belt (keeps upper-thigh tailoring) */
      makeRibbon({{-.048f, .040f, -.095f, .014f, .007f, 0},
                  {-.064f, -.100f, -.088f, .018f, .006f, 0},
                  {-.078f, -.240f, -.072f, .012f, .005f, 0},
                  {-.082f, -.290f, -.060f, .002f, .002f, 0}}),
      makeRibbon({{.048f, .040f, -.095f, .014f, .007f, 0},
                  {.070f, -.100f, -.088f, .019f, .006f, 0},
                  {.092f, -.240f, -.072f, .013f, .005f, 0},
                  {.104f, -.290f, -.060f, .002f, .002f, 0}}),
      /* long back coat tail, wind-raked toward +X */
      makeRibbon({{-.010f, .045f, .105f, .052f, .010f, 0},
                  {.015f, -.120f, .120f, .062f, .009f, 0},
                  {.050f, -.340f, .140f, .072f, .007f, 0},
                  {.080f, -.550f, .165f, .045f, .005f, 0},
                  {.095f, -.615f, .180f, .006f, .003f, 0}})}),
      darkMat, torsoPiv);

  /* 1b. w16 hem piping along the two long split coat tails (leatherMat):
    * fine tapered edge binding follows the drape crease so the dark skirt
    * silhouette reads as tailored cloth rather than flat dark facets. */
  add("skirtTrim", merged({
      makeRibbon({{-.112f, .040f, -.078f, .0022f, .0020f, 0},
                  {-.140f, -.110f, -.069f, .0024f, .0020f, 0},
                  {-.180f, -.340f, -.037f, .0022f, .0018f, 0},
                  {-.205f, -.530f, .013f, .0018f, .0015f, 0},
                  {-.207f, -.608f, .044f, .0006f, .0008f, 0}}),
      makeRibbon({{.112f, .040f, -.078f, .0022f, .0020f, 0},
                  {.146f, -.110f, -.067f, .0024f, .0020f, 0},
                  {.204f, -.320f, -.027f, .0022f, .0018f, 0},
                  {.246f, -.510f, .033f, .0018f, .0015f, 0},
                  {.259f, -.603f, .079f, .0006f, .0008f, 0}})}),
      leatherMat, torsoPiv);

  /* 2. Tailored dark charcoal jacket body (darkMat): strong hourglass taper
   * from shoulder halfW .163 to cinched waist .106, shoulder dome + caps,
   * high collar. Dominant dark luminance band across the torso ROI. */
  add("torso", merged({
      PES(makeCylinder(.150f, .106f, .36f, 14), {0.f, .22f, 0.f}, kZero, {1.08f, 1.f, .72f}),
      PES(makeCylinder(.100f, .112f, .18f, 14), {0.f, -.03f, 0.f}, kZero, {1.06f, 1.f, .72f}),
      PES(makeSphere(.148f, 14, 10), {0.f, .39f, 0.f}, kZero, {1.10f, .45f, .72f}),
      PES(makeSphere(.056f, 10, 8), {-.125f, .405f, 0.f}, kZero, {.90f, .80f, .95f}),
      PES(makeSphere(.056f, 10, 8), {.125f, .405f, 0.f}, kZero, {.90f, .80f, .95f}),
      PES(makeCylinder(.088f, .064f, .075f, 12), {0.f, .44f, 0.f}, kZero, {1.08f, 1.f, .88f})}),
      darkMat, torsoPiv);

  /* 3. Near-black (coatMat) tailored front vest + zipper panel: covers the
   * fire-facing chest and abdomen so the heroine reads dark charcoal instead
   * of warm tan, with a narrow central zipper seam. coatMat is ~3x darker in
   * linear albedo than darkMat; mat11 stays the dominant torso trim/body. */
  add("frontVest", merged({
      makeRibbon({{0.f, .392f, -.094f, .074f, .008f, 0},
                  {0.f, .300f, -.108f, .066f, .008f, 0},
                  {0.f, .190f, -.106f, .052f, .008f, 0},
                  {0.f, .080f, -.092f, .042f, .008f, 0},
                  {0.f, -.040f, -.090f, .038f, .007f, 0}}),
      PE(makeBox(.008f, .38f, .006f), {0.f, .175f, -.118f}, {-.05f, 0.f, 0.f})}),
      coatMat, torsoPiv);

  /* 3a. Lighter slate lapel leaves + front V + placket (darkMat): two broad
   * tapered lapels framing the near-black vest V, a slim central placket and
   * short front skirt continuation; darkMat trim against the coatMat panel. */
  add("lapels", merged({
      makeRibbon({{-.106f, .400f, -.098f, .030f, .011f, 1},
                  {-.070f, .315f, -.110f, .026f, .010f, 1},
                  {-.028f, .205f, -.109f, .014f, .008f, 1},
                  {-.009f, .175f, -.105f, .004f, .005f, 1}}),
      makeRibbon({{.106f, .400f, -.098f, .030f, .011f, 1},
                  {.070f, .315f, -.110f, .026f, .010f, 1},
                  {.028f, .205f, -.109f, .014f, .008f, 1},
                  {.009f, .175f, -.105f, .004f, .005f, 1}}),
      PE(makeBox(.032f, .19f, .012f), {0.f, .060f, -.098f}, {-.05f, 0.f, 0.f}),
      PE(makeBox(.028f, .15f, .010f), {0.f, -.14f, -.100f}, {.12f, 0.f, 0.f})}),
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
      PE(makeBox(.0018f, .18f, .0020f), {.020f, .060f, -.115f}, {-.05f, 0.f, 0.f}),
      /* w16 diagonal cross-body satchel strap + two stitched breast pockets */
      PE(makeBox(.016f, .43f, .008f), {.030f, .220f, -.116f}, {0.f, 0.f, .34f}),
      PE(makeBox(.044f, .040f, .009f), {-.068f, .255f, -.117f}, {0.f, .10f, -.06f}),
      PE(makeBox(.044f, .040f, .009f), {.080f, .250f, -.112f}, {0.f, -.10f, .06f}),
      PE(makeBox(.040f, .005f, .004f), {-.068f, .274f, -.122f}, {0.f, .10f, -.06f}),
      PE(makeBox(.040f, .005f, .004f), {.080f, .269f, -.117f}, {0.f, -.10f, .06f})}),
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
      PES(makeTorus(.104f, .020f, 16, 6), {0.f, .048f, 0.f}, kZero, {1.04f, 1.f, .72f}),
      PE(makeBox(.034f, .14f, .016f), {-.086f, -.008f, -.084f}, {0.f, .22f, 0.f}),
      PE(makeBox(.034f, .14f, .016f), {.086f, -.008f, -.084f}, {0.f, -.22f, 0.f})}),
      darkMat, torsoPiv);

  /* 5. Slim double leather belt straps + THREE strapped hip pouches
   * (leatherMat): restrained warm accents against the near-black front. */
  add("pouches", merged({
      P(makeBox(.188f, .018f, .012f), {0.f, .072f, -.096f}),
      P(makeBox(.192f, .018f, .012f), {0.f, .012f, -.094f}),
      P(makeBox(.054f, .074f, .040f), {-.126f, .008f, -.005f}),
      P(makeBox(.054f, .074f, .040f), {.126f, .008f, -.005f}),
      PE(makeBox(.046f, .015f, .044f), {-.126f, .044f, -.008f}, {.08f, 0.f, 0.f}),
      PE(makeBox(.046f, .015f, .044f), {.126f, .044f, -.008f}, {.08f, 0.f, 0.f}),
      P(makeBox(.040f, .056f, .032f), {-.094f, -.006f, -.082f}),
      PE(makeBox(.036f, .014f, .036f), {-.094f, .020f, -.084f}, {.10f, 0.f, 0.f}),
      /* short hanging strap end below the double belt */
      PE(makeBox(.015f, .062f, .010f), {.056f, .014f, -.098f}, {0.f, 0.f, -.14f})}),
      leatherMat, torsoPiv);

  /* 5b. Pouch flap seam piping + belt rivets (brassMat), small and restrained. */
  add("pouchTrim", merged({
      P(makeBox(.044f, .0028f, .003f), {-.126f, .036f, -.029f}),
      P(makeBox(.044f, .0028f, .003f), {.126f, .036f, -.029f}),
      P(makeBox(.034f, .0028f, .003f), {-.094f, .012f, -.100f}),
      P(makeSphere(.0045f, 6, 5), {-.126f, .037f, -.031f}),
      P(makeSphere(.0045f, 6, 5), {.126f, .037f, -.031f}),
      P(makeSphere(.0045f, 6, 5), {-.094f, .013f, -.102f})}),
      brassMat, torsoPiv);

  /* 6. Two real brass buckle frames on the double belt. */
  add("buckle", merged({
      P(makeBuckle(.042f, .026f, .012f, .005f), {0.f, .072f, -.107f}),
      P(makeBuckle(.042f, .026f, .012f, .005f), {0.f, .012f, -.105f})}),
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

  /* 8. Cloak: THREE narrow tapered wind-raked drape panels (darkMat), kept
   * behind and to the side (z >= .048) so the cinched waist and both
   * legs/boots read clearly. Distinct pointed hem heights and a +X (screen
   * LEFT) wind drift; never a rectangular board. */
  add("cloak", merged({
      PE(makeBox(.215f, .032f, .068f), {0.f, .410f, .095f}, {-.10f, 0.f, 0.f}),
      makeRibbon({{-.080f, .410f, .118f, .018f, .008f, 0},
                  {-.045f, .180f, .160f, .026f, .007f, 0},
                  {.005f, -.140f, .205f, .032f, .006f, 0},
                  {.055f, -.440f, .235f, .020f, .004f, 0},
                  {.075f, -.510f, .248f, .002f, .002f, 0}}),
      makeRibbon({{-.005f, .410f, .128f, .020f, .008f, 0},
                  {.045f, .160f, .185f, .028f, .007f, 0},
                  {.110f, -.180f, .235f, .034f, .006f, 0},
                  {.175f, -.440f, .272f, .026f, .004f, 0},
                  {.210f, -.525f, .290f, .002f, .002f, 0}}),
      makeRibbon({{.068f, .405f, .128f, .017f, .008f, 0},
                  {.115f, .150f, .192f, .022f, .007f, 0},
                  {.178f, -.150f, .238f, .026f, .006f, 0},
                  {.235f, -.390f, .262f, .018f, .004f, 0},
                  {.265f, -.470f, .272f, .002f, .002f, 0}})}),
      darkMat, torsoPiv);

  /* ---- HEAD & FACE (head-local, headPiv y=1.50, face front -Z) ----
   * Cranium ellipsoid r=.115 scaled (.73,1.02,.95): rx=.0840, ry=.1173,
   * rz=.10925, centre y=.101 -> top figure y 1.7241. v24 adds a forward-
   * projecting tapered cone jaw/cheek plane below the eye line so the pale
   * lower face reads as a narrow V-oval at 768x432 instead of a square block.
   * At eye height local y=.1145, x=+/-.0365 the face front is z ~ -.100, so
   * all eye features sit at z <= -.106 (proud of the face by 6..16mm). */
  add("head", merged({
      /* neck + stand collar (the collar ring itself is coatMat below) */
      P(makeCylinder(.042f, .052f, .16f, 10), {0.f, -.03f, 0.f}),
      /* slimmer cranium */
      PES(makeSphere(.115f, 16, 12), {0.f, .101f, 0.f}, kZero, {.73f, 1.02f, .95f}),
      /* tapered V jaw / cheek plane (proud of the cranium below y=.085,
         narrowing to a pointed chin at y=-.035; top stays below eyes).
         v25 trims the jaw radius and cheekbone width ~7-9% for a slimmer
         cheek taper without disturbing the proud eye plane above. */
      PES(makeCone(.050f, .120f, 12), {0.f, .025f, -.078f}, {0.f, 0.f, kPi}, {1.00f, 1.f, .78f}),
      PES(makeSphere(.019f, 10, 8), {0.f, -.032f, -.045f}, kZero, {1.00f, .85f, 1.10f}),
      /* subtle cheekbone planes, narrowed for a V-oval read */
      PES(makeSphere(.022f, 10, 8), {-.039f, .060f, -.056f}, kZero, {.84f, .68f, .52f}),
      PES(makeSphere(.022f, 10, 8), {.039f, .060f, -.056f}, kZero, {.84f, .68f, .52f}),
      /* chin highlight facet (slightly up-tilted catchlight plane) */
      PE(makeBox(.020f, .012f, .008f), {0.f, -.012f, -.086f}, {.32f, 0.f, 0.f}),
      /* ears at x +/- .098 with slight outward cant */
      PES(makeSphere(.028f, 8, 6), {-.098f, .078f, .008f}, {0.f, -.18f, 0.f}, {.42f, 1.12f, .65f}),
      PES(makeSphere(.028f, 8, 6), {.098f, .078f, .008f}, {0.f, .18f, 0.f}, {.42f, 1.12f, .65f}),
      /* nose bridge + small tip wedge */
      makeRibbon({{0.f, .114f, -.105f, .0065f, .006f, 0},
                  {0.f, .095f, -.109f, .0058f, .007f, 0},
                  {0.f, .079f, -.121f, .0095f, .009f, 0}}),
      PES(makeSphere(.012f, 8, 6), {0.f, .076f, -.120f}, kZero, {1.0f, .72f, .90f})}),
      skinMat, headPiv);

  /* 9b. Eye whites (mat25): enlarged .043 x .0275m sclera on each side,
   * seated proud of the face at x +/- .0365, y .1145 (figure 1.6145) so a
   * clear white field survives downsampling to ~4-5px/eye at 768x432. */
  add("eyeWhites", merged({
      PE(makeBox(.043f, .0275f, .011f), {-.0365f, .1145f, -.1065f}, {0.f, -.18f, -.06f}),
      PE(makeBox(.043f, .0275f, .011f), {.0365f, .1145f, -.1065f}, {0.f, .18f, .06f})}),
      kEyeWhite, headPiv);

  /* 9c. Dark face features (mat26): bold rounded .0110m iris, thick winged
   * upper lash + lower lash, strong angled arched brows for a readable
   * expression at 4-5px/eye, and tiny nostril shadows. */
  add("faceDark", merged({
      /* rounded irises (dark ellipsoid, proud of the sclera); v25 +2.0%
         plus slightly bolder lashes preserve the eye's dark mass while the
         brows themselves are trimmed ~16% */
      PES(makeSphere(.01122f, 8, 6), {-.0370f, .1130f, -.1135f}, kZero, {.95f, 1.00f, .45f}),
      PES(makeSphere(.01122f, 8, 6), {.0370f, .1130f, -.1135f}, kZero, {.95f, 1.00f, .45f}),
      /* upper lash / lid line: inner -> outer, bold and winged upward */
      makeRibbon({{-.015f, .1275f, -.1140f, .0031f, .0038f, 1},
                  {-.036f, .1300f, -.1160f, .0039f, .0043f, 1},
                  {-.056f, .1320f, -.1095f, .0031f, .0036f, 1},
                  {-.066f, .1345f, -.1015f, .0011f, .0019f, 1}}),
      makeRibbon({{.015f, .1275f, -.1140f, .0031f, .0038f, 1},
                  {.036f, .1300f, -.1160f, .0039f, .0043f, 1},
                  {.056f, .1320f, -.1095f, .0031f, .0036f, 1},
                  {.066f, .1345f, -.1015f, .0011f, .0019f, 1}}),
      /* lower lash line */
      makeRibbon({{-.018f, .1000f, -.1100f, .0014f, .0024f, 1},
                  {-.036f, .0990f, -.1125f, .0018f, .0026f, 1},
                  {-.057f, .1005f, -.1065f, .0013f, .0022f, 1}}),
      makeRibbon({{.018f, .1000f, -.1100f, .0014f, .0024f, 1},
                  {.036f, .0990f, -.1125f, .0018f, .0026f, 1},
                  {.057f, .1005f, -.1065f, .0013f, .0022f, 1}}),
      /* v25 slimmer, more sharply angled brows (~16% thinner, steeper
         inner-to-outer lift with a slightly lifted outer tip) for a
         focused p3 expression; seated above the lash line, hairVsEye=0 */
      makeRibbon({{-.009f, .1405f, -.1030f, .0020f, .0032f, 1},
                  {-.028f, .1450f, -.1010f, .0032f, .0038f, 1},
                  {-.049f, .1490f, -.0960f, .0032f, .0038f, 1},
                  {-.061f, .1490f, -.0900f, .0022f, .0030f, 1},
                  {-.068f, .1450f, -.0850f, .00085f, .0017f, 1}}),
      makeRibbon({{.009f, .1405f, -.1030f, .0020f, .0032f, 1},
                  {.028f, .1450f, -.1010f, .0032f, .0038f, 1},
                  {.049f, .1490f, -.0960f, .0032f, .0038f, 1},
                  {.061f, .1490f, -.0900f, .0022f, .0030f, 1},
                  {.068f, .1450f, -.0850f, .00085f, .0017f, 1}}),
      /* tiny nostril shadows under the nose tip */
      P(makeBox(.006f, .0035f, .003f), {-.007f, .071f, -.117f}),
      P(makeBox(.006f, .0035f, .003f), {.007f, .071f, -.117f})}),
      kEyeIris, headPiv);

  /* 9c2. Eye catchlights (mat25): enlarged white glint dot on the
   * upper-inner quadrant of each iris, proud of the iris face. */
  add("eyeCatch", merged({
      PES(makeSphere(.0044f, 6, 5), {-.0342f, .1165f, -.1170f}, kZero, {1.f, 1.f, .55f}),
      PES(makeSphere(.0044f, 6, 5), {.0342f, .1165f, -.1170f}, kZero, {1.f, 1.f, .55f})}),
      kEyeWhite, headPiv);

  /* 9d. Lips (mat27): muted dark rose mouth line + subtle lower lip
   * shadow, seated proud of the tapered V-jaw plane. */
  add("lips", merged({
      makeRibbon({{-.018f, .050f, -.108f, .0020f, .0028f, 1},
                  {-.006f, .0475f, -.112f, .0033f, .0034f, 1},
                  {.006f, .0475f, -.112f, .0033f, .0034f, 1},
                  {.018f, .050f, -.108f, .0020f, .0028f, 1}}),
      P(makeBox(.020f, .0038f, .003f), {0.f, .039f, -.109f})}),
      kLip, headPiv);

  /* 9e. Tapered dark sideburn strands (hairMat): strictly outside
   * |x| >= .076 so the eye features are never overlapped or framed by
   * slate-blue cheek blocks. */
  add("faceDetail", merged({
      makeRibbon({{-.084f, .146f, -.062f, .010f, .008f, 0},
                  {-.089f, .082f, -.070f, .008f, .007f, 0},
                  {-.088f, .012f, -.066f, .004f, .005f, 0},
                  {-.080f, -.055f, -.052f, .0012f, .002f, 0}}),
      makeRibbon({{.084f, .146f, -.062f, .010f, .008f, 0},
                  {.089f, .082f, -.070f, .008f, .007f, 0},
                  {.088f, .012f, -.066f, .004f, .005f, 0},
                  {.080f, -.055f, -.052f, .0012f, .002f, 0}})}),
      hairMat, headPiv);

  /* 10. Hair (hairMat): tall asymmetric dark crown/back volume with an
   * off-centre part at +X (screen LEFT), 5 diagonal staggered pointed bangs
   * sweeping toward -X (screen RIGHT) like p3, one long tapered lock framing
   * the -X cheek, 10 thicker wind-swept locks flying LEFT (+X), two
   * cheek-framing curtains, dense back locks and a low braid. Every central
   * bang sample stays above the brow/eyeBox so hairVsEye stays 0. */
  add("hair", merged({
      /* dense crown + back hair mass (dark mat13, never wood/brown), seated
       * behind the fringe plane so diagonal bang tips define the hairline */
      PES(makeSphere(.112f, 14, 12), {0.f, .100f, .066f}, kZero, {1.02f, 1.05f, .96f}),
      /* compact asymmetric parted crown volume: top ~.218 figure 1.718 so
       * the staggered pointed crown tufts alone form the top silhouette */
      PES(makeSphere(.092f, 12, 8), {.016f, .180f, -.016f}, {0.f, 0.f, .22f}, {1.02f, .22f, .70f}),
      /* 4 pointed crown tufts rising from the off-centre part and arcing into
       * the wind (+X); narrow staggered peaks (1.735-1.738m) break the cap */
      makeRibbon({{-.020f, .186f, -.018f, .011f, .009f, 1},
                  {.030f, .208f, -.026f, .008f, .007f, 1},
                  {.072f, .232f, -.012f, .0020f, .0035f, 1},
                  {.118f, .214f, .006f, .0012f, .0025f, 1}}),
      makeRibbon({{.030f, .188f, -.012f, .011f, .008f, 1},
                  {.090f, .210f, .000f, .007f, .006f, 1},
                  {.142f, .229f, .016f, .0020f, .0035f, 1},
                  {.190f, .202f, .032f, .0012f, .0025f, 1}}),
      makeRibbon({{.020f, .186f, -.016f, .010f, .008f, 1},
                  {-.035f, .206f, -.015f, .006f, .006f, 1},
                  {-.082f, .230f, -.004f, .0020f, .0035f, 1},
                  {-.125f, .200f, .014f, .0012f, .0025f, 1}}),
      makeRibbon({{.055f, .188f, .006f, .010f, .008f, 1},
                  {.115f, .206f, .026f, .006f, .006f, 1},
                  {.172f, .200f, .050f, .0015f, .003f, 1}}),
      /* 3 slim diagonal fringe locks descending across the forehead; tips
       * stay just behind the proud brow plane (z >= -.092) so hairVsEye=0 */
      makeRibbon({{.085f, .205f, -.055f, .011f, .008f, 1},
                  {.035f, .188f, -.088f, .010f, .007f, 1},
                  {-.015f, .165f, -.092f, .007f, .005f, 1},
                  {-.055f, .150f, -.089f, .0018f, .003f, 1}}),
      makeRibbon({{.060f, .202f, -.062f, .010f, .008f, 1},
                  {.015f, .182f, -.091f, .009f, .006f, 1},
                  {-.025f, .155f, -.092f, .0035f, .004f, 1}}),
      makeRibbon({{.055f, .206f, -.050f, .010f, .007f, 1},
                  {.085f, .186f, -.080f, .008f, .006f, 1},
                  {.098f, .155f, -.084f, .0015f, .003f, 1}}),
      /* 5 diagonal tapered bangs sweeping +X (part) -> -X (screen right) */
      makeRibbon({{.072f, .214f, -.050f, .013f, .009f, 1},
                  {.028f, .202f, -.088f, .014f, .008f, 1},
                  {-.014f, .184f, -.102f, .010f, .007f, 1},
                  {-.048f, .166f, -.098f, .006f, .006f, 1},
                  {-.066f, .158f, -.080f, .0012f, .0025f, 1}}),
      makeRibbon({{.085f, .206f, -.042f, .014f, .009f, 1},
                  {.036f, .196f, -.084f, .015f, .008f, 1},
                  {-.018f, .178f, -.102f, .011f, .007f, 1},
                  {-.064f, .158f, -.094f, .006f, .006f, 1},
                  {-.084f, .136f, -.078f, .0012f, .003f, 1}}),
      makeRibbon({{.040f, .218f, -.064f, .012f, .009f, 1},
                  {.004f, .206f, -.094f, .012f, .007f, 1},
                  {-.032f, .186f, -.104f, .008f, .006f, 1},
                  {-.056f, .158f, -.096f, .002f, .003f, 1}}),
      makeRibbon({{.095f, .198f, -.026f, .016f, .010f, 1},
                  {.050f, .205f, -.055f, .014f, .008f, 1},
                  {.005f, .196f, -.090f, .010f, .007f, 1},
                  {-.030f, .176f, -.092f, .0015f, .003f, 1}}),
      /* long pointed cheek-framing lock on -X (screen right) */
      makeRibbon({{.055f, .216f, -.030f, .014f, .010f, 1},
                  {.005f, .200f, -.076f, .014f, .008f, 1},
                  {-.052f, .172f, -.096f, .010f, .007f, 1},
                  {-.096f, .130f, -.076f, .006f, .005f, 1},
                  {-.107f, .060f, -.062f, .004f, .005f, 1},
                  {-.112f, -.025f, -.044f, .0012f, .0025f, 1}}),
      /* short +X (screen-left) framing lock */
      makeRibbon({{.075f, .204f, -.070f, .012f, .008f, 1},
                  {.100f, .172f, -.080f, .009f, .006f, 1},
                  {.114f, .128f, -.068f, .002f, .003f, 1}}),
      /* upper wind crest sweeping LEFT (+X) */
      makeRibbon({{-.065f, .218f, -.010f, .017f, .011f, 1},
                  {.010f, .216f, -.030f, .018f, .010f, 1},
                  {.085f, .202f, -.040f, .013f, .008f, 1},
                  {.150f, .176f, -.028f, .007f, .005f, 1},
                  {.195f, .152f, -.018f, .0015f, .003f, 1}}),
      /* 10 tapered wind-swept locks toward +X (screen LEFT), bolder roots */
      makeRibbon({{-.075f, .198f, -.030f, .023f, .013f, 1},
                  {.000f, .200f, -.055f, .024f, .012f, 1},
                  {.080f, .192f, -.045f, .018f, .010f, 1},
                  {.145f, .176f, -.025f, .005f, .005f, 1}}),
      makeRibbon({{-.060f, .184f, -.062f, .018f, .013f, 1},
                  {.010f, .186f, -.080f, .020f, .011f, 1},
                  {.080f, .178f, -.065f, .014f, .010f, 1},
                  {.135f, .160f, -.038f, .004f, .004f, 1}}),
      makeRibbon({{-.090f, .184f, -.040f, .018f, .013f, 1},
                  {-.020f, .186f, -.072f, .019f, .012f, 1},
                  {.050f, .176f, -.068f, .013f, .009f, 1},
                  {.110f, .158f, -.042f, .004f, .004f, 1}}),
      makeRibbon({{.078f, .178f, -.035f, .022f, .014f, 1},
                  {.145f, .166f, -.015f, .020f, .012f, 1},
                  {.215f, .142f, .010f, .013f, .008f, 1},
                  {.265f, .120f, .030f, .004f, .004f, 1}}),
      makeRibbon({{-.020f, .204f, .045f, .022f, .015f, 1},
                  {.060f, .202f, .050f, .022f, .013f, 1},
                  {.135f, .190f, .068f, .015f, .010f, 1},
                  {.190f, .170f, .085f, .004f, .004f, 1}}),
      makeRibbon({{.082f, .098f, -.035f, .020f, .015f, 1},
                  {.145f, .070f, -.020f, .017f, .012f, 1},
                  {.210f, .038f, .005f, .011f, .008f, 1},
                  {.245f, .016f, .020f, .003f, .003f, 1}}),
      makeRibbon({{-.092f, .098f, -.032f, .020f, .015f, 1},
                  {-.102f, .032f, -.038f, .017f, .012f, 1},
                  {-.092f, -.048f, -.022f, .011f, .008f, 1},
                  {-.076f, -.115f, -.005f, .003f, .003f, 1}}),
      makeRibbon({{.040f, .128f, .090f, .022f, .015f, 1},
                  {.120f, .100f, .105f, .019f, .013f, 1},
                  {.190f, .068f, .120f, .012f, .008f, 1},
                  {.235f, .046f, .132f, .003f, .003f, 1}}),
      makeRibbon({{-.108f, .174f, -.012f, .013f, .010f, 1},
                  {-.040f, .184f, -.048f, .015f, .010f, 1},
                  {.030f, .176f, -.052f, .011f, .008f, 1},
                  {.090f, .158f, -.035f, .003f, .003f, 1}}),
      makeRibbon({{-.095f, .060f, -.010f, .018f, .013f, 1},
                  {-.108f, -.010f, -.005f, .015f, .011f, 1},
                  {-.096f, -.082f, .015f, .010f, .007f, 1},
                  {-.076f, -.135f, .030f, .003f, .003f, 1}}),
      /* individual tapered face- and shoulder-framing locks (all outside
       * |x| >= .092 so no eye/brow feature is ever overlapped) */
      makeRibbon({{-.102f, .150f, -.044f, .013f, .009f, 1},
                  {-.116f, .085f, -.048f, .011f, .008f, 1},
                  {-.124f, -.010f, -.034f, .007f, .006f, 1},
                  {-.118f, -.115f, -.010f, .003f, .004f, 1},
                  {-.102f, -.205f, .008f, .0012f, .002f, 1}}),
      makeRibbon({{-.094f, .138f, -.064f, .011f, .008f, 1},
                  {-.108f, .060f, -.060f, .009f, .007f, 1},
                  {-.110f, -.040f, -.040f, .005f, .005f, 1},
                  {-.096f, -.140f, -.016f, .0012f, .0025f, 1}}),
      makeRibbon({{.098f, .155f, -.045f, .013f, .009f, 1},
                  {.112f, .085f, -.040f, .011f, .008f, 1},
                  {.128f, -.020f, -.020f, .007f, .006f, 1},
                  {.138f, -.120f, .005f, .002f, .003f, 1}}),
      makeRibbon({{.092f, .130f, -.062f, .010f, .008f, 1},
                  {.104f, .045f, -.055f, .008f, .007f, 1},
                  {.106f, -.055f, -.032f, .004f, .004f, 1},
                  {.094f, -.150f, -.006f, .0012f, .0025f, 1}}),
      /* two cheek-framing curtains (inner |x| >= .080), tapered shoulder locks */
      makeRibbon({{.102f, .130f, -.038f, .024f, .015f, 0},
                  {.108f, .018f, -.042f, .022f, .014f, 0},
                  {.100f, -.090f, -.028f, .015f, .010f, 0},
                  {.088f, -.195f, -.002f, .003f, .005f, 0}}),
      makeRibbon({{-.102f, .130f, -.038f, .024f, .015f, 0},
                  {-.108f, .018f, -.042f, .022f, .014f, 0},
                  {-.100f, -.090f, -.028f, .015f, .010f, 0},
                  {-.088f, -.195f, -.002f, .003f, .005f, 0}}),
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
      PES(makeSphere(.018f, 8, 6), {.176f, -.024f, .144f}, kZero, {1.15f, .85f, .90f}),
      /* w16: 4 fine tapered stray wind strands layered over the heavy locks;
         thin (2-6mm roots) and curled tips break the crown/wind silhouette
         without crossing the eye/brow plane (all outside |x|>=.09 or y>=.17) */
      makeRibbon({{-.050f, .222f, -.022f, .006f, .004f, 1},
                  {.030f, .238f, -.032f, .005f, .0035f, 1},
                  {.115f, .228f, -.020f, .003f, .0025f, 1},
                  {.185f, .195f, .000f, .0010f, .0012f, 1}}),
      makeRibbon({{.040f, .205f, -.052f, .006f, .004f, 1},
                  {.125f, .188f, -.036f, .005f, .0035f, 1},
                  {.205f, .160f, -.006f, .003f, .0025f, 1},
                  {.270f, .128f, .022f, .0009f, .0012f, 1}}),
      makeRibbon({{.088f, .145f, -.030f, .006f, .004f, 1},
                  {.160f, .112f, -.010f, .004f, .003f, 1},
                  {.225f, .074f, .018f, .002f, .002f, 1},
                  {.268f, .042f, .040f, .0008f, .0010f, 1}}),
      makeRibbon({{-.100f, .168f, .020f, .005f, .004f, 1},
                  {-.140f, .102f, .048f, .004f, .003f, 1},
                  {-.158f, .020f, .072f, .002f, .002f, 1},
                  {-.142f, -.052f, .086f, .0008f, .0010f, 1}})}),
      hairMat, headPiv);
  add("hairTie", P(makeTorus(.024f, .006f, 10, 5), {.022f, .050f, .112f}),
      leatherMat, headPiv);

  /* 11. Hood: small open shoulder-cape cone BEHIND the neck (coatMat),
   * tilted back so the whole cone stays at z >= -0.045 (face plane ~-.109). */
  add("hood", PE(makeCone(.16f, .20f, 12, true), {0.f, .07f, .14f}, {.45f, 0.f, 0.f}),
      coatMat, headPiv);

  /* 12. Soft wrapped red scarf (scarfMat): three slimmer tilted neck wrap
   * rings sitting BELOW the chin (top y ~-.035) so the jaw/mouth read, plus
   * a tapered front fold (no blocky bowtie knot); streaming tails start
   * inside the wrap with ~0 joint gap. */
  add("scarfWrap", merged({
      PES(makeTorus(.092f, .021f, 16, 6), {0.f, -.056f, -.025f}, {.16f, 0.f, 0.f}, {1.06f, 1.f, .85f}),
      PES(makeTorus(.088f, .018f, 14, 5), {0.f, -.074f, -.022f}, {.24f, -.04f, 0.f}, {1.04f, 1.f, .84f}),
      PES(makeTorus(.084f, .013f, 14, 5), {0.f, -.090f, -.020f}, {.30f, .04f, 0.f}, {1.03f, 1.f, .82f}),
      makeRibbon({{-.055f, -.060f, -.090f, .012f, .007f, 1},
                  {-.010f, -.074f, -.098f, .016f, .007f, 1},
                  {.035f, -.084f, -.094f, .011f, .006f, 1},
                  {.060f, -.076f, -.086f, .003f, .0035f, 1}}),
      PE(makeBox(.038f, .016f, .012f), {-.028f, -.076f, -.092f}, {.10f, -.08f, -.06f})}),
      scarfMat, headPiv);

  /* 13. w16: two FLOWING tapered red scarf tails (scarfMat) flying LEFT
   * (figure +X -> screen left at courtyard yaw 2.85), replacing v20's stiff
   * straight horizontal wings with multi-station S-waves, pinched cloth folds
   * and forked pointed tips (makeClothStrip). Upper tail reaches .425m, lower
   * tail drops to dy = -.318 with a dark gap between them; both roots stay
   * inside scarfWrap and both ribbons catch the warm fire-facing rim light. */
  const Vec3 scarfPiv{0.075f, 1.462f, -0.025f};
  f.scarfTail = add("scarfTail", merged({
      /* upper streaming tail: dip -> lifted crest -> dip -> pointed tip */
      makeClothStrip({{.000f, -.006f,  .000f, .018f, .0055f},
                      {.068f, -.029f, -.020f, .017f, .0050f},
                      {.145f, -.017f, -.047f, .015f, .0045f},
                      {.225f, -.043f, -.076f, .013f, .0040f},
                      {.305f, -.025f, -.100f, .010f, .0032f},
                      {.375f, -.056f, -.119f, .006f, .0024f},
                      {.425f, -.080f, -.132f, .0015f, .0014f}}),
      /* forked upper wisp peeling off the second crest */
      makeClothStrip({{.275f, -.030f, -.092f, .0065f, .0028f},
                      {.335f, -.008f, -.113f, .0045f, .0021f},
                      {.390f, -.019f, -.131f, .0012f, .0012f}}),
      /* lower drooping tail: two soft shoulders + wind curl */
      makeClothStrip({{.006f, -.058f,  .006f, .017f, .0052f},
                      {.072f, -.092f, -.021f, .016f, .0048f},
                      {.142f, -.139f, -.050f, .014f, .0043f},
                      {.206f, -.166f, -.074f, .012f, .0038f},
                      {.264f, -.222f, -.098f, .009f, .0030f},
                      {.315f, -.266f, -.117f, .006f, .0023f},
                      {.352f, -.318f, -.129f, .0014f, .0014f}}),
      /* narrow lower trailing thread (forked hem) */
      makeClothStrip({{.228f, -.178f, -.080f, .0052f, .0022f},
                      {.292f, -.203f, -.108f, .0034f, .0017f},
                      {.344f, -.236f, -.126f, .0010f, .0010f}})}),
      scarfMat, scarfPiv);

  /* 14. Arms: tapered dark charcoal upper sleeves + coatMat forearm
   * outer tone, small shoulder caps, dark gauntlet cuffs. */
  auto armMesh = [&] {
    return merged({
        P(makeCylinder(.046f, .037f, .27f, 12), {0.f, -.135f, 0.f}),
        PES(makeSphere(.056f, 12, 10), {0.f, .002f, 0.f}, kZero, {.90f, .78f, .98f})});
  };
  auto elbowMesh = [&] {
    return merged({
        P(makeCylinder(.035f, .029f, .24f, 12), {0.f, -.12f, 0.f}),
        PES(makeSphere(.040f, 10, 8), {0.f, -.005f, 0.f}, kZero, {.95f, .90f, .95f}),
        PES(makeSphere(.037f, 10, 8), {0.f, -.258f, 0.f}, kZero, {.85f, 1.18f, .90f})});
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

  /* 15. Slender dark iron sword held in the screen-right (-X, left) hand
   * like p3_heroine/ref1, angled ~33 deg down-right so the full blade clears
   * the coat and boots. swordSpace() pre-rotates rest-pose sword geometry by
   * Rx(-.55)*Rz(-.58)*Rx(.10) into the left-elbow frame so all four sword
   * parts still ride elbowLMat unchanged (deterministic, pose-following).
   * Tapered .038 -> .002m blade ~.78m with a thin mat18 metal edge glint and
   * a small brass crossguard; pommel-to-tip ~.86m, tip ~.21m above ground. */
  if (withSword) {
    auto swordSpace = [&](const Mesh& m) {
      return P(transformed(transformed(m, kZero, {.10f, 0.f, -.58f}, kOne),
                           kZero, {-.55f, 0.f, 0.f}, kOne), {0.f, -.29f, 0.f});
    };
    add("swordBlade", swordSpace(merged({
            /* tapered dark iron blade, flat faces facing camera */
            makeRibbon({{0.f, -.095f, -.004f, .019f, .0060f, 0},
                        {0.f, -.340f, -.004f, .016f, .0055f, 0},
                        {0.f, -.620f, -.004f, .011f, .0045f, 0},
                        {0.f, -.780f, -.004f, .0012f, .0020f, 0}})})),
        darkMat, elbLP);
    add("swordEdge", swordSpace(makeRibbon({
            {.016f, -.105f, -.011f, .0030f, .0018f, 0},
            {.013f, -.340f, -.010f, .0026f, .0016f, 0},
            {.008f, -.600f, -.009f, .0020f, .0014f, 0},
            {.001f, -.765f, -.006f, .0005f, .0008f, 0}})),
        metalMat, elbLP);
    add("swordFitting", swordSpace(merged({
            P(makeSphere(.020f, 10, 8), {0.f, .062f, 0.f}),
            P(makeBox(.024f, .016f, .022f), {0.f, -.090f, -.002f})})),
        brassMat, elbLP);
    add("swordGuard", swordSpace(merged({
            P(makeBox(.132f, .016f, .024f), {0.f, -.080f, -.002f}),
            PE(makeBox(.016f, .036f, .018f), {-.060f, -.068f, -.002f}, {0.f, 0.f, -.22f}),
            PE(makeBox(.016f, .036f, .018f), {.060f, -.068f, -.002f}, {0.f, 0.f, .22f})})),
        brassMat, elbLP);
    add("swordGrip", swordSpace(merged({
            P(makeCylinder(.013f, .014f, .115f, 10), {0.f, -.008f, 0.f}),
            P(makeTorus(.015f, .0035f, 10, 5), {0.f, -.040f, 0.f})})),
        leatherMat, elbLP);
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
        PE(makeBox(.108f, .012f, .008f), {0.f, -.175f, -.050f}, {0.f, .06f, .10f}),
        /* w16 two angled thigh straps + rear gusset seam */
        PE(makeBox(.112f, .011f, .008f), {0.f, -.255f, -.051f}, {0.f, .05f, -.12f}),
        PE(makeBox(.100f, .010f, .008f), {0.f, -.320f, -.049f}, {0.f, .04f, .08f}),
        makeRibbon({{.056f, -.020f, .004f, .0028f, .0022f, 0},
                    {.058f, -.180f, .006f, .0026f, .0020f, 0},
                    {.050f, -.340f, .004f, .0012f, .0015f, 0}})});
  };
  auto bootTrim = [&] {
    return merged({
        makeRibbon({{0.f, -.030f, -.050f, .0045f, .003f, 0},
                    {0.f, -.210f, -.044f, .0045f, .003f, 0},
                    {0.f, -.390f, -.046f, .0035f, .003f, 0}}),
        PE(makeBox(.088f, .011f, .008f), {0.f, -.165f, -.045f}, {0.f, .05f, -.10f}),
        /* w16 instep + ankle straps, cleanly above the sole */
        PE(makeBox(.082f, .010f, .008f), {0.f, -.285f, -.040f}, {0.f, .04f, .09f}),
        PE(makeBox(.074f, .010f, .008f), {0.f, -.365f, -.044f}, {0.f, .03f, -.08f})});
  };
  auto bootTopBuckle = [&] {
    return merged({
        P(makeBuckle(.026f, .020f, .009f, .004f), {0.f, -.072f, -.060f}),
        P(makeSphere(.0042f, 6, 5), {-.054f, -.255f, -.056f}),
        P(makeSphere(.0042f, 6, 5), {.054f, -.255f, -.056f})});
  };
  auto bootBuckle = [&] {
    return merged({
        P(makeBuckle(.026f, .020f, .009f, .004f), {0.f, -.066f, -.057f}),
        P(makeSphere(.0038f, 6, 5), {-.042f, -.285f, -.046f}),
        P(makeSphere(.0038f, 6, 5), {.042f, -.285f, -.046f})});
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
   * hips/legs stay on `base`, giving a hip/shoulder counter-twist. A small
   * constant Rz(+/-.09) abducts the sleeves off the cinched waist so a
   * visible gap breaks the rectangular torso/sleeve silhouette at 768x432. */
  const Mat4 armLMat = base * upper * T(armLP) * Rx(p.armSwingL + .18f) * Rz(-.09f);
  const Mat4 armRMat = base * upper * T(armRP) * Rx(p.armSwingR - .04f) * Rz(.09f);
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
    else if (nm == "elbowL" || nm == "cuffL" || nm == "gloveL" || nm == "fingersL" ||
             nm == "swordBlade" || nm == "swordEdge" || nm == "swordFitting" ||
             nm == "swordGuard" || nm == "swordGrip")
      dst = elbowLMat; /* sword rides the screen-right (-X) left-elbow frame */
    else if (nm == "elbowR" || nm == "cuffR" || nm == "gloveR" || nm == "fingersR") dst = elbowRMat;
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
