# w12-ridge — teal ice cliff + jagged crest lip (v12)

Worktree `/tmp/opencode/wt/w12-ridge`, branch `w12-ridge`.
Files changed (ONLY these two):
- `native/src/scene/ridge.hpp` — v12 contract comment (`78-96`, `104`, `108-116`).
- `native/src/scene/ridge.cpp` — `53-56` (unsigned `latticeHash`), `168-279`
  (v12 deterministic edge/shard helpers), `402-405` (cornice perturbation),
  `592-697` (new mat-23 item 11). Everything else byte-identical to v11.

## Old → new table (v11 baseline → v12)

| Quantity | v11 | v12 |
|---|---|---|
| DrawItem count | 11 | 12 |
| Material order | `4 4 23 23 3 3 3 3 3 2 2` | `4 4 23 23 3 3 3 3 3 2 2 23` |
| Slope / strip / slabs / rocks / spires meshes | baseline | byte-identical (items 0, 2..10) |
| Cornice lip | flat shelf `crestH+.045`, `s[-.20,.55]` | same band + s-sine roughness 0.06 m (spec 0.04–0.08) + along-t outer-lip undulation 0.25 m peak (spec 0.12–0.28) + squared-sine scalloped droop 0.16 m (spec 0.12–0.25); tapered to 0 at `s=-.20` |
| Cornice min tri Ny | 0.99619 (576 tris) | 0.60248 (576 tris, bad=0) |
| Cornice / strip min Y separation in overlap | +0.2845 m | +0.1654 m (still > 0.15 m) |
| Ice teeth along lip | none | 16 faceted shards (spec 12–18), `s .20-.64`, h `.35-1.10`, w `.18-.45`, lean `.12-.30` rad downslope (+s) |
| Overhang lip chunks | none | 4 small irregular faceted chunks (spec 3–5) |
| Near-crest fractured ice shelf | none (strip only, 68 px visible) | 57x9 flat upward-facing faceted shelf (Ny>=0.64984, 896 tris, bad=0), `s [.25,1.30]` with tapered outer wing to `s=1.95` for `t<=.35`, `t [.05,.95]`, lift `.68→.60` in cornice overlap and `.60→.25` outward |
| Shelf / cornice min Y separation | — | +0.3764 m (> 0.15 m) |
| Shelf / strip min Y separation | — | +0.8460 m (> 0.15 m) |
| `latticeHash` | signed `int` multiply (UB for ix>=6) | unsigned `uint32_t` multiply (bit-identical mod 2^32; fixes GCC -O2 loop-bound elision UB in `hash01`) |
| Colliders / firePos / seating | 5 / `{0,0,0}` / hero 1.878702, comp 1.738088, origin 1.818948 | unchanged (exact to 1e-6) |
| Visible mat23 at t=2 (360x720 depth raster) | 9814 px (3.79%) | **28432 px (10.97%)**, BR 13340 px (**20.59% of BR**) |
| Visible mat23 after walk `-0.874 -0.486 3` | 8242 px (3.18%) | **21317 px (8.22%)**, BR 13509 px (**20.85% of BR**) |
| bg/navy at t=2 / after walk | 34.13% / 39.37% | 32.13% / 36.66% |

Item 11 breakdown at t=2: strip 68 px (0.03%), slabs 8035 px (3.10%),
new item 11 = 21289 px (8.21%, BR 10928 px = 16.86% of BR).
After walk: strip 36 px (0.01%), slabs 6228 px (2.40%),
new item 11 = 15087 px (5.82%, BR 10687 px = 16.49% of BR).
New item vertex envelope: `s[0.088,1.950]`, `t[0.050,0.950]`;
all teeth/chunk/shelf geometry has `s >= 0.088`, behind hero (`s=-0.169`)
and companion (`s=-0.281`) in depth, so it cannot occlude either figure.
Slabs keep `s[0.020,2.991]`, `t[0.137,0.884]` (min vertex `s >= 0`).

## Projection / visible-ice numbers (no-GL depth raster, 360x720)

Camera replicated from `World::init`: az .62, el .64, dist 12.8, fovY 47 deg,
RH lookAt; mat23 doubleSide (no backface cull), depth-tested draw order 0..11.

- t=2.0167: eye `(6.661,10.406,8.509)`, target `(0.6664,2.7244,0.1121)`,
  `item 11` NDC x[-1.019,+2.362] y[-1.107,+0.569], 3070/3648 verts in frame.
  mat23 quadrants TL 12039 / TR 2525 / BL 528 / BR 13340 (20.59% BR).
