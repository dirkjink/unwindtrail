# Changelog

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
