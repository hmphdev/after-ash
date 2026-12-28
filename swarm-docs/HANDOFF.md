# After Ash — HANDOFF (Dec 28, ~18:55, v25 checkpoint pushed)

## TL;DR — where things stand
- **Master HEAD `4827042` = v25 checkpoint**, clean tree, pushed to
  `https://github.com/hmphdev/after-ash` (`dff7366..4827042`). `make -j4` builds clean
  (562,504 B, 19.94 s; only pre-existing `image.hpp` indentation warnings).
- **v25 shots / numeric + visual score** committed (`swarm-docs/v25-score.md`), JPGs
  (`v25_court.jpg`, `v25_ridge_t2.jpg`, `ridge_lamp_walk25.jpg`, `v25_hero_close.jpg`) in
  `swarm-docs/refs/` and `/sdcard/After-Ash/`; determinism MD5
  `5e5c5908732d1a0b66fbf777c925cf6a`.
- **Round 26 is IN FLIGHT** (4 disjoint branches off `4827042`):
  `w12-geometry` (separate the 3 banners, cloth RGB toward 152/119/88),
  `w12-world` (neutral slate stone, ruin depth, fire warm up-light on verticals),
  `w12-ridge` (smooth sawtooth drift edges, lift black crevices, richer ice facets),
  `w12-render` (ridge snow/dash highlight rolloff, stone cavity/face depth shading).
- **Blender CI studio** `https://github.com/hmphdev/after-ash-studio` (public, `hmphdev`) is
  live on CC BY 4.0 Onizaki female base; latest run `52340043676` (49 s) closed ALL skin
  poke-through, added notched lapels/bandolier/zipper/fold ridges, tapered boots, layered scarf.
  67 parts / 30,442 tris / 1.732 m; 4 final JPGs + `heroine.glb` in `/sdcard/After-Ash/`.

## Critical paths
| Thing | Path |
|---|---|
| Main project | `/root/After-Ash` (git repo, master `4827042`, pushed) |
| Engine | `/root/After-Ash/native` (`make -j4`, incremental ~17–36 s) |
| Docs / coordination | `/root/After-Ash/swarm-docs/` (`README.md`, `CANON.md`, `HANDOFF.md`) |
| Refs | `/root/After-Ash/swarm-docs/refs/` (`ref1–3.jpg`, `p1–p11.jpg`, `v10–v24*.jpg`) |
| Phone copies | `/sdcard/After-Ash/` (all render JPGs, generated refs, `heroine*.jpg`, `heroine.glb`) |
| Generated source PNGs | `/sdcard/Download/Gemini_Generated_Image_*.png` (11, Dec 28 10:22–10:29) |
| Worktrees | `/tmp/opencode/wt/w12-{world,render,env,figure,ridge,assets,geometry,...}` |
| Blender CI studio | `/tmp/opencode/after-ash-studio` → `https://github.com/hmphdev/after-ash-studio` |
| Author's prior project | `/root/ashfall-native` (reusable CC BY 4.0 anime base + wardrobe) |

## Exact git state
- v25 checkpoint `4827042` merges `w12-geometry` `8cdf299`, `w12-ridge` `8ab00c2`,
  `w12-world` `949a582` into `ea491da` (after v24 `dff7366`), zero conflicts.
- Round-26 branches (off `4827042`, do not merge until their reports land):
  `w12-world`, `w12-ridge`, `w12-render`, `w12-geometry`.
- Studio repo `/tmp/opencode/after-ash-studio`: clean at `ac7e2ac`, CI output from run
  `52340043676`; final JPGs/GLB also in `/sdcard/After-Ash/`.

## FIRST NEXT STEP when round 26 lands
1. Collect the 4 reports (`swarm-docs/w26-*.md`), merge disjoint branches into master with
   `git merge --no-ff`, `cd /root/After-Ash/native && make -j4`.
2. Shoot `v26_court_t6.png 6`, `AA_SCENE=ridge ... v26_ridge_t2.png 2`, lamp walk script
   (`lamp on / wait 1 / walk -0.874 -0.486 3 / snap ...`), hero close (`wait 6; snap`),
   determinism twin. Convert JPG (`ffmpeg -v error -vf scale=768:-1 -q:v 3`), copy to
   `swarm-docs/refs/` + `/sdcard/After-Ash/`.
3. Score with `v25-score.md` formulas (`/tmp/opencode/v25_score.py` adapts cleanly), write
   `swarm-docs/v26-score.md`, **view every frame with `read`**, commit checkpoint, push, dispatch next.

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
  eyes readable (eyeWhite 216→313, eyeIris 335→470, catchlight 13→17), ridge p90
  **192→119.6** / snow **14.56→1.40%**, lamp clip CC **206→69px**, cone R/B **1.206**.
- **v25** (`4827042`): electric-blue arch hotspot **7566→0 px** (max B/R among B>120 px
  17.86→1.97), court global B/R 1.120, archFog B/R 1.222, warm pool 9.78% / radEq **101.6**,
  banners +18% wider with catenary sag, smaller snow dashes, ridge connected wind-swept snow
  drifts (snow 3.43% p5 4.44%, TR L 75.0 p5 80.8, TR blue-grey rock 7.49%), ridge rock tint
  `{0.90,1.00,1.15}`, broader lamp cone (b170 **9.92%** p5 12.34%, p99 235.9, R/B 1.208),
  lamp streak@12 5.61, brows slimmer/angled, eyeWhite 302 / eyeIris 458 / catchlight 16,
  mat24 crevice slivers 38, colliders 32 unchanged, determinism MD5 `5e5c5908...`.

## Numeric targets & v25 gaps (`swarm-docs/v25-score.md`, `NEW-REFS-NUMERIC.md`)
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
- **v25 top gaps**: (1) 3 banners overlap into one wide strip-like sheet, cloth too bright/
  orange (RGB ~175/135/98 vs p2 152/119/88), fire up-light centroid still low y=0.885 vs
  p2 0.751; (2) ruins read as saturated blue flat-lit blocks, archFog L ~60 vs ref1 45.3,
  stone_arch L high / dark25 low; (3) ridge drifts have 1-cell sawtooth boundaries + near-black
  crevices, `ice5` strictTeal ~21% (p5 13.6%) and faceted ice cliff dark/low contrast vs p7;
  (4) ridge bright clipping 0.201% / 73 px vs p5 0.001% / 2 px (blizzard dashes + snow facets)
  and one dash grazes the brazier in `v25_hero_close.jpg`; (5) lamp burst still short of p6's
  sweeping volumetric cone (cone b170 9.92% vs p5 12.34% / p6 37.51%).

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
`swarm-docs/v25-score.md`, `swarm-docs/w26-*.md`, `swarm-docs/LOOKDEV-WHY-REFS-WORK.md`.
