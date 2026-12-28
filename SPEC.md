# SGDK fork development and validation plan

**Status** — Proposed work for [morpheu/SGDK](https://github.com/morpheu/SGDK).
The commands and checks below describe what the fork will provide.

## Purpose

Make it easy to answer three questions about a change to SGDK.

1. Does a game built with this change still behave correctly?
2. Which bytes does the change add to or remove from the game's ROM and RAM?
3. Does it change the work the game can finish within a video frame?

The first optimization goal is to reduce the amount of unused code and data that
reaches a release ROM. Start with a minimal program, measure the cost of adding
one feature at a time, then check whether the same savings reach a real game.
Correctness, compatibility and frame timing matter alongside byte counts.

A human or an AI agent should be able to reproduce a result from a clean checkout
using the same commands. The workflow must be independent of any particular
assistant, editor, hosted model or conversation history.

## Fork policy

Development starts in this fork. It may remain an independently maintained
distribution indefinitely. Keep it buildable, testable and releasable without
requiring changes or approval from [upstream SGDK](https://github.com/Stephane-D/SGDK).

- **English is mandatory for all documentation and Git commits.** This applies
  to humans and agents. Write documentation, API comments, test reports,
  changelogs, release notes and pull request descriptions in English. Write
  every commit subject and body in English, including merge and squash messages.
  Preserve existing history and attribution.
- Preserve the existing project build interface and public API by default.
  Record intentional incompatibilities, their benefits and migration steps.
  The fork maintainer decides whether to accept breaking changes.
- Record the upstream commit used for each fork release, the fork revision,
  supported toolchain, known differences and validation results. Give fork
  releases distinct tags. Preserve credits and the existing
  [license](license.txt) and [runtime exception](COPYING.RUNTIME).
- Evaluate upstream updates in isolation against the last validated fork
  revision. Run the comparison suite before integrating an update and keep
  deliberate differences documented.
- Once a change has convincing results, the fork maintainer may discuss it
  with the original maintainer. Offer small, independently reviewable patches
  with reproduction steps and measurements. Keep useful changes here if
  upstream accepts only part of the work or prefers a different direction.

## First milestone

Build a minimal release ROM that initializes successfully and waits for VBlank.
Build a second fixture from the same source with one additional, observable
operation, such as drawing a line of text. Keep the result visible so the
optimizer cannot discard the operation.

1. Pin an SGDK revision and toolchain. Rebuild the library with
   [makelib.gen](makelib.gen) and both fixtures with [makefile.gen](makefile.gen).
2. Build each fixture twice in separate clean directories. Record input and
   output hashes. Investigate differences before treating the build as stable.
3. Report unpadded ROM, packaged ROM and static RAM in bytes. Show which
   symbols or input sections account for the difference between fixtures.
4. Boot both ROMs in a pinned Genesis Plus GX build, verify the expected screen
   or memory state within a fixed frame budget and retain evidence on failure.
5. Compare a revision with itself and require zero size deltas. Prove the
   checks work by adding a known amount of retained data to a fixture and by
   deliberately changing an expected result in a temporary test run.

This milestone is complete when a clean CI run reproduces both fixtures and the
runner detects both deliberate regressions, even if the packaged ROM size stays
the same. Publish the first baseline before changing the optimizer or startup code.

## Measurement rules

### ROM and RAM

The current [release build](makefile.gen) uses link-time optimization and section
garbage collection. It converts the linked ELF to a binary, then aligns the ROM
to 131,072 bytes and updates the checksum. A saving of several kilobytes may
leave the distributed file exactly the same size.

| Metric | How to obtain it |
| --- | --- |
| Unpadded ROM bytes | Measure the binary immediately after `objcopy`, before padding. Use this for size comparisons. |
| Packaged ROM bytes | Measure the final ROM. Report padding and any change in alignment boundary. |
| ROM attribution | Use the linker map and symbols to group code, constants, resources, initialized data and gaps. Report ambiguous bytes separately. |
| Static RAM bytes | Count runtime allocations for `.data` and `.bss`. Report heap and stack high-water marks separately when measured. |

The [linker script](md.ld) places read-only resources in the output `.text`
section. Classifying that entire section as executable code would distort the
result. Initialized `.data` occupies space in both ROM and RAM. Reconcile ROM
totals with the unpadded image and avoid counting overlapping symbols twice.
Archive and ELF file lengths are diagnostic information only.

Hold the toolchain, flags, fixture sources and assets constant unless one of
them is the variable under test. Build both revisions with the same test runner.
Report each delta as candidate minus baseline in the original unit.

Compare the same fixture across two revisions and compare feature costs within
each revision. For example, subtract the minimal ROM size from the text fixture
size on each side. This distinguishes a change in startup cost from a change in
the cost of text rendering. Extend the fixtures to input, sprites, maps, DMA,
sound and resource processing as the suite grows.

### Timing and performance

Automate the existing [benchmark sample](sample/benchmark/src/main.c) while
preserving its interactive mode. Use fixed inputs and seeds, record the region,
warm-up period and measurement window, and verify that the work completed.
Report results per operation, including units, repetitions, median and worst
observed value. Compare like backends and configurations.

For games, record elapsed VBlanks, completed simulation steps, missed frame
deadlines where observable, and peak DMA and VRAM use where available. Separate
gameplay from menus, pauses and loading. A difference between VBlanks and game
steps is a slowdown indicator only in scenes expected to advance every frame.
Host execution time measures runner speed. It cannot establish 68000 timing.

Set per-case tolerances from repeated baseline runs. Flag results outside the
accepted range and retain the samples. Never refresh an expected result or
budget automatically to make a failing change pass.

## Validation environments

### Host and emulator

Run fast host tests for portable routines, tools and resource conversion.
Compile representative samples in debug and release configurations. Cover
startup, memory operations, arithmetic, controller input, VDP transfers and
sprite rendering with self-contained test ROMs.

Use Genesis Plus GX as the first headless emulator. Pin its revision, machine
configuration, reset state, region and controller script. Check explicit
results such as memory values, frame hashes or selected pixels at named
checkpoints. A crash, timeout or missing result must fail the run. Save the
first divergent checkpoint and enough context to replay it locally.

### MiSTer FPGA

Run this suite on an explicitly configured device over SSH. Use a dedicated
test directory, a pinned Mega Drive core and a recorded video configuration.
Load the test ROM through a supported mechanism such as an
[MGL file](https://mister-devel.github.io/MkDocs_MiSTer/advanced/mgl/).

First prove that the chosen framebuffer or screenshot path captures the core's
video output by displaying a known pattern. A Linux desktop image alone cannot
validate the core. If this check fails, report the capture capability as
unavailable.

Each test ROM runs unattended, finishes timing, then displays a stable result
containing a run identifier, case identifier, status, counters and checksum.
Capture and decode that screen on the host. Reject stale identifiers, invalid
checksums and timeouts. Keep test instrumentation out of production ROMs.
Record differences from the emulator for investigation. FPGA measurements
describe the tested core and configuration. Original console verification
remains a separate source of evidence.

### Real game

Use Mega Space Manbow as the first external consumer. Configure its checkout
through `MANBOW_DIR`. Build two isolated SGDK images from the baseline and
candidate sources. Verify the library and tool hashes inside each image to
catch accidental reuse of a bundled library or a cached upstream download.

Use separate clean game worktrees at the same commit with identical inputs,
assets, flags and replay scripts. For each image, run `make rom SGDK_IMAGE=<image>`
and then `make test SGDK_IMAGE=<image>` in its game worktree. Compare ROM size,
static RAM, game state, visual checkpoints and frame timing in the same scenes,
including heavy scrolling, busy sprite sequences and boss fights.

Keep game assets, ROMs, replays and private captures outside the SDK repository
and public CI. Publish only shareable results. Keep the integration optional
for contributors without the game.

## Automation contract

Provide a separate test makefile so existing projects can keep their build
commands. The following targets are planned for `make -f tests/Makefile` from
the repository root.

| Target | Responsibility |
| --- | --- |
| `test` | Run host tests and build the public fixtures. |
| `test-emulator` | Run deterministic ROM checks in the emulator. |
| `size-report` | Report ROM and RAM usage per fixture and feature. |
| `benchmark` | Run repeatable performance cases and collect samples. |
| `regression` | Check public results against reviewed expectations. |
| `compare BASE=<commit>` | Build the base and current revisions in isolation with the same fixtures and report signed deltas. |
| `test-mister` | Run the opt-in FPGA suite on a provisioned device. |
| `test-manbow BASE=<commit> MANBOW_DIR=<path>` | Run the external game comparison against the supplied base revision. |

Document prerequisites, exact invocations, expected outputs and troubleshooting
in the repository. Each target must run without prompts and produce a concise
English summary and a versioned JSON report. Include the command, source
revisions, tool versions, input hashes, configuration, case IDs, measured values,
units, expected values, deltas, result status and artifact paths as applicable.

A successful command means all requested checks passed. Return a nonzero status
for failed checks or unavailable required infrastructure. Distinguish those
outcomes in the report. List optional suites omitted from a run as unexecuted.
Never report a missing device or game checkout as a successful test.

## Continuous integration and delivery

1. **Public baseline.** Run the first milestone on GitHub Actions for pushes and
   pull requests. Upload size reports, maps and failure evidence from public
   fixtures. Pin tool versions and keep generated outputs out of source control.
2. **Regression coverage.** Expand host and emulator cases. Run longer benchmark
   comparisons on a schedule or on demand. Gate timing regressions once the
   measurement variance and thresholds are documented.
3. **Integration.** Add the private game comparison and the MiSTer runner.
   Keep FPGA access local by default. Any future self-hosted run must use a
   trusted revision and an explicit trigger. Keep untrusted pull requests away
   from private assets, credentials and the device network.
4. **Optimization.** Rank measured costs, make one focused change at a time and
   rerun affected fixtures and consumers. Include the before and after results,
   reproduction command, compatibility impact and trade-offs in the change
   description. Investigate unexpected regressions before accepting the change.

## Upstream review

In parallel with the first milestone, inventory every open upstream
[issue](https://github.com/Stephane-D/SGDK/issues) and
[pull request](https://github.com/Stephane-D/SGDK/pulls). Record the snapshot
date, upstream revision and counts so coverage can be checked. For each entry
track its link, affected subsystem, relevance to the fork, priority, evidence,
decision, rationale and next action. Link duplicates and related fixes.

Use explicit decisions such as *reproduce*, *adopt*, *adapt*, *already covered*,
*defer* or *decline*. Reproduce defects with a failing test before fixing them.
Evaluate proposed patches with the same checks as local changes and preserve
authorship. Refresh the inventory before each upstream sync and fork release.
