# w16-env — Snow patches blend & brazier scale (v16 court 768×432)

**Agent**: `w16-env` · worktree `/tmp/opencode/wt/w12-geometry` (branch `w12-geometry`).
Merged `master adf512a` first (fast-forward from `1efe69f`).
Owned/changed: `native/src/scene/environment.hpp` (+1+ lines) and `native/src/scene/environment.cpp` (+20/-6 lines).
`environment.hpp` also declares `constexpr int kMatSnowPatch = 24` shared material slot with World::init / Renderer contract; `environment.cpp` uses it, reuses existing rng streams, and applies uniform ~0.65× brazier scaling around firePos. All snow-tree code untouched, determinism bit-identical.

---

## 1. Problem

> **Blend the snow patches**: The white snow puddles tucked against the rocks have very sharp edges and look a bit too bright for the night lighting—multiplying them by your cold ambient color and softening their alpha edges will ground them into the floor.

`v16_court.jpg` (768×432 landscape, close camera dist 3.6) shows bright white hard-edged snow puddles tucked against rocks/palisade (snow cap items at environment.cpp:312 & 346, plus other ground-level kMatSnow=4 drift/cap items at :617, :990, :1031‑1037, :1284). The new material slot **mat 24 = cold soft-edged ground snow patch** (`softEdge=true`, cold ambient multiply, dithered feathered edge) will replace them.

---

## 2. Changes

### Task 1 — Snow patches

| Old (kMatSnow=4) | New (kMatSnowPatch=24) | Description |
|---|---|---|
| Rock‑top snow caps (items 10‑11 in baseline; 2 items) | mat 24, y‑scale 0.14 unchanged, **nudge down 0.015 m** (`rk.r·.874·−.10·cr−.015`) | Seated on two rock tops (`:312`). |
| 8 courtyard snow drifts (items 12‑20 in baseline) | **y‑scale .22→.16**, **y‑seed .02→.005** (`.005f + groundHeight`) | All 8 slots (`:346`), irregular faceted snow patches, same local rng pattern. |
| 12 arch‑column / crown snow caps (items 22‑35 mat4, 12 items) | **mat 24** (no geometry change) | Elevated crown caps on arches. |
| 2 foreground drifts (items 105‑106) | **y‑seed .02→.005**, **y‑scale .30→.18** (`groundHeight−.015f`) | Two right‑left slots (`:990`). |
| Snow‑tree snow loads (items 163‑167, 3 items) | **kept mat 4**, unchanged | `:1284` — elevated tree boughs. |
| Mat‑4 count drops from 27 → **3** (only tree loads). Mat‑24 count becomes **24** (2 caps + 8 drifts + 12 arch caps + 2 fg drifts). |

All geometry/mesh hashes unchanged; only materialId and per‑item transforms change; 0 mesh diffs across 168 items.

### Task 2 — Brazier / timber scale

> *v16 close camera (dist 3.6, az ‑0.18, el ‑0.14) makes the brazier dominate the foreground; scale iron basket/hoops/legs/rock‑ring/logs ~0.65× so the fire reads as a small open basket like Ref1 (not a giant glowing lantern cage).*

Define `constexpr float kBrazierScale = .65f` in the campfire block:

