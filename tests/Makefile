# Test entry points. Run from the repository root: make -f tests/Makefile <target>
# See docs/testing.md.

PYTHON ?= python3
platform = $(if $(PLATFORM),--platform $(PLATFORM))

.PHONY: test test-host test-emulator regression size-report compare upstream-inventory samples benchmark test-manbow test-mister

test: test-host
	$(PYTHON) tests/runner/build.py $(platform)

test-host:
	$(PYTHON) -m unittest discover -s tests/runner

test-emulator:
	$(PYTHON) tests/runner/emulator.py $(platform)

regression:
	$(PYTHON) tests/runner/regression.py $(platform)

size-report:
	$(PYTHON) tests/runner/size.py report $(platform)

compare:
	$(if $(BASE),,$(error usage: make -f tests/Makefile compare BASE=<commit>))
	$(PYTHON) tests/runner/size.py compare --base $(BASE) $(if $(EXPECT_ZERO),--expect-zero) $(platform)

samples:
	$(PYTHON) tests/runner/samples.py $(platform)

benchmark:
	$(PYTHON) tests/runner/benchmark.py $(if $(BASE),--base $(BASE)) $(platform)

test-manbow:
	$(if $(and $(BASE),$(MANBOW_DIR)),,$(error usage: make -f tests/Makefile test-manbow BASE=<commit> MANBOW_DIR=<path> [SELF=1]))
	$(PYTHON) tests/runner/manbow.py --base $(BASE) --manbow $(MANBOW_DIR) $(if $(SELF),--self) $(if $(EXPECT_ZERO),--expect-zero) $(platform)

# Local only: it needs a MiSTer reachable over SSH and replaces its running core.
MISTER ?= root@mister

test-mister: test-emulator
	$(PYTHON) tests/runner/mister.py --host $(MISTER)

upstream-inventory:
	$(PYTHON) tests/runner/inventory.py
