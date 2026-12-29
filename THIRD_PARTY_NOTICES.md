# Third-party notices

This branch ports/adapts the following MIT-licensed code into `native/`.
The original copyright notices and MIT license text apply to the ported
algorithms/shaders.

## threepp (MIT)

Copyright (c) 2021-2026 Lars Ivar Hatledal & threepp contributors
URL: https://github.com/markaren/threepp

Files consulted:
- `include/threepp/extras/vegetation/TreeTextures.hpp`
  (`CutoutCanvas`, `lobe()`, `dilateRGB()`, `makeNeedleFrondTile()` alpha-edge
  colour dilation and conifer needle spray atlas; ported to
  `native/src/scene/fractal_tree.cpp` with cool snow frost tint).
- `include/threepp/extras/vegetation/TreeGenerator.hpp`
  (`LeafStyle::Frond` folded cards, `BranchingMode::Whorl` conifer crown
  profile, hash-based card decimation, golden-angle `2.399963f`).
  https://raw.githubusercontent.com/markaren/threepp/master/include/threepp/extras/vegetation/TreeGenerator.hpp
  https://raw.githubusercontent.com/markaren/threepp/master/include/threepp/extras/vegetation/TreeTextures.hpp

MIT License: Permission is hereby granted, free of charge, to any person
obtaining a copy of the Software and associated documentation files, to deal
in the Software without restriction, including the rights to use, copy,
modify, merge, publish, distribute, sublicense, and/or sell copies, subject
to inclusion of this notice. The Software is provided "AS IS", without
warranty of any kind.

## ez-tree (MIT)

Copyright (c) 2024 Daniel Greenheck
URL: https://github.com/dgreenheck/ez-tree
File consulted: `src/lib/tree.js` (`#meshLeaf` crossed quads / 4 tris per
card, `defaultLODLevels` 3-tier detail reduction, hysteresis 0.05).
https://raw.githubusercontent.com/dgreenheck/ez-tree/main/src/lib/tree.js

MIT License (same terms as above).

## three.js (MIT)

Copyright (c) 2010-2026 three.js authors
URL: https://github.com/mrdoob/three.js
File consulted: `src/renderers/shaders/ShaderChunk/alphatest_fragment.glsl.js`
(fwidth-widened alpha-cutout test; adapted with the 0.25 floor from
`ashfall-native`).
https://raw.githubusercontent.com/mrdoob/three.js/r180/src/renderers/shaders/ShaderChunk/alphatest_fragment.glsl.js

MIT License (same terms as above).

## Godot Engine (MIT)

Copyright (c) 2014-2026 Godot Engine contributors
URL: https://github.com/godotengine/godot
File consulted: `drivers/gles3/shaders/scene.glsl` (`USE_INSTANCING`,
`instance_custom_data`, divisor-1 instanced attribute pattern).
https://raw.githubusercontent.com/godotengine/godot/3.x/drivers/gles3/shaders/scene.glsl

MIT License (same terms as above).

## Author's prior project (own code, attribution only)

