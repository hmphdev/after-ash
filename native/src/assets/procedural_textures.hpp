#pragma once
#include "core/image.hpp"
#include "core/rng.hpp"
#include <cstdint>
#include <string>

namespace aa {

/* Matched PBR set: albedo (sRGB) + tangent-space normal + roughness (linear).
   height/ao are populated when a baked hypbr set is loaded; otherwise the
   legacy seeded generators below fill the compat *Height fields. */
struct PBRSet {
  Image albedo;
  Image normal;
  Image roughness; /* grayscale: value = roughness */
  Image height;    /* baked 2048 linear height; Android tier 256 (optional) */
  Image ao;        /* baked 2048 AO; Android tier 256 (premultiplied into albedo) */
};

/* Everything generated in-memory, seeded. No asset files, no JS artifacts —
   same generators a real engine-lite would ship, and the height->normal
   step is shared with future authored textures. */
struct ProceduralTextures {
  PBRSet stone;   /* 256, repeat 2 */
  PBRSet ground;  /* 512, repeat 7 — snow-dusted earth */
  PBRSet rock;    /* 256 */
  PBRSet snow;    /* 256, repeat — wind-blown slope snow */
  Image wood;     /* albedo grain */
  Image banner;   /* albedo, tattered sigil cloth */
  Image flame;    /* RGBA sprite, teardrop, baked RGB gradient + alpha silhouette */
  Image glow;     /* RGBA radial falloff sprite */
  Image streak;   /* RGBA elongated soft streak sprite, white, analytic alpha */
  Image clothNormal; /* tangent normal, weave */
  Image iceAlbedo; /* 256, deep teal fractured ice (mat23) */
  Image iceNormal; /* 256, tangent normal, faceted crack/strata ridges */
  Image iceRough;  /* 256, grayscale roughness .12-.38 */
  /* Grayscale relief/depth maps (dark = recessed, bright = raised; linear
     upload, same UV tiling as the matching albedo/normal/roughness set).
     Use for cheap AO/mortar depth or 1-2 tap parallax in the fragment shader. */
  Image stoneHeight;  /* 256, deep mortar + chipped ashlar bevels */
  Image groundHeight; /* 512, cracked flagstone seams + pebble micro-relief */
  Image snowHeight;   /* 256, wind ripples + granular powder, no cloudy blobs */
  Image woodHeight;   /* 256, rough-hewn grain, knots, splinters */
  Image dither;       /* 64, monochrome 8x8 ordered Bayer + subtle grain */
  /* Wood PBR completion (mat5/mat6) derived from woodHeight; linear upload. */
  Image woodNormal;   /* 256, tangent normal (heightToNormal strength 2.5) */
  Image woodRough;    /* 256, grayscale roughness .78-.95, smoother on hewn ridges */
  /* Baked 256x384 banner PBR (linen weave + grime, frayed alpha in banner). */
  Image bannerNormal;
  Image bannerRough;
  Image bannerAlpha;  /* grayscale copy of the frayed hem alpha silhouette */
};
ProceduralTextures generateProceduralTextures(uint64_t seed);

/* Baked PBR asset loading (2048 hypbr + layered micro-detail). Desktop loads
   full 2048 from assets/textures/<name>/; Android loads the pre-baked lean tier
   from assets/textures_mobile/<name>/ (1024 albedo / 512 normal / 256 aux,
   ~38 MiB GPU) with no runtime downscale. On Android call
   setTextureAssetManager() once with the AAssetManager* from
   AAssetManager_fromJava before World::init; on desktop the loader resolves
   assets relative to CWD, the executable, or setTextureBaseDir().
   Missing or unreadable sets leave the seeded generators in place. */
void setTextureAssetManager(void* assetManager);
void setTextureBaseDir(const std::string& baseDir);

/* Height (grayscale Image.red) -> tangent-space normal Image. Sobel, wraps. */
Image heightToNormal(const Image& height, float strength);

} // namespace aa
