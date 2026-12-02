# Requirements Document: AVR assembly learning environment (simavr)

> **Retrospective document.** Written on 2026-12-03 from the existing code, tests and READMEs. The environment was built step by step in conversation, not from this spec. Each criterion carries one status: **[Implemented]**, **[Partially implemented]** or **[Planned]**, with evidence. **Nothing has been flashed to a real chip.** Every cycle count, timing and result comes from the simavr simulator.

## Introduction
A place to write, run and check AVR assembly for the ATmega328P (the Uno's chip), with the goal of validating the project's C++ models: if the integer routine that would run on the chip disagrees with the floating-point model, one of them is wrong. It consists of assembly programs, C++ references, simavr harnesses, `make` targets, and documentation of the chip.

## Glossary
- **simavr:** an AVR simulator (version 1.6 here) with a C library, `libsimavr`, that a C++ program can drive.
- **Harness:** a C++ program that loads an ELF file into a simulated ATmega328P, sets registers and pins, steps the core, and checks results.
- **Stub:** a tiny assembly file linked first so its code sits at flash address 0 and calls the routine under test.
- **Reference:** a C++ implementation of the same algorithm, bit for bit.
- **ABI:** the `avr-gcc` calling convention for registers.

## Requirements

### Requirement 1: Build and run assembly programs
**User Story:** As a learner, I want one command to assemble and run my programs on a simulated ATmega328P, so that I can see them work without hardware.

#### Acceptance Criteria
1.1 THE SYSTEM SHALL assemble and link each program with `avr-gcc -mmcu=atmega328p -nostdlib`, with the C preprocessor enabled (`.S` files). **[Implemented]** Evidence: `Makefile` (targets building `build/*.elf`), `test/assembly/README.md`.

1.2 WHEN `make test-asm` is run, THE SYSTEM SHALL build every program and harness and run every harness, failing if any check fails. **[Implemented]** Evidence: `Makefile` target `test-asm`.

1.3 WHEN a required tool is missing, THE SYSTEM SHALL name it and its install command (`make doctor`). **[Implemented]** Evidence: `Makefile` target `doctor`, `.kiro/scripts/session-check.sh`.

1.4 THE SYSTEM SHALL document the commands to assemble, disassemble, list symbols, size, run and make a hex file, with a complete working example. **[Implemented]** Evidence: `README.md` ("Programming it in assembly"), `test/assembly/blink.S`, `test/unit/test_docs.py` (runs the documented commands and checks the stated size).

### Requirement 2: Check routines against references on the simulated chip
**User Story:** As a learner, I want each routine compared with a trusted calculation, so that I know it is correct.

#### Acceptance Criteria
2.1 THE SYSTEM SHALL run the NTC lookup for every one of the 1024 ADC codes and require the result to equal the C++ reference. **[Implemented]** Evidence: `test/assembly/ntc_lookup.S`, `ntc_harness.cpp`, `ntc_fixed.h`.

2.2 THE SYSTEM SHALL run the 64-sample dithered ADC reading over a 401-point sweep and require the sum and the dither sequence to equal the C++ reference, and the error statistics to agree with the model. **[Implemented]** Evidence: `test/assembly/adc_oversample.S`, `adc_harness.cpp`, `adc_oversample_ref.h`.

2.3 THE SYSTEM SHALL run the Timer1 tick and a `millis()` polling loop with an interrupt vector table, and compare the timing with the arithmetic and sampling models. **[Implemented]** Evidence: `test/assembly/timer_tick.S`, `tick_harness.cpp`.

2.4 THE SYSTEM SHALL check, after every call, that registers r2 to r17, r28, r29 and the stack pointer are unchanged and that r1 is zero. **[Implemented]** Evidence: `test/assembly/ntc_harness.cpp`.

2.5 THE SYSTEM SHALL fail on an unexpected interrupt. **[Implemented]** Evidence: trap vector in `test/assembly/timer_tick.S`, check in `tick_harness.cpp`.

### Requirement 3: Clock cycles
**User Story:** As a learner, I want the cost of each instruction in clock cycles, checked, so that I can count time exactly.

#### Acceptance Criteria
3.1 THE SYSTEM SHALL run one instruction of each of 34 kinds (37 cases, with branches and skips taken and not taken) and require simavr's cycle count to equal the datasheet count. **[Implemented]** Evidence: `test/assembly/instr_timing.S`, `test/assembly/cycles_harness.cpp`.

3.2 THE SYSTEM SHALL include a program that toggles a pin using only counted loops, with its period worked out by hand (128 x 62500 + 132 = 8,000,132 cycles) and measured exactly. **[Implemented]** Evidence: `test/assembly/blink.S`, `test/assembly/cycles_harness.cpp`.

3.3 THE SYSTEM SHALL measure the interrupt response time and the wake-up time from sleep. **[Planned]** Not done. The datasheet value of 4 cycles for response is quoted but not measured separately; the measured interrupt-to-interrupt jitter was 2 cycles.

### Requirement 4: Honest handling of simavr's differences from the chip
**User Story:** As a learner, I want to know where the simulator and the real chip differ, so that I do not trust a number I should not.

#### Acceptance Criteria
4.1 THE SYSTEM SHALL bypass simavr's ADC arithmetic (whole millivolts, `mV x 1023 / vref`, truncated) by choosing the input millivolts that make simavr return the code the project's model gives, and SHALL state that simavr cannot validate the ADC rounding model. **[Implemented]** Evidence: `test/assembly/adc_harness.cpp`, `test/assembly/README.md` ("Limits to know about").

4.2 THE SYSTEM SHALL avoid `sbi` on a PINx register for marking pins, because simavr also toggles other high pins, and SHALL document this. **[Implemented]** Evidence: `test/assembly/timer_tick.S`, `test/assembly/README.md`.

4.3 THE SYSTEM SHALL replace simavr's real-time sleep with a no-op in the harnesses. **[Implemented]** Evidence: `test/assembly/tick_harness.cpp`, `test/assembly/cycles_harness.cpp`.

4.4 THE SYSTEM SHALL stop programs on a fixed address, because `BREAK` does nothing without a debugger. **[Implemented]** Evidence: `test/assembly/ntc_test_stub.S`, `adc_test_stub.S`, the layout checks in the harnesses.

4.5 THE SYSTEM SHALL state that the datasheet cycle counts are for the ATmega328P's 16-bit program counter, and that the simulated clock is exactly 16 MHz. **[Implemented]** Evidence: `test/assembly/README.md`, `README.md` ("Clock and clock cycles").

### Requirement 5: Teaching material on the chip
**User Story:** As a learner, I want the chip's layout, registers and clock explained next to the code.

#### Acceptance Criteria
5.1 THE SYSTEM SHALL document the ATmega328P's pins, memory map, peripherals, and 42 registers with data address, I/O address, width and bit names, in `README.md`. **[Implemented]** Evidence: `README.md` ("The microcontroller: ATmega328P").

5.2 THE SYSTEM SHALL check every register address, width and bit position in those tables against the `avr-gcc` header. **[Implemented]** Evidence: `test/unit/test_docs.py` (`TestRegisterTables`).

5.3 THE SYSTEM SHALL show the ATmega328P in the wiring diagram, the schematic and the block diagram. **[Implemented]** Evidence: `README.md` ("Wiring diagram").

### Requirement 6: Real hardware
**User Story:** As the owner, I want to run an assembly program on a real Uno, so that the simulated results are confirmed.

#### Acceptance Criteria
6.1 WHEN `blink.S` is converted to an Intel hex file and uploaded with `avrdude -c arduino`, THE SYSTEM SHALL blink the on-board LED with the period computed in `blink.S`. **[Planned]** The commands are documented. They have not been run: there was no board and `avrdude` is not installed.

6.2 THE SYSTEM SHALL have at least one result of the simulator compared with the same program on a board (for example the blink period or the Timer1 tick measured with a logic analyser). **[Planned]** Not done.

### Requirement 7: Further routines
**User Story:** As a learner, I want more exercises that follow the same pattern.

#### Acceptance Criteria
7.1 THE SYSTEM SHALL add further routines, each with a C++ reference and a harness. **[Planned]** Candidates only, not started and not committed to: 1-Wire bit-banging for the DS18B20 (cycle-exact timing), the Dallas CRC-8, fixed-point conversion of a DS18B20 value to text, and sleep and wake-up with the watchdog timer.

7.2 THE SYSTEM SHALL automate the check that each harness reports deliberately broken programs. **[Planned]** The checks (27 deliberate breaks across the four harnesses: 7 for the NTC routine, 10 for the dither routine, 8 for the Timer1 program and 2 for the cycle harness) were run by hand during development, and no script or record of them is in the repository. See `.kiro/specs/verification-and-tooling/tasks.md`.