`/root/ashfall-native/app/src/main/cpp/engine/fractal_tree.cpp` and
`engine/shaders.h` (author's own phone-proven code): golden-angle `2.39996`,
geotropism `+0.18Y`, `lenRatio .66-.74`, `radRatio .55-.60`, 3-tier LOD with
per-node hash Rng, 4-tri drooping conifer boughs, travelling-gust wind field,
and `max(0.5 - 0.5 * fwidth(alpha), 0.25)` alpha cutoff.

---
Every external / lifted algorithm, shader chunk, coefficient set and reference used by
`native/src/render/gtao.*`, `ibl.*`, `postfx.*`. Coordinates are adapted to GLES 3.00 and
the After Ash palette/contracts; all original copyright and license notices are preserved here
for merging into `THIRD_PARTY_NOTICES.md`.

---

## 1. GTAO (`gtao.hpp` / `gtao.cpp`)

### After Ash native engine (project-local source)
* File: `/root/ashfall-native/app/src/main/cpp/engine/shaders.h`, `kGtaoFS` (lines 1166–1234)
  and the GTAO application to `hemiAmb` (lines 828–840).
* Used: 8-tap (4 steps × 2 sides) view-plane horizon walk, static per-texel AlchemyAO-style
  hash `fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453)`, normal from
  two depth neighbours, `ao = clamp(1 - horizon/used*strength*1.6, 0, 1)`, 45→60 m distance fade.
* License: project-local After Ash native source (same lineage); underlying algorithm is
  GTAO / Horizon-Based AO by Jimenez et al., *Practical Real-Time Strategies for Accurate
  Indirect Occlusion* (SIGGRAPH 2016), see XeGTAO (MIT) and Filament `gtaoImpl.fs` (Apache-2.0).

### Godot Engine 3.x — `ssao.glsl` (design / fallback reference)
* URL: https://raw.githubusercontent.com/godotengine/godot/3.x/drivers/gles3/shaders/ssao.glsl
* License: MIT
* Copyright: Copyright (c) 2007–2026 Juan Linietsky, Ariel Manzur and the Godot Engine contributors.
* Used: `SSAO_QUALITY_LOW` 8-tap spiral design and `reconstructCSFaceNormal` / HPG12
  AlchemyAO hash-angle approach (adapted; MIP-table depth path not used).

### XeGTAO / Jimenez et al. (attribution of algorithm)
* URL: https://github.com/GameTechDev/XeGTAO
* License: MIT
* Copyright: Copyright (c) 2017 Intel Corporation (XeGTAO / GTAO horizon-angle integrator).

### Filament — `gtaoImpl.fs` (algorithm reference)
* URL: https://raw.githubusercontent.com/google/filament/main/filament/src/materials/ssao/gtaoImpl.fs
* License: Apache License 2.0
* Copyright: Copyright (C) 2025 The Android Open Source Project.

---

## 2. IBL (`ibl.hpp` / `ibl.cpp`)

### three.js r180 — `cube_uv_reflection_fragment.glsl.js`
* URL: https://raw.githubusercontent.com/mrdoob/three.js/r180/src/renderers/shaders/ShaderChunk/cube_uv_reflection_fragment.glsl.js
* License: MIT
* Copyright: Copyright © 2010–2026 three.js authors.
* Used: `getFace()` / `getUV()` cubeUV face-indexing convention, `bilinearCubeUV` 1-texel
  inset (`faceSize - 2.0`), and the 2-fetch integer/fractional mip blend. Atlas geometry is
  simplified to 5 uniform roughness levels (32 px per face, 96×320 total).

### three.js r180 — `envmap_physical_pars_fragment.glsl.js`
* URL: https://raw.githubusercontent.com/mrdoob/three.js/r180/src/renderers/shaders/ShaderChunk/envmap_physical_pars_fragment.glsl.js
* License: MIT
* Copyright: Copyright © 2010–2026 three.js authors.
* Used: `getIBLIrradiance` (`PI * radiance * intensity`) and `getIBLRadiance`
  (`reflect(-viewDir, normal)` dominant-direction `mix(reflectVec, normal, roughness²)`).

### glTF Sample Renderer — `ibl_filtering.frag`
* URL: https://raw.githubusercontent.com/KhronosGroup/glTF-Sample-Renderer/main/source/shaders/ibl_filtering.frag
* License: Apache License 2.0
* Copyright: Copyright 2017–2020 The Khronos Group Inc.
* Used: Hammersley `radicalInverse_VdC`, `hammersley2d`, `generateTBN`, `D_GGX`,
  GGX importance sampling (`cosTheta`, `sinTheta`, `phi`), `computeLod` (GPU Gems 3 ch. 20.4,
  Krivanek & Colbert), `filterColor` accumulation, and cosine-weighted `Lambertian` sampling.
* Sub-credit in that file: Hammersley points by Holger Dammertz, CC BY 3.0,
  http://holger.dammertz.org/stuff/notes_HammersleyOnHemisphere.html.

### Godot Engine 3.x — `cubemap_filter.glsl`
* URL: https://raw.githubusercontent.com/godotengine/godot/3.x/drivers/gles3/shaders/cubemap_filter.glsl
* License: MIT
* Copyright: Copyright (c) 2007–2026 Juan Linietsky, Ariel Manzur and the Godot Engine contributors.
* Used: `ImportanceSampleGGX` / `DistributionGGX` / `Hammersley` structure and
  `COMPUTE_IRRADIANCE` cosine-weighted hemisphere convolution (adapted to atlas layout).

### Karis 2013 / Filament — analytic split-sum DFG (`getIBLDfg`)
* URL: https://blog.selfshadow.com/publications/s2013-shading-course/karis/s2013_pbs_epic_notes_v2.pdf
* URL: https://raw.githubusercontent.com/google/filament/main/shaders/src/surface_light_indirect.fs
* URL: https://raw.githubusercontent.com/google/filament/main/shaders/src/common_graphics.fs
* License: Filament Apache License 2.0; Karis notes published under selfshadow.com (CC BY / free use with attribution).
* Copyright: Copyright 2018 The Android Open Source Project; Brian Karis / Epic Games, Inc.
* Used: `EnvBRDFApprox` `c0/c1` coefficients yielding `vec2(dfgA, dfgB)` (no DFG LUT),
  and `perceptualRoughnessToLod` / `prefilteredRadiance` split-sum structure.

---

## 3. PostFX (`postfx.hpp` / `postfx.cpp`)

### ARM Software — OpenGL ES SDK for Android, Bloom tutorial
* URL: https://raw.githubusercontent.com/ARM-software/opengl-es-sdk-for-android/master/samples/tutorials/Bloom/jni/Native.cpp
* License: MIT (`SPDX-License-Identifier: MIT`)
* Copyright: Copyright (c) 2014–2017, ARM Limited and Contributors.
* Used: `getLuminanceImageFragmentShaderSource` (`MIN_LUMINANCE 0.9`, Rec.709 luma gate),
  `blurHorizontalFragmentShaderSource` / `blurVerticalFragmentShaderSource` separable
  6-tap Gaussian (`0.2270270270, 0.3162162162, 0.0702702703` at ±1/±2/±3 texels),
  and `blendFragmentShaderSource` (`original + mixed_blur_color`).

### Godot Engine 3.x — `tonemap.glsl`
* URL: https://raw.githubusercontent.com/godotengine/godot/3.x/drivers/gles3/shaders/tonemap.glsl
* License: MIT
* Copyright: Copyright (c) 2007–2026 Juan Linietsky, Ariel Manzur and the Godot Engine contributors.
* Used: `tonemap_aces_fitted` (exposure_bias 1.8, `rgb_to_rrt`, `odt_to_rgb`, A–E fit),
  `linear_to_srgb`, and `screen_space_dither` (Iestyn's RGB dither).
* Sub-credit in `tonemap.glsl`: `tonemap_aces_fitted` adapted from
  https://github.com/TheRealMJP/BakingLab/blob/master/BakingLab/ACES.hlsl (MIT, Stephen Hill);
  dither from Alex Vlachos, *Advanced VR Rendering*, GDC 2015 and shadertoy MslGR8.

### Narkowicz ACES fit (local / `renderer.cpp` `kTonemapChunk`)
* File: `native/src/render/renderer.cpp` (project-local; `aaAcesFast` in `acesChunk()`).
* Credit: Krzysztof Narkowicz, *ACES Filmic Tone Mapping Curve* (MIT / public domain fit).

### Filament — `fxaa.fs` and `fxaa.mat` (FXAA 3.11 console, G3D patches)
* URL: https://raw.githubusercontent.com/google/filament/main/filament/src/materials/antiAliasing/fxaa/fxaa.fs
* URL: https://raw.githubusercontent.com/google/filament/main/filament/src/materials/antiAliasing/fxaa/fxaa.mat
* License: Apache License 2.0 (Filament wrapper / ES3 hardening); embedded NVIDIA FXAA 3.11
  and G3D notices reproduced below.
* Copyright: Copyright 2018 The Android Open Source Project.
* Used: `fxaa(...)` console function (G3D patches `G3D_FXAA_PATCHES 1`,
  `FXAA_GREEN_AS_LUMA 1`, `MEDIUMP_FLT_MIN`, `lerp` Adreno #732 workaround) and
  `fxaa.mat` call parameters (`texelSize`, `2*texelSize`, `8.0`, `0.08`, `0.04`).
* Embedded original notices:
  * NVIDIA FXAA 3.11 by Timothy Lottes — Copyright (C) 2010, 2011 NVIDIA Corporation.
    All rights reserved. Provided *AS IS* with disclaimer of warranties and liability as
    printed in `fxaa.fs` (NVIDIA SDK / BSD-style permissive license).
  * G3D version of FXAA, G3D Innovation Engine http://casual-effects.com/g3d —
    Copyright 2000–2018, Morgan McGuire. All rights reserved. Available under the BSD License.

### Filament — `surface_fog.fs`
* URL: https://raw.githubusercontent.com/google/filament/main/shaders/src/surface_fog.fs
* License: Apache License 2.0
* Copyright: Copyright 2018 The Android Open Source Project.
* Used: closed-form Beer–Lambert height fog optical path (`fogOpticalPathAtOneMeter`,
  `exp(fh) - 1) / fh` with `abs(fh) > 0.00125` continuity guard, `fogTransmittance`,
  `fogOpacity`) and `sunInscattering` moon-direction lobe.
* Algorithm credit in file: Carsten Wenzel, *Real-time Atmospheric Effects in Games*.

### Godot Engine 3.x — `scene.glsl` (height fog)
* URL: https://raw.githubusercontent.com/godotengine/godot/3.x/drivers/gles3/shaders/scene.glsl
* License: MIT
* Copyright: Copyright (c) 2007–2026 Juan Linietsky, Ariel Manzur and the Godot Engine contributors.
* Used: `fog_height_enabled` ground-hugging `smoothstep(fog_height_min, fog_height_max, y)`
  height-band blend.

### three.js r180 — `Sky.js` (analytic Rayleigh / Mie night glow reference)
* URL: https://raw.githubusercontent.com/mrdoob/three.js/r180/examples/objects/Sky.js
* License: MIT
* Copyright: Copyright © 2010–2026 three.js authors.
* Used: zero-loop, zero-texture Rayleigh `(1 + cos²θ)` + Mie forward-lobe analytic
  scattering structure in `aaNightSkyGlow` (Preetham et al. 1999 coefficients, adapted to
  a dark night palette).

### Unused staged references (no code lifted)
* bgfx `examples/38-bloom/fs_downsample.sc`, `fs_upsample.sc` —
  https://raw.githubusercontent.com/bkaradzic/bgfx/master/examples/38-bloom/fs_downsample.sc —
  BSD-2-Clause, Copyright 2018 Eric Arnebäck. Evaluated; ARM Mali SDK bloom chosen instead.
* three.js `examples/jsm/shaders/FXAAShader.js` —
  https://raw.githubusercontent.com/mrdoob/three.js/master/examples/jsm/shaders/FXAAShader.js —
  MIT, three.js authors (FXAA by NVIDIA / Jasper Flick / Dave Hoskins). Evaluated;
  Filament console FXAA chosen for lower mobile cost.
