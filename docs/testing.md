# Testing

Status: phases 1 to 4 of [PLAN.md](../PLAN.md). Reference values are in
[baseline.md](baseline.md). Timing benchmarks are not implemented yet.

## Prerequisites

- Git, GNU make, Python 3.
- A C compiler (`cc`) for `test-emulator`, which also fetches the emulator core
  from GitHub on first use.
- Docker with a running daemon. The first run needs network access to build the
  toolchain image. SGDK and the fixtures are then built without network access.

## Commands

Run from the repository root.

```sh
make -f tests/Makefile test
make -f tests/Makefile test PLATFORM=linux/amd64   # choose the Docker platform
```

`test` runs the host tests of the runner, builds the SDK libraries and the
fixtures twice from clean directories, fails if any output differs, and checks
that a known block of retained data is measured with its exact size.

| Fixture | Contents |
| --- | --- |
| `minimal` | Initializes SGDK and waits for VBlank. |
| `text` | The same source with `FIXTURE_TEXT`, which draws one line of text. |
| `input` | `minimal` plus reading the first controller every frame. |
| `sprite` | `minimal` plus one sprite moved by the sprite engine. Resources are in `fixtures/res/`. |
| `dma` | `minimal` plus tiles and a tilemap row sent through the DMA queue every frame. |
| `lz4w`, `aplib` | `minimal` plus drawing an image from a resource compressed in that format. |
| `dmaboundary` | DMA transfers that cross a 128 KiB source boundary, read back from VRAM. It has its own `main.c` and is not part of the size report. |
| `plainlink` | `minimal` linked without the test workaround for Linux toolchains. |
| `joypads` | `minimal` that records the port type and each controller's type and buttons. Cases: 3 and 6 button pads, Team Player, pad plus Team Player, EA 4-Way Play and mouse. `lightgun`, `trackball` and `phaser` turn that support on: Menacer and Justifiers are emulated, while the trackball and Phaser cases only check the code path, with a pad answering on the port. |
| `nodevices`, `noguns`, `notrackball` | `joypads`, `lightgun` and `trackball` with the four `JOY_ENABLE_*` options off, linked for these fixtures only. |
| `mapjump`, `mapscroll`, `maplz4w`, `mapaplib` | A 1024x512 level (`tests/fixtures/mapdata/`). The first draws one camera position, the others scroll to it in every direction. All four must show the same screen, which was compared pixel by pixel with the image when it was recorded. The last two cover compressed block data. |
| `soundpsg`, `soundpcm`, `sounddpcm2`, `soundpcm4`, `soundxgm`, `soundxgm2`, `soundxgm2pcm` | One case for each way of making sound. A tone starts after 60 frames and stops after 180: the audio must be silent, then have the recorded frequency, then be silent again, and the driver must report the same. `soundpsg` also checks that a custom driver reads as `Z80_DRIVER_CUSTOM`. `soundxgm` does not check the stop (see `findings.md`). |
| `routines` | About 6900 checks, run on the 68000, of memory, string, number formatting, `sprintf`, multiply, divide, rotate, BCD, power of 2, `getLog2` and sort routines. The expected results are computed in the fixture from the definition of each operation. The ROM counts the failures and keeps the number of the first one. |
| `resources` | What the resource compiler made of the files in `tests/fixtures/resources/`: palette colours, tile sets and tile maps with and without flip optimisation and compression (the image is drawn again from them, pixel by pixel), and `BIN` alignment, size, fill and compression. |
| `font` | `minimal` that draws all 96 characters of the default font. |
| `addresserror`, `illegal`, `zerodivide` | `minimal` that crashes after 60 frames. In release the screen must be fully red, over a full plane. |
| `fullscreenerror` | A release crash with `RELEASE_ERROR_HANDLER` on, linked for this fixture only. |
| `debugerror` | A crash in a debug build. Symbols are not injected. |
| `probe` | `minimal` plus 4096 bytes of retained data. Used only by `test`. |

## Regression

```sh
make -f tests/Makefile regression
```

Checks the working tree against reviewed expectations: the sizes in
[sizes.json](../tests/cases/sizes.json), which must match exactly, and the
emulator checks below. When a size change is intended, run `compare`, review the
deltas and edit the file by hand.

## Emulator checks

```sh
make -f tests/Makefile test-emulator
```

Boots the fixtures headless in Genesis Plus GX, pinned by commit, from a cold
boot with the region fixed to NTSC US. [The cases](../tests/cases/emulator.json)
give the two frames to inspect and what to expect:

| Value | Meaning |
| --- | --- |
| `counter_advance` | How much `fixtureFrames` grows between the checkpoints. It equals the number of frames when the ROM waits for VBlank once per frame. |
| `frame_sha256` | Hash of the screen at the last checkpoint. |
| `first_frame_sha256` | Hash of the screen at the first checkpoint, to require movement. |
| `frame_not_sha256` | A screen that must not appear. Used for crash screens, which show addresses. |
| `memory` | 16-bit variables of the fixture at the `first` or `last` checkpoint. |
| `input` | Optional buttons to hold, as `<first>-<last>:<button>`. |

The `input` case presses each of the eight buttons of a 3-button pad in turn and
then holds two. It does not cover X, Y, Z and Mode, a second controller or other
devices. The `sprite` case does not cover animation or many sprites. No case
covers sound, maps or scrolling.

Each run also checks the runner itself: a wrong expected hash, a ROM that never
waits for VBlank and the `input` case without its button presses must all be
reported.

When a case fails, `tests/out/emulator/cases/<case>/` holds the screen as PNG and
the RAM dumps, and the summary prints a replay command. If a screen change is
intended, look at the PNG and then copy the new hash into the case file. The
runner never does this.

The core runs with its default options and the region set to NTSC US. The
harness must clear the value of every option it does not set, because the core
reuses the structure. Until this was fixed, address errors were not emulated.

A case chooses controllers with `port1=<device>` and drives player n with
`<first>-<last>:<n>.<input>`; see `tests/emulator/run.c`. The core reads the pad
type of player n from slot n, but a multitap on port 2 sets slots 5 to 8. A case
that mixes a pad and a multitap first selects a multitap on port 1.

An `audio` expectation gives a range of frames and either `"silent": true` or
`"hz"`, checked within 2%. The frequency is measured by counting waves, so it
only means something for a single tone. The PCM fixtures play a square wave with
a period of 32 samples (`tests/fixtures/sounddata/`), so the value is the playback
rate of the driver divided by 32. PCM4 is documented as 16 kHz and measures about
15.35 kHz in the emulator. The values describe the emulator; they were not
compared with hardware.

## Benchmark

```sh
make -f tests/Makefile benchmark                  # scores of the working tree
make -f tests/Makefile benchmark BASE=<commit>    # and the difference to a commit
```

It builds `sample/benchmark` with `BENCHMARK_UNATTENDED`, which runs the tests
once without input and without the pauses around them, and reads the scores from
RAM. Without the define the sample is the interactive one. The report has the
median and worst score of each subtest over three repetitions; higher is better.

- Region NTSC, measured by the sample itself, warm-up included in its own tests.
- The emulator is deterministic, so repetitions are equal. A difference between
  two builds can come from code layout alone: against upstream `d63c5bd2` on
  2026-12-30, VRAM allocation was up to 2% lower and some bitmap scores moved by
  about 1% either way. The cause was not looked into.
- Differences are reported and never fail the command. It is not part of CI.
- The scores are not hardware timing.

## Mega Space Manbow

```sh
make -f tests/Makefile test-manbow BASE=<commit> MANBOW_DIR=<path> SELF=1   # base against itself
make -f tests/Makefile test-manbow BASE=<commit> MANBOW_DIR=<path>          # working tree against base
```

It needs a local checkout of the private game with its generated data
(`src/gen`), Docker and a C compiler. It is not part of CI.

- The checkout is only read. The game is cloned twice at its `HEAD` commit, so
  uncommitted changes of the game are not built. The ignored files of `src/gen`
  and `res` are copied as they are, not regenerated, and may be newer than the
  commit. The original ROM is not copied.
- One SDK image is built for each side. The report records the hashes of its
  libraries and tools.
- Compared: unpadded and packaged ROM and static RAM; the `g_state` and
  `enemy_ram` variables and a screenshot at five frames of each of the nine
  stages, with automatic fire; and the frame counts of the game's
  `tools/md_performance.py`.
- Differences are listed and fail the command only with `SELF=1` or
  `EXPECT_ZERO=1`. Run `SELF=1` first: without a clean result there, the other
  comparison means nothing. State and screens can differ only because one build
  dropped a frame.
- Everything, including `report.json`, stays in `~/.cache/sgdk-manbow`
  (`--out` of `tests/runner/manbow.py`), never in either repository. The
  directory must be visible to the Docker VM.
