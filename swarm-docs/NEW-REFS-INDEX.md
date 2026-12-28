# New Generated Refs (Nano Banana, Dec 28) — Index & Lookdev Findings

11 images generated from the prompts in `REF-PROMPTS.md`, all **768×432 landscape**, copied to
`swarm-docs/refs/p*.jpg` and `/sdcard/After-Ash/p*.jpg`. Source PNGs remain in `/sdcard/Download/`.

**Important:** every generated image has a small white 4-point sparkle at the bottom-right —
inherited from `ref1.jpg`. It is a **UI/watermark artifact, not scene content**; ignore it.

| File | Prompt | What it teaches our renderer |
|---|---|---|
| `p1_arch_depth.jpg` | P1 | **Three receding arch layers** with chipped ashlar voussoirs, broken pier stubs, fallen voussoir columns, luminous blue-grey fog between planes, snow dusting on cracked flagstones. Arches are huge and irregular, never a flat brick wall. |
| `p2_fire_banners.jpg` | P2 | Small open iron basket brazier with flames above rim, **long sharp radial shadow fan** from ~8 X-crossed sharpened logs, **3 tall cream tattered banners on poles behind the timber**, arches + blue mist far behind, dry grass + snow in flagstone crevices. |
| `p3_heroine.jpg` | P3 | Full-body heroine: near-black charcoal tailored coat, trim lapels, double belt + pouches, split coat tails, thigh-high strapped boots, crimson forked scarf, dark wind-swept hair, **readable pale face + eyes**, thin dark iron sword, cool moonlit slate ground with a faint warm rim from off-frame right. |
| `p4_ground.jpg` | P4 | Cracked irregular flagstones with **snow caught in crevices**, fine dark pebbles, dry grass tufts, carved stone block, splintered timber, cool blue moonlight + warm amber edge glow from off-frame right. |
| `p5_precipice.jpg` | P5 | Narrow **diagonal snow ledge** lower-left→upper-right, huge dark abyss below, massive faceted teal ice cliff with icicle teeth directly under the ledge, steep rocky snow slope upper-right, two tiny figures + warm lamp cone. |
| `p6_lamp_burst.jpg` | P6 | Broad warm cream headlamp cone from behind a cloaked figure, **snow particles inside the cone lit warm cream**, cold snow outside, teal ice ledge rim, dark navy sky with dense snow. |
| `p7_ice_cliff.jpg` | P7 | **Broad planar faceted teal-blue ice** with internal crack lines and long icicle teeth along the snow lip; dark navy void beneath. Our thin jagged ribbon is far too small/spiky. |
| `p8_road.jpg` | P8 | Snow-dusted flagstone road leaving an arched ruin with a small brazier, low broken stone walls, bent banner pole, lone figure walking away toward distant gate towers in mist. Traversal composition, not a bounded stage. |
| `p9_quiet_camp.jpg` | P9 | Three bundled people around a tiny fire with **no urgent task** (warming hands, arms folded, mending), tattered banners, stacked timber, crates, ruined arches and blue-grey snow. Mundane leisure reference. |
| `p10_overlook.jpg` | P10 | Vast snowy valley of layered ruined terraces, ridge lines and ice/water far below, receding into mist, one tiny warm fire point for scale; world continues past every frame edge. |
| `p11_swatches.jpg` | P11 | Six-panel material sheet: chipped ashlar / luminous arch mist / brazier + radial shadows / faceted teal ice / charcoal coat + crimson scarf / snow surface with diagonal dashes. |

## What these change about our lookdev target
- **Ref1 is not the only courtyard angle.** `p1`, `p2`, `p4`, `p8` confirm the courtyard grammar is
  modular: receding arch layers, small iron brazier + X-crossed timber + 3 cream banners, cracked
  snow-dusted flagstones, roads leading out. Our single courtyard should hold up from all these angles.
- **The heroine in `p3` is a cleaner character reference than ref1** (larger, clearer face/eyes,
  coat tailoring, boots, sword). Numeric hero target: near-black charcoal dominant, cool moon rim
  on shaded side, warm fire edge only, readable pale face with dark eyes.
- **Ridge scale is much bigger than our v18.** `p5` + `p7` show a thick faceted ice mass under a
  narrow diagonal ledge, with a genuine abyss below — not a thin teal sawtooth ribbon on a wide
  white snowfield. `p6` confirms snow particles inside the warm beam must turn cream.
- **Stylization:** painterly illustrated comic with chipped stone, soft mist planes, and restrained
  grain. Ref2/ref3's heavy halftone/dither and dense chunky blizzard dashes remain targets for the
  blizzard shots; the courtyard refs are smoother and mistier.
- **No snow conifers in any of the 11 refs.** Snow trees in our courtyard remain an aesthetic
  addition, not a ref-match requirement.

## Exposure caution (important)
The generated refs are **noticeably brighter** than the real gameplay refs: `ref1` L mean 43.9,
p10 15.1, %<12 5.46; `p1`–`p11` L mean 59.7–92.1, p10 24.9–36.7, %<12 0.00–0.74
(see `NEW-REFS-NUMERIC.md`). They are cleaner **structure/detail/material** targets, not a
mandate to double the engine's exposure. Use `p1`–`p11` for arch layering, banners, timber,
heroine tailoring, ice faceting, and lamp behavior; keep `ref1`/`ref2`/`ref3` as the primary
**exposure and darkness** targets unless the author explicitly asks for the brighter painterly look.

## Round-19 impact
Round 19 (env/tree + world mist/coat) was dispatched before these arrived, but its goals align
directly with `p1`, `p2`, `p3`, and `p11`. Round 20 should use these 11 refs as the primary
detail targets — especially `p7` (ice cliff massing) and `p2` (radial shadow fan + banners).
