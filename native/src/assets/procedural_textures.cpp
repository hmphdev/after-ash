#include "procedural_textures.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#if defined(__ANDROID__) && __has_include(<android/asset_manager.h>)
#include <android/asset_manager.h>
#define AA_HAS_ASSET_MANAGER 1
#endif
#if !defined(__ANDROID__)
#include <unistd.h>
#endif

/* stb_image v2.34 — public domain / MIT, nothings/stb. Vendored single header;
   STBI_NO_STDIO lets both desktop and Android APK feeds use the same
   stbi_load_from_memory path (assets are read via std::ifstream or AAsset). */
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_PSD
#define STBI_NO_GIF
#define STBI_NO_PIC
#define STBI_NO_PNM
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

namespace aa {
namespace {

void* gTextureAssetManager = nullptr;
std::string gTextureBaseDir;

constexpr float kPi = 3.14159265f;

int wrapIdx(int v, int n) {
  int r = v % n;
  return r < 0 ? r + n : r;
}

bool resolveXY(int x, int y, int W, int Hh, bool wrap, int& ox, int& oy) {
  if (wrap) {
    ox = wrapIdx(x, W);
    oy = wrapIdx(y, Hh);
    return true;
  }
  if (x < 0 || y < 0 || x >= W || y >= Hh) return false;
  ox = x;
  oy = y;
  return true;
}

float clamp01(float v) { return clampf(v, 0.f, 1.f); }

/* unit float -> byte, rounding (0.5 -> 128, the flat-normal value) */
uint8_t u8unit(float v01) { return (uint8_t)clampf(v01 * 255.f + 0.5f, 0.f, 255.f); }

/* 0..255 float -> byte, rounding */
uint8_t u8c(float v255) { return (uint8_t)clampf(v255 + 0.5f, 0.f, 255.f); }

/* Deterministic stateless hash -> [0,1). For per-cell / per-pixel ornament
   that must never touch a main or sub RNG stream. */
float hash01(uint64_t x) {
  uint64_t z = (x + 0x9e3779b97f4a7c15ull);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
  z = z ^ (z >> 31);
  return (float)((z >> 11) * (1.0 / 9007199254740992.0));
}

/* 8x8 ordered Bayer matrix, normalized to (0,1). Used both for the standalone
   `dither` image and for ragged pixel-level alpha breakup in `streak`. */
constexpr uint8_t kBayer8[8][8] = {
  { 0, 32,  8, 40,  2, 34, 10, 42},
  {48, 16, 56, 24, 50, 18, 58, 26},
  {12, 44,  4, 36, 14, 46,  6, 38},
  {60, 28, 52, 20, 62, 30, 54, 22},
  { 3, 35, 11, 43,  1, 33,  9, 41},
  {51, 19, 59, 27, 49, 17, 57, 25},
  {15, 47,  7, 39, 13, 45,  5, 37},
  {63, 31, 55, 23, 61, 29, 53, 21}
};
float bayer8f(int x, int y) { return (kBayer8[y & 7][x & 7] + 0.5f) / 64.f; }

/* Shallow random-walk hairline crack used for flagstone / ashlar fracture
   lines. Identical wrap semantics to crackWalk but narrower (1px core). */
void hairlineCrack(std::vector<float>& h, int W, int Hh, Image* alb, Rng& rng,
                   float sx, float sy, int steps, float dip, uint8_t cr, uint8_t cg,
                   uint8_t cb, float albAlpha, bool wrap) {
  float ang = rng.range(0.f, 2.f * kPi);
  float x = sx, y = sy;
  for (int i = 0; i < steps; ++i) {
    ang += rng.range(-0.42f, 0.42f);
    x += std::cos(ang);
    y += std::sin(ang);
    int xi = (int)std::lround(x), yi = (int)std::lround(y);
    for (int dy = -1; dy <= 1; ++dy) {
      for (int dx = -1; dx <= 1; ++dx) {
        float wgt = (dx == 0 && dy == 0) ? 1.f : 0.22f;
        int ox, oy;
        if (!resolveXY(xi + dx, yi + dy, W, Hh, wrap, ox, oy)) continue;
        h[(size_t)oy * W + ox] = clamp01(h[(size_t)oy * W + ox] - dip * wgt);
      }
    }
    if (alb) {
      int ox, oy;
      if (resolveXY(xi, yi, W, Hh, wrap, ox, oy)) alb->blend(ox, oy, cr, cg, cb, albAlpha);
    }
  }
}

/* Add a soft radial blob to a float height buffer.
   profile 0: pow(1-d, exponent)    profile 1: cosine falloff */
void addHeightBlob(std::vector<float>& h, int W, int Hh, float cx, float cy,
                   float rad, float delta, int profile, float exponent, bool wrap) {
  if (rad <= 0.f || delta == 0.f) return;
  int x0 = (int)std::floor(cx - rad), x1 = (int)std::ceil(cx + rad);
  int y0 = (int)std::floor(cy - rad), y1 = (int)std::ceil(cy + rad);
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      float dx = (float)x - cx, dy = (float)y - cy;
      float d = std::sqrt(dx * dx + dy * dy);
      if (d >= rad) continue;
      float f = d / rad;
      float fall = (profile == 1) ? 0.5f * (1.f + std::cos(kPi * f)) : std::pow(1.f - f, exponent);
      int ox, oy;
      if (!resolveXY(x, y, W, Hh, wrap, ox, oy)) continue;
      float& px = h[(size_t)oy * W + ox];
      px = clamp01(px + delta * fall);
    }
  }
}

/* Soft radial dot blended into an albedo image. */
void blendDot(Image& img, float cx, float cy, float rad, uint8_t r, uint8_t g, uint8_t b,
              float alpha, bool wrap) {
  if (rad <= 0.f || alpha <= 0.f) return;
  int x0 = (int)std::floor(cx - rad), x1 = (int)std::ceil(cx + rad);
  int y0 = (int)std::floor(cy - rad), y1 = (int)std::ceil(cy + rad);
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      float dx = (float)x - cx, dy = (float)y - cy;
      float d = std::sqrt(dx * dx + dy * dy);
      if (d >= rad) continue;
      float f = d / rad;
      float a = alpha * std::pow(1.f - f, 1.3f);
      int ox, oy;
      if (!resolveXY(x, y, img.w, img.h, wrap, ox, oy)) continue;
      img.blend(ox, oy, r, g, b, clamp01(a));
    }
  }
}

/* Soft elliptical patch (cosine falloff) blended into an albedo image. */
void blendEllipse(Image& img, float cx, float cy, float rx, float ry, uint8_t r, uint8_t g,
                  uint8_t b, float alpha, bool wrap) {
  if (rx <= 0.f || ry <= 0.f || alpha <= 0.f) return;
  int x0 = (int)std::floor(cx - rx), x1 = (int)std::ceil(cx + rx);
  int y0 = (int)std::floor(cy - ry), y1 = (int)std::ceil(cy + ry);
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      float nx = ((float)x - cx) / rx, ny = ((float)y - cy) / ry;
      float en = std::sqrt(nx * nx + ny * ny);
      if (en >= 1.f) continue;
      float a = alpha * 0.5f * (1.f + std::cos(kPi * en));
      int ox, oy;
      if (!resolveXY(x, y, img.w, img.h, wrap, ox, oy)) continue;
      img.blend(ox, oy, r, g, b, clamp01(a));
    }
  }
}

/* Per-pixel luminance noise on RGB (alpha untouched). */
void addPixelNoise(Image& img, Rng& rng, float amp) {
  for (int y = 0; y < img.h; ++y) {
    for (int x = 0; x < img.w; ++x) {
      uint8_t* p = img.px(x, y);
      float n = rng.range(-amp, amp);
      p[0] = u8c(p[0] + n);
      p[1] = u8c(p[1] + n);
      p[2] = u8c(p[2] + n);
    }
  }
}

/* Random-walk crack: dents height and darkens albedo along the path. */
void crackWalk(std::vector<float>& h, int W, int Hh, Image* alb, Rng& rng, float sx, float sy,
               int steps, float dip, uint8_t cr, uint8_t cg, uint8_t cb, float albAlpha,
               bool wrap) {
  float ang = rng.range(0.f, 2.f * kPi);
  float x = sx, y = sy;
  for (int i = 0; i < steps; ++i) {
    ang += rng.range(-0.55f, 0.55f);
    x += std::cos(ang);
    y += std::sin(ang);
    int xi = (int)std::lround(x), yi = (int)std::lround(y);
    for (int dy = -1; dy <= 1; ++dy) {
      for (int dx = -1; dx <= 1; ++dx) {
        float wgt = (dx == 0 && dy == 0) ? 1.f : 0.35f;
        int ox, oy;
        if (!resolveXY(xi + dx, yi + dy, W, Hh, wrap, ox, oy)) continue;
        float& px = h[(size_t)oy * W + ox];
        px = clamp01(px - dip * wgt);
      }
    }
    if (alb) {
      int ox, oy;
      if (resolveXY(xi, yi, W, Hh, wrap, ox, oy)) alb->blend(ox, oy, cr, cg, cb, albAlpha);
    }
  }
}

/* Meandering near-horizontal strata crack spanning the full width/tile height. */
void strataWalk(std::vector<float>& h, int W, int Hh, Image* alb, Rng& rng, float y0, float dip,
                uint8_t cr, uint8_t cg, uint8_t cb, float albAlpha) {
  float y = y0;
  for (int x = -3; x < W + 3; ++x) {
    y += rng.range(-0.85f, 0.85f);
    y += (y0 - y) * 0.015f; /* gentle pull keeps a strata band, not a drunkard's line */
    int xi = x, yi = (int)std::lround(y);
    for (int dy = -1; dy <= 1; ++dy) {
      float wgt = (dy == 0) ? 1.f : 0.4f;
      int ox, oy;
      if (!resolveXY(xi, yi + dy, W, Hh, true, ox, oy)) continue;
      float& px = h[(size_t)oy * W + ox];
      px = clamp01(px - dip * wgt);
    }
    if (alb) {
      int ox, oy;
      if (resolveXY(xi, yi, W, Hh, true, ox, oy)) alb->blend(ox, oy, cr, cg, cb, albAlpha);
    }
  }
}

Image heightImage(const std::vector<float>& h, int W, int Hh) {
  Image im(W, Hh);
  for (size_t i = 0; i < (size_t)W * Hh; ++i) {
    uint8_t u = u8unit(clamp01(h[i]));
    im.rgba[i * 4] = u;
    im.rgba[i * 4 + 1] = u;
    im.rgba[i * 4 + 2] = u;
    im.rgba[i * 4 + 3] = 255;
  }
  return im;
}

/* roughness = base - height*var, stored grayscale in rgb */
Image roughnessImage(const std::vector<float>& h, int W, int Hh, float base, float var) {
  Image im(W, Hh);
  for (size_t i = 0; i < (size_t)W * Hh; ++i) {
    uint8_t u = u8unit(clamp01(base - h[i] * var));
    im.rgba[i * 4] = u;
    im.rgba[i * 4 + 1] = u;
    im.rgba[i * 4 + 2] = u;
    im.rgba[i * 4 + 3] = 255;
  }
  return im;
}

/* Point-in-triangle (barycentric sign test), used for the banner tears. */
bool pointInTri(float px, float py, float ax, float ay, float bx, float by, float cx, float cy) {
  float v0x = cx - ax, v0y = cy - ay;
  float v1x = bx - ax, v1y = by - ay;
  float v2x = px - ax, v2y = py - ay;
  float den = v0x * v1y - v1x * v0y;
  if (std::abs(den) < 1e-9f) return false;
  float a = (v2x * v1y - v2y * v1x) / den;
  float b = (v2y * v0x - v2x * v0y) / den;
  float c = 1.f - a - b;
  return a >= 0.f && b >= 0.f && c >= 0.f;
}

} // namespace

/* Height (grayscale, .red channel) -> tangent-space normal map.
   Sobel gradients with toroidal (wrap) neighbours so tiles stay seamless.
   Convention: OpenGL-style tangent space — encoded ny is the +V component,
   where +V points toward image row 0 (i.e. the texture is assumed
   flipY-uploaded, as in three.js CanvasTexture defaults). ny = +dH/dyImg
   (the minus sign from -dH/dV cancelled by the image-row flip).
   Sobel sums are divided by 4 (per-side kernel weight) before strength,
   so strength ~= slope of a full 0->1 height step over one pixel. */
Image heightToNormal(const Image& height, float strength) {
  if (height.empty()) return Image{};
  const int W = height.w, Hh = height.h;
  Image out(W, Hh);
  auto hv = [&](int x, int y) -> float {
    return (float)height.px(wrapIdx(x, W), wrapIdx(y, Hh))[0] * (1.f / 255.f);
  };
  for (int y = 0; y < Hh; ++y) {
    for (int x = 0; x < W; ++x) {
      float tl = hv(x - 1, y - 1), tc = hv(x, y - 1), tr = hv(x + 1, y - 1);
      float ml = hv(x - 1, y), mr = hv(x + 1, y);
      float bl = hv(x - 1, y + 1), bc = hv(x, y + 1), br = hv(x + 1, y + 1);
      float gx = (tr + 2.f * mr + br) - (tl + 2.f * ml + bl); /* dH/du, image x right */
      float gy = (bl + 2.f * bc + br) - (tl + 2.f * tc + tr); /* dH/dyImg, image y down */
      float nx = -gx * 0.25f * strength;
      float ny = gy * 0.25f * strength; /* OpenGL +V up: see header comment above */
      float nz = 1.f;
      float inv = 1.f / std::sqrt(nx * nx + ny * ny + nz * nz);
      out.set(x, y, u8unit(nx * inv * 0.5f + 0.5f), u8unit(ny * inv * 0.5f + 0.5f),
              u8unit(nz * inv * 0.5f + 0.5f), 255);
    }
  }
  return out;
}

