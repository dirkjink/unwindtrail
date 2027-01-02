# Code & Defect Analysis — unwindtrail / libunwindtrail 0.4.0

Status of 2027-01-02, added after the analysis: all 4 findings are resolved. Only this paragraph, the check marks and the lines "Status" are new. The rest of the report, with its line numbers, describes commit `94f96ee`.

1. Identification of the codebase
   - **Repository** `https://github.com/dirkjink/unwindtrail.git`
   - **Commit (full object ID, SHA-1)** `94f96ee6ff2b0ff9635498be626e7fc46a151c12`
   - **Reference** `refs/heads/main`, no tag in the repository
   - **Working tree** Clean before the report was created: no staged, unstaged, deleted, renamed or untracked files, no submodules. Ignored directories (`./build/`, `./site/`, `./.cache/` and others) are not part of the analyzed state.
2. Scope of the analysis
   - **Scope root and targets** `./libunwindtrail/`; `unwindtrail::unwindtrail` (static and shared) and `unwindtrail::itanium`
   - **Included** C sources, public and private headers of both backends, generated-header templates, the package's CMake files that decide what is built, the presets
   - **Excluded** C++ code, `./libunwindtrail/tests/stacktrail/upstream/` (third party), scripts and workflows except as build evidence, the unwinders themselves (libgcc, LLVM libunwind, Windows). Statements end at their interfaces, except where finding 2 follows the machine code of libgcc.
   - **Test-scope variant** (b), the default of the assignment, as none was given. Tests were read and run only as coverage evidence.
3. Analysis environment & tools
   - **Target environment** GCC 13.3.0, `-std=c2x`, hosted, x86_64 Linux, System V ABI, LP64, glibc 2.39. Further targets that were executed: Clang 20.1.2 on x86-64; GCC 14.2.0 for ppc64le, riscv64 and arm64 and Clang 19.1.7 for ppc64le, all in QEMU user mode (ppc64le: QEMU 10.0.13)
   - **Build system** CMake 4.5.1, Ninja 1.11.1, GNU ld 2.42; vcpkg only through the presets, no dependencies
   - **Analyzed build** Release static, `-O3 -DNDEBUG -std=c2x -fvisibility=hidden -fasynchronous-unwind-tables`; shared additionally `-fPIC`. Signed plain `char` on x86-64; no LTO, fast math, packing, aliasing or overflow options, no sanitizers
   - **Configuration evidence** `./build/ci/compile_commands.json`, `./build/shared/compile_commands.json`, `./build/ci/libunwindtrail/libunwindtrail/private/itanium_features.h` (existing local builds, their commit is not recorded), and the logs of the new builds in the evidence archive
   - **Execution** Go-ahead given, including the local Docker images without network access. Everything ran in a copy outside the workdir.
   - **Analysis tools used** Builds and runs with the compilers above; ASan/UBSan, TSan (GCC 13), MSan (Clang 20); libFuzzer (Clang 20); GCC `-fanalyzer`, Clang Static Analyzer 20; `objdump`, `nm`; MinGW GCC 13 (compile only); Wine for a diagnostic build of the Windows backend
4. Placement & output
   - **Working directory (workdir)** `/home/dirk/IdeaProjects/unwindtrail`
   - **Report output path** `./docs/assessment/DEFECT_ANALYSIS-2027-01-02T02-05-31.md` (Europe/Berlin, CET, UTC+01:00)
   - **Scope root relative to the workdir** `./libunwindtrail/`
   - **Finding locations** Relative to the workdir, such as `./libunwindtrail/libunwindtrail/walk.c:42`
   - **Evidence archive (outside the workdir)** `DEFECT_ANALYSIS-2027-01-02T02-05-31.evidence.tar.gz`, SHA-256 `b4c3e6d413424de8806af923f6bf1d63a9be3d87e865f5743542ec2d5195e4f6`. Names such as `c1-ppc-run.txt` below refer to it.

