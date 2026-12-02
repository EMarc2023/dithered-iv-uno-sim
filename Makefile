# Developer entry points. Run `make help` for the list.
# ruff, clang-format and clang-tidy come from .venv (made by `make setup`, versions pinned in uv.lock).
# g++, python3, uv and cppcheck are system tools, see "Prerequisites" in README.md. `make doctor` checks them.

export PATH := $(CURDIR)/.venv/bin:$(PATH)

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Itest/mock
BUILD    := build

# Unit tests: every test/unit/test_*.cpp is built and run.
CPP_TEST_SRCS := $(wildcard test/unit/test_*.cpp)
CPP_TESTS     := $(basename $(notdir $(CPP_TEST_SRCS)))

# Host simulations: test/simulations/sim_*.cpp (sim.cpp, the firmware table, is covered by test_firmware).
SIMS := $(patsubst test/simulations/sim_%.cpp,%,$(wildcard test/simulations/sim_*.cpp))

# Shared model headers and the firmware sources that tests depend on.
MODEL_HEADERS := $(wildcard test/simulations/*.h)
FIRMWARE_SRCS := src/main.cpp src/temperature.h $(wildcard test/mock/*.h)

CPP_FORMAT := $(wildcard src/*.cpp src/*.h test/simulations/*.cpp test/simulations/*.h test/mock/*.h test/unit/*.cpp test/unit/*.h)
# clang-tidy needs the Arduino mocks only for files that include src/main.cpp.
TIDY_MOCK  := src/main.cpp test/simulations/sim.cpp test/unit/test_firmware.cpp
TIDY_PLAIN := $(filter-out $(TIDY_MOCK),$(wildcard test/simulations/sim_*.cpp test/unit/test_*.cpp))
PY_FILES   := test

.PHONY: help setup doctor test test-cpp test-sims test-py lint lint-cpp lint-py format format-check clean

help:
	@echo "make doctor        check that the required tools are installed"
	@echo "make setup         create .venv with the pinned lint tools (uv sync)"
	@echo "make test          run C++ unit tests, simulation regression check and Python tests"
	@echo "make test-sims     rerun every simulation and compare its CSVs with test/plots/"
	@echo "make lint          run clang-tidy, cppcheck and ruff"
	@echo "make format        reformat C++ and Python with clang-format and ruff"
	@echo "make format-check  fail if any file needs formatting"
	@echo "make clean         remove build output"

setup:
	uv sync --locked

# Report every missing tool at once, with the command that installs it on Ubuntu.
doctor:
	@missing=0; \
	check() { if command -v "$$1" > /dev/null; then echo "ok       $$1"; else echo "MISSING  $$1  ->  $$2"; missing=1; fi; }; \
	check g++ "sudo apt install g++"; \
	check python3 "sudo apt install python3"; \
	check make "sudo apt install make"; \
	check cppcheck "sudo apt install cppcheck"; \
	check uv "curl -LsSf https://astral.sh/uv/install.sh | sh   (or: pipx install uv)"; \
	check ruff "make setup"; \
	check clang-format "make setup"; \
	check clang-tidy "make setup"; \
	exit $$missing

# ---- tests -------------------------------------------------------------------------------------------
test: test-cpp test-sims test-py

test-cpp: $(addprefix $(BUILD)/,$(CPP_TESTS))
	@set -e; for t in $(CPP_TESTS); do echo "== $$t"; $(BUILD)/$$t; done

# Every unit test depends on the test framework header, the model headers, the firmware and the mocks.
$(BUILD)/test_%: test/unit/test_%.cpp test/unit/check.h $(MODEL_HEADERS) $(FIRMWARE_SRCS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ $<

# Regression check for the simulations: run each one in a scratch folder and require that the CSVs it writes
# are byte-identical to the committed ones in test/plots/. A simulation also fails if its own checks fail.
# The simulations write to ../plots, so the scratch folder mirrors the repo: simrun/simulations and simrun/plots.
$(BUILD)/sim_%: test/simulations/sim_%.cpp $(MODEL_HEADERS)
	@mkdir -p $(BUILD)
	$(CXX) -O2 -std=c++17 -Wall -Wextra -o $@ $<

test-sims: $(addprefix $(BUILD)/sim_,$(SIMS))
	@echo "== simulations: $(SIMS)"
	@rm -rf $(BUILD)/simrun && mkdir -p $(BUILD)/simrun/simulations $(BUILD)/simrun/plots
	@set -e; cd $(BUILD)/simrun/simulations; for s in $(SIMS); do ../../sim_$$s > /dev/null; done
	@set -e; for f in $(BUILD)/simrun/plots/*.csv; do \
		cmp -s $$f test/plots/$$(basename $$f) || { echo "STALE: test/plots/$$(basename $$f) differs from the simulation output"; exit 1; }; \
	done; echo "all simulation CSVs match test/plots/"

test-py:
	@echo "== python"
	@python3 -m unittest discover -s test/unit -p "test_*.py" > /dev/null

# ---- lint and format ---------------------------------------------------------------------------------
lint: lint-cpp lint-py

lint-cpp:
	clang-tidy --quiet $(TIDY_MOCK) -- -std=c++17 -Itest/mock
	clang-tidy --quiet $(TIDY_PLAIN) -- -std=c++17
	cppcheck --enable=warning,style,performance,portability --inline-suppr --std=c++17 -Itest/mock \
		--suppress='*:test/mock/*' --suppress=useStlAlgorithm --error-exitcode=1 -q src test/simulations test/unit

lint-py:
	ruff check $(PY_FILES)

format:
	clang-format -i $(CPP_FORMAT)
	ruff format $(PY_FILES)

format-check:
	clang-format --dry-run --Werror $(CPP_FORMAT)
	ruff format --check $(PY_FILES)

clean:
	rm -rf $(BUILD)
