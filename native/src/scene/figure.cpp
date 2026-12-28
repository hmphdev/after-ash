#include "scene/figure.hpp"

#include <utility>

/* Figure-local space: origin at ground under the pelvis, +Y up, front = -Z
 * (boots toe -Z, backpack +Z), height ~1.72m. Every part's geometry is built
 * relative to its own pivot (FigurePart::pivot, in figure space); poseFigure
 * supplies the world matrix, so a part-local point v lands at
 * pivot + R*v in figure space.
 *
 * Proportions (slim explorer, ~52% legs): hip pivot y=0.88, knee y=0.46,
 * head r=0.099 centred y~1.615 (top ~1.72), shoulder pivots x=+/-0.195.
 * Facing -Z with +Y up, the figure's left is -X (forward x up = +X = right),
 * so the scarf tail sweeps to +X/-Z around the right shoulder (v11).
 *
 * Joint sign conventions (all joint rotations are about +X):
 *   Rx(+a) maps (0,-1,0) -> (0,-cos a,-sin a): a downward-pointing limb
 *   swings FORWARD (-Z). So legSwing/armSwing > 0 = limb forward, and
 *   elbowL/elbowR > 0 flexes the forearm forward.
 *   kneeL/kneeR share the axis: > 0 swings the shin forward
 *   (hyperextension), so knee FLEXION is a NEGATIVE angle.
 *   scarfSway > 0 droops the tail tip further down; < 0 lifts it.
 *   Elbow/knee angles are relative to their parent joint; arm/leg swings
 *   are absolute in figure space. Yaw: front dir = (-sin yaw, 0, -cos yaw).
 *
 * Assumed primitive conventions (geometry.hpp: "centered, +Y up"):
 * cylinder/cone axis +Y (cone apex +Y), torus ring in XY plane (axis Z),
 * so flat-lying tori are rotated X by ~pi/2.
 */

namespace aa {
namespace {
constexpr float kPi = 3.14159265f;
const Vec3 kZero{0.f, 0.f, 0.f};
const Vec3 kOne{1.f, 1.f, 1.f};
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

  /* Shared pivots (figure space). Legs are long: hip 0.88, knee 0.46,
   * sole bottom 0.00 with the leg straight. */
  const Vec3 torsoPiv{0.f, 0.98f, 0.f};   /* skirt, torso, belt, buckle */
  const Vec3 packPiv{0.f, 1.02f, 0.f};    /* pack, canteen */
  const Vec3 headPiv{0.f, 1.50f, 0.f};    /* head, hair, hood, scarfWrap */
  const Vec3 armLP{-0.195f, 1.40f, 0.f}, armRP{0.195f, 1.40f, 0.f};
  const Vec3 elbLP{-0.195f, 1.145f, 0.f}, elbRP{0.195f, 1.145f, 0.f};
  const Vec3 legLP{-0.082f, 0.88f, 0.f}, legRP{0.082f, 0.88f, 0.f};
  const Vec3 kneeLP{-0.082f, 0.46f, 0.f}, kneeRP{0.082f, 0.46f, 0.f};

  /* Coat skirt: open tapered shell from the waist (~1.02) flaring to
   * mid-thigh (~0.68) over the hips. */
  add("skirt", PES(makeCylinder(.135f, .19f, .34f, 14, true), {0.f, -.13f, 0.f}, kZero, {1.15f, 1.f, .82f}),
      coatMat, torsoPiv);