/* ---------------------- baked hypbr PBR asset loader ----------------------
   Assets are 2048x2048 RGB8/L8 PNGs produced by wrong-nebula/hypbr (MIT) with
   deterministic multi-scale micro-detail layering, via
   .github/workflows/pbr-textures.yml. Desktop keeps the full 2048 maps; the
   lean Android tier downsamples on load (1024 albedo / 512 normal / 256 aux)
   so six sets fit the Adreno 610 VRAM budget. Missing assets leave the seeded
   generators untouched, so headless/minimal builds still work offline. */
void setTextureAssetManager(void* assetManager) { gTextureAssetManager = assetManager; }
void setTextureBaseDir(const std::string& baseDir) { gTextureBaseDir = baseDir; }

namespace {

std::vector<uint8_t> readBakedBytes(const std::string& rel) {
#ifdef AA_HAS_ASSET_MANAGER
  if (gTextureAssetManager) {
    /* APK assets live at assets/textures/...; AAssetManager paths are
       relative to the APK's assets/ root. */
    const std::string apkRel = rel.rfind("assets/", 0) == 0 ? rel.substr(7) : rel;
    AAsset* a = AAssetManager_open((AAssetManager*)gTextureAssetManager,
                                   apkRel.c_str(), AASSET_MODE_BUFFER);
    if (!a) return {};
    const void* buf = AAsset_getBuffer(a);
    int len = AAsset_getLength(a);
    std::vector<uint8_t> out;
    if (buf && len > 0) out.assign((const uint8_t*)buf, (const uint8_t*)buf + len);
    AAsset_close(a);
    return out;
  }
#endif
  std::vector<std::string> candidates;
  if (!gTextureBaseDir.empty()) candidates.push_back(gTextureBaseDir + "/" + rel);
  candidates.push_back(rel);
  candidates.push_back("../" + rel);
  candidates.push_back("../../" + rel);
#if !defined(__ANDROID__)
  char exe[1024];
  ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
  if (n > 0) {
    exe[n] = '\0';
    std::string dir(exe);
    size_t slash = dir.rfind('/');
    if (slash != std::string::npos) dir.resize(slash);
    candidates.push_back(dir + "/../" + rel);
    candidates.push_back(dir + "/../../" + rel);
  }
#endif
  for (const auto& path : candidates) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) continue;
    std::fseek(f, 0, SEEK_END);
    long len = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> out;
    if (len > 0) {
      out.resize((size_t)len);
      size_t got = std::fread(out.data(), 1, out.size(), f);
      if (got != out.size()) out.clear();
    }
    std::fclose(f);
    if (!out.empty()) return out;
  }
  return {};
}

/* Integer-factor box downsample; exact toroidal indexing keeps the tile
   seamless. Normal maps are re-normalized in tangent space after averaging. */
Image downscaleBaked(const Image& src, int div, bool normalMap) {
  if (div <= 1 || src.w % div != 0 || src.h % div != 0) return src;
  Image out(src.w / div, src.h / div);
  const float inv = 1.f / (float)(div * div);
  for (int y = 0; y < out.h; ++y) {
    for (int x = 0; x < out.w; ++x) {
      float c[4] = {0.f, 0.f, 0.f, 0.f};
      for (int dy = 0; dy < div; ++dy) {
        const int sy = wrapIdx(y * div + dy, src.h);
        for (int dx = 0; dx < div; ++dx) {
          const uint8_t* p = src.px(wrapIdx(x * div + dx, src.w), sy);
          for (int k = 0; k < 4; ++k) c[k] += (float)p[k] * inv;
        }
      }
      if (normalMap) {
        /* Average tangent vectors then re-normalize: preserves unit length
           and keeps meso + micro slope energy without flattening the map. */
        float nx = c[0] / 127.5f - 1.f;
        float ny = c[1] / 127.5f - 1.f;
        float nz = std::max(0.12f, c[2] / 127.5f - 1.f);
        float invLen = 1.f / std::sqrt(nx * nx + ny * ny + nz * nz);
        out.set(x, y, u8unit(nx * invLen * 0.5f + 0.5f),
                u8unit(ny * invLen * 0.5f + 0.5f),
                u8unit(nz * invLen * 0.5f + 0.5f), 255);
      } else {
        out.set(x, y, u8c(c[0]), u8c(c[1]), u8c(c[2]), 255);
      }
    }
  }
  return out;
}

/* Lean Android tier: 2048 -> 1024 albedo, 512 normal, 256 aux.
   uploadTexture uses RGBA8 + mipmaps (~4/3x): per set 5.75 MiB CPU and
   ~7.0 MiB GPU for the maps actually uploaded (~38 MiB across six sets). */
int bakedDownscaleDiv(const char* file) {
#if defined(__ANDROID__)
  if (std::strcmp(file, "albedo.png") == 0) return 2;
  if (std::strcmp(file, "normal.png") == 0) return 4;
  return 8; /* height / roughness / ao */
#else
  (void)file;
  return 1;
#endif
}

Image decodeBakedImage(const std::string& name, const char* file) {
  std::vector<uint8_t> bytes = readBakedBytes("assets/textures/" + name + "/" + file);
  if (bytes.empty()) return Image{};
  int w = 0, h = 0, comp = 0;
  uint8_t* px = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &comp, 4);
  if (!px || w <= 0 || h <= 0) {
    if (px) stbi_image_free(px);
    return Image{};
  }
  Image im(w, h);
  std::memcpy(im.rgba.data(), px, im.rgba.size());
  stbi_image_free(px);
  /* L8 / RGB maps load as RGBA8 with R=G=B; force grayscale channels so
     both .r (height/AO) and .g (roughness) samplers read the same value. */
  if (std::strcmp(file, "albedo.png") != 0 && std::strcmp(file, "normal.png") != 0) {
    for (size_t i = 0; i < (size_t)w * h; ++i) {
      uint8_t v = im.rgba[i * 4];
      im.rgba[i * 4 + 1] = v;
      im.rgba[i * 4 + 2] = v;
      im.rgba[i * 4 + 3] = 255;
    }
  }
  return im;
}

Image loadBakedImage(const std::string& name, const char* file) {
  Image im = decodeBakedImage(name, file);
  if (im.empty()) return Image{};
  /* Bake fine contact AO into albedo at FULL source resolution so micro
     crevice dirt survives the Android downsample: zero per-frame GPU taps. */
  if (std::strcmp(file, "albedo.png") == 0) {
    Image ao = decodeBakedImage(name, "ao.png");
    if (!ao.empty() && ao.w == im.w && ao.h == im.h) {
      for (size_t i = 0; i < (size_t)im.w * im.h; ++i) {
        float k = 0.72f + 0.28f * ((float)ao.rgba[i * 4] * (1.f / 255.f));
        im.rgba[i * 4] = u8c(im.rgba[i * 4] * k);
        im.rgba[i * 4 + 1] = u8c(im.rgba[i * 4 + 1] * k);
        im.rgba[i * 4 + 2] = u8c(im.rgba[i * 4 + 2] * k);
      }
    }
  }
  return downscaleBaked(im, bakedDownscaleDiv(file),
                        std::strcmp(file, "normal.png") == 0);
}

bool loadBakedSet(const std::string& name, PBRSet& set, Image& heightOut, Image& aoOut) {
  Image a = loadBakedImage(name, "albedo.png");
  Image n = loadBakedImage(name, "normal.png");
  Image r = loadBakedImage(name, "roughness.png");
  Image h = loadBakedImage(name, "height.png");
  Image ao = loadBakedImage(name, "ao.png");
  if (a.empty() || n.empty() || r.empty() || h.empty() || ao.empty()) return false;
  set.albedo = std::move(a);
  set.normal = std::move(n);
  set.roughness = std::move(r);
  set.height = h;
  set.ao = std::move(ao);
  heightOut = std::move(h);
  return true;
}

/* Bilinear clamp resample used only to map baked maps onto the 256x384
   tattered banner and to keep its procedural frayed alpha silhouette. */
Image resample(const Image& src, int tw, int th, bool nearest) {
  if (src.empty() || tw <= 0 || th <= 0) return Image{};
  Image out(tw, th);
  for (int y = 0; y < th; ++y) {
    float sy = ((float)y + 0.5f) * (float)src.h / (float)th - 0.5f;
    int y0 = std::clamp((int)std::floor(sy), 0, src.h - 1);
    int y1 = std::clamp(y0 + 1, 0, src.h - 1);
    float fy = std::clamp(sy - (float)y0, 0.f, 1.f);
    for (int x = 0; x < tw; ++x) {
      float sx = ((float)x + 0.5f) * (float)src.w / (float)tw - 0.5f;
      int x0 = std::clamp((int)std::floor(sx), 0, src.w - 1);
      int x1 = std::clamp(x0 + 1, 0, src.w - 1);
      float fx = std::clamp(sx - (float)x0, 0.f, 1.f);
      const uint8_t* p00 = src.px(x0, y0);
      const uint8_t* p10 = src.px(x1, y0);
      const uint8_t* p01 = src.px(x0, y1);
      const uint8_t* p11 = src.px(x1, y1);
      uint8_t dst[4];
      for (int c = 0; c < 4; ++c) {
        float v = nearest ? (float)p00[c]
                          : lerpf(lerpf((float)p00[c], (float)p10[c], fx),
                                  lerpf((float)p01[c], (float)p11[c], fx), fy);
        dst[c] = u8c(v);
      }
      out.set(x, y, dst[0], dst[1], dst[2], dst[3]);
    }
  }
  return out;
}

/* Rotate a square baked map 90 deg CW so horizontal board grain aligns with
   the vertical UV of palisade stakes / tree trunks. For tangent normals,
   (T_new, B_new) = (-B_old, T_old), so (nx, ny) -> (ny, -nx). */
Image rotate90CW(const Image& src, bool normalMap) {
  if (src.empty() || src.w != src.h) return Image{};
  const int W = src.w;
  Image out(W, W);
  for (int y = 0; y < W; ++y) {
    for (int x = 0; x < W; ++x) {
      const uint8_t* p = src.px(y, W - 1 - x);
      if (normalMap) out.set(x, y, p[1], 255 - p[0], p[2], p[3]);
      else out.set(x, y, p[0], p[1], p[2], p[3]);
    }
  }
  return out;
}

void applyBakedTextures(ProceduralTextures& t) {
  Image tmpH, tmpAO;
  PBRSet baked;
  if (loadBakedSet("stone", t.stone, t.stoneHeight, t.stone.ao)) t.stone.height = t.stoneHeight;
  if (loadBakedSet("ground", t.ground, t.groundHeight, t.ground.ao)) t.ground.height = t.groundHeight;
  if (loadBakedSet("snow", t.snow, t.snowHeight, t.snow.ao)) t.snow.height = t.snowHeight;
  if (loadBakedSet("wood", baked, t.woodHeight, baked.ao)) {
    t.wood = rotate90CW(baked.albedo, false);
    t.woodHeight = rotate90CW(t.woodHeight, false);
    t.woodNormal = rotate90CW(baked.normal, true);
    t.woodRough = rotate90CW(baked.roughness, false);
  }
  if (loadBakedSet("ice", baked, tmpH, tmpAO)) {
    t.iceAlbedo = baked.albedo;
    t.iceNormal = baked.normal;
    t.iceRough = baked.roughness;
  }
  /* Banner: keep the seeded tattered alpha + drape folds + sigil, overlay
     baked woven linen albedo/normal/roughness at 256x384 (2:3 cloth aspect). */
  Image alpha = resample(t.banner, 256, 384, true);
  t.bannerAlpha = Image(256, 384, 255, 255, 255, 255);
  for (int y = 0; y < 384; ++y)
    for (int x = 0; x < 256; ++x)
      t.bannerAlpha.set(x, y, alpha.px(x, y)[3], alpha.px(x, y)[3], alpha.px(x, y)[3], 255);
  if (loadBakedSet("banner", baked, tmpH, tmpAO)) {
    Image linen = resample(baked.albedo, 256, 384, false);
    Image foldSrc = resample(t.banner, 256, 384, false);
    t.banner.resize(256, 384, 0, 0, 0, 0);
    for (int y = 0; y < 384; ++y) {
      for (int x = 0; x < 256; ++x) {
        uint8_t a = alpha.px(x, y)[3];
        if (a == 0) continue;
        const uint8_t* f = foldSrc.px(x, y);
        const uint8_t* l = linen.px(x, y);
        /* Keep half of the seeded drape/sigil shading so the woven linen
           reads as soft cloth rather than high-contrast corduroy. */
        float shade = 1.f + 0.5f * (clampf(((float)f[0] + f[1] + f[2]) / (3.f * 92.f),
                                           0.72f, 1.28f) - 1.f);
        t.banner.set(x, y, u8c(l[0] * shade), u8c(l[1] * shade), u8c(l[2] * shade), a);
      }
    }
    t.bannerNormal = resample(baked.normal, 256, 384, false);
    t.bannerRough = resample(baked.roughness, 256, 384, false);
  } else {
    t.bannerNormal = t.clothNormal;
    t.bannerRough = Image(128, 128, 230, 230, 230, 255);
  }
}

} // namespace

