# After Ash — HANDOFF (Dec 29, ~10:15, v25 + Android mobile tier)

## TL;DR — where things stand
- **Master HEAD `42e0f34`**, clean tree, pushed to `https://github.com/hmphdev/after-ash`.
  Desktop `native/` lookdev is at **v25** (`4827042`, clean build + shots + `v25-score.md`).
- **Playable Android APK via CI** is live: https://github.com/hmphdev/after-ash/releases/tag/ci-master
  (direct: `.../releases/download/ci-master/AfterAsh.apk`, local `/sdcard/After-Ash/AfterAsh.apk`).
  `com.hmphdev.afterash`, arm64-v8a, GLES3, landscape immersive, debug-signed with cached CI key.
- **On-device status**: first APK died on Adreno 610 GPU watchdog (`2340×1080` full desktop
  pipeline). Mobile tier fixed the crash; fast Android shader brought **3.0 fps → 9.8 fps**
  (101 ms/frame at 640×360 FBO). Still needs ~6× more shader/overdraw reduction to hit the
  author's target **60 fps** (phone refresh rate). All Android native changes are `#ifdef __ANDROID__`
  guarded; desktop shot MD5 `5e5c5908732d1a0b66fbf777c925cf6a` is bit-identical.
- **Round 26 lookdev branches (3 finished, NOT merged into master)**:
  - `w12-geometry` `0970541` — 3 separated banners (overlap 4251→0 px, cloth 12.82%, RGB 164/123/87)
    + **palisade cone tip fix** (`0.298 m → 4.8e-7 m` axis error; author spotted detached tips).
  - `w12-ridge` `a36be42` — smooth wind-swept snow drifts, near-black crevices 37%→16.9%,
    richer ice facets (snow 4.51% vs p5 4.44%, TR L 80.1 vs p5 80.8).
  - `w12-render` `962710d` — ridge + lamp highlight rolloff (clip 73/90 px → 0), subtle stone cavity depth.
  - `w12-world` **cancelled** with dirty unverified `world.cpp` sweep in
    `/tmp/opencode/wt/w12-world` (15.insertions/15 deletions; do NOT merge blindly — inspect `git diff`).
- **Blender CI studio** `https://github.com/hmphdev/after-ash-studio` (`ac7e2ac`, run
  `52340043676`): 67 parts / 30,442 tris, zero skin poke-through, CC BY 4.0 Onizaki female base.

## Critical paths
| Thing | Path |
|---|---|
| Main project | `/root/After-Ash` (git repo, master `42e0f34`, pushed) |
| Engine | `/root/After-Ash/native` (`make -j4`, ~18–36 s) |
| Android app + CI | `/root/After-Ash/android/`, `.github/workflows/android.yml`, `swarm-docs/android-apk.md`, `swarm-docs/android-mobile-tier.md` |
| APK | `/sdcard/After-Ash/AfterAsh.apk` (also `/data/local/tmp/AfterAsh.apk`), release `ci-master` |
| Docs / refs | `/root/After-Ash/swarm-docs/` (`CANON.md`, `v25-score.md`, `refs/ref1–3.jpg`, `p1–p11.jpg`, `v10–v25*.jpg`) |
| Phone copies | `/sdcard/After-Ash/` (render JPGs, generated refs, `heroine*.jpg`, `heroine.glb`, `AfterAsh.apk`) |
| Worktrees | `/tmp/opencode/wt/w12-{world,render,env,figure,ridge,assets,geometry,android}` |
| Blender CI studio | `/tmp/opencode/after-ash-studio` → `https://github.com/hmphdev/after-ash-studio` |
| Author's prior project | `/root/ashfall-native` (CC BY 4.0 Onizaki base + wardrobe; proven Android CI workflow) |

