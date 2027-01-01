# Validation

What was built and tested for version 0.4.0, and where. A platform counts as
tested only if the tests ran on it.

| Platform | Compiler | Result |
| --- | --- | --- |
| Linux x86-64 | GCC 13, GCC 14, Clang 20 | all tests passed (2026-12-31, on a local machine) |
| Linux arm64 | GCC 14 | all tests passed in the emulator QEMU; on hardware not run yet, job "Linux arm64" |
| Linux riscv64, ppc64le | GCC 14 | all tests passed in the emulator QEMU |
| Linux x86-64 | Intel icx 2026.3 | all tests passed (on a local machine) |
| Android x86-64 | Clang 19 (NDK r28c) | all tests passed with the C library and linker of Android on a Linux kernel; in the emulator not run yet, workflow "Targets" |
| Android arm64 | Clang 19 (NDK r28c) | built, tests not run |
| macOS arm64, x86-64 | AppleClang | all tests passed in CI before the change below |
| FreeBSD 14.4, OpenBSD 8.0, x86-64 | Clang | all tests passed in CI before the change below |
| NetBSD 11.1, DragonFly BSD 6.4.2, x86-64 | | not built yet, workflow "BSD" |
| BSDs on arm64 | | not built |
| Windows x64 | MSVC 19.44 | all tests passed in CI before the change below |
| Windows x64 | MinGW-w64 with GCC 14, Clang 19, Clang 23 (LLVM's unwinder) | all tests passed in Wine; on Windows not run yet, job "MinGW" |
| Windows arm64 | MinGW-w64 with Clang 23 | built, tests not run yet, job "MinGW" |
| Windows x64 | clang-cl | not built yet, job "Windows" |

"CI" is the [run for pull request 1](https://github.com/dirkjink/unwindtrail/actions/runs/53052074978)
of 2026-12-31 and the workflow
[BSD](https://github.com/dirkjink/unwindtrail/actions/workflows/bsd.yml) for the
same commit. After it, the backend for `<unwind.h>` moved from `unix/` to
`itanium/`, and the other targets were added. The current results are in the
[Build](https://github.com/dirkjink/unwindtrail/actions/workflows/build.yml)
workflow.

For clang-cl there is only indirect evidence: the code in `windows/` and its
tests, compiled by Clang for MinGW with the check of the ABI bypassed, passed
in Wine.

## On Linux

- Debug and Release, static and shared, in the build tree and against the
  installation; and once with `LIBUNWINDTRAIL_ITANIUM_DISABLE_OPTIONAL`, so that
  only `_Unwind_Backtrace()` and `_Unwind_GetIP()` are used.
- AddressSanitizer and UndefinedBehaviorSanitizer (preset `asan`).
- The fuzz target `libunwindtrail.walk.fuzz`: 30 seconds with libFuzzer, about
  9.6 million inputs, without a finding.
- `libunwindtrail.details.platform_config.targets`: Clang compiles the platform
  header for all supported targets and rejects others. This checks how the
  targets are recognized, not the code for them.
- Two builds of the library at different paths are identical, with GCC 13 and
  with Clang 20.

The unwinder of GCC looks up a function by a return address, not by the
address itself; the configuration found that out
(`LIBUNWINDTRAIL_FIND_PC_MODE`).

Every test with what it checks and why:
[test evidence](https://dirkjink.github.io/unwindtrail/tests/test-evidence/).

## What the tests do not show

- The tests with stacktrail build the two source files of stacktrail that walk
  the stack, with substitutes for the rest. They do not build stacktrail.
- No test damages the real stack or interrupts a program with a signal.
