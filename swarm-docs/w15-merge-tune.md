# w15-merge-tune — Instagram ridge look calibration on merged w15 branches

Merges `e66580a` (w15-instagram-look) + `bfdbea1` (w15-ridge-geo) and calibrates
the lamp pool, blizzard density, snow/ice value balance against `ref2_game.jpg`.

## Desktop-only tuning (`native/src/game/world.cpp`, `renderer.cpp`)
- Hero spot: `intensity 3.4 -> 5.2`, `range 20 -> 8.0`, `cosInner .92 -> .995`,
  `cosOuter .80 -> .93`, `dir.y -.70 -> -.85` — tight bright pool centered just
  ahead of the lead figures rather than a narrow white streak up the whole wall.
- Mid-cone warm point (slot 3): `facing*4.5 + y2.2 -> facing*2.0 + y1.8`,
  `intensity .78 -> .90`, `range 24 -> 8` — warms the hero coat and builds the
  round billowing burst around the pair.
- Lamp haze: `size .60+d*.75 -> 1.10+d*.90`, `op .070*exp(-d/3.6) ->
  .055*exp(-d/2.8)`, throw `7.0 -> 5.0 m`, tint `{1,.73,.40}`.
- Ridge fog `{0.036,.042,.054} -> {0.025,.030,.040}`, exposure lamp bonus
  `+.08 -> +.02`, lamp-on moon/ambient dimming `*0.40/*0.58` kept; snow
  albedo `{0.90,.96,1.10} -> {0.78,.82,.90}`, ice albedo `{0.032,.205,.160}
  -> {0.028,.150,.122}`, ice sheen `{0.018,.115,.125} -> {0.014,.078,.090}`.
- Blizzard: desktop ridge `snowCount 6600 -> 22000`, `coneCount 420 -> 700`,
  `kStreakCap 1700 -> 7500`; sprites `sx (0.13+g*.12) -> (0.10+g*.10)`,
  `sy .048 -> .038`; outside-cone tint warm `{1.25,.82,.36}` -> cool
  `{0.88,.92,1.0}` with `streakOp 1.55`. Android particle counts/caps unchanged.

## Measured 576x720 ridge (t=2) vs ref2_game
| metric | ours | ref2_game |
|---|---|---|
| mean L | 0.190 | 0.211 |
| p10 / p50 / p90 / p99 | .061 / .135 / .422 / .859 | .068 / .147 / .462 / .858 |
| dark L<.12 | 46.2% | 44.3% |
| bright L>.70 / clip | 2.19% / 0.41% | 3.21% / 0.10% |
| warm R>1.15B & L>.35 | 8.5% | 7.0% |
| mean B/R | 1.314 | 1.244 |
| bright specks /100k px | ~250, len mean 4.9 px, 35-55 deg | 258, mean 3.7 px, 35-55 deg |
| figure height / feet UV | ~11.5% / (0.37,0.50) & (0.27,0.56) | 11.7% / (0.387,0.484) & (0.254,0.586) |

Verified: `make -j4`, 576x720 ridge shot + 768x432 court shot clean.