  /* Torso (one merged coat mesh): tapered elliptical chest, narrower
   * waist/hips, a shoulder dome with small shoulder caps, a short flared
   * collar at the neck, a thin chest placket and a continuation strip
   * down the skirt front (tilted to hug the cone slope so the open
   * skirt reads from the front). No sideways shoulder bar.
   * Chest x-radii: ~0.172 top, ~0.137 at the waist. */
  add("torso", merged({
          PES(makeCylinder(.148f, .118f, .36f, 14), {0.f, .22f, 0.f}, kZero, {1.16f, 1.f, .78f}),
          PES(makeCylinder(.118f, .128f, .18f, 14), {0.f, -.03f, 0.f}, kZero, {1.18f, 1.f, .80f}),
          PES(makeSphere(.148f, 14, 10), {0.f, .39f, 0.f}, kZero, {1.16f, .45f, .78f}),
          PES(makeSphere(.055f, 10, 8), {-.128f, .405f, 0.f}, kZero, {.95f, .8f, .95f}),
          PES(makeSphere(.055f, 10, 8), {.128f, .405f, 0.f}, kZero, {.95f, .8f, .95f}),
          PES(makeCylinder(.088f, .062f, .075f, 12), {0.f, .44f, 0.f}, kZero, {1.08f, 1.f, .88f}),
          PE(makeBox(.052f, .32f, .02f), {0.f, .21f, -.104f}, {-.06f, 0.f, 0.f}),
          PE(makeBox(.052f, .28f, .018f), {0.f, -.16f, -.132f}, {.13f, 0.f, 0.f})}),
      coatMat, torsoPiv);

  /* Belt (v14): dark cloth/leather waist band + two dark keeper straps,
   * moved from leatherMat to darkMat so the waist is the darkest of the
   * torso's luminance bands. The torus ring already lies in XZ (flat,
   * axis +Y), so no X rotation — only an elliptical squash. The warm
   * leather hip pouches are now their own part, and the brass buckle
   * stays separate. */
  add("belt", merged({
          PES(makeTorus(.115f, .022f, 16, 6), {0.f, .045f, 0.f}, kZero, {1.07f, 1.f, .76f}),
          PE(makeBox(.042f, .15f, .018f), {-.088f, -.012f, -.098f}, {0.f, .22f, 0.f}),
          PE(makeBox(.042f, .15f, .018f), {.088f, -.012f, -.098f}, {0.f, -.22f, 0.f})}),
      darkMat, torsoPiv);

  /* Warm leather hip pouches (split out of belt so darkMat covers the
   * waistband while the pouches keep a warmer mid-tone band). */
  add("pouches", merged({
          P(makeBox(.07f, .09f, .05f), {-.14f, .02f, -.005f}),
          P(makeBox(.07f, .09f, .05f), {.14f, .02f, -.005f}),
          P(makeBox(.058f, .078f, .046f), {-.105f, -.005f, -.082f}),
          P(makeBox(.062f, .018f, .050f), {-.105f, .034f, -.086f})}),
      leatherMat, torsoPiv);

  /* Buckle sits proud of the belt front (belt front surface z ~ -.089,
   * torso front there ~ -.095): back face embedded, front face proud. */
  add("buckle", P(makeBox(.06f, .042f, .025f), {0.f, .045f, -.10f}),
      brassMat, torsoPiv);

  /* Layered dark vest + shoulder mantle (v14, darkMat): two front chest
   * panels flanking the coat placket, angled lapels framing the scarf, a
   * shoulder yoke, angled front shoulder tabs and two lower waist panels.
   * Coat mat stays visible as the central placket, side seams, sleeves
   * and skirt, so the torso shows >=3 distinct luminance bands (dark
   * vest/mantle/belt, mid-dark coat, warm leather pouches + brass buckle).
   * All slats are closed boxes seated proud of the elliptical chest
   * (x radii ~.172 top / .139 waist, z ~.115 / .094). */
  add("vest", merged({
          PE(makeBox(.082f, .32f, .028f), {-.072f, .255f, -.108f}, {0.f, .14f, 0.f}),
          PE(makeBox(.082f, .32f, .028f), {.072f, .255f, -.108f}, {0.f, -.14f, 0.f}),
          PE(makeBox(.048f, .18f, .020f), {-.050f, .335f, -.118f}, {0.f, .26f, -.10f}),
          PE(makeBox(.048f, .18f, .020f), {.050f, .335f, -.118f}, {0.f, -.26f, .10f}),
          P(makeBox(.37f, .075f, .20f), {0.f, .405f, -.015f}),
          PE(makeBox(.095f, .13f, .030f), {-.115f, .325f, -.085f}, {0.f, .32f, 0.f}),
          PE(makeBox(.095f, .13f, .030f), {.115f, .325f, -.085f}, {0.f, -.32f, 0.f}),
          PE(makeBox(.072f, .14f, .026f), {-.070f, .105f, -.092f}, {0.f, .14f, 0.f}),
          PE(makeBox(.072f, .14f, .026f), {.070f, .105f, -.092f}, {0.f, -.14f, 0.f})}),
      darkMat, torsoPiv);

