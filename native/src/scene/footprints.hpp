#pragma once
#include "core/image.hpp"
#include "core/math.hpp"
#include "render/geometry.hpp"
#include <deque>
#include <functional>

namespace aa {

/* FootprintTrail: alternating left/right boot prints stamped in snow
   (dotted track behind walking figures). Geometry-only scene module --
   no GL calls: the world uploads texture() once and re-uploads mesh()
   whenever dirty() is set.

   Facing convention (matches figure.cpp): front = (-sin yaw, 0, -cos yaw),
   right = (cos yaw, 0, -sin yaw). Yaw 0 faces -Z with right = +X.
   The quad toe edge points along front.

   Texture toe direction: Image row 0 is the TOE (top of the image).
   uploadTexture flips image rows, so v=1 (toe edge) samples row 0.
   The texture is left-right symmetric, so left and right feet share it
   with no per-foot mirroring. Mesh verts are world space, normals +Y,
   UV toe edge v=1 / heel v=0, u 0..1 across. */
struct FootprintTrail {
  static constexpr float kLifetime = 60.f; /* seconds a print stays alive (matches SnowMask::kTau) */
  static constexpr int kMaxPrints = 176;

  FootprintTrail(); /* builds the deterministic footprint texture once */

  void clear();
  /* side: -1 = figure's left foot, +1 = right foot. groundPos = figure
     ground position (y already = surface height); the print is placed at
     lateral offset side*0.11 along figure-right, +0.03 along front, and
     lifted 0.03 above groundPos.y (anti z-fighting). spawn carries no
     groundY, so the quad stays flat at that height. */
  void spawn(const Vec3& groundPos, float yaw, int side, float now);
  /* Pre-seed a trail behind a figure (ridge shots start mid-walk): count
     prints ending at groundPos, stepping BACKWARD along facing by spacing,
     alternating sides starting with firstSide (-1 left / +1 right).
     When groundY(x,z) is provided, each quad corner XZ is sampled through
     it (+0.02 lift) so seeded prints conform to sloped/noisy ground
     instead of sinking a flat quad; if nullptr, every print is flat at
     groundPos.y (+0.03 lift, matching spawn). Prints are appended
     oldest-first (spawn order preserved) and all stamped with born=now. */
  void seedBehind(const Vec3& groundPos, float yaw, int count, float spacing, int firstSide, float now,
                  const std::function<float(float,float)>* groundY);
  void update(float now);       /* cull prints older than kLifetime */
  bool dirty() const { return dirty_; } /* mesh needs rebuild (spawn/clear/cull happened) */
  const Mesh& mesh();           /* rebuilds if dirty, returns cached quads (world uploads when dirty) */
  const Image& texture() const { return tex_; } /* footprint alpha texture, generated once in ctor */
  int aliveCount() const { return (int)prints_.size(); }

private:
  /* cornerY: per-corner surface heights (same order as rebuild():
     heel-left, heel-right, toe-right, toe-left), with lift already
     applied. Flat when followGround is false (spawn / null groundY). */
  struct Print {
    Vec3 center;
    float yaw;
    float born;
    float cornerY[4] = {0.f, 0.f, 0.f, 0.f};
    bool followGround = false;
  };
  void pushPrint(const Vec3& center, float yaw, float born); /* FIFO-evicts beyond kMaxPrints */
  void rebuild();
  static Image makeTexture();

  std::deque<Print> prints_; /* spawn order; oldest at front */
  Mesh mesh_;
  Image tex_;
  bool dirty_ = false;
};

} // namespace aa
