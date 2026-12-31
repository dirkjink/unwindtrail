# Validation status — unwindtrail 0.3.0

## Executed on the delivery host

Linux x86-64, GCC 14.2.0, CMake 3.31.10, Ninja, compiler's default
GCC unwind runtime. The C23 dialect, -Wall -Wextra -Wpedantic -Werror
and asynchronous unwind-table compiler flag are enabled for native
project/test translation units.

| CTest configuration | Passed / total |
|---|---:|
| Native static Debug | 40 / 40 |
| Native static Release | 40 / 40 |
| Native shared Debug | 40 / 40 |
| Native shared Release | 40 / 40 |
| Native Debug, function lookup disabled | 40 / 40 |
| Native Debug, all optional native queries disabled | 40 / 40 |
| Native Debug, UndefinedBehaviorSanitizer (no recover) | 40 / 40 |
| Portable-only core + isolated upstream consumer fixtures | 28 / 28 |

The eight configurations above account for 308 successful test
executions (not 308 distinct test cases). Both static and shared
installations were also checked via an external example consumer and
the real patched Stacktrail CMake compiler/link selection. The new
test-unix.sh script was exercised in Debug/static and Release/shared.

Default provider detection linked Backtrace, GetIP and all five optional
queries. The exact-PC calibration failed for bias 0 and succeeded for
bias 1, demonstrating the GCC return-address-attribution difference.
The regression verifies exact function entry and the next byte,
independently of raw return-address normalization. In minimal mode
the native Backtrace/GetIP remain live, with all five optional bits
clear; regressions use dladdr for independent function attribution.
Unix x86-64 RIP remains available through the prefixed register getter.

The shared ELF library was inspected with nm -D --defined-only:
only the 12 prefixed public functions were exported, no reserved
_Unwind_* definitions and no internal core functions.
The exact upstream fixture SHA256SUMS matched and the discovery patch
passed git apply --check against the pinned Stacktrail commit.
There are no generated build outputs in the release ZIP.

## Regression inventory

| CTest group | Cases | Coverage |
|---|---:|---|
| core.* | 10 | Portable pull-walker progression, early stop, recursion, invalid frames, null/bounds, terminal limits, context accessors, GCC policy, PC range, lazy handler data |
| push.* | 4 | Native callback adaptation, wrapper skip, IP-before flag, equal CFA/IP, zero marker, invalid raw IP, callback policies, limits, native failure |
| stacktrail.contract.* | 12 | Unchanged upstream simple/full functions, user/inline skips, IP correction, zero/one-IP guard, early termination, partial trace, both callback policies and accessor branches |
| stacktrail.discovery.selection | 1 | Original selection suite, opt-in and explicit opt-out |
| native.unix.* | 6 | Real first/caller frames, optional queries, exact function boundary, stop policies, recursion, four concurrent threads, reentrant capture, shared-object boundary |
| native.compat_* | 2 | Compile/link/read-only alias types, both source modes, early stop |
| native.example | 1 | Real shim example |
| stacktrail.native.* | 4 | Real platform backend and unchanged upstream simple/full sources, both callback policies |
| **Default native Unix total** | **40** | **Passed on Linux x86-64** |

Portable-only mode executes the 14 core/push tests, 12 consumer
contracts and both discovery tests (28). Its real compile/link discovery
test uses a test-only static archive; the separate installed-package
probe uses the real production backend. The pinned upstream fixtures
compile only the original unwind-consuming translation units with
test-only internal headers/allocation/symbolization stubs. They are not
a build of the complete Stacktrail library.

Default Windows suite: 51 CTest cases
(14 portable core/push, 12 contracts, 1 discovery selection, 8 native
real stack tests, 9 native-step tests, 2 compatibility cases, 1 example,
4 native Stacktrail cases). It retains regression coverage of native
return-slot validation, dynamically registered function tables, guard
pages, machine-frame behavior, modern API failures, callback exception
propagation, threading, DLL crossing and native reference traces.
The basic native test also checks the new capability mask.

CMake 3.25–3.27 supports the project but omits the upstream-specific
discovery tests. Use CMake 3.28+ for all tests.

## Platform matrix — actual run vs intended target

| Platform / architecture | Backend | Local result |
|---|---|---|
| Linux x86-64 GCC | Native compiler unwind runtime | Passed all listed configurations |
| Linux Clang / AArch64 | Native compiler unwind runtime | Not run |
| macOS Intel / Apple Silicon | Native compiler unwind runtime | Not run |
| FreeBSD x86-64 / AArch64 | Native compiler unwind runtime | Not run |
| OpenBSD x86-64 / AArch64 | Native compiler unwind runtime | Not run |
| Windows x64 MSVC 17.14 | Native Windows virtual unwind | Not run |

No native Windows, macOS or BSD machine, Clang compiler or AArch64
execution environment was available during this delivery. Their native
backends/build configurations have not been independently compiled or
executed here. The Windows implementation was carried forward from
winunwind 0.2.1, with the rename, shared callback helper and capability
query. The Unix implementation is common across supported Unix systems,
with capability probes instead of assumed platform feature lists.
Successful configuration is necessary but not sufficient to certify
native stack-walking behavior.

The included GitHub Actions workflows:
- msvc.yml pins MSVC 14.44 and tests Debug/Release, static/shared, install
  consumption and Stacktrail discovery on Windows.
- unix.yml tests Linux GCC/Clang, macOS x86-64 and arm64 GitHub runners,
  and real FreeBSD/OpenBSD x86-64 VMs using vmactions; all test
  Debug/Release and static/shared, install consumption and Stacktrail
  discovery. Linux/macOS also test the minimal optional-query mode.
  Workflow definitions were included but have not been triggered here.
  BSD default VM releases follow the third-party action defaults;
  the workflow does not claim coverage of every OS version.

No Windows ARM64/ARM64EC or 32-bit support is claimed. Native Linux/BSD
AArch64 code is architecture-generic aside from explicitly unavailable
x86-64 register IDs; native tests should be run on those targets before
releasing as validated there.

## Reproduction

```sh
cmake --preset unix-debug
cmake --build --preset unix-debug
ctest --preset unix-debug
sh scripts/test-unix.sh Release ON
```

See README.md for MSVC presets and all configuration options.
