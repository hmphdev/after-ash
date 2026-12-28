# After Ash — Swarm Coordination (Round 12)

## Read first
- Reference images: `/root/After-Ash/swarm-docs/refs/ref1.jpg` (courtyard ruins + campfire), `ref2.jpg` and `ref3.jpg` (Deathzone ridge + headlamp + blizzard + teal ice).
- Latest native frames for comparison: `/root/After-Ash/swarm-docs/refs/v10_court.jpg`, `v10_ridge_t2.jpg`, `ridge_lamp_walk10.jpg`, `court_trail10.jpg` (v11 frames will be added when rendered).
- Stable engine docs: `/root/After-Ash/native/docs/`.

## Worktree isolation
Each agent works ONLY inside its assigned worktree:
- `/tmp/opencode/wt/w12-world` — `src/game/world.hpp`, `src/game/world.cpp`
- `/tmp/opencode/wt/w12-render` — `src/render/renderer.hpp`, `src/render/renderer.cpp`
- `/tmp/opencode/wt/w12-env` — `src/scene/environment.hpp`, `src/scene/environment.cpp`
- `/tmp/opencode/wt/w12-ridge` — `src/scene/ridge.hpp`, `src/scene/ridge.cpp`
- `/tmp/opencode/wt/w12-figure` — `src/scene/figure.hpp`, `src/scene/figure.cpp`
- `/tmp/opencode/wt/w12-assets` — `src/assets/procedural_textures.hpp`, `src/assets/procedural_textures.cpp`
- `/tmp/opencode/wt/w12-geometry` — `src/render/geometry.hpp`, `src/render/geometry.cpp`
- `/tmp/opencode/wt/w12-snowmask` — `src/scene/snowmask.hpp/.cpp`, `src/scene/footprints.hpp/.cpp`
- `/tmp/opencode/wt/w12-docs` — `native/docs/` (documentation only)

Main working tree `/root/After-Ash/native` is reserved for integration builds and shots. Do NOT run `make` or the game binary in your worktree; compile-check only to `/tmp/opencode/`.

## Shared documentation contract
- Every agent MUST write its own note file `/root/After-Ash/swarm-docs/<your-name>.md` before finishing:
  - files changed + exact line ranges
  - constants/values old → new
  - any interface/contract change other agents must know
  - compile/harness verification results
  - known risks or deferred items
- Every agent MUST read `/root/After-Ash/swarm-docs/README.md` and any existing `*.md` notes before editing, so shared constants stay consistent. Never edit another agent's note file.

## Locked conventions (do not break)
- RH `lookAt` (det +1), `GL_CCW`; figure front `-Z`; facing `atan2(-dx,-dz)`; positive limb swing forward; knee flexion negative.
- `Material::iceSheen` (1.0 on ice mat23), `Material::snowSparkle` (snow mat4), `Material::useSnowMask` (ground mat0), `ProceduralTextures::streak` (128x32).
- Snow mask sampled on unit 4 with `vec2(u,1-v)`, depression multiplicative.
- Courtyard firePos `(-0.55, 0, 1.75)` unless explicitly coordinated with world agent.
- v11 cone additive budget 0.085 (hero 7 steps d=.8..5.2 op .016*exp(-d/3.2), companion 7 steps d=.7..3.8 op .010*exp(-d/3.2)); do not re-blow it out.