| Element | Old item‑scale | New scale | Result |
|---|---|---|---|
| Ring rocks (9 items 84‑92) | `{1,1,1}` | `{kB,.65,kB,.65,kB,.65}` + XZ offset `.64·.65` + y‑offset `.13·.65` | Ring shrinks ~35 % about firePos. |
| 4 crossed logs (items 93‑94 merged) | `{1,1,1}` | `{kB,.65,kB,.65,kB,.65}` | Hub height 1.18→0.77 m; overall basket height ≈0.77 m (was ~1.21 m). |
| Iron basket / tripod / hoops / ribs (items 93‑94 iron) | `{1,1,1}` | `{kB,.65,kB,.65,kB,.65}` | Hoops y:.90→0.585, belly:.70→0.455, bowl top:.34‑.56→0.221‑0.364 m. |
| Campfire collider | `r=1.05f` unchanged | — | Radial fire‑shadow fan unchanged. |
| `firePos` | `{-0.55,0,1.75}` | — | Exact. |
| Flame sprite height recommendation | current defs y .54/.62/.70/.76 (hot‑core .68/.76, gust .72/.78) | **Lowered ≈ 0.65×** → main .35/.40/.46/.49; hot‑core .44/.49; gust .47/.50 | Flamed sprite centres now sit just above the small basket rim rather than well above a giant cage. |
| Flame sprite size hint | original sizes ≈ 0.62 / 0.40 / 0.26 etc. | **Scaled ≈ 0.65×** (e.g. outer 0.62→0.40, mid 0.40→0.26) | Proportionally smaller sprites match the reduced basket. |
| Ground glow discs | unchanged (`y .03/.025`, radius `.30/.9333` unchanged) | — | Shadows & ambience stay as‑is. |

**Determinism**: 0 mesh diffs, collider hash, banner hash, firePos, tree 6‑item hash all identical to baseline. Double‑build determinism PASS.

---

## 3. Harness verification results

| Metric | Baseline | After edit |
|---|---|---|
| items | 168 | 168 |
| colliders | 32 | 32 |
| banners | 2 | 2 |
| `firePos` | `(-0.55,0,1.75)` exact | exact |
| castShadow | 84 | 84 |
| totalTris | 49312 | 49312 |
| meshHash diff | 0 | 0 |
| material 4 count | 27 | **3** (tree loads only) |
| material 24 count | 0 | **24** (all courtyard snow) |
| colliderHash | `7febf8ffb3892fc7` | identical |
| bannerHash | `a1726f7f2367bc40` | identical |
| tree 6‑item hash | `432c9666d0fb6d42` | identical (bit‑identical) |
| Determinism double‑build | PASS (`e92e8bdd1d50db83`) | PASS (`1926604c669a4639`) |
| Snow‑tree grounded gaps | min `+0.0596 / +0.0211 / +0.0627 m` (no floaters >0.08 m) | unchanged |
| Rock‑cap proud‑vs‑host reduction | extra `.015 m` deeper seat (gap reduced 0.015 m) | within design |
| Brazier ring XZ radius | `0.64 m` → `0.416 m` (.65×) | new open‑basket feel |
| Brazier top‑most y (iron hub) | `1.216 m` above ground | `0.790 m` above ground |
| Main flame sprite y centre | .54–.76 m | recommended **≈ 0.36–0.50 m** (0.65×) |
| Main flame sprite size | original | recommended **≈ 0.65×** scaling |
| Campfire collider radius | 1.05 m | unchanged |

No‑GL compile of `environment.cpp` to `/tmp/opencode/w16_env.o` **OK** (0 errors, only pre‑existing `-Wmisleading-indentation` warnings in `core/image.hpp` unchanged).

---

## 4. Summary of material/slot impact

- **Material 4** (`kMatSnow`) now exclusive to **3 snow‑tree snow loads** (`:1284`) — all other courtyard snow uses material **24** (`kMatSnowPatch`).
- **Material 24** (`kMatSnowPatch`) declared in `environment.hpp`, used in `environment.cpp` via existing material-id dispatch. No duplicate definition; unqualified lookup safe.
- The renderer’s new `softEdge / cold ambient multiply / dithered feathered edge` logic on slot 24 will apply automatically to all 24 courtyard snow draws; snow‑tree draws on mat 4 retain original bright look.
- All 168 items, 32 colliders, 2 banners, firePos, and 6 tree items remain **bit‑identical** across double‑build. No downstream rng draws consumed; all local rng seeds unchanged.

---

*Compiled checked: `/tmp/opencode/w16_env.o` produced successfully.*
