# w12-geometry — gritty additive primitives

Worktree: `/tmp/opencode/wt/w12-geometry` (branch `w12-geometry`).
Files changed (pure additive; `git diff --stat` = 2 files, 329 insertions, 0 deletions):
- `native/src/render/geometry.hpp`: lines 30–43 (new declarations + comment).
- `native/src/render/geometry.cpp`: lines 356–543 (new anonymous-namespace convex chipping helpers), 545–677 (new primitive implementations). All pre-existing functions (lines 1–354, 679–716) are byte-identical to HEAD.

## New API signatures

```cpp
Mesh makeShatteredSlab(Rng& rng, float w, float h, float d, int segs);
Mesh makeShatteredSlab(float w, float h, float d, int segs, Rng& rng);   // convenience
Mesh makeTatteredBanner(Rng& rng, float w, float h);
Mesh makeTatteredBanner(float w, float h, Rng& rng);                     // convenience
Mesh makeShardRock(Rng& rng, float r, float flattenY=0.68f);
Mesh makeShardRock(float r, Rng& rng, float flattenY=0.68f);             // makeRock-order convenience
```

Both argument orders are provided so callers following either the mission spec (`Rng&` first) or the existing `makeRock(float r, Rng&, float)` style compile cleanly; the reversed overload simply delegates (identical output for the same draw order).

## Behavior / construction

- **Convex half-space chipping helpers** (`geometry.cpp:356–543`): Sutherland–Hodgman polygon clipper for CCW-outward face polygons, cap-ring reconstruction sorted CCW around the clip plane normal (`u x v == n`), support query, uniform random direction, `boxFaces`, `icoFaces`, and flat-shaded `emitPolyhedron` fan triangulation. All planes keep the origin strictly inside (`d > 0`), so results are convex, watertight, non-degenerate and CCW outward (positive signed volume).
- **`makeShatteredSlab`** (`545–585`): base `w x h x d` box cut by `clamp(segs,2,16)` random planes: one angled broad-face fracture plane (if `segs >= 5`), chipped corners/vertical edges (frac `0.58..0.88` of support), beveled rims with inconsistent slopes (`0.68..0.90`), extra arbitrary chips (`0.66..0.90`), plus a mostly flat underside (`y >= -0.5h * 0.92..1.0`). Crisp per-face flat normals, dominant-axis planar UVs clamped to `[0,1]`. Typical cost: 40–80 triangles (120–240 duplicated verts); sample `(1.4,.35,.8,8)` seed 1006 → 66 verts / 40 tris / volume 0.305 vs box 0.392 (~78% retained).
- **`makeTatteredBanner`** (`587–654`): centered XY cloth grid (8×10 quads = 99 verts / 160 tris) facing `+Z`, CCW front, UV `u` across width, `v` 0 bottom..1 top in `[0,1]`. Jagged hem from alternating shallow (`0.02..0.09h`) and deep (`0.11..0.27h`) tears with smooth decay `tatter * (1-v)^1.5` (no row inversion), tiny side nicks, and pinned-top wind wave `z = min(w,h)*0.085*(1-v)*(0.7 sin(...) + 0.3 sin(...))`. Smooth accumulated normals with `n.z > 0`; single-thickness open sheet suitable for double-sided materials.
- **`makeShardRock`** (`656–677`): safer alternative to modifying `makeRock`. Anisotropic icosahedron (`sx,sz ∈ 0.88..1.24`, `sy = flattenY * 0.86..1.06`) clipped by 4–7 random cleavage planes (`0.66..0.90` of support) plus flat underside `y >= -0.28r`; 48–80 triangles (lower than `makeRock`'s 80 tris / 240 verts) with substantially larger, sharper flat fracture facets than `makeRock`'s subdivided triangles. Direction-spherical UVs in `[0,1]` (no texture-density jump vs legacy 3×2 spherical scheme — note in risks).

## Constants old → new

No existing constants changed. New tuning constants: slab `segs` clamp `2..16`, chip fractions `0.58..0.90`, bottom plane `0.92..1.0`; banner `kCols=8`, `kRows=10`, `waveAmp = min(w,h)*0.085`, tear `0.02..0.27h`; shard rock cuts `rng.irange(4,7)`, cut fraction `0.66..0.90`, bottom `-0.28r`.

## Contract changes

**NONE.** `makeRock` was deliberately left untouched (mission's safer option) to avoid shifting the shared `Rng` stream consumed by `environment.cpp`/`ridge.cpp` and to preserve the `cap top ≈ +0.68*cr` assumption in `environment.cpp:183`. Other agents do **not** need to re-run env/ridge harnesses for this change.

- `makeRock(1.0f, Rng(12345))`: old verts 240 / 80 tris / hash `74d0081b802f259a` / signed volume `1.705909`; new verts 240 / 80 tris / hash `74d0081b802f259a` / signed volume `1.705909` (identical).
- Optional sharper drop-in `makeShardRock(1.0f, Rng(12345))`: verts 110 / 68 tris / hash `8c57faadca120758` / signed volume `0.980096`.

## Verification

- Compile-check: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -c src/render/geometry.cpp -o /tmp/opencode/w12_geometry.o` → clean, zero warnings.
- Harness: `/tmp/opencode/w12_geometry_harness.cpp` linked with `/tmp/opencode/w12_geometry.o` → **HARNESS PASS**. Checks: signed volume > 0 and outward face winding for all closed meshes; UV `[0,1]` for new meshes; finite pos/nrm/uv, unit normals, index bounds, non-degenerate triangles, vertex-vs-face normal agreement; determinism ×2 across 40 slab seeds/shapes (`segs 2..16`), 40 banner seeds/sizes, 60 shard-rock seeds/radii, plus legacy primitives and overload equivalence; `merged`/`transformed` composition.
- Additional software-rasterizer preview (`/tmp/opencode/w12_geometry_preview.png`, `w12_geometry_preview2.png`) visually confirms sharper shard-rock facets, chipped/beveled slab variants (ice tooth, rubble chunk, low slab), and tattered banner hem/wave.

## Risks / deferred

- New meshes are UV `[0,1]`-normalized per face rather than world-tiled (`kStoneWoodTile`/`kRockTile`), so texel density varies with object size; fine for small rubble/ice teeth/banners, but a very large slab will show coarser texture tiling. If world-scale tiling is wanted, change `emitPolyhedron` UVKind::Planar scaling.
- `makeShardRock` uses `[0,1]` spherical UVs while `makeRock` uses `(3,2)` scaling; mixing both in one scene gives slightly different rock-texture frequency. Callers can pass a `transformed(...)` scale or opt for `makeRock` unchanged.
- Convex clipping yields clean fracture facets but cannot produce concave undercuts/holes; for deeply eroded rock, a CSG/noise displacement pass would be needed later.
- Banner normals are static (no per-frame wind animation); callers that animate cloth vertices must recompute normals as `environment.cpp`'s game-loop ripple does.
