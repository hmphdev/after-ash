# Why Ref1/Ref2/Ref3 Look Good — Detail Breakdown (coordinator visual analysis)

Read this before round-15 implementation. Numbers alone got us from r1 to v13 (light levels,
warm pool, cyan ice), but the frames still read as "clean low-poly CG diorama" rather than
the refs' illustrated, atmospheric look. Every item below is a *craft* reason, not a color metric.

## Ref1 — courtyard (768x432 landscape)

1. **Heroine silhouette and tailoring** (`d_ref1_hero.png`)
   - Layered wind-swept hair with individual tapered locks, readable face (eyes/brow/nose/mouth)
     warm-lit from the fire, forked red scarf with TWO streaming tails flying LEFT.
   - Tailored dark charcoal coat: lapels, buckled double belt, pouches, split skirt, gloves,
     thigh-high boots with straps, slender dark iron sword held at an angle.
   - Contrapposto stance (weight on one leg, slight hip/shoulder twist), NOT symmetric T-pose.
   - Every edge is tapered or draped; there are no 90-degree box slabs.
2. **Fire is a real light source with dramatic shadow fan** (`d_ref1_fire.png`)
   - Small open iron basket (~0.55m) with visible glowing logs/embers, flames bursting ABOVE rim,
     surrounded by ~8 sharpened logs crossed into an X-braced timber pile leaning over it.
   - Crucially: **long sharp radial shadows** from the brazier ribs and crossed timbers fan out
     across the ground. That radial shadow fan is what sells the light physically.
   - 3 tattered banners on poles with stained folds/frayed hems are visible behind the timber.
3. **Atmospheric depth planes** (`d_ref1_arches.png`)
   - At least 3 readable planes: dark foreground rubble, warm midground fire/timber, luminous
     blue-grey mist visible THROUGH the arch openings, darker far ruins beyond.
   - Arches are massive, receding, chipped ashlar voussoirs with mortar and broken corners —
     not a flat front-facing brick wall with a grey box in the opening.
4. **Ground craft**: cracked flagstones, dry grass tufts, fine dark pebbles, snow dusting in
   crevices; cool blue-grey in shadow, tight amber pool near fire (NOT a wide smooth amber wash).
5. **Composition/scale**: ONE heroine ~47.5% frame height right-of-center; small fire left-of-center;
   huge arches across upper half; dark negative space upper-left with text. NO companion, NO rope.

## Ref2 / Ref3 — ridge (portrait reel captures)

1. **The headlamp burst IS the subject** (`d_ref2_beam.png`)
   - Big broad warm-white bloom ~30% of frame width with soft dithered/halftone falloff,
     illuminating the snow directly in front of the lead figure.
   - Snow particles INSIDE the cone light up warm cream; outside the cone they stay cold white.
     Our cone is a small cold ellipse and particles do not respond to the beam.
2. **Blizzard density and morphology**
   - Hundreds of chunky 2-4px diagonal dashes at ~40-47deg, varying length/brightness,
     plus a fine dithered stipple field across the dark sky.
   - Our ~30 thin 1px laser scratches at 25deg on flat black kill the storm feeling.
3. **Massing / precipice**
   - Narrow diagonal snow ledge separates a huge dark navy abyss (lower-left/lower ~40%) from
     a steep textured upper-right slope; faceted teal ice cliff with jagged icicle teeth
     hangs directly beneath the ledge. The viewer feels the drop.
   - Our snow fills most of the lower frame with a thin teal ribbon — no sense of precipice.
4. **Deliberate stylization**: halftone/dither grain and slightly pixelated edges unify snow,
   beam, ice, and sky into a cohesive illustrated style. Our smooth gradients and clean facets
   are the main remaining "CG tell".
5. **Rope/direction**: Ref2 has a thin dark slack rope between two figures ~2m apart walking
   along the crest; Ref3 has no rope and they are far apart. Rope belongs ONLY on the ridge.

## Why ours improved a lot yet still isn't there
- v13 fixed exposure, warm pool %, cyan ice, and shadow crush — good lighting foundation.
- Still missing: tapered/cloth-draped silhouettes, radial fire shadow fan, warm beam-particle
  interaction, fog depth planes, halftone/stipple grain, precipice massing, and landscape framing.

## Round-15 concrete actions implied
- main.cpp / world.hpp: 768x432 landscape default + script W/H args (dispatched).
- camera patch for 768x432 to match Ref1 hero ~47.5% / fire (.47,.72) / both arches (dispatched).
- Courtyard: remove companion+rope; brazier x0.55; crossed X-braced timber pile around fire
  WITH shadow casting + tight point light for radial shadow fan; 3 visible in-frame banners;
  ragged arch lintel + broken piers + blue-grey mist; cracked flagstones + dry grass tufts.
- Ridge: narrow diagonal ledge + big abyss + faceted teal cliff with icicle teeth; broad warm
  lamp burst with particle-in-cone warm lighting; chunky 45deg dashes + dithered stipple sky.
- Figures: tapered hair locks, eyes/brow, forked left scarf, tailored coat/pouches/boots,
  dark iron blade, contrapposto stance.
- Renderer: subtle ordered-dither/halftone grain weighted to dark sky + beam falloff, to kill
  the smooth-CG look (preserve cyan ice and no blown highlights).
