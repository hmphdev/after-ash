# After Ash — HANDOFF (Dec 28, ~17:45, v24 checkpoint pushed)

## TL;DR — where things stand
- **Master HEAD `dff7366` = v24 checkpoint**, clean tree, pushed to
  `https://github.com/hmphdev/after-ash` (`0f89710..dff7366`). `make -j4` builds clean
  (562,432 B, 17.33 s; only pre-existing `image.hpp` indentation warnings).
- **v24 shots / numeric + visual score** committed (`swarm-docs/v24-score.md`), JPGs in
  `swarm-docs/refs/` and `/sdcard/After-Ash/`; determinism MD5 `976096cc5120a12454dd2ebb586f8c94`.
- **Round 25 is IN FLIGHT** (3 disjoint branches off `dff7366`):
  `w12-world` (kill electric-blue arch hotspot, smaller snow dashes, broader lamp beam),
  `w12-ridge` (replace checkerboard snow tiles with connected wind-swept drifts + rock midtones),
  `w12-geometry` (p4 flagstone crevices, banner top sag, slimmer heroine brows).
- **Blender CI studio** `https://github.com/hmphdev/after-ash-studio` (public, `hmphdev`) is
  live on CC BY 4.0 Onizaki female base; latest run `52340043676` (49 s) closed ALL skin
  poke-through, added notched lapels/bandolier/zipper/fold ridges, tapered boots, layered scarf.
  67 parts / 30,442 tris / 1.732 m; 4 final JPGs + `heroine.glb` in `/sdcard/After-Ash/`.

## Critical paths
| Thing | Path |
|---|---|
| Main project | `/root/After-Ash` (git repo, master `dff7366`, pushed) |
| Engine | `/root/After-Ash/native` (`make -j4`, incremental ~17–36 s) |
| Docs / coordination | `/root/After-Ash/swarm-docs/` (`README.md`, `CANON.md`, `HANDOFF.md`) |
| Refs | `/root/After-Ash/swarm-docs/refs/` (`ref1–3.jpg`, `p1–p11.jpg`, `v10–v24*.jpg`) |
| Phone copies | `/sdcard/After-Ash/` (all render JPGs, generated refs, `heroine*.jpg`, `heroine.glb`) |
| Generated source PNGs | `/sdcard/Download/Gemini_Generated_Image_*.png` (11, Dec 28 10:22–10:29) |
| Worktrees | `/tmp/opencode/wt/w12-{world,render,env,figure,ridge,assets,geometry,...}` |
| Blender CI studio | `/tmp/opencode/after-ash-studio` → `https://github.com/hmphdev/after-ash-studio` |
| Author's prior project | `/root/ashfall-native` (reusable CC BY 4.0 anime base + wardrobe) |

## Exact git state
- v24 checkpoint `dff7366` merges `w12-geometry` `ed38b0a`, `w12-ridge` `120b907`,
  `w12-world` `bbf940c` via 3 `--no-ff` merges (`c9d2d00`, `1fc1880`, `b1ec1a4`).
- Round-25 branches (off `dff7366`, do not merge until their reports land):
  `w12-world`, `w12-ridge`, `w12-geometry`.
- Studio repo `/tmp/opencode/after-ash-studio`: clean at `ac7e2ac`, CI output from run
  `52340043676` downloaded to `/tmp/opencode/after-ash-studio-out5/` (only repo subdir there;
  final JPGs/GLB live in `/sdcard/After-Ash/`).

## FIRST NEXT STEP when round 25 lands
1. Collect the 3 reports (`swarm-docs/w25-*.md`), merge disjoint branches into master with
   `git merge --no-ff`, `cd /root/After-Ash/native && make -j4`.
2. Shoot `v25_court_t6.png 6`, `AA_SCENE=ridge ... v25_ridge_t2.png 2`, lamp walk script
   (`lamp on / wait 1 / walk -0.874 -0.486 3 / snap ...`), hero close (`wait 6; snap`),
   determinism twin. Convert to JPG (`ffmpeg -v error -vf scale=768:-1 -q:v 3`), copy to
   `swarm-docs/refs/` + `/sdcard/After-Ash/`.
3. Score with `swarm-docs/v24-score.md` formulas (`/tmp/opencode/v24_score.py` adapts cleanly),
   write `swarm-docs/v25-score.md`, **view every frame with `read`**, commit v25 checkpoint,
   dispatch round 26 from remaining gaps.

