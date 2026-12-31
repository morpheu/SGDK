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

## Mega Space Manbow: comparison after the code review

Game commit `1ce95fa`, `test-manbow`, Genesis Plus GX, NTSC, 9 stages with and
without the visual options, 18 runs of 8700 VBlanks.

| | SGDK 2.11 | fork at `7d502c4d` | difference |
|---|---|---|---|
| unpadded ROM, bytes | 4094910 | 4070368 | -24542 |
| static RAM, bytes | 56567 | 56417 | -150 |
| packaged ROM, bytes | 4194304 | 4194304 | 0 |
| lost frames | 678 (0.43%) | 722 (0.46%) | +44 |
| longest stall in frames, without / with options | 5 / 6 | 5 / 6 | 0 |

Against upstream `d63c5bd2`, with the fork at `582579e2`: unpadded ROM 4071674
to 4070368 bytes (-1306), static RAM 56421 to 56417 (-4), lost frames 672 to
722. That game did not build with either SDK, because `font_default` was not
declared, so this run used a copy of the game which declares it. The fork
declares it since `7d502c4d`.

Stage 6 looked worse than with 2.11, 55 to 82 lost frames. Over 12 runs with
different ship movements, the same on both builds, fork minus 2.11 was -2.1 lost
frames (standard deviation 4.5) without the visual options and -1.2 (11.6) with
them, on counts of 18 to 51. So that difference is noise too. Stages 3 and 8
also lost more frames in the single run and were not followed up. Screens which
differ between 2.11 and the fork were not inspected.

## Mega Space Manbow: comparison of 2026-12-30

Game commit `be1520f`, fork at `36971bd9`, `test-manbow`, Genesis Plus GX.

| | upstream `d63c5bd2` | SGDK 2.11 | fork |
|---|---|---|---|
| unpadded ROM, bytes | 4045986 | 4106914 | 4076798 |
| static RAM, bytes | 56430 | 56584 | 56426 |
| lost frames, 18 runs of 8700 VBlanks | 689 | 674 | 736 |

**The ROM is 30812 bytes larger than with upstream, from alignment.** The game
aligns `z80snd_rom` to 32 KB. With upstream the data before it ends 330 bytes
under `0x300000`. With the fork the 768 bytes of `font_default_1bpp` are placed
just before it, the data crosses that address and the block moves to `0x308000`.
The sizes of the code and data symbols are 2000 bytes smaller with the fork. The
packaged ROM grows from 4063232 to 4194304 bytes. Any change of a few hundred
bytes, in the game or in the SDK, can move this boundary either way.

**The difference in lost frames is noise.** The totals are 0.47% against 0.44%
and 0.43%, and stage 2 looked worse: 22 to 32 and 34 to 40 frames against
upstream. Followed up the same day on stage 2:

- While both runs have the same state (to about frame 980, and 1700 with the
  visual options), the average cost of each function differs by at most 0.02 line
  per frame between upstream and the fork. The fork is not slower there.
- One frame of difference in the work then changes the rest of the run.
- Over 12 runs with different ship movements, the same on both builds, fork minus
  upstream was -1.9 lost frames (standard deviation 5.1) without the visual
  options and -0.2 (10.9) with them, on counts of 20 to 66.

A difference of this size in one scripted run of the game says nothing about the
SDK. Delaying only the automatic fire by a few frames mostly gives the same run
again, so it does not show this spread.

## Base routines: observed in the stage 1 review, not changed

**`F16_atan2` is inaccurate near the diagonals.** A simulation in Python of the
integer arithmetic, not run on the target, gives an error of up to 6.4 degrees,
about 40 degrees for `atan(1)`. The series used converges slowly near 1 and its
coefficients lose precision in 6 bits. `F16_getAngle` returns exactly 45 on a
diagonal, so it jumps next to it. A better method (a table) changes results and
size, so it needs a decision.

The following come from reading the code and were not reproduced:

- `F16_tan(FIX16(90))` divides by zero, which stops the program.
- `F16_log2`, `F16_log10` and `F16_sqrt` of a negative value read before their
  table.
- `fix16ToStr`, `fix32ToStr` and the fast forms of the most negative value print a
  wrong number.
- `intToHex(0, str, 0)` writes an empty string, `uintToStr(0, str, 0)` writes `0`.
- `getApproximatedDistance` overflows for distances above about 17 million.
- `M3D_project_*` of a point very close to the camera plane overflows the scale.
- `qsort_*(data, 0, size - 1)` with a size of 0 sorts 65536 elements.
- The `KLog` functions and `kprintf` overflow their 256 byte buffer with long
  texts.

## DMA and VDP: observed in the stage 2 review, not changed

The following come from reading the code and were not reproduced:

- `VDP_setPlaneSize(32, 32, TRUE)` asks for the window at `0xC800`, which in the
  320 pixel mode is rounded to `0xC000`, the address of plane B. Moving it
  changes the VRAM layout of games, so it needs a decision.
- The size of the DMA queue is counted in 16 bits: above 64 KB in one frame the
  capacity limit is not seen.
