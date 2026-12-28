# Differences from upstream

Changes to the SDK since upstream `d63c5bd2`. Tests, documentation and CI are
not listed.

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
