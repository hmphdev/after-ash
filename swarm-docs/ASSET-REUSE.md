# Reusable character / asset bases

Author direction: **reuse good free open-source / CC assets instead of hand-sculpting everything**,
and use Blender only in GitHub CI (never locally). Scope: important hero assets (characters, key
hero props); redundant rocks/grass/trees stay procedural C++.

## Anime female base (CC BY 4.0) — portable from `/root/ashfall-native`

Source: **"Genshin Style Anime Female Base Mesh For Blender"** by **David Onizaki**
([@donizaki](https://sketchfab.com/3d-models/genshin-style-anime-female-base-mesh-for-blender-c2d6727e8c9742feb9a4a3bccac6e0e0)),
licensed **CC BY 4.0** (not CC0 — attribution is mandatory). Attribution record:
`/root/ashfall-native/tools/assets/onizaki/ATTRIBUTION.md` and `FIELDS.md`.

| File | Content |
|---|---|
| `/root/ashfall-native/tools/assets/onizaki/base.npz` | 10,680 tris / 6,421 split verts; `p[V,3]`, `n[V,3]`, `uv[V,2]`, `i[T,3]`, `material[T]`, `material_name`, `material_texture`, 28 shape keys, vertex groups. Right-handed **+Y up, +Z forward**, sole at y=0, height 1.9347 m. |
| `.../Character_Face.png`, `.../Character_Body.png` | Painted anime eyes/lashes/brows/lips + body skin UV textures, byte-for-byte from the source ZIP. |
| `/root/ashfall-native/tools/assets/wardrobe/mara.npz` | 43 parts fitted to that base: hair crown/bangs/locks/temples/pony, scarf wrap/tails/knot, girdle/clasp. Part arrays `(V,9)` = pos3 + normal3 + uv2 + matching `_i` triangles. |
| `.../mara_rider.npz`, `.../mara_stage.npz` | 81 / 114 parts: boots, straps, belts, gloves, garments fitted to the same base. |

Coordinate conversion for After Ash: **flip Z** (`+Z forward → −Z forward`, reverse triangle winding)
and scale uniformly `~0.8975` to height ~1.735 m; sole stays y=0.

## Male base (deferred — female only for now)
`/root/ashfall-native/tools/assets/anime.py:1673` `SeedGenerator` uses **Seed-san**, a male anime
base under **VRM Public License 1.0** (credit: *"Seed-san model by VirtualCast, Inc."*; modification
and redistribution allowed, no credit required). `RECIPES` `hobb`, `kai`, `tobin`, `corvin`, etc.
use `base="seed"`. Not cached locally (fetched at build time), so **do not use this round** —
author wants the female base first.

## CI studio repo
`https://github.com/hmphdev/after-ash-studio` (public, `hmphdev`), workflow
`.github/workflows/studio.yml` running `bpy==4.3.0` on `ubuntu-24.04`, exporting `heroine.glb`,
`heroine.blend`, manifest, and 4-view Cycles CPU previews. Attribution files copied into the repo.

## Do not use
- Any asset lore or captions from `refs/` (not canon).
- Unlicensed Sketchfab / pixiv / VRoid models without a clear free license + attribution ledger.
