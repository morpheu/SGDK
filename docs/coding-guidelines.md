# Coding guidelines

Rules for changes to the SDK and to its test code. They apply to people and to
agents. [SPEC.md](../SPEC.md) takes precedence.

The 68000 runs at about 7.67 MHz: roughly 488 cycles per scanline and 262
scanlines per NTSC frame. The work RAM is 64 KB.

## Before and after a change

1. Run `make -f tests/Makefile regression` on a clean tree.
2. Make one focused change.
3. Run `make -f tests/Makefile test regression`.
4. Run `make -f tests/Makefile compare BASE=<commit>` and put the signed deltas
   in the change description, with the trade-offs.
5. If a reviewed value changes on purpose, update it by hand and say why.

A claim that something is faster needs a timing measurement. A claim that
something is smaller needs `compare`. Revert what does not move the number it
was meant to move.

## Compatibility

- Keep the public API in `inc/` and the project build interface. Record any
  intentional break, its benefit and the migration steps.
- Fix a defect only after a test reproduces it.
- Keep changes small and separate, so that each one can be offered upstream.

## ROM size

- Whatever is referenced is linked. A call, a pointer in a table or an interrupt
  vector keeps the function and everything it reaches, even if it never runs.
  Do not add such a reference from startup or per-frame code to an optional
  feature.
- Make optional features selectable, and measure the ROM with each setting.
- Declare read-only tables `const`, so they stay in ROM and do not use RAM.
- Watch large `inline` functions and macros: each use copies the code.
- Check the size report after adding a table, a resource or a dependency.

## RAM

- Every static variable is a permanent cost for every game. Prefer allocating
  when a feature is initialized.
- Avoid large arrays on the stack, and avoid allocation inside the frame loop.

## Performance on the 68000

- Use `u16` and `s16` for arithmetic and loop counters unless the range needs 32
  bits.
- 32-bit multiplication, division and modulo call library routines. For 16 x 16
  bits, cast both operands to `u16` so the compiler can use `mulu.w`. Prefer
  shifts, masks or a table for constant divisors, checked over the whole range.
- Do not use `float` or `double`. Use the fixed point types.
- In hot loops, avoid function calls and repeated index computation. Measure
  before writing assembly.
- Send VRAM data through the DMA queue during VBlank. The source must stay valid
  until the queue is flushed. An NTSC VBlank moves about 7 KB.

## Correctness on this hardware

- A word or long access at an odd address is an address error and stops the
  console. Do not cast a byte pointer to a wider type unless alignment is
  guaranteed.
- GCC can merge adjacent byte accesses into a word access. Stores are covered by
  `-fno-store-merging`, which the test builds use and `makefile.gen` does not.
  Merged loads are not covered: inspect the disassembly of code that combines
  bytes.
- Variables shared with an interrupt handler are `volatile`. Protect reads and
  writes that the handler can interrupt halfway.
- Access to the Z80 area needs the Z80 bus. SRAM mapped over ROM hides that ROM
  while it is enabled.
- An emulator accepts some things that hardware rejects. Say which environments a
  change was verified on.

## Style

- Follow the surrounding code: 4 spaces, braces on their own lines, SGDK types
  (`u8`, `s16`, `bool`) and `MODULE_functionName` names.
- Mark internal functions and variables `static`.
- Document public functions in the header with Doxygen comments.
- Write comments, documentation and commit messages in English. Comments explain
  why, not what.
- Do not reformat code that the change does not touch.
- Do not introduce new compiler warnings.
