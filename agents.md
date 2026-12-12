# agents.md — Coding Agent Guide for FR_Math

This file helps AI coding agents (Claude Code, Copilot, Cursor, Cody,
etc.) work effectively with this codebase. For a machine-readable API
summary, see [llms.txt](llms.txt).

## Project overview

FR_Math is a pure-C fixed-point math library for embedded systems.
Integer-only, zero dependencies, caller-selectable radix (binary point).

## Repository layout

```
src/                  Core library (this is what ships)
  FR_math.h           Public API — all macros, function declarations, constants
  FR_math.c           All function implementations (trig tables inlined)
  FR_defs.h           Type aliases (s8, s16, s32, u8, u16, u32)
  FR_math_2D.h/.cpp   Optional C++ 2D transform class

tests/                Test suite (10 programs, run via `make test`)
examples/             Arduino .ino sketches + POSIX example
docs/                 Markdown documentation
pages/                HTML documentation (mirrors docs/)
scripts/              Build, release, version sync, size report helpers
tools/                Coefficient generators (Python, C++)
dev/                  Development notes and planning (not shipped)
```

## Build and test

```bash
make lib              # compile library objects
make test             # run full test suite (98% line coverage, 100% of reachable branches)
make test-print       # print/parse functions: every-input sweeps + seeded fuzz (part of make test)
make test-saturation # radix-aware/saturating arithmetic, macros, high-radix transcendentals (part of make test)
make test-sketches   # build and run the Arduino sketches on the host (part of make test)
make fuzz             # libFuzzer: fuzz-print (print/parse) and fuzz-arith (arithmetic, macros, 2D)
make check-docs       # documented signatures vs the headers (run after any doc or API change)
make examples         # build example programs
make size-report      # cross-compile size report (Docker)
make size-update      # size report + patch doc files
make clean            # remove build artifacts
```

All tests must pass before committing. Zero compiler warnings required.

## Conventions — follow these when writing code

### Naming
- **Functions**: new functions are lowercase with the `fr_` prefix (e.g., `fr_mul_sat`).
  Existing functions such as `FR_sqrt` and `FR_atan2` keep their names (lowercase
  after the prefix); they are not renamed.
- **Rule of thumb**: CAPS for macros, lowercase for functions. A function is
  never given a macro-style name, and no wrapper macros are added for renames.
- **Macros**: ALL UPPERCASE with `FR_` prefix (e.g., `FR_ADD`, `FR_CLAMP`)
- **Types**: Use `s32`, `u16`, etc. from `FR_defs.h` — never raw `int` or `unsigned`

### Fixed-point pattern
Most functions take a `radix` parameter specifying the binary point position.
Always pass radix explicitly; never hardcode a radix inside library functions.

```c
s32 result = FR_sqrt(I2FR(2, R), R);  // R is the caller's chosen radix
s32 prod   = fr_mul_sat(a, b, R);      // multiply: radix argument, saturating
```

Arithmetic helpers (since 2.1.0): `fr_mul`, `fr_mul_sat`, `fr_add_sat`,
`fr_sub_sat`, `fr_neg_sat`, `fr_abs_sat`, `fr_div_sat`, `fr_rescale_sat`.
Radix 0..31 (above 31 returns 0); rounding is to nearest, ties away from
zero; `_sat` forms clamp to `FR_OVERFLOW_POS` / `FR_OVERFLOW_NEG`. The
2.0.x `FR_FixMuls` / `FR_FixMulSat` / `FR_FixAddSat` (fixed at radix 16)
were removed: use `fr_mul(x, y, 16)`, `fr_mul_sat(x, y, 16)`,
`fr_add_sat(x, y)`. Prefer the `_sat` forms in new code. `FR_ABS` is
undefined for `INT32_MIN`; use `fr_abs_sat` when the input is not bounded.

### Adding a new function
1. Declare in `src/FR_math.h` inside the `extern "C"` block
2. Implement in `src/FR_math.c`
3. Add tests in `tests/test_full_coverage.c` (pass/fail) and/or `tests/test_tdd.cpp` (characterization)
4. Update `keywords.txt` (KEYWORD2 for functions, LITERAL1 for macros)
5. Update `llms.txt` with the new function signature
6. Update `docs/api-reference.md` and `pages/guide/api-reference.html`
7. Run `make check-docs` so the documented signatures match the header

### Documentation mirroring
`docs/*.md` and `pages/guide/*.html` contain the same content in different
formats. When updating documentation, update both. The HTML files are
hand-authored (no build step).

