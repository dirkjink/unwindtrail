# unwindtrail

**Portable read-only stack unwinding for C and C++ consumers.**

unwindtrail 0.3.0 (formerly winunwind) is a standalone MIT-licensed C23
project, with CMake, for collecting the current thread's stack frames.
It exposes a uniform prefixed API and an opt-in source-compatible subset
of the Itanium/GCC/LLVM unwind interface, including the three operations
used by Stacktrail. It is not a full C++ exception-handling runtime and
does not replace the platform's compiler runtime.

## Platforms and backends

| System | Initial architecture scope | Compiler / backend |
|---|---|---|
| Windows | x86-64 (native x64) | MSVC 19.44+ (VS 2022 17.14+); Windows virtual unwind APIs |
| Linux | x86-64, AArch64 | GCC or Clang; native compiler unwind runtime |
| macOS | x86-64, arm64 | AppleClang or Clang; native system unwind runtime |
| FreeBSD | x86-64, AArch64 | GCC or Clang; native compiler unwind runtime |
| OpenBSD | x86-64, AArch64 | GCC or Clang; native compiler unwind runtime |

The Unix backend is shared by the four systems. It uses the actual
compiler-provided `<unwind.h>` and the selected native runtime, so it
does not parse DWARF, compact unwind or other object metadata itself.
Configuration verifies both declarations and executable linking.
The Windows backend retains its native PE/SEH implementation.

**Validation status:** Linux x86-64/GCC has been built and tested locally,
including Debug/Release and both linkages. Windows, macOS and BSD native
CI workflows are provided, but their results have not been obtained in
this delivery. AArch64 is implemented in the Unix backend but not locally
validated. See [VALIDATION.md](docs/VALIDATION.md).

### Build on Linux, macOS, FreeBSD or OpenBSD

Requires CMake 3.25+, a GCC/Clang-family compiler that supports CMake's
C23 dialect, native unwind headers/runtime, and Ninja for the presets.
For all Stacktrail-specific tests use CMake 3.28+. Install these
prerequisites using the platform's normal package manager if necessary.

```sh
cmake --preset unix-debug
cmake --build --preset unix-debug
ctest --preset unix-debug
```

The other presets are `unix-release`, `unix-shared-debug`, and
`unix-shared-release`. Or use your own generator:

```sh
cmake -S . -B out/custom -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON
cmake --build out/custom
ctest --test-dir out/custom --output-on-failure
cmake --install out/custom --prefix "$PWD/install"
```

The example is at `out/custom/bin/unwindtrail_example` for single-config
generators. To run the regression suite, install, link an external
consumer and configure the real Stacktrail discovery probe in one command:

```sh
sh scripts/test-unix.sh Release ON
```

Native runtime selection first tries the compiler driver's default, then
`gcc_s`, `unwind`, `c++abi`, and `c++abi;pthread` until the two required
functions link. The actual configured link line is displayed; it is not
a guarantee of a particular runtime vendor. The application must use a
compatible unwind runtime throughout the process; do not arbitrarily mix
competing unwind implementations. To override selection, set
`UNWINDTRAIL_UNIX_LIBRARIES=DEFAULT` or an explicit list of libraries.

The build probes optional queries individually. It additionally runs
a small function-boundary test to determine whether the provider's
`_Unwind_FindEnclosingFunction` takes an exact PC or a return PC.
Cross builds without an emulator disable this optional operation by
default. Set `UNWINDTRAIL_FIND_PC_MODE=EXACT` or `RETURN_ADDRESS` only if the
target runtime's behavior is known; `DISABLED` always disables it.
`UNWINDTRAIL_REQUIRE_IP_INFO=ON` rejects a Unix runtime without IPInfo support.
`UNWINDTRAIL_UNIX_DISABLE_OPTIONAL=ON` exercises the minimal-provider fallback
even on systems that implement all optional queries.

### Build with Visual Studio 2022 17.14

Install Desktop development with C++, v143 x64 toolset **14.44** (compiler
19.44), a Windows SDK with x64 unwind declarations, and CMake 3.25+.
MSVC 17.14 does not implement every ISO C23 feature: the build explicitly
uses and checks `/std:clatest`, with isolated native extensions; Unix
targets require the C23 dialect without GNU language-mode extensions.

```powershell
cmake --preset msvc-static
cmake --build --preset msvc-static-debug
ctest --preset msvc-static-debug
cmake --build --preset msvc-static-release
ctest --preset msvc-static-release
```

For a DLL: configure `msvc-shared`, then build/test
`msvc-shared-debug` or `msvc-shared-release`. The presets pin toolset 14.44.
Install with:

```powershell
cmake --install out/msvc-static --config Release --prefix "$pwd/install"
```

### CMake integration

```cmake
find_package(unwindtrail 0.3 CONFIG REQUIRED)
target_link_libraries(my_target PRIVATE unwindtrail::unwindtrail)
```

Point `CMAKE_PREFIX_PATH` at the installation prefix.
Use `#include <unwindtrail/unwind.h>` for the preferred public API.
An optional source-compatibility target exposes the read-only aliases:

```cmake
target_link_libraries(my_target PRIVATE unwindtrail::itanium)
```

Only that target adds the isolated compatibility `<unwind.h>` include
directory. Existing object files must be rebuilt with the shim. Do not mix
it with the native `unwind.h` in the same translation unit, or use it for
actual exception handling. No external reserved `_Unwind_*` symbols are
defined by unwindtrail. Deploy a shared library using the normal loader
rules of the platform.

