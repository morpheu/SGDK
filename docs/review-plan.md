# Code review plan

Review the SDK one subsystem at a time, looking for defects and for structural
problems. The code is old and had no tests before this fork, so a finding
counts only when something shows it.

## What each stage looks for

- **Defects:** wrong results, limits and overflows, types of the wrong width or
  sign, state shared with interrupts, Z80 bus and DMA rules, documentation in
  `inc/` that does not match the code.
- **Structure:** duplicated code, global state that ties modules together, code
  linked into ROMs that do not use it, blocking waits, work repeated every frame,
  functions too large to test.

- **Speed:** costly code on a frame path or in a loop over much data.

## Rewriting C in assembly

Assembly is the last step, for a routine that a measurement shows to matter:

1. Measure the cost in scanlines, in a fixture, the benchmark or a game.
2. Read what the compiler generates. Better C often gets most of the gain: 16-bit
   types and multiplies, no hidden library calls, a different loop or data layout.
3. Then compare the assembly version with that, on the same inputs.
4. Keep it only with a test against the C behaviour and a gain that justifies the
   maintenance.

With LTO the compiler inlines C functions and drops unused paths. An assembly
routine is opaque to it, so a short function can become slower and larger.

## How a stage runs

1. Add the missing tests first, so the current behaviour is recorded.
2. Read the whole subsystem and list the findings, each with severity, evidence
   and compatibility impact.
3. Reproduce each defect with a test that fails. What cannot be reproduced goes
   to [findings.md](findings.md).
4. Fix one defect per commit. Run the regression, `compare` for sizes and the
   benchmark when the code is on a frame path.
5. Propose structural changes before making them. A change of public behaviour
   needs the maintainer's approval.
6. Record fixes in [differences.md](differences.md) and say which of them also
   apply upstream.

A stage is done when every file in it was read and every finding is fixed,
recorded or rejected with a reason.

## Stages

Lines include comments. Generated tables (`tab_*.c`) are left out.

| Stage | Subsystem | Main sources | Lines, about | Tests today | What limits verification |
| --- | --- | --- | --- | --- | --- |
| 0 | The fork's own changes | diff against upstream in `src/`, `inc/` | 300 | regression | nothing special |
| 1 | Base routines | `memory`, `string`, `maths`, `maths3D`, `tools`, `pool`, `object` | 6000 | `routines`, compression | 3D maths, pools and objects have little or none |
| 2 | DMA and VDP | `dma`, `vdp*`, `pal`, `vram` | 4800 | `dma`, `dmaboundary`, `text`, `font` | VBlank timing on hardware |
| 3 | System | `sys`, `task`, `timer`, `mapper`, `sram`, errors | 2300 | boot, exceptions | SRAM and mapper need cases; hardware differs |
| 4 | Controllers | `joy` | 1400 | `joy-*` | port protocols, only on real devices |
| 5 | Sound, 68000 side | `z80_ctrl`, `ym2612`, `psg`, `src/snd/*.c` | 3200 | `sound*` | stopping and timing of the drivers |
| 6 | Sprites and maps | `sprite_eng`, `map` | 4200 | `sprite`, `map*` | frame timing under load |
| 7 | Bitmap mode | `bmp`, `bmp_a.s` | 5000 | none | needs fixtures before anything else |
| 8 | Z80 drivers | `src/snd/**/*.s80` | 6300 | `sound*` | assembly, bus timing, hardware |

The order puts first what is cheap to test. A known problem can move a stage
forward: `XGM_stopPlay` in [findings.md](findings.md) belongs to stages 5 and 8.

Out of scope until asked: the resource tools (`tools/`, mostly Java), and
`sprite_eng_legacy`, which is only built with `LEGACY_SPRITE_ENGINE`.

## Hardware

Stages 2 to 8 change code whose behaviour an emulator does not fully show.
Changes there are reported as unverified on hardware until tested on a MiSTer or
a console.

## Results

### Stage 0: the fork's own changes

Read the whole diff of `src/`, `inc/`, `res/` and the build files against the
upstream base, with the code around each change.

| Finding | Severity | Result |
| --- | --- | --- |
| `VDP_loadDefaultFont(DMA_QUEUE)` lost the warning about the released buffer, built only with `LIB_LOG_LEVEL` at warning or above | low | fixed |
| `res/libres.h` no longer declares `font_default` and `sgdk_logo`; it is not on a game's include path | low | recorded in [differences.md](differences.md) |
| `JOY_reset` sets `portSupport` without `JOY_setSupport` | none | rejected: for a multitap or mouse the function only did that assignment |
| Light gun and trackball readers called through pointers | none | rejected: every path which selects those devices goes through `JOY_setSupport`, which sets the pointer first |

