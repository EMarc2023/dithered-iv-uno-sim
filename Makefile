# Developer entry points. Run `make help` for the list.
# Tools (ruff, clang-format, clang-tidy, cppcheck) come from .venv after `make setup`, or from the system PATH.

export PATH := $(CURDIR)/.venv/bin:$(PATH)

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Itest/mock
BUILD    := build

CPP_TESTS  := test_temperature test_firmware
CPP_FORMAT := src/main.cpp src/temperature.h test/unit/*.cpp test/unit/*.h
PY_FILES   := test

.PHONY: help setup test test-cpp test-py lint lint-cpp lint-py format format-check clean

help:
	@echo "make setup         create .venv and install the lint tools"
	@echo "make test          build and run all unit tests (C++ and Python)"
	@echo "make lint          run clang-tidy, cppcheck and ruff"
	@echo "make format        reformat C++ (src, test/unit) and Python with clang-format and ruff"
	@echo "make format-check  fail if any file needs formatting"
	@echo "make clean         remove build output"

setup:
	python3 -m venv .venv
	.venv/bin/pip install -q -r requirements-dev.txt

# ---- tests -------------------------------------------------------------------------------------------
test: test-cpp test-py

test-cpp: $(addprefix $(BUILD)/,$(CPP_TESTS))
	@set -e; for t in $(CPP_TESTS); do echo "== $$t"; $(BUILD)/$$t; done

# Every test depends on the firmware sources, the mocks and the test framework header.
$(BUILD)/test_%: test/unit/test_%.cpp test/unit/check.h src/main.cpp src/temperature.h $(wildcard test/mock/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ $<

test-py:
	@echo "== python"
	@python3 -m unittest discover -s test/unit -p "test_*.py" > /dev/null

# ---- lint and format ---------------------------------------------------------------------------------
lint: lint-cpp lint-py

lint-cpp:
	clang-tidy --quiet src/main.cpp test/unit/test_temperature.cpp test/unit/test_firmware.cpp -- -std=c++17 -Itest/mock
	cppcheck --enable=warning,style,performance,portability --inline-suppr --std=c++17 -Itest/mock \
		--suppress='*:test/mock/*' --error-exitcode=1 -q src test/unit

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