## 1. Executive summary

No Critical or High defect was found. In the shipped Linux configuration with GCC, no wrong result, crash, race or memory error appeared, neither by reading nor in the runs. Four defects are confirmed, one Medium and three Low.

**Fix first:** the configuration stops if `CMAKE_C_FLAGS` contains something that makes the probes warn (finding 1). With Clang, a link option such as `-static-libgcc` or `-stdlib=libc++` is enough, and the message wrongly blames a missing unwinder. Next comes a crash on ppc64le when the library is built with Clang (finding 2): GCC's unwinder reads four bytes that nobody initialized. The trigger is extremely rare, but the comment in the source rules it out, and the repair is small. Finding 3 is a stale build cache after a change of the unwinder, finding 4 a target check that accepts more than the README promises.

The recurring cause is a claim that reaches further than the check behind it (section 6).

**Reach:** all files scored 4 or 5 were read in full, and a blind second reading found the same build and padding issues. The main limitation is Windows: the backend for MSVC and clang-cl was not run with a shipped compiler, only as a diagnostic build in Wine. armhf, i386, macOS, Android and the BSDs were only read.

**Targets of this analysis**

- No further Critical or High defect in a second pass: met for the blind reading of this commit.
- No finding refuted: findings 1 to 3 withstood an independent attempt, with corrections that are included here. Finding 4 was checked only by the author.
- Critical and High confirmed by execution: not applicable, there are none.
- Every score-4/5 file and failure scenario closed: met by reading; for Windows without execution in the shipped configuration.

**Test verdict (variant b):** Test quality was not assessed. The evidence per risk path is in section 2.

## 2. Scope & methodology

**Depth.** 16 files ranked: 12 full, 4 targeted. None was left unread.

**Context.** C23 for the sources, C99 or C++ for the public headers. The library has no threads, locks, allocations, files or mutable globals. All state of a walk is automatic and borrowed by the callback until it returns. Errors are reported as `unwindtrail_reason_code`, 0 or null. Persistence and I/O do not apply. The undefined symbols of the Release library are six functions of the unwinder and `__stack_chk_fail` (`static-analysis.txt`).

### Tools, configured and executed

| Instrument | Result |
| --- | --- |
| Release static, GCC 13 | builds without warnings; 24 of 24 tests passed |
| Release shared, GCC 13 | 11 of 11 passed (no unit tests in this configuration) |
| ASan + UBSan, GCC 13, Debug | 24 of 24 passed |
| TSan, GCC 13 | at first TSan refused the memory layout of this kernel ("unexpected memory mapping"); without address randomization 24 of 24 passed |
| Release static, Clang 20 | 25 of 25 passed |
| Own runtime probe (`probes/runtime.c`) | no deviation with GCC 13 (`-O0`, `-O3`, LTO, ASan/UBSan), Clang 20 (`-O3`, MSan), and GCC 14 on ppc64le, riscv64 and arm64 |
| libFuzzer on the walk core, ASan + UBSan | 14,173,816 inputs in 46 seconds, no finding |
| GCC `-fanalyzer`, Clang Static Analyzer (default checkers) | no report for `walk.c` and `itanium/backtrace.c` |
| Raised warnings, GCC 13 | only padding and one deliberate removal of `const` (`./libunwindtrail/libunwindtrail/itanium/backtrace.c:43`) |
| MinGW GCC 13 | `itanium/backtrace.c` compiles without warnings; not run |
| Windows backend, Clang 20 for MinGW, in Wine | diagnostic only, see below |
| CI of this commit (read, not started) | the workflows Build, BSD, Targets, CodeQL, Docs and Scorecard succeeded |

The runtime probe covers: first frame, stop at every frame, recursion, nested walks, a frame without unwind data, the limit of 4096 frames at depths 4080 to 4099, and the edges of the accessors. A first version reported deviations at `-O3`. The cause was the probe: GCC had cloned its functions. With `noipa` they disappeared.

