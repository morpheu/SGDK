# Differences from upstream

Changes to the SDK since upstream `d63c5bd2`. Tests, documentation and CI are
not listed.

## Fixes to strings, maths, 3D transforms and tools

Found in the review of stage 1. All are also in upstream.

- `sprintf` wrote the sign before the padding spaces (`-  42`), cut numbers to
  the precision instead of using it as the minimum number of digits, and read
  past a format which ended inside a specifier. Code which relied on the old
  precision to truncate a number prints all its digits now.
- `strnlen` read one byte past `maxlen`.
- `F16_cos` and `F32_cos` were wrong above 421 degrees.
- `M3D_combineTransform`, `M3D_combineTranslationLeft` and `...Right` kept the
  result marked to be rebuilt, so its next use replaced the combination.
- `setRandomSeed` with 8 of the 65536 seeds left `random` on 0 or on a series of
  7 values. Those seeds now give the default series.
- The `qsort_*` functions could use more stack than there is, for example with
  600 values in reverse order.
- `allocateBitmap`, `allocateTileSet`, `allocateTileMap`, `allocateImage`,
  `allocateMap` and the `Ex` forms kept only the low 16 bits of a size over
  64 KB. They now return `NULL`.
- Size: 24 bytes in the fixtures which unpack resources.
- Tests: the `routines` emulator case. Not verified on hardware.

## Fixes to the memory allocator and object pools

Found in the review of stage 1 (see [review-plan.md](review-plan.md)). All three
are also in upstream.

- `MEM_allocAt` in the middle of a free block followed by a used one made the
  heap overlap the used block.
- `MEM_alloc` and `MEM_allocAt` with a size over 65532 returned a block of almost
  no bytes or corrupted the heap. They now return `NULL`.
- `POOL_create` with a bank or a stack over 64 KB kept only the low 16 bits of the
  size, then wrote past the block. It now returns `NULL`.
- Size: 4 to 8 bytes in the fixtures.
- Tests: the `routines` emulator case. Not verified on hardware.

## Routine fixes

Found by the `routines` fixture. They are also present upstream.

- `getLog2` returned 16 for every value from 131072 up.
- `strcmp` and `memcmp` could return the wrong sign when the first different
  bytes differ by 128 or more. The result is now limited to the range of `s8`.
- `sprintf` wrote nothing for `%%`.

## Strided DMA across a 128 KiB source boundary

`DMA_doDma` and `DMA_queueDma` split a transfer whose source crosses a 128 KiB
boundary. The destination of the second part advanced by the number of bytes
before the boundary. It now advances by the number of words before the boundary
times the VDP auto increment. The two only agree when the step is 2.

- Effect before: with a step of 128, the second part of a column was written 32
  bytes after the start, over another column.
- Compatibility: no API change. Results only differ for transfers that cross the
  boundary with a step other than 2.
