# After Ash — HANDOFF (Dec 28, ~15:05, moving to another phone)

## TL;DR — where things stand
- **Master HEAD `e7c2764` has ALL round-21 engine code merged** (5 `--no-ff` merges) and
  **`make -j4` succeeded** (`WALL 36.88 s RC 0`, `/tmp/opencode/v21_build.log`).
- **v21 has NOT been shot / scored / checkpoint-committed yet** — the integration agent was
  cancelled right after the build. Next action on the new phone: build + shoot + score v21.
- **Blender CI studio** `https://github.com/hmphdev/after-ash-studio` (public, `hmphdev`) is live
  and using the **CC BY 4.0 Onizaki female base** (`run 52320505994` success, 4-view previews +
  `heroine.glb` copied to `/sdcard/After-Ash/`). A final skin-gap/tailoring polish pass was
  cancelled with 6 lines of uncommitted edits in `/tmp/opencode/after-ash-studio/art/heroine.py`.

## Critical paths
| Thing | Path |
|---|---|
| Main project | `/root/After-Ash` (git repo, master `e7c2764`) |
| Engine | `/root/After-Ash/native` (`make -j4` incremental, ~20–37s) |
| Docs / coordination | `/root/After-Ash/swarm-docs/` (read `README.md`, `CANON.md`, `HANDOFF.md` first) |
| Refs | `/root/After-Ash/swarm-docs/refs/` (`ref1–3.jpg`, `p1–p11.jpg`, `v10–v20*.jpg`) |
| Phone copies | `/sdcard/After-Ash/` (all render JPGs, generated refs, `heroine*.jpg`, `heroine.glb`) |
| Generated source PNGs | `/sdcard/Download/Gemini_Generated_Image_*.png` (11 from Dec 28 10:22–10:29) |
| Worktrees | `/tmp/opencode/wt/w12-{world,render,env,figure,ridge,assets,geometry,...}` |
| Blender CI studio | `/tmp/opencode/after-ash-studio` → `https://github.com/hmphdev/after-ash-studio` |
| Author's prior project | `/root/ashfall-native` (reusable CC BY 4.0 anime base + wardrobe) |

## Exact git state
- Master commits since v20 checkpoint `36590f2`:
  - `7ed32ff` merge w12-figure v21 (thin twin scarf ribbons)
  - `6d60834` merge w12-geometry v21 (fuller cream banners, softer hem)
  - `4afb9cf` merge w12-render v21 (ground-only warm bounce + aurora)
  - `d06fb32` merge w12-ridge v21 (seamless ledge, rock buttresses)
  - `e7c2764` merge w12-world v21 (blizzard density, warm lamp, ridge exposure, bluer sky)
- Untracked docs in `/root/After-Ash`: `swarm-docs/ASSET-REUSE.md`,
  `swarm-docs/w21-{env,figure,render,ridge,world}.md` — **commit these in the v21 checkpoint**.
- All 6 `w12-*` worktrees are clean at their v20/v21 commits; nothing lost there.
- Studio repo `/tmp/opencode/after-ash-studio`: clean at `3fd0813` except 6 uncommitted lines
  in `art/heroine.py` (partial polish pass — inspect `git diff` before using or discarding).

## FIRST NEXT STEP on the new phone (v21 shoot + score)
```bash
cd /root/After-Ash/native && make -j4
./afterash shot ../shots-out/v21_court_t6.png 6
AA_SCENE=ridge ./afterash shot ../shots-out/v21_ridge_t2.png 2
printf 'lamp on\nwait 1\nwalk -0.874 -0.486 3\nsnap ridge_lamp_walk.png\nwait 0.5\nsnap ridge_lamp_walk2.png\n' | AA_SCENE=ridge timeout 300 ./afterash script - ../shots-out/script21ridge
printf 'wait 6\nsnap hero_close.png\n' | timeout 300 ./afterash script - ../shots-out/script21hero
./afterash shot /tmp/opencode/v21_court_det.png 6     # md5 determinism twin
```
Convert JPGs: `ffmpeg -i in.png -vf scale=768:-1 -q:v 3 out.jpg`, copy to
`swarm-docs/refs/` and `/sdcard/After-Ash/`. Score with the exact ROI formulas in
`swarm-docs/v20-score.md` and `swarm-docs/NEW-REFS-NUMERIC.md` (there is a reusable
`/tmp/opencode/w21_score.py` from the world agent). Write `swarm-docs/v21-score.md`, commit
v21 checkpoint including JPGs + untracked w21 docs. **Coordinator views the JPGs** and dispatches
round 22 from the remaining gaps.