### What could not be verified

- **MSVC and clang-cl** are not available here. The diagnostic build overrides the ABI flag of `platform_config.h` and uses Clang for MinGW. In Wine, the walk, recursion, nesting, the limit and the lookup behaved as documented. Interrupted frames were not marked, and a walk from a call through a null pointer ended as complete. The project's test for real Windows asserts the mark (`./libunwindtrail/tests/windows/driver.c:207`), and CI passed. So this is attributed to Wine's system frame, which was not investigated further.
- **armhf and i386:** no cross compiler or 32-bit C library is available. macOS, the BSDs and Android: no system. These paths are static only.
- **LLVM libunwind** is not installed. Finding 3 uses a stand-in with the same lookup rule.
- No crash reports, production logs or tickets were supplied. They could show whether finding 2 ever occurred.

### Blind reading and refutation

One fresh reader received nine C and header files and two CMake files, without the earlier reports or any suspicion. The own candidates had been recorded before. A second fresh reader tried to refute findings 1 to 3. Earlier reports were opened only after the own candidates were recorded; none of the four findings is in them.

### Scales

Severity is impact times likelihood: **Critical** data loss or failure in ordinary use, **High** a rare but realistic serious failure, **Medium** a limited or recoverable failure with a realistic trigger, **Low** limited consequences or an extremely unlikely trigger. Confidence is **high** if execution or a complete static argument shows the failure, **medium** if the intent or an external fact leaves room, **low** otherwise.

### Candidates that were struck

