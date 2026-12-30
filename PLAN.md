# Implementation plan

This plan turns [SPEC.md](SPEC.md) into ordered, reviewable work. The spec remains
the source of truth for requirements. Where the two disagree, follow the spec.

## Starting point

Verified against revision `5f08be7d`:

- There is no `tests/` directory and no build or test CI. The only workflow
  publishes Doxygen.
- [common.mk](common.mk) already supports external toolchains on Linux and macOS.
  `bin/` ships Windows executables and the Java tools.
- The release build in [makefile.gen](makefile.gen) pads `out/release/rom.bin`
  **in place**. The unpadded size must be taken from a separate `objcopy` of
  `rom.out`, or before the `padROM` step runs.
- [sample/benchmark](sample/benchmark/src/main.c) is interactive.
- Mega Space Manbow already has parts that can be adapted:
  - `docker/sgdk/Dockerfile`: digest-pinned Ubuntu toolchain that rebuilds
    `libmd` and the native tools.
  - `tools/build_gpgx.sh`, `harness/md/mdrun.c`, `tools/mdrun.py`: pinned
    headless Genesis Plus GX harness with input scripts and RAM reads.
  - `make rom SGDK_IMAGE=<image>`: the image override the spec relies on.
- That Dockerfile pins upstream SGDK v2.11 (`ef9292c0`) and fetches it from
  upstream. Fork images must be built from the local source tree.

Copy and simplify what is needed. Tests in this repository must not depend on a
Manbow checkout.

## Status on 2026-12-30

- Phases 1 to 4: done.
- Phase 5: fixtures for input, controllers, sprites, maps, sound, DMA,
  compression, font and exceptions, and the samples compile. Portable
  routines and resource conversion are checked inside the ROM. The benchmark runs
  unattended and reports differences; no timing gates the build.
- Phase 6: `test-manbow` exists. A first run by hand at Manbow commit `8aeff18`
  found the upgrade notes in [docs/differences.md](docs/differences.md). At
  `be1520f` the fork base compared with itself gave no difference; the results
  against upstream and SGDK 2.11 are in [docs/findings.md](docs/findings.md).
- Phase 7: no automation yet. On 2026-12-28 the maintainer tested by hand on a
  MiSTer the Manbow ROM built with the fork at `e93f4176`, and reported it working.
  That is one game, not the fixtures, and the core version was not recorded.
- Phase 8: several reductions made, listed in
  [docs/differences.md](docs/differences.md).

## Layout

```text
tests/
  Makefile            entry points from the automation contract
  docker/Dockerfile   pinned toolchain, builds SGDK from the local tree
  fixtures/src/       one source for both fixtures: minimal, and text with
                      FIXTURE_TEXT for one visible line
  emulator/           Genesis Plus GX build script and C harness
  runner/             Python (standard library only): build, measure, compare, report
  cases/              expected results and tolerances
  schema/             versioned JSON report schema
docs/testing.md       prerequisites, commands, outputs, troubleshooting
```

Generated files go to `tests/out/`, which is ignored by Git.

## Phases

Each phase ends with its exit check passing and can be merged on its own.

### Phase 1: reproducible build

1. Write `tests/docker/Dockerfile`: base image by digest, `COPY` of the local
   sources, removal of the prebuilt `lib/libmd*.a`, rebuild of release and debug
   libraries, `sjasm` and `bintos`. Add `convsym` and `mac68k` if a fixture or
   sample needs them. Record the GCC and binutils versions.
2. Add the `minimal` and `text` fixtures. `text` is `minimal` compiled with one
   extra define.
3. Add a runner command that builds each fixture twice in separate clean
   directories and records input and output hashes.
4. If hashes differ, find the cause before continuing. Candidates to check:
   LTO with `-flto=auto`, absolute paths, timestamps in resources or headers.

**Exit:** two clean builds of each fixture are byte-identical, or every
difference is explained and documented.

### Phase 2: size measurement

1. Capture unpadded ROM, packaged ROM, padding and static RAM in bytes.
2. Parse the linker map (add `-Map` through the fixture link flags) and `nm` output.
   Group by code, constants, resources, initialized data and gaps. Report
   ambiguous bytes separately. Check how much attribution LTO preserves.
3. Reconcile the group totals with the unpadded image.
4. Implement `size-report` and `compare BASE=<commit>`. `compare` builds the base
   in a temporary Git worktree using the current runner and fixtures.
