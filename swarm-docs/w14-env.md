# w14-env — Round 14 calibration: ground rubble density, tattered banners, solid dark brazier

Agent: `w14-env` · worktree `/tmp/opencode/wt/w12-env` (branch `w12-env`, merged `master 502f499` = v13 checkpoint first, commit on that branch)
File changed: **`native/src/scene/environment.cpp` only** (no geometry/header/renderer/world sync, no other files touched).
Compile/harness artifacts: `/tmp/opencode/w14_env.o`, `/tmp/opencode/w14_env_compile.log`, no-GL harnesses `/tmp/opencode/w14_env_harness`, `w14_env_harness2`, `w14_env_verify`, `w14_env_diff_head/new`, `w14_matcount`, `w14_matcount_head`.

## 1. Courtyard ground density: 30 small dark rubble chips (DONE)

The smooth/wavy warm-pool ground in `v13_court.jpg` / `court_trail13.jpg` is dominated by the renderer's world-space FBM albedo/normal detail multiplied by the amber bounce (geometry relief is unchanged, see §4). Environment's geometry contribution is now a dense scatter of **30 appended small faceted chips** (`items 132..161`, r `.06–.12 m`, 22 `kMatRock` mat3 + 8 `kMatStoneDark` mat2), no colliders, no main-rng draws:

| Band | Count | Placement intent |
|---|---|---|
| Fire ring / warm pool | 12 | `(-1.55,1.30)` … `(1.45,2.95)`, all `0.98–1.85 m` from fire centre (outside the r `.64` ring stones + their `.2–.3` radii) |
| Palisade base / left midground | 8 | `(-2.15,-.35)` … `(-.65,-2.20)`, around the two palisades at `(-2.8,-1.0)` / `(-1.3,-2.6)` |
| Arch-foot approach / back midground | 10 | `(-2.80,-3.40)` … `(1.55,1.10)`, z `-3.95..-2.55` and right side |

- Each chip: `makeRock(r, Rng(0xACED0A01ull + i*977ull))`, flattened `{1.00,.72,.95}` (mat3) or `{1.12,.65,.88}` (mat2), seated at `groundHeight(x,z) + r*.05/.06`, `castShadow=false`, local yaw from its own rng. Faceted rock only — no boxes, no cones, no smooth spheres.
- Measured per-chip relief fit: **min vertex gap `[-.0392, -.001] m`** (every chip sunk into the relief), **max proud `0.0817 m`**, world size `.12–.26 m` wide × `.04–.09 m` tall, NDC footprint `.04–.11` wide.
- None in the hero corridor (`x -.1..1.1, z -1.8..1.2`), none inside `.95 m` of the fire, none in `z>3.5` (v11 foreground framing untouched), zero new colliders.
- Visible ground centres `|NDCx|<1, y[-1,.2]`: rubble/wood **38 → 57** (+19 inside that window; 27 of 30 chips fully inside `|NDCx|<1`, 3 edge slivers). Coarse lower-half dark coverage **3.6% → 4.9%**, lower-half solid **16.5% → 17.8%**; snow coverage stays **0.0%**.

## 2. Banner cloth: tattered V-notch hem + frayed edges (DONE)

`makeBannerCloth(w,h,cols,rows)` (called only by the two palisade banners) keeps its 99-vertex / 160-triangle grid and **exact straight top edge** `x=(u-.5)*w, y=+h/2, z=0` at `v=1`, so `env.banners[].topPos` and both recorded banner positions remain bit-identical to v13. The lower edge is deformed by `(1-v)` blend:

- central swallowtail V-notch `.26*h * max(0, 1-|u-.5|*3.2)` plus a fixed 9-column jagged fray table `[0,.06,.02,.10,.03,.12,.02,.07,0]*h`;
- outer edges taper inward near the bottom (`10–15%`) with a row-dependent zig-zag, and a small `.012 m` cloth curl in Z;
- since `dy/dv = h - hem >= .71*h > 0`, no row folds or degenerate triangles; zero rng draws.

Measured bottom hem local y (`h=1.25`): `0.725, 0.800, 0.815, 1.045, 1.087, 1.070, 0.815, 0.812, 0.725` — a `.362 m` V-cut between centre and tails with jagged stepped teeth; top row is constant `1.975` on all 9 columns (`topErr=0.0000`). Both banners remain `mat8`, indices **53 / 56**, topPos `(-3.909,1.795,0.012)` / `(-2.758,1.922,-2.243)` — validity **YES**.

## 3. Fire brazier: solid dark iron basket, flame-dominant silhouette (DONE)

The v13 3-leg tripod and hub are kept, with heavier dark iron coverage so the flame reads above a solid basket rather than a bright wireframe cage:

| Part | v13 | v14 |
|---|---|---|
| 3 tripod legs | `r .014/.018` | `r .018/.024` |
| Basket bowl | none (open cage) | **closed 8-segment faceted frustum** `rTop .30, rBot .17, h .22` at `y .45` (`y .34–.56`), +32 tris |
| Lower / belly / upper hoops | `.028@.40` / `.036@.74` / `.024@1.00` | `.038@.40` / `.048@.70` / **`.036@.90`** (upper hoop lowered `.10 m`) |
| 6 flared vertical ribs | `.013/.016`, `h .66 @ y .71` | `.024/.030`, `h .62 @ y .68` |