## Device facts (we are ROOT on the phone itself)
- **Redmi Note 8**, Snapdragon 665 / **Adreno 610**, 2340×1080 landscape, 60 Hz.
- Direct shell access: `pm`, `am`, `input`, `logcat`, `dumpsys gfxinfo`, `setprop` all work.
- **Install from `/sdcard/` fails** (`system_server` SELinux denied `fuse` read). Always:
  `cp /sdcard/After-Ash/AfterAsh.apk /data/local/tmp/AfterAsh.apk && pm install -r /data/local/tmp/AfterAsh.apk`
- Wake screen before launch: `input keyevent 224`; then
  `am force-stop com.hmphdev.afterash; logcat -c; am start -n com.hmphdev.afterash/.MainActivity`.
- Native logs: `logcat -d -s AfterAsh:V` (tag `AfterAsh`). GPU watchdog signature:
  `kgsl-3d0: ... gpu timeout ctx ... gpu fault`, then `ActivityManager: Process ... has died`.
- If screen is asleep (`dumpsys power | grep mWakefulness=Asleep`), frames don't pump.

## Android performance work — exact measured history
| Build | FBO | Frame | Breakdown (ms) | Notes |
|---|---:|---:|---|---|
| First APK (`c1122570`) | 2340×1080 | **GPU watchdog kill @12 s** | — | full desktop pipeline, 7.6× pixels, 2048²/1024² shadows |
| Mobile tier (`88a53045`) | 768×432 | **328.4 ms (3.0 fps)** | moonShadow 4.5, solidSubmit 9.4, scene **351.3**, godRays 2.2, post 9.7, blit 2.9 | no crash; Android shadows 512²/256², 3×3 PCF, bloom 17→5, God rays 14→7 |
| Fast shader (`066793c0`) | **640×360** | **101.5 ms (9.8 fps)** | moonShadow 3.0, solidDraw **55–62**, spriteDraw **16–26**, godRays 1.5, post 6.0, blit 2.3 | no sin-FBM (48 sin/px cut), 1-tap shadows, Blinn-Phong, 2 point lights |

**To reach 60 fps (16.6 ms) need ~6× further reduction**, focused on `solidDrawMs` (~58 ms)
and `spriteDrawMs` (~20 ms). Runtime FBO knob: `setprop debug.afterash.fbo_w 512` (or 384/768),
height = w*9/16; default 640×360 in `android_entry.cpp`. Lowering FBO to 384×216 gives 2.78×
fewer pixels; 320×180 gives 4× (very chunky, eyes ~3px). Also consider on Android: disable
shadow passes entirely (~3 ms), cut particle/streak cap in half (~10 ms), simplify `progSolid`
further (skip normal/rough/snowMask maps, fire haze loops, spot loop, sparkHash), or a cheap
2-pass mobile shader variant. 60 Hz frame pacing is already implemented in `AfterAshView.kt`
(`RENDERMODE_WHEN_DIRTY` + 16.6 ms HandlerThread pump; no cap below 60).

## FIRST NEXT STEPS
1. **Android 60 fps**: dispatch one agent on `w12-android` to cut `solidDrawMs`/`spriteDrawMs`
   ~6× (Android-only), CI build, download APK; I install + read `logcat -d -s AfterAsh:V`
   here on-device. Iterate until avg frame ≤16.6 ms.
2. **Merge round 26**: `git merge --no-ff w12-geometry`, `w12-ridge`, `w12-render` into master;
   `make -j4`; shoot `v26_court_t6.png 6`, `v26_ridge_t2.png 2`, lamp walk, hero close,
   determinism twin; score with `v25-score.md` formulas; write `v26-score.md`; view JPGs.
   Note `w12-world` was cancelled dirty — either inspect/finish its slate-stone + fire up-light
   work or discard it (do NOT lose the uncommitted diff without checking).
3. **Rebuild CI APK from merged v26 + fast mobile shader**, publish to `ci-master`, install here,
   and hand the phone to the author for real in-game feedback.
