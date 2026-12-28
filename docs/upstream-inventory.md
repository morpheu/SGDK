# Upstream issues and pull requests

Triage of what is open in [upstream SGDK](https://github.com/Stephane-D/SGDK).
Refresh with `make -f tests/Makefile upstream-inventory` before each upstream
sync and fork release. The refresh keeps every column except state and title.

Snapshot 2026-12-28: upstream `d63c5bd2`, 25 open issues and 2 open pull requests.

## Decisions

| Decision | Meaning |
| --- | --- |
| reproduce | Plausible defect. Write a failing test before any change. |
| adopt | Take it as proposed. |
| adapt | Take the idea, implement it for the fork. |
| already covered | The current code does it. |
| defer | Worth keeping, not now. |
| decline | Outside the purpose of the fork. |

"Code" in the evidence column means the source was read. It does not mean the
behaviour was run.

## Suggested order

1. **Linux link failure** ([#509], [#491]). Done in the fork.
2. **Controller detection** ([#326]). Read before shrinking `joy.o`, which needs
   multitap and 6-button test cases anyway.
3. **XGM2 register state** ([#436]). The maintainer acknowledged it. Needs sound
   test cases first.

Related entries: [#491] and [#509]; [#356] and [#409]; [#105] and [#297].

The fork's own [PR #511](https://github.com/Stephane-D/SGDK/pull/511), the DMA
fix in [differences.md](differences.md), was opened on 2026-12-28.

[#105]: https://github.com/Stephane-D/SGDK/issues/105
[#297]: https://github.com/Stephane-D/SGDK/issues/297
[#326]: https://github.com/Stephane-D/SGDK/issues/326
[#356]: https://github.com/Stephane-D/SGDK/issues/356
[#409]: https://github.com/Stephane-D/SGDK/issues/409
[#436]: https://github.com/Stephane-D/SGDK/issues/436
[#491]: https://github.com/Stephane-D/SGDK/issues/491
[#509]: https://github.com/Stephane-D/SGDK/pull/509

## Entries

| Entry | State | Title | Subsystem | Relevance | Priority | Evidence | Decision | Rationale and next action |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| [PR #511](https://github.com/Stephane-D/SGDK/pull/511) | open | Fix DMA destination when the source crosses a 128 KiB boundary (step != 2) | dma | high | high | Run: `dmaboundary` case | already covered | Our own fix, already in the fork. |
| [PR #509](https://github.com/Stephane-D/SGDK/pull/509) | open | fix(build): Native Linux build with a distribution compiler link flags and readme steps | build | high | high | Run: link fails without `--build-id=none` | adapt | Done in the fork, see [differences.md](differences.md). `LIBGCC` must still be given on Ubuntu. |
| [issue #498](https://github.com/Stephane-D/SGDK/issues/498) | open | change sgdk-wiki visibility to public | wiki | none | low | Report | decline | The wiki is not part of this repository. |
| [issue #491](https://github.com/Stephane-D/SGDK/issues/491) | open | \[FEATURE\] Native Linux support in makefile.gen / Cross-platform build support | build | high | high | Code: `common.mk` supports external toolchains | adapt | Mostly done upstream. The link failure of #509 is fixed in the fork. |
| [issue #466](https://github.com/Stephane-D/SGDK/issues/466) | open | \[FEATURE\] Add rescomp support or error message for Tiled object templates | rescomp | low | low | Code: templates are skipped with a warning | already covered | The requested message exists. Template support is not planned. |
| [issue #461](https://github.com/Stephane-D/SGDK/issues/461) | open | \[FEATURE\] Add proper VFlip and HFlip modes for the tilemap drawing functions | vdp | low | low | Report and maintainer reply | decline | Adds API and ROM code for a niche use. |
| [issue #436](https://github.com/Stephane-D/SGDK/issues/436) | open | Misc XGM2 issues | sound, XGM2 | medium | medium | Report, acknowledged by the maintainer | reproduce | FM3 mode and panning survive a track change. Needs sound test cases. |
| [issue #409](https://github.com/Stephane-D/SGDK/issues/409) | open | Reconsider Docker | tooling, Docker | medium | low | Code: `tests/docker` builds from local sources | already covered | Builds on arm64 and amd64. No image is published. See #356. |
| [issue #363](https://github.com/Stephane-D/SGDK/issues/363) | open | Controller recognition Intermittently fails with Retro-Bit controllers | joy | medium | low | Report; another owner could not reproduce | defer | Needs the controller and real hardware. MiSTer does not settle it. |
| [issue #356](https://github.com/Stephane-D/SGDK/issues/356) | open | Stable docker image tags | tooling, Docker | medium | low | Report | defer | Use versioned tags when the fork publishes images. |
| [issue #343](https://github.com/Stephane-D/SGDK/issues/343) | open | XGM ROM Builder doesn't function properly on Linux | xgm rom builder | low | low | Code: runs `xgmtool` from the PATH | defer | Java GUI tool, outside ROM size. A small fix if wanted. |
| [issue #342](https://github.com/Stephane-D/SGDK/issues/342) | open | Add larger fonts | vdp, fonts | low | low | Report | decline | Larger fonts cost VRAM and ROM. Games can provide their own. |
| [issue #326](https://github.com/Stephane-D/SGDK/issues/326) | open | Wrong JOY_getJoypadType(JOY_2) result | joy | high | medium | Report in an emulator; not confirmed on hardware | reproduce | Add multitap cases. Relevant before changing `joy.o`. |
| [issue #300](https://github.com/Stephane-D/SGDK/issues/300) | open | Rescomp could detect duplicate frames in case of same sprite sheet with different colors | rescomp | low | low | Maintainer: detected within one animation row only | defer | Could reduce ROM for recoloured sprite sheets. Measure with a real asset first. |
| [issue #297](https://github.com/Stephane-D/SGDK/issues/297) | open | Heavy dependence on non-reproducible artifacts | repository | medium | low | Code: executables, jars and libraries are tracked | defer | The test build already rebuilds the libraries. Removing files would break Windows users. |
| [issue #294](https://github.com/Stephane-D/SGDK/issues/294) | open | add commands to Makefile: init, vendor, install | build | low | low | Report | decline | Project scaffolding is outside the purpose. |
| [issue #248](https://github.com/Stephane-D/SGDK/issues/248) | open | Error building with Eclipse | IDE | none | low | Report with a workaround | decline | Eclipse setup. |
| [issue #140](https://github.com/Stephane-D/SGDK/issues/140) | open | memmove implementation | string | low | low | Code: no `memmove` | defer | Easy to add. No cost to games that do not call it, to be confirmed by `compare`. |
| [issue #105](https://github.com/Stephane-D/SGDK/issues/105) | open | Separate the library and the toolchain | repository | medium | low | Code: external toolchains supported | defer | Splitting repositories is not needed for the fork. See #297. |
| [issue #101](https://github.com/Stephane-D/SGDK/issues/101) | open | Customizable sprite loop frames | sprites, rescomp | low | low | Code: loop index is always 0 | defer | A feature. Needs a resource syntax change. |
| [issue #95](https://github.com/Stephane-D/SGDK/issues/95) | open | SGDK with Netbeans | IDE | none | low | Report | decline | NetBeans setup. |
| [issue #87](https://github.com/Stephane-D/SGDK/issues/87) | open | Tutorials for working with 3D? | documentation | none | low | Report | decline | Tutorials for 3D. |
| [issue #68](https://github.com/Stephane-D/SGDK/issues/68) | open | Rescomp : Equivalence table out of Rescomp's similar tiles optimization ? | rescomp | low | low | Report | defer | Tool convenience. |
| [issue #24](https://github.com/Stephane-D/SGDK/issues/24) | open | Feature request: VDP_drawNum() & VDP_drawNumBG() | vdp | low | low | Code: `VDP_drawNum` and `VDP_drawNumBG` exist | already covered | Nothing to do. |
| [issue #23](https://github.com/Stephane-D/SGDK/issues/23) | open | Feature request: add JASC-PAL palette support to rescomp | rescomp | low | low | Code: no JASC palette support | defer | Tool convenience. |
| [issue #15](https://github.com/Stephane-D/SGDK/issues/15) | open | Makefile supporting variable overriding for tools. | build | low | low | Code: overridable outside Windows | already covered | Windows tools are fixed on purpose. |
| [issue #5](https://github.com/Stephane-D/SGDK/issues/5) | open | Basic Tutorial outdated. | documentation | none | low | Report | decline | Tutorial. |

## Notes on reproduction

- [#326]: not reproduced in Genesis Plus GX on 2026-12-28. With a pad on port 1
  and a Team Player enabled on port 2, all five controllers report the right type
  and buttons (`joy-pad-and-teamplayer` case). The report used BlastEm. Hardware
  was not checked.
