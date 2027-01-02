# Changelog

## Unreleased

- Fixed: with the unwinder of GCC on Unix, `unwindtrail_get_region_start()` gave the
  region of another function for a frame without unwind data. It gives 0 now. If
  the unwinder has no lookup of functions, as on 32-bit ARM, it also gives 0 for a
  recursive call.
- Fixed: `unwindtrail_find_enclosing_function()` works in cross builds without an emulator,
  and `unwindtrail_get_region_start()` gives the region of recursive calls there.
- Removed: the GCC mode, that is `unwindtrail_backtrace_gcc()`,
  `LIBUNWINDTRAIL_ITANIUM_GCC_SEH` and `_Unwind_GetDataRelBase`
  ([decision 0002](docs/decisions/0002-extent-of-the-api.md)). If the callback stops a
  walk, the result is always that of the callback. GCC returns an error there.
- Removed: the CMake option `LIBUNWINDTRAIL_FIND_PC_MODE`. The library finds out at run
  time how the unwinder looks up a function.
- Fixed: a walk that finds no frame is an error on every system. With the unwinder
  of LLVM it counted as complete.
- Fixed: `<libunwindtrail/details/platform_config.h>` accepts only the targets in the
  table of the README. It accepted others as well, among them Linux on i386 with Clang,
  Android on riscv64, 32-bit ARM with the soft-float ABI, and big-endian arm64.
- Fixed: a walk that ends at a call through a null function pointer is an error, if
  the unwinder marks the interrupted frame. It counted as complete.
- Fixed: flags that cause a warning, such as `-static-libgcc` with Clang, no longer
  stop the configuration with the message that there is no unwinder.
- Fixed: other linker flags in an existing build tree make CMake look at the unwinder
  again. It kept what it had found out about the old one.
- Fixed: on ppc64le, a library built with Clang could in very rare cases crash at a
  frame without unwind data.
- New: 32-bit x86 (i386) on Linux with GCC, and on FreeBSD, OpenBSD and
  NetBSD. No register can be read there.
- New: Linux on 32-bit ARM (armhf). Programs need `-funwind-tables`. The
  language-specific data and the registers are not available there.
- New: a test that the public headers work in C99 and C++98. The functional
  tests need a C++ compiler now.
- New: a test that a program without `unwindtrail::itanium` keeps the `<unwind.h>` of
  its compiler.
- New: programs may include `<libunwindtrail/details/platform_config.h>` to find
  out whether the target is supported.
- New: a test with a backtrace in a signal handler.
- New: on Unix, the library itself allocates no memory and takes no lock.
- Removed: `unwindtrail_get_text_rel_base()`, `UNWINDTRAIL_CAP_TEXT_REL_BASE` and
  `_Unwind_GetTextRelBase`
  ([decision 0002](docs/decisions/0002-extent-of-the-api.md)).
- Changed: `unwindtrail_find_enclosing_function()` takes a `const void *`.
  `_Unwind_FindEnclosingFunction` keeps its type.
- The tests use the current sources of stacktrail, which now walks the stack with
  this library. The patch for it is gone.

## 0.4.0

