# Releases

Release highlights. For the full per-symbol change log, see
[release_notes.md](https://github.com/deftio/fr_math/blob/master/release_notes.md)
in the repo.

## v2.1.0 — 2026

Radix and saturation release (issue #23). Trig, log, power, print,
waveform and 2D signatures are unchanged; the only source change is
the three removed `FR_Fix*` helpers.

- **Breaking: three functions removed, no wrappers**: `FR_FixMuls(x, y)` becomes `fr_mul(x, y, 16)`, `FR_FixMulSat(x, y)` becomes `fr_mul_sat(x, y, 16)` (or the radix your data actually uses), and `FR_FixAddSat` becomes `fr_add_sat`. At radix 16 the only difference is that an exact negative tie rounds away from zero, one LSB lower.
- **Radix-aware multiply (#23)**: `fr_mul` and `fr_mul_sat` take the radix (0..31) as an argument. The 2.0.x helpers were fixed at radix 16, although the primer showed a radix argument.
- **Saturating family**: `fr_add_sat`, `fr_sub_sat`, `fr_neg_sat`, `fr_abs_sat`, `fr_div_sat` (defined for a zero divisor) and `fr_rescale_sat`. Rounding is to nearest, ties away from zero.
- **Fixed: shared macros**: `FR_CHRDX` shifted the wrong way on AVR with `u16` radixes (and so did mixed-radix `FR_ADD` / `FR_SUB`), `FR_NUM` overflowed at high radix, `FR_INT(INT32_MIN, 31)` returned 1, and the `FR_PI` family emitted floating-point code for a runtime radix.
- **Fixed: Arduino Uno conversions**: `I2FR` shifted a 16-bit `int` on AVR, so `I2FR(100, 12)` was 16384 and the basic-math sketch printed 20 instead of 3700 (present before 2.0.13), and the 2D identity at radix 15-30 was wrong for the same reason. `I2FR`, `FR_CHRDX` and `FR_NUM` now widen to 32 bits and no longer shift negative values left. The guides' 2D examples printed wrong values and are fixed, and the `FR_EXP_FAST` / `FR_POW10_FAST` limit at radix 27-31 is documented.
- **Fixed: high and low radix**: `FR_atan`, `FR_atan2`, `FR_acos`, `FR_asin`, `FR_ln`, `FR_log10`, `FR_EXP`, `FR_POW10` and `FR_pow2` returned wrong values at radix 29-31 or at very low radix (`FR_EXP(-1.0, 31)` returned 0.5). Signatures are unchanged, and radix-16 results match 2.0.13, so the accuracy table is unchanged.
- **Fixed: 2D matrix**: `det()`, `inv()` and `*=` assumed radix 16, `add` / `sub` ignored a different radix, and `setrotate` misbehaved above radix 16. Every method now honors the matrix radix (0..30), and `inv()` fails cleanly when the inverse does not fit.
- **Tests**: about 10.4 billion exact checks in `make test-saturation`, a second libFuzzer harness for the arithmetic, transcendentals and 2D class, the Arduino sketches built and run on the host, and `make check-docs` to keep documented signatures in step with the headers.
- **`FR_NO_SAT` build option**: leaves out the six optional `_sat` functions (0.3 KB on Cortex-M4, 0.9 KB on ATmega328P); `fr_mul` and `fr_mul_sat` stay.
- **Speed**: 32-bit fast paths skip the 64-bit work when the result fits, so atan, atan2, ln and log2 run at 2.0.13 speed at common radixes. asin and acos are about 2 ns slower, and `fr_mul` about 0.9 ns slower at Q16.16 (host timings).
- **Size**: the compiled `FR_math.c` grows from 6.2 to 7.5 KB on Cortex-M4 and from 17.2 to 20.4 KB on ATmega328P. A program links only the functions it calls: one calling `fr_sin` and `fr_mul_sat` links 998 bytes of FR_Math on Cortex-M4.

---

## v2.0.13 — 2026

Print-function release (issues #20 and #21). Existing calls print the
same output as 2.0.12 wherever 2.0.12 was right.

- **Fixed: wrong digits at radix 29-31** in `FR_printNumF` (0.9 printed `0.0111`), and `INT_MIN` undefined behavior in `FR_printNumD` where `long` is 32 bits.
- **Fixed on 8/16-bit targets**: `FR_printNumF` cut integer parts above 65535 to 16 bits (AVR, MSP430, 68HC11).
- **Fixed: undefined shifts** for a radix outside 0..31 in `FR_printNumF` (now returns -1) and above 31 in `FR_numstr` (now returns 0).
- **New `_ctx` forms**: `FR_printNumF_ctx`, `FR_printNumD_ctx` and `FR_printNumH_ctx` pass a context pointer to the output function, so one function can drive any number of UARTs or consoles without a global. `FR_printNumD_ctx` takes `s32` and `FR_printNumH_ctx` takes `u32` on every target; hex can drop leading zeros or zero-pad.
- **Rounding**: `FR_PRINT_ROUND` rounds half away from zero at `prec` digits, still with no buffer.
- **No division**: decimal digits are counted out by subtracting powers of ten. A print-only program links 520 bytes smaller on Cortex-M0; the full library grows by about 0.2 KB on Cortex-M4.
- **Print and parse tests** — `make test` runs about 237 million checks across radix 0..31. CI also runs libFuzzer on pushes to `master` or `main` and on pull requests targeting either branch.
- **Release script**: local release gates (sanitizers, shift-overflow checker, cross-compile for about 20 targets) run before validation.

---

## v2.0.12 — 2026

Correctness release: every function was tested on every input at every
radix 0..16, and every failure found was fixed. No API changes. Results
are bit-identical to 2.0.11 wherever 2.0.11 was correct, except
`FR_atan2` / `FR_atan`, which have a new algorithm.

- **`FR_atan2` rewrite: 3x faster, 30x more accurate.** Octant fold, one 32-bit divide for `min/max`, and a 130-byte tuned atan table. 2.5 LSB worst case at radix 16 (was ~64), 3.6 ns vs 10.8 ns on the host, now faster than libfixmath (6.6 ns, ~1% error). `FR_atan2(-y, x) == -FR_atan2(y, x)` exactly at every output radix. Results differ from 2.0.11 by a few LSB.

- **Any `s32` angle now works** in `fr_sin`, `fr_cos`, `fr_tan`, the degree functions and `fr_rad_to_bam` / `fr_deg_to_bam`, at every radix. Below radix 16, large angles used to overflow; large radian angles also drifted by up to ~160 LSB. Radians are now reduced with a 64-bit 1/(2π) multiply, no divide.
- **tan near its poles**: within 10° of 90°/270°, all tan variants use the cot series from the exact distance to the pole. `fr_tan_deg` was up to 70% off there; the worst case is now 0.041% (0.048% radian, 0.015% BAM), with no 64-bit divide.
- **8- and 16-bit targets (affects 2.0.11)**: on AVR (Arduino Uno/Nano), MSP430 and 68HC11, `1 << n` constants overflowed the 16-bit `int`. `FR_log2` / `FR_ln` / `FR_log10` read past their table and `FR_LOG2MIN` was 0. Fixed; code on 32-bit targets is byte-identical, and a new CI job compiles with avr-gcc.
- **Lookup tables stay in flash on AVR**: avr-gcc used to copy them into RAM at startup (up to 1,078 bytes, half an ATmega328P's 2 KB). They are now `__flash`, so they use no RAM, with the same or slightly smaller flash use. Needs `FR_math.c` built as C in avr-gcc's default GNU mode (Arduino, PlatformIO); otherwise the tables are copied to RAM as before. Other targets are byte-identical.
- **Overflow fixes**: `FR_pow2` at low radix (`FR_pow2(20, 0)` returned 0), `FR_EXP` / `FR_POW10` for huge inputs, `INT32_MIN` in `FR_atan2`, `FR_acos`, `FR_asin` and the trig functions, `FR_hypot` / `FR_hypot_fast8` results above 2^31, `FR_numstr` overflow (now saturates), an out-of-bounds table read in `fr_tan_bam`.
- **Sentinels**: `FR_ln` / `FR_log10` of input <= 0 return `FR_LOG2MIN`, as `FR_log2` does.
- **Testing**: new every-input suite (`make test`, ~20 s), every `s32` at radix 16 for the angle functions (`make test-exhaustive-s32`), a shift-overflow checker (`make test-shift`), ASan + UBSan in CI that now really runs, and a real `-m32` build.
- **Accuracy table** is now measured on every input with nothing skipped. Some maxima rose because sampling had missed them (sin/cos 0.15% → 0.61% near zero crossings); others fell with the fixes (tan deg 0.53% → 0.002%).
- **Security and project files**: `SECURITY.md` (private vulnerability reporting), code of conduct, issue and PR templates, CI and release actions pinned to commit SHAs with least-privilege tokens, OpenSSF Scorecard, and `make codeql` to run GitHub's CodeQL checks locally.
- **Docs**: new page, [How the Approximations Work](approximations.md). API reference corrections (`FR_RAD2BAM` takes one argument, `FR_log2` sentinel, `FR_TanI` is `s32`). Code size grows by about 0.5 KB on Cortex-M.

---

## v2.0.11 — 2026

Maintenance release: CodeQL code-scanning cleanup. No library or API changes.

- CI workflow now runs with a read-only `GITHUB_TOKEN` (`permissions: contents: read`).
- `tools/fr_coef-gen.cpp`: fixed printf format specifiers for `long` arguments and a missing `%` that dropped a value from its output.

---

## v2.0.10 — 2026

Optional s16-safe trig crest. Default sin/cos crest remains exact ±1.0 in s15.16 (±65536).

- **`FR_TRIG_S16_SAFE` (default off)**: when compiling `FR_math.c`, crest becomes ±65534 so `(s16)(x >> 1)` does not wrap. Still s15.16, not q1.15. Leave off unless you need that cast.
- New `examples/trig-crest/` pair shows exact vs safe. Tests cover both configs.
- Examples now compile `FR_math.c` as C and build with `-Werror`; library, tests and examples build with zero warnings under gcc and clang.
- Fixed `make size-update` (CRLF line endings in `scripts/crossbuild_sizes.sh`); size tables regenerated. Code size unchanged.
- Doc fixes: `FR_TRIG_S16_SAFE` in the build guide; API reference names the sine table and the cos/sin relationship correctly.

---

## v2.0.9 — 2026

Arduino/ESP32 build fix and a saturating-add correctness fix. No API changes.

- **Arduino `u8`/`u16` type error fixed** ([issue #11](https://github.com/deftio/fr_math/issues/11)): sketches failed to compile on ESP32 — and on any core other than AVR/SAM/SAMD — with `'u16' does not name a type`. `FR_defs.h` had skipped its typedefs in Arduino C++ builds, assuming `USBAPI.h` always provides them; it now emits them using `USBAPI.h`'s exact underlying types, which works whether or not that header is present. Thanks to [@beaka](https://github.com/beaka) for the report.
- **`FR_FixAddSat` correctness**: the overflow check relied on signed-overflow UB and was optimized away at `-Os`, so negative overflow returned a wrapped positive value instead of `FR_OVERFLOW_NEG`. Also, `FR_FixAddSat(0, 0)` wrongly returned `FR_OVERFLOW_POS`. Both fixed.
- **New `test_arduino_compat` suite**: compiles the headers as each Arduino core family does (with and without `USBAPI.h` typedefs, both include orders, C and C++), catching core-specific type clashes without a board toolchain.
- **Coverage**: 98% of library source lines, every mathematically reachable branch exercised.

---

## v2.0.8 — 2026

Tangent accuracy rewrite and trig rounding fix.

- **BAM-native tangent**: new `fr_tan_bam(u16 bam)` with 65-entry octant table (130 bytes). No 64-bit math. `FR_TanI`, `FR_Tan`, `fr_tan` are now thin wrappers.
- **Round-to-nearest fix**: radian/degree trig wrappers now round instead of truncating when converting to BAM. Peak error drops from ~1.03% to 0.16% on the radian path, matching BAM-native accuracy.
- **Conversion macro trimming**: `FR_DEG2BAM` and `FR_RAD2BAM` reduced to ~18-21 bits (from ~28 bits). Verified: no measurable accuracy impact.
- **`FR_TRIG_MINVAL` fixed**: now `-FR_TRIG_MAXVAL` (was `-FR_TRIG_MASK`)

---

## v2.0.7 — 2026

README restructure, accuracy table cleanup, expanded cross-compile support.

- **`FR_CORE_ONLY` convenience define** — single `#define` strips both print helpers and wave generators
- **Accuracy table cleanup** — removed LSB column (percent error is the user-facing metric)
- **New cross-compile targets** — RP2040 (Cortex-M0+), STM32 (Cortex-M4), 68HC11, MIPS32 added to Docker build
- **Three-column size table** — Lean / Core / Full for every target, sorted 8-bit → 64-bit
- **Consolidated `scripts/crossbuild_sizes.sh`** — single script runs Docker, builds, writes CSV + markdown, patches docs (replaces three separate scripts)
- README reordered and cleaned up: accuracy table first, badges as standard markdown, concise build flavor descriptions

---

## v2.0.6 — 2026

Accuracy improvements, lean-build options, library cleanup.

- **FR_acos boundary fix** — 12x better accuracy near ±1.0 via deferred quantization
- **FR_atan2 rewrite** — asin/acos + hypot_fast8, 0.41% peak error (was 20% in libfixmath)
- **Lean build guards** — `FR_NO_PRINT` (~1.3 KB) and `FR_NO_WAVES` (~0.6 KB) for ROM-constrained targets
- **Removed FR_hypot_fast** (4-segment) — FR_hypot_fast8 is strictly better; 4-seg was dead weight
- libfixmath comparison benchmark added to repo (`compare_lfm/`)

---

## v2.0.5 — 2026

Release pipeline fixes. Fixed squash-merge divergence handling and
on-master push/CI sequencing in `tools/make_release.sh`.

---

## v2.0.4 — 2026

CI fix release. Fixed `release.yml` coverage step, release pipeline
auto-commits badge/version changes, removed conflicting auto-release
job from `ci.yml`.

---

## v2.0.3 — 2026

CI and release pipeline cleanup. Guided release script
(`tools/make_release.sh`) that validates, merges, tags, and publishes
to PlatformIO and ESP-IDF in one flow.

---

## v2.0.2 — 2026

Embedded library publishing support. No functional changes to the
math library — adds Arduino, PlatformIO, and ESP-IDF package manager
integration.

- Arduino Library Manager, PlatformIO Registry, and ESP-IDF Component
  Registry metadata files
- Reorganized examples with focused Arduino `.ino` sketches
- Added `llms.txt` and `agents.md` for AI coding agents
- Tag-triggered release workflow (`.github/workflows/release.yml`)

---

## v2.0.1 — 2026

Precision and accuracy release. All changes are backward-compatible
with v2.0.0 except where noted.

### Trig output precision

- `fr_cos_bam` / `fr_sin_bam` now return **s15.16** (was s0.15).
  Exact values at cardinal angles: `cos(0°) = 65536`, `cos(90°) = 0`.
  `FR_TRIG_ONE = 65536`.
- `FR_TanI` / `fr_tan` return s15.16 (was s16.15). Saturation
  is now `±INT32_MAX`.
- All wrappers updated: `FR_Cos`, `FR_Sin`, `FR_CosI`, `FR_SinI`,
  `FR_TanI`, `FR_Tan`.

### Inverse trig now returns radians

- `FR_acos`, `FR_asin`, `FR_atan` gain an `out_radix` parameter
  and return radians at that radix (was degrees as `s16`).
- `FR_atan2(y, x, out_radix)` also returns radians.
- `FR_BAM2RAD` macro corrected (was off by a factor of 1024).

### Rounding improvements

- `FR_FixMuls` / `FR_FixMulSat`: add 0.5 LSB (`+0x8000`) before
  the `>>16` shift. Both now **round to nearest** instead of
  truncating.
- `FR_sqrt` / `FR_hypot`: the internal `fr_isqrt64` now rounds to
  nearest (remainder > root → +1). Worst-case error drops from
  <1 LSB to **≤ 0.5 LSB**.

### Improved exp / log accuracy

- **`FR_pow2` table expanded** from 17 entries (16 segments) to
  65 entries (64 segments, 260 bytes). Interpolation error drops
  by ~16×.
- **`FR_log2` table expanded** from 33 entries to 65 entries
  (6-bit index / 24-bit interpolation). Worst-case error ≤ 4 LSB
  at Q16.16.
- **`FR_MULK28` macro** added: multiplies any fixed-point value
  by a radix-28 constant using a 64-bit intermediate with
  round-to-nearest. ~9 decimal digits of precision in the
  constant.
- `FR_EXP` and `FR_POW10` now use `FR_MULK28` for the base
  conversion instead of shift-only macros. Much lower error.
- `FR_ln` and `FR_log10` also use `FR_MULK28` internally.
- **`FR_EXP_FAST`** and **`FR_POW10_FAST`** added as shift-only
  alternatives for 8-bit targets where 64-bit multiply is
  expensive.
- Four radix-28 constants added: `FR_kLOG2E_28`,
  `FR_krLOG2E_28`, `FR_kLOG2_10_28`, `FR_krLOG2_10_28`.

### New utility macros

- `FR_MIN`, `FR_MAX`, `FR_CLAMP` — standard min/max/clamp.
- `FR_DIV(x, xr, y, yr)` — fixed-point division with 64-bit
  pre-scaling. Now **rounds to nearest** (≤ 0.5 LSB error)
  instead of truncating. `FR_DIV_TRUNC` preserves the old
  truncating behavior for backward compatibility. `FR_DIV32` is
  the 32-bit-only truncating path.
- `FR_MOD(x, xr, y, yr)` — fixed-point modulus.

### Infrastructure

- Docker cross-compile size report (9 targets).
- `sync_version.sh` rewrite — `FR_MATH_VERSION_HEX` is the
  single source of truth for version numbers.
- CI auto-release job, Dependabot config.
- Documentation audit: 14 errors fixed across header, source,
  markdown, and HTML docs.

### Breaking changes from v2.0.0

| Change | v2.0.0 | v2.0.1 |
|--------|--------|--------|
| sin/cos return type | `s16` (s0.15) | `s32` (s15.16) |
| sin/cos 1.0 value | 32767 | 65536 (exact) |
| tan return format | s16.15 (radix 15) | s15.16 (radix 16) |
| tan saturation | `±(32767 << 15)` | `±INT32_MAX` |
| FR_acos/asin signature | `(input, radix)` → s16 degrees | `(input, radix, out_radix)` → s32 radians |
| FR_atan signature | `(input, radix)` → s16 degrees | `(input, radix, out_radix)` → s32 radians |
| FR_atan2 signature | `(y, x)` → s16 degrees | `(y, x, out_radix)` → s32 radians |
| FR_BAM2RAD | off by 1024× (bug) | correct |
| FR_DIV rounding | truncates toward zero | rounds to nearest (use `FR_DIV_TRUNC` for old behavior) |

---

## v2.0.0 — 2026

The first major revision in more than twenty years. v2 is a
bug-fix, precision, and feature release with a full test suite and
99% line coverage.

### 64-bit safety

v1 defined `s32` as `signed long`, which is
64 bits on LP64 platforms (Linux x64, macOS arm64). Every
fixed-point path that assumed `s32` was exactly 32 bits
silently produced wrong results on desktop hosts. v2 migrates all
typedefs to `<stdint.h>`
(`int8_t`…`int32_t`). C99 is now
mandatory.

### Numerical fixes

- `FR_FixMulSat` / `FR_FixMuls`: rewritten
  on an `int64_t` fast path with explicit saturation;
  v1 had an algebraic bug in the sign-combination logic.
- `FR_log2` / `FR_ln` / `FR_log10`:
  new leading-bit-position + 33-entry mantissa table with linear
  interpolation. v1 returned wrong values for non-power-of-2
  inputs.
- `FR_pow2` / `FR_EXP` / `FR_POW10`:
  corrected floor-toward-−∞ integer-part extraction.
  v1 gave wrong answers for negative non-integer inputs.
- `FR_atan2`: v1 was a placeholder that returned
  garbage. v2 is a correct octant-reduced arctan with max error
  ≤ 1°. The vestigial `radix` argument was
  dropped.
- `FR_atan`, `FR_Tan`, `FR_TanI`:
  wiring and overflow fixes.
- `FR_printNumD/F/H`: fixed undefined behavior on
  `INT_MIN` and a broken fraction extraction in the
  v1 code.
- `FR_DEG2RAD` / `FR_RAD2DEG`: macro bodies
  were swapped in v1. v2 fixes them and adds missing parentheses.

### New functionality

- **Radian-native trig**: `fr_sin`,
  `fr_cos`, `fr_tan`,
  `fr_sin_bam`, `fr_cos_bam`,
  `fr_sin_deg`, `fr_cos_deg`. Uses a new
  129-entry quadrant cosine table with round-to-nearest linear
  interpolation. Max error ≤ 1 LSB of s0.15 (~3e−5).
- **BAM macros**: `FR_DEG2BAM`,
  `FR_BAM2DEG`, `FR_RAD2BAM`,
  `FR_BAM2RAD`. BAM (16 bits per full circle) is the
  natural integer representation for phase accumulators and
  gives zero quantization at the wraparound.
- **Square root and hypot**: `FR_sqrt`
  uses a digit-by-digit integer isqrt on `int64_t`;
  `FR_hypot` computes `sqrt(x² + y²)`
  with no intermediate overflow across the full `s32`
  range.
- **Wave generator family**: `fr_wave_sqr`,
  `fr_wave_pwm`, `fr_wave_tri`,
  `fr_wave_saw`, `fr_wave_tri_morph`,
  `fr_wave_noise`. All are stateless and take a
  `u16` BAM phase. Suitable for embedded audio, LFOs,
  and control signals.
- **ADSR envelope generator**: linear-segment
  attack/decay/sustain/release with s1.30 internal state so very
  long durations at high sample rates still have non-zero
  per-sample increments.
- **Compile-time table size**:
  `-DFR_TRIG_TABLE_BITS=8` doubles table precision at
  the cost of a larger (257-entry) table. Default is 7 / 129
  entries.

### New documentation

- [API Reference](api-reference.md) —
  complete per-symbol reference with inputs, outputs, radix
  handling, and worst-case error.
- `CONTRIBUTING.md` — PR expectations,
  portability rules, commit format.
- `tools/interp_analysis.html` — interactive
  Chart.js comparison of seven interpolation methods on the trig
  table.
- This documentation site (the one you're reading).

### Breaking changes

- `FR_NUM(i, f, r)` → `FR_NUM(i, f, d, r)`. The v1 form was broken (it ignored `f`
  entirely), so any caller was already getting wrong results.
- `FR_atan2(y, x, radix)` → `FR_atan2(y, x)`. The `radix` parameter was vestigial.
- `FR_RESULT` and the `FR_E_*` codes are
  gone. `inv()` returns `bool`;
  `add()` / `sub()` /
  `setrotate()` return `void`. Math
  functions use named sentinels `FR_DOMAIN_ERROR`,
  `FR_OVERFLOW_POS`, `FR_OVERFLOW_NEG`.
- `FR_SQUARE` and `FR_FIXMUL32u` removed
  — use `FR_FixMuls` / `FR_FixMulSat`,
  which now have an `int64_t` fast path and work at any
  radix.
- `FR_NO_INT64` and `FR_NO_STDINT` build
  flags removed. Every modern C99 toolchain ships
  `<stdint.h>` and 64-bit arithmetic.

### Test suite

v2 ships with a full test suite covering **99%** of library
source lines, plus a characterization suite (`test_tdd.cpp`)
that pins numerical behavior to bit-exact reference values.

## v1.0.3 — 2025

Test-coverage release. Overall line coverage went from 4% to 72%
with four new test files
(`test_comprehensive.c`,
`test_overflow_saturation.c`,
`test_full_coverage.c`,
`test_2d_complete.cpp`). Added a GitHub Actions CI with
multi-platform (Linux, macOS) and multi-compiler (gcc, clang)
matrices, cross-compilation for ARM and RISC-V, and 32-bit
compatibility testing.

Also fixed a broken `FR_atan` implementation, corrected
`FR_PI` / `FR_2PI` / `FR_E`
declarations to use `const`, and fixed
`XFormPtI` test assumptions.

## v1.02 — first public release

Basic fixed-point operations, 2D transforms, and integer-degree
trigonometry. This is the version that shipped inside the original
Palm Pilot Inkstorm application.

## v1.01 — internal development

Naming conventions cleanup and an initial test framework. Never
released publicly.

## Timeline

FR_Math has been in continuous service since **2000**,
when it was written to run 2D graphics transforms on 16 MHz 68k
Palm Pilots for Trumpetsoft's *Inkstorm*. It has since
been ported to ARM, x86, MIPS, RISC-V, and a menagerie of 8- and
16-bit embedded targets. The current release has a full test
suite, a bit-exact numerical specification, and CI on every push.
