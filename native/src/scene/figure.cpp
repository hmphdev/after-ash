#include "scene/figure.hpp"
#include <span>

namespace aa {
namespace {
// Blender exports millimetres and signed normalized normals. Keep the packed
// data in the executable so the Android asset loader needs no file I/O.
enum Fabric { coat, wool, skin, hair, hide, pack, boot, steel, gold, silk,
              ivory, ink, rose, ochre, slate };
struct PackedVertex { int16_t x, y, z, nx, ny, nz; };
struct Batch {
  const char* joint;
  Fabric material;
  int16_t pivot[3];
  unsigned first, count, index, length;
};
#include "travelers.inc"
}

Figure buildFigure(int coatMat, int darkMat, int skinMat, int hairMat, int leatherMat,
                   int packMat, int bootMat, int metalMat, int brassMat, int scarfMat,
                   bool withSword) {
  const int palette[] = {coatMat, darkMat, skinMat, hairMat, leatherMat, packMat,
                         bootMat, metalMat, brassMat, scarfMat, 25, 26, 27, coatMat, scarfMat};
  const auto* vertices = withSword ? heroVertices : companionVertices;
  const auto* indices = withSword ? heroIndices : companionIndices;
  std::span<const Batch> batches = withSword ? std::span<const Batch>(heroBatches)
                                              : std::span<const Batch>(companionBatches);
  Figure f;
  f.parts.reserve(batches.size());
  for(const Batch& b : batches) {
    int index = int(f.parts.size());
    auto& part = f.parts.emplace_back();
    part.name = b.joint;
    part.material = palette[b.material];
    part.pivot = Vec3(b.pivot[0], b.pivot[1], b.pivot[2]) * .001f;
    Mesh& mesh = part.mesh;
    mesh.pos.reserve(b.count);
    mesh.nrm.reserve(b.count);
    mesh.uv.reserve(b.count);
    for(unsigned i=0; i<b.count; ++i) {
      auto& v = vertices[b.first+i];
      auto p = Vec3(v.x,v.y,v.z) * .001f;
      mesh.pos.push_back(p);
      mesh.nrm.push_back(Vec3(v.nx,v.ny,v.nz) / 32767.f);
      mesh.uv.emplace_back((p.x+p.z)*2.f, p.y*2.f);
    }
    mesh.idx.assign(indices+b.index, indices+b.index+b.length);
    if(part.name=="armL") f.armL=index;
    if(part.name=="armR") f.armR=index;
    if(part.name=="elbowL") f.elbowL=index;
    if(part.name=="elbowR") f.elbowR=index;
    if(part.name=="legL") f.legL=index;
    if(part.name=="legR") f.legR=index;
    if(part.name=="kneeL") f.kneeL=index;
    if(part.name=="kneeR") f.kneeR=index;
    if(part.name=="scarfTail") f.scarfTail=index;
  }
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
   * constant outward roll abducts the sleeves off the cinched waist so a
   * visible gap breaks the rectangular torso/sleeve silhouette at 768x432. */
  const Mat4 armLMat = base * upper * T(armLP) * Rx(p.armSwingL + .18f) * Rz(-.12f);
  const Mat4 armRMat = base * upper * T(armRP) * Rx(p.armSwingR - .04f) * Rz(.15f);
  const Mat4 elbowLMat = armLMat * T(elbLP - armLP) * Rx(p.elbowL + .37f);
  const Mat4 elbowRMat = armRMat * T(elbRP - armRP) * Rx(p.elbowR + .02f);
  const Mat4 legLMat = base * T(legLP) * Rz(-.043f) * Rx(p.legSwingL + .12f);
  const Mat4 legRMat = base * T(legRP) * Rz(.066f) * Rx(p.legSwingR + kIdleLegR);
  const Mat4 kneeLMat = legLMat * T(kneeLP - legLP) * Rx(p.kneeL - .10f);
  const Mat4 kneeRMat = legRMat * T(kneeRP - legRP) * Rx(p.kneeR);
  const Mat4 scarfTailMat = base * upper * T(piv(f.scarfTail, Vec3(.075f, 1.462f, -.025f))) * Rz(p.scarfSway) * Rx(p.scarfSway);

  for (int i = 0; i < n; ++i) {
    const FigurePart& part = f.parts[(size_t)i];
    const std::string& nm = part.name;
    Mat4& dst = out[(size_t)i];
    if (nm == "armL") dst = armLMat;
    else if (nm == "armR") dst = armRMat;
    else if (nm == "elbowL") dst = elbowLMat;
    else if (nm == "elbowR") dst = elbowRMat;
    else if (nm == "legL") dst = legLMat;
    else if (nm == "legR") dst = legRMat;
    else if (nm == "kneeL") dst = kneeLMat;
    else if (nm == "kneeR") dst = kneeRMat;
    else if (nm == "scarfTail") dst = scarfTailMat;
    else dst = base * upper * T(part.pivot); /* upper-body static in figure space */
  }
  return out;
}

} // namespace aa
