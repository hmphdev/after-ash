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