The project follows the template
[cmake-canonical](https://github.com/dirkjink/cmake-canonical)
([decision 0001](docs/decisions/0001-adopt-cmake-canonical.md)). The functions,
types and enumerators `unwindtrail_*` and `UNWINDTRAIL_*` are unchanged;
these names are not:

| 0.3 | 0.4 |
| --- | --- |
| `find_package(unwindtrail 0.3)` | `find_package(libunwindtrail 0.4)`; the targets keep their names |
| `<unwindtrail/unwind.h>` | `<libunwindtrail/libunwindtrail.h>` |
| `<unwindtrail/itanium_compat.h>` | `<libunwindtrail/itanium.h>` |
| `UNWINDTRAIL_COMPAT_GCC_SEH` | `LIBUNWINDTRAIL_ITANIUM_GCC_SEH` |
| `UNWINDTRAIL_API`, `UNWINDTRAIL_STATIC` | `LIBUNWINDTRAIL_EXPORT`, `LIBUNWINDTRAIL_STATIC_DEFINE`, in `<libunwindtrail/export.h>` |
| `unwindtrail_compat_*` (inline helpers) | `unwindtrail_itanium_*` |
| CMake options `UNWINDTRAIL_*` | `LIBUNWINDTRAIL_*` |

- New: `<libunwindtrail/version.h>`, the API reference, a fuzz target for the
  core, a unit test for the backend on Unix, and a check of the supported
  targets with Clang.
- Fixed: a test did not compile on macOS, FreeBSD and OpenBSD, and another one
  expected of macOS that every function has a code region of its own.
- New on Windows: MinGW with GCC or Clang, and clang-cl. MinGW uses the
  unwinder of the compiler, so the compiler and not the system chooses the
  backend (`itanium/` or `windows/`).
- The API reference names the original in `<unwind.h>` of each function, with a
  link to its documentation, and the differences from it. The new page
  "Differences from `<unwind.h>`" has them all.
- New: Android, NetBSD, DragonFly BSD, Linux on riscv64 and ppc64le, Windows on
  ARM with MinGW and Clang, and Intel's compiler icx on Linux.
- The options `UNWINDTRAIL_UNIX_*` are called `LIBUNWINDTRAIL_ITANIUM_*`.
- Debug builds of the library have the suffix `d`; the soname is
  `libunwindtrail.so.0.4`.
- CMake 3.28 or newer is required.
- Removed: `UNWINDTRAIL_WARNINGS_AS_ERRORS` (use
  `CMAKE_COMPILE_WARNING_AS_ERROR`), `UNWINDTRAIL_BUILD_EXAMPLES` (the example is
  a test now), and `UNWINDTRAIL_PORTABLE_TESTS_ONLY` with its mock of an
  installed package; the tests of the core run in every static build.
- The documents are no longer installed, only the license.

## 0.3.0 — unwindtrail

- Renamed former winunwind project, C API, include paths, CMake targets,
  package and integration option to unwindtrail. Breaking public rename;
  no legacy aliases or old binary compatibility.
- Retained native MSVC x64 backend. Added native Unix backend for Linux,
  macOS, FreeBSD and OpenBSD on x86-64/AArch64, using checked native
  runtime linkage and a shared callback/termination core.
- Added capability bitmask, provider-specific optional metadata queries,
  deliberate minimal register support and exact-function boundary
  calibration. Required native functions are never replaced with stubs.
- Added four push-core tests and six native Unix cases (including DSO,
  recursion, threads and nesting); extended compatibility and unmodified
  Stacktrail source tests to the native Unix backend.
- Added Unix presets, installed-package test script, and Linux/macOS/
  FreeBSD/OpenBSD CI jobs. See the validation report for executed tests.

## 0.2.1 (winunwind)

- Reviewed the actual current Stacktrail master commit (2026-12-28): all
  three Unwind functions it uses were already available.
- Hardened shared frame validation against a raw return IP of 1, which
  the consumer would normalize to zero. Demonstrated regression against
  0.2.0.
- Added pinned, byte-identical BSD-3-Clause Stacktrail source fixtures and
  12 deterministic regression cases across both callback-result policies
  and both IP-accessor branches; four additional Windows backend cases.
- Added a separate opt-in Stacktrail CMake discovery patch, real link-probe
  fixture and selection regression, plus a native installed-package probe
  in CI. The patch is not a full Stacktrail MSVC port.
- Documented source findings, remaining MSVC barriers, test scope and
  partial-trace semantics. No public unwind signatures changed.

## 0.2.0 (winunwind)

- Audited all original Level I and relevant LSB/GCC/LLVM extensions.
- Added real read-only inspection of native handler data and its source
  aliases (integer/pointer return conventions); no exception handler is run.
- Added metadata image-base accessor and opt-in GCC SEH relative-base
  conventions; pointer/word/signed-word types and LLVM's reason-code alias.
- Added opt-in GCC SEH callback-result policy without another visible stack
  frame. Retained default LLVM-style propagation.
- Adapted compatibility getters to the non-const ABI function-pointer
  signatures while keeping the prefixed context getter API const-correct.
- Dynamically prefer RtlVirtualUnwind2, using its bounds, error status and
  machine-frame indication. Preserve legacy fallback on older hosts.
- Corrected separation of attribution PC from actual instruction PC;
  reject unsafe decoding across function boundaries.
- Validate executable address before metadata lookup, reject guard and
  inaccessible return slots, validate range arithmetic and make failures
  transactional.
- Added portable and native regression cases, including synthetic
  dynamically registered function tables, machine-frame/status injection,
  both source compatibility modes and stronger boundary behavior.
- Updated installable documentation and versioned package.

## 0.1.0 (winunwind)

Initial Windows x64 read-only walker and source-compatibility subset.
