#include "scene/snowmask.hpp"

#include <algorithm>
#include <cmath>

namespace aa {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kLatOffset = 0.11f; /* lateral foot offset (footprints parity) */

/* Boot sole lobes in (side, along) metres about the shifted centre, front
   = +along. Union of a ball/toe ellipse, narrow arch bridge and heel
   ellipse gives an elongated heel+ball silhouette with a pinched waist
   instead of the old overlapping-oval smudge. */
struct Ellipse { float cs, ca, rs, ra; };
constexpr Ellipse kFore = {0.f,  0.080f, 0.070f, 0.110f};
constexpr Ellipse kArch = {0.f, -0.040f, 0.042f, 0.045f};
constexpr Ellipse kHeel = {0.f, -0.120f, 0.052f, 0.068f};

/* Print depression + raised rim profile, in metres of signed distance sd
   to the sole outline (sd<0 inside, sd>0 outside). Sharp ~0.03 m edge
   resolves at the 14 m / 256 = 0.0547 m texel pitch; the ~0.066 m rim
   band covers ~1.2 texels around the hollow. */
constexpr float kDepCore = -0.014f;
constexpr float kDepEdge =  0.016f;
constexpr float kRimIn   =  0.016f;
constexpr float kRimOut  =  0.082f;
constexpr float kPrintRimPeak = 0.98f;
/* Max world-axis reach of (side,along) bounds (±0.152, [-0.265, 0.267])
   over all yaw = hypot(0.152,0.267) = 0.307 m; 0.32 covers the full rim. */
constexpr float kPrintBound = 0.32f;

/* Scrape (depression-dominant, shallow ground scuff so boot prints read as
   discrete dark impressions on top of it): effective half-width =
   0.5*width*kScrapeWidthScale (width 0.24 -> 0.0864 m). Soft peaked
   depression (centre -> 0 at 1.15 half-widths) capped at 0.18, with a
   negligible rim (0.05) so the scrape never makes a bright or dark ribbon. */
constexpr float kScrapeWidthScale = 0.72f;
constexpr float kScrapeDepLo = 0.35f;
constexpr float kScrapeDepHi = 1.15f;
constexpr float kScrapeDepPeak = 0.18f;
constexpr float kScrapeRimHi = 1.45f;
constexpr float kScrapeRimPeak = 0.05f;
constexpr float kDecayEps = 0.004f;  /* accumulated max decay that re-dirties */

float sstep(float t) {
  t = clampf(t, 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}

/* Approximate signed distance in metres to an ellipse: (d_norm-1)*rEff,
   where rEff is the harmonic-mean radius (accurate along the minor axis,
   slightly conservative along the major axis). Continuous and deterministic. */
float ellipseSD(float s, float a, const Ellipse& e) {
  const float du = (s - e.cs) / e.rs;
  const float dv = (a - e.ca) / e.ra;
  const float dn = std::sqrt(du * du + dv * dv);
  const float rEff = 2.f * e.rs * e.ra / (e.rs + e.ra);
  return (dn - 1.f) * rEff;
}

float soleSD(float s, float a) {
  return std::min(ellipseSD(s, a, kFore),
                  std::min(ellipseSD(s, a, kArch), ellipseSD(s, a, kHeel)));
}

float printDepProfile(float sd) {
  return 1.f - sstep((sd - kDepCore) / (kDepEdge - kDepCore));
}

float scrapeDepProfile(float d) {
  return (1.f - sstep((d - kScrapeDepLo) / (kScrapeDepHi - kScrapeDepLo)))
         * kScrapeDepPeak;
}

/* Squared-sine ring: 0 at both ends, 1 mid-ring. */
float rimRing(float d, float lo, float hi) {
  if (d <= lo || d >= hi) return 0.f;
  const float s = std::sin((d - lo) / (hi - lo) * kPi);
  return s * s;
}

uint8_t toByte(float v) { return (uint8_t)(clampf(v, 0.f, 1.f) * 255.f); }

float distToSegment(float px, float pz, float x0, float z0, float dx, float dz,
                    float len2) {
  float t = 0.f;
  if (len2 > 0.f) t = clampf(((px - x0) * dx + (pz - z0) * dz) / len2, 0.f, 1.f);
  const float cx = x0 + t * dx, cz = z0 + t * dz;
  const float ex = px - cx, ez = pz - cz;
  return std::sqrt(ex * ex + ez * ez);
}

} // namespace

void SnowMask::init(float coverageMeters, int res) {
  coverage_ = coverageMeters;
  res_ = res > 0 ? res : 0;
  originX_ = 0.f;
  originZ_ = 0.f;
  dep_.assign((size_t)res_ * (size_t)res_, 0.f);
  rim_.assign((size_t)res_ * (size_t)res_, 0.f);
  img_ = Image();
  pendingDelta_ = 0.f;
  imgStale_ = true;
  dirty_ = true; /* initial upload */
}

void SnowMask::clear() {
  std::fill(dep_.begin(), dep_.end(), 0.f);
  std::fill(rim_.begin(), rim_.end(), 0.f);
  pendingDelta_ = 0.f;
  imgStale_ = true;
  dirty_ = true;
}

bool SnowMask::worldToUV(float x, float z, float& u, float& v) const {
  if (res_ <= 0 || coverage_ <= 0.f) return false;
  u = (x - originX_) / coverage_ + 0.5f;
  v = (z - originZ_) / coverage_ + 0.5f;
  return u >= 0.f && u < 1.f && v >= 0.f && v < 1.f;
}

bool SnowMask::texelRange(float minX, float maxX, float minZ, float maxZ,
                          int& x0, int& x1, int& y0, int& y1) const {
  if (res_ <= 0 || coverage_ <= 0.f) return false;
  const float texel = coverage_ / (float)res_;
  const float loX = originX_ - coverage_ * 0.5f, loZ = originZ_ - coverage_ * 0.5f;
  /* Clamp in float before the int cast: absurd caller coords (1e30, inf)
     must not hit undefined float->int conversion. */
  auto idx = [&](float w, float lo) {
    return std::max(-1.0f, std::min((float)res_, (w - lo) / texel));
  };
  x0 = (int)std::floor(idx(minX, loX));
  x1 = (int)std::floor(idx(maxX, loX));
  y0 = (int)std::floor(idx(minZ, loZ));
  y1 = (int)std::floor(idx(maxZ, loZ));
  x0 = std::max(x0, 0);
  y0 = std::max(y0, 0);
  x1 = std::min(x1, res_ - 1);
  y1 = std::min(y1, res_ - 1);
  return x1 >= x0 && y1 >= y0;
}

void SnowMask::touchChanged() {
  dirty_ = true;
  imgStale_ = true;
}

void SnowMask::stampPrint(float x, float z, float yaw, int side) {
  if (res_ <= 0 || coverage_ <= 0.f) return;
  const float s = (side < 0) ? -1.f : 1.f;
  const float fx = -std::sin(yaw), fz = -std::cos(yaw); /* front */
  const float rx = std::cos(yaw), rz = -std::sin(yaw);  /* right */
  const float cx = x + rx * (s * kLatOffset);
  const float cz = z + rz * (s * kLatOffset);

  int x0, x1, y0, y1;
  if (!texelRange(cx - kPrintBound, cx + kPrintBound,
                  cz - kPrintBound, cz + kPrintBound, x0, x1, y0, y1)) return;

  const float texel = coverage_ / (float)res_;
  const float loX = originX_ - coverage_ * 0.5f;
  const float loZ = originZ_ - coverage_ * 0.5f;

  bool changed = false;
  for (int iy = y0; iy <= y1; ++iy) {
    const float wz = loZ + ((float)iy + 0.5f) * texel;
    for (int ix = x0; ix <= x1; ++ix) {
      const float wx = loX + ((float)ix + 0.5f) * texel;
      const float dx = wx - cx, dz = wz - cz;
      const float along = dx * fx + dz * fz;
      const float sideD = dx * rx + dz * rz;
      const float sd = soleSD(sideD, along);
      if (sd >= kRimOut) continue;

      const size_t i = (size_t)iy * (size_t)res_ + (size_t)ix;
      if (sd < kDepEdge) {
        const float v = printDepProfile(sd);
        if (v > dep_[i]) {
          if (v - dep_[i] > 1e-6f) changed = true;
          dep_[i] = v; /* max-merge: a stamp never shallows old snow work */
        }
      }
      /* Raised ridge only on undisturbed snow around the hollow: never
         brighten the core of a neighbouring boot print. */
      if (sd > kRimIn && dep_[i] < 0.5f) {
        const float v = rimRing(sd, kRimIn, kRimOut) * kPrintRimPeak;
        if (v > rim_[i]) {
          if (v - rim_[i] > 1e-6f) changed = true;
          rim_[i] = v;
        }
      }
    }
  }
  if (changed) touchChanged();
}

void SnowMask::stampScrape(float x0, float z0, float x1, float z1, float width) {
  if (res_ <= 0 || coverage_ <= 0.f) return;
  const float half = width * 0.5f * kScrapeWidthScale;
  if (!(half > 0.f)) return; /* zero/NaN width stamps nothing */

  int ix0, ix1, iy0, iy1;
  const float pad = half * kScrapeRimHi;
  if (!texelRange(std::min(x0, x1) - pad, std::max(x0, x1) + pad,
                  std::min(z0, z1) - pad, std::max(z0, z1) + pad,
                  ix0, ix1, iy0, iy1)) return;

  const float texel = coverage_ / (float)res_;
  const float loX = originX_ - coverage_ * 0.5f;
  const float loZ = originZ_ - coverage_ * 0.5f;
  const float dx = x1 - x0, dz = z1 - z0;
  const float len2 = dx * dx + dz * dz;

  bool changed = false;
  for (int iy = iy0; iy <= iy1; ++iy) {
    const float wz = loZ + ((float)iy + 0.5f) * texel;
    for (int ix = ix0; ix <= ix1; ++ix) {
      const float wx = loX + ((float)ix + 0.5f) * texel;
      const float dist = distToSegment(wx, wz, x0, z0, dx, dz, len2);
      const float dn = dist / half;
      if (dn >= kScrapeRimHi) continue;
      const size_t i = (size_t)iy * (size_t)res_ + (size_t)ix;

      if (dn < kScrapeDepHi) {
        const float v = scrapeDepProfile(dn);
        if (v > dep_[i]) {
          if (v - dep_[i] > 1e-6f) changed = true;
          dep_[i] = v;
        }
      }
      if (dn > kScrapeDepHi && dep_[i] < 0.5f) {
        const float v = rimRing(dn, kScrapeDepHi, kScrapeRimHi) * kScrapeRimPeak;
        if (v > rim_[i]) {
          if (v - rim_[i] > 1e-6f) changed = true;
          rim_[i] = v;
        }
      }
    }
  }
  if (changed) touchChanged();
}

void SnowMask::update(float dt) {
  if (!(dt > 0.f) || res_ <= 0) return; /* dt<=0 (and NaN) is a no-op */
  const float factor = std::exp(-dt / kTau);
  float maxDelta = 0.f;
  for (size_t i = 0; i < dep_.size(); ++i) {
    if (dep_[i] > 0.f) {
      const float nv = dep_[i] * factor;
      maxDelta = std::max(maxDelta, dep_[i] - nv);
      dep_[i] = nv;
    }
    if (rim_[i] > 0.f) {
      const float nv = rim_[i] * factor;
      maxDelta = std::max(maxDelta, rim_[i] - nv);
      rim_[i] = nv;
    }
  }
  if (maxDelta <= 0.f) return;
  pendingDelta_ += maxDelta;
  imgStale_ = true;
  if (pendingDelta_ > kDecayEps) {
    dirty_ = true;
    pendingDelta_ = 0.f;
  }
}

bool SnowMask::recenter(float x, float z) {
  if (res_ <= 0 || coverage_ <= 0.f) return false;
  const float texel = coverage_ / (float)res_;
  /* Snap target to whole texels relative to the current origin. */
  const int sx = (int)std::lround((x - originX_) / texel);
  const int sz = (int)std::lround((z - originZ_) / texel);
  if (sx == 0 && sz == 0) return false;

  /* Whole-texel shift of both buffers (zero-filled). Origin moves by the
     same texels, so every surviving texel keeps its world position. */
  std::vector<float> nDep(dep_.size(), 0.f), nRim(rim_.size(), 0.f);
  const int r = res_;
  for (int iy = 0; iy < r; ++iy) {
    const int ny = iy - sz;
    if (ny < 0 || ny >= r) continue;
    for (int ix = 0; ix < r; ++ix) {
      const int nx = ix - sx;
      if (nx < 0 || nx >= r) continue;
      nDep[(size_t)ny * (size_t)r + (size_t)nx] = dep_[(size_t)iy * (size_t)r + (size_t)ix];
      nRim[(size_t)ny * (size_t)r + (size_t)nx] = rim_[(size_t)iy * (size_t)r + (size_t)ix];
    }
  }
  dep_.swap(nDep);
  rim_.swap(nRim);
  originX_ += (float)sx * texel;
  originZ_ += (float)sz * texel;
  pendingDelta_ = 0.f;
  touchChanged();
  return true;
}

const Image& SnowMask::image() const {
  if (imgStale_) rebuildImage();
  return img_;
}

void SnowMask::rebuildImage() const {
  if (res_ > 0) {
    img_.resize(res_, res_, 0, 0, 0, 255);
    for (size_t i = 0; i < dep_.size(); ++i) {
      /* Row 0 = south edge (iy=0, v=0); see header flip warning. */
      uint8_t* p = img_.px((int)(i % (size_t)res_), (int)(i / (size_t)res_));
      p[0] = toByte(dep_[i]);
      p[1] = toByte(rim_[i]);
      p[2] = 0;
      p[3] = 255;
    }
  } else {
    img_ = Image();
  }
  imgStale_ = false;
  dirty_ = false;        /* FootprintTrail::mesh() precedent: rebuild clears dirty */
  pendingDelta_ = 0.f;   /* decay accumulator resets with each rebuild */
}

} // namespace aa