4. **Texture quality** (author's question, deferred until in-game): bad "low-res" feel comes from
   procedural texture resolution/tiling + low texel density on stone/ground and the 60px heroine
   face; snow/cloth read better. Plan: higher-res PBR maps / anisotropic filtering / CC0-CC BY
   texture packs added to `swarm-docs/ASSET-REUSE.md` ledger — **after** the author plays and
   points at what actually annoys them in motion.

## What each recent round achieved
- **v22** (`73d362c`): blue-violet aurora replaced green-teal wash (top sky L 51.7→41.2).
- **v23** (`2549f65`): connected mountain wall + 1.06 m ledge, draped banners, hero cool rim,
  ridge ice5 RGB 42.5/65.4/80.6, lamp p99 234.4 / clip 206 px.
- **v24** (`dff7366`): court B/R 1.34→1.07, warm pool radEq 97.1, banner cloth 10.51%,
  eyeWhite 216→313 / eyeIris 335→470, ridge p90 192→119.6 / snow 14.56→1.40%, lamp clip 206→69 px.
  New artifacts: electric-blue arch spotlight + ridge checkerboard snow.
- **v25** (`4827042`): blue arch hotspot **7566→0 px**, smaller snow dashes, connected snow drifts
  (snow 3.43% p5 4.44%, TR L 75.0 p5 80.8), rock tint `{0.90,1.00,1.15}`, broader lamp cone
  (b170 9.92% p5 12.34%, p99 235.9, R/B 1.208), banner sag + 38 crevice slivers, slimmer brows,
  eyeWhite 302 / eyeIris 458 / catchlight 16, colliders 32 unchanged, determinism MD5 `5e5c5908…`.
- **Android CI mobile tier** (`42e0f34`): `android/` Gradle + GLSurfaceView + JNI + touch joystick
  + `SCENE`/`LAMP` buttons; `#ifdef __ANDROID__` in `headless_gl.cpp` / `renderer.cpp`;
  640×360 fast-shader FBO with `debug.afterash.fbo_w` knob; desktop bit-identical.

## Numeric targets (`v25-score.md`, `NEW-REFS-NUMERIC.md`)
- **ref1 court**: L 43.9, p10 15.1, %<12 5.46, B/R 1.09, warm 10.34%, cold 35.02%,
  warm pool radEq 97.3 / 8.96% / centroid (0.463,0.757), archFog RGB 40/46/55 L 45.3 B/R 1.39.
- **p2 fire/banners**: cream cloth RGB 152/119/88 L 124 R/B 1.73, warm cloth 14.80% ROI,
  warm pool radEq 95.0 / centroid (0.508,0.751), bannerROI L 71.9.
- **p3 heroine**: body RGB 56/64/74 B/R 1.32 dark35 22.6%; face RGB 78/67/70 B/R 0.89 L 69.6.
- **p5/p7/ref2c/ref3c ridge**: L 59.5 / 66.5 / 53.8 / 53.3; p5 ice RGB 43/71/84, strictTeal
  13.58%, snow 4.44%, p90 127.1, TR L 80.8, lower band L 37.2 snow 0%; lamp p99 235–240,
  cone b170 12.34% (p5) / 37.51% (p6), cone R/B 1.08–1.24, clipped CC <20 px; streaks@12 ≥4.3.
- **v25 top gaps**: banners merged into one strip + low fire up-light centroid (y=0.885 vs 0.751);
  saturated blue flat-lit ruins (archFog L ~60 vs ref1 45.3); ridge sawtooth drift edges/black
  crevices/high ice5 strictTeal ~21%; ridge bright clip 0.201%/73 px; lamp burst short of p6.
  Round-26 branches already fix banners, palisade tips, drifts, ice facets, and clipping.

## Canon & design constraints (DO NOT violate)
- **Not post-apocalyptic, not turn-based GM, not snow-climbing, not fixed dioramas.** Snow is
  **aesthetic only**; infinite traversable world is the goal; current `native/` is the lookdev testbed.
  Deferred: infinite procedural world streaming, AI story pre-generated at start, ambient AI
  presence, smart subordinates, no quest/win state.
- Ref captions (*"last war broke here"*, *"that's what the rope is for"*) and rope are **not canon**.
- Heroine stays female for `p3_heroine`/`ref1` fidelity. Male base (`Seed-san`, VRM PL 1.0)
  documented as deferred in `swarm-docs/ASSET-REUSE.md`; female Onizaki CC BY 4.0 base in use.
- No A* for NPC nav (DF-style local steering + shared flow fields + hysteresis + stuck escalation);
  mundane human leisure; unfair-but-legible combat; distant wars as quiet residue.
- Broadly reuse open-source/CC assets with license ledger (`swarm-docs/ASSET-REUSE.md`).

## Locked engine conventions
- RH `lookAt` (det +1), `GL_CCW`; figure front `-Z`; facing `atan2(-dx,-dz)`; positive limb
  swing forward; knee flexion negative; courtyard `firePos (-0.55,0,1.75)`.
- Landscape **768×432 lookdev**; courtyard camera `az -0.18, el -0.14, dist 3.6, fovY 46°`;
  ridge `az .48, el .50, dist 9.4`.
- Materials: 0 ground, 1/2 stone, 3 rock, 4 bright snow, 5/6 wood PBR, 8 cream banner,
  9 hero coat, 11 dark cloth, 12 skin, 13 hair, 20 red scarf, 23 ice (`iceSheen=1.0`),
  24 soft cold ground snow, 25 eyeWhite, 26 eyeIris, 27 lip, 28 footprint.
- `renderer.setSkyClearColor(Vec3)` decouples sky/void clear from ground fog (courtyard only);
  fire haze gated by `vis`+albedo+upward normal; ground-only warm bounce gated by `N.y`;
  shader gates `uSkinShade`, `uCoatDark`.
- Headless EGL stderr `libEGL warning: DRI2 failed to create screen` is expected.

## Swarm workflow (what worked)
- **Normal parallel mode** (`make -j4`, disjoint worktrees/agents); low-CPU mode only while author
  is gaming on-device. Coordinator views JPGs with `read` and scores numerically; subagents
  implement in **disjoint files** inside `/tmp/opencode/wt/w12-*`, compile-check to
  `/tmp/opencode/` (never `make` in a worktree), write `swarm-docs/<round>-<topic>.md`.
- **Subagents MAY `read` downscaled JPGs (≤768px)** — "with eyes they can code better".
  Ignore bottom-right white 4-point sparkle in generated `p*` refs (UI watermark).
  Transient `cannot preserve this message field across protocols` proxy errors → redispatch
  fresh sessions, preserve dirty worktrees (never reset).
- Merge with `git merge --no-ff` → `make -j4` → shoot → score → commit → push milestone.
- **Blender ONLY in GitHub CI** (`hmphdev/after-ash-studio`), never run locally.
- `gh` active account `hmphdev`.

## Blender CI studio status
- Public repo `https://github.com/hmphdev/after-ash-studio`, `.github/workflows/studio.yml`
  (`workflow_dispatch`, `ubuntu-24.04`, `bpy==4.3.0`, 4-view Cycles CPU previews + `heroine.glb`
  with `export_yup=False`). Trigger: `gh workflow run studio.yml -R hmphdev/after-ash-studio -f subject=heroine`.
- **Latest**: run `52340043676` (49 s), 67 parts / 30,442 tris / 17,124 verts, height 1.732 m,
  sole y=0, front -Z, +Y up, seed 20261228. Zero skin poke-through on all 4 views; notched
  lapels, diagonal bandolier + brass buckle, zipper, fold ridges, tapered boots, layered scarf.
  **Attribution mandatory**: David Onizaki (@donizaki), CC BY 4.0 (not CC0) — see
  `assets/onizaki/THIRD_PARTY.md` and `swarm-docs/ASSET-REUSE.md`.