- Flame sprites live at `y .54–.76` (world.cpp); the bowl rim/top cap at `y .56` sits at the flame base, so the lower sprite is naturally masked by the basket while the bright core tongues (`y .68–.76`) and upper flame burst cleanly above the lowered upper hoop.
- `mat7` item 94 stays one item, NDC bbox `x[-.761,-.153] y[-.335,-.049]` (v13 `[-.759,-.155] [-.334,-.049]`), `560 verts / 676 tris` (v13 `644 tris`). `firePos` **exact `(-0.55,0,1.75)`**, campfire collider `[23]` `(−0.55,1.75,r1.05)` unchanged.

## 4. v13 fixes preserved

- Ground relief **bit-identical to v13/v12**: `makeGroundRelief(96,40.f)` = 9409 verts / 18 432 tris, 6 m UV tile, `castShadow=false`; central 12×12 m RMS `0.1369 m`, mean `0.0894`, min `−0.1900`, max `+0.3461`, `normal.y ∈ [0.859,1.000]`. Height at fire / hero / north path `0.00000 m`.
- Faceted drifts (`makeRock`), zero white snow chips: `VISIBLE ground centres ... snow=0`, lower-half snow `0.0%`; all mat4 remains high snow caps.
- Dark rock shards (v13 items 123–131) unchanged; dark arch silhouettes items 112–114 unchanged (except a 1.5e-8 compiler-ULP delta in item 112, see §5).
- Arch 1.5×/v12 scale unchanged: main mat1 arch NDC spans LEFT `[-1.717,+.180] y[+.406,+1.201]`, RIGHT `[+.405,+2.385] y[+.287,+1.187]`, MAIN `[-.914,+1.037] y[+.358,+1.120]`; combined spanX `4.102`, top y `1.201`.

## Contract / counts / determinism

| Check | Result |
|---|---|
| `Environment::firePos` | **exact `(-0.55f, 0, 1.75f)`** |
| Items / colliders / banners | **162 / 32 / 2** (≤165, +30 items, +0 colliders) |
| Material counts (items / tris) | mat0 `1/18432`, mat1 `4/1120`, mat2 `22/1996`, mat3 `101/11040`, mat4 `24/1272`, mat5 `2/432`, mat6 `5/956`, mat7 `1/676`, mat8 `2/320` (v13: `1/18432, 4/1120, 14/1356, 79/9280, 24/1272, 2/432, 5/956, 1/644, 2/320`) |
| Total triangles | **36 244** (v13 33 812; +2 400 chips +32 iron bowl) |
| Banners valid | **YES** (cloth indices 53, 56, mat8, topErr `0.0000`, topNDC `(-1.564,.315)` / `(-.794,.477)`) |
| Determinism (two builds, seed `12345^0xA25B`) | **YES**, full hash `1ec4e0236f4c948d` (v13 `73b33677f9454e5c`) |
| Invariance vs v13 HEAD (`502f499`) | Colliders `2d1f71cf668142ed` and banners `d545b713d69f802e` **bitwise identical**; ground `6b9697fe27f7f7a2` identical; **all 132 v13 items byte-identical except intentional 53, 56 (banner cloth), 94 (brazier)** and a 1.5e-8 ULP compiler FMA-contraction delta on one vertex of item 112 (no source change to that block) |
| No floating items | `GROUNDED seating: bad(>0.08m)=0`, worst gap `0.0774 m` at item 86; raw `>0.12 m` count 17 = intentional elevated snow caps, banners, backdrop lintel (unchanged) |
| No smooth spheres | `SMOOTH SPHERES r>.1 m = 0` (all added geometry faceted `makeRock` / 8-seg `makeCylinder`) |
| Hero/fire clearance | Colliders `[18] (0.58,0.23,r.31)`, `[19] (−0.91,2.84,r.36)`, `[23] fire (−0.55,1.75,r1.05)` unchanged; v11 foreground framing items 101–106 min dFire `4.711 m ≥ 3.5`; no new scatter in `z>3.5` |
| Coverage (courtyard camera replica) | upper-half dark `65.3%` (v13 `65.4%`), arch ROI dark `76.7%` (v13 `77.0%`), lower-half dark `4.9%` (v13 `3.6%`), lower-half snow `0.0%` |

## Compile / harness verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/environment.cpp -o /tmp/opencode/w14_env.o` — **OK** (only the two pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).
- `/tmp/opencode/w14_env_harness` (counts, determinism, arches, fire, coverage), `/tmp/opencode/w14_env_harness2` (relief stats, seating, ASCII silhouette), `/tmp/opencode/w14_env_verify` (banner hem/topErr, iron bbox, per-chip relief/NDC, sphere check), `/tmp/opencode/w14_env_diff_head` vs `w14_env_diff_new` (per-item/collider/banner hashes vs v13 HEAD), `/tmp/opencode/w14_matcount` — all linked against `/tmp/opencode/w14_env.o` (or `w14_env_head.o`) + `native/src/render/geometry.cpp`.
- No `make`, game binary, or GL render run in this worktree.

## Risks / deferred

1. **None deferred** — all three v14 visual gaps were implemented within `environment.cpp`.
2. The solid iron bowl top cap at `y .56` masks the lowest part of the biggest flame sprite (centred `y .54`) by depth test; the core tongues at `y .68–.76` remain fully above it. If the flame reads too short in the next GL capture, lower the bowl centre `.45 → .40` (rim to `.51`) or switch `makeCylinder(..., false)` to `openEnded=true` plus a thin bottom disc.
3. Warm-pool FBM blotches themselves remain a renderer/world material concern (unchanged relief, as in v13 §1); the 30 chips add broken-surface detail without altering the ground shader.
