# FR_Math - Fixed Radix Math Library Makefile
# @author M A Chatterjee <deftio [at] deftio [dot] com>

# Compiler configuration
CC ?= gcc
CXX ?= g++

# Flags passed in by the caller (environment or command line), e.g.
#   CFLAGS="-m32" CXXFLAGS="-m32" make test         (32-bit build)
#   CFLAGS="-fsanitize=address,undefined" ...       (sanitizers)
# The CFLAGS/CXXFLAGS assignments below used to override these silently,
# and the library objects never used CFLAGS at all. They are captured
# here and added to every compile and link line via CC/CXX.
USER_CFLAGS   := $(CFLAGS)
USER_CXXFLAGS := $(CXXFLAGS)
override CC  := $(CC) $(USER_CFLAGS)
override CXX := $(CXX) $(USER_CXXFLAGS)
AR = ar
SIZE = size

# Directories
SRC_DIR = src
TEST_DIR = tests
EXAMPLES_DIR = examples
EXAMPLE_DIR = examples
BUILD_DIR = build
COV_DIR = coverage

# Compiler flags — full warnings, fail on any warning
# LIB_WARN: strictest for library source (includes -Wconversion -Wpedantic)
# CFLAGS:   for tests/examples (no -Wconversion/-Wpedantic — macro casts are intentional)
LIB_WARN = -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror
# (override: caller flags are in USER_CFLAGS/USER_CXXFLAGS, see above)
override CFLAGS   = -I$(SRC_DIR) -Wall -Wextra -Wshadow -Werror -Os
override CXXFLAGS = $(CFLAGS)
TEST_FLAGS = -ftest-coverage -fprofile-arcs
LDFLAGS = -lm

# Source files
HEADERS = $(SRC_DIR)/FR_defs.h $(SRC_DIR)/FR_math.h $(SRC_DIR)/FR_math_2D.h

# Default target — print help
.PHONY: help
help:
	@echo "FR_Math — Fixed Radix Math Library"
	@echo ""
	@echo "Usage: make <target>"
	@echo ""
	@echo "Build targets:"
	@echo "  all              Build library and examples"
	@echo "  lib              Build library objects only"
	@echo "  examples         Build all example programs"
	@echo "  run-examples     Build and run all desktop examples"
	@echo ""
	@echo "Test targets:"
	@echo "  test             Run all tests"
	@echo "  test-s16-safe    Re-run crest-sensitive tests with FR_TRIG_S16_SAFE"
	@echo "  test-trig-crest  Run exact vs s16-safe crest example pair"
	@echo "  test-basic       Run basic tests"
	@echo "  test-comprehensive  Run comprehensive tests"
	@echo "  test-2d          Run 2D math tests"
	@echo "  test-overflow    Run overflow/saturation tests"
	@echo "  test-full        Run full coverage tests"
	@echo "  test-2d-complete Run 2D complete coverage tests"
	@echo "  test-tdd         Run TDD characterization tests"
	@echo "  test-arduino-compat  Run Arduino environment compatibility tests"
	@echo "  test-exhaustive  Every input in each function's test domain, radix 0..16"
	@echo "  test-exhaustive-s32  Also every s32 input at radix 16 (angle fns; minutes)"
	@echo "  test-shift       Run all tests with the shift-overflow checker (clang)"
	@echo "  test-print       Print/parse functions: every-input sweeps + seeded fuzz (~15 s)"
	@echo "  test-print-s32   Also every s32 input at radix 31 (~30 min)"
	@echo "  test-saturation  Radix-aware/saturating arithmetic, macros, high-radix transcendentals (~20 s)"
	@echo "  test-saturation-full  Also every s16 x s16 multiply at radix 0..16 (minutes)"
	@echo "  test-sketches    Build and run the Arduino sketches on the host"
	@echo "  check-docs       Check documented signatures against the headers (python3)"
	@echo "  fuzz             fuzz-print and fuzz-arith, FUZZ_TIME seconds each (clang + libFuzzer)"
	@echo "  fuzz-print       libFuzzer run on the print/parse functions"
	@echo "  fuzz-arith       libFuzzer run on arithmetic, macros, transcendentals and 2D"
	@echo ""
	@echo "Analysis targets:"
	@echo "  accuracy         Show accuracy summary table"
	@echo "  accuracy-showpeak  Show accuracy with peak inputs"
	@echo "  coverage         Generate coverage report (gcov)"
	@echo "  coverage-basic   Basic coverage info without lcov"
	@echo "  coverage-html    HTML coverage report (requires lcov)"
	@echo "  size-report      Multi-architecture size report (Docker)"
	@echo "  size-update      Size report + patch doc files"
	@echo "  size-simple      Size report for current platform"
	@echo "  codeql           CodeQL scan, same queries as GitHub code scanning (needs codeql CLI)"
	@echo "  codeql-extended  CodeQL with the security-extended suite"
	@echo ""
	@echo "Tools:"
	@echo "  tools            Build diagnostic tools"
	@echo "  trig-neighborhood  Build function neighborhood explorer"
	@echo ""
	@echo "Maintenance:"
	@echo "  clean            Remove build artifacts"
	@echo "  cleanall         Remove build artifacts and backups"

