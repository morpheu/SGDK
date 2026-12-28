# Working on this repository

This is a fork of [SGDK](https://github.com/Stephane-D/SGDK), a C SDK for the
Sega Mega Drive. The aim is smaller release ROMs without losing correctness,
compatibility or frame timing.

## Read first

- [SPEC.md](SPEC.md): requirements and fork policy.
- [PLAN.md](PLAN.md): phases and their exit checks.
- [docs/coding-guidelines.md](docs/coding-guidelines.md): rules for code changes.
- [docs/testing.md](docs/testing.md): commands, reports and troubleshooting.
- [docs/baseline.md](docs/baseline.md): reference values.
- [docs/upstream-inventory.md](docs/upstream-inventory.md): triage of upstream issues.
- [docs/differences.md](docs/differences.md): how the SDK differs from upstream.
- [docs/findings.md](docs/findings.md): observed problems not yet reproduced or fixed.

## Commands

```sh
make -f tests/Makefile test                    # host tests, reproducible build
make -f tests/Makefile regression              # reviewed sizes and emulator checks
make -f tests/Makefile size-report             # ROM and RAM by source and symbol
make -f tests/Makefile compare BASE=<commit>   # signed size deltas
```

## Rules

- English for all documentation and commit messages.
- Never update an expected value only to make a failing check pass.
- Keep game assets, commercial ROMs and private captures out of the repository.
- Report what was not verified.
