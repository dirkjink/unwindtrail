# unwindtrail

<!-- The build badge shows the required check "Build" on main, not the
     workflow: that also fails for a job on which "Build" does not depend,
     such as the dependency scan, or a macOS job that gets no runner in a
     project that has one and lets "Build" only warn about it (build.yml).
     main is checked at night, so a new commit has no result until then. -->
[![Build](https://img.shields.io/github/check-runs/dirkjink/unwindtrail/main?nameFilter=Build&label=Build)](https://github.com/dirkjink/unwindtrail/actions/workflows/build.yml?query=branch%3Amain)
[![CodeQL](https://github.com/dirkjink/unwindtrail/actions/workflows/codeql.yml/badge.svg?branch=main)](https://github.com/dirkjink/unwindtrail/actions/workflows/codeql.yml)
[![Docs](https://github.com/dirkjink/unwindtrail/actions/workflows/docs.yml/badge.svg?branch=main)](https://dirkjink.github.io/unwindtrail/)
[![Coverage](https://dirkjink.github.io/unwindtrail/coverage/badge.svg)](https://dirkjink.github.io/unwindtrail/coverage/)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/dirkjink/unwindtrail/badge)](https://scorecard.dev/viewer/?uri=github.com/dirkjink/unwindtrail)
[![License](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![C](https://img.shields.io/badge/C-23-00599C?logo=c&logoColor=white)](https://en.cppreference.com/w/c/23)

Backtraces of the current thread for C and C++, with the unwinder that the
platform already has: that of the compiler on Linux, Android, macOS, the BSDs
and with MinGW, and that of Windows with MSVC and clang-cl. The library `libunwindtrail` has the
same functions everywhere. With the CMake target `unwindtrail::itanium`,
programs written for `<unwind.h>` compile unchanged, as long as they only
read the stack.

It does not throw or catch exceptions, does not replace the runtime of the
compiler, and does not look up names or lines.

| System | Processor | Compiler | Unwinder |
| --- | --- | --- | --- |
| Linux | x86-64, x86 (32-bit, GCC only), arm64, ARM (32-bit, armhf), riscv64, ppc64le | GCC, Clang, Intel icx (x86-64) | of the compiler |
| Android | x86-64, arm64 | Clang of the NDK (r27 or newer) | of the compiler |
| macOS | x86-64, arm64 | AppleClang, Clang | of the system |
| FreeBSD, OpenBSD | x86-64, x86 (32-bit), arm64 | GCC, Clang | of the compiler |
| Windows | x64 | MSVC 19.44 (Visual Studio 2022 17.14) or newer, clang-cl | `RtlVirtualUnwind2`, else `RtlVirtualUnwind` |
| NetBSD, DragonFly BSD | x86-64; NetBSD also x86 (32-bit) and arm64 | GCC 13 or Clang 18, or newer | of the compiler |
| Windows | x64 | MinGW-w64 with GCC or Clang | of the compiler |
| Windows | arm64 | MinGW-w64 with Clang | of the compiler |

What was tested, and where: [docs/validation.md](docs/validation.md).

## Use

```cmake
find_package(libunwindtrail 0.4 CONFIG REQUIRED)
target_link_libraries(app PRIVATE unwindtrail::unwindtrail)   # <libunwindtrail/libunwindtrail.h>
target_link_libraries(app PRIVATE unwindtrail::itanium)       # or: <unwind.h>
```

```c
#include <libunwindtrail/libunwindtrail.h>
#include <stdio.h>

static unwindtrail_reason_code print(unwindtrail_context *frame, void *data) {
  (void)data;
  printf("%p\n", (void *)unwindtrail_get_ip(frame));
  return UNWINDTRAIL_NO_REASON;  // anything else stops the walk
}

int main(void) { return unwindtrail_backtrace(print, NULL) != UNWINDTRAIL_END_OF_STACK; }
```

The same with `<unwind.h>`: [tests/example/driver.c](libunwindtrail/tests/example/driver.c).
A frame is valid only during the callback. The address is the return address;
to look up the function or line, use the address minus 1, unless
`unwindtrail_get_ip_info()` reports 1.

| Function | `<unwind.h>` | MSVC, clang-cl | Unix, MinGW |
| --- | --- | --- | --- |
| `unwindtrail_backtrace` | `_Unwind_Backtrace` | yes | yes |
| `unwindtrail_backtrace_gcc` | `_Unwind_Backtrace` as in GCC | yes | yes |
| `unwindtrail_get_ip` | `_Unwind_GetIP` | yes | yes |
| `unwindtrail_get_ip_info` | `_Unwind_GetIPInfo` | flag only with `RtlVirtualUnwind2` | flag if the unwinder has it |
| `unwindtrail_get_cfa` | `_Unwind_GetCFA` | stack pointer | if the unwinder has it |
| `unwindtrail_get_gr`, `unwindtrail_try_get_gr` | `_Unwind_GetGR` | registers that can be recovered | only RIP, on x86-64 |
| `unwindtrail_get_region_start` | `_Unwind_GetRegionStart` | yes | if the unwinder has it |
| `unwindtrail_get_language_specific_data` | `_Unwind_GetLanguageSpecificData` | data of the handler, no LSDA | LSDA, if the unwinder has it; not with MinGW or on 32-bit ARM |
| `unwindtrail_find_enclosing_function` | `_Unwind_FindEnclosingFunction` | yes | if the unwinder has it |
| `unwindtrail_get_capabilities` | | yes | yes |

What is not available gives 0 or null, and `unwindtrail_get_capabilities()`
tells which queries the unwinder answers. All details:
[API reference](https://dirkjink.github.io/unwindtrail/api/libunwindtrail/).

Some functions behave differently from those of GCC and LLVM:
[docs/differences.md](docs/differences.md).

A build that has another solution for targets without support can ask first. This
check compiles only on a target of the table above; building the library itself also
needs a compiler with C23:

```cmake
include(CheckCSourceCompiles)
set(CMAKE_REQUIRED_INCLUDES <source of unwindtrail>/libunwindtrail)
check_c_source_compiles("
  #include <libunwindtrail/details/platform_config.h>
  int main(void) { return 0; }" HAVE_UNWINDTRAIL_TARGET)
```

## Build

With the presets (Linux, needs [vcpkg](https://dirkjink.github.io/cmake-canonical/guide/vcpkg/) and Ninja):

```sh
export VCPKG_ROOT=~/vcpkg
cmake --workflow --preset ci                         # static, Release, -Werror, all tests
cmake --preset tidy && cmake --build --preset tidy   # clang-tidy, findings are errors
```

Without vcpkg, on every system:

```sh
cmake -S . -B build/platform -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON
cmake --build build/platform
ctest --test-dir build/platform --output-on-failure
cmake --install build/platform --prefix <prefix>
```

`.github/scripts/test-platform.sh` runs every combination with GCC or Clang,
on a Unix system or in a shell of MSYS2. A shared library built by GCC for
MinGW needs `libgcc_s_seh-1.dll` at run time, like other programs of GCC.
`.github/scripts/test-cross.sh` runs the tests for armhf, i386, riscv64,
ppc64le and Android in an emulator.
With Visual Studio, choose the toolset and the configuration:

```powershell
cmake -S . -B build/platform -G "Visual Studio 17 2022" -A x64 -T "v143,version=14.44"
cmake --build build/platform --config Release
ctest --test-dir build/platform -C Release --output-on-failure
```

For clang-cl, the toolset is `-T ClangCL`.

Options for Unix systems and MinGW:

| Option | Meaning |
| --- | --- |
| `LIBUNWINDTRAIL_ITANIUM_LIBRARIES` | libraries of the unwinder: `AUTO` tries the default of the compiler, `gcc_s`, `unwind` and `c++abi`; `DEFAULT` only the first; or a list |
| `LIBUNWINDTRAIL_REQUIRE_IP_INFO` | stop if the unwinder has no `_Unwind_GetIPInfo()` |
| `LIBUNWINDTRAIL_FIND_PC_MODE` | how the unwinder looks up a function: `AUTO` finds out by running a test, `EXACT`, `RETURN_ADDRESS`, `DISABLED`. A cross build cannot run the test and switches the query off, unless the mode is set |
| `LIBUNWINDTRAIL_ITANIUM_DISABLE_OPTIONAL` | use none of the optional queries, to test the fallback |

A process should use one unwinder only; do not link a second one. The library is
configured for the unwinder it was built with: link a static library only into
programs that use the same one.

## Limits

- Only the current thread, and only reading.
- Inlined functions and tail calls have no frame of their own. A walk ends
  early at code without unwind data. On Unix its result is then the same as at the end
  of the stack, unless it found no frame at all. GCC on ppc64le tells the two apart:
  there it is an error.
- Signal handlers: on Unix, the library itself allocates no memory and takes no lock.
  Whether a backtrace is safe there depends only on the unwinder of the system, which
  can do both, above all in the first backtrace: take one before, outside the handler.
- Not safe on Windows in a crash handler or under the loader lock. A damaged stack can
  crash the unwinder on every system.
- On 32-bit ARM, compilers write no unwind data for C unless told to: compile the
  program with `-funwind-tables`. There, even a walk that failed cannot be told from
  one that reached the end.
- Only the systems and processors in the table at the top; elsewhere the build stops
  with an error.

## Documentation

- [Design](docs/design.md): how both backends work
- [Differences from `<unwind.h>`](docs/differences.md), function by function
- [Use by stacktrail](docs/stacktrail.md)
- [ABI audit](docs/abi-audit.md), [validation](docs/validation.md), [changelog](CHANGELOG.md)
- [Decision 0001](docs/decisions/0001-adopt-cmake-canonical.md): the project
  follows the template [cmake-canonical](https://github.com/dirkjink/cmake-canonical),
  and where it differs
- [Decision 0002](docs/decisions/0002-extent-of-the-api.md): which functions of
  `<unwind.h>` the library has

The rules are in the [specification](https://dirkjink.github.io/cmake-canonical/spec/) of the template,
the most important ones in [CONVENTION.md](CONVENTION.md). How to contribute:
[CONTRIBUTING.md](CONTRIBUTING.md). The docs site, with the test evidence, the
coverage report and the API reference, is published at
<https://dirkjink.github.io/unwindtrail/>.

License: [MIT](LICENSE). The files of stacktrail that the tests use are
under the [BSD-3-Clause](LICENSES/BSD-3-Clause.txt) license; they are not part
of the library.