- Lost frame counts of one run vary a lot with the path the game takes, which
  any change of timing alters. See
  [findings.md](findings.md#mega-space-manbow-comparison-of-2026-12-30) before
  reading a difference of a few frames as a regression.
- The numbers come from Genesis Plus GX, not from hardware.

## MiSTer

```sh
make -f tests/Makefile test-mister                  # needs ssh root@mister
make -f tests/Makefile test-mister MISTER=root@host
```

Local only, CI cannot reach the hardware. It runs the emulator checks, then loads
each ROM in the standard MegaDrive core, takes a screenshot with the core's own
command and compares it with the screen of Genesis Plus GX. **It replaces the
running core** and leaves the MiSTer in the menu. It needs key login over SSH and
writes only in `games/MegaDrive/sgdk-test`.

- Cases with controller input or sound checks are not run.
- Colours are compared by the 8 levels of the console, each side with its ramp.
- A screen which keeps changing must equal one of 260 frames of the emulator.
- Crash screens are only required to appear: the two cores report different
  fault addresses for an address error.
- The `routines`, `resources` and `dmaboundary` fixtures draw their results, so
  that they can be read from the screen.

Report: `tests/out/mister-report.json`, screens in `tests/out/mister`.

If every case fails with `found []`, the MiSTer is not saving screenshots. This
was seen once, after many runs, and a reboot fixed it; the cause is not known.

## Samples

```sh
make -f tests/Makefile samples
```

Compiles every sample in `sample/` in release and debug, against libraries built
from the working tree. It checks that they compile, not that they run, and it
does not read warnings. Logs are in `tests/out/samples/build/`, and the report
is `tests/out/samples-report.json`.

The `serial`, `megawifi` and `linkcable` samples use a second build of the
libraries, with their modules and bank switching turned on in `config.h`.

## Size reports

```sh
make -f tests/Makefile size-report
make -f tests/Makefile compare BASE=<commit>
make -f tests/Makefile compare BASE=HEAD EXPECT_ZERO=1   # fail on any delta
```

`compare` builds the SDK of `BASE` and of the working tree with the same
toolchain and fixtures. Deltas are candidate minus baseline, in bytes. A size
difference does not fail the command unless `EXPECT_ZERO` is set.

| Value | Meaning |
| --- | --- |
| `rom_unpadded` | Binary right after `objcopy`. Use it for comparisons. |
| `rom_packaged`, `rom_padding` | Final ROM, aligned to 131072 bytes. |
| `ram_static` | `.data` plus `.bss`. Heap and stack are not measured. |
| `rom_without_owner` | ROM bytes that no source object could be assigned to. |

ROM categories are `boot` (vectors, header and startup), `code`, `constants`,
`resources`, `data` (initial values of variables) and `gaps` (alignment). The
items add up to `rom_unpadded`.

Limits of the attribution:

- Link-time optimization merges the C code. It is divided by symbol, so the
  bytes of an inlined function count for the function that received it.
- Source objects come from symbol names, using a second `-O0` compilation of the
  library that is never linked. Names defined by several files are `ambiguous`.
- Strings and other data without a symbol are `unattributed`.

GitHub Actions runs `test`, `regression`, `size-report` and a self-comparison on pushes and
pull requests ([test.yml](../.github/workflows/test.yml)) and uploads reports,
ROMs, maps and logs as the `build-report` artifact.

## Inputs and outputs

Only files that Git tracks or does not ignore are copied to the build. Outputs
are in `tests/out/`:

| Path | Contents |
| --- | --- |
| `size-report.json`, `compare-report.json` | Totals, categories and items per fixture; deltas. [Schema](../tests/schema/size-report.schema.json). |
| `baseline/`, `candidate/` | Inputs, build outputs and logs of the size commands. |
| `emulator-report.json`, `emulator/` | Results per case, screens, RAM dumps and the ROMs. |
| `regression-report.json` | Expected and measured sizes, and the emulator report path. |
| `build-report.json` | Status, revision, tool versions, input and output hashes, differences. |
| `build1/`, `build2/` | ROM, ELF and symbols per fixture, plus both libraries. |
| `image.log`, `build1.log`, `build2.log` | Full command output. |

Each report status is `passed`, `failed` or `unavailable`. The scripts exit with
0, 1 or 2 respectively. `make` returns nonzero for both failures, so read the
status to tell them apart.

## Reproducibility notes

- GCC gives LTO sections a random id. [build-sdk.sh](../tests/docker/build-sdk.sh)
  passes `-frandom-seed` with the output file name.
- The release library records the directory it was built in, inside the LTO
  bytecode. The SDK is therefore always built at `/sgdk`. The fixtures are built
  in two different directories, and their ROMs do not depend on it.
- Both libraries and the fixtures are built with `-fno-store-merging`. GCC can
  otherwise merge byte writes into a word write at an odd address.

## Troubleshooting

- The containers receive and return files with `docker cp`. Bind mounts of
  recreated directories showed stale contents with Docker on macOS.

- `unavailable`: start Docker, then check `tests/out/image.log`. If a pinned
  package is no longer in the Ubuntu archive, update the version in
  [the Dockerfile](../tests/docker/Dockerfile) and record a new baseline.
- `failed` with `command failed`: check `tests/out/build1.log` or `build2.log`.
- `failed` with differing files: compare the files under `build1/` and `build2/`.
