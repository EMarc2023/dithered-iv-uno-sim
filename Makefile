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
MODEL_HEADERS := $(wildcard test/simulations/*.h test/assembly/*.h)
FIRMWARE_SRCS := src/main.cpp src/temperature.h $(wildcard test/mock/*.h)

# Generated files (test/assembly/ntc_table.h) are excluded: their format is fixed by the generator.
CPP_FORMAT := $(filter-out test/assembly/ntc_table.h,$(wildcard src/*.cpp src/*.h test/simulations/*.cpp test/simulations/*.h test/assembly/*.cpp test/assembly/*.h test/mock/*.h test/unit/*.cpp test/unit/*.h))
# clang-tidy needs the Arduino mocks only for files that include src/main.cpp.
TIDY_MOCK  := src/main.cpp test/simulations/sim.cpp test/unit/test_firmware.cpp
TIDY_PLAIN := $(filter-out $(TIDY_MOCK),$(wildcard test/simulations/sim_*.cpp test/assembly/*.cpp test/unit/test_*.cpp))
PY_FILES   := test .kiro/scripts

ASM_DIR := test/assembly

.PHONY: help setup doctor test test-cpp test-sims test-tables test-asm tables test-py lint lint-cpp lint-py format format-check clean

help:
	@echo "make doctor        check that the required tools are installed"
	@echo "make setup         create .venv with the pinned lint tools (uv sync)"
	@echo "make test          run C++ unit tests, simulation regression check and Python tests"
	@echo "make test-sims     rerun every simulation and compare its CSVs with test/plots/"
	@echo "make tables        regenerate the NTC table for the assembly routine"
	@echo "make test-asm      assemble the AVR routines and run them on simavr against the C++ references"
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
	check avr-gcc "sudo apt install gcc-avr binutils-avr avr-libc"; \
	check simavr "sudo apt install simavr libsimavr-dev"; \
	if [ -f /usr/include/simavr/sim_avr.h ]; then echo "ok       libsimavr-dev headers"; else echo "MISSING  libsimavr-dev headers  ->  sudo apt install libsimavr-dev"; missing=1; fi; \
	check uv "curl -LsSf https://astral.sh/uv/install.sh | sh   (or: pipx install uv)"; \
	check ruff "make setup"; \
	check clang-format "make setup"; \
	check clang-tidy "make setup"; \
	exit $$missing

# ---- tests -------------------------------------------------------------------------------------------
test: test-cpp test-sims test-tables test-asm test-py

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

# The NTC table for the assembly routine is generated from analog_models.h. Regenerate it after changing the
# NTC model or the table design, and commit the result. test-tables fails if the committed files are stale.
$(BUILD)/gen_ntc_table: $(ASM_DIR)/gen_ntc_table.cpp test/simulations/analog_models.h
	@mkdir -p $(BUILD)
	$(CXX) -std=c++17 -Wall -Wextra -o $@ $<

tables: $(BUILD)/gen_ntc_table
	$(BUILD)/gen_ntc_table $(ASM_DIR)

test-tables: $(BUILD)/gen_ntc_table
	@rm -rf $(BUILD)/tables && mkdir -p $(BUILD)/tables
	@$(BUILD)/gen_ntc_table $(BUILD)/tables > /dev/null
	@for f in ntc_table.inc ntc_table.h; do \
		cmp -s $(BUILD)/tables/$$f $(ASM_DIR)/$$f || { echo "STALE: $(ASM_DIR)/$$f differs from the generator output (run make tables)"; exit 1; }; \
	done; echo "NTC table files are up to date"

# AVR assembly: assemble for the ATmega328P (avr-gcc), then run the routines on simulated hardware (simavr) and
# compare with the C++ references. Each test stub must be linked first so it lands at address 0.
$(BUILD)/ntc.elf: $(ASM_DIR)/ntc_test_stub.S $(ASM_DIR)/ntc_lookup.S $(ASM_DIR)/ntc_table.inc
	@mkdir -p $(BUILD)
	avr-gcc -mmcu=atmega328p -nostdlib -I$(ASM_DIR) -o $@ $(ASM_DIR)/ntc_test_stub.S $(ASM_DIR)/ntc_lookup.S

$(BUILD)/adc.elf: $(ASM_DIR)/adc_test_stub.S $(ASM_DIR)/adc_oversample.S
	@mkdir -p $(BUILD)
	avr-gcc -mmcu=atmega328p -nostdlib -I$(ASM_DIR) -o $@ $(ASM_DIR)/adc_test_stub.S $(ASM_DIR)/adc_oversample.S

$(BUILD)/tick.elf: $(ASM_DIR)/timer_tick.S
	@mkdir -p $(BUILD)
	avr-gcc -mmcu=atmega328p -nostdlib -I$(ASM_DIR) -o $@ $<

$(BUILD)/itime.elf: $(ASM_DIR)/instr_timing.S
	@mkdir -p $(BUILD)
	avr-gcc -mmcu=atmega328p -nostdlib -I$(ASM_DIR) -o $@ $<

$(BUILD)/blink.elf: $(ASM_DIR)/blink.S
	@mkdir -p $(BUILD)
	avr-gcc -mmcu=atmega328p -nostdlib -I$(ASM_DIR) -o $@ $<

$(BUILD)/cycles_harness: $(ASM_DIR)/cycles_harness.cpp
	@mkdir -p $(BUILD)
	$(CXX) -std=c++17 -Wall -Wextra -o $@ $< -lsimavr

$(BUILD)/ntc_harness: $(ASM_DIR)/ntc_harness.cpp $(ASM_DIR)/ntc_fixed.h $(ASM_DIR)/ntc_table.h
	@mkdir -p $(BUILD)
	$(CXX) -std=c++17 -Wall -Wextra -I$(ASM_DIR) -o $@ $< -lsimavr

$(BUILD)/adc_harness: $(ASM_DIR)/adc_harness.cpp $(ASM_DIR)/adc_oversample_ref.h test/simulations/analog_models.h
	@mkdir -p $(BUILD)
	$(CXX) -std=c++17 -Wall -Wextra -I$(ASM_DIR) -o $@ $< -lsimavr

$(BUILD)/tick_harness: $(ASM_DIR)/tick_harness.cpp test/simulations/sampling_model.h test/simulations/timer_model.h
	@mkdir -p $(BUILD)
	$(CXX) -std=c++17 -Wall -Wextra -I$(ASM_DIR) -o $@ $< -lsimavr

test-asm: $(BUILD)/ntc.elf $(BUILD)/ntc_harness $(BUILD)/adc.elf $(BUILD)/adc_harness $(BUILD)/tick.elf $(BUILD)/tick_harness $(BUILD)/itime.elf $(BUILD)/blink.elf $(BUILD)/cycles_harness
	@echo "== assembly on simavr (ATmega328P): ntc_lookup"
	@$(BUILD)/ntc_harness $(BUILD)/ntc.elf
	@echo "== assembly on simavr (ATmega328P): adc_oversample64"
	@$(BUILD)/adc_harness $(BUILD)/adc.elf
	@echo "== assembly on simavr (ATmega328P): Timer1 tick and millis() polling (about 15 s)"
	@$(BUILD)/tick_harness $(BUILD)/tick.elf
	@echo "== assembly on simavr (ATmega328P): clock cycles per instruction and the blink example"
	@$(BUILD)/cycles_harness $(BUILD)/itime.elf $(BUILD)/blink.elf

test-py:
	@echo "== python"
	@python3 -m unittest discover -s test/unit -p "test_*.py" > /dev/null

# ---- lint and format ---------------------------------------------------------------------------------
lint: lint-cpp lint-py

lint-cpp:
	clang-tidy --quiet $(TIDY_MOCK) -- -std=c++17 -Itest/mock
	clang-tidy --quiet $(TIDY_PLAIN) -- -std=c++17
	cppcheck --enable=warning,style,performance,portability --inline-suppr --std=c++17 -Itest/mock \
		--suppress='*:test/mock/*' --suppress=useStlAlgorithm --error-exitcode=1 -q src test/simulations test/assembly test/unit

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
