# After Ash — Swarm Coordination (Round 12)

## Read first
- Original refs: `/root/After-Ash/swarm-docs/refs/ref1.jpg` (courtyard ruins + campfire), `ref2.jpg` and `ref3.jpg` (ridge + headlamp + blizzard + teal ice).
- **New generated refs (Dec 28, 768×432):** `p1_arch_depth.jpg`, `p2_fire_banners.jpg`, `p3_heroine.jpg`, `p4_ground.jpg`, `p5_precipice.jpg`, `p6_lamp_burst.jpg`, `p7_ice_cliff.jpg`, `p8_road.jpg`, `p9_quiet_camp.jpg`, `p10_overlook.jpg`, `p11_swatches.jpg` — see `NEW-REFS-INDEX.md` and `REF-PROMPTS.md`. Ignore the small white 4-point sparkle bottom-right (UI watermark, not scene content).
- Latest native frames for comparison: highest `vNN_*` JPGs in `swarm-docs/refs/` and `/tmp/opencode/`.
- Stable engine docs: `/root/After-Ash/native/docs/`.

## Image inspection
Both the coordinator and subagents **may call `read` on downscaled JPGs (≤768px long edge)** to
view refs and rendered frames directly — with eyes they code much better. Never read raw
multi-MB source PNGs; use `ffmpeg -vf scale='min(768,iw)':-2` first. Ignore the small white
4-point sparkle bottom-right of generated `p*` refs (UI watermark, not scene content).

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

## Low-CPU mode (active while the author is gaming on-device)
Use **`make -j1`** for builds and run heavy commands **one at a time**; keep to **one agent at a
time**; never kill processes or run parallel sweeps. The game and proxy must stay responsive.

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