## What each recent round achieved
- **v21** (`21bbba7`): thin twin scarf ribbons; 2.6× cream banner coverage; ground-only warm
  fire bounce (radEq 61→92) + aurora; seamless snow/ice ledge + rock buttresses;
  blizzard density (`streaks@12 3.23→5.12` lamp), warm lamp, ridge L 27→38.
- **v22** (`73d362c`): blue-violet aurora replaced green-teal wash (top sky L 51.7→41.2,
  strictTeal 29.9→1.6%), warm pool radEq 92.1 preserved.
- **v23** (`2549f65`): connected mountain wall + 1.06 m ledge (floating crags gone), draped
  banners with folds/no sigils, hero cool rim (coatTorso B/R 0.88→1.20, face 0.75→1.05),
  ridge ice5 RGB 42.5/65.4/80.6, lamp p99 234.4 but clipped CC 206.
- **v24** (`dff7366`): court B/R **1.34→1.07** (ref1 1.09), upper-sky median L 42.4→29.1,
  warm pool 8.92% / radEq **97.1** (ref1 97.3), banner cloth 10.51% RGB 168/127/90,
  face eyes readable (eyeWhite 216→313, eyeIris 335→470, catchlight 13→17), ridge p90
  **192→119.6** (p5 127.1) / snow **14.56→1.40%** (p5 4.44%), lamp clip CC **206→69px**
  and cone R/B **1.206**. New artifacts spotted visually: electric-blue arch spotlight blob
  and ridge black/white checkerboard snow tiles (both assigned to round 25).

## Numeric targets & v24 gaps (`swarm-docs/v24-score.md`, `NEW-REFS-NUMERIC.md`)
- **ref1 court**: L 43.9, p10 15.1, %<12 5.46, B/R 1.09, warm 10.34%, cold 35.02%,
  warm pool radEq 97.3 / 8.96% / centroid (0.463,0.757), archFog RGB 40/46/55 L 45.3 B/R 1.39,
  upper-sky median L 25.5.
- **p2 fire/banners**: cream cloth RGB 152/119/88 L 124 R/B 1.73, warm cloth 14.80% of
  banner ROI, warm pool radEq 95.0 / 8.59% / centroid (0.508,0.751), bannerROI L 71.9.
- **p3 heroine**: body RGB 56/64/74 B/R 1.32 dark35 22.6%; face RGB 78/67/70 B/R 0.89 L 69.6.
- **ref2c / ref3c / p5 / p7 ridge**: L 53.8 / 53.3 / 59.5 / 66.5; p5 ice RGB 43/71/84,
  strictTeal 13.58%, snow 4.44%, p90 127.1, TR L 80.8, lower band L 37.2 snow 0%;
  abyss lower band L 34–38 snow <1–3%; lamp p99 235–240, cone b170 12.34% (p5) / 37.51%
  (p6), cone R/B 1.08–1.24, clipped CC <20 px; streaks@12 ≥4.3 (p5) / 6.51 (p7), ≤7.5.
- **v24 top 5 gaps**: (1) lamp burst too narrow/dim (cone b170 4.27% vs 12.34/37.51, p99
  200.5) + oversized snow dashes (lamp streak@12 8.29, dash crossing fire); (2) ridge
  checkerboard snow / under-snowed wall (snow 1.40%, TR L 61.6); (3) blue arch hotspot from
  local `-Z` mist spot + banner fire up-light centroid low (0.882 vs 0.751); (4) archFog
  L 60.1 vs ref1 45.3, heroBody L 81.0 / B/R 0.91 vs p3 63.1 / 1.32; (5) banner drape
  still reads as vertical strips (10.51% vs 14.80%).

## Canon & design constraints (DO NOT violate)
- **Not post-apocalyptic, not turn-based GM, not snow-climbing, not fixed dioramas.** Snow is
  **aesthetic only**; infinite traversable world is the goal; current `native/` is the lookdev
  testbed. Deferred: infinite procedural world streaming, AI story pre-generated at start,
  ambient AI presence, smart subordinates, no quest/win state.
- Ref captions (*"last war broke here"*, *"that's what the rope is for"*) and rope are **not canon**.
- Heroine stays female for `p3_heroine`/`ref1` fidelity. Male base (`Seed-san`, VRM PL 1.0,
  VirtualCast Inc.) documented as deferred in `swarm-docs/ASSET-REUSE.md`; female Onizaki
  CC BY 4.0 base in use now.
- No A* for NPC nav (DF-style local steering + shared flow fields + hysteresis + stuck
  escalation); mundane human leisure; unfair-but-legible combat; distant wars as quiet residue.
- Broadly reuse open-source/CC assets with license ledger (`swarm-docs/ASSET-REUSE.md`).

