# Testing

Status: phase 1 of [PLAN.md](../PLAN.md) (reproducible build). Size reports,
and emulator checks are not implemented yet.

## Prerequisites

- Git, GNU make, Python 3.
- Docker with a running daemon. The first run needs network access to build the
  toolchain image. SGDK and the fixtures are then built without network access.

## Commands

Run from the repository root.

```sh
make -f tests/Makefile test
make -f tests/Makefile test PLATFORM=linux/amd64   # choose the Docker platform
```

`test` builds the SDK libraries and both fixtures twice from clean directories
and fails if any output differs.

| Fixture | Contents |
| --- | --- |
| `minimal` | Initializes SGDK and waits for VBlank. |
| `text` | The same source with `FIXTURE_TEXT`, which draws one line of text. |

GitHub Actions runs `test` on pushes and pull requests
([test.yml](../.github/workflows/test.yml)) and uploads the report, the first
build and the logs as the `build-report` artifact.

## Inputs and outputs

Only files that Git tracks or does not ignore are copied to the build. Outputs
are in `tests/out/`:

| Path | Contents |
| --- | --- |
| `build-report.json` | Status, revision, tool versions, input and output hashes, differences. |
| `build1/`, `build2/` | ROM, ELF and symbols per fixture, plus both libraries. |
| `image.log`, `build1.log`, `build2.log` | Full command output. |

The report status is `passed`, `failed` or `unavailable`. The script exits with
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

- `unavailable`: start Docker, then check `tests/out/image.log`. If a pinned
  package is no longer in the Ubuntu archive, update the version in
  [the Dockerfile](../tests/docker/Dockerfile) and record a new baseline.
- `failed` with `command failed`: check `tests/out/build1.log` or `build2.log`.
- `failed` with differing files: compare the files under `build1/` and `build2/`.