## Version management

Single source of truth: `FR_MATH_VERSION_HEX` in `src/FR_math.h`.

```bash
# After editing FR_MATH_VERSION_HEX:
./scripts/sync_version.sh          # propagate to all versioned files
./scripts/sync_version.sh --check  # verify everything is in sync
```

Versioned files (all synced automatically):
- `src/FR_math.h`, `VERSION`, `README.md`, `pages/assets/site.js`
- `src/FR_math_2D.h`, `src/FR_math_2D.cpp`
- `library.properties`, `library.json`, `idf_component.yml`, `llms.txt`

## Release checklist (abbreviated)

1. Bump `FR_MATH_VERSION_HEX` in `src/FR_math.h`
2. Run `./scripts/sync_version.sh`
3. Run `./scripts/crossbuild_sizes.sh --update` (rebuild size tables)
4. Run `./scripts/accuracy_report.sh --update` (rebuild accuracy tables)
5. Run `./tools/make_release.sh` (full validation gate)
6. Verify `llms.txt` and `agents.md` are current with any API changes
7. Commit, tag, push

## Lean build options

Define before including `FR_math.h` to exclude optional subsystems:

| Define | Removes | Saves (Cortex-M4 / ATmega328P) |
|---|---|---|
| `FR_LEAN` | Degree trig, BAM tan, angle converters, `FR_log10`, `FR_hypot`, waves | 1.7 KB / 5.8 KB |
| `FR_CORE_ONLY` | Print + waves (`FR_NO_PRINT` + `FR_NO_WAVES`) | 1.4 KB / 3.3 KB |
| `FR_NO_PRINT` | `FR_printNumF/D/H` (and their `_ctx` forms), `FR_numstr` | 1.0 KB / 2.2 KB |
| `FR_NO_WAVES` | `fr_wave_*`, `fr_adsr_*`, `FR_HZ2BAM_INC` | 0.4 KB / 1.1 KB |
| `FR_NO_SAT` | `fr_add_sat`, `fr_sub_sat`, `fr_neg_sat`, `fr_abs_sat`, `fr_div_sat`, `fr_rescale_sat` (keeps `fr_mul`, `fr_mul_sat`) | 0.3 KB / 0.9 KB |

These are compiled-object savings; with `-ffunction-sections` and
`--gc-sections` the linker drops uncalled functions anyway.
`test-no-sat` (part of `make test`) checks the `FR_NO_SAT` build.

`FR_TRIG_S16_SAFE` (default off, define when compiling `FR_math.c`): s16-safe
sin/cos crest (65534) so `(s16)(x >> 1)` does not wrap. Still returns s15.16;
leave off for exact ±1.0. See `examples/trig-crest/`.

## Platform targets

The library compiles on: AVR (Arduino), ARM Cortex-M0/M4, ESP32,
RISC-V, x86/x64, MSP430, m68k, PowerPC, MIPS32, 68HC11. Compiled `FR_math.c` is about
4.6 KB (Lean) to 7.6 KB (Full) at `-Os` on Cortex-M, 20.4 KB (Full) on ATmega328P; a
program links only the functions it calls.

## Library publishing

FR_Math is published to multiple package registries:

| Registry | Metadata file | Auto-publish trigger |
|---|---|---|
| Arduino Library Manager | `library.properties` | GitHub release tag |
| PlatformIO | `library.json` | GitHub release tag |
| ESP-IDF Component Registry | `idf_component.yml` + `CMakeLists.txt` | GitHub release tag |

## What NOT to do

- Don't add floating-point dependencies (the whole point is integer-only)
- Don't use `float` or `double` in library source (tests/examples are OK)
- Don't change the `extern "C"` wrapping in `FR_math.h`
- Don't hardcode a radix inside library functions — always parameterize (2.0.x's radix-16 `FR_FixMuls` is the cautionary example: issue #23)
- Don't add `#include` dependencies beyond `<stdint.h>`
- Don't change the Arduino `u8`/`u16` typedef block in `FR_defs.h` to use
  `uint8_t`/`uint16_t` — in Arduino C++ builds it must use
  `unsigned char`/`unsigned short` verbatim so it stays typedef-identical
  to USBAPI.h on AVR/SAM/SAMD cores while still defining the types on
  cores without USBAPI.h (ESP32, RP2040, ...). See GitHub issue #11 and
  `make test-arduino-compat`.