ProceduralTextures generateProceduralTextures(uint64_t seed) {
  Rng rng(seed);
  ProceduralTextures t;

  /* ---------------- stone: 256 brick wall, bh=26 bw=64 ----------------
     Drawn with wraparound coordinates: rows step 26 over a 256 tile, so the
     last row (y=234) splits across the seam and horizontal brick offsets
     wrap — the tile repeats seamlessly despite 26 not dividing 256. */
  {
    const int W = 256, Hh = 256, bh = 26, bw = 64;
    std::vector<float> hh((size_t)W * Hh, 0.5f);
    Image alb(W, Hh);
    Rng chipRng(seed ^ 0x57105B0C1234ABCDull); /* extra chips, no main-stream shift */
    for (int rowY = 0, ri = 0; rowY < Hh; rowY += bh, ++ri) {
      float off = (ri % 2) ? bw * 0.5f : 0.f; /* alternate courses offset half a brick */
      for (float bx = -off; bx < (float)W; bx += (float)bw) {
        float jit = rng.range(0.82f, 1.18f);          /* per-brick value jitter */
        float warm = rng.range(-5.f, 5.f);            /* slight warm/cool tint drift */
        float faceH = clamp01(rng.range(0.76f, 0.92f));
        float mortJit = rng.range(0.9f, 1.1f);
        for (int ly = 0; ly < bh; ++ly) {
          int wy = wrapIdx(rowY + ly, Hh);
          for (int lx = 0; lx < bw; ++lx) {
            int wx = wrapIdx((int)bx + lx, W);
            bool mortar = (lx >= bw - 2) || (ly >= bh - 2);          /* 2px grooves */
            bool bevel = !mortar && (lx == bw - 3 || ly == bh - 3);  /* 1px arris ramp */
            float hv, cr, cg, cb;
            if (mortar) {
              hv = 0.15f + rng.range(-0.06f, 0.06f); /* deeper, rougher mortar */
              float mj = mortJit * rng.range(0.86f, 1.14f);
              cr = 52.f * mj;                        /* neutral-dark slate mortar */
              cg = 54.f * mj;
              cb = 58.f * mj;
            } else {
              hv = faceH + rng.range(-0.04f, 0.04f);
              if (bevel) hv = lerpf(hv, 0.24f, 0.65f);
              float shade = 1.f;
              if (ly == 0) shade *= 1.32f;          /* top edge catches light */
              else if (lx == 0) shade *= 1.15f;     /* left edge catches a little */
              if (ly == bh - 3) shade *= 0.63f;     /* underside of the arris mirrors shadow */
              if (lx == bw - 3) shade *= 0.80f;
              cr = (101.f * jit + warm) * shade;    /* neutral dark slate brick */
              cg = (105.f * jit) * shade;
              cb = (111.f * jit - warm) * shade;
              float n = rng.range(-8.f, 8.f);       /* coarse stone chip noise */
              cr += n;
              cg += n;
              cb += n;
              /* Dark soot/grime streaks clinging just above the block's
                 bottom edge. lx-local wavy mask: brick boundaries are
                 mortar, so there is no discontinuity across the tile wrap.
                 Derived from existing per-brick jitter (no extra RNG draws). */
              if (ly >= bh - 9) {
                float gy = (float)(ly - (bh - 9)) / 6.f;
                float phase = jit * 19.f + warm * 0.35f;
                float streak = 0.5f + 0.5f * std::sin((float)lx * 0.47f + phase +
                                                      0.6f * std::sin((float)lx * 0.19f + phase * 1.7f));
                float g = (0.30f + 0.70f * streak) * gy * gy * 0.36f;
                cr *= 1.f - g;
                cg *= 1.f - g;
                cb *= 1.f - g;
                hv -= 0.04f * g;
              }
            }
            hh[(size_t)wy * W + wx] = clamp01(hv);
            alb.set(wx, wy, u8c(cr), u8c(cg), u8c(cb), 255);
          }
        }
      }
    }
    int nCrack = rng.irange(5, 8);
    for (int i = 0; i < nCrack; ++i) {
      float sx = rng.range(0.f, (float)W), sy = rng.range(0.f, (float)Hh);
      int steps = rng.irange(40, 95);
      crackWalk(hh, W, Hh, &alb, rng, sx, sy, steps, 0.44f, 24, 26, 31, 0.85f, true);
    }
    /* 520 main-stream chips (frozen count, preserves every downstream
       texture's RNG draws) plus 160 extra chips from a dedicated sub-rng. */
    for (int i = 0; i < 680; ++i) {
      Rng& cs = (i < 520) ? rng : chipRng;
      float x = cs.range(0.f, (float)W), y = cs.range(0.f, (float)Hh);
      float rad = cs.range(0.8f, 2.8f);
      float dh = cs.range(-0.19f, 0.19f);
      bool light = cs.chance(0.5f);
      float a = cs.range(0.22f, 0.56f);
      if (light) blendDot(alb, x, y, rad, 146, 152, 162, a, true);
      else blendDot(alb, x, y, rad, 34, 38, 44, a, true);
      addHeightBlob(hh, W, Hh, x, y, rad, dh, 0, 1.2f, true);
    }
    /* ---- r15: larger chipped-ashlar blocks (dedicated sub-RNGs only) ----
       The legacy 26x64 brick loop above is kept verbatim so the main RNG
       stream — and every downstream texture — stays byte-identical. This
       overlay replaces its colour/height with 64x128 ashlar blocks (4 courses
       x 2 staggered columns; 2:1, ~0.45m x 0.90m at kStoneWoodTile=1.8m)
       with 3px mortar grooves,
       bevels, corner erosion, chisel marks, soot and lichen. Both bh and
       bw divide 256, so courses and staggered joints wrap exactly. */
    {
      std::fill(hh.begin(), hh.end(), 0.5f);
      alb.resize(W, Hh, 96, 100, 106, 255);
      Rng ar(seed ^ 0xA5A81DF0C0DE1234ull);
      const int abh = 64, abw = 128; /* 4 courses x 2 staggered columns */
      float bJit[4][2], bWarm[4][2], bFace[4][2], bTx[4][2], bTy[4][2], bSoot[4][2];
      for (int ri = 0; ri < 4; ++ri) {
        for (int ci = 0; ci < 2; ++ci) {
          bJit[ri][ci] = ar.range(0.80f, 1.18f);
          bWarm[ri][ci] = ar.range(-4.f, 4.f);
          bFace[ri][ci] = ar.range(0.76f, 0.93f);
          bTx[ri][ci] = ar.range(-0.035f, 0.035f);
          bTy[ri][ci] = ar.range(-0.035f, 0.035f);
          bSoot[ri][ci] = ar.range(0.0f, 1.0f);
        }
      }
      float mPhase = ar.range(0.f, 2.f * kPi);
      for (int y = 0; y < Hh; ++y) {
        /* Quarter-block offsets keep the UV wrap in mid-face for both even
           and odd courses, so no contrast step lands on the tile boundary. */
        int yy = (y + abh / 4) % Hh;
        int ri = yy / abh, ly = yy - ri * abh;
        float off = (ri % 2) ? abw * 0.5f : 0.f;
        for (int x = 0; x < W; ++x) {
          int u = x + (int)off + abw / 4;
          int ci = ((u / abw) % 2 + 2) % 2;
          int lx = u - (u / abw) * abw;
          /* Wavy local course/joint jitter makes arrises chipped, not ruled. */
          float edgeWob = 0.9f * std::sin((float)lx * 0.37f + mPhase + (float)ri * 1.7f) +
                          0.5f * std::sin((float)ly * 0.61f - mPhase + (float)ci * 2.1f);
          float dRight = (float)(abw - 1 - lx) + edgeWob;
          float dBot = (float)(abh - 1 - ly) + edgeWob;
          float dEdge = std::min(dRight, dBot);
          bool mortar = dEdge < 2.6f;
          float hv, cr, cg, cb;
          if (mortar) {
            float mj = ar.range(0.88f, 1.12f);
            hv = 0.10f + ar.range(-0.035f, 0.045f); /* deep mortar groove */
            cr = 40.f * mj; cg = 42.f * mj; cb = 46.f * mj;
          } else {
            float face = bFace[ri][ci];
            float tilt = bTx[ri][ci] * ((float)lx / (float)abw - 0.5f) +
                         bTy[ri][ci] * ((float)ly / (float)abh - 0.5f);
            hv = face + tilt + ar.range(-0.025f, 0.025f);
            /* 3px bevel ramp from arris down to the flat face. */
            float bev = clamp01((dEdge - 2.6f) / 3.4f);
            hv = lerpf(0.30f, hv, bev);
            float shade = 1.f;
            if (ly <= 1) shade *= 1.22f;          /* top arris catches light */
            else if (lx <= 1) shade *= 1.10f;
            if (dEdge < 5.0f) shade *= lerpf(0.68f, 1.f, clamp01((dEdge - 2.6f) / 2.4f));
            cr = (101.f * bJit[ri][ci] + bWarm[ri][ci]) * shade;
            cg = (105.f * bJit[ri][ci]) * shade;
            cb = (111.f * bJit[ri][ci] - bWarm[ri][ci]) * shade;
            /* Chisel / hewing grain: diagonal periodic tooth marks + coarse
               mineral speckle, both wrap-safe. */
            float chisel = std::sin((float)(lx * 3 + ly) * 0.85f + mPhase +
                                    2.f * std::sin((float)ly * 0.13f + (float)ci));
            float grainN = ar.range(-6.f, 6.f);
            float d = 3.2f * chisel * (0.45f + 0.55f * bSoot[ri][ci]) + grainN;
            cr += d; cg += d; cb += d;
            hv -= 0.018f * std::max(0.f, chisel);
            /* Bottom-edge soot/grime streaks clinging above the joint. */
            if (ly >= abh - 12) {
              float gy = (float)(ly - (abh - 12)) / 9.f;
              float streak = 0.5f + 0.5f * std::sin((float)lx * 0.41f + bSoot[ri][ci] * 13.f +
                                                    0.7f * std::sin((float)lx * 0.17f));
              float g = (0.25f + 0.75f * streak) * gy * gy * (0.26f + 0.20f * bSoot[ri][ci]);
              cr *= 1.f - g; cg *= 1.f - g; cb *= 1.f - g;
              hv -= 0.04f * g;
            }
          }
          hh[(size_t)y * W + x] = clamp01(hv);
          alb.set(x, y, u8c(cr), u8c(cg), u8c(cb), 255);
        }
      }
      /* Corner erosion: angular bites taken out of the 16 block corners
         (4 courses x 2 vertical joints x 2 course edges), darker core plus
         a rim of exposed fresh stone. Toroidal distance -> seamless wrap. */
      for (int ri = 0; ri < 4; ++ri) {
        float off = (ri % 2) ? abw * 0.5f : 0.f;
        for (int k = 0; k < 2; ++k) {
          float xj = wrapIdx(k * abw - (int)off, W) - (float)abw * 0.25f - 0.5f;
          for (int e = 0; e < 2; ++e) {
            if (!ar.chance(0.80f)) continue;
            float yj = ri * abh + (e ? (float)abh - 0.5f : -0.5f) - (float)abh * 0.25f;
            float rad = ar.range(4.f, 11.f);
            float dpx = ar.range(0.65f, 1.15f);
            int x0 = (int)std::floor(xj - rad), x1 = (int)std::ceil(xj + rad);
            int y0 = (int)std::floor(yj - rad), y1 = (int)std::ceil(yj + rad);
            for (int yy = y0; yy <= y1; ++yy) {
              for (int xx = x0; xx <= x1; ++xx) {
                /* Toroidal shortest offset so a corner at x=0 bites both edges. */
                float dx = (float)xx - xj;
                if (dx > (float)W * 0.5f) dx -= (float)W;
                if (dx < -(float)W * 0.5f) dx += (float)W;
                float dy = (float)yy - yj;
                if (dy > (float)Hh * 0.5f) dy -= (float)Hh;
                if (dy < -(float)Hh * 0.5f) dy += (float)Hh;
                float dist = std::pow(std::abs(dx), 1.6f) + std::pow(std::abs(dy * dpx), 1.6f);
                float f = dist / std::pow(rad, 1.6f);
                if (f >= 1.f) continue;
                int ox, oy;
                if (!resolveXY(xx, yy, W, Hh, true, ox, oy)) continue;
                size_t idx = (size_t)oy * W + ox;
                float cut = std::pow(1.f - f, 0.7f);
                hh[idx] = clamp01(hh[idx] - 0.42f * cut);
                alb.blend(ox, oy, 38, 41, 47, 0.62f * cut);
                if (f > 0.68f) alb.blend(ox, oy, 148, 153, 160, 0.28f * (f - 0.68f) / 0.32f);
              }
            }
          }
        }
      }
      /* Short diagonal chisel gouges (light/dark pair) across block faces. */
      for (int i = 0; i < 260; ++i) {
        float sx = ar.range(0.f, (float)W), sy = ar.range(0.f, (float)Hh);
        int len = ar.irange(4, 13);
        float ang = (ar.chance(0.5f) ? 0.55f : -0.55f) + ar.range(-0.18f, 0.18f);
        bool cut = ar.chance(0.55f);
        for (int s = 0; s < len; ++s) {
          int ox, oy;
          if (!resolveXY((int)std::lround(sx + std::cos(ang) * s),
                         (int)std::lround(sy + std::sin(ang) * s), W, Hh, true, ox, oy)) continue;
          hh[(size_t)oy * W + ox] = clamp01(hh[(size_t)oy * W + ox] + (cut ? -0.045f : 0.03f));
          if (cut) alb.blend(ox, oy, 44, 47, 53, 0.22f);
          else alb.blend(ox, oy, 146, 151, 158, 0.16f);
        }
      }
      /* Sparse lichen and soot creep, biased toward block lower edges. */
      for (int i = 0; i < 55; ++i) {
        float x = ar.range(0.f, (float)W), y = ar.range(0.f, (float)Hh);
        float ry = (float)(y - (int)y) / (float)abh;
        float rx = ar.range(3.f, 11.f);
        bool lich = ar.chance(0.45f);
        float a = ar.range(0.10f, 0.28f) * (0.6f + 0.8f * ry);
        if (lich) blendEllipse(alb, x, y, rx, rx * ar.range(0.35f, 0.75f), 86, 96, 80, a, true);
        else blendEllipse(alb, x, y, rx * 1.4f, rx * 0.7f, 32, 35, 40, a * 1.1f, true);
        if (lich) addHeightBlob(hh, W, Hh, x, y, rx * 0.5f, 0.03f, 0, 1.f, true);
      }
      /* Fracture hairlines crossing blocks and joints. */
      for (int i = 0; i < 7; ++i) {
        float sx = ar.range(0.f, (float)W), sy = ar.range(0.f, (float)Hh);
        hairlineCrack(hh, W, Hh, &alb, ar, sx, sy, ar.irange(25, 70), 0.26f,
                      24, 26, 31, 0.60f, true);
      }
      /* Fine mineral chips from a dedicated stream. */
      for (int i = 0; i < 420; ++i) {
        float x = ar.range(0.f, (float)W), y = ar.range(0.f, (float)Hh);
        float rad = ar.range(0.7f, 2.4f);
        float dh = ar.range(-0.11f, 0.11f);
        bool light = ar.chance(0.5f);
        float a = ar.range(0.16f, 0.42f);
        if (light) blendDot(alb, x, y, rad, 144, 150, 158, a, true);
        else blendDot(alb, x, y, rad, 32, 36, 42, a, true);
        addHeightBlob(hh, W, Hh, x, y, rad, dh, 0, 1.2f, true);
      }
    }
    t.stone.albedo = alb;
    Image stoneH = heightImage(hh, W, Hh);
    t.stone.normal = heightToNormal(stoneH, 4.0f);
    t.stone.roughness = roughnessImage(hh, W, Hh, 0.94f, 0.24f);
    t.stoneHeight = stoneH;
  }

  /* ---------------- ground: 512, cold ash/snow-dusted earth ---------------- */
  {
    const int W = 512, Hh = 512;
    std::vector<float> hh((size_t)W * Hh, 0.5f);
    int nMound = rng.irange(34, 44);
    for (int i = 0; i < nMound; ++i) {
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(36.f, 120.f);
      float delta = rng.range(0.14f, 0.32f) * rng.sign() * 0.45f; /* r15: subdue smooth mounds */
      addHeightBlob(hh, W, Hh, x, y, rad, delta, 1, 1.f, true);
    }
    for (int i = 0; i < 2200; ++i) { /* grain */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(0.8f, 2.2f);
      float delta = rng.range(-0.16f, 0.16f);
      addHeightBlob(hh, W, Hh, x, y, rad, delta, 0, 1.f, true);
    }
    /* v8 albedo rework: paler/colder earth + finer muted patches. Height
       field above is untouched. Main-stream draws for the 26 patches,
       pixel noise, speckle and sparkles keep their exact count/order.
       Cluster centres/extra clusters and fine grain use dedicated
       sub-rngs; the main stream is rewound to its pre-cluster position
       before sparkles, so every downstream texture stays byte-identical
       (harness-verified). */
    Image alb(W, Hh, 98, 102, 108, 255); /* neutral dark slate earth (was 88,100,118) */
    for (int i = 0; i < 26; ++i) {     /* soft cold-light / dark patches, shrunk */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rx = rng.range(30.f, 110.f);
      float ry = rx * rng.range(0.5f, 1.f);
      float a = rng.range(0.10f, 0.22f) * 0.55f; /* r15: less smooth FBM blotching */
      if (rng.chance(0.55f)) blendEllipse(alb, x, y, rx, ry, 118, 123, 131, a, true);
      else blendEllipse(alb, x, y, rx, ry, 83, 87, 93, a, true);
    }
    addPixelNoise(alb, rng, 4.f);
    int nSp = rng.irange(215, 270); /* earth speckle halved (was 430-540): snow covers much of it; +60 sparkles stays <=600 dots */
    for (int i = 0; i < nSp; ++i) {
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(0.8f, 2.8f);
      float a = rng.range(0.10f, 0.28f) * 0.5f; /* muted: was a contrast outlier on paler earth */
      if (rng.chance(0.5f)) blendDot(alb, x, y, rad, 150, 156, 164, a, true);
      else blendDot(alb, x, y, rad, 78, 82, 88, a, true);
    }
    /* Pale dusting over the earth (albedo only; height field intentionally
       unchanged — thin dusting, normal still reads as earth relief).
       Broken clusters, not solid patches: the first 78 cluster slots draw
       centres/radii from the main stream exactly as before (same count/
       order); 52 extra finer clusters draw from a dedicated sub-rng so
       the main stream position is unchanged for sparkles and every later
       texture. Each cluster renders from a sub-stream as many small
       feathered ellipses (wide halo, capped core) plus fine dots. All of
       it accumulates into one coverage buffer and composites once toward
       muted pale dust (122,136,156), so overlapping pieces saturate
       smoothly instead of stacking into bright spots. Same toroidal
       falloffs, so wrap seams stay clean. */
    {
      std::vector<float> cov((size_t)W * Hh, 0.f);
      auto addEllipseCov = [&](float cx, float cy, float erx, float ery, float amp) {
        if (erx <= 0.f || ery <= 0.f || amp <= 0.f) return;
        int x0 = (int)std::floor(cx - erx), x1 = (int)std::ceil(cx + erx);
        int y0 = (int)std::floor(cy - ery), y1 = (int)std::ceil(cy + ery);
        for (int y = y0; y <= y1; ++y) {
          for (int x = x0; x <= x1; ++x) {
            float nx = ((float)x - cx) / erx, ny = ((float)y - cy) / ery;
            float en = std::sqrt(nx * nx + ny * ny);
            if (en >= 1.f) continue;
            float wgt = amp * 0.5f * (1.f + std::cos(kPi * en));
            int ox, oy;
            if (!resolveXY(x, y, W, Hh, true, ox, oy)) continue;
            size_t idx = (size_t)oy * W + ox;
            cov[idx] += wgt;
          }
        }
      };
      auto addDotCov = [&](float cx, float cy, float rad, float amp) {
        if (rad <= 0.f || amp <= 0.f) return;
        int x0 = (int)std::floor(cx - rad), x1 = (int)std::ceil(cx + rad);
        int y0 = (int)std::floor(cy - rad), y1 = (int)std::ceil(cy + rad);
        for (int y = y0; y <= y1; ++y) {
          for (int x = x0; x <= x1; ++x) {
            float dx = (float)x - cx, dy = (float)y - cy;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d >= rad) continue;
            float f = d / rad;
            float wgt = amp * std::pow(1.f - f, 1.3f);
            int ox, oy;
            if (!resolveXY(x, y, W, Hh, true, ox, oy)) continue;
            cov[(size_t)oy * W + ox] += wgt;
          }
        }
      };
      Rng dust(seed ^ 0xD0571C6A9E3779B9ull);
      Rng extra(seed ^ 0xE57A5EED12345678ull);
      for (int i = 0; i < 130; ++i) {
        bool fromMain = (i < 78); /* first 78 keep main-stream slots (frozen downstream) */
        Rng& csrc = fromMain ? rng : extra;
        float x = csrc.range(0.f, (float)W), y = csrc.range(0.f, (float)Hh);
        float rx = csrc.range(12.f, 40.f);
        float ry = rx * csrc.range(0.5f, 1.f);
        float a = csrc.range(0.12f, 0.24f) * 0.65f; /* r15: tighter dusting, no soft washes */
        int nPiece = dust.irange(10, 16);
        for (int j = 0; j < nPiece; ++j) {
          float ang = dust.range(0.f, 2.f * kPi);
          float rr = std::sqrt(dust.f01());
          float px = x + std::cos(ang) * rr * rx;
          float py = y + std::sin(ang) * rr * ry;
          float prx = std::max(4.f, rx * dust.range(0.15f, 0.35f));
          float pry = prx * dust.range(0.55f, 1.f);
          float pa = a * dust.range(0.5f, 1.f);
          addEllipseCov(px, py, prx * 1.7f, pry * 1.7f, pa * 0.30f); /* wide halo */
          addEllipseCov(px, py, prx, pry, pa * 0.35f);                /* soft core */
        }
        int nDot = dust.irange(6, 12);
        for (int j = 0; j < nDot; ++j) {
          float ang = dust.range(0.f, 2.f * kPi);
          float rr = std::sqrt(dust.f01());
          float px = x + std::cos(ang) * rr * rx * 1.15f;
          float py = y + std::sin(ang) * rr * ry * 1.15f;
          float rad = dust.range(1.2f, 4.5f);
          float da = a * dust.range(0.25f, 0.5f);
          addDotCov(px, py, rad, da);
        }
      }
      /* Composite once: soft saturation (1-exp(-cov)) caps overlaps. */
      const float sr = 118.f, sg = 123.f, sb = 131.f; /* neutral pale dust (was 122,136,156) */
      for (int y = 0; y < Hh; ++y) {
        for (int x = 0; x < W; ++x) {
          size_t idx = (size_t)y * W + x;
          float t = 1.f - std::exp(-cov[idx]);
          if (t <= 0.001f) continue;
          uint8_t* p = alb.px(x, y);
          p[0] = u8c(p[0] + (sr - (float)p[0]) * t);
          p[1] = u8c(p[1] + (sg - (float)p[1]) * t);
          p[2] = u8c(p[2] + (sb - (float)p[2]) * t);
        }
      }
    }
    /* Fine grain breakup over the whole tile, AFTER patches: ~1800 dots
       of +-6 value jitter plus ~500 slightly darker cold dots to break
       patch interiors. Dedicated sub-rng (seed^const) so the main stream
       — and therefore every downstream texture — is untouched. Wrap-
       aware. Placed before sparkles so sparkles read on top. */
    {
      Rng gr(seed ^ 0xC01DBEEF9A3779B9ull);
      for (int i = 0; i < 1800; ++i) {
        float x = gr.range(0.f, (float)W), y = gr.range(0.f, (float)Hh);
        float rad = gr.range(0.6f, 2.4f);
        float dv = gr.range(-6.f, 6.f);
        float a = 0.5f * gr.range(0.55f, 1.f);
        int x0 = (int)std::floor(x - rad), x1 = (int)std::ceil(x + rad);
        int y0 = (int)std::floor(y - rad), y1 = (int)std::ceil(y + rad);
        for (int yy = y0; yy <= y1; ++yy) {
          for (int xx = x0; xx <= x1; ++xx) {
            float dx = (float)xx - x, dy = (float)yy - y;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d >= rad) continue;
            float wgt = a * std::pow(1.f - d / rad, 1.3f);
            int ox, oy;
            if (!resolveXY(xx, yy, W, Hh, true, ox, oy)) continue;
            uint8_t* p = alb.px(ox, oy);
            p[0] = u8c(p[0] + dv * wgt);
            p[1] = u8c(p[1] + dv * wgt);
            p[2] = u8c(p[2] + dv * wgt);
          }
        }
      }
      for (int i = 0; i < 500; ++i) {
        float x = gr.range(0.f, (float)W), y = gr.range(0.f, (float)Hh);
        float rad = gr.range(1.2f, 3.2f);
        float a = 0.4f * gr.range(0.55f, 1.f);
        blendDot(alb, x, y, rad, 126, 132, 140, a, true);
      }
    }
    for (int i = 0; i < 60; ++i) { /* frost sparkles, dimmed further (was *0.55) */
      float x = rng.range(0.f, (float)(W - 1)), y = rng.range(0.f, (float)(Hh - 1));
      float rad = rng.range(0.7f, 1.9f);
      float a = rng.range(0.45f, 0.9f) * 0.55f * 0.25f;
      blendDot(alb, x, y, rad, 206, 214, 224, a, true);
      if (rng.chance(0.3f)) blendDot(alb, x, y, rad * 0.45f, 236, 240, 246, 0.5f * 0.25f, true);
    }
    /* Crystalline grain + subtle wind-ripple streaks (albedo + height ->
       normal/roughness). All periodic in x/y with integer cycles or per-pixel
       from a dedicated sub-rng, so the tile wraps cleanly and the main RNG
       stream (and every downstream texture) is untouched. */
    {
      Rng cr(seed ^ 0xC4A5711E5EED1234ull);
      float rp = cr.range(0.f, 2.f * kPi), rp2 = cr.range(0.f, 2.f * kPi);
      for (int y = 0; y < Hh; ++y) {
        float fy = (float)y / (float)Hh;
        for (int x = 0; x < W; ++x) {
          float fx = (float)x / (float)W;
          float warp = 0.28f * std::sin(2.f * kPi * (2.f * fx + 1.f * fy) + rp) +
                       0.14f * std::sin(2.f * kPi * (3.f * fx - 2.f * fy) + rp2);
          float ripple = std::sin(2.f * kPi * (24.f * (fy + warp * 0.08f)) + rp);
          float fineRipple = std::sin(2.f * kPi * (48.f * (fy + warp * 0.05f)) + rp2);
          size_t idx = (size_t)y * W + x;
          float crystal = cr.range(-1.f, 1.f);
          hh[idx] = clamp01(hh[idx] + 0.016f * ripple + 0.008f * fineRipple + 0.022f * crystal);
          uint8_t* p = alb.px(x, y);
          float dv = 1.75f * ripple + 0.85f * fineRipple + 3.0f * crystal;
          p[0] = u8c(p[0] + dv);
          p[1] = u8c(p[1] + dv);
          p[2] = u8c(p[2] + dv * 0.95f);
        }
      }
    }
    /* ---- r15: cracked flagstone / broken stone plates (dedicated sub-RNG) ----
       10x10 toroidal jittered Voronoi cells (~0.6m plates at kGroundTile=6m),
       domain-warped by periodic sines for jagged chipped edges. Dark mortar
       seams with fine ash/dust caught in crevices, per-plate tilt/tone,
       hairline fractures, dry-grass flecks and pebble micro-relief. Mean
       luminance is held near the v13 value (~102) and B/R stays cool slate.
       Every RNG draw is from seed^const, so rock/snow/wood/... are frozen. */
    {
      Rng fr(seed ^ 0xF1A95105C0DE1234ull);
      const int N = 10;
      const float cell = (float)W / (float)N;
      float jx[N * N], jy[N * N], pTone[N * N], pH[N * N], pTx[N * N], pTy[N * N];
      for (int i = 0; i < N * N; ++i) {
        jx[i] = fr.range(-0.30f, 0.30f);
        jy[i] = fr.range(-0.30f, 0.30f);
        pTone[i] = fr.range(-6.5f, 6.5f);
        pH[i] = fr.range(-0.055f, 0.055f);
        pTx[i] = fr.range(-0.05f, 0.05f);
        pTy[i] = fr.range(-0.05f, 0.05f);
      }
      float p1 = fr.range(0.f, 2.f * kPi), p2 = fr.range(0.f, 2.f * kPi),
            p3 = fr.range(0.f, 2.f * kPi);
      std::vector<float> seamMask((size_t)W * Hh, 0.f);
      for (int y = 0; y < Hh; ++y) {
        float fy = (float)y / (float)Hh;
        for (int x = 0; x < W; ++x) {
          float fx = (float)x / (float)W;
          /* Periodic domain warp -> broken/jagged plate boundaries, exact wrap. */
          float wx = (float)x + 2.4f * std::sin(2.f * kPi * (3.f * fx + 2.f * fy) + p1) +
                     1.2f * std::sin(2.f * kPi * (6.f * fx - 4.f * fy) + p2);
          float wy = (float)y + 2.4f * std::sin(2.f * kPi * (-2.f * fx + 3.f * fy) + p2) +
                     1.2f * std::sin(2.f * kPi * (4.f * fx + 5.f * fy) + p3);
          int gx0 = (int)std::floor(wx / cell), gy0 = (int)std::floor(wy / cell);
          float d1 = 1e9f, d2 = 1e9f, ldx = 0.f, ldy = 0.f;
          int id1 = 0;
          for (int oy = -1; oy <= 1; ++oy) {
            for (int ox = -1; ox <= 1; ++ox) {
              int cx = gx0 + ox, cy = gy0 + oy;
              int g = wrapIdx(cy, N) * N + wrapIdx(cx, N);
              float px = ((float)cx + jx[g]) * cell;
              float py = ((float)cy + jy[g]) * cell;
              float dx = wx - px, dy = wy - py;
              float d = dx * dx + dy * dy;
              if (d < d1) {
                d2 = d1; d1 = d; id1 = g; ldx = dx; ldy = dy;
              } else if (d < d2) {
                d2 = d;
              }
            }
          }
          d1 = std::sqrt(d1); d2 = std::sqrt(d2);
          float gap = d2 - d1; /* px to the Voronoi bisector */
          /* Ragged edge width from periodic micro-noise + stateless hash. */
          float jag = 1.1f * std::sin(2.f * kPi * (17.f * fx - 13.f * fy) + p3) +
                      0.8f * (hash01((uint64_t)y * W + (uint64_t)x + 0x51A9ull) - 0.5f);
          float width = 2.4f + jag;
          float seam = clamp01(1.f - gap / std::max(0.7f, width));
          float bevel = clamp01((gap - 1.4f) / 3.8f);
          size_t idx = (size_t)y * W + x;
          seamMask[idx] = seam;
          /* Plate relief: flat-ish tilted face, deep seam, beveled arris. */
          float tilt = pTx[id1] * (ldx / cell) + pTy[id1] * (ldy / cell);
          float face = 0.68f + pH[id1] + tilt + 0.022f * (hash01((uint64_t)idx * 3ull + 7ull) - 0.5f);
          float ash = seam * (0.25f + 0.75f * hash01((uint64_t)idx * 7ull + 19ull));
          float hVal = lerpf(face * lerpf(0.82f, 1.f, bevel), 0.17f + 0.10f * ash, seam);
          hh[idx] = clamp01(hVal);
          /* Cool slate plate colour, near v13 luminance; dark mortar + ash. */
          float tone = pTone[id1];
          float pr = 99.f + tone, pg = 103.f + tone, pb = 109.f + tone;
          float arrisLight = (gap < 5.f) ? 1.07f : 1.f;
          pr *= arrisLight; pg *= arrisLight; pb *= arrisLight;
          float mr = 54.f, mg = 58.f, mb = 64.f;
          pr = lerpf(pr, mr, seam); pg = lerpf(pg, mg, seam); pb = lerpf(pb, mb, seam);
          /* Fine ash/dust settled in the crevices (never bright blotches). */
          float dustA = 0.34f * ash;
          pr = lerpf(pr, 126.f, dustA); pg = lerpf(pg, 130.f, dustA); pb = lerpf(pb, 136.f, dustA);
          alb.set(x, y, u8c(pr), u8c(pg), u8c(pb), 255);
        }
      }
      /* Hairline fracture lines branching off plate seams. */
      for (int i = 0; i < 34; ++i) {
        float sx = fr.range(0.f, (float)W), sy = fr.range(0.f, (float)Hh);
        hairlineCrack(hh, W, Hh, &alb, fr, sx, sy, fr.irange(14, 46), 0.24f,
                      36, 40, 46, 0.55f, true);
      }
      /* Small pebble grain: raised dark/light grit in albedo + height. */
      for (int i = 0; i < 1900; ++i) {
        float x = fr.range(0.f, (float)W), y = fr.range(0.f, (float)Hh);
        float rad = fr.range(0.6f, 2.0f);
        float dh = fr.range(-0.09f, 0.11f);
        bool light = fr.chance(0.45f);
        float a = fr.range(0.18f, 0.45f);
        if (light) blendDot(alb, x, y, rad, 132, 137, 144, a, true);
        else blendDot(alb, x, y, rad, 62, 66, 72, a, true);
        addHeightBlob(hh, W, Hh, x, y, rad, dh, 0, 1.1f, true);
      }
      /* Dry-grass flecks: short ochre/straw strokes, biased into crevices. */
      for (int i = 0; i < 300; ++i) {
        float sx = fr.range(0.f, (float)W), sy = fr.range(0.f, (float)Hh);
        int ix = wrapIdx((int)sx, W), iy = wrapIdx((int)sy, Hh);
        if (seamMask[(size_t)iy * W + ix] < 0.18f && !fr.chance(0.18f)) continue;
        float ang = fr.range(0.f, 2.f * kPi);
        int len = fr.irange(2, 6);
        float a = fr.range(0.30f, 0.62f);
        uint8_t r = u8c(fr.range(102.f, 126.f)), g = u8c(fr.range(94.f, 112.f)),
                b = u8c(fr.range(68.f, 84.f));
        for (int s = 0; s < len; ++s) {
          int ox, oy;
          if (!resolveXY((int)std::lround(sx + std::cos(ang) * s),
                         (int)std::lround(sy + std::sin(ang) * s), W, Hh, true, ox, oy)) continue;
          alb.blend(ox, oy, r, g, b, a * (1.f - 0.12f * s));
          hh[(size_t)oy * W + ox] = clamp01(hh[(size_t)oy * W + ox] + 0.025f);
        }
      }
    }
    t.ground.albedo = alb;
    Image groundH = heightImage(hh, W, Hh);
    t.ground.normal = heightToNormal(groundH, 2.4f);
    t.ground.roughness = roughnessImage(hh, W, Hh, 0.9f, 0.24f);
    t.groundHeight = groundH;
  }

  /* ---------------- rock: 256 pitted, strata-cracked ---------------- */
  {
    const int W = 256, Hh = 256;
    std::vector<float> hh((size_t)W * Hh, 0.55f);
    for (int i = 0; i < 16; ++i) {
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(30.f, 90.f);
      float delta = rng.range(0.08f, 0.20f) * rng.sign();
      addHeightBlob(hh, W, Hh, x, y, rad, delta, 1, 1.f, true);
    }
    for (int i = 0; i < 170; ++i) { /* pits */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(2.5f, 9.f);
      float delta = -rng.range(0.22f, 0.50f);
      addHeightBlob(hh, W, Hh, x, y, rad, delta, 0, 1.4f, true);
    }
    for (int i = 0; i < 50; ++i) { /* bumps */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(2.f, 6.f);
      float delta = rng.range(0.12f, 0.28f);
      addHeightBlob(hh, W, Hh, x, y, rad, delta, 0, 1.2f, true);
    }
    for (int i = 0; i < 1100; ++i) { /* grain */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(0.8f, 2.f);
      float delta = rng.range(-0.12f, 0.12f);
      addHeightBlob(hh, W, Hh, x, y, rad, delta, 0, 1.f, true);
    }
    Image alb(W, Hh, 69, 79, 94, 255); /* #454f5e */
    for (int i = 0; i < 14; ++i) {
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rx = rng.range(30.f, 95.f);
      float ry = rx * rng.range(0.5f, 1.f);
      float a = rng.range(0.10f, 0.20f);
      if (rng.chance(0.5f)) blendEllipse(alb, x, y, rx, ry, 96, 106, 122, a, true);
      else blendEllipse(alb, x, y, rx, ry, 42, 48, 58, a, true);
    }
    for (int y = 0; y < Hh; ++y) { /* top-lit gradient, cosine so it wraps seamlessly */
      float f = 1.f + 0.06f * std::cos(2.f * kPi * (float)y / (float)Hh);
      for (int x = 0; x < W; ++x) {
        uint8_t* p = alb.px(x, y);
        p[0] = u8c(p[0] * f);
        p[1] = u8c(p[1] * f);
        p[2] = u8c(p[2] * f);
      }
    }
    addPixelNoise(alb, rng, 4.f);
    for (int i = 0; i < 9; ++i) { /* strata lines, height + albedo together */
      float y0 = rng.range(10.f, (float)(Hh - 10));
      strataWalk(hh, W, Hh, &alb, rng, y0, 0.30f, 34, 38, 46, 0.55f);
    }
    for (int i = 0; i < 7; ++i) {
      float sx = rng.range(0.f, (float)W), sy = rng.range(0.f, (float)Hh);
      int steps = rng.irange(40, 110);
      crackWalk(hh, W, Hh, &alb, rng, sx, sy, steps, 0.30f, 32, 36, 44, 0.6f, true);
    }
    for (int i = 0; i < 650; ++i) {
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(0.8f, 3.f);
      float dh = rng.range(-0.08f, 0.08f);
      float a = rng.range(0.15f, 0.40f);
      if (rng.chance(0.5f)) blendDot(alb, x, y, rad, 132, 142, 158, a, true);
      else blendDot(alb, x, y, rad, 38, 42, 50, a, true);
      addHeightBlob(hh, W, Hh, x, y, rad, dh, 0, 1.f, true);
    }
    t.rock.albedo = alb;
    t.rock.normal = heightToNormal(heightImage(hh, W, Hh), 2.0f);
    t.rock.roughness = roughnessImage(hh, W, Hh, 0.95f, 0.18f);
  }

  /* ---------------- snow: 256 wind-blown slope snow ----------------
     Blue-white base with blue-grey shadow patches, horizontal wind
     streaks (sastrugi smears), fine grain, sparse grit and sparkle
     seeds. Height: soft drifts + warped sine sastrugi ridges running
     along +X (integer cycles across the tile height so it wraps) +
     fine grain. All blobs wrap-aware. */
  {
    const int W = 256, Hh = 256;
    std::vector<float> hh((size_t)W * Hh, 0.72f);
    for (int i = 0; i < 26; ++i) { /* soft drifts undulation +-0.06 */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(26.f, 90.f);
      float delta = rng.range(-0.06f, 0.06f) * 0.45f; /* r15: subdue cloudy drift blobs */
      addHeightBlob(hh, W, Hh, x, y, rad, delta, 1, 1.f, true);
    }
    /* Sastrugi: ridges along X, phase-warped by a low-freq wrapped field
       (sum of sines with integer cycles in both axes, rng phases). The
       ridge freq is k=14 cycles across the tile height (2pi*14/256), so
       sin(yy*freq) is periodic in y even though yy itself is warped. */
    float wph1 = rng.range(0.f, 2.f * kPi), wph2 = rng.range(0.f, 2.f * kPi),
          wph3 = rng.range(0.f, 2.f * kPi);
    const float warpAmp = 6.f; /* px */
    const float ridgeFreq = 14.f * 2.f * kPi / (float)Hh;
    for (int y = 0; y < Hh; ++y) {
      for (int x = 0; x < W; ++x) {
        float fx = (float)x / (float)W, fy = (float)y / (float)Hh;
        float warp = warpAmp * std::sin(2.f * kPi * (2.f * fx + 1.f * fy) + wph1) +
                     0.6f * warpAmp * std::sin(2.f * kPi * (1.f * fx - 2.f * fy) + wph2) +
                     0.3f * warpAmp * std::sin(2.f * kPi * (-3.f * fx + 1.f * fy) + wph3);
        float ridge = std::sin(((float)y + warp) * ridgeFreq);
        size_t idx = (size_t)y * W + x;
        hh[idx] = clamp01(hh[idx] + 0.05f * ridge);
      }
    }
    for (int i = 0; i < 1800; ++i) { /* fine grain height dots +-0.08 */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(0.7f, 1.7f);
      float delta = rng.range(-0.08f, 0.08f);
      addHeightBlob(hh, W, Hh, x, y, rad, delta, 0, 1.f, true);
    }
    Image alb(W, Hh, 224, 229, 236, 255); /* neutral blue-white base (was 222,231,243) */
    for (int i = 0; i < 22; ++i) { /* large soft blue-grey shadow patches */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rx = rng.range(30.f, 110.f);
      float ry = rx * rng.range(0.5f, 1.f);
      float a = rng.range(0.10f, 0.22f);
      blendEllipse(alb, x, y, rx, ry, 176, 184, 195, a, true);
    }
    for (int i = 0; i < 8; ++i) { /* faint bright drift crests */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rx = rng.range(26.f, 80.f);
      float ry = rx * rng.range(0.4f, 0.8f);
      float a = rng.range(0.08f, 0.15f);
      blendEllipse(alb, x, y, rx, ry, 238, 242, 248, a, true);
    }
    for (int i = 0; i < 120; ++i) { /* wind streaks: elongated smears along +X */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rx = rng.range(14.f, 42.f);
      float ry = rng.range(1.2f, 3.0f);
      float a = rng.range(0.12f, 0.28f);
      float dv = rng.range(-10.f, 10.f); /* +-10 value variation about the base */
      blendEllipse(alb, x, y, rx, ry, u8c(224.f + dv), u8c(229.f + dv), u8c(236.f + dv), a, true);
    }
    for (int i = 0; i < 2500; ++i) { /* fine grain speckle +-7-ish value */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(0.7f, 1.4f);
      float a = rng.range(0.35f, 0.70f);
      if (rng.chance(0.5f)) blendDot(alb, x, y, rad, 238, 241, 247, a, true);
      else blendDot(alb, x, y, rad, 198, 205, 214, a, true);
    }
    for (int i = 0; i < 40; ++i) { /* sparse grit */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(0.8f, 1.6f);
      float a = rng.range(0.5f, 0.8f);
      blendDot(alb, x, y, rad, 128, 138, 150, a, true);
    }
    for (int i = 0; i < 90; ++i) { /* sparkle seeds: near-white single px */
      int x = rng.irange(0, W - 1), y = rng.irange(0, Hh - 1);
      alb.set(x, y, 251, 253, 255, 255);
    }
    /* Crust micro-variation: dedicated sub-rng adds sparkle/crust grains to
       the height field (feeds normal) and a finer roughness modulation so
       glints read on the icy crust. Fully wrap-safe; no main-stream draws. */
    std::vector<float> crust((size_t)W * Hh, 0.f);
    {
      Rng mi(seed ^ 0x5E0A7C9E12345678ull);
      for (int y = 0; y < Hh; ++y) {
        for (int x = 0; x < W; ++x) {
          size_t idx = (size_t)y * W + x;
          float g = mi.range(-1.f, 1.f);
          float crustCell = std::sin(2.f * kPi * (14.f * (float)x / (float)W) + 0.7f) *
                            std::sin(2.f * kPi * (14.f * (float)y / (float)Hh) + 1.3f);
          hh[idx] = clamp01(hh[idx] + 0.018f * g + 0.010f * crustCell);
          crust[idx] = 0.045f * g + 0.025f * crustCell;
        }
      }
      for (int i = 0; i < 950; ++i) { /* sparkle crystal facets: locally smoother */
        float x = mi.range(0.f, (float)W), y = mi.range(0.f, (float)Hh);
        float rad = mi.range(0.6f, 1.6f);
        float amp = -mi.range(0.08f, 0.20f);
        addHeightBlob(hh, W, Hh, x, y, rad, amp * 0.10f, 0, 1.f, true);
        int x0 = (int)std::floor(x - rad), x1 = (int)std::ceil(x + rad);
        int y0 = (int)std::floor(y - rad), y1 = (int)std::ceil(y + rad);
        for (int yy = y0; yy <= y1; ++yy) {
          for (int xx = x0; xx <= x1; ++xx) {
            float d = std::sqrt((float)(xx - x) * (xx - x) + (float)(yy - y) * (yy - y));
            if (d >= rad) continue;
            int ox, oy;
            if (!resolveXY(xx, yy, W, Hh, true, ox, oy)) continue;
            crust[(size_t)oy * W + ox] += amp * std::pow(1.f - d / rad, 1.3f);
          }
        }
      }
    }
    /* r15: granular powder relief — crisp wind ripples + fine crystalline
       grain rather than smooth cloudy drifts. Dedicated sub-RNG only. */
    {
      Rng pw(seed ^ 0x5E0A7C9E87654321ull);
      float p1 = pw.range(0.f, 2.f * kPi), p2 = pw.range(0.f, 2.f * kPi);
      for (int y = 0; y < Hh; ++y) {
        float fy = (float)y / (float)Hh;
        for (int x = 0; x < W; ++x) {
          float fx = (float)x / (float)W;
          float warp = 0.12f * std::sin(2.f * kPi * (2.f * fx + fy) + p1);
          float ripple = std::sin(2.f * kPi * (28.f * (fy + warp)) + p2);
          float grain = pw.range(-1.f, 1.f);
          size_t idx = (size_t)y * W + x;
          hh[idx] = clamp01(hh[idx] + 0.035f * ripple + 0.028f * grain);
        }
      }
      for (int i = 0; i < 1400; ++i) { /* powder clumps / wind-packed pellets */
        float x = pw.range(0.f, (float)W), y = pw.range(0.f, (float)Hh);
        float rad = pw.range(0.6f, 1.7f);
        float dh = pw.range(-0.045f, 0.075f);
        addHeightBlob(hh, W, Hh, x, y, rad, dh, 0, 1.2f, true);
      }
    }
    t.snow.albedo = alb;
    Image snowH = heightImage(hh, W, Hh);
    t.snow.normal = heightToNormal(snowH, 1.35f);
    Image sr = roughnessImage(hh, W, Hh, 0.80f, 0.22f);
    for (size_t i = 0; i < (size_t)W * Hh; ++i) {
      uint8_t u = u8unit(clamp01((float)sr.rgba[i * 4] / 255.f + crust[i]));
      sr.rgba[i * 4] = sr.rgba[i * 4 + 1] = sr.rgba[i * 4 + 2] = u;
    }
    t.snow.roughness = sr;
    t.snowHeight = snowH;
  }

  /* ---------------- wood: 256 vertical grain ---------------- */
  {
    const int W = 256, Hh = 256;
    float p1 = rng.range(0.f, 2.f * kPi), p2 = rng.range(0.f, 2.f * kPi), p3 = rng.range(0.f, 2.f * kPi);
    float f1 = rng.range(0.18f, 0.30f), f2 = rng.range(0.50f, 0.80f), f3 = rng.range(1.20f, 2.0f);
    float prof[256];
    for (int x = 0; x < W; ++x) {
      prof[x] = clamp01(0.5f + 0.28f * std::sin((float)x * f1 + p1) + 0.16f * std::sin((float)x * f2 + p2) +
                        0.10f * std::sin((float)x * f3 + p3));
    }
    Image alb(W, Hh);
    std::vector<float> wh((size_t)W * Hh, 0.55f);
    for (int y = 0; y < Hh; ++y) {
      for (int x = 0; x < W; ++x) {
        float wob = std::sin((float)y * 0.02f + (float)x * 0.03f) * 1.6f +
                    std::sin((float)y * 0.005f + p1) * 1.2f;
        int xi = (int)std::lround((float)x + wob);
        xi = std::max(0, std::min(W - 1, xi));
        float tv = prof[xi];
        float n = rng.range(-5.f, 5.f);
        uint8_t r = u8c(lerpf(72.f, 150.f, tv) + n);
        uint8_t g = u8c(lerpf(50.f, 114.f, tv) + n);
        uint8_t b = u8c(lerpf(32.f, 78.f, tv) + n);
        alb.set(x, y, r, g, b, 255);
        wh[(size_t)y * W + x] = clamp01(0.40f + 0.38f * tv + 0.02f * n);
      }
    }
    for (int s = 0; s < 16; ++s) { /* darker wavy grain lines */
      float x0 = rng.range(0.f, (float)W);
      float ph = rng.range(0.f, 2.f * kPi);
      for (int y = 0; y < Hh; ++y) {
        float xx = x0 + std::sin((float)y * 0.025f + ph) * 2.2f +
                   std::sin((float)y * 0.006f + ph * 2.f) * 1.5f;
        int xi = wrapIdx((int)std::lround(xx), W);
        alb.blend(xi, y, 54, 38, 24, 0.4f);
        wh[(size_t)y * W + xi] = clamp01(wh[(size_t)y * W + xi] - 0.12f);
        if (rng.chance(0.3f)) alb.blend(wrapIdx(xi + 1, W), y, 54, 38, 24, 0.22f);
      }
    }
    /* ---- r15: rough-hewn timber (dedicated sub-RNGs only) ----
       Adze/hew facets across the grain, dark whorled knots, long splinters,
       and pale abraded wear near the ends where a sharpened palisade tip
       catches the light. Main RNG stream (and all later textures) frozen. */
    {
      Rng wr(seed ^ 0x70D1234C0FFEE123ull);
      /* Broad hewing facets: angled shallow cuts, periodic so wrap stays. */
      float hPhase = wr.range(0.f, 2.f * kPi);
      for (int y = 0; y < Hh; ++y) {
        float fy = (float)y / (float)Hh;
        for (int x = 0; x < W; ++x) {
          float fx = (float)x / (float)W;
          float facet = std::sin(2.f * kPi * (4.f * fx + 2.f * fy) + hPhase);
          float adze = std::pow(std::abs(facet), 10.f);
          float cut = (facet > 0.f) ? -adze : adze * 0.5f;
          size_t idx = (size_t)y * W + x;
          wh[idx] = clamp01(wh[idx] + 0.10f * cut);
          uint8_t* p = alb.px(x, y);
          float dv = 8.f * cut;
          p[0] = u8c(p[0] + dv); p[1] = u8c(p[1] + dv * 0.85f); p[2] = u8c(p[2] + dv * 0.7f);
        }
      }
      /* Dark knots with concentric whorled grain and a dented core. */
      for (int k = 0; k < 7; ++k) {
        float cx = wr.range(10.f, (float)(W - 10));
        float cy = wr.range(14.f, (float)(Hh - 14));
        float rx = wr.range(3.5f, 7.f), ry = rx * wr.range(1.3f, 2.1f);
        int x0 = (int)std::floor(cx - rx * 2.6f), x1 = (int)std::ceil(cx + rx * 2.6f);
        int y0 = (int)std::floor(cy - ry * 1.8f), y1 = (int)std::ceil(cy + ry * 1.8f);
        for (int yy = y0; yy <= y1; ++yy) {
          for (int xx = x0; xx <= x1; ++xx) {
            float dx = ((float)xx - cx) / rx, dy = ((float)yy - cy) / ry;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d >= 1.9f) continue;
            int ox, oy;
            if (!resolveXY(xx, yy, W, Hh, true, ox, oy)) continue;
            float ring = 0.5f + 0.5f * std::cos(d * 11.f);
            float core = clamp01(1.f - d / 0.85f);
            float a = clamp01(0.68f * core + 0.22f * ring * (1.f - d / 1.9f));
            alb.blend(ox, oy, 32, 22, 14, a);
            wh[(size_t)oy * W + ox] = clamp01(wh[(size_t)oy * W + ox] - 0.24f * core + 0.05f * ring);
          }
        }
      }
      /* Long splinters: tapered raised slivers of torn fibre. */
      for (int i = 0; i < 85; ++i) {
        float sx = wr.range(0.f, (float)W), sy = wr.range(0.f, (float)Hh);
        int len = wr.irange(10, 52);
        float drift = wr.range(-0.14f, 0.14f);
        bool pale = wr.chance(0.55f);
        float a = wr.range(0.25f, 0.60f);
        for (int s = 0; s < len; ++s) {
          float taper = std::sin(kPi * (float)s / (float)len);
          int ox, oy;
          if (!resolveXY((int)std::lround(sx + drift * s),
                         (int)std::lround(sy + s), W, Hh, true, ox, oy)) continue;
          if (pale) alb.blend(ox, oy, 160, 130, 92, a * taper);
          else alb.blend(ox, oy, 42, 30, 20, a * taper);
          wh[(size_t)oy * W + ox] = clamp01(wh[(size_t)oy * W + ox] +
                                            (pale ? 0.11f : -0.12f) * taper);
        }
      }
      /* Sharpened-tip wear: abraded pale fibres + blade scuffs near the ends
         of the timber UV (y close to 0 / Hh); cosine-tapered so V wraps clean. */
      for (int y = 0; y < Hh; ++y) {
        float end = std::max(0.f, 1.f - std::min((float)y, (float)(Hh - 1 - y)) / 26.f);
        if (end <= 0.f) continue;
        for (int x = 0; x < W; ++x) {
          float fx = (float)x / (float)W;
          float scuff = 0.5f + 0.5f * std::sin(2.f * kPi * (9.f * fx + 3.f * (float)y / (float)Hh));
          float a = 0.26f * end * end * (0.4f + 0.6f * scuff);
          alb.blend(x, y, 174, 146, 108, a);
          wh[(size_t)y * W + x] = clamp01(wh[(size_t)y * W + x] + 0.05f * end * scuff);
        }
      }
      /* Coarse bark/char grit. */
      for (int i = 0; i < 900; ++i) {
        float x = wr.range(0.f, (float)W), y = wr.range(0.f, (float)Hh);
        float rad = wr.range(0.6f, 1.9f);
        float dh = wr.range(-0.09f, 0.09f);
        bool dark = wr.chance(0.55f);
        if (dark) blendDot(alb, x, y, rad, 44, 32, 22, wr.range(0.14f, 0.36f), true);
        else blendDot(alb, x, y, rad, 156, 126, 90, wr.range(0.10f, 0.28f), true);
        addHeightBlob(wh, W, Hh, x, y, rad, dh, 0, 1.f, true);
      }
      t.woodHeight = heightImage(wh, W, Hh);
      /* Wood PBR completion: tangent normal from the exact woodHeight bytes,
         plus a roughness map derived from the float relief with fine grain
         and longitudinal splinter variance. Raised hewn/worn ridges are a
         touch smoother (.78-.85), grain grooves and knots rougher (.90-.95).
         Dedicated phase RNG + stateless hash01: wood and woodHeight are
         byte-identical and no downstream RNG stream shifts. */
      t.woodNormal = heightToNormal(t.woodHeight, 2.5f);
      {
        Rng rr(seed ^ 0xA0B1C2D3E4F50617ull);
        float ph = rr.range(0.f, 2.f * kPi);
        Image rimg(W, Hh);
        for (int y = 0; y < Hh; ++y) {
          float fy = (float)y / (float)Hh;
          for (int x = 0; x < W; ++x) {
            float fx = (float)x / (float)W;
            size_t idx = (size_t)y * W + x;
            float h = wh[idx];
            float grain = hash01((uint64_t)idx * 11ull + 23ull) - 0.5f;
            float streak = std::sin(2.f * kPi * (12.f * fx + 2.f * fy) + ph);
            float rv = clampf(0.875f - 0.14f * (h - 0.55f) + 0.030f * grain +
                              0.012f * streak, 0.78f, 0.95f);
            uint8_t u = u8unit(rv);
            rimg.set(x, y, u, u, u, 255);
          }
        }
        t.woodRough = rimg;
      }
    }
    t.wood = alb;
  }

  /* ---------------- banner: 128x192 tattered sigil cloth ---------------- */
  {
    const int W = 128, Hh = 192;
    Image alb(W, Hh, 92, 79, 60, 255); /* #5c4f3c */
    for (int i = 0; i < 22; ++i) {
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rx = rng.range(12.f, 45.f);
      float ry = rx * rng.range(0.5f, 1.f);
      float a = rng.range(0.12f, 0.28f);
      if (rng.chance(0.5f)) blendEllipse(alb, x, y, rx, ry, 118, 102, 78, a, false);
      else blendEllipse(alb, x, y, rx, ry, 66, 54, 40, a, false);
    }
    addPixelNoise(alb, rng, 4.f);
    /* Sigil: ring + vertical stroke through it. */
    const float cx = 64.f, cy = 80.f, R = 30.f;
    for (int y = 0; y < Hh; ++y) {
      for (int x = 0; x < W; ++x) {
        float dx = (float)x - cx, dy = (float)y - cy;
        float d = std::sqrt(dx * dx + dy * dy);
        bool ring = std::abs(d - R) <= 1.6f;
        bool vert = std::abs((float)x - cx) <= 1.f && y >= (int)(cy - R - 10.f) && y <= (int)(cy + R + 10.f);
        if (ring || vert) alb.blend(x, y, 34, 28, 20, 0.82f);
      }
    }
    for (int i = 0; i < 8; ++i) { /* weather the sigil a touch */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rx = rng.range(10.f, 40.f);
      float a = 0.06f;
      blendEllipse(alb, x, y, rx, rx * 0.7f, 92, 79, 60, a, false);
    }
    int nTear = rng.irange(4, 6);
    for (int i = 0; i < nTear; ++i) { /* bottom tears: clear-alpha triangles */
      float apexX = rng.range(8.f, (float)(W - 8));
      float depth = rng.range(16.f, 44.f);
      float halfBase = rng.range(5.f, 12.f);
      float ax = apexX, ay = (float)Hh - depth;
      float bx = apexX - halfBase, by = (float)Hh;
      float cxp = apexX + halfBase, cyp = (float)Hh;
      int y0 = std::max(0, (int)std::floor(ay)), y1 = Hh - 1;
      int x0 = std::max(0, (int)std::floor(std::min(ax, std::min(bx, cxp))) - 1);
      int x1 = std::min(W - 1, (int)std::ceil(std::max(ax, std::max(bx, cxp))) + 1);
      for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
          if (pointInTri((float)x, (float)y, ax, ay, bx, by, cxp, cyp)) {
            uint8_t* p = alb.px(x, y);
            p[0] = p[1] = p[2] = p[3] = 0;
          }
        }
      }
    }
    /* ---- r15: woven fabric, vertical folds, water/ash stains, frayed hems ----
       Dedicated sub-RNG only; the signature, tears and main RNG stream are
       preserved. Woven crosshatch + 3 vertical fold shadows read as draped
       cloth, not a flat brown rectangle; tide-lined water/ash stains and
       1px dangling threads at the torn hem sell weathering. */
    {
      Rng br(seed ^ 0xBA11E81C0DE12345ull);
      float fp = br.range(0.f, 2.f * kPi);
      for (int y = 0; y < Hh; ++y) {
        float fy = (float)y / (float)Hh;
        for (int x = 0; x < W; ++x) {
          uint8_t* p = alb.px(x, y);
          if (p[3] == 0) continue;
          float fx = (float)x / (float)W;
          /* 3 vertical draped folds, gently wavering down the banner. */
          float fold = std::sin(2.f * kPi * (3.f * fx) + fp +
                                0.35f * std::sin(2.f * kPi * fy + fp));
          /* Fine woven thread crosshatch (3px warp/weft). */
          float weave = 2.6f * std::sin(2.f * kPi * (float)x / 3.f) +
                        2.2f * std::sin(2.f * kPi * (float)y / 3.f);
          float shade = (1.f + 0.16f * fold);
          float dv = weave * (0.7f + 0.3f * fold);
          p[0] = u8c(p[0] * shade + dv);
          p[1] = u8c(p[1] * shade + dv * 0.90f);
          p[2] = u8c(p[2] * shade + dv * 0.78f);
        }
      }
      /* Water/ash stains with darker tide lines, biased toward fold troughs. */
      for (int i = 0; i < 20; ++i) {
        float x = br.range(0.f, (float)W), y = br.range(0.f, (float)Hh);
        float rx = br.range(5.f, 22.f), ry = rx * br.range(0.7f, 1.8f);
        bool ash = br.chance(0.55f);
        float a = br.range(0.10f, 0.26f);
        blendEllipse(alb, x, y, rx, ry, ash ? 54 : 42, ash ? 52 : 38,
                     ash ? 48 : 29, a, false);
        /* Ring/tide-line around the stain edge. */
        int x0 = std::max(0, (int)std::floor(x - rx)), x1 = std::min(W - 1, (int)std::ceil(x + rx));
        int y0 = std::max(0, (int)std::floor(y - ry)), y1 = std::min(Hh - 1, (int)std::ceil(y + ry));
        for (int yy = y0; yy <= y1; ++yy) {
          for (int xx = x0; xx <= x1; ++xx) {
            float en = std::sqrt(((float)xx - x) * ((float)xx - x) / (rx * rx) +
                                 ((float)yy - y) * ((float)yy - y) / (ry * ry));
            if (en > 0.82f && en < 1.15f && alb.px(xx, yy)[3] > 0) {
              alb.blend(xx, yy, 38, 34, 28, 0.20f * (1.f - std::abs(en - 0.98f) / 0.18f));
            }
          }
        }
      }
      /* Vertical water drips from the top hem. */
      for (int i = 0; i < 14; ++i) {
        float x = br.range(0.f, (float)W);
        int len = br.irange(16, 80);
        float a = br.range(0.08f, 0.20f);
        float wob = br.range(-0.08f, 0.08f);
        for (int y = 0; y < len; ++y) {
          int xx = wrapIdx((int)std::lround(x + wob * y), W);
          if (alb.px(xx, y)[3] > 0) alb.blend(xx, y, 44, 40, 34, a * (1.f - (float)y / (float)len));
        }
      }
      /* Frayed threads: dangling 1px strands along torn / bottom edges. */
      for (int i = 0; i < 140; ++i) {
        int x = br.irange(0, W - 1);
        int y = br.irange(Hh - 46, Hh - 2);
        uint8_t* p = alb.px(x, y);
        if (p[3] == 0) continue;
        bool edge = false;
        for (int dy = -1; dy <= 2 && !edge; ++dy) {
          int ny = y + dy;
          if (ny < 0 || ny >= Hh) continue;
          for (int dx = -2; dx <= 2; ++dx) {
            int nx = x + dx;
            if (nx >= 0 && nx < W && alb.px(nx, ny)[3] == 0) { edge = true; break; }
          }
        }
        if (!edge) continue;
        int len = br.irange(2, 9);
        float drift = br.range(-0.35f, 0.35f);
        uint8_t r = u8c(br.range(78.f, 114.f)), g = u8c(br.range(66.f, 98.f)),
                b = u8c(br.range(50.f, 74.f));
        for (int s = 0; s < len; ++s) {
          int nx = (int)std::lround((float)x + drift * s), ny = y + s;
          if (nx < 0 || nx >= W || ny >= Hh) break;
          alb.set(nx, ny, r, g, b, u8c(210.f * (1.f - (float)s / (float)len)));
        }
      }
      /* Tiny pinholes near the hem. */
      for (int i = 0; i < 40; ++i) {
        int x = br.irange(0, W - 1), y = br.irange(Hh - 30, Hh - 1);
        if (alb.px(x, y)[3] > 0 && br.chance(0.5f)) {
          uint8_t* p = alb.px(x, y);
          p[0] = p[1] = p[2] = p[3] = 0;
        }
      }
    }
    t.banner = alb;
  }

  /* ---------------- flame: 128x192 baked-gradient teardrop sprite ----------------
     Parametric teardrop half-width profile hw(t), t=0 at the base (bottom
     row) to t=1 at the tip (top row): widest at t=0.32, rounded base,
     tapering shoulder to a point. Alpha = horizontal falloff about the
     (slightly leaning) centreline * vertical falloff toward the tip;
     RGB is a baked flame gradient in sRGB (alpha silhouette unchanged):
       v = t (0 base -> 1 tip), e = dx/hw (0 centreline -> 1 edge)
       gradient(v): v=0 (255,170,80) -> v=.35 (255,110,25) ->
                    v=.65 (230,60,12) -> v=1 (160,30,8), piecewise linear
       hotter = (255,190,100)
       k = clamp01((1-e)*(1-0.7*v));  colour = lerp(gradient(v), hotter, k)
     Outside the alpha shape RGB = gradient(v) (alpha 0, so invisible). */
  {
    const int W = 128, Hh = 192;
    const float maxHW = 34.f;
    const float tw = 0.32f; /* widest point, from the base */
    const float cx0 = 63.5f;
    float lean = rng.range(-3.5f, 3.5f);
    Image alb(W, Hh, 255, 255, 255, 0);
    for (int y = 0; y < Hh; ++y) {
      float tv = 1.f - ((float)y + 0.5f) / (float)Hh; /* 0 base .. 1 tip */
      float cx = cx0 + lean * tv * tv;
      float hw;
      if (tv <= tw) {
        float s = (tw - tv) / tw;
        hw = maxHW * std::sqrt(std::max(0.f, 1.f - 0.38f * s * s));
      } else {
        float s = (tv - tw) / (1.f - tw);
        hw = maxHW * std::pow(std::max(0.f, 1.f - s * s), 0.55f);
      }
      /* baked gradient(v) per row (see header comment) */
      float gr, gg, gb;
      {
        const float gv[4] = {0.f, 0.35f, 0.65f, 1.f};
        const float gc[4][3] = {{255.f, 170.f, 80.f}, {255.f, 110.f, 25.f},
                                {230.f, 60.f, 12.f}, {160.f, 30.f, 8.f}};
        int seg = 0;
        while (seg < 2 && tv > gv[seg + 1]) ++seg;
        float ft = clamp01((tv - gv[seg]) / std::max(1e-6f, gv[seg + 1] - gv[seg]));
        gr = lerpf(gc[seg][0], gc[seg + 1][0], ft);
        gg = lerpf(gc[seg][1], gc[seg + 1][1], ft);
        gb = lerpf(gc[seg][2], gc[seg + 1][2], ft);
      }
      for (int x = 0; x < W; ++x) {
        float dx = std::abs((float)x + 0.5f - cx);
        if (hw <= 0.01f || dx >= hw) {
          alb.set(x, y, u8c(gr), u8c(gg), u8c(gb), 0);
          continue;
        }
        float hn = dx / hw;
        float horiz = std::pow(std::max(0.f, 1.f - hn * hn), 0.55f);
        float vert = 1.f - 0.7f * std::pow(tv, 1.5f);
        float a = clamp01(std::pow(horiz, 0.9f) * vert);
        float k = clamp01((1.f - hn) * (1.f - 0.7f * tv));
        float cr = lerpf(gr, 255.f, k), cg = lerpf(gg, 190.f, k), cb = lerpf(gb, 100.f, k);
        /* Slightly hotter yellow-white core near the base centre; fades out
           by t~0.35, so the alpha silhouette and deep-orange tips are intact. */
        float dTv = (tv - 0.06f) / 0.16f, dHn = hn / 0.38f;
        float core = std::exp(-(dTv * dTv)) * std::exp(-(dHn * dHn));
        float kc = 0.55f * core;
        cr = lerpf(cr, 255.f, kc);
        cg = lerpf(cg, 238.f, kc);
        cb = lerpf(cb, 185.f, kc);
        alb.set(x, y, u8c(cr), u8c(cg), u8c(cb), u8unit(a));
      }
    }
    t.flame = alb;
  }

  /* ---------------- glow: 128x128 radial falloff ---------------- */
  {
    const int W = 128, Hh = 128;
    Image alb(W, Hh, 255, 255, 255, 0);
    const float cx = 63.5f, cy = 63.5f, R = 64.f;
    for (int y = 0; y < Hh; ++y) {
      for (int x = 0; x < W; ++x) {
        float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy;
        float d = std::sqrt(dx * dx + dy * dy) / R;
        float a = (d >= 1.f) ? 0.f : std::pow(1.f - d, 2.1f);
        alb.set(x, y, 255, 255, 255, u8unit(clamp01(a)));
      }
    }
    t.glow = alb;
  }

  /* ---------------- streak: 128x32 chunky pixel-stepped snow dash ----------------
     One illustrated blizzard dash (not a laser scratch): a solid blocky body
     ~17-21 texels thick (50-66% of the 32px height -> ~2-4px on screen with
     the current world.cpp quad), ~55-78 texels long with 2-row stepped ragged
     ends, 4x2 chipped end notches, an optional crisp jagged interior break,
     4-level chunk brightness along the length, sparse 2x2 crumb holes and
     Bayer-crisp rim stipple. No smooth gaussian/pow-sin falloff anywhere;
     alpha is hard stepped (6 levels) and RGB is pure white with a 2px
     transparent border so additive blending has no alpha fringes or visible
     quad edges. Dedicated sub-RNG only: main stream (clothNormal/ice) untouched. */
  {
    const int W = 128, Hh = 32;
    Image alb(W, Hh, 255, 255, 255, 0);
    Rng sr(seed ^ 0x57EA4BAD1234C0DEull);
    uint64_t key = sr.next64(), key2 = sr.next64();
    int gap1 = 47 + (int)(7.f * sr.range(0.f, 1.f));
    for (int y = 2; y < Hh - 2; ++y) {
      int rb = y >> 1; /* 2-row chunky stepping */
      /* Integer stepped ends (per 2 rows) + 1-row chisel bites. */
      int l0 = 25 + (int)(12.f * hash01((uint64_t)rb * 131ull + key));
      int r0 = 103 - (int)(12.f * hash01((uint64_t)rb * 197ull + key + 7ull));
      float bite = hash01((uint64_t)y * 313ull + key2);
      int l = l0 + (bite < 0.24f ? 2 + (int)(5.f * hash01((uint64_t)y * 41ull + key)) : 0);
      int r = r0 - (bite > 0.76f ? 2 + (int)(5.f * hash01((uint64_t)y * 53ull + key)) : 0);
      for (int x = 2; x < W - 2; ++x) {
        if (x < l || x > r) continue;
        /* Blocky chipped ends: drop whole 4x2 cells near the tips. */
        int cx = x >> 2, cy2 = y >> 1;
        uint64_t cellH = (uint64_t)cx * 73ull + (uint64_t)cy2 * 151ull;
        if (x < l + 8 && hash01(cellH ^ key) < 0.20f) continue;
        if (x > r - 8 && hash01(cellH ^ (key + 19ull)) < 0.20f) continue;
        /* Centre + thickness vary in 16x2 blocks: pixel-stepped outline. */
        int xb = (x - 2) >> 4;
        uint64_t blockH = (uint64_t)rb * 271ull + (uint64_t)xb * 97ull + key2;
        int ctr = 16 + (int)std::lround(2.0f * (hash01(blockH) - 0.5f));
        int halfH = 8 + (int)(3.f * hash01(blockH + 11ull)); /* 8..10 -> 17..21 rows */
        int dy = std::abs(y - ctr);
        if (dy > halfH) continue;
        /* One crisp jagged interior break (3-4 px); varied dash lengths with
           some particles unbroken so the field mixes long and short dashes. */
        int g1x = gap1 + (int)std::lround(3.f * (hash01((uint64_t)y * 17ull + key) - 0.5f));
        bool brk1 = (x >= g1x && x < g1x + 4) && (hash01((uint64_t)rb * 59ull + key) > 0.42f);
        if (brk1) continue;
        /* 4-level chunky opacity along the dash (hard steps, no gradient). */
        float cv = hash01(cellH ^ (key2 + 5ull));
        float a = (cv < 0.16f) ? 0.60f : (cv < 0.38f ? 0.80f : (cv < 0.68f ? 0.94f : 1.0f));
        /* Crisp dim rim (outer row) and dim stepped tips. */
        if (dy >= halfH - 1) a *= 0.68f;
        if (x < l + 7 || x > r - 7) a *= 0.80f;
        /* Sparse 2x2 crumb holes + Bayer rim stipple only on dim chunks. */
        if (hash01(cellH + key + 37ull) < 0.040f) a *= 0.30f;
        if (a < 0.74f && bayer8f(x, y) > a * 1.12f) a *= 0.38f;
        /* Hard 6-level alpha quantization sells the illustrated paint dash. */
        a = std::floor(clamp01(a) * 6.f + 0.5f) / 6.f;
        if (a < 0.12f) continue;
        alb.set(x, y, 255, 255, 255, u8unit(a));
      }
    }
    t.streak = alb;
  }

  /* ---------------- clothNormal: 128 weave height -> normal ---------------- */
  {
    const int W = 128, Hh = 128;
    std::vector<float> hh((size_t)W * Hh, 0.55f);
    for (int y = 0; y < Hh; ++y) {
      for (int x = 0; x < W; ++x) {
        int dv = std::min(x % 6, 6 - (x % 6)); /* distance to nearest thread line */
        int dh = std::min(y % 6, 6 - (y % 6));
        float dipV = (dv == 0) ? 0.20f : (dv == 1 ? 0.07f : 0.f);
        float dipH = (dh == 0) ? 0.20f : (dh == 1 ? 0.07f : 0.f);
        float v = 0.55f - dipV - dipH;
        v += 0.03f * std::sin((float)x * 1.0471976f) * std::sin((float)y * 1.0471976f); /* 2pi/6 weave undulation */
        v += rng.range(-0.05f, 0.05f);
        hh[(size_t)y * W + x] = clamp01(v);
      }
    }
    for (int i = 0; i < 300; ++i) { /* noise dots */
      float x = rng.range(0.f, (float)W), y = rng.range(0.f, (float)Hh);
      float rad = rng.range(0.8f, 2.f);
      float delta = rng.range(-0.12f, 0.12f);
      addHeightBlob(hh, W, Hh, x, y, rad, delta, 0, 1.f, true);
    }
    t.clothNormal = heightToNormal(heightImage(hh, W, Hh), 1.1f);
  }

  /* ---------------- ice: 256 deep teal fractured ice (mat23) ----------------
     Dedicated sub-rngs only (seed ^ const) so no existing texture's RNG
     stream shifts. Diagonal fracture families and strata veins use integer
     cycle counts over the tile plus periodic warps, so all fields wrap
     seamlessly. Height -> normal via heightToNormal(strength 3.2) gives
     crisp faceted ridges; roughness varies .12-.38 around a .22 base. */
  {
    const int W = 256, Hh = 256;
    Rng ir(seed ^ 0x1CE5A17E5EED4321ull);
    Rng ic(seed ^ 0x1CE5B0A7C0FFEE11ull);
    float p1 = ir.range(0.f, 2.f * kPi), p2 = ir.range(0.f, 2.f * kPi);
    float pA = ir.range(0.f, 2.f * kPi), pB = ir.range(0.f, 2.f * kPi),
          pC = ir.range(0.f, 2.f * kPi), pS = ir.range(0.f, 2.f * kPi);
    std::vector<float> hh((size_t)W * Hh, 0.62f);
    std::vector<float> crack((size_t)W * Hh, 0.f);
    std::vector<float> strata((size_t)W * Hh, 0.f);
    std::vector<float> rim((size_t)W * Hh, 0.f);
    std::vector<float> grain((size_t)W * Hh, 0.f);
    for (int y = 0; y < Hh; ++y) {
      float fy = (float)y / (float)Hh;
      for (int x = 0; x < W; ++x) {
        float fx = (float)x / (float)W;
        float w = 0.045f * std::sin(2.f * kPi * (2.f * fx + 1.f * fy) + p1) +
                  0.025f * std::sin(2.f * kPi * (-1.f * fx + 3.f * fy) + p2);
        float ux = fx + w, uy = fy - 0.7f * w;
        /* Three diagonal fracture families (integer cycles -> toroidal). */
        float dA = std::abs(std::sin(kPi * (3.f * ux + 2.f * uy) + pA));
        float dB = std::abs(std::sin(kPi * (2.f * ux - 3.f * uy) + pB));
        float dC = std::abs(std::sin(kPi * (5.f * ux + 1.f * uy) + pC));
        float cA = std::pow(clamp01(1.f - dA / 0.075f), 1.3f);
        float cB = std::pow(clamp01(1.f - dB / 0.065f), 1.3f);
        float cC = std::pow(clamp01(1.f - dC / 0.050f), 1.3f);
        float c = std::max(cA, std::max(cB, cC));
        float rA = clamp01(1.f - std::abs(dA - 0.11f) / 0.075f) * 0.8f;
        float rB = clamp01(1.f - std::abs(dB - 0.10f) / 0.065f) * 0.6f;
        /* Angular strata veins: sharp crests, not soft clouds. */
        float s1 = std::pow(std::abs(std::cos(kPi * (2.f * ux - 5.f * uy) + pS)), 14.f);
        float s2 = std::pow(std::abs(std::cos(kPi * (4.f * ux + 3.f * uy) + p1)), 18.f);
        float s = std::max(s1, 0.65f * s2);
        float mottle = 0.5f + 0.5f * std::sin(2.f * kPi * (3.f * fx + 2.f * fy) + p2) *
                                   std::cos(2.f * kPi * (2.f * fx - 4.f * fy) + p1);
        float g = ir.range(-1.f, 1.f);
        size_t idx = (size_t)y * W + x;
        crack[idx] = c;
        strata[idx] = s;
        rim[idx] = std::max(rA, rB);
        grain[idx] = g;
        hh[idx] = clamp01(0.62f + 0.14f * s - 0.40f * c + 0.05f * std::max(rA, rB) +
                          0.045f * (mottle - 0.5f) + 0.025f * g);
      }
    }
    /* Irregular branching cracks on top of the periodic families. */
    Image crk(W, Hh, 255, 255, 255, 255);
    for (int i = 0; i < 10; ++i) {
      float sx = ic.range(0.f, (float)W), sy = ic.range(0.f, (float)Hh);
      int steps = ic.irange(35, 95);
      crackWalk(hh, W, Hh, &crk, ic, sx, sy, steps, 0.30f, 16, 16, 16, 0.70f, true);
    }
    Image alb(W, Hh);
    Image rough(W, Hh);
    for (int y = 0; y < Hh; ++y) {
      for (int x = 0; x < W; ++x) {
        size_t idx = (size_t)y * W + x;
        float c = std::max(crack[idx], 1.f - (float)crk.px(x, y)[0] / 255.f);
        float s = strata[idx], r = rim[idx], g = grain[idx];
        /* Deep teal base (52,92,116), desaturated cyan strata veins and
           crack rims, near-black fracture cores; cyan/G-B ~0.80. */
        float cr = 52.f + 7.f * g, cg = 92.f + 8.f * g, cb = 116.f + 9.f * g;
        float ks = 0.58f * s + 0.25f * r;
        cr = lerpf(cr, 136.f, ks);
        cg = lerpf(cg, 188.f, ks);
        cb = lerpf(cb, 202.f, ks);
        float kc = clamp01(0.88f * c);
        cr = lerpf(cr, 16.f, kc);
        cg = lerpf(cg, 44.f, kc);
        cb = lerpf(cb, 60.f, kc);
        /* Deep teal grade: keeps B/R ~2.0 and G/B ~0.88 (strict cyan, not blue). */
        alb.set(x, y, u8c(cr * 0.79f), u8c(cg * 0.85f), u8c(cb * 0.80f), 255);
        float rv = clamp01(0.22f + 0.13f * c - 0.07f * s - 0.03f * r + 0.025f * g);
        rv = clampf(rv, 0.12f, 0.38f);
        uint8_t ru = u8unit(rv);
        rough.set(x, y, ru, ru, ru, 255);
      }
    }
    t.iceAlbedo = alb;
    t.iceNormal = heightToNormal(heightImage(hh, W, Hh), 3.2f);
    t.iceRough = rough;
  }

  /* ---------------- dither: 64x64 crisp ordered halftone / stipple -------
     8x8 dispersed Bayer base blended with a 4x4 clustered-dot field (radial
     threshold tie-broken by the embedded 4x4 Bayer), then S-curved toward
     crisp high-contrast thresholds and perturbed by only +-2 paper grain.
     Zero-mean (~128), grayscale RGB, alpha 255; at 768x432 screen-space UV
     (gl_FragCoord.xy / 64.0) this reads as a fine ordered halftone dot field
     with 4px clusters and no large-period moire. Upload linear (srgb=false),
     GL_REPEAT, prefer GL_NEAREST or mip bias 0 to keep dots crisp. */
  {
    const int W = 64, Hh = 64;
    Rng dr(seed ^ 0xD178A7C0FFEE1234ull);
    Image im(W, Hh);
    float st[64 * 64], sMean = 0.f;
    for (int y = 0; y < Hh; ++y) {
      for (int x = 0; x < W; ++x) {
        float dx = (float)(x & 3) - 1.5f, dy = (float)(y & 3) - 1.5f;
        float rad = std::sqrt(dx * dx + dy * dy) / 2.12132034f; /* 0..1 */
        float b4 = ((float)(kBayer8[y & 3][x & 3] >> 2) + 0.5f) / 16.f;
        float cluster = 0.72f * rad + 0.28f * b4;
        float t = 0.68f * bayer8f(x, y) + 0.32f * cluster;
        float ss = t * t * (3.f - 2.f * t);
        float s = lerpf(t, ss, 0.80f); /* slight S-curve: crisp but not binary */
        st[(size_t)y * W + x] = s;
        sMean += s;
      }
    }
    sMean /= (float)(W * Hh); /* exact zero-centering (no exposure drift) */
    for (int y = 0; y < Hh; ++y) {
      for (int x = 0; x < W; ++x) {
        float v = 128.f + 248.f * (st[(size_t)y * W + x] - sMean) + dr.range(-2.f, 2.f);
        uint8_t u = u8c(clampf(v, 4.f, 250.f));
        im.set(x, y, u, u, u, 255);
      }
    }
    t.dither = im;
  }

  /* Override seeded generators with baked hypbr PBR maps when present. */
  applyBakedTextures(t);
  return t;
}

} // namespace aa