## API and availability

| Prefixed function | Source alias | Windows | Unix |
|---|---|---|---|
| `unwindtrail_backtrace` | `_Unwind_Backtrace` | Native | Native |
| `unwindtrail_backtrace_gcc` | `_Unwind_Backtrace` (GCC mode) | Alternative stop policy | Alternative stop policy |
| `unwindtrail_get_ip` | `_Unwind_GetIP` | Raw IP | Raw IP |
| `unwindtrail_get_ip_info` | `_Unwind_GetIPInfo` | Modern API flag, otherwise 0 | Native when available, otherwise flag 0 |
| `unwindtrail_get_cfa` | `_Unwind_GetCFA` | Virtual cursor SP | Native CFA when available |
| `unwindtrail_get_gr` | `_Unwind_GetGR` | Recoverable x64 nonvolatile GRs, SP/IP | RIP on x86-64 only |
| `unwindtrail_try_get_gr` | — | Distinguishes unavailable values | Same |
| `unwindtrail_get_region_start` | `_Unwind_GetRegionStart` | Runtime-function region | Native when available |
| `unwindtrail_get_language_specific_data` | `_Unwind_GetLanguageSpecificData` | Opaque handler data, NOT DWARF LSDA | Native LSDA when available |
| `unwindtrail_find_enclosing_function` | `_Unwind_FindEnclosingFunction` | Exact PC in a metadata range | Calibrated native exact-PC lookup when available |
| `unwindtrail_get_text_rel_base` | GCC SEH alias on Windows | Image base | Unavailable (0) |
| `unwindtrail_get_capabilities` | — | Backend capability bitmask | Backend capability bitmask |

Missing optional metadata returns 0 (NULL for enclosing-function lookup),
and a clear capability bit indicates the query is unavailable. A set bit
does not imply data for every individual frame. On Unix deliberately do
not query arbitrary historical registers from the native unwind context:
some implementations can abort on unsupported registers. CFA is not
necessarily the architectural SP. Text/data-relative-base aliases are
only offered in the Windows GCC SEH shim; the data base returns zero.

The first callback describes the caller of the public backtrace entry.
Contexts are opaque and borrowed only for the duration of a callback.
The raw PC is retained. For symbol attribution use `ip - 1` for a normal
return address, or the exact IP if the before-instruction flag is 1.
Zero-IP terminal markers and return IP=1 are never delivered as callbacks.
A native provider lacking IPInfo cannot distinguish interrupted PCs.

By default, nonzero callback results propagate unchanged. Define
`UNWINDTRAIL_COMPAT_GCC_SEH` before using the shim for the GCC SEH
callback-stop convention (fatal phase-1 result) and pointer-style LSDA.
A natural end yields `UNWINDTRAIL_END_OF_STACK`; invalid/null input,
unwinding failure or the 4,096-frame ceiling yields
`UNWINDTRAIL_FATAL_PHASE1_ERROR`. A partial trace may still be useful.

## Stacktrail integration

Stacktrail's pinned master revision `b079a266a0a901ea0219b25bc4b904f0753d475c`
(2026-12-28) calls only Backtrace, GetIP and optionally GetIPInfo.
The real, unchanged upstream simple/full entry point sources are tested
against both deterministic fixtures and the native backend.
The optional [discovery patch](integration/stacktrail/stacktrail-unwindtrail-discovery.patch)
adds `-DLIBSTACKTRAIL_USE_UNWINDTRAIL=ON` using an installed package.
It leaves the native compiler-runtime path unchanged by default.

This does **not** make all of Stacktrail MSVC-compatible. Its current
platform header rejects MSVC, atomic builtins need adaptation, and PDB
symbolization is a separate problem. See the [integration audit](docs/STACKTRAIL-INTEGRATION.md).
The supplied tests isolate the unwind-consuming sources, not the entire
Stacktrail package.

## Limitations and licensing

- Read-only local current-thread stack traces; no exception propagation,
  exception objects, personality routines, real unwind/stack mutation,
  remote or supplied-context unwinding, symbolization, or FDE registration.
- Optimized, inlined or tail-called frames may not exist physically;
  metadata quality and stack integrity limit completeness.
- No async-signal, crash-handler, loader-lock or out-of-memory safety
  promise. No protection against arbitrary corrupted metadata. Modules
  and unwind registrations must remain valid during capture.
- Windows x64 only: modern `RtlVirtualUnwind2` is used when available,
  otherwise legacy `RtlVirtualUnwind`. Leaf fallback and legacy machine
  frame detection are best effort; runtime function fragments can differ
  from source functions. See [design](docs/DESIGN.md).
- There is no 32-bit, Windows ARM64/ARM64EC or arbitrary other
  architecture support. Unix AArch64 uses the native provider's IP/CFA
  and metadata, not x64 register IDs.

Production code: [MIT](LICENSE). Pinned Stacktrail fixtures and adapted
CMake probes retain BSD-3-Clause (see
`tests/stacktrail/upstream/LICENSE`); they are not linked into the installed
production library. Native system runtimes retain their own licenses.

See also [ABI audit](docs/ABI-AUDIT.md), [changelog](CHANGELOG.md), and
[validation](docs/VALIDATION.md).
