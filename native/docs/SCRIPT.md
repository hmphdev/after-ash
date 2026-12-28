# Scripted runs (stdin input stand-in)

Headless mode has no window, so movement is driven by text commands.
The same `ScriptState` those commands fill will later be fed by real
touch (joystick vector, lamp toggle, warm hold).

```
./afterash script [script.txt] [outdir]     # stdin if no file
./afterash shot out.png [t] [w] [h] [seed] # single frame after t seconds
```

Scene selection is by environment variable, not a new argument:
`AA_SCENE=ridge` selects the Deathzone ridge scene for both `shot`
and `script` modes (including `seed`-command rebuilds). Unset — or
any other value — keeps the default courtyard scene. Positional CLI
arguments are unchanged.

Commands (one per line, `#` comments; frozen v11 shot recipes and constants
live in `LOOKDEV-v11.md`; `walkrel` appears in `main.cpp`'s header comment
but is not implemented in the dispatcher):

| command | effect |
|---|---|
| `walk dx dz seconds` | move in world dir (dx,dz), magnitude scaled by length (≤1), for seconds |
| `wait seconds` | idle (fire/snow/gusts continue) |
| `lamp on\|off` | headlamp point light toggle |
| `warm 0..1` | hold-near-fire boost (fire light + glow up) |
| `snap name.png` | render current frame to outdir/name.png |
| `seed value` | rebuild world with new seed (resets sim time) |

Example:

```
wait 2
snap a.png
walk 0 1 2
snap b.png
lamp on
wait 0.5
snap c.png
```

Determinism: same seed + same script → identical PNGs (fixed 120 Hz
substeps, seeded RNG everywhere).
