# Baseline 1

Reference values of the fork before any change to the SDK. Tag:
`fork-baseline-1`.

| Item | Value |
| --- | --- |
| Upstream commit | [`d63c5bd2`](https://github.com/Stephane-D/SGDK/commit/d63c5bd24088bf4ef0cdb8ff371e0399ad6023fb) |
| SDK sources | Identical to the upstream commit. The fork adds documentation, tests and CI. |
| Toolchain | GCC 13.3.0, binutils 2.42, OpenJDK 17, as pinned in [the Dockerfile](../tests/docker/Dockerfile) |
| Library flags | `-fno-store-merging` in addition to the makefile defaults |
| Emulator | Genesis Plus GX `2499cd3e`, NTSC US, cold boot |

## Sizes in bytes

| Fixture | ROM unpadded | ROM packaged | Static RAM |
| --- | --- | --- | --- |
| `minimal` | 30952 | 131072 | 1424 |
| `text` | 30944 | 131072 | 1424 |

The `text` fixture is smaller than `minimal` although it does more. In `minimal`
the compiler copies `main` into both entry routines. `VDP_drawText` is already
linked into `minimal`.

### Largest contributors to `minimal`

| Source object | Bytes | Contents |
| --- | --- | --- |
| `joy.o` | 8782 | Controller reading, including mouse, light gun, trackball and multitap |
| `tools_a.o` | 5148 | Mostly the `lz4w` decompressor |
| `error_a.o` | 4212 | Exception handler |

## Validation

- Two clean builds are byte-identical, and `arm64` and `amd64` produce the same
  ROMs and libraries.
- Both fixtures boot, wait for VBlank once per frame and show the reviewed screen.
- Deliberate failures are detected: retained data, a wrong screen hash, a wrong
  size and a ROM that never waits for VBlank.

## Known limits

- Only boot, VBlank and text are exercised. Controllers, sound, sprites, maps
  and DMA have no cases yet.
- No timing measurements.
- The Windows toolchain in `bin/` has not been validated.
- No check on MiSTer or on original hardware.

## Reproduce

```sh
git checkout fork-baseline-1
make -f tests/Makefile test
make -f tests/Makefile regression
make -f tests/Makefile size-report
```
