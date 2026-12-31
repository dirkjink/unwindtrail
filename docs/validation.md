# Validation

What was built and tested for version 0.4.0, and where. A platform counts as
tested only if the tests ran on it.

| Platform | Compiler | Result |
| --- | --- | --- |
| Linux x86-64 | GCC 13, GCC 14, Clang 20 | all tests passed (2026-12-31, on a local machine) |
| Linux arm64 | | not built |
| macOS arm64, x86-64 | AppleClang | not built yet; job "macOS" of the Build workflow |
| FreeBSD, OpenBSD, x86-64 | Clang | not built yet; workflow "BSD" |
| FreeBSD, OpenBSD, arm64 | | not built |
| Windows x64 | MSVC 19.44 | not built yet; job "Windows" of the Build workflow |

"Not built yet" means that a workflow exists, but had not run for this
version when this page was written. The current results are in the
[Build](https://github.com/dirkjink/unwindtrail/actions/workflows/build.yml) and
[BSD](https://github.com/dirkjink/unwindtrail/actions/workflows/bsd.yml)
workflows.

The [run for 0.3.0](https://github.com/dirkjink/unwindtrail/actions/runs/53042429397)
passed on Windows. [On macOS, FreeBSD and OpenBSD](https://github.com/dirkjink/unwindtrail/actions/runs/53042429329)
a test did not compile, because its variable `index` clashed with a function
of the system. This is fixed in 0.4.0, but the tests have not run there since.

## On Linux

- Debug and Release, static and shared, in the build tree and against the
  installation; and once with `LIBUNWINDTRAIL_UNIX_DISABLE_OPTIONAL`, so that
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