  /* Backpack at +Z, high and snug on the back: body, bedroll across the
   * top, front flap with slim straps. */
  add("pack", merged({
          P(makeBox(.24f, .34f, .12f), {0.f, .10f, .17f}),
          PE(makeCylinder(.045f, .045f, .26f, 10), {0.f, .295f, .17f}, {0.f, 0.f, kPi / 2}),
          P(makeBox(.25f, .13f, .02f), {0.f, .15f, .237f}),
          P(makeBox(.028f, .28f, .012f), {-.06f, .09f, .25f}),
          P(makeBox(.028f, .28f, .012f), {.06f, .09f, .25f})}),
      packMat, packPiv);

  /* Canteen (metal only) hanging beside the pack at the right hip. */
  add("canteen", merged({
          P(makeCylinder(.035f, .04f, .11f, 10), {.185f, -.06f, .12f}),
          P(makeCylinder(.015f, .015f, .03f, 8), {.185f, .005f, .12f})}),
      metalMat, packPiv);

  /* Dark cloak/cape panel (dark cloth) from the shoulders down to mid-calf
   * behind the torso, tapering slightly outward (.39 shoulder band -> .46
   * hem) and draping back over the pack (+Z). v14: the lower fall is split
   * into two gently V-folded panels (Rz +/- .06) with two inner lining
   * strips along the front edges, so differing facet normals break up the
   * flat slab read and the layered dark lining shows from 3/4 yaws. Built
   * from closed thin slabs so it reads from any yaw with single-sided dark
   * cloth. Every vertex stays at figure z >= +.04 (behind torso/hair/face,
   * so no occlusion from a front-low camera) and figure y >= .39 (well
   * clear of the boots and ground). Shares torsoPiv: static with the coat.
   * One part, darkMat. */
  add("cloak", merged({
          P(makeBox(.39f, .055f, .18f), {0.f, .43f, .13f}),
          PE(makeBox(.38f, .24f, .026f), {0.f, .30f, .29f}, {-.55f, 0.f, 0.f}),
          PE(makeBox(.23f, .78f, .024f), {-.115f, -.19f, .40f}, {-.05f, 0.f, .06f}),
          PE(makeBox(.23f, .78f, .024f), {.115f, -.19f, .40f}, {-.05f, 0.f, -.06f}),
          PE(makeBox(.055f, .72f, .018f), {-.20f, -.17f, .365f}, {-.05f, 0.f, .06f}),
          PE(makeBox(.055f, .72f, .018f), {.20f, -.17f, .365f}, {-.05f, 0.f, -.06f})}),
      darkMat, torsoPiv);

  /* Head group shares pivot (0,1.50,0): skin (with a tiny nose wedge
   * proud of the face front), hair mass, coat hood cape.
   * Head sphere r=0.099 scaled (0.92,1.08,0.95) centred +0.115:
   * top at figure y ~1.722, face front at z ~-0.094. */
  add("head", merged({
          P(makeCylinder(.042f, .052f, .16f, 10), {0.f, -.03f, 0.f}),
          PES(makeSphere(.099f, 14, 12), {0.f, .115f, 0.f}, kZero, {.92f, 1.08f, .95f}),
          PE(makeCone(.012f, .026f, 6), {0.f, .10f, -.095f}, {-1.5708f, 0.f, 0.f})}),
      skinMat, headPiv);

