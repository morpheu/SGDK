# Findings

Problems observed while building the test suite that are not fixed. Each one
needs a test that reproduces it before any change.

## IMAGE palettes have 64 entries and can overwrite other palettes

Observed at revision `325abeb7`, in Genesis Plus GX.

- `rescomp` gave an `IMAGE` resource made from a 16-colour indexed PNG a palette
  of 64 entries. The first 16 are the image colours and the rest repeat the last
  one.
- `VDP_drawImageEx` with `loadpal` and a base tile in `PAL1` loads all entries,
  starting at colour 16. Colour 0 of `PAL0`, the background, changed to the last
  image colour.
- Likely cause, not yet confirmed: the write of 80 colours passes the end of CRAM
  and wraps to the start.
- Workaround: pass `loadpal` as `FALSE` and load 16 colours with
  `PAL_setPalette`.
- `PALETTE` resources made from a 16-colour PNG also have 64 entries (observed
  with the `resources` fixture).
- Not checked: other PNG files, upstream issues and real hardware.

## Test builds use a flag that games do not get

The test builds pass `-fno-store-merging` to avoid word writes at odd addresses.
[makefile.gen](../makefile.gen) and [makelib.gen](../makelib.gen) do not. It is
not known whether SGDK code is affected without it, or how the flag changes sizes.

## The committed libraries do not contain the fork's changes

`lib/libmd.a` and `lib/libmd_debug.a` are tracked files built on Windows, last
updated upstream. They do not include the changes in
[differences.md](differences.md). Windows users of this fork have to rebuild the
library with `build_lib.bat`. The tests always build it from source.

## XGM_stopPlay does not always stop the music

Observed with the `soundxgm` fixture in Genesis Plus GX, on 2026-12-30.

- The tune is `tests/fixtures/sounddata/tone.vgm`: one PSG note, then 60 frames
  without commands, looping. It starts at frame 60.
- After `XGM_stopPlay` at frame 180 the note keeps playing. The driver no longer
  consumes commands: the play command of the stop sequence stays pending, the
  number of pending frames grows every VBlank and the driver's read address stays
  inside `stop_xgm`.
- With the stop at frame 181, `XGM_isPlaying` is false and the note also keeps
  playing. With the stop at frame 195 the note stops.
- A real song (`sample/snd/sound-test/res/sor2.xgm`) stopped at all three frames.
- The SDK built from upstream `d63c5bd2` also keeps playing with the stop at
  frame 180. SGDK 2.11 stops, about one second later.
- Not known: the cause, whether songs used by games are affected, and what real
  hardware does.
- To reproduce: add a last audio window with `"silent": true` to the `soundxgm`
  case in `tests/cases/emulator.json`.