| Candidate | Reason |
| --- | --- |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c:241`, a function without a table entry is treated as a leaf even if it made a call | Documented as best effort (`./docs/design.md`, x64 algorithm, step 5). In the Wine run the walk ended with an error there. |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c:121`, a return address at the exclusive end of a function ends the walk | Documented, step 4 of the same algorithm; reported as an error |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c:84`, without the function lookup a recursive frame has no region | Documented in `./docs/design.md` and `./CHANGELOG.md` |

### Evidence for the risk paths

Searched: `./libunwindtrail/tests/`, `./libunwindtrail/libunwindtrail/*.test.c` and the test files of both backends, `./.github/scripts/` and `./.github/workflows/`, through the registration in `./libunwindtrail/CMakeLists.txt` and `./libunwindtrail/tests/CMakeLists.txt`.

| Risk path and condition | Covering test and location | Asserted result | Search scope and endpoint |
| --- | --- | --- | --- |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c:56`, ppc64le, padding equals the high half of the CFA | no test found within the searched scope | unknown | Searched `policy`, `backchain`, `CPU_PPC64LE`; ppc64le is built only with GCC (`./.github/workflows/targets.yml:47`) |
| `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:29`, flags that cause a warning | no test found within the searched scope | unknown | Searched `CMAKE_C_FLAGS` and `bad-function` in scripts, workflows and CMake files |
| `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:49`, new linker flags in an existing tree | no test found within the searched scope | unknown | Searched `LINKER_FLAGS` and `FIND_PC_MODE`; only a fresh `no-lookup` build (`./.github/scripts/test-platform.sh:44`) |
| `./libunwindtrail/libunwindtrail/details/platform_config.h:163`, armel; `:157`, big-endian arm64 | no test found within the searched scope | unknown | Complete target list in `./libunwindtrail/cmake/libunwindtrail-check-targets.cmake`; it has `linux-armeb`, but neither of the two |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c:84`, frame without unwind data | `./libunwindtrail/tests/itanium/driver.c:332`, `test_without_tables` | error without a frame; region 0 if the walk ends there | Test function read to its end |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c:132`, interrupted frame | `./libunwindtrail/tests/itanium/driver.c:278`, `test_signal` | only the interrupted frame is marked, its caller follows | Test function read to its end |
| `./libunwindtrail/libunwindtrail/walk.c:57`, frame limit | `./libunwindtrail/libunwindtrail/push.test.c:70`, `test_limit` | an error at the limit | Located by name; assertion taken from the test's own description |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c:253`, call through a null pointer | `./libunwindtrail/libunwindtrail/windows/step.test.c:114` | an error | Searched `mock_null` |

## 3. Statistics

| Finding type | Critical | High | Medium | Low | Total |
| --- | ---: | ---: | ---: | ---: | ---: |
| Runtime defect | 0 | 0 | 0 | 2 | 2 |
| Build/link defect | 0 | 0 | 1 | 0 | 1 |
| Maintainability risk | 0 | 0 | 0 | 0 | 0 |
| Convention deviation | 0 | 0 | 0 | 1 | 1 |
| **Total** | **0** | **0** | **1** | **3** | **4** |

- **Runtime defects:** 2
- **Evidence status:** E1: 4, E2: 0, E3: 0
- **Open questions:** 0
- **Struck candidates:** 3
- **Systemic patterns:** 1
- **Test defects:** outside scope (variant b). Missing tests are listed in the evidence table and not counted as findings.

**Estimate of undiscovered defects.** Confirmed Medium+ defects in the sample: own reading n₁ = 1, blind reading n₂ = 1, both m = 1. That is too few for an estimate. Over all severities, the own reading found three of the four defects and the blind reading all four; it listed finding 2 as an open question. Finding 4 and the Clang trigger of finding 1 came only from the blind reading. Further defects are most likely where nothing was executed: Windows with MSVC, armhf and the LLVM unwinder.

## 4. Ranking

Changes are commits that touched the file, from `git log`. Renames are not followed.

| File | Score | Rationale and portions examined | Review depth achieved |
| --- | ---: | --- | --- |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c` | 5 | The shipped path on Unix and MinGW, differences between unwinders, 8 changes | full |
| `./libunwindtrail/libunwindtrail/windows/backtrace.c` | 5 | Reads stack and unwind data under SEH, 9 changes | full |
| `./libunwindtrail/libunwindtrail/walk.c` | 5 | Progress, limit, result, accessors for both backends, 10 changes | full |
| `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake` | 4 | Decides which queries exist and how addresses are looked up, 5 changes | full |
| `./libunwindtrail/libunwindtrail/private/walk.h` | 4 | Layout of the walk state, which GCC for POWER reads, 9 changes | full |
| `./libunwindtrail/libunwindtrail/details/platform_config.h` | 4 | Admits targets, part of the API, 9 changes | full |
| `./libunwindtrail/libunwindtrail/itanium.h` | 4 | Macros and inline functions in client code, 10 changes | full |
| `./libunwindtrail/libunwindtrail/libunwindtrail.h` | 4 | The public contract, 12 changes | full |
| `./libunwindtrail/CMakeLists.txt` | 4 | Targets, flags, installation, 11 changes | full |
| `./libunwindtrail/libunwindtrail/private/windows_x64.h` | 3 | State and signature of `RtlVirtualUnwind2` | full |
| `./libunwindtrail/libunwindtrail/private/itanium_features.h.in` | 3 | Switches of the optional queries | full |
| `./CMakePresets.policy.json` | 3 | Flags of the shipped and tested builds; flags and build types | targeted |
| `./libunwindtrail/cmake/libunwindtrail-check-targets.cmake` | 2 | List of admitted and rejected targets | targeted |
| `./CMakeLists.txt`, `./CMakePresets.json` | 2 | Workspace; options of the package | targeted |
| `./libunwindtrail/libunwindtrail/compat/unwind.h` | 1 | One include | full |

No score-4/5 file is incompletely reviewed. For `windows/backtrace.c`, the review is static apart from the diagnostic run.

### Failure scenarios

| Worst outcome | Source of the expectation | Result |
| --- | --- | --- |
| The backtrace crashes the program that wants to report an error | `./README.md`, purpose and limits | Finding 2. Otherwise none found in the configurations run |
| The first frame is wrong or missing | `./libunwindtrail/libunwindtrail/libunwindtrail.h:133` | Prevented by `./libunwindtrail/libunwindtrail/itanium/backtrace.c:192` and `./libunwindtrail/libunwindtrail/windows/backtrace.c:292`; E1 on Linux |
| A truncated trace counts as complete | `./libunwindtrail/libunwindtrail/libunwindtrail.h:142` | Prevented by `./libunwindtrail/libunwindtrail/walk.c:57` and `:67`, apart from the documented limits of the unwinders |
| An address is assigned to another function | `./docs/differences.md` | Finding 3. Otherwise prevented by `./libunwindtrail/libunwindtrail/walk.c:84` and `./libunwindtrail/libunwindtrail/itanium/backtrace.c:84` |
| A walk never ends | `./docs/design.md` | Prevented by `./libunwindtrail/libunwindtrail/walk.c:57` and `:135` |
| Walks disturb each other, in threads, nested, or in a signal handler | `./docs/design.md` | Prevented: all state is automatic (`./libunwindtrail/libunwindtrail/itanium/backtrace.c:183`); TSan run without a report |
| The library swallows an exception of the callback on Windows | `./docs/design.md` | Prevented: the callback runs outside the guard (`./libunwindtrail/libunwindtrail/windows/backtrace.c:275`); E3 |
| A supported target cannot be built, or an unsupported one passes as supported | `./README.md:85` | Findings 1 and 4 |

## 5. Findings as a checklist

### 🔴 Critical

None found within the reviewed scope.

### 🟠 High

None found within the reviewed scope.

### 🟡 Medium

- [x] **1.** `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:29` — Medium · high · Build/link defect · build & portability
  - **Status (2027-01-02)** — Fixed in `efc6b56`. Only a missing declaration is an error in the probes now, also if the build itself sets `-Werror`, and the message names the log of CMake. All five configurations of this finding, and `-Wc99-c11-compat`, configure and build with every query available. `test-platform.sh` checks that such flags do not change the result; the old code fails there.
  - **Symptom → cause** — The configuration stops with "No native <unwind.h> ... Install the system compiler's unwind development/runtime package", although the unwinder is there. The probes apply `-Werror` to everything in `CMAKE_C_FLAGS`, so any warning the flags cause in a probe looks like a missing unwinder.
  - **Supported target** — Linux x86-64 with Clang and with GCC (`./README.md:27`)
  - **Configuration** — Clang 20 with a link option in `CMAKE_C_FLAGS`: `-static-libgcc`, `-stdlib=libc++`, `-fuse-ld=lld` or `-Wl,-z,relro`. GCC 13 with `-Wbad-function-cast`.
  - **Failing step or violated rule** — The link probe at `:52`, then the fatal error at `:68`. Clang: `argument unused during compilation: '-static-libgcc' [-Werror,-Wunused-command-line-argument]`. GCC: `cast from function call of type '_Unwind_Reason_Code' to non-matching type 'int' [-Werror=bad-function-cast]`, caused by the probe's own code at `:58`.
  - **Evidence status** — E1. All five configurations end with exit code 1; for the four with Clang, a trivial CMake project with the same flags builds (`c2-clang-link-flags.txt`, `c2-detail.txt`). In addition, `-Wc99-c11-compat` switches the function lookup off, with a warning that names calibration as the reason (`c2-probes.txt`).
  - **Impact** — The library cannot be configured, and the message leads to the wrong remedy. Setting `LIBUNWINDTRAIL_ITANIUM_LIBRARIES`, as it suggests, does not help. No wrong library is produced.
  - **Rating rationale** — Flags like these are realistic in larger builds, but most warning flags, including those of the presets, pass. The failure is visible and can be avoided by moving link options to the linker flags. The refuting reader, who examined only the warning flags, rated it Low; the link options with Clang raise it to Medium.
  - **Fix strategy** — Turn only those warnings into errors that the probes need, such as the implicit declaration. Show the compiler's message when all probes fail.

### 🟢 Low

- [x] **2.** `./libunwindtrail/libunwindtrail/itanium/backtrace.c:55` — Low · high · Runtime defect · undefined behavior
  - **Status (2027-01-02)** — Fixed in `efc6b56`. On ppc64le, the state of a walk begins with three words that stay 0, so the unwinder never finds a CFA there. With the reproducer of this finding, no build with Clang 19 or GCC 14 crashed any more, in 5 runs each at `-O0`, `-O2` and `-O3` in QEMU. Added later: `libunwindtrail-tests.itanium` walks on a stack that contains a multiple of 4 GiB, and the workflow "Targets" also builds for ppc64le with Clang. With the old code, the test fails there (Clang 18, QEMU 8.2).
  - **Symptom → cause** — On ppc64le, `unwindtrail_backtrace()` built with Clang can crash in GCC's unwinder. At a frame without unwind data, the unwinder takes the callback argument for a structure of its own and compares the 8-byte word at offset 16 with the CFA. `policy` fills only 4 of these bytes. The other 4 are padding, which the initializer at `:183` does not set.
  - **Violated contract or invariant** — The comment at `:53-55`: "The policy, 0 or 1, never does" equal the CFA. The `static_assert` at `:56` checks only the offset.
  - **Feasible path** — `unwindtrail_backtrace()` (`:193`) → `_Unwind_Backtrace()` (`:189`) → a frame without unwind data, whose CFA is a multiple of 4 GiB and whose high half is in the padding → the unwinder writes through the first word, the address of the callback.
  - **Trigger and premises** — ppc64le, library built with Clang, unwinder of GCC 14.2. Clang 19 does not write the padding at `-O0` to `-O3` (`c1-padding.txt`); GCC 14.2 clears it in all builds examined. `unwindtrail_backtrace_gcc()` is not affected: its low half is 1, and a CFA is aligned to 16 bytes.
  - **Evidence status** — E1, in QEMU. With a prepared stack, the Clang builds crashed in 5 of 5 runs each at `-O0`, `-O2` and `-O3`, with the fault address equal to the address of the callback. The GCC builds and the controls with the CFA 64 bytes lower never crashed (`c1-ppc-run.txt`). An independent reproducer with a normal thread and ordinary old stack contents, only its alignment forced, crashed in 28 of 248 runs; with the padding cleared, in 0 of 248 (`refute/c1/`).
  - **Impact** — The program ends with SIGSEGV while it takes a backtrace. The stack is intact, so the limit for damaged stacks in the README does not cover it.
  - **Rating rationale** — The effect is serious, but a 16-byte aligned address is a multiple of 4 GiB in only about 1 of 2²⁸ cases, and the other conditions must hold as well. A stack placed on such a boundary on purpose raises the odds. The README promises Clang on ppc64le (`./README.md:27`), `./docs/validation.md:16` shows tests only with GCC.
  - **Fix strategy** — Make the whole 8-byte word defined, for example by a member as wide as a pointer, and let the assertion check size and offset.

- [x] **3.** `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:49` — Low · high · Runtime defect · build & portability
  - **Status (2027-01-02)** — Fixed in `efc6b56`. The key contains the linker flags, the standard libraries, and the target and toolchain of the compiler. The example of this finding gives the right function in a reused tree. `test-platform.sh` checks that new linker flags run the probes again; the old code does not. Added later: tried with the real unwinder of LLVM 19 on x86-64. After the switch in an existing tree, the correction changes from 1 to 0, as in a fresh tree, and all tests pass; the old code kept 1.
  - **Symptom → cause** — After an existing build tree is switched to another unwinder through `CMAKE_EXE_LINKER_FLAGS`, the function lookup uses the address correction of the old one. The key of the cached probe results leaves these flags out, although they reach the probes.
  - **Violated contract or invariant** — "The address is always looked up itself" (`./libunwindtrail/libunwindtrail/libunwindtrail.h:298`), and the intention at `:46`, "Give each runtime/link line its own probe cache entries".
  - **Feasible path** — Configure, configure again with the new flags, no probe runs, `LIBUNWINDTRAIL_FIND_PC_BIAS` stays 1 → `unwindtrail_find_enclosing_function()` (`./libunwindtrail/libunwindtrail/itanium/backtrace.c:214`) looks up the address plus 1.
  - **Trigger and premises** — The new unwinder looks up exact addresses, as LLVM's does according to `./docs/differences.md`, and the address is the last byte of a function.
  - **Evidence status** — E1 with a stand-in for LLVM's lookup. The reused tree ran 0 probes, kept the correction 1 and returned the next function; a fresh tree found 0 and returned the right one (`c3-cache.txt`). `cmake --fresh` also helps. Not shown with the real LLVM libunwind.
  - **Impact** — The name of the neighboring function for one address per function. The instruction addresses of the walk stay correct.
  - **Rating rationale** — It needs an existing tree and a route that the README does not name; the documented option `LIBUNWINDTRAIL_ITANIUM_LIBRARIES` works. The result is silently wrong, though.
  - **Fix strategy** — Add the linker flags, and other settings that select the runtime, to the key.

- [x] **4.** `./libunwindtrail/libunwindtrail/details/platform_config.h:163` — Low · medium · Convention deviation · build & portability
  - **Status (2027-01-02)** — Fixed in `efc6b56`. The header rejects both targets. That armel is not meant follows from the README, CI, the validation page and the changelog, which all name only armhf. The matrix of targets expects it, and fails with the old header.
  - **Symptom → cause** — The documented check for supported targets also accepts 32-bit ARM with soft-float calls (armel) and big-endian arm64. The conditions at `:157` and `:163` do not test these properties.
  - **Rule** — `./README.md:85`: the check "compiles only on a target of the table above". The table says "ARM (32-bit, armhf)". The comment at `:129` repeats the rule.
  - **Deviation** — `arm-linux-gnueabi`, `armv7-linux-musleabi` and `aarch64_be-linux-gnu` compile; `armeb-linux-gnueabihf` and big-endian POWER are rejected. Exceptions checked: the comment at `:134` demands only little-endian for ARM, so armel may be intended. For arm64 nothing mentions the byte order.
  - **Evidence status** — E1, Clang 20 with `--target` on the check of the README (`c7-targets.txt`)
  - **Impact** — A program that asks first, as the README advises, uses the library on a target nobody tested. No wrong behavior there was shown.
  - **Rating rationale** — Both targets are rare. Confidence is medium because of the unclear intent for armel.
  - **Fix strategy** — Decide on both targets. Then reject them in the header or add them to the README, and list them in the target check.

### ❔ Open questions

None.

## 6. Systemic patterns

**A claim reaches further than the check behind it.** Three verified cases, one each in findings 2, 3 and 4: an assertion on the offset instead of the whole word (`./libunwindtrail/libunwindtrail/itanium/backtrace.c:55`), a cache key that omits part of the link line (`./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake:46`), and a target check looser than the table it refers to (`./libunwindtrail/libunwindtrail/details/platform_config.h:129`). In each case the comment makes a reader trust a property that nothing enforces.

- **Counting method:** comments with a guarantee in the nine C, header and CMake files scored 4 or 5 were read and compared with the code. This was a manual review, not a query, so the number is a lower bound.
- **Keeping it from returning:** `-Wpadded` on ppc64le shows the padding in the walk state (it reports `./libunwindtrail/libunwindtrail/private/walk.h:53` on x86-64 as well). Entries for armel and big-endian arm64 in `./libunwindtrail/cmake/libunwindtrail-check-targets.cmake` would cover finding 4, and a second configure with other flags finding 3.
