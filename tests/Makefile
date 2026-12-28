# Test entry points. Run from the repository root: make -f tests/Makefile <target>
# See docs/testing.md.

PYTHON ?= python3

.PHONY: test

test:
	$(PYTHON) tests/runner/build.py $(if $(PLATFORM),--platform $(PLATFORM))