  /* Hair: crown sphere offset up/back (top just above the head top),
   * a fringe of three overlapping flattened tiles seated ON the head
   * ellipsoid surface (head sphere r=0.099 at (0,+0.115,0) scaled
   * (0.92,1.08,0.95) => radii (0.0911,0.1069,0.0941); ellipsoid front
   * z(x,y) = -rz*sqrt(1-(x/rx)^2-((y-.115)/ry)^2)). v10: centre tile
   * widened to .088 wide and all three tiles flattened (thinner, Rx
   * .12/.18) so the wider tiles stay proud of the curved forehead
   * with no sample in the eye zone (y +.07..+.115, |x| < .06):
   * front-face bottom edges at y >= +.112, lowest proud fringe sample
   * y >= +.115. (Widening the old .34-tilt tile instead put its
   * bottom-face samples at y .113-.115 proud inside that zone.)
   * Front side-curtains (.055x.340x.045 at x +/-0.0855 (z -.038) --
   * the task's +/-0.082 would put the inner edge at |x|=.0545, inside
   * the clear central face, so centres sit .0035 further out; inner
   * edge |x| >= .058, front face z ~-.060 at centre height, Rx .05)
   * frame the cheeks/jaw from a front-low camera, spanning y +.081..-.261
   * and overlapping the upper locks (front z ~-0.081, y -0.002..+0.152,
   * inner |x| ~0.059), the cheek panels (x +/-0.086, inner |x| ~0.064,
   * front z ~-0.074, to y -0.181) and the lower locks (x +/-0.086,
   * front z ~-0.043, silhouette to y -0.246, tip spheres y ~-0.215).
   * v11: a tapered lower cheek lock per side (.044x.18x.042 at
   * +/-0.0805, -.17, -.052, Rx +.10) pushes the lower curtain forward
   * to z ~-.082 at the jaw (inner |x| >= .0585, y -.262..-.078), and a
   * thin dark brow bar (.11x.014x.010 at 0, +.123, -.095) sits proud
   * of the forehead just above the eye zone (lower edge y +.116; at
   * y +.095 it would violate eye zone y +.07..+.115 |x|<.06).
   * v12: three thin dark strand locks frame the cheeks/jaw — two long
   * .018x.24x.022 cheek strands at x +/-0.079 (Rx +.06, Rz +/-0.08,
   * front z ~-.081, y -.205..+.035, inner |x| >= .0604) and one short
   * .016x.16x.018 right jaw wisp at (+.078, -.145, -.080) (Rx +.08,
   * Rz -.09, inner |x| >= .0628). They stop below y +.07 so the eye
   * zone is untouched, and stay outside |x| .058 in the lower face.
   * No hair is proud in the eye zone nor the central lower face
   * (y < +0.07, |x| < 0.058). Back panel unchanged. One part, head
   * pivot. */
  add("hair", merged({
          PES(makeSphere(.104f, 14, 12), {0.f, .122f, .040f}, kZero, {.96f, 1.02f, .98f}),
          PE(makeBox(.088f, .062f, .050f), {0.f, .147f, -.074f}, {.12f, 0.f, 0.f}),
          PE(makeBox(.072f, .070f, .046f), {-.050f, .152f, -.062f}, {.18f, .52f, 0.f}),
          PE(makeBox(.072f, .070f, .046f), {.050f, .152f, -.062f}, {.18f, -.52f, 0.f}),
          PE(makeBox(.110f, .014f, .010f), {0.f, .123f, -.095f}, kZero),
          PE(makeBox(.055f, .340f, .045f), {-.0855f, -.090f, -.038f}, {.05f, 0.f, 0.f}),
          PE(makeBox(.055f, .340f, .045f), {.0855f, -.090f, -.038f}, {.05f, 0.f, 0.f}),
          PE(makeBox(.044f, .180f, .042f), {-.0805f, -.170f, -.052f}, {.10f, 0.f, 0.f}),
          PE(makeBox(.044f, .180f, .042f), {.0805f, -.170f, -.052f}, {.10f, 0.f, 0.f}),
          PE(makeBox(.040f, .150f, .045f), {-.086f, .075f, -.046f}, {-.10f, .18f, -.03f}),
          PE(makeBox(.040f, .150f, .045f), {.086f, .075f, -.046f}, {-.10f, -.18f, .03f}),
          PE(makeBox(.054f, .250f, .048f), {-.086f, -.120f, -.016f}, {-.02f, 0.f, .02f}),
          PE(makeBox(.054f, .250f, .048f), {.086f, -.120f, -.016f}, {-.02f, 0.f, -.02f}),
          PE(makeBox(.045f, .235f, .045f), {-.086f, -.062f, -.044f}, {-.06f, 0.f, 0.f}),
          PE(makeBox(.045f, .235f, .045f), {.086f, -.062f, -.044f}, {-.06f, 0.f, 0.f}),
          PES(makeSphere(.030f, 10, 8), {-.086f, -.215f, -.008f}, kZero, {.85f, 1.f, .9f}),
          PES(makeSphere(.030f, 10, 8), {.086f, -.215f, -.008f}, kZero, {.85f, 1.f, .9f}),
          PE(makeBox(.018f, .240f, .022f), {-.079f, -.085f, -.070f}, {.06f, 0.f, .08f}),
          PE(makeBox(.018f, .240f, .022f), {.079f, -.085f, -.070f}, {.06f, 0.f, -.08f}),
          PE(makeBox(.016f, .160f, .018f), {.078f, -.145f, -.080f}, {.08f, 0.f, -.09f}),
          PE(makeBox(.15f, .10f, .045f), {0.f, .050f, .088f}, {.12f, 0.f, 0.f}),
          PE(makeBox(.15f, .095f, .042f), {.008f, -.045f, .098f}, {.20f, 0.f, .04f}),
          PE(makeBox(.15f, .09f, .04f), {-.006f, -.148f, .104f}, {.28f, 0.f, -.03f}),
          PES(makeSphere(.055f, 12, 8), {-.006f, -.178f, .108f}, kZero, {1.35f, .52f, .5f})}),
      hairMat, headPiv);

