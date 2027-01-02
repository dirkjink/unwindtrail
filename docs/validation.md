# Validation

What was built and tested for version 0.4.0 and the changes since, and where. A
platform counts as tested only if the tests ran on it.

| Platform | Compiler | Test | Result |
| --- | --- | --- | --- |
| Linux x86-64 | GCC 13, GCC 14, Clang 18, Clang 20 | CI | all tests passed |
| Linux x86-64 | Intel icx 2026.3 | CI | all tests passed |
| Linux x86-64 | Clang 19 with the unwinder of LLVM 19 | manual | all tests passed (`cb22014`, 2027-01-02) |
| Linux arm64 | GCC 13, Clang 18 | CI | all tests passed |
| Linux arm64 | GCC 14 | manual | all tests passed in the emulator QEMU (`73090ab`, 2027-01-01) |
| Linux x86 (i386) | GCC 13 | CI | all tests passed in the emulator QEMU |
| Linux x86 (i386) | GCC 13 | manual | all tests passed, directly on an x86-64 kernel (`06092e8`, 2027-01-01) |
| Linux ARM (armhf) | GCC 13 | CI | all tests passed in the emulator QEMU |
| Linux ARM (armhf) | Clang 18 | manual | all tests passed in the emulator QEMU (`b615f67`, 2027-01-01) |
| Linux riscv64, ppc64le | GCC 13 | CI | all tests passed in the emulator QEMU |
| Linux riscv64, ppc64le | GCC 14 | manual | all tests passed in the emulator QEMU (`73090ab`, 2027-01-01) |
| Linux ppc64le | Clang 18 | manual | all tests passed in the emulator QEMU (`cb22014` with the new test for this target, 2027-01-02) |
| Android x86-64 | Clang 21 (NDK 30) | CI | all tests passed in the emulator of the Android SDK |
| Android x86-64 | Clang 19 (NDK r28c) | manual | all tests passed with the C library and linker of Android on a Linux kernel (`73090ab`, 2027-01-01) |
| Android arm64 | Clang 19 (NDK r28c) | manual | built, tests not run (`73090ab`, 2027-01-01) |
| macOS 15 arm64, x86-64 | AppleClang 17 | CI | all tests passed |
| FreeBSD 14.4, x86-64 | Clang 19 | CI | all tests passed |
| OpenBSD 8.0, NetBSD 11.1, x86-64 | Clang 22 | CI | all tests passed |
| DragonFly BSD 6.4.2, x86-64 | GCC 14 | CI | all tests passed |
| FreeBSD 14.4, x86 (32-bit programs on x86-64) | Clang 19 | CI | all tests passed |
| OpenBSD 8.0, x86 (i386) | Clang 22 | manual | all tests passed in an emulated machine (`f0eda1f`, 2027-01-01) |
| NetBSD 11.1, x86 (i386) | Clang 22 | CI | all tests passed |
| BSDs on arm64 | | | not built |
| Windows x64 | MSVC 19.44 | CI | all tests passed |
| Windows x64 | clang-cl 19 | CI | all tests passed |
| Windows x64 | MinGW-w64 with GCC 16, Clang 23 (LLVM's unwinder) | CI | all tests passed |
| Windows x64 | MinGW-w64 with GCC 14, Clang 19 | manual | all tests passed in Wine (`73090ab`, 2027-01-01) |
| Windows arm64 | MinGW-w64 with Clang 23 | CI | all tests passed |

"CI" is the run of 2027-01-01 for commit `331f9be` of
[pull request 7](https://github.com/dirkjink/unwindtrail/pull/7), in the workflows
[Build](https://github.com/dirkjink/unwindtrail/actions/runs/53187373330),
[BSD](https://github.com/dirkjink/unwindtrail/actions/runs/53187373346) and
[Targets](https://github.com/dirkjink/unwindtrail/actions/runs/53187373273).
The current results are in the
[Build](https://github.com/dirkjink/unwindtrail/actions/workflows/build.yml),
[BSD](https://github.com/dirkjink/unwindtrail/actions/workflows/bsd.yml) and
[Targets](https://github.com/dirkjink/unwindtrail/actions/workflows/targets.yml)
workflows.

"manual" is a test started by hand on a local machine. The result names the
commit and the date.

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
- No test damages the real stack.
- The test that takes a backtrace in a signal handler is left out on Windows, and in
  QEMU for i386 and ppc64le, where the unwinder of GCC crashes at the frame of the
  emulator. On macOS, OpenBSD and 32-bit ARM it accepts a walk that ends at the handler.