# Static analysis: the same CodeQL queries GitHub code scanning runs, on the
# files git would push. See scripts/codeql_local.sh.
.PHONY: codeql codeql-extended
codeql:
	@scripts/codeql_local.sh

codeql-extended:
	@scripts/codeql_local.sh --extended

.PHONY: all
all: dirs lib examples

# Create build directories and emit version string from FR_MATH_VERSION_HEX
.PHONY: dirs
dirs:
	@mkdir -p $(BUILD_DIR) $(COV_DIR)
	@RAW=$$(grep '#define FR_MATH_VERSION_HEX' $(SRC_DIR)/FR_math.h | awk '{print $$3}'); \
	 HEX=$$((RAW)); \
	 MAJ=$$(( (HEX >> 16) & 0xff )); \
	 MIN=$$(( (HEX >> 8)  & 0xff )); \
	 PAT=$$(( HEX & 0xff )); \
	 echo "$${MAJ}.$${MIN}.$${PAT}" > $(BUILD_DIR)/version.txt

# Build library
.PHONY: lib
lib: dirs $(BUILD_DIR)/FR_math.o $(BUILD_DIR)/FR_math_2D.o

$(BUILD_DIR)/FR_math.o: $(SRC_DIR)/FR_math.c $(HEADERS)
	$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os -c $< -o $@

$(BUILD_DIR)/FR_math_2D.o: $(SRC_DIR)/FR_math_2D.cpp $(HEADERS)
	$(CXX) -I$(SRC_DIR) $(LIB_WARN) -Os -c $< -o $@

# Build examples
.PHONY: examples
examples: dirs $(BUILD_DIR)/fr_example ex-basics ex-logexp ex-waveform ex-trig-crest ex-trig-accuracy

$(BUILD_DIR)/fr_example: $(EXAMPLE_DIR)/posix-example/FR_Math_Example1.cpp $(BUILD_DIR)/FR_math.o $(BUILD_DIR)/FR_math_2D.o
	$(CXX) $(CXXFLAGS) $^ $(LDFLAGS) -o $@

# Self-contained desktop examples (each has its own Makefile)
.PHONY: ex-basics ex-logexp ex-waveform ex-trig-crest ex-trig-accuracy run-examples

ex-basics:
	@$(MAKE) -C $(EXAMPLE_DIR)/fixed-point-basics

ex-logexp:
	@$(MAKE) -C $(EXAMPLE_DIR)/log-exp-curves

ex-waveform:
	@$(MAKE) -C $(EXAMPLE_DIR)/waveform-synth

ex-trig-crest:
	@$(MAKE) -C $(EXAMPLE_DIR)/trig-crest

ex-trig-accuracy:
	@if [ -f compare_lfm/libfixmath/libfixmath/fix16.h ]; then \
		$(MAKE) -C $(EXAMPLE_DIR)/trig-accuracy; \
	else \
		echo "Skipping trig-accuracy (libfixmath not found)"; \
	fi

run-examples: examples
	@echo ""; echo "=== fixed-point-basics ===" ; $(MAKE) -s -C $(EXAMPLE_DIR)/fixed-point-basics run
	@echo ""; echo "=== log-exp-curves ===" ;     $(MAKE) -s -C $(EXAMPLE_DIR)/log-exp-curves run
	@echo ""; echo "=== waveform-synth ===" ;     $(MAKE) -s -C $(EXAMPLE_DIR)/waveform-synth run
	@echo ""; echo "=== trig-crest ===" ;         $(MAKE) -s -C $(EXAMPLE_DIR)/trig-crest run
	@if [ -f compare_lfm/libfixmath/libfixmath/fix16.h ]; then \
		echo ""; echo "=== trig-accuracy ===" ; $(MAKE) -s -C $(EXAMPLE_DIR)/trig-accuracy run; \
	fi

# Build and run tests
.PHONY: test
test: dirs examples test-basic test-comprehensive test-2d test-overflow test-full test-2d-complete test-tdd test-arduino-compat test-trig-crest test-s16-safe test-exhaustive test-print test-saturation test-sketches test-no-sat test-int16 test-doc-examples

# Every-input accuracy tests (tests/test_exhaustive.c): each function is
# run on every input of its test domain at every radix 0..16 against a
# double-precision reference, with per-function error budgets. Built at
# -O2 without coverage flags (~20 s). The table is written to
# build/test_exhaustive_report.md; failures are also shown on the console.
.PHONY: test-exhaustive test-exhaustive-s32
test-exhaustive: $(BUILD_DIR)/test_exhaustive
	@echo "Running exhaustive accuracy tests..."
	@./$(BUILD_DIR)/test_exhaustive > $(BUILD_DIR)/test_exhaustive_report.md || \
	  { grep "FAIL" $(BUILD_DIR)/test_exhaustive_report.md; exit 1; }
	@tail -1 $(BUILD_DIR)/test_exhaustive_report.md
	@echo "Report written to $(BUILD_DIR)/test_exhaustive_report.md"