## What each round achieved (quick visual history)
- **v18**: God rays (geometry-cut warm shafts + first-frame FBO fix), heroine 56 parts with eyes
  and catchlights, charcoal front vest, slim split coat tails, boots.
- **v19**: broken arch piers + 3 in-frame banners + fuller X timber + fuller snow trees;
  courtyard fog lift (L 35.2→39.8, B/R .953→1.079, cold 13.9→31.8%) and mat9/11/12 charcoal/skin.
- **v20**: six parallel agents — cream banners (`mat8 albedoTint {3.0,3.35,3.95}`, cloth RGB
  153/120/87 vs p2 152/119/88), charcoal fire-haze fix (`renderer.cpp:504` gated by `vis` +
  albedo, hero B/R .474→.796, global B/R 1.086), `setSkyClearColor` hook, flanking X timber with
  visible brazier, 28 grass tufts + pebbles + flagstone seams, 2 organic edge trees, readable
  84.5px sword + 216/335/13 eye subpixels, precipice with faceted teal ice cliff (lower-band snow
  25%→1.06%), chunky pixel-stepped blizzard dashes + ordered dither.
- **v21 (merged, unshot)**: thin twin scarf ribbons; 2.6× cream banner coverage (11.5% ROI vs p2
  14.8%); **ground-only warm fire bounce** (warm pool radEq 61→92.4 vs ref1 97.3) + visible aurora;
  seamless snow/ice ledge with dark rock buttresses (`strictTeal 46.7→23.4%`); blizzard density
  (`streaks@12 0.30→3.23` ridge, `5.12` lamp), warm lamp (`bright170 R/B .837→1.178`, p99 235),
  ridge exposure L `27.1→38.2`, cold `18.6→62.3%`, courtyard archFog B/R `1.155`.

## Numeric targets & remaining gaps (from `v20-score.md` + w21 reports)
- **ref1 courtyard**: L 43.9, p10 15, %<12 5.07, B/R 1.092, warm 10.34%, cold 35.02%,
  warm pool radEq 97.3 px / 8.96%, archFog RGB 40/46/55 L 45.3 B/R 1.39.
- **p2 fire/banners**: cream cloth RGB 152/119/88 L 124 R/B 1.73, warm cloth 14.8% of banner ROI,
  fire core 152/100/60 p99 203, warm pool radEq 95.
- **p3 heroine**: body RGB 56/64/74 B/R 1.32 dark35 22.6%; face RGB 78/67/70 B/R 0.89;
  cool slate moon rim + warm fire edge.
- **ref2c / ref3c / p5 / p7 ridge**: L 53.8 / 53.3 / 59.5 / 66.5; ice RGB 43/71/84 (p5),
  strictTeal 14–35%; abyss lower band L 34–38, snow <1–3%; lamp p99 235–240, bright170 R/B
  1.08–1.24, clipped CC <20px; streaks@12 ≥4.3 (p5) / 6.51 (p7).
- **v21 likely residual gaps to verify by shooting**: ridge overall L 38.2 still below 50–55;
  lamp clipped CC 90 px vs <20; archFog B/R 1.155 vs 1.3–1.4; ridge streaks 3.23 vs 4.34;
  courtyard frame L ~48 vs ref1 43.9 (aurora + sky lift made it slightly bright).

## Canon & design constraints (DO NOT violate)
- **Not post-apocalyptic, not turn-based GM, not snow-climbing, not fixed dioramas.** Snow is
  **aesthetic only**; infinite traversable world is the goal; current `native/` is the lookdev testbed.
- Ref captions (*"last war broke here"*, *"that's what the rope is for"*) and rope are **not canon**.
- Heroine stays female for `p3_heroine`/`ref1` fidelity. Male base (`Seed-san`, VRM PL 1.0) is
  deferred; female Onizaki CC BY 4.0 base is in use now.
- No A* for NPC nav (DF-style local steering + shared flow fields + hysteresis + stuck escalation);
  not everything has meaning (mundane human leisure); asymmetric/legible combat, no "fair" balance
  patch; distant wars arrive as quiet personal residue, not quests.
- Broadly reuse open-source/CC assets with a license ledger (`swarm-docs/ASSET-REUSE.md`).