## Locked engine conventions
- RH `lookAt` (det +1), `GL_CCW`; figure front `-Z`; facing `atan2(-dx,-dz)`; positive limb
  swing forward; knee flexion negative; courtyard `firePos (-0.55,0,1.75)`.
- Landscape **768×432** default; courtyard camera `az -0.18, el -0.14, dist 3.6, fovY 46°`;
  ridge `az .48, el .50, dist 9.4`.
- Material slots: 0 ground, 1/2 stone, 3 rock, 4 bright snow, 5/6 wood PBR, 8 cream banner,
  9 hero coat, 11 dark cloth, 12 skin, 13 hair, 20 red scarf, 23 ice (`iceSheen=1.0`),
  24 soft cold ground snow (`softEdge`, `coldMix .75`), 25 eyeWhite, 26 eyeIris, 27 lip, 28 footprint.
- `renderer.setSkyClearColor(Vec3)` decouples sky/void clear from ground fog (courtyard only;
  ridge `{0,0,0}`). Fire haze gated by `vis` + albedo + upward normal; ground-only warm
  bounce gated by `N.y`; renderer material gates `uSkinShade` and `uCoatDark`.
- Headless EGL stderr `libEGL warning: DRI2 failed to create screen` is expected.

## Swarm workflow (what worked)
- **Normal parallel mode** (`make -j4`, 3–5 disjoint agents); low-CPU mode only while author is
  gaming on-device. Coordinator views JPGs with `read` and scores numerically; subagents
  implement in **disjoint files inside separate worktrees** `/tmp/opencode/wt/w12-*`;
  compile-check to `/tmp/opencode/` only (never `make` in a worktree); each writes
  `swarm-docs/<round>-<topic>.md`.
- **Subagents MAY `read` downscaled JPGs (≤768px)** — "with eyes they can code better".
  Ignore bottom-right white 4-point sparkle in generated `p*` refs (UI watermark).
  Transient `cannot preserve this message field across protocols` proxy errors → redispatch
  fresh sessions, preserve dirty worktrees (never reset).
- Merge disjoint branches into master with `git merge --no-ff`, then `make -j4` in
  `/root/After-Ash/native`, shoot, score, commit checkpoint, push milestone.
- **Blender ONLY in GitHub CI** (`hmphdev/after-ash-studio`), never run locally.

## Blender CI studio status
- Public repo `https://github.com/hmphdev/after-ash-studio`, `gh` active account `hmphdev`.
- `.github/workflows/studio.yml`: `workflow_dispatch` (`subject=heroine`, `quality=final`),
  `ubuntu-24.04`, `pip install bpy==4.3.0 numpy<2 Pillow`, outputs `heroine.glb`,
  `heroine.blend`, manifest, 4-view Cycles CPU previews. Trigger with
  `gh workflow run studio.yml -R hmphdev/after-ash-studio -f subject=heroine`.
- **Latest successful build**: `run 52340043676`, 67 parts / 30,442 tris / 17,124 verts,
  height 1.732 m, sole y=0, front -Z, +Y up, `export_yup=False`, deterministic seed 20261228,
  `heroine.glb` ~1.1 MB with embedded painted face/body textures. Uses
  `assets/onizaki/base.npz` + `Character_Face.png` / `Character_Body.png` (Z-flip, scale
  .89524) + `assets/wardrobe/mara.npz` + procedural charcoal coat/boots/sword.
  **Attribution mandatory**: David Onizaki (@donizaki), CC BY 4.0, Sketchfab URL —
  `assets/onizaki/THIRD_PARTY.md` and `/root/After-Ash/swarm-docs/ASSET-REUSE.md` (**CC BY
  4.0, not CC0**).
- Zero skin poke-through verified on all 4 views; remaining minor caveat: faint warm-lit
  dark undersuit patches on right thigh/back shoulder, boots moderately full at ankle.
- CI caveats: pip `bpy` has no `bmesh` (uses `from_pydata`); `to_track_quat` rolls cameras
  in +Y-up (explicit basis used); `export_yup=False` preserves engine coordinates;
  Node 20 action warnings are non-fatal.

## Key docs to read first
`swarm-docs/HANDOFF.md` (this file), `swarm-docs/README.md`, `swarm-docs/CANON.md`,
`swarm-docs/ASSET-REUSE.md`, `swarm-docs/NEW-REFS-INDEX.md`, `swarm-docs/NEW-REFS-NUMERIC.md`,
`swarm-docs/v24-score.md`, `swarm-docs/w25-*.md`, `swarm-docs/LOOKDEV-WHY-REFS-WORK.md`.