test-exhaustive-s32: $(BUILD_DIR)/test_exhaustive
	@echo "Running exhaustive accuracy tests, plus every s32 input at radix 16..."
	@./$(BUILD_DIR)/test_exhaustive --s32 > $(BUILD_DIR)/test_exhaustive_s32_report.md || \
	  { grep "FAIL" $(BUILD_DIR)/test_exhaustive_s32_report.md; exit 1; }
	@tail -1 $(BUILD_DIR)/test_exhaustive_s32_report.md

$(BUILD_DIR)/test_exhaustive: $(TEST_DIR)/test_exhaustive.c $(SRC_DIR)/FR_math.c $(HEADERS) | dirs
	$(CC) $(CFLAGS) -O2 $(TEST_DIR)/test_exhaustive.c $(SRC_DIR)/FR_math.c $(LDFLAGS) -o $@

# Saturation, radix and transcendental tests (tests/test_saturation.c):
# fr_mul, fr_mul_sat, fr_add_sat, fr_sub_sat, fr_neg_sat, fr_abs_sat,
# fr_div_sat and fr_rescale_sat against exact integer references at every
# radix 0..31; FR_CHRDX, FR_INT, FR_NUM and the pi constants; and the
# inverse trig, log and power functions at every input/output radix pair
# against <math.h> with measured budgets. -O2, no coverage flags (~20 s).
# test-saturation-full adds every s16 x s16 multiply at radix 0..16.
# When clang is available, also checks that FR_PI(r) with a runtime
# radix compiles to integer-only code.
.PHONY: test-saturation test-saturation-full
test-saturation: $(BUILD_DIR)/test_saturation
	@echo "Running saturation/radix tests..."
	@./$(BUILD_DIR)/test_saturation
	@if command -v clang >/dev/null 2>&1; then \
	  printf '#include "FR_math.h"\ns32 p(u16 r){return FR_PI(r)+FR_TWO_PI(r)+FR_HALF_PI(r)+FR_THREE_HALF_PI(r);}\n' | \
	  clang -x c -I$(SRC_DIR) -O1 -S -emit-llvm -o - - | grep -Eq '\b(double|float|fadd|fmul|sitofp|fptosi)\b' && \
	  { echo "  FAIL: FR_PI with a runtime radix emits floating point"; exit 1; } || \
	  echo "  FR_PI family with a runtime radix: integer-only code"; fi

test-saturation-full: $(BUILD_DIR)/test_saturation
	@echo "Running saturation/radix tests, plus every s16 x s16 multiply (minutes)..."
	@./$(BUILD_DIR)/test_saturation --full

$(BUILD_DIR)/test_saturation: $(TEST_DIR)/test_saturation.c $(TEST_DIR)/fr_arith_oracle.h $(SRC_DIR)/FR_math.c $(HEADERS) | dirs
	$(CC) $(CFLAGS) -O2 $(TEST_DIR)/test_saturation.c $(SRC_DIR)/FR_math.c $(LDFLAGS) -o $@