  /* Subtle dark brow/nose-side shadow wedges + thin sideburn locks (v14,
   * darkMat, headPiv) to give the pale face plane some structure at larger
   * scales. All samples stay OUTSIDE the protected face zones: the brow
   * wedges' lowest edge is y >= +.1177 (> eye zone top +.115), while the
   * nose-side shadows and sideburns keep inner |x| >= .0625 (> eye zone
   * .060 and central lower face .058). Dense-zone sampling stays 0. */
  add("faceDetail", merged({
          PE(makeBox(.046f, .012f, .008f), {-.026f, .126f, -.096f}, {0.f, 0.f, .10f}),
          PE(makeBox(.046f, .012f, .008f), {.026f, .126f, -.096f}, {0.f, 0.f, -.10f}),
          PE(makeBox(.012f, .045f, .010f), {-.069f, .095f, -.075f}, {0.f, .10f, 0.f}),
          PE(makeBox(.012f, .045f, .010f), {.069f, .095f, -.075f}, {0.f, -.10f, 0.f}),
          PE(makeBox(.014f, .125f, .016f), {-.076f, .040f, -.078f}, {0.f, .10f, .05f}),
          PE(makeBox(.014f, .125f, .016f), {.076f, .040f, -.078f}, {0.f, -.10f, -.05f})}),
      darkMat, headPiv);

  /* Hood: small open shoulder-cape cone BEHIND the neck, tilted back.
   * At rest the whole cone stays at z >= -0.048 in figure space
   * (face plane ~-0.091, nose tip ~-0.108), so the face is fully
   * exposed from front and 3/4 views; lowest rim at figure y ~1.41,
   * behind the scarf wrap. */
  add("hood", PE(makeCone(.16f, .20f, 12, true), {0.f, .07f, .14f}, {.45f, 0.f, 0.f}),
      coatMat, headPiv);