No defect was found in the DMA split, `getLog2`, `memcmp`, `strcmp`, `sprintf`,
the release error screen, the controller options or `YM2612_reset`. Nothing was
tested on hardware in this stage. The test programs in `tests/` were not reviewed.

### Stage 1: base routines

Read `memory`, `pool`, `object`, `string`, `maths`, `maths3D` and `tools`, C and
assembly. Not read: the lookup tables, `bmp`, and the unpackers in `tools_a.s`,
which the compression cases cover and which were not reviewed line by line.

| Finding | Severity | Result |
| --- | --- | --- |
| `MEM_allocAt` corrupts the heap when it splits a free block which is followed by a used one | high | fixed |
| `MEM_alloc`, `MEM_allocAt`: the size plus header overflows 16 bits | medium | fixed |
| `POOL_create`: the bank and stack sizes are truncated to 16 bits | medium | fixed |
| `MEM_allocAt` returns the address plus 2, not the address as documented | low | documentation fixed |
| `OBJ_create` documents an object initialized to 0, only `Object` fields are | low | documentation fixed |
| `MEM_getLargestFreeBlock` includes the block header | low | documented |
| `OBJ_updateAll` updates an object twice when a callback releases another one | low | documented |
| Releases with and without `maintainCoherency` mixed in one pool corrupt the stack used to iterate | low | rejected: the option is chosen per pool |
| `sprintf` padding, precision and unfinished specifier | medium | fixed |
| `M3D_combine*` leaves the result to be rebuilt over the combination | medium | fixed |
| `qsort_*` recursion can overflow the stack | medium | fixed |
| Resource allocations truncate sizes over 64 KB | medium | fixed |
| `setRandomSeed` has 8 seeds which break `random` | medium | fixed |
| `F16_cos`, `F32_cos` wrong above 421 degrees | low | fixed |
| `strnlen` reads past `maxlen` | low | fixed |
| `F16_atan`, `F16_atan2` are off by up to 6.4 degrees | medium | recorded in [findings.md](findings.md) |
| Other limits of numbers near the ends of their types | low | recorded in [findings.md](findings.md) |

### Stage 2: DMA, VDP, palettes and VRAM

Read `dma`, `vdp`, `vdp_bg`, `vdp_spr`, `vdp_tile`, `pal` and `vram`, C and
assembly. Not read: `tab_cnv`, and the VInt code which calls these functions.

| Finding | Severity | Result |
| --- | --- | --- |
| A DMA of 0 words transfers 0x10000 words | high | fixed |
| `VDP_allocateSprites(0)` corrupts memory | medium | fixed |
| With ignore over capacity, a first transfer over the limit is done anyway | medium | fixed |
| Tilemap DMA without temporary buffer space writes wrong cells | medium | fixed |
| Fades of more than 128 frames can miss the destination colors | medium | fixed |
| `VDP_refreshHighestAllocatedSpriteIndex` returns a wrong index | medium | fixed |
| `VRAM_getLargestFreeBlock` does not add adjacent free blocks | low | fixed |
| `DMA_doVRamFill` is not exact for an odd destination or length | low | documented |
| Window address of 32x32 planes, limits of the queue and of rectangles | low | recorded in [findings.md](findings.md) |

The 21 cases of `test-mister`, `video` among them, passed on a MiSTer
(MegaDrive_20260603 core). Nothing was tested on a console, and no VBlank timing
of the changed paths was measured on hardware.

### Stage 3: system

Read `sys`, `task`, `timer`, `mapper`, `sram`, `boot/sega.s` and the release and
legacy parts of `error_a.s`. Not read: the debugger blob of `error_a.s`,
`rom_header`, `kdebug.s` and the arithmetic routines at the end of `sega.s`.

| Finding | Severity | Result |
| --- | --- | --- |
| `SYS_isChecksumOk` accepts a corrupted ROM smaller than 512 KB | medium | fixed |
| `TSK_superPend` for ever ends after 65535 frames | medium | fixed |
| `TSK_superPend` without a user task returns an undefined value | low | fixed |
| The word and long SRAM functions ignore `SRAM_BASE` | low | fixed |
| A user task cannot change the interrupt mask | low | documented |
| Lost posts, a race on the VBlank task list, CPU load and tick limits | low | recorded in [findings.md](findings.md) |