- `DMA_setMaxQueueSize` and `DMA_initEx` do not check the allocation of the queue.
- `VDP_fillTileMapRect` and `VDP_fillTileMapRectInc` do not wrap or clip a
  rectangle which leaves the plane.
- A fade of more than 1792 frames keeps the source colors until its last step.

Observed in the emulator: `DMA_doVRamFill` with an odd destination or length does
not fill exactly the bytes asked. This is the VDP, and the documentation now says
so.

## System: observed in the stage 3 review, not changed

The following come from reading the code and were not reproduced:

- `SYS_disableInts` and the other functions which write the status register
  raise a privilege violation in a user task. `task.h` now says so.
- `TSK_superPost` before the supervisor task calls `TSK_superPend` is lost: the
  wait which follows overwrites it.
- `SYS_doVBlankProcess` writes back the list of tasks it read before the DMA: a
  fade started from an interrupt in between is forgotten.
- `SYS_getCPULoad` is wrong for 8 frames after more than 255 frames without
  `SYS_doVBlankProcess`, and above about 30 missed frames in 8.
- `getTick` and `getSubTick` wrap after about 15 hours.

## Controllers: observed in the stage 4 review, not changed

The following come from reading the code and were not reproduced:

- A mouse on a Team Player moves `JOY_readJoypadY` the opposite way of a mouse
  on the console port. Kept on purpose, as changing either one breaks games which
  work today; `joy.h` now says which way each one goes.
- A mouse on the console port reads -1 instead of -256 when the sign bit is set
  and the value is 0.
- A pad unplugged from a 4-Way Play, or an unplugged Team Player, keeps its last
  type and buttons.
- A Team Player slot with an unknown type copies the previous controller.
- The 4-Way Play needs the four direction bits to see a 6 button pad, `read6Btn`
  only two, so some pads can read as 3 buttons there.
- `JOY_setSupport(port, JOY_SUPPORT_OFF)` keeps the last buttons of the pad.
- Only one port can use a light gun at a time.
- `JOY_waitPress` with a controller number over 7 reads past the state array.

## Sound, 68000 side: observed in the stage 5 review, not changed

The following come from reading the code and were not reproduced:

- `XGM2_play`, `XGM2_playTrack` and `XGM2_stop` do not cancel a running fade: a
  new song started during `XGM2_fadeOutAndStop` is faded and then stopped.
- `XGM2_fadeOut`, `XGM2_fadeTo` and the other fades start from the volume set by
  `XGM2_setFMVolume`, not from the one a previous fade reached.
- The PCM, DPCM2 and PCM4 functions change the command byte of the driver without
  masking interrupts.
- `XGM_stopPlay`, `XGM_loadDriver` and the other XGM functions release a bus held
  by the caller on the call which loads the driver.
- `XGM_getCPULoad` can return a negative load, which spoils its upper half.

## Sprites and maps: observed in the stage 6 review, not changed

The following come from reading the code and were not reproduced:

- With `SPR_enableVDPSpriteChecking`, `SPR_addSpriteEx` and `SPR_setDefinition`
  refuse the last hardware sprite: 79 can be used in H40, not 80.
- The `AUTO_SLOW` visibility of a sprite taller than the screen takes it as
  visible below the screen too. Far enough below, the 9 bit position wraps.
- A frame change callback which changes the depth of a sprite, or adds one,
  changes the list while `SPR_update` goes through it.
- `SPR_isVisible(sprite, TRUE)` does not apply a new frame when the position did
  not change.
- A map whose size is not a power of 2 reads past `blockRowOffsets` when scrolled
  to its bottom edge.
- A column or row which `MAP_scrollTo` could not prepare is not drawn later.

## Bitmap mode: observed in the stage 7 review, not changed

The following come from reading the code and were not reproduced:

- `BMP_flip(TRUE)` tests for a running flip and then marks one as pending without
  masking interrupts. If the flip ends between the two, the pending mark stays
  and the next `BMP_flip` waits for ever.
- `BMP_drawBitmapScaled` does not clip: an image which does not fit in the bitmap
  is written after the buffer.
- `BMP_drawBitmapScaled` maps a FAR image by the size on screen, not the size of
  the image, so a large image can be read wrong with bank switching.
- `BMP_init` does not report a failed allocation, and calling it again without
  `BMP_end` loses the two buffers.
- The blit in the H interrupt moves the VDP address while the main code may be
  writing to the VDP, `BMP_drawText` for instance.
- `BMP_drawPolygon` with 1 or 2 points reads past them.

## Z80 drivers: observed in the stage 8 review, not changed

- `SND_PCM_stopPlay` writes the address and length which the driver is updating,
  so the write can be lost: the sample then plays to its end, while
  `SND_PCM_isPlaying` says it stopped. Reproduced in Genesis Plus GX with a probe
  not kept in the tests: 2 of 2000 stops of a looping sample at 32 kHz. DPCM2 and
  PCM4 have the same structure and were not probed. Writing again after the driver
  had time to run, or a stop command in the drivers, would avoid it.
- Not reproduced: `XGM2_pause` right after `XGM2_play`, before the driver read the
  command, is ignored when nothing was playing, and drops the new track when
  another was.
- The mixing loops of the drivers and most of the XGM2 command handlers were not
  reviewed line by line.
