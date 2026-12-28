# w19-env-tree — Courtyard composition + fuller snow trees

**Agent**: `w19-env-tree` · branch `w12-geometry` @ `/tmp/opencode/wt/w12-geometry`.
Merged `master 9cc98d8` first (fast-forward from `3f26a5c`).
Owned/changed **only**: `native/src/scene/environment.cpp` (+210/-24) and
`native/src/render/geometry.cpp` (+27/-33). `environment.hpp` untouched.
No GL / image reads; all verification via no-GL CPU harnesses.

Context: new generated refs (`NEW-REFS-INDEX.md`) emphasize `p1_arch_depth`
(three receding arch layers, chipped ashlar, broken pier stubs and fallen
tilted voussoir columns, luminous blue-grey fog) and `p2_fire_banners`
(3 tall cream tattered banners on slender poles behind an 8-log X-crossed
sharpened timber fan around a small brazier). No conifers in the refs, but
our biome trees remain as an aesthetic addition without occluding arches or
banners.

---

## 1. Changes in `native/src/scene/environment.cpp`

### A. Arch depth / no flat grey box / broken lintel
| Location | Before | After (v19) |
|---|---|---|
| Distant silhouettes `sils[2] = {1,-18,8,5}` (old flat 8×5 m grey rectangle at NDC x[-.368,.106] y[-.426,.288], filling the middle arch opening) | 2 stacked boxes, merged into item 97 | **Deleted** (`if (si == 2) continue;`); remaining 5 silhouettes shifted down one index, all hashes bitwise identical |
| New broken ruin fragments (item 100, replaces the deleted box's slot count) | — | 3 irregular broken pier stubs (`frags[3]`: `(-3.25,-11.8,h3.35)`, `(+0.75,-15.2,h2.65)`, `(-0.95,-18.4,h2.20)`) of 2–4 jittered ashlar drums with tilted broken tops + 3 fallen voussoir chunks, plus **2 fallen tilted voussoir columns** (3–4 short drums lying in the openings at `(-2.05,-12.6)` / `(+0.15,-16.4)`). Merged into ONE `kMatStoneDark` item, world-space baked vertices (pos=0), `castShadow=false`, local Rng `0xACED0C01`, **no new colliders**. Aggregate NDC x[-.534,-.080] y[-.488,.030] but narrow individual fragments leave wide misty gaps between arch planes. |
| Per-arch dark lintel (`lintRng`, mat2 darkParts of items 21/31/41) | 6 near-continuous blocks of 8 slots + 2 haunches | **3 ragged blocks** (slots 0/4/7), narrower `.72..1.02×` slot width, height `.62..1.10 m`, larger tilt `+-.13`; haunches trimmed slightly. 3 stone arches (mat1 items 20/30/40), voussoir crowns and all 12 snow caps **bit-identical**; local Rng (no main-stream draws). |
| Far dark lintel band `0xACED0703` (item 114, z=-9.1) | 9 blocks of 12 slots spanning NDC y[.049,.468] | **3 ragged blocks** (slots 1/5/10), width `.95..1.25 m`, height `1.00..1.55 m`, with wide open gaps for blue-grey fog between the receding arch planes; local Rng unchanged seed. |

### B. In-frame tattered banners (3 new, `makeTatteredBanner`, mat8)
Appended at END of `buildEnvironment` with local Rng (`0xACED0D01` /
`0xACED0E01 + i*977`), zero main-stream draws, **no new colliders**.
Item 168 = merged wood (3 slender poles r .048/.062, finials, crossbars,
diagonal guy struts, `kMatWoodDark`, castShadow=true).
Items 169–171 = `makeTatteredBanner(clothRng, w, h)` cloth (`mat8`,
castShadow=true) placed behind the crossed timber pile / palisade, plus 3
appended `env.banners` entries with exact straight-top-edge `topPos`
(measured error `0.0000 m` on all 5 banners).

| Banner | item | world topPos | NDC bbox | **norm bbox** | target |
|---|---|---|---|---|---|
| 2 | 169 | `(-2.038, 2.131, -1.046)` | x[-.587,-.376] y[-.327,.215] | **x[.207,.312] y[.337,.608]** | PASS |
| 3 | 170 | `(-1.392, 2.134, -1.646)` | x[-.401,-.238] y[-.298,.155] | **x[.299,.381] y[.351,.577]** | PASS |
| 4 | 171 | `(-0.776, 2.060, -2.245)` | x[-.266,-.132] y[-.301,.083] | **x[.367,.434] y[.350,.541]** | PASS |

All 3 land in norm x `.20-.48`, y `.30-.65`; 3 clearly visible (58–80 px
wide × 92–117 px tall at 768×432). No overlap with hero (NDC x ~.19..23,
y -.74..+.12) or fire (NDC x -.060, y -.917, flame top y ~-.326). Original
2 banners (items 53 / 56, `makeBannerCloth` swallowtail hem) remain
bit-identical.

### C. Palisade + X-crossed sharpened timber fan
- 9 pickets per palisade (items 51/52/54/55): `r .06/.09 → .09/.13`,
  cone tip `.075/.24 → .105/.28`, height `1.25..1.80 → 1.50..2.20 m`,
  tilt `+-.16 → +-0.28`; deterministic sinusoidal spacing jitter
  `+.055*sin(2.1i + p.x)` breaks picket uniformity. **Same 4 main rng draws
  per stake in the same order** → all 32 colliders bit-identical.
- New item 172: **8 thick X-braced sharpened leaning timbers** (4 crossed
  pairs, `makeCylinder(.78*r0, r0, len, 6)` with `r0=.056..072` plus
  `makeCone` points at the heads), fanning around firePos at azimuths
  1.55/2.35/3.15/3.95 rad, tilted 35–48° from vertical, `castShadow=true`
  for the sharp radial fire-shadow fan. Local Rng `0xACED0D51`, no colliders.

---

## 2. Changes in `native/src/render/geometry.cpp`

`makeSnowTree` / `addSnowSkirt` parameter-only changes (identical topology,
identical local Rng draw order, 1 caller draw, mat5/6 bark + mat4 snow
contract preserved; triangle counts unchanged):

| Element | v15b | v19 | Ratio |
|---|---|---|---|
| Bough snow cap thickness | `lerpf(.042,.026)H` | `lerpf(.067,.042)H` | **1.6×** |
| Bough snow cap width | `2.75*(.82+.42sin)` | `3.55*(.90+.45sin)` | **1.3×** |
| Cap lower-lip ratio | `.26*th` | `.34*th` | 1.31× |
| Wind-scoured thin caps | 14% | 10% | fewer gaps |
| `addSnowSkirt` baseR / lobeR | `lerpf(.205,.105)` / `lerpf(.145,.075)` | `lerpf(.265,.145)` / `lerpf(.195,.105)` | ~1.3× |
| `addSnowSkirt` yCrown / rimTh / rimDrop | `.058..040` / `.028..018` / `.048..030` | `.078..056` / `.042..028` / `.062..040` | ~1.4–1.5× |
| Trunk flare / body / leader min | `.072/.041/.0062 H` | `.090/.052/.0080 H` | ~1.3× |
| Bough base radius | `lerpf(.0245,.0150)H` | `lerpf(.032,.020)H` | ~1.3× |
| Root buttress radius / crotch / tip clumps / fork cap | `.019..028` / `.036..022` / `.028..018` / `.020` | `.025..036` / `.046..029` / `.036..023` / `.026` | ~1.3× |
| Upper-trunk snow mantle radius | `1.40*trunkR + .022H` | `1.45*trunkR + .030H` | fuller spire |

### Screen-space coverage (768×432 courtyard camera, z-buffered software raster)
| Tree | BASE snow px | NEW snow px | BASE snowFrac | NEW snowFrac | BASE max contiguous snow rows | NEW max contiguous snow rows |
|---|---|---|---|---|---|---|
| 0 | 9511 | **16230** | .878 | **.927** | 79 | **191** |
| 1 | 6966 | **10897** | .900 | **.937** | 82 | **154** |
| 2 | 7406 | **11575** | .919 | **.956** | 83 | **153** |

Snow now forms one continuous white-draped crown from top to base rather than
broken crescent tiers, while 530–1274 bark pixels remain visible as dark gaps.

---

## 3. No-GL verification results (seed `12345 ^ 0xA25B`)

| Metric | Baseline (HEAD `9cc98d8`) | v19 |
|---|---|---|
| items | 168 | **173** (≤185) |
| colliders | 32 | **32** |
| banners | 2 | **5** (2 original + 3 new, all valid, mat8) |
| totalTris | 49312 | 50524 |
| castShadow items | 84 | 89 |
| mat4 / mat24 / mat8 counts | 3 / 24 / 2 | **3 / 24 / 5** |
| ground relief tris | 18432 (96×96) | 18432 (bit-identical) |
| `firePos` | `(-0.55, 0, 1.75)` | exact `(-0.55, 0, 1.75)` |
| collider hash | `f4b39ea7190d3532` | **`f4b39ea7190d3532` (identical)** |
| banner hash | `5e74dcdb7105a055` | `bf3de5e21a864381` (2 old + 3 new) |
| determinism double-build | PASS | **PASS** (`env=a7de86cc960f732a`, col/banner/tree all identical) |

**Baseline invariance**: per-item hash diff over items 0..167 shows ONLY the
intentional edits — 21/31/41 (arch lintels), 51/52/54/55 (palisade pickets),
97→100 (flat box deleted, broken pier fragments inserted after the 5 intact
silhouettes 97–99), 114 (z=-9.1 lintel band), 162–167 (snow trees). All 24
mat-24 snow patches, 30 rubble chips, brazier (.65×), 3 arches/crowns/caps,
both original banner cloths, ground relief, and all 32 colliders are
bit-identical.

**Snow-tree geometry**:
- Environment trees 0/1/2: bark 1474/1450/1458 tris (vol +0.4285/+0.4671/+0.5081),
  snow 2976/2832/2918 tris (vol +6.8682/+7.1991/+9.2727), total
  **4450 / 4282 / 4376 tris** (≤6000); 0 open edges, 0 bad winding, 0 bad
  normals, 0 degenerate faces, 0 out-of-range UVs, 0 non-finite.
- 80-seed stress (h 2.2–5.4 m): **3722..5568 tris** (≤6000), **0 failures**,
  min volumes +0.0842 (bark) / +1.3352 (snow), double-build PASS, caller Rng
  advances exactly 1 draw.

**Compile checks** (both OK):
- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/environment.cpp -o /tmp/opencode/w19_env.o` (only 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).
- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/render/geometry.cpp -o /tmp/opencode/w19_geo.o` (0 warnings).

Harnesses: `/tmp/opencode/w19_{harness,verify,tree,coverage,logs,probe,probe2}`.