The 23 cases of `test-mister` passed on a MiSTer (MegaDrive_20260603 core).
Nothing was tested on a console.

### Stage 4: controllers

Read `joy.c` and `joy.h`.

| Finding | Severity | Result |
| --- | --- | --- |
| Changing from a light gun to a pad support leaves the gun on | medium | fixed |
| `JOY_reset` leaves an enabled light gun on | low | fixed |
| Block of `JOY_reset` which never runs | none | removed |
| Team Player mouse, stale states, 4-Way Play detection | low | recorded in [findings.md](findings.md) |

The protocols of the adapters, the mouse, the guns and the trackball were only
run in the emulator.

The cases of `test-mister`, which have no controller input, passed on a MiSTer
(MegaDrive_20260603 core).

### Stage 5: sound, 68000 side

Read `z80_ctrl`, `ym2612`, `psg` and `src/snd/*.c`. Not read: the volume tables,
and the drivers, which are stage 8.

| Finding | Severity | Result |
| --- | --- | --- |
| XGM2 fades end at full volume or overflow | medium | fixed |
| `XGM2_isProcessingFade` always returns TRUE | medium | fixed |
| PCM driver functions release a bus held by the caller | low | fixed |
| `PSG_setFrequency` wraps under 110 Hz | low | fixed |
| `Z80_getVIntCallback` does not return NULL as documented | low | documentation fixed |
| Fades and new songs, races, XGM load | low | recorded in [findings.md](findings.md) |

The `XGM_stopPlay` problem of [findings.md](findings.md) is left to stage 8.

The cases of `test-mister`, `soundapi` among them, passed on a MiSTer
(MegaDrive_20260603 core). The PSG tone was only measured in the emulator.

### Stage 6: sprites and maps

Read `sprite_eng.c`, `sprite_eng.h`, `map.c` and `map.h`. Not read:
`sprite_eng_legacy`.

| Finding | Severity | Result |
| --- | --- | --- |
| `MAP_scrollTo` overflows its buffer and corrupts a plane 32 tiles wide | high | fixed |
| Failed `SPR_setDefinition` leaves released tiles in use | high | fixed |
| Failed `SPR_setVRAMTileIndex` leads to the release of other tiles | high | fixed |
| `SPR_FLAG_DISABLE_ANIMATION_LOOP` ignored when the sprite is added | medium | fixed |
| `SPR_update` writes after the sprite table in VRAM | low | fixed |
| Tile upload dropped when it cannot be queued | low | fixed |
| `MAP_scrollTo` copies from address 0 when the buffer is full | low | fixed |
| `SPR_setAutoAnimation` before the first update reads a null frame | none | rejected: the byte read, at address 1, is 0 |
| Sprite limit, tall sprites, callbacks, maps of other sizes | low | recorded in [findings.md](findings.md) |

The `sprites` and `large scroll` scenes of the benchmark did not change. The
frame time under load was not measured apart from them.

### Stage 7: bitmap mode

Read `bmp.c`, `bmp.h` and the pixel, line and culling routines of `bmp_a.s`. The
unrolled fill code of `BMP_drawPolygon` was not read line by line: it is checked by
drawing 120 polygons and testing their outline and inside.

| Finding | Severity | Result |
| --- | --- | --- |
| `BMP_setPixels*` with 0 entries writes 65536 times, anywhere for the fast ones | high | fixed |
| `BMP_getPixel` returns the neighbour pixel | medium | fixed |
| Scaling to a size of 0 ends in a division by zero | low | fixed |
| `BMP_clipLine` may not end for some lines | none | rejected: none of 2 million simulated lines |
| `BMP_drawLine`, `BMP_drawPolygon` | none | no difference found |
| Flip race, scaled images out of the screen, allocation, blit in the interrupt | low | recorded in [findings.md](findings.md) |

### Stage 8: Z80 drivers

The review covered what the 68000 and the drivers share: commands, parameters and
start and stop of each driver, and the XGM frame preparation. The cycle counted
mixing loops and most XGM2 command handlers were not read line by line. The
drivers were traced in Genesis Plus GX; audio on real hardware was not measured.

| Finding | Severity | Result |
| --- | --- | --- |
| XGM stop or play near the loop point runs data as code | high | fixed |
| PCM, DPCM2 and PCM4 `stopPlay` ignored right after `startPlay` | medium | fixed |
| `stopPlay` of the PCM drivers can lose its write | low | recorded in [findings.md](findings.md) |
| `XGM2_pause` right after `XGM2_play` | low | recorded in [findings.md](findings.md) |