  /* Scarf wrap: slim slightly-tilted torus (tube r 0.036, ring flat in
   * XZ) high and forward around the neck so the red frames the jaw
   * from a front-low camera, + a narrow angled drape down the chest. */
  add("scarfWrap", merged({
          PES(makeTorus(.095f, .036f, 16, 6), {0.f, -.035f, -.020f}, {.16f, 0.f, 0.f}, {1.08f, 1.f, .85f}),
          PE(makeBox(.075f, .26f, .024f), {.032f, -.205f, -.112f}, {-.05f, 0.f, .02f})}),
      scarfMat, headPiv);

  /* Scarf tail: two ends of the wrapped scarf in one mesh. v14: widths
   * widened ~1.25x (.09/.075/.055 -> .11/.09/.068) so the red ribbon stays
   * >=8px wide at the 360px courtyard scale; box positions and Euler
   * angles are untouched, so joint gaps stay <=.01 and the streaming
   * direction/dy are preserved. Box 0 is the short back-hanging end
   * (+Z, Rx .71/Ry .53) so the ridge companion still shows red down the
   * back; boxes 1-2 are the long streaming end sweeping around the
   * figure's RIGHT side (+X, since facing -Z) and down its front-right,
   * so at hero courtyard yaw 2.85 the red streams LEFT and down on screen.
   * `scarfSway` still adds Rx. */
  f.scarfTail = add("scarfTail", merged({
                      PE(makeBox(.11f, .02f, .211f), {.0711f, -.0897f, .0828f}, {.7078f, .5308f, 0.f}),
                      PE(makeBox(.09f, .02f, .2525f), {.175f, -.0918f, -.0562f}, {.7455f, 2.4503f, 0.f}),
                      PE(makeBox(.068f, .02f, .1815f), {.224f, -.2717f, -.178f}, {1.1438f, -3.0008f, 0.f})}),
                    scarfMat, {-.10f, 1.465f, .10f});

  /* Arms: slim coat sleeves + small shoulder pads; elbow group adds
   * forearm and a small gloved hand (coat mat, one material per part). */
  auto armMesh = [&] {
    return merged({
        P(makeCylinder(.048f, .042f, .27f, 12), {0.f, -.135f, 0.f}),
        PES(makeSphere(.062f, 12, 10), {0.f, .002f, 0.f}, kZero, {.88f, .78f, .98f})});
  };
  auto elbowMesh = [&] {
    return merged({
        P(makeCylinder(.04f, .034f, .24f, 12), {0.f, -.12f, 0.f}),
        PES(makeSphere(.045f, 10, 8), {0.f, -.005f, 0.f}, kZero, {.95f, .9f, .95f}),
        PES(makeSphere(.041f, 10, 8), {0.f, -.258f, 0.f}, kZero, {.85f, 1.18f, .9f})});
  };
  f.armL = add("armL", armMesh(), coatMat, armLP);
  f.armR = add("armR", armMesh(), coatMat, armRP);
  f.elbowL = add("elbowL", elbowMesh(), coatMat, elbLP);
  f.elbowR = add("elbowR", elbowMesh(), coatMat, elbRP);

  /* Dark sleeve cuffs (v14, darkMat) riding the elbow frames: a flared
   * wrist torus + a short dark gauntlet sleeve over the cuff/hand joint,
   * breaking up the flat coat forearm into a layered dark wrist band. */
  auto cuffMesh = [&] {
    return merged({
        P(makeTorus(.040f, .011f, 12, 6), {0.f, -.205f, 0.f}),
        P(makeCylinder(.041f, .038f, .095f, 12), {0.f, -.215f, 0.f})});
  };
  add("cuffL", cuffMesh(), darkMat, elbLP);
  add("cuffR", cuffMesh(), darkMat, elbRP);