# Arduino sketches (examples/*/*.ino) built and run on the host with a
# small Arduino shim (tests/arduino_host.h), so a sketch that no longer
# compiles, or prints a wrong result, fails the build. The basic-math
# sketch must print a * b = 3700.
.PHONY: test-sketches
test-sketches: dirs
	@echo "Building and running Arduino sketches on the host..."
	@$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/sketch_FR_math.o
	@for f in $(EXAMPLES_DIR)/*/*.ino; do n=$$(basename $$f .ino); \
	  $(CXX) $(CXXFLAGS) -include $(TEST_DIR)/arduino_host.h -x c++ $$f -x none \
	    $(BUILD_DIR)/sketch_FR_math.o $(LDFLAGS) -o $(BUILD_DIR)/sketch_$$n || exit 1; \
	  ./$(BUILD_DIR)/sketch_$$n > $(BUILD_DIR)/sketch_$$n.out || exit 1; \
	  echo "  $$n: built and ran"; done
	@grep -q "a \* b = 3700" $(BUILD_DIR)/sketch_basic-math.out || \
	  { echo "  FAIL: basic-math did not print a * b = 3700"; exit 1; }
	@echo "  basic-math prints a * b = 3700: PASS"

# Conversion macros on a 16-bit-int target (AVR, MSP430): every check in
# tests/test_int16_macros.c is a compile-time assertion, so it is compiled
# for the host and, when $(AVR_CC) has an AVR target, for the ATmega328P.
# Through 2.0.13 I2FR(100, 12) was 16384 on the Uno. CI also runs it with
# avr-gcc.
AVR_CC ?= clang
.PHONY: test-int16
test-int16: dirs
	@echo "Checking conversion macros for 16-bit int..."
	@$(CC) -std=c99 -I$(SRC_DIR) $(LIB_WARN) $(TEST_DIR)/test_int16_macros.c -o $(BUILD_DIR)/test_int16_macros
	@./$(BUILD_DIR)/test_int16_macros
	@echo "  host: PASS"
	@if echo 'int x;' | $(AVR_CC) --target=avr -mmcu=atmega328p -ffreestanding -x c -fsyntax-only - 2>/dev/null; then \
	  $(AVR_CC) --target=avr -mmcu=atmega328p -ffreestanding -std=c99 -I$(SRC_DIR) $(LIB_WARN) \
	    -fsyntax-only $(TEST_DIR)/test_int16_macros.c && echo "  AVR (16-bit int): PASS"; \
	else echo "  AVR (16-bit int): NOT RUN, $(AVR_CC) has no AVR target (CI runs it with avr-gcc)"; fi

# Complete programs in the guides (scripts/run_doc_examples.py) built,
# run and their output checked; the HTML mirror must match the markdown.
.PHONY: test-doc-examples
test-doc-examples: dirs
	@echo "Building and running the guide examples..."
	@CXX="$(CXX)" python3 scripts/run_doc_examples.py $(BUILD_DIR)

# Documented signatures and call arities in docs/, pages/, README.md,
# llms.txt and agents.md checked against the headers
# (scripts/check_doc_signatures.py; needs python3).
.PHONY: check-docs
check-docs:
	@python3 scripts/check_doc_signatures.py

# Print and parse tests (tests/test_print.c): FR_printNumF/D/H, their
# _ctx forms and FR_numstr against an independent reference (exact libc
# printf, see tests/fr_print_oracle.h). Every radix 0..31 on every s16
# value and every s16 pattern in the top 16 bits, prec 0..12 truncated
# and rounded, then 2,000,000 seeded random cases. -O2, no coverage
# flags (~15 s). Reproduce a fuzz failure with
#   ./build/test_print --seed <seed printed with the failure>
.PHONY: test-print test-print-s32
test-print: $(BUILD_DIR)/test_print
	@echo "Running print/parse tests..."
	@./$(BUILD_DIR)/test_print

test-print-s32: $(BUILD_DIR)/test_print
	@./$(BUILD_DIR)/test_print --iters 0 --s32 31

$(BUILD_DIR)/test_print: $(TEST_DIR)/test_print.c $(TEST_DIR)/fr_print_oracle.h $(SRC_DIR)/FR_math.c $(HEADERS) | dirs
	$(CC) $(CFLAGS) -O2 $(TEST_DIR)/test_print.c $(SRC_DIR)/FR_math.c $(LDFLAGS) -o $@

# Coverage-guided fuzzing (tests/fuzz_print.c) with libFuzzer, ASan and
# UBSan. Needs a clang that ships libFuzzer: any Linux clang (Ubuntu:
# apt install clang libclang-rt-dev); on macOS Homebrew llvm, e.g.
#   make fuzz FUZZ_CC=/opt/homebrew/opt/llvm/bin/clang
# FUZZ_TIME is in seconds. The corpus is kept in build/fuzz_corpus; a
# failing input is saved as build/fuzz-crash-<hash> (replay it with
# ./build/fuzz_print <file>).
FUZZ_CC ?= clang
FUZZ_CXX ?= $(FUZZ_CC)++
FUZZ_TIME ?= 60
FUZZ_FLAGS = -g -O1 -fsanitize=fuzzer,address,undefined -fno-sanitize=shift-base \
             -fno-sanitize-recover=all
.PHONY: fuzz fuzz-print fuzz-arith
fuzz: fuzz-print fuzz-arith

# Coverage-guided fuzzing of the 2.1.0 arithmetic, conversion macros,
# high-radix transcendental paths and the 2D matrix class
# (tests/fuzz_arith.cpp), with the same flags. Corpus in
# build/fuzz_arith_corpus; a failing input is saved as
# build/fuzz-arith-crash-<hash> (replay: ./build/fuzz_arith <file>).
fuzz-arith: dirs
	$(FUZZ_CC) -I$(SRC_DIR) $(FUZZ_FLAGS) -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/fuzz_arith_FR_math.o
	$(FUZZ_CXX) -I$(SRC_DIR) -I$(TEST_DIR) $(FUZZ_FLAGS) $(TEST_DIR)/fuzz_arith.cpp $(SRC_DIR)/FR_math_2D.cpp \
	  $(BUILD_DIR)/fuzz_arith_FR_math.o -lm -o $(BUILD_DIR)/fuzz_arith
	@mkdir -p $(BUILD_DIR)/fuzz_arith_corpus
	./$(BUILD_DIR)/fuzz_arith -max_total_time=$(FUZZ_TIME) -print_final_stats=1 \
	  -artifact_prefix=$(BUILD_DIR)/fuzz-arith- $(BUILD_DIR)/fuzz_arith_corpus

fuzz-print: dirs
	$(FUZZ_CC) -I$(SRC_DIR) $(FUZZ_FLAGS) $(TEST_DIR)/fuzz_print.c $(SRC_DIR)/FR_math.c -lm -o $(BUILD_DIR)/fuzz_print
	@mkdir -p $(BUILD_DIR)/fuzz_corpus
	./$(BUILD_DIR)/fuzz_print -max_total_time=$(FUZZ_TIME) -print_final_stats=1 \
	  -artifact_prefix=$(BUILD_DIR)/fuzz- $(BUILD_DIR)/fuzz_corpus

# Shift-overflow check (clang): every suite rebuilt with -fsanitize=shift
# and the handler in tests/ubsan_shift_check.c, which accepts in-range
# shifts of negative values (the library's arithmetic-shift convention)
# and aborts on any shift that overflows its type or has a bad exponent.
# The stock shift-base check cannot be used: it rejects every negative
# shift, and reports only the first problem per source line.
SHIFT_TMP ?= /tmp/fr_math_shift_check
SHIFT_FLAGS = -fsanitize=shift -fsanitize-recover=shift -fno-sanitize-link-runtime \
              -Wno-unused-command-line-argument -Wl,$(SHIFT_TMP)/ubsan_shift_check.o -g
.PHONY: test-shift
test-shift:
	@mkdir -p $(SHIFT_TMP)
	clang -O1 -c $(TEST_DIR)/ubsan_shift_check.c -o $(SHIFT_TMP)/ubsan_shift_check.o
	$(MAKE) clean
	CC=clang CXX=clang++ CFLAGS="$(SHIFT_FLAGS)" CXXFLAGS="$(SHIFT_FLAGS)" $(MAKE) test

# Exact vs s16-safe crest demo pair (examples/trig-crest).
.PHONY: test-trig-crest
test-trig-crest: ex-trig-crest
	@echo "Running trig-crest examples (exact + FR_TRIG_S16_SAFE)..."
	@$(EXAMPLE_DIR)/trig-crest/trig_crest_exact
	@$(EXAMPLE_DIR)/trig-crest/trig_crest_s16_safe
	@echo "  trig-crest: PASS"

# FR_NO_SAT build: the library at strict warnings without the six optional
# _sat functions, linked with the 2D module (which keeps using fr_mul_sat).
# nm confirms the six are absent from the object.
.PHONY: test-no-sat
test-no-sat: dirs
	@echo "Checking the FR_NO_SAT build..."
	@$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os -DFR_LEAN -DFR_NO_PRINT -DFR_NO_SAT \
	  -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/FR_math_lean_nosat.o
	@$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os -DFR_NO_SAT \
	  -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/FR_math_nosat.o
	@$(CXX) -I$(SRC_DIR) $(LIB_WARN) -Os -DFR_NO_SAT \
	  -c $(SRC_DIR)/FR_math_2D.cpp -o $(BUILD_DIR)/FR_math_2D_nosat.o
	@if nm $(BUILD_DIR)/FR_math_nosat.o $(BUILD_DIR)/FR_math_lean_nosat.o | grep -E 'fr_(add|sub|neg|abs|div|rescale)_sat'; then \
	  echo "  FAIL: FR_NO_SAT left optional _sat functions in the object"; exit 1; fi
	@$(CXX) $(CXXFLAGS) -DFR_NO_SAT $(TEST_DIR)/test_no_sat.cpp \
	  $(BUILD_DIR)/FR_math_nosat.o $(BUILD_DIR)/FR_math_2D_nosat.o $(LDFLAGS) \
	  -o $(BUILD_DIR)/test_no_sat
	@./$(BUILD_DIR)/test_no_sat

# Crest-sensitive suites rebuilt with FR_TRIG_S16_SAFE (s16-safe crest).
# No coverage flags — keep .gcda files belonging to the default-crest suite.
.PHONY: test-s16-safe
test-s16-safe: dirs
	@echo "Running crest-sensitive tests with -DFR_TRIG_S16_SAFE..."
	@$(CC) $(CFLAGS) -DFR_TRIG_S16_SAFE \
	  $(TEST_DIR)/test_full_coverage.c $(SRC_DIR)/FR_math.c $(LDFLAGS) \
	  -o $(BUILD_DIR)/test_full_s16_safe
	@$(CC) $(CFLAGS) -DFR_TRIG_S16_SAFE \
	  $(TEST_DIR)/test_overflow_saturation.c $(SRC_DIR)/FR_math.c $(LDFLAGS) \
	  -o $(BUILD_DIR)/test_overflow_s16_safe
	@./$(BUILD_DIR)/test_full_s16_safe
	@./$(BUILD_DIR)/test_overflow_s16_safe
	@echo "  FR_TRIG_S16_SAFE suites: PASS"

.PHONY: test-tdd
test-tdd: $(BUILD_DIR)/test_tdd
	@echo "Running TDD characterization tests..."
	@./$(BUILD_DIR)/test_tdd > $(BUILD_DIR)/test_tdd_report.md
	@echo "Report written to $(BUILD_DIR)/test_tdd_report.md"

$(BUILD_DIR)/test_tdd: $(TEST_DIR)/test_tdd.cpp $(SRC_DIR)/FR_math.c $(SRC_DIR)/FR_math_2D.cpp
	$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os $(TEST_FLAGS) -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/test_tdd_FR_math.o
	$(CXX) -I$(SRC_DIR) $(LIB_WARN) -Os $(TEST_FLAGS) -c $(SRC_DIR)/FR_math_2D.cpp -o $(BUILD_DIR)/test_tdd_FR_math_2D.o
	$(CXX) $(CXXFLAGS) $(TEST_FLAGS) $(TEST_DIR)/test_tdd.cpp $(BUILD_DIR)/test_tdd_FR_math.o $(BUILD_DIR)/test_tdd_FR_math_2D.o $(LDFLAGS) -o $@

# Arduino environment compatibility (issue #11): compile-matrix simulating
# Arduino cores with and without USBAPI.h's u8/u16 typedefs, plus a runtime
# type-size check.  ARDUINO=10813 mimics the IDE-defined version macro.
ARDUINO_SIM = -DARDUINO=10813
.PHONY: test-arduino-compat
test-arduino-compat: dirs
	@echo "Running Arduino compatibility tests (issue #11)..."
	@$(CXX) -x c++ $(CFLAGS) $(ARDUINO_SIM) -DARDUINO_ARCH_ESP32 -fsyntax-only $(TEST_DIR)/test_arduino_compat.c
	@echo "  compile C++ ESP32-style core (no USBAPI typedefs): PASS"
	@$(CXX) -x c++ $(CFLAGS) $(ARDUINO_SIM) -DFR_TEST_USBAPI_FIRST -fsyntax-only $(TEST_DIR)/test_arduino_compat.c
	@echo "  compile C++ AVR-style core (USBAPI typedefs before): PASS"
	@$(CXX) -x c++ $(CFLAGS) $(ARDUINO_SIM) -DFR_TEST_USBAPI_AFTER -fsyntax-only $(TEST_DIR)/test_arduino_compat.c
	@echo "  compile C++ (USBAPI typedefs after FR_math.h): PASS"
	@$(CC) $(CFLAGS) $(ARDUINO_SIM) -fsyntax-only $(TEST_DIR)/test_arduino_compat.c
	@echo "  compile C translation unit under Arduino: PASS"
	@$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os $(ARDUINO_SIM) -fsyntax-only $(SRC_DIR)/FR_math.c
	@$(CXX) -I$(SRC_DIR) $(LIB_WARN) -Os $(ARDUINO_SIM) -fsyntax-only $(SRC_DIR)/FR_math_2D.cpp
	@echo "  compile library sources under Arduino: PASS"
	@$(CC) $(CFLAGS) -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/test_arduino_compat_FR_math.o
	@$(CXX) -x c++ $(CXXFLAGS) $(ARDUINO_SIM) $(TEST_DIR)/test_arduino_compat.c -x none $(BUILD_DIR)/test_arduino_compat_FR_math.o $(LDFLAGS) -o $(BUILD_DIR)/test_arduino_compat
	@./$(BUILD_DIR)/test_arduino_compat

.PHONY: test-basic
test-basic: $(BUILD_DIR)/fr_test
	@echo "Running basic tests..."
	@./$(BUILD_DIR)/fr_test

.PHONY: test-comprehensive
test-comprehensive: $(BUILD_DIR)/test_comprehensive
	@echo "Running comprehensive tests..."
	@./$(BUILD_DIR)/test_comprehensive

.PHONY: test-2d
test-2d: $(BUILD_DIR)/test_2d
	@echo "Running 2D math tests..."
	@./$(BUILD_DIR)/test_2d

.PHONY: test-overflow
test-overflow: $(BUILD_DIR)/test_overflow
	@echo "Running overflow tests..."
	@./$(BUILD_DIR)/test_overflow

.PHONY: test-full
test-full: $(BUILD_DIR)/test_full
	@echo "Running full coverage tests..."
	@./$(BUILD_DIR)/test_full

.PHONY: test-2d-complete
test-2d-complete: $(BUILD_DIR)/test_2d_complete
	@echo "Running 2D complete coverage tests..."
	@./$(BUILD_DIR)/test_2d_complete

$(BUILD_DIR)/fr_test: $(TEST_DIR)/fr_math_test.c $(SRC_DIR)/FR_math.c $(SRC_DIR)/FR_math_2D.cpp
	$(CC) $(CFLAGS) $(TEST_FLAGS) $^ $(LDFLAGS) -lstdc++ -o $@

$(BUILD_DIR)/test_comprehensive: $(TEST_DIR)/test_comprehensive.c $(SRC_DIR)/FR_math.c
	$(CC) $(CFLAGS) $(TEST_FLAGS) $^ $(LDFLAGS) -o $@

$(BUILD_DIR)/test_2d: $(TEST_DIR)/test_2d_math.c $(SRC_DIR)/FR_math.c $(SRC_DIR)/FR_math_2D.cpp
	$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os $(TEST_FLAGS) -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/test_2d_FR_math.o
	$(CXX) $(CXXFLAGS) $(TEST_FLAGS) -c $(SRC_DIR)/FR_math_2D.cpp -o $(BUILD_DIR)/test_2d_FR_math_2D.o
	$(CC) $(CFLAGS) $(TEST_FLAGS) -c $(TEST_DIR)/test_2d_math.c -o $(BUILD_DIR)/test_2d_math.o
	$(CXX) $(TEST_FLAGS) $(BUILD_DIR)/test_2d_math.o $(BUILD_DIR)/test_2d_FR_math.o $(BUILD_DIR)/test_2d_FR_math_2D.o $(LDFLAGS) -o $@

$(BUILD_DIR)/test_overflow: $(TEST_DIR)/test_overflow_saturation.c $(SRC_DIR)/FR_math.c
	$(CC) $(CFLAGS) $^ $(LDFLAGS) -o $@

$(BUILD_DIR)/test_full: $(TEST_DIR)/test_full_coverage.c $(SRC_DIR)/FR_math.c
	$(CC) $(CFLAGS) $(TEST_FLAGS) $^ $(LDFLAGS) -o $@

$(BUILD_DIR)/test_2d_complete: $(TEST_DIR)/test_2d_complete.cpp $(SRC_DIR)/FR_math.c $(SRC_DIR)/FR_math_2D.cpp
	$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os $(TEST_FLAGS) -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/test_2dc_FR_math.o
	$(CXX) $(CXXFLAGS) $(TEST_FLAGS) -c $(SRC_DIR)/FR_math_2D.cpp -o $(BUILD_DIR)/test_2dc_FR_math_2D.o
	$(CXX) $(CXXFLAGS) $(TEST_FLAGS) $(TEST_DIR)/test_2d_complete.cpp $(BUILD_DIR)/test_2dc_FR_math.o $(BUILD_DIR)/test_2dc_FR_math_2D.o $(LDFLAGS) -o $@

# Accuracy summary table (extract from test_tdd output)
.PHONY: accuracy accuracy-showpeak
accuracy: dirs $(BUILD_DIR)/test_tdd
	@echo "Running accuracy report..."
	@./$(BUILD_DIR)/test_tdd 2>/dev/null | sed -n '/ACCURACY_TABLE_START/,/ACCURACY_TABLE_END/p'

accuracy-showpeak: dirs $(BUILD_DIR)/test_tdd
	@echo "Running accuracy report (with peak inputs)..."
	@FR_SHOWPEAK=1 ./$(BUILD_DIR)/test_tdd 2>/dev/null | sed -n '/ACCURACY_TABLE_START/,/ACCURACY_TABLE_END/p'

# Coverage report using gcov (no external dependencies)
.PHONY: coverage
coverage:
	@scripts/coverage_report.sh

# Coverage with lcov for HTML reports (requires lcov)
.PHONY: coverage-html
coverage-html: clean dirs
	@echo "Building with coverage flags..."
	@$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os $(TEST_FLAGS) -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/FR_math.o
	@$(CXX) -I$(SRC_DIR) $(LIB_WARN) -Os $(TEST_FLAGS) -c $(SRC_DIR)/FR_math_2D.cpp -o $(BUILD_DIR)/FR_math_2D.o
	@$(CC) $(CFLAGS) $(TEST_FLAGS) $(TEST_DIR)/fr_math_test.c $(BUILD_DIR)/FR_math.o $(BUILD_DIR)/FR_math_2D.o $(LDFLAGS) -lstdc++ -o $(BUILD_DIR)/fr_test
	@echo "Running tests for coverage..."
	@./$(BUILD_DIR)/fr_test
	@command -v lcov >/dev/null 2>&1 || { echo ""; echo "===================================="; echo "lcov is not installed!"; echo ""; echo "To generate HTML coverage reports, install lcov:"; echo "  macOS:  brew install lcov"; echo "  Linux:  sudo apt-get install lcov"; echo "===================================="; echo ""; exit 1; }
	@echo "Generating coverage report..."
	@lcov --directory $(BUILD_DIR) --capture --output-file $(COV_DIR)/coverage.info
	@lcov --remove $(COV_DIR)/coverage.info '/usr/*' '*/tests/*' --output-file $(COV_DIR)/coverage.info
	@lcov --list $(COV_DIR)/coverage.info
	@echo "HTML report: $(COV_DIR)/html/index.html"
	@genhtml $(COV_DIR)/coverage.info --output-directory $(COV_DIR)/html

# Size report - multi-architecture (Docker cross-compilation)
.PHONY: size-report
size-report: dirs
	@scripts/crossbuild_sizes.sh

# Size report + patch doc files
.PHONY: size-update
size-update: dirs
	@scripts/crossbuild_sizes.sh --update

# Simple size report for current platform
.PHONY: size-simple
size-simple: lib
	@echo "=== Build Size Report (Current Platform) ==="
	@echo "Platform: $$(uname -m)"
	@echo ""
	@if command -v size >/dev/null 2>&1; then \
		echo "Object file sizes:"; \
		size $(BUILD_DIR)/*.o; \
	else \
		echo "File sizes:"; \
		ls -lh $(BUILD_DIR)/*.o; \
	fi

# Lean build: only functions with libfixmath equivalents (radian trig,
# inverse trig, sqrt, log2, ln, exp, mul/div — no degree trig, no BAM
# tan, no waves, no hypot exact, no log10).
.PHONY: size-lean
size-lean: dirs
	@echo "=== LEAN Build (FR_LEAN — libfixmath-equivalent API only) ==="
	@$(CC) -I$(SRC_DIR) $(LIB_WARN) -DFR_LEAN -DFR_NO_PRINT -Os -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/FR_math_lean.o
	@size $(BUILD_DIR)/FR_math_lean.o
	@echo ""

# Full build: everything (default — all trig, waves, ADSR, print, etc.)
.PHONY: size-full
size-full: dirs
	@echo "=== FULL Build (all features) ==="
	@$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/FR_math_full.o
	@size $(BUILD_DIR)/FR_math_full.o
	@echo ""

# Side-by-side lean vs full size comparison
.PHONY: size-compare
size-compare: size-lean size-full
	@echo "=== Lean vs Full Comparison ==="
	@LEAN=$$(size $(BUILD_DIR)/FR_math_lean.o | tail -1 | awk '{print $$1}'); \
	 FULL=$$(size $(BUILD_DIR)/FR_math_full.o | tail -1 | awk '{print $$1}'); \
	 echo "  Lean text: $${LEAN} bytes"; \
	 echo "  Full text: $${FULL} bytes"

# Tools
TOOLS_DIR = tools

.PHONY: tools
tools: dirs trig-neighborhood

.PHONY: trig-neighborhood
trig-neighborhood: $(BUILD_DIR)/trig_neighborhood

$(BUILD_DIR)/trig_neighborhood: $(TOOLS_DIR)/trig_neighborhood.cpp $(SRC_DIR)/FR_math.c $(HEADERS)
	$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/tool_FR_math.o
	$(CXX) $(CXXFLAGS) $(TOOLS_DIR)/trig_neighborhood.cpp $(BUILD_DIR)/tool_FR_math.o $(LDFLAGS) -o $@

# Clean
.PHONY: clean
clean:
	rm -rf $(BUILD_DIR) $(COV_DIR)
	rm -f *.o *.gcda *.gcno *.gcov *.exe *.info

.PHONY: clean-examples
clean-examples:
	@$(MAKE) -s -C $(EXAMPLE_DIR)/posix-example clean 2>/dev/null || true
	@$(MAKE) -s -C $(EXAMPLE_DIR)/fixed-point-basics clean 2>/dev/null || true
	@$(MAKE) -s -C $(EXAMPLE_DIR)/log-exp-curves clean 2>/dev/null || true
	@$(MAKE) -s -C $(EXAMPLE_DIR)/waveform-synth clean 2>/dev/null || true
	@$(MAKE) -s -C $(EXAMPLE_DIR)/trig-crest clean 2>/dev/null || true
	@$(MAKE) -s -C $(EXAMPLE_DIR)/trig-accuracy clean 2>/dev/null || true

.PHONY: cleanall
cleanall: clean clean-examples
	rm -f *~ $(SRC_DIR)/*~ $(TEST_DIR)/*~

# Basic coverage info without lcov
.PHONY: coverage-basic
coverage-basic: clean dirs
	@echo "Building with coverage flags..."
	@$(CC) -I$(SRC_DIR) $(LIB_WARN) -Os $(TEST_FLAGS) -c $(SRC_DIR)/FR_math.c -o $(BUILD_DIR)/FR_math.o
	@$(CXX) -I$(SRC_DIR) $(LIB_WARN) -Os $(TEST_FLAGS) -c $(SRC_DIR)/FR_math_2D.cpp -o $(BUILD_DIR)/FR_math_2D.o
	@$(CC) $(CFLAGS) $(TEST_FLAGS) $(TEST_DIR)/fr_math_test.c $(BUILD_DIR)/FR_math.o $(BUILD_DIR)/FR_math_2D.o $(LDFLAGS) -lstdc++ -o $(BUILD_DIR)/fr_test
	@echo "Running tests..."
	@./$(BUILD_DIR)/fr_test
	@echo ""
	@echo "=== Basic Coverage Info ==="
	@if command -v gcov >/dev/null 2>&1; then \
		cd $(BUILD_DIR) && gcov FR_math.o | grep -E "File|Lines executed"; \
		echo ""; \
		echo "For detailed coverage report, install lcov and run: make coverage"; \
	else \
		echo "gcov not found. Coverage analysis requires GCC with gcov."; \
	fi
	