- after walk (t=5.0167): eye `(0.446,9.989,5.534)`,
  target `(-5.5811,2.2656,-2.9093)`, `item 11` NDC x[-0.410,+13.380]
  y[-7.019,+0.264], 1453/3648 verts in frame.
  mat23 quadrants TL 2822 / TR 4981 / BL 5 / BR 13509 (20.85% BR).

Strict-cyan check (shader-approximated, locked world constants: moon
`(0.42,0.72,0.28)` × `(0.32,0.42,0.58)` × 1.2, ambient 0.66, fog 0.048,
exposure 1.38, ACES+sRGB; predicate `G>1.25R && B>1.4R && G>0.85B`):
- current mat23 (`albedo {0.050,0.190,0.290}`, sheen `{0.018,0.085,0.125}`):
  **0.00%** strict teal at both views — the material's G/B ≈ 0.65–0.68
  yields blue-dominant sRGB (B/G ≈ 1.3) so `G > 0.85B` fails on every ice
  pixel. Geometry already puts >20% of the BR quadrant in visible mat23
  upward-facing facets (min Ny 0.65), which is the necessary base for the
  strict-cyan look; mat23 color must be shifted toward green-cyan
  (e.g. albedo G ≈ 0.29–0.32 with B ≈ 0.29, sheen G ≈ 0.14 with B ≈ 0.125)
  to convert that area into strict cyan. A cyan-shift capacity test
  (`albedo {0.050,0.255,0.290}`, sheen `{0.018,0.112,0.125}`) gives
  3793 px (1.46%) / 4038 px (1.56%) strict teal; a stronger G shift is
  needed to approach ref2/ref3's 8.43%/10.66% BR strict-cyan share.

## Contract changes other agents must know

- `buildRidge` returns **12 items**, mat order
  `4 4 23 23 3 3 3 3 3 2 2 23`; item 11 is an additional mat-23 ice
  DrawItem appended AFTER the two spires (items 9, 10 unchanged).
  Items 0, 2..10 are byte-identical to v11; item 1 (cornice) gained
  edge undulation only.
- `ridgeSurfaceHeightAt` / `ridgeCrestHeightAt` unchanged. No new colliders.
- Zero Rng draws added; new geometry uses deterministic `latticeHash`
  sines/hashes. Determinism PASS (exact mesh-pos equality on seed rebuild).
- `latticeHash` now casts `ix`/`iz` to `uint32_t` before multiplying —
  required to avoid signed-overflow UB (GCC -O2 removed loop bounds in
  `hash01`); same bit pattern on two's complement.

## Compile / harness verification

- `g++ -std=c++17 -O2 -I src -c src/scene/ridge.cpp -o /tmp/opencode/w12_ridge.o`
  — rc 0, **0 warnings** (only pre-existing `core/image.hpp` misleading-
  indentation warnings are suppressed via stderr grep; compile itself clean).
- No-GL harness `/tmp/opencode/w12_ridge_harness.cpp` →
  `/tmp/opencode/w12_ridge_harness`: items=12, colliders=5,
  firePos=(0,0,0), seating hero=1.878702 comp=1.738088 origin=1.818948,
  triNy bad=0 for slope/cornice/strip/shelf, separations > 0.15 m,
  determinism PASS.
- v11→v12 invariance harness: items 0, 2..10 mesh positions and all 5
  colliders byte-identical; only item 1 changed and item 11 added.

## Risks / deferred

- **Strict-cyan color is material-side**: with current mat23 constants our
  shader-approximated strict teal is 0.00%. World+assets agents' ice PBR
  texture/lighting must raise G relative to B and reduce blue fog influence
  for the strict predicate to reach ref2/ref3 levels. Geometry provides
  10.97% / 8.22% visible mat23 full-frame and 20.59% / 20.85% of BR.
- Shelf outer wing reaches `s=1.95` near `t<=0.35` (spec asked `s [.25,1.3]`);
  this tapered wing is what brings after-walk visible ice above 8% while
  keeping t=2 below 12%. It is an overhanging ice ledge ~5 m above the
  deep wall surface; without the procedural crack/strata ice texture the
  flat facets could read as a uniform cyan plank. Once mat23 gets its
  PBR texture, facets have per-triangle normals so sheen varies.
- Cornice droop lowers the cornice/strip min separation from 0.2845 m to
  0.1654 m (still above the 0.15 m z-fight threshold); if a future change
  increases droop beyond 0.16 m, re-check that separation.