  /* Sword in the right hand, point DOWN: four single-material parts
   * sharing the elbowR frame. Geometry is relative to that pivot (hand
   * at y=-.258): leather grip through the fist, wide brass guard +
   * pommel, dark crossguard with quillon tips for a crisp 360px read,
   * and a slightly longer/thinner blade (~.69m incl. tip) tilting
   * forward .18 rad so it catches light clear of the leg silhouette. */
  if (withSword) {
    add("swordBlade", merged({
            PE(makeBox(.032f, .58f, .014f), {0.f, -.64f, -.055f}, {.18f, 0.f, 0.f}),
            PES(makeCone(.022f, .11f, 4), {0.f, -.979f, -.117f}, {kPi + .18f, 0.f, 0.f}, {1.f, 1.f, .45f})}),
        metalMat, elbRP);
    add("swordFitting", merged({
            PE(makeBox(.13f, .024f, .036f), {0.f, -.33f, -.018f}, {.10f, 0.f, 0.f}),
            P(makeSphere(.026f, 10, 8), {0.f, -.205f, -.004f})}),
        brassMat, elbRP);
    add("swordGuard", merged({
            PE(makeBox(.17f, .022f, .030f), {0.f, -.342f, -.022f}, {.10f, 0.f, 0.f}),
            PE(makeBox(.022f, .048f, .022f), {-.080f, -.342f, -.022f}, {.10f, 0.f, 0.f}),
            PE(makeBox(.022f, .048f, .022f), {.080f, -.342f, -.022f}, {.10f, 0.f, 0.f})}),
        darkMat, elbRP);
    add("swordGrip", PE(makeCylinder(.015f, .015f, .105f, 10), {0.f, -.27f, -.006f}, {.10f, 0.f, 0.f}),
        leatherMat, elbRP);
  }

  /* Legs: slim dark-cloth thigh, shin under the knee pivot, and a
   * knee-high boot sharing the knee pivot so it follows shin rotation
   * exactly. Boot shaft runs from just below the knee (figure y ~0.43)
   * down the shin to the ankle; the sole bottom lands at figure y=0
   * with the leg straight (knee 0.46 + sole bottom -.46 local). */
  auto legMesh = [&] { return PES(makeCylinder(.06f, .047f, .42f, 12), {0.f, -.21f, 0.f}, kZero, {1.f, 1.f, .92f}); };
  auto shinMesh = [&] {
    return merged({
        P(makeCylinder(.046f, .033f, .36f, 12), {0.f, -.19f, 0.f}),
        PES(makeSphere(.047f, 12, 10), {0.f, -.01f, 0.f}, kZero, {1.f, .85f, .95f})});
  };
  auto bootMesh = [&] {
    return merged({
        P(makeCylinder(.052f, .04f, .37f, 12), {0.f, -.215f, 0.f}),
        PES(makeSphere(.042f, 12, 10), {0.f, -.40f, -.008f}, kZero, {.92f, .8f, 1.15f}),
        P(makeBox(.078f, .055f, .235f), {0.f, -.4225f, -.045f}),
        PES(makeSphere(.038f, 10, 8), {0.f, -.43f, -.135f}, kZero, {.98f, .62f, 1.f}),
        P(makeBox(.082f, .025f, .20f), {0.f, -.4475f, -.06f}),
        P(makeBox(.07f, .045f, .055f), {0.f, -.4375f, .058f}),
        /* dark-leather boot cuff: flared torus ring just below the knee
         * plus a short front strap tab to break up the straight shaft */
        P(makeTorus(.054f, .012f, 14, 6), {0.f, -.048f, 0.f}),
        P(makeBox(.022f, .042f, .012f), {0.f, -.066f, -.054f})});
  };
  f.legL = add("legL", legMesh(), darkMat, legLP);
  f.legR = add("legR", legMesh(), darkMat, legRP);
  f.kneeL = add("kneeL", shinMesh(), darkMat, kneeLP);
  f.kneeR = add("kneeR", shinMesh(), darkMat, kneeRP);
  add("bootL", bootMesh(), bootMat, kneeLP);
  add("bootR", bootMesh(), bootMat, kneeRP);