## Locked engine conventions
- RH `lookAt` (det +1), `GL_CCW`; figure front `-Z`; facing `atan2(-dx,-dz)`; positive limb swing
  forward; knee flexion negative; courtyard `firePos (-0.55,0,1.75)`.
- Landscape **768×432** default; courtyard camera `az -0.18, el -0.14, dist 3.6, fovY 46°`;
  ridge `az .48, el .50, dist 9.4`.
- Material slots: 0 ground, 1/2 stone, 3 rock, 4 bright snow, 5/6 wood PBR, 8 cream banner
  (`{3.0,3.35,3.95}`), 9 hero coat, 11 dark cloth, 12 skin, 13 hair, 20 red scarf, 23 ice
  (`iceSheen=1.0`), 24 soft cold ground snow (`softEdge`, `coldMix .75`), 25 eyeWhite, 26 eyeIris,
  27 lip, 28 footprint.
- `renderer.setSkyClearColor(Vec3)` decouples sky/void clear color from ground fog (courtyard only;
  ridge stays `{0,0,0}`).
- Headless EGL stderr `libEGL warning: DRI2 failed to create screen` is expected.

## Swarm workflow (what worked)
- Coordinator views JPGs with `read` and scores numerically; subagents implement in **disjoint
  files inside separate worktrees** `/tmp/opencode/wt/w12-*`; compile-check to `/tmp/opencode/`
  only (never run `make` in a worktree); each writes `swarm-docs/<round>-<topic>.md`.
- **Subagents CAN `read` downscaled JPGs (≤768px)** now — multimodal is fixed; never read raw
  multi-MB PNGs. Ignore the small white 4-point sparkle bottom-right of generated `p*` refs (UI
  watermark). Occasional `cannot preserve this message field across protocols` errors were
  transient proxy hiccups — redispatch fresh sessions, keep dirty worktrees (never reset).
- Merge disjoint branches into master with `git merge --no-ff`, then `make -j4` in
  `/root/After-Ash/native`, shoot, score, commit checkpoint.
- **Blender ONLY in GitHub CI** (`hmphdev/after-ash-studio`), never run locally.

## Blender CI studio status
- Public repo `https://github.com/hmphdev/after-ash-studio`, `gh` active account `hmphdev`
  (also has `HEBEI77` inactive; keep `hmphdev` active).
- `.github/workflows/studio.yml`: `workflow_dispatch` (`subject=heroine`, `quality=final`),
  `ubuntu-24.04`, `pip install bpy==4.3.0 numpy<2 Pillow`, outputs `heroine.glb`, `heroine.blend`,
  manifest, 4-view Cycles CPU previews. Trigger with
  `gh workflow run studio.yml -R hmphdev/after-ash-studio -f subject=heroine`.
- **Latest successful build**: `run 52320505994`, 62 parts / 24,884 tris, 16 materials, height
  1.732 m, sole 0, `heroine.glb` 1.1 MB with embedded painted face/body textures. Uses
  `assets/onizaki/base.npz` + `Character_Face.png` / `Character_Body.png` (Z-flip, scale .89524)
  and `assets/wardrobe/mara.npz` hair/scarf parts, with procedural charcoal coat, boots, sword.
  **Attribution mandatory**: David Onizaki (@donizaki), CC BY 4.0, Sketchfab URL — see
  `assets/onizaki/THIRD_PARTY.md` and `/root/After-Ash/swarm-docs/ASSET-REUSE.md` (it is **CC BY
  4.0, not CC0**).
- Known visual defects to polish in CI: white base-body skin slivers at left inner forearm, waist
  and inner ankles; coat front plain slab (lapels/bandolier too subtle); boots chunky; contrapposto
  subtle. 6 lines of uncommitted partial edits sit in `art/heroine.py` — inspect before continuing.
- CI caveats: pip `bpy` has no `bmesh` (uses `from_pydata`); `to_track_quat` rolls cameras in +Y-up
  (explicit basis used); `export_yup=False` preserves engine coordinates; Node 20 action warnings
  are non-fatal.

## Key docs to read first on the new phone
`swarm-docs/HANDOFF.md` (this file), `swarm-docs/README.md`, `swarm-docs/CANON.md`,
`swarm-docs/ASSET-REUSE.md`, `swarm-docs/NEW-REFS-INDEX.md`, `swarm-docs/NEW-REFS-NUMERIC.md`,
`swarm-docs/v20-score.md`, `swarm-docs/w21-*.md`, `swarm-docs/LOOKDEV-WHY-REFS-WORK.md`.
