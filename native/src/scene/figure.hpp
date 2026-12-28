#pragma once
#include "core/math.hpp"
#include "render/geometry.hpp"
#include <vector>
#include <string>

namespace aa {

/* Stylized low-poly human, ~1.75m. Model front is -Z at yaw 0
   (boots/toe forward -Z; backpack at +Z). Parts are separate meshes
   parented by name; the game loop poses them (walk swing, breathing).
   Material ids are figure-local and mapped by World:
   coat, dark(cloth), skin, hair, leather, pack, boot, metal, brass, scarf */
struct FigurePart {
  std::string name;
  Mesh mesh;          /* in figure-local space, origin at part pivot */
  int material = 0;
  Vec3 pivot{0,0,0};  /* rotation origin in figure space */
};
struct Figure {
  std::vector<FigurePart> parts;
  /* named pivots for animation (indices into parts) */
  int armL=-1, armR=-1, elbowL=-1, elbowR=-1, legL=-1, legR=-1, kneeL=-1, kneeR=-1, scarfTail=-1;
};
Figure buildFigure(int coatMat, int darkMat, int skinMat, int hairMat, int leatherMat,
                   int packMat, int bootMat, int metalMat, int brassMat, int scarfMat,
                   bool withSword);

/* Pose helper: computes world matrices for every part given figure origin+yaw
   and joint angles (radians). Joint X-rotations swing in the figure's
   sagittal plane (front -Z): positive arm/leg swing = forward, positive
   elbow = flex forward, knee flexion is NEGATIVE, scarfSway > 0 droops
   the tail down (see figure.cpp). */
struct Pose {
  float legSwingL=0, legSwingR=0, kneeL=0, kneeR=0;
  float armSwingL=0, armSwingR=0, elbowL=.18f, elbowR=.18f;
  float bobY=0, scarfSway=0;
};
std::vector<Mat4> poseFigure(const Figure& f, const Vec3& origin, float yaw, const Pose& p);

} // namespace aa