5. Define the JSON report schema, including distinct statuses for passed, failed,
   infrastructure unavailable and not executed.

**Exit:** comparing a revision with itself gives zero deltas, and a known block of
retained data appears in the report with the expected size even when the packaged
ROM does not grow.

### Phase 3: emulator checks

1. Port the Genesis Plus GX build script and harness, pinned by commit, with fixed
   region, reset state and input script.
2. Check the initialization marker for `minimal` and the screen state for `text`
   within a fixed frame budget.
3. On failure, save the frame, RAM dump and replay command.
4. Test the runner itself: a wrong expected value and a hung ROM must both fail.

**Exit:** `test-emulator` passes on macOS and Linux and detects both deliberate
failures.

### Phase 4: CI and first baseline

1. Implement `test` and `regression`.
2. Add a GitHub Actions workflow for pushes and pull requests with actions pinned
   by commit. Upload reports, maps and failure evidence.
3. Write `docs/testing.md`.
4. Publish the baseline and tag it.

**Exit:** the first milestone in the spec is met by a clean CI run. No optimizer
or startup code has changed yet.

### Phase 5: coverage and timing

1. Add fixtures one feature at a time: input, sprites, maps, DMA, sound, resource
   processing. Add host tests for portable routines and conversion tools.
2. Compile representative samples in debug and release.
3. Add an unattended mode to the benchmark sample behind a build define, keeping
   the interactive mode unchanged.
4. Run repeated baselines, derive per-case tolerances and implement `benchmark`.

**Exit:** timing reports include units, repetitions, median and worst value.
Timing gates the build only after variance is documented.

### Phase 6: Mega Space Manbow

1. Implement `test-manbow BASE=<commit> MANBOW_DIR=<path>`.
2. Build one image per revision and verify `libmd` and tool hashes inside each.
3. Run the game in two separate worktrees at one commit. Never touch the
   configured checkout, which may hold uncommitted work.
4. Run the baseline against itself first. The game pins SGDK v2.11 and passes its
   own `EXTRA_FLAGS`, so confirm it builds and passes on the fork base revision.
5. Compare size, static RAM, game state, visual checkpoints and frame timing in
   heavy scrolling, busy sprite scenes and boss fights.

**Exit:** a self-comparison reports zero differences in size and state, and no
private asset or capture is written inside this repository.

### Phase 7: MiSTer FPGA

1. Spike first: show a known pattern and confirm that the capture path returns the
   core's video output. Stop here and report "unavailable" if it does not.
2. Add the on-screen result block: run ID, case ID, status, counters, checksum.
3. Implement `test-mister`: SSH deploy to a dedicated directory, MGL launch,
   capture, decode, rejection of stale or invalid results.

**Exit:** one unattended run on a pinned core produces a valid report.

Status: `test-mister` compares screenshots with the emulator (see
[docs/testing.md](docs/testing.md)). It has no on-screen run ID or checksum: the
menu core is loaded before each ROM instead. On 2026-12-30 the 20 cases passed on
MegaDrive_20260603.

### Phase 8: optimization

Repeat for one change at a time: rank measured costs, reproduce, change, run
`compare`, the emulator cases and the Manbow comparison, then document before and
after values, compatibility impact and trade-offs.

Initial candidates to **measure**, not assumed wins: startup code and objects
retained by `KEEP` or by vector table references, default font and resources
linked into the minimal ROM, `-O3` against `-Os` for library parts, and debug or
error handling code present in release.

### Phase 9: code review

Review the SDK one subsystem at a time, following
[docs/review-plan.md](docs/review-plan.md).

**Exit:** every stage of that plan is done.

## Parallel track: upstream inventory

Start alongside phase 1. Create `docs/upstream-inventory.md` with the snapshot
date, upstream revision, counts and one row per open issue and pull request, with
the fields and decisions listed in the spec. A small script using `gh` refreshes
the listing without overwriting decisions.

## Order and dependencies

```text
1 -> 2 -> 3 -> 4 -> 5 -> 8
               4 -> 6 -> 8
               4 -> 7   (does not block 8)
upstream inventory: in parallel from phase 1
```

## Open questions

These do not block phases 1 to 5.

1. **MiSTer:** device address, SSH user, core version and video configuration.
2. **Manbow:** which commit to use as the reference revision.
3. **Toolchain:** is the Docker GCC 13 toolchain the only supported one for
   measurements, or should the Windows binaries in `bin/` also be validated?
