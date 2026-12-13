[![License](https://img.shields.io/badge/License-BSD%202--Clause-blue.svg)](https://opensource.org/licenses/BSD-2-Clause)
[![CI](https://github.com/deftio/fr_math/actions/workflows/ci.yml/badge.svg)](https://github.com/deftio/fr_math/actions/workflows/ci.yml)
[![Coverage](https://img.shields.io/badge/coverage-97%25-brightgreen.svg)](#building-and-testing)
[![Docs](https://img.shields.io/badge/docs-online-blue.svg)](https://deftio.github.io/fr_math/)
[![Version](https://img.shields.io/badge/version-2.1.0-blue.svg)](release_notes.md)
[![GitHub](https://img.shields.io/badge/GitHub-repo-181717.svg?logo=github)](https://github.com/deftio/fr_math)

[![PlatformIO](https://img.shields.io/badge/PlatformIO-library-teal.svg)](https://registry.platformio.org/libraries/deftio/fr_math)
[![Arduino](https://img.shields.io/badge/Arduino-library-teal.svg)](https://github.com/deftio/fr_math)
[![ESP Component](https://img.shields.io/badge/ESP--IDF-component-teal.svg)](https://components.espressif.com/components/deftio/fr_math)

# FR_Math: A C Language Fixed-Point Math Library for Embedded Systems

See: **[Documentation & Guide](https://deftio.github.io/fr_math/)** — for API reference, examples, fixed-point primer, build instructions.  

 
**FR_Math** is a compact, integer-only fixed-point math library built for systems where floating point is too slow, too big, or unavailable. Designed for embedded targets ranging from legacy 16 MHz 68k processors to modern Cortex-M and RISC-V cores, it provides a full suite of math primitives — trigonometry, logarithms, roots, transforms, and signal generators — while remaining deterministic, portable, and small.
 
Unlike most fixed-point libraries, FR_Math lets the caller choose the binary point (radix) per operation, trading precision and range explicitly instead of locking into a single format. Pure C with C++ wrappers — compiles cleanly under C99, C11, C17, C++11 and later.
Compiles under Arduino, PlatformIO, Espressif, many older embedded targets.   
Zero dependencies beyond `<stdint.h>`.

Note [qf_math](https://github.com/deftio/qf_math) is the float32 version of this library with the same functions.  If you have floating point support on your platform and want a faster, lighter version of libm consider that library.

### Measured accuracy

Errors below are measured at Q16.16 (s15.16). All functions accept any
radix — Q16.16 is just the reference point for the table.

At other radixes (3-bit, 24-bit, etc.) accuracy will differ due to the
number of fractional bits available.

<!-- ACCURACY_TABLE_START -->
| Function | Max err (%)*| Avg err (%) | Note |
|---|---:|---:|---|
| sin/cos (BAM) | 0.1526 | 0.0030 | very fast binary angle trig |
| sin/cos (deg) | 0.6104 | 0.0090 | degree input trig fns |
| sin/cos (rad) | 0.6104 | 0.0087 | radian (traditional) trig |
| tan (BAM) | 0.0003 | 0.0000 | binary angle tangent; ±maxint at poles |
| tan (deg) | 0.0022 | 0.0000 | degree input tangent; saturated at poles |
| tan (rad) | 0.0028 | 0.0000 | radian (traditional) tangent |
| asin / acos | 0.7771 | 0.0276 | reverse trig, radian output |
| atan2 | 0.0486 | 0.0010 | reverse tangent, always safe |
| atan | 0.1300 | 0.0005 | reverse tangent, accepts up to maxint |
| sqrt | 0.0000 | 0.0000 | Round-to-nearest |
| log2 | 0.0408 | 0.0003 | shift/add only for speed |
| pow2 | 0.0021 | 0.0004 | shift/add only for speed |
| ln, log10 | 0.0677 | 0.0003 | shift/add only for speed |
| exp | 0.0025 | 0.0001 | shift/add only for speed |
| exp_fast | 0.0104 | 0.0011 | Shift-only scaling |
| pow10 | 0.0025 | 0.0002 | shift/add only for speed |
| pow10_fast | 0.0154 | 0.0024 | Shift-only scaling |
| hypot (exact) | 0.0000 | 0.0000 | Uses 64-bit intermediate |
| hypot_fast8 (8-seg) | 0.1373 | 0.0185 | Shift-only, no multiply |

*Relative error; reference clamped to 1% of full-scale output. Every s15.16 input in each function's domain, nothing skipped (tests/test_tdd.cpp section 14).
<!-- ACCURACY_TABLE_END -->
 
### What's in the box

| Area | Functions |
| --- | --- |
| Arithmetic | FR_ADD, FR_SUB, FR_DIV, FR_DIV32, FR_MOD, fr_mul, fr_mul_sat, fr_add_sat, fr_sub_sat, fr_div_sat, fr_rescale_sat, FR_CHRDX |
| Utility | FR_MIN, FR_MAX, FR_CLAMP, FR_ABS, FR_SGN |
| Trig (degree) | fr_sin_deg, fr_cos_deg, fr_tan_deg, FR_SinI, FR_CosI, FR_TanI |
| Trig (radian/BAM) | fr_sin, fr_cos, fr_tan, fr_sin_bam, fr_cos_bam, fr_tan_bam |
| Inverse trig | FR_atan, FR_atan2, FR_asin, FR_acos |
| Log / exp | FR_log2, FR_ln, FR_log10, FR_pow2, FR_EXP, FR_POW10, FR_EXP_FAST, FR_POW10_FAST, FR_MULK28 |
| Roots | FR_sqrt, FR_hypot, FR_hypot_fast8 |
| Wave generators | fr_wave_sqr, fr_wave_pwm, fr_wave_tri, fr_wave_saw, fr_wave_tri_morph, fr_wave_noise |
| Envelope | fr_adsr_init, fr_adsr_trigger, fr_adsr_release, fr_adsr_step |
| 2D transforms | FR_Matrix2D_CPT (mul, add, sub, det, inv, setrotate, XFormPtI, XFormPtI16) |
| Formatted output | FR_printNumD, FR_printNumF, FR_printNumH (each with a _ctx form), FR_numstr |

### Compiled library size (FR_math.c only, `-Os`)

.text section sizes, all code + internal tables, ROMable. Sorted 8-bit → 64-bit.

<!-- SIZE_TABLE_START -->
| Target | Lean | Core | Full |
|--------|-----:|-----:|-----:|
| AVR ATmega328P | 12.4 KB | 17.0 KB | 20.4 KB |
| AVR ATtiny85 | 12.6 KB | 17.4 KB | 20.8 KB |
| 68HC11 | 19.2 KB | 24.7 KB | 30.1 KB |
| MSP430 | 10.9 KB | 14.5 KB | 17.2 KB |
| Cortex-M4 (STM32) | 4.7 KB | 6.0 KB | 7.5 KB |
| Cortex-M0 (RP2040) | 4.6 KB | 6.0 KB | 7.6 KB |
| ARM Thumb | 4.7 KB | 6.2 KB | 7.8 KB |
| Xtensa LX7 (ESP32-S3) | 5.0 KB | 6.6 KB | 8.2 KB |
| RISC-V rv32 | 5.7 KB | 7.4 KB | 9.1 KB |
| Xtensa LX106 (ESP8266) | 5.7 KB | 7.6 KB | 9.6 KB |
| ARM32 | 6.2 KB | 7.9 KB | 10.2 KB |
| m68k | 6.4 KB | 8.6 KB | 10.6 KB |
| x86-32 | 7.8 KB | 10.1 KB | 13.0 KB |
| MIPS32 | 8.1 KB | 10.5 KB | 13.4 KB |
| PowerPC | 8.6 KB | 11.3 KB | 14.7 KB |
| TCC x86 | 11.1 KB | 14.9 KB | 19.4 KB |
| RISC-V rv64 | 5.2 KB | 7.0 KB | 8.8 KB |
| x86-64 (GCC) | 6.4 KB | 8.3 KB | 10.8 KB |
| AArch64 (ARM64) | 6.8 KB | 8.9 KB | 11.8 KB |
| x86-64 (Clang) | 6.3 KB | 8.6 KB | 11.8 KB |
<!-- SIZE_TABLE_END -->

**Lean** (`-DFR_LEAN -DFR_NO_PRINT`): radian trig, inv trig, log/exp, sqrt.  
**Core** (`-DFR_CORE_ONLY`): Lean + degree/BAM trig, log10, hypot.  
**Full** (default): Core + formatted print, wave generators, ADSR envelope.  
8/16-bit targets expand some 32-bit op to multiple instructions — hence the larger sizes.  
See [Building & Testing](docs/building.md) for the full cross-compile setup.  

These are compiled library sizes: all of `FR_math.c` in one object
file. A program usually links much less. When `FR_math.c` is compiled
with `-ffunction-sections -fdata-sections`, each function gets its own
section, and linking with `-Wl,--gc-sections` drops every section that
nothing calls. Arduino, PlatformIO and ESP-IDF builds do this by default.
For example, a Cortex-M4 program that calls only `fr_sin` and
`fr_mul_sat` links 998 bytes of FR_Math, against 8,372 bytes with the
whole library linked. On an ATmega328P it is 3,042 against 21,852
bytes, counting the compiler's 64-bit helpers.

The optional C++ 2D module (`FR_math_2D.cpp`) is 1.7 KB on Cortex-M4
and 5.1 KB on an ATmega328P, before the linker drops unused methods.

**Tables stay in flash on AVR:** on classic AVR (ATmega, ATtiny) avr-gcc
normally copies `const` data into RAM at startup. FR_Math marks its lookup
tables `__flash`, so they stay in program memory and use no RAM (about
1 KB saved). This needs `FR_math.c` compiled as C in avr-gcc's default GNU
mode, which is what the Arduino IDE and PlatformIO do. A C++ or
`-std=c99` build of `FR_math.c` falls back to RAM-copied tables (1,078
bytes with every table linked; less with `-Wl,--gc-sections`). Cortex-M,
ESP32, RISC-V and the newer AVRs (ATmega4809, tinyAVR 0/1/2) keep `const`
tables in flash anyway.

### Lean build options

Compile-time `#define` guards let you strip optional subsystems
for ROM-constrained targets. Define them before including `FR_math.h`
(or pass `-D` on the compiler command line):

| Define | What it removes | Saves (Cortex-M4 / ATmega328P) |
|---|---|---|
| `FR_LEAN` | Degree trig, BAM tan, angle converters, `FR_log10`, `FR_hypot`, waves + ADSR | 1.7 KB / 5.8 KB |
| `FR_CORE_ONLY` | Print + waves (shorthand for `FR_NO_PRINT` + `FR_NO_WAVES`) | 1.4 KB / 3.3 KB |
| `FR_NO_PRINT` | `FR_printNumF`, `FR_printNumD`, `FR_printNumH` (and their `_ctx` forms), `FR_numstr` | 1.0 KB / 2.2 KB |
| `FR_NO_WAVES` | `fr_wave_*` (6 shapes), `fr_adsr_*` (ADSR envelope), `FR_HZ2BAM_INC` | 0.4 KB / 1.1 KB |
| `FR_NO_SAT` | `fr_add_sat`, `fr_sub_sat`, `fr_neg_sat`, `fr_abs_sat`, `fr_div_sat`, `fr_rescale_sat` | 0.3 KB / 0.9 KB |

Savings are measured against the full build of `FR_math.c` (gcc `-Os`).

`FR_CORE_ONLY` is a convenience shorthand that defines both
`FR_NO_PRINT` and `FR_NO_WAVES` in one step.

`FR_NO_SAT` works on its own or with any of the others. It keeps
`fr_mul` and `fr_mul_sat`: they share their helpers with the rest of the
library, and the 2D class uses `fr_mul_sat`. Set it for the whole build
(`-DFR_NO_SAT` or `build_flags`), since it must be seen when `FR_math.c`
is compiled.

**Trig crest (`FR_TRIG_S16_SAFE`, default off):** sin/cos return s15.16 with
an exact ±1.0 crest (±65536). That is correct by design. If a caller
blind-casts `(s16)(x >> 1)`, 32768 wraps to −32768. Define
`FR_TRIG_S16_SAFE` when compiling `FR_math.c` for an s16-safe crest
(65534, 2 LSB under 1.0) so that cast yields ±32767. Still s15.16 — not
a q1.15 return. Leave the flag off unless you need that cast. See
`examples/trig-crest/`.

```c
/* Example: headless sensor node — math only, no print, no audio */
#define FR_CORE_ONLY
#include "FR_math.h"
```

With `-ffunction-sections` and linker `--gc-sections`, the linker will
also strip any unused functions automatically, so these guards are most
useful when you include the library as a single `.c` file or static
archive without section-level dead-code elimination.

## Quick start

```bash
git clone https://github.com/deftio/fr_math.git
cd fr_math
make lib       # build static library
make test      # run all tests (unit, every-input sweeps, TDD, 2D)
```

## Example

```c
#include "FR_math.h"

#define R 16  /* work at radix 16 (s15.16) throughout */

/* ---- Creating fixed-point values ----
 *
 * FR_NUM(integer, frac_digits, num_digits, radix) encodes a decimal
 * literal at compile time.  The fractional part is the digits AFTER
 * the decimal point, and num_digits says how many digits that is.
 * Think: FR_NUM(3, 14159, 5, 16) means "3.14159" at radix 16.
 */
s32 pi   = FR_NUM(3, 14159, 5, R);  /* 3.14159 → raw 205887 at r16  */
s32 half = FR_NUM(0, 5, 1, R);      /* 0.5     → raw 32768           */
s32 neg  = FR_NUM(-2, 75, 2, R);    /* -2.75   → raw -180224         */

/* Or parse from a string at runtime (no floats, no strtod): */
s32 pi2  = FR_numstr("3.14159", R); /* same result as FR_NUM above    */

/* Integer-to-fixed: I2FR(n, radix) just shifts left */
s32 two  = I2FR(2, R);              /* 2.0 → raw 131072              */

/* ---- Naming convention: macros vs functions ----
 *
 * UPPERCASE FR_ names are macros — they expand inline with no call
 * overhead, and the compiler can constant-fold them.  Use these for
 * conversions and simple arithmetic:
 *   I2FR, FR2I, FR_NUM, FR_ADD, FR_DIV, FR_ABS, FR_CHRDX, FR_EXP ...
 *
 * MixedCase FR_ names are functions — they contain loops, tables, or
 * multi-step algorithms where inlining would waste ROM:
 *   FR_sqrt, FR_atan2, FR_log2, FR_pow2, FR_printNumF ...
 *
 * lowercase fr_ names are v2 functions (degree/radian/BAM trig, wave
 * generators, ADSR envelopes):
 *   fr_sin_deg, fr_cos_deg, fr_tan_deg, fr_sin, fr_cos, fr_tan,
 *   fr_wave_tri, fr_adsr_step ...
 *
 * Legacy aliases: FR_Cos, FR_Sin, FR_Tan still work — they are
 * macros that map to fr_cos_deg, fr_sin_deg, fr_tan_deg.  New code
 * should use the fr_ names directly.
 *
 * Some macros wrap functions: FR_EXP(x,r) scales x then calls
 * FR_pow2 — one-liner convenience, heavy lifting in the function.
 */

/* ---- Math functions ---- */
s32 c45   = fr_cos_deg(45, 0);            /* cos(45°) = 0.7071       */
s32 s30   = fr_sin(FR_numstr("0.5236", R), R); /* sin(0.5236 rad)    */
s32 root2 = FR_sqrt(two, R);              /* sqrt(2)  = 1.4142       */
s32 angle = FR_atan2(I2FR(1,R), I2FR(1,R), R); /* atan2(1,1) rad     */
s32 lg    = FR_log2(I2FR(1000, R), R, R); /* log2(1000) ~ 9.97       */
s32 ex    = FR_EXP(I2FR(1, R), R);        /* macro: scales then calls
                                            * FR_pow2 internally      */

/* ---- Printing (serial / UART / file friendly) ----
 *
 * FR_printNumF takes a per-character output function — works with
 * putchar, Serial.write, UART_putc, or any int(*)(char).  No
 * sprintf, no floats, no heap.  Ideal for bare-metal targets.
 */
int my_putchar(char c) { return putchar(c); }  /* or your UART func */

FR_printNumF(my_putchar, pi, R, 8, 5);    /* prints " 3.14158" (truncates) */
FR_printNumF(my_putchar, neg, R, 8, 2);   /* prints "   -2.75"      */
FR_printNumD(my_putchar, FR2I(lg, R), 4); /* prints "   9" (integer)*/
```

## Documentation

The full docs ship in two forms — pick whichever fits how you read.

**Browser (rendered HTML):**

- **Online:** <https://deftio.github.io/fr_math/>
- **Local:** [pages/index.html](pages/index.html) — static HTML/CSS/JS, no build step.

**Terminal / editor (plain markdown):**

- [docs/README.md](docs/README.md) — same content as plain markdown.
- [getting-started.md](docs/getting-started.md) | [fixed-point-primer.md](docs/fixed-point-primer.md) | [approximations.md](docs/approximations.md) | [api-reference.md](docs/api-reference.md)
- [examples.md](docs/examples.md) | [building.md](docs/building.md) | [releases.md](docs/releases.md)

## History

FR_Math has been in service since 2000, originally built for graphics
transforms on 16 MHz 68k Palm Pilots. It shipped inside Trumpetsoft's
*Inkstorm* on PalmOS, then moved forward through ARM, x86, MIPS,
RISC-V, and various 8/16-bit embedded targets.
The current release now has a full test suite, numerical specification, and
CI on every push and better documentation.
 
## License

BSD-2-Clause — see [LICENSE.txt](LICENSE.txt).
(c) 2000-2026 M. Chatterjee

PRs and suggestions are welcome.  Please be detailed as embedded systems can involve many tradeoffs.

## For AI coding agents

- [llms.txt](llms.txt) — machine-readable API summary
- [agents.md](agents.md) — conventions, build commands, and contribution guide for coding agents

## Version

See [release_notes.md](release_notes.md) for the v1 → v2
migration guide, numerical fixes, and new functionality.