- Size: the `minimal` fixture is 36 bytes smaller.
- Upstream: proposed in [PR #511](https://github.com/Stephane-D/SGDK/pull/511).
- Test: the `dmaboundary` emulator case. Verified in Genesis Plus GX only, not on
  hardware.
- Credit: symptom
  [reported by karu_gamo](https://note.com/karu_gamo/n/n1655188d4c09),
  reproduced and patched in the Mega Space Manbow project.

## Link on Linux distribution toolchains

`makefile.gen` now passes `-Wl,--build-id=none` outside Windows, through
`LINK_FLAGS` in `common.mk`, which can be overridden.

- Effect before: with the Ubuntu cross compiler the link failed, because the
  build id note overlaps the vector table.
- Compatibility: Windows builds are unchanged.
- Still needed on Ubuntu: pass `LIBGCC=<sgdk>/lib/libgcc.a`. The default
  `-lgcc` selects the distribution library, which is not built for the 68000.
- Test: the `plainlink` emulator case.
- Upstream: see [#509](https://github.com/Stephane-D/SGDK/pull/509) by
  levonn-dev, which proposes the same flag.

## Release builds no longer include the error screen

In release builds an exception now turns the whole screen red and stops the
program. Before, the MD Debugger showed the error type, registers and stack.

- Size: the `minimal` fixture goes from 30916 to 26744 bytes (-4172).
- Unchanged: debug builds, and release builds with `LEGACY_ERROR_HANDLER`, which
  keeps its own screen and callbacks.
- To get the screen back in release, set `RELEASE_ERROR_HANDLER` to 1 in
  `inc/config.h` and rebuild the library, or build it with
  `EXTRA_FLAGS=-DRELEASE_ERROR_HANDLER=1`.
- Lost by default: a screenshot from a player no longer says where it crashed.
  Function names were already unknown in release.
- Not done: the handler does not stop the sound driver, so music or a held note
  can continue.
- Tests: the `addresserror`, `illegal`, `zerodivide`, `fullscreenerror` and
  `debugerror` emulator cases. Not verified on hardware.

## The default font and the logo no longer bring unused code into the ROM

The default font was a compressed tileset, so every ROM linked both unpackers.
`VDP_loadDefaultFont` now expands a 1 bit per pixel copy, `src/font_default.c`.
`font_default` and `sgdk_logo` moved to their own resource files, so they are
only linked when something refers to them.

- Size: the `minimal` fixture goes from 26744 to 20312 bytes (-6432). A ROM that
  unpacks LZ4W data goes from 28996 to 27896 bytes (-1100).
- Boot: in the emulator, the first frame of the fixtures comes 2 frames earlier.
- Unchanged: the characters on screen, `font_default` and `sgdk_logo` for code
  that declares them.
- Changed: `res/libres.h` no longer declares them. A game which includes it by a
  relative path, such as `../res/libres.h`, needs to declare them or to include
  `liblogo.h` and `libfont.h` the same way. `res` is not on the include path of a
  game, with or without this change.
- Changed: editing `res/image/font_default.png` now also needs
  `python3 tests/runner/font.py`. A host test fails if they differ.
- Limit: the default font may only use colours 0 and 15. For a coloured font,
  load your own tileset with `VDP_loadFont`.
- Tests: the `font` emulator case draws all 96 characters and keeps the screen
  hash recorded before the change. Not verified on hardware.

## Light gun and trackball code is only linked when a game turns it on

Every ROM carried the light gun and trackball readers, although they only run
after `JOY_setSupport`. `JOY_update` now calls them through pointers that
`JOY_setSupport` sets, and the controller detection no longer goes through
`JOY_setSupport`.

- Size: the `minimal` fixture goes from 20312 to 17848 bytes (-2464).
- Unchanged: detection, and every support a game turns on.
- Limit: a ROM that calls `JOY_setSupport`, with any value, still links both
  readers, as before.
- Tests: the `joy-*` emulator cases. The trackball and Phaser cases only check
  the code path. Not verified on hardware.

## Controller support can be left out

Four options in `inc/config.h` remove the readers of optional devices. All are
on by default. 3 and 6 button pads are always supported.

| Option | Devices |
| --- | --- |
| `JOY_ENABLE_MULTITAP` | Team Player, EA 4-Way Play |
| `JOY_ENABLE_MOUSE` | Mega Mouse |
| `JOY_ENABLE_LIGHTGUN` | Menacer, Justifier, Phaser |
| `JOY_ENABLE_TRACKBALL` | Sports Pad trackball |

- Size with all four off: the `minimal` fixture goes from 17848 to 14256 bytes
  (-3592). A fixture that calls `JOY_setSupport` goes from 20764 to 14852 bytes
  (-5912).
- Default build: no size change.
- When off: `JOY_getPortType` still reports the device, but it is not read. Its
  controllers have type `JOY_TYPE_UNKNOWN` and no buttons. With EA 4-Way Play no
  controller is read at all. `JOY_setSupport` ignores a light gun or trackball
  request, so the port keeps the support it had.
- Rebuild the library after changing them.
- Tests: the `joy-off-*` emulator cases. Not verified on hardware.

## Smaller `YM2612_reset`

The about 200 register writes were unrolled into the function. They are now
lists, written by one routine.

- Size: the `minimal` fixture goes from 17848 to 17304 bytes (-544).
- Unchanged: the registers, values and order written. A host test checks them.
- Slower: a reset takes about 144 scanlines instead of 127, 1.1 ms more, in the
  emulator. It runs at boot and when a sound driver is loaded.
- Tests: `tests/runner/test_ym2612.py` and the `sound*` emulator cases. Not
  verified on hardware.

## Upgrading a project from SGDK 2.11

These changes come from upstream, between v2.11 and the base of this fork. They
were found by building an existing game.

- `Z80_getLoadedDriver` returns `s16` instead of `u16`. Code that compares it
  with `(u16) Z80_DRIVER_CUSTOM` is now always false. A custom sound driver is
  then treated as not loaded: it can fall silent or reload on every command.
  Comparing `(s16) Z80_getLoadedDriver()` with `(s16) Z80_DRIVER_CUSTOM` works
  on both versions. The compiler reports it with `-Wtype-limits`.
- The ROM header source is now `src/rom_header.c`, not `src/boot/rom_head.c`.
  Delete the generated `src/boot/` directory, after copying any changes made to
  `rom_head.c` into `src/rom_header.c`. Otherwise the old `sega.s` is assembled
  and the build fails on `out/rom_head.bin`.
- `genesis.h` no longer declared `font_default` and `sgdk_logo`, so code using
  them, or `font_lib` and `logo_lib`, did not build. This fork declares both
  again (the `compat` emulator case). Upstream still lacks them.
- `font_pal_default` is now the `u16` array `palette_grey`, not a `Palette`.
  Code reading `font_pal_default.data` has to use `font_pal_default` itself.

## DMA, VDP and VRAM fixes

All of them are also upstream. Found by the code review, stage 2.

- A transfer of 0 words did 0x10000 words and overwrote the whole VRAM.
  `VDP_drawTextEx` with an empty string and `DMA_QUEUE` was enough. `DMA_doDma`,
  `DMA_queueDma` and the functions built on them now transfer nothing.
- With `DMA_setIgnoreOverCapacity(TRUE)`, a transfer which alone was over the
  capacity returned FALSE and was done anyway. It is now left out. A game which
  queues one transfer larger than the capacity no longer sees it in VRAM.
- `VDP_setTileMapData{Row,Column}[Ex]` with `DMA` and a full temporary buffer
  wrote wrong cells and gave back space which was still in use. The CPU now does
  the copy. With `DMA_QUEUE` the check of the buffer is also built in release.
- A fade of more than 128 frames could end on colors other than its destination,
  and one of more than 1792 frames did not change them. The last step now writes
  the destination colors. The steps before it are unchanged. A game which uses
  fades needs 128 more bytes of RAM.
- `VDP_allocateSprites(0)` and `VDP_releaseSprites(index, 0)` corrupted memory.
- `VDP_refreshHighestAllocatedSpriteIndex` could return an index lower than an
  allocated sprite.
- `VRAM_getLargestFreeBlock` did not add free blocks next to each other, so
  `VRAM_alloc` could succeed with a larger size.

Size: these fixes add 64 to 76 bytes to every fixture, most of it in
`DMA_queueDmaFast`, and no static RAM to a game without fades.

Tests: the `video` emulator case. It also passed on a MiSTer
(MegaDrive_20260603 core), not on a console.

## System fixes

All of them are also upstream. Found by the code review, stage 3.

- `TSK_superPend(TSK_PEND_FOREVER)` ended after 65535 frames, about 18 minutes,
  and returned TRUE as a timeout. It now waits until the user task posts. A game
  with its own copy of `sega.s` needs the same change (`bcs.s` to `bmi.s` in
  `_VINT`).
- `TSK_superPend` without a user task returned an undefined value. It returns
  FALSE.
- `SYS_computeChecksum` read 512 KB for each 512 KB of ROM or part of it. In a
  smaller ROM it read mirrors, which cancel out, so `SYS_isChecksumOk` accepted a
  corrupted ROM. Only the ROM image is read now. A project which appends data to
  `rom.bin` before `sizebnd` writes the checksum would now get FALSE.
- The word and long SRAM functions used `0x200001` whatever `SRAM_BASE` says.

Tests: the `system` and `badchecksum` emulator cases. The `SRAM_BASE` change was
checked in the built code, no test builds with another base.
Size: 4 bytes more in every fixture.

## Controller fixes

Also upstream. Found by the code review, stage 4.

- `JOY_setSupport` from a light gun to another support left the gun hardware on:
  HV counter latch, external interrupt and port direction. A pad on the port then
  lost the buttons read with TH low. The gun is now turned off first.
- `JOY_reset` with a light gun on left the HV counter latch and the external
  interrupt on. It now turns the gun off.
- `JOY_reset` had a block which never ran.
- Size: 100 bytes less in every fixture.
- Tests: the `joyapi` emulator case, with a Phaser. The Menacer and Justifier
  paths share the code but are not tested. Not verified on hardware.

## Sound fixes, 68000 side

All of them are also upstream. Found by the code review, stage 5.

- `XGM2_isProcessingFade` always returned TRUE.
- XGM2 fades over 511 frames overflowed. A fade with an odd number of frames
  could end at the loudest level. The volumes are now computed in 32 bits and the
  target is set on the last frame.
- The PCM, DPCM2 and PCM4 functions released the Z80 bus although the caller held
  it. They leave it as it was, except on the call which loads the driver.
- `PSG_setFrequency` under 110 Hz wrapped to a high tone. It gives the lowest one.
- Tests: the `soundapi` and `psgtone` emulator cases.

## Sprite and map fixes

All of them are also upstream. Found by the code review, stage 6.

- `SPR_addSpriteEx` ignored `SPR_FLAG_DISABLE_ANIMATION_LOOP`. A project which
  passes it now gets an animation which stops on its last frame.
- `SPR_setDefinition` which could not allocate VRAM had already released the
  tiles of the sprite and counted the sprites of the new definition. The sprite
  now stays as it was. Its tiles can move, and are then uploaded again.
- `SPR_setVRAMTileIndex(sprite, -1)` which could not allocate VRAM left the sprite
  marked as automatic, so releasing it freed tiles which were not its own.
- `SPR_update` with more hardware sprites than the screen mode has wrote after the
  sprite table in VRAM.
- A tile upload which could not be queued was dropped. It is tried again on the
  next update.
- On a plane 32 tiles wide, `MAP_scrollTo` wrote past its transfer buffer and drew
  columns over visible ones.
- In release builds, `MAP_scrollTo` with a full transfer buffer copied from address
  0 to the plane.
- Tests: the `spriteapi` and `mapapi` emulator cases.
- Size: 36 bytes more in the `sprite` fixture, all in `SPR_update`.

## Bitmap mode fixes

All of them are also upstream. Found by the code review, stage 7.

- `BMP_getPixel` and `BMP_getPixelFast` returned the colour of the other pixel of
  the byte. A project which compensates for it must remove the compensation.
- `BMP_setPixels`, `BMP_setPixels_V2D` and their fast variants processed 65536
  entries when `num` was 0.
- `BMP_drawBitmapScaled` and `BMP_scale` divided by zero for a destination narrower
  than 2 pixels or with no height.
- Tests: the `bmpapi` emulator case.

## Z80 driver fixes

All of them are also upstream. Found by the code review, stage 8.

- XGM: `XGM_stopPlay` or `XGM_startPlay` around the loop point of the music playing
  could leave the Z80 running data as code. The stop was lost, a note kept playing,
  or the driver hung or restarted. The loop now uses the address of the music
  playing, not the one of the next `play` command.
- PCM, DPCM2 and PCM4: `stopPlay` right after `startPlay`, before the driver had
  read it, was ignored and the sample played. It now cancels the pending play.
- Tests: the `xgmstop` and `pcmstop` emulator cases.