  return f;
}

std::vector<Mat4> poseFigure(const Figure& f, const Vec3& origin, float yaw, const Pose& p) {
  const int n = (int)f.parts.size();
  std::vector<Mat4> out((size_t)n, Mat4::identity());
  if (n == 0) return out;

  Vec3 o = origin;
  o.y += p.bobY;
  const Mat4 base = Mat4::fromTRS(o, Vec3(0.f, yaw, 0.f), Vec3(1.f, 1.f, 1.f));
  auto T = [](const Vec3& v) { return Mat4::fromTRS(v, Vec3(0, 0, 0), Vec3(1, 1, 1)); };
  auto Rx = [](float a) { return Mat4::fromTRS(Vec3(0, 0, 0), Vec3(a, 0, 0), Vec3(1, 1, 1)); };
  auto piv = [&](int idx, const Vec3& fb) {
    return (idx >= 0 && idx < n) ? f.parts[(size_t)idx].pivot : fb;
  };

  const Vec3 armLP = piv(f.armL, Vec3(-.195f, 1.40f, 0.f));
  const Vec3 armRP = piv(f.armR, Vec3(.195f, 1.40f, 0.f));
  const Vec3 elbLP = piv(f.elbowL, Vec3(-.195f, 1.145f, 0.f));
  const Vec3 elbRP = piv(f.elbowR, Vec3(.195f, 1.145f, 0.f));
  const Vec3 legLP = piv(f.legL, Vec3(-.082f, .88f, 0.f));
  const Vec3 legRP = piv(f.legR, Vec3(.082f, .88f, 0.f));
  const Vec3 kneeLP = piv(f.kneeL, Vec3(-.082f, .46f, 0.f));
  const Vec3 kneeRP = piv(f.kneeR, Vec3(.082f, .46f, 0.f));

  /* Geometry is pivot-relative, so a joint frame is base*T(pivot)*Rx(angle);
   * a child joint appends T(childPivot-parentPivot)*Rx(childAngle). */
  const Mat4 armLMat = base * T(armLP) * Rx(p.armSwingL);
  const Mat4 armRMat = base * T(armRP) * Rx(p.armSwingR);
  const Mat4 elbowLMat = armLMat * T(elbLP - armLP) * Rx(p.elbowL);
  const Mat4 elbowRMat = armRMat * T(elbRP - armRP) * Rx(p.elbowR);
  const Mat4 legLMat = base * T(legLP) * Rx(p.legSwingL);
  const Mat4 legRMat = base * T(legRP) * Rx(p.legSwingR);
  const Mat4 kneeLMat = legLMat * T(kneeLP - legLP) * Rx(p.kneeL);
  const Mat4 kneeRMat = legRMat * T(kneeRP - legRP) * Rx(p.kneeR);
  const Mat4 scarfTailMat = base * T(piv(f.scarfTail, Vec3(-.10f, 1.465f, .10f))) * Rx(p.scarfSway);

  for (int i = 0; i < n; ++i) {
    const FigurePart& part = f.parts[(size_t)i];
    const std::string& nm = part.name;
    Mat4& dst = out[(size_t)i];
    if (nm == "armL") dst = armLMat;
    else if (nm == "armR") dst = armRMat;
    else if (nm == "elbowL" || nm == "cuffL") dst = elbowLMat;
    else if (nm == "elbowR" || nm == "cuffR") dst = elbowRMat;
    else if (nm == "swordBlade" || nm == "swordFitting" || nm == "swordGuard" || nm == "swordGrip")
      dst = elbowRMat; /* sword rides the right-elbow frame unchanged */
    else if (nm == "legL") dst = legLMat;
    else if (nm == "legR") dst = legRMat;
    else if (nm == "kneeL" || nm == "bootL") dst = kneeLMat;
    else if (nm == "kneeR" || nm == "bootR") dst = kneeRMat;
    else if (nm == "scarfTail") dst = scarfTailMat;
    else dst = base * T(part.pivot); /* static in figure space */
  }
  return out;
}

} // namespace aa
