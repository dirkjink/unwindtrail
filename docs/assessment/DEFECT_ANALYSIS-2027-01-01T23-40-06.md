# Code & Defect Analysis — unwindtrail / libunwindtrail

1. Identification of the codebase
   - **Repository** `https://github.com/dirkjink/unwindtrail.git`
   - **Commit (full object ID, SHA-1)** `1e83970bbeb291e9815ec92f799b4a20be00ed9d`
   - **Reference** `refs/heads/fix/code-style-findings`; no tag. Its tree `3f0772ac3cf31152afb5a41be60ddd2664890214` is identical to that of `origin/main` at `801a798a761064a049d187f27aa7d7d1af96e7b6`, the merge of pull request #13
   - **Working tree** Clean before report creation: nothing staged, modified, deleted, renamed or untracked. No submodules
2. Scope of the analysis
   - **Scope root and targets** `./libunwindtrail/`: the library `libunwindtrail`, the interface target `unwindtrail::itanium`, and their tests
   - **Included** `./libunwindtrail/libunwindtrail/`, `./libunwindtrail/tests/`, `./libunwindtrail/fuzz/`, `./libunwindtrail/cmake/`, `./libunwindtrail/CMakeLists.txt`
   - **Excluded** `./libunwindtrail/tests/stacktrail/upstream/` (third-party), `./build/` (generated), `./.github/` and `./docs/` as subjects; both were read as evidence. The unwinders of the systems are outside the repository; for two findings their published sources were read
   - **Test-scope variant** (a) — tests included. Assumption: the request names the whole project and excludes nothing
3. Analysis environment & tools
   - **Target environment** Hosted, 64-bit and 32-bit, C23 for the sources, C99 and C++98 for the public headers:
     - GCC and Clang on Linux (x86-64, arm64, i386, armhf, riscv64, ppc64le), Android, macOS, FreeBSD, OpenBSD, NetBSD, DragonFly BSD, and MinGW: backend `itanium/`, `-std` from `c_std_23`, `-fasynchronous-unwind-tables`
     - MSVC 19.44 or newer with `/std:clatest` and clang-cl with `/clang:-std=c2x` on Windows x64 (LLP64): backend `windows/`, `_WIN32_WINNT=0x0602`
   - **Observed in CI logs of this commit** GNU 13.3.0 with CMake 3.31.6 (Linux arm64; x86-64 with sanitizers); AppleClang 17.0.0.17000013 with CMake 4.5.1 on macOS 15.8.3
   - **Versions of the other CI toolchains, C libraries and linkers** `[MISSING - please supply]`: the logs of those jobs were not evaluated; they would complete the record
   - **Build system** CMake 3.28 or newer, Ninja or Visual Studio 17 2022; the library has no package dependencies
   - **Analyzed build** Debug and Release, static and shared. No LTO, fast math, packing or aliasing options are set by the project. Plain `char` is never used as a number. The library has no `assert`, so `NDEBUG` has no effect on it
   - **Configuration evidence** `./libunwindtrail/CMakeLists.txt`, `./CMakePresets.policy.json`, `./.github/workflows/build.yml`, `./.github/scripts/test-platform.sh`, `./.github/scripts/test-cross.sh` (requested settings); CI run 53208721309 (observed)
   - **Analysis tools used** Manual source review, text search, reading of CI results and of the sources of the GCC and LLVM unwinders. Nothing was built or executed for this analysis
4. Placement & output
   - **Working directory (workdir)** `/home/dirk/IdeaProjects/unwindtrail`
   - **Report output path** `./docs/assessment/DEFECT_ANALYSIS-2027-01-01T23-40-06.md` (CET, UTC+01:00)
   - **Scope root relative to the workdir** `./libunwindtrail/`
   - **Finding locations** for example `./libunwindtrail/libunwindtrail/walk.c:42`

## 1. Executive summary

The library is small, keeps its state on the stack, and has no allocation, no shared mutable state and no locks of its own. No memory error, data race, undefined behavior or resource leak was found in the reviewed code. The range checks of the walk core were traced at their edges and hold. Two runtime defects remain, both Medium and both in the backend `itanium/`. With GCC's unwinder, a frame without unwind data gets the region of the function that it called (1). On Unix systems a walk that failed or was cut short can be reported as complete, with LLVM's unwinder even one without a single frame (2). They have one cause: the backend passes on what the unwinder says, although it means something else than the documentation of the library promises. The backend for MSVC and clang-cl has no confirmed defect; its known weaknesses are documented limits. The conclusions are static: nothing was executed, and the unwinders of Apple and of the BSD systems were not read.

**Test verdict.** *Detection:* The suite would reliably detect regressions in the walk core, the callback results, the first frame and the capability bits: the checks stay active in Release builds, and CI runs Debug and Release, static and shared, on every supported system family. It would not detect wrong data for frames without unwind data, and the check of called functions has a gap (5). *Coverage of the score-4/5 paths:* Deterministic unit tests cover the walk core and single steps on Windows well; functional tests cover both backends on real stacks. The distribution is sound, but the backend `itanium/` has no mock unwinder, so its error paths depend on what a real stack happens to offer. *Most important gaps:* frames without unwind data outside 32-bit ARM (3), which hides 1 and 2, and a real exception frame on Windows (4). 3 and 4 are missing evidence; 5 is a misleading pass by construction, not an observed failure.

## 2. Scope & methodology

- **Depth** 29 files ranked: 24 full, 5 targeted. All files with score 4 or 5 were reviewed in full.
- **Runtime and ownership** No storage is allocated. `unwindtrail_context` lives in the frame of the walk and is borrowed by the callback; `handler_state` points to the native context or to the state of the walk, both alive during the callback, also during a nested walk.
- **Error handling** Result codes; no `errno`. Accessors give 0 for null and for missing data.
- **Concurrency** Only the current thread is walked; no state is shared. Nested walks and walks in several threads use separate state.
- **Persistence, I/O, time, network** Not applicable to the library. `./libunwindtrail/fuzz/regression_main.c` reads files and was checked.
- **Tools: configured, executed, result**
  - Build and tests: executed for this commit in CI, run 53208721309 (Build), 53208721272 (Targets), 53208721253 (BSD); successful.
  - AddressSanitizer and UndefinedBehaviorSanitizer: executed in job "Preset asan (gcc-13)", 23 of 23 tests passed. This covers the executed paths on Linux x86-64 only.
  - clang-tidy and CodeQL: executed in CI; successful.
  - Fuzzing of the walk core: run 53124747059 at `bd126a5`, an older commit; successful.
  - ThreadSanitizer, MemorySanitizer: no configuration found in the presets.
- **Local verification** None. It needs approval. Findings 1 and 2 are static arguments from the code and from the sources below.
- **External sources read** (SHA-256 of the files, first 12 digits)
  - GCC 13.2.0 and 14.2.0, `libgcc/unwind-dw2.c` (`72673ca52286`, `20a26a4744f1`), `libgcc/unwind-dw2-fde-dip.c` (`77f4732bcfc3`, `b08819f4e17b`), `libgcc/unwind.inc` (`5ab5806eaacd`, `8b23f85e1d86`); GCC 13.2.0 `libgcc/emutls.c` (`d65bd39613b2`)
  - LLVM 20.1.2, `libunwind/src/UnwindLevel1-gcc-ext.c` (`3bed106de18f`), `UnwindLevel1.c` (`829414f3c44b`), `UnwindCursor.hpp` (`cba09f382bbe`), `DwarfInstructions.hpp` (`39766cd4ef99`)
- **Limits** The unwinders actually installed on the CI systems can differ from these versions. The behavior of the Windows functions was taken from the code's use of them and from the project's documentation, not from Microsoft's sources.

### Candidates that were examined and dropped

- **Walk stops at a return address at the exact end of a function's range** (`./libunwindtrail/libunwindtrail/windows/backtrace.c:121`): documented limit (`./docs/abi-audit.md`, "Deliberate incompatibilities") and covered by the case "boundary".
- **`access_filter()` lets a guard-page exception pass** (`windows/backtrace.c:22`): `./docs/design.md` excludes addresses that the Windows unwinder touches itself.
- **Code without a function entry is treated as a leaf**: documented as best effort; the walk stays bounded.
- **Overflow in `unwindtrail_function_range()` and `unwindtrail_valid_stack_read()`**: checked before each addition and subtraction.
- **Stale language-specific data with GCC**: GCC clears `context->lsda` for every frame before it looks for data.

### Evidence for the risk paths

All entries were established by reading the tests; their execution is that of the CI runs above.

| Risk path and condition | Covering test and location | Asserted result | Search scope and endpoint |
|---|---|---|---|
| `walk.c:125`, frame goes back, leaves the stack or is unaligned | `walk.test.c:171`, `test_bad_frames`; `walk.fuzz.c` | error, no frame delivered | `./libunwindtrail/libunwindtrail/`, all unit tests read |
| `walk.c:53`, limit of frames | `push.test.c:70`, `walk.test.c:211` | error after the limit | same |
| `windows/backtrace.c:134`, `RtlVirtualUnwind2` fails | `windows/step.test.c:107` | error, state unchanged | `./libunwindtrail/libunwindtrail/windows/`, file read in full |
| `windows/backtrace.c:137`, real machine frame | no test found within the searched scope; a mock in `windows/step.test.c:114` | unknown for a real exception | finding 4 |
| `windows/backtrace.c:148`, handler data of the current frame | `windows/step.test.c:80` | data of the frame itself | same |
| `itanium/backtrace.c:103`, null native context | no test found within the searched scope | unknown | all tests, searched `receive_native_frame`; the unwinders read never pass null |
| `itanium/backtrace.c:61`, region of a frame without unwind data | no test found within the searched scope | unknown | finding 3 |
| `itanium/backtrace.c:87`, walk without frames on 32-bit ARM | `tests/itanium/driver.c:310` | error, no frame | `./libunwindtrail/tests/`, all drivers read |
| `itanium/backtrace.c:91`, the same elsewhere | no test found within the searched scope | unknown | finding 3 |
| `itanium/backtrace.c:141`, stop by the callback | `tests/itanium/driver.c:152` | result of the callback, or GCC's | same |
| `itanium/backtrace.c:109`, interrupted frame | `tests/itanium/driver.c:262` | only that frame is marked | same; accepts an early end on macOS, OpenBSD and ARM, as documented in `./docs/validation.md` |

## 3. Statistics

| Finding type | Critical | High | Medium | Low | Total |
|---|---|---|---|---|---|
| **Runtime defect** | 0 | 0 | 2 | 0 | **2** |
| Build/link defect | 0 | 0 | 0 | 0 | 0 |
| Test defect | 0 | 0 | 0 | 1 | 1 |
| Coverage gap | 0 | 0 | 1 | 1 | 2 |
| Maintainability risk | 0 | 0 | 0 | 0 | 0 |
| Convention deviation | 0 | 0 | 0 | 0 | 0 |
| **Total** | **0** | **0** | **3** | **2** | **5** |

Open questions: 1. Systemic patterns: 1. Conventions were not assessed again; see `./docs/assessment/CODE_STYLE-2027-01-01T23-06-14.md`.

## 4. File-ranking table

| File | Score | Rationale and portions examined | Review depth achieved |
|---|---|---|---|
| `./libunwindtrail/libunwindtrail/windows/backtrace.c` | 5 | Own stack walk, reads of foreign memory, structured exceptions | full |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.c` | 5 | Translation of the native unwinder, error mapping, all systems but MSVC | full |
| `./libunwindtrail/libunwindtrail/walk.c` | 5 | Progress, bounds, callback results, accessors | full |
| `./libunwindtrail/libunwindtrail/private/walk.h` | 4 | Layout of the frame and contracts of the core | full |
| `./libunwindtrail/libunwindtrail/private/windows_x64.h` | 4 | Hand-written type of `RtlVirtualUnwind2` | full |
| `./libunwindtrail/libunwindtrail/libunwindtrail.h` | 4 | Public contract | full |
| `./libunwindtrail/libunwindtrail/itanium.h` | 4 | Macros and inline wrappers in the user's program | full |
| `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake` | 4 | Selects the unwinder, its queries and the address correction | full |
| `./libunwindtrail/CMakeLists.txt` | 4 | Configuration, backend, test registration, installation | full |
| `./libunwindtrail/tests/itanium/driver.c` | 4 | Only test of the backend `itanium/` on real stacks | full |
| `./libunwindtrail/libunwindtrail/windows/step.test.c` | 4 | Only test of the error paths on Windows | full |
| `./libunwindtrail/libunwindtrail/walk.test.c` | 4 | Guards the checks of the core | full |
| `./libunwindtrail/libunwindtrail/details/platform_config.h` | 3 | Selects every platform branch | full |
| `./libunwindtrail/tests/windows/driver.c` | 3 | Real stacks on Windows | full |
| `./libunwindtrail/libunwindtrail/walk.fuzz.c` | 3 | Invariants of the core | full |
| `./libunwindtrail/fuzz/regression_main.c` | 3 | Allocation, resizing, file reading | full |
| `./libunwindtrail/libunwindtrail/stacktrail_contract.test.c` | 3 | Contract with the known user | full |
| `./libunwindtrail/cmake/libunwindtrail-check-calls.cmake` | 3 | Guards the promise for signal handlers | full |
| `./libunwindtrail/tests/CMakeLists.txt` | 3 | Registration and flags of the functional tests | full |
| `./libunwindtrail/libunwindtrail/push.test.c` | 3 | Results of stopped walks | full |
| `./libunwindtrail/libunwindtrail/itanium/backtrace.test.c` | 3 | Capability bits, address correction | full |
| `./libunwindtrail/tests/support/itanium_system.h` | 3 | Oracle of the functional tests | full |
| `./libunwindtrail/tests/stacktrail/driver.c` | 2 | stacktrail on real stacks | full |
| `./libunwindtrail/tests/adapter/driver.c` | 2 | Types of the adapter | full |
| `./libunwindtrail/cmake/libunwindtrail-check-targets.cmake` | 2 | Table of targets and the evaluation loop | targeted |
| `./libunwindtrail/tests/stacktrail/stubs.c` | 2 | Allocation and symbol substitutes | targeted |
| `./libunwindtrail/libunwindtrail/details/platform_config.test.c` | 2 | Flag checks and the exit status | targeted |
| `./libunwindtrail/tests/languages/consumer.h` | 2 | Calls of the API and their checks | targeted |
| `./libunwindtrail/tests/example/driver.c` | 1 | Exit status | targeted |

No file with score 4 or 5 was reviewed incompletely. Fixtures and small check scripts without decisions of their own were read, but not ranked.

## 5. Findings as a checklist

Status of 2027-01-01, added after the analysis: all 5 findings are resolved, 2 as far as the unwinders allow, and the open question is decided. Only this paragraph, the check marks and the lines "Status" are new. The rest of the report, with its line numbers, describes commit `1e83970`, and "not executed" applies to the analysis itself.

### 🔴 Critical

None found within the reviewed scope.

### 🟠 High

None found within the reviewed scope.

### 🟡 Medium

- [x] **1.** `./libunwindtrail/libunwindtrail/itanium/backtrace.c:61` — Medium · high · Runtime defect · correctness
  - **Symptom → cause** — For a frame whose code has no unwind data, `unwindtrail_get_region_start()` gives the region of the function that this frame called. GCC's `_Unwind_GetRegionStart()` returns a field that is only written when unwind data are found.
  - **Violated contract or invariant** — `./libunwindtrail/libunwindtrail/libunwindtrail.h:265-270`: the start of the code region of the frame, or "0 if it is not available". `./docs/differences.md`, row `_Unwind_GetRegionStart`: "the frame itself, on every system".
  - **Feasible path** — A function without unwind data calls `unwindtrail_backtrace()`. `_Unwind_Backtrace` (GCC, `unwind.inc:291`) first handles the frame of `unwindtrail_backtrace()`, which sets `context->bases.func`. For the next frame `uw_frame_state_for()` calls `_Unwind_Find_FDE()`, which returns null without writing `bases`. The result is `_URC_END_OF_STACK`, and `_Unwind_Backtrace` still calls the callback. `receive_native_frame()` stores the old value at line 123.
  - **Trigger and premises** — GCC's DWARF unwinder, that is Linux except 32-bit ARM, and DragonFly BSD, with GCC or with Clang on top of libgcc. A frame without unwind data: code compiled with `-fno-asynchronous-unwind-tables`, assembly without CFI, generated code. Such a frame is the last one delivered. LLVM's unwinder is not affected: it does not deliver the frame.
  - **Evidence status** — Static argument from the code and from GCC 13.2.0 and 14.2.0. Not executed.
  - **Impact** — The value looks valid and names another function; in the path above, `unwindtrail_backtrace()` itself. A program that finds functions by their region reports the wrong one. The address, the CFA and stacktrail, which does not ask for the region, are not affected.
  - **Rating rationale** — A silent wrong result against an explicit promise, but limited to one optional query and the last frame. Confidence is high, because both versions of GCC read show the same unconditional path.
  - **Fix strategy** — Accept the region only if the unwinder has data for the address of this frame, for example by a lookup of that address as the MinGW branch does, and give 0 otherwise.
  - **Status (2027-01-01)** — Reproduced with GCC 13 and fixed in `05d2333`. If the region equals that of the frame before, the address is looked up, and without a result the region is 0. A cross build without an emulator can do that only with `LIBUNWINDTRAIL_FIND_PC_MODE` set; `docs/design.md` says so.

- [x] **2.** `./libunwindtrail/libunwindtrail/itanium/backtrace.c:91` — Medium · high · Runtime defect · error handling
  - **Symptom → cause** — A walk that failed or stopped early for lack of unwind data returns `UNWINDTRAIL_END_OF_STACK`, like a complete one. `native_end()` takes `_URC_END_OF_STACK` as the end of the stack, but both unwinders use it for other ends as well.
  - **Violated contract or invariant** — `./libunwindtrail/libunwindtrail/libunwindtrail.h:142-146`: `END_OF_STACK` at the end of the stack, `FATAL_PHASE1_ERROR` "if the walk failed". `./docs/stacktrail.md`: "an error if the unwinder failed". The README says that a walk ends early at code without unwind data, but mentions the missing distinction only for 32-bit ARM.
  - **Feasible path** — *LLVM:* `_Unwind_Backtrace` returns `_URC_END_OF_STACK` for every result of `__unw_step()` that is not positive (`UnwindLevel1-gcc-ext.c:156`), and that includes errors such as `UNW_EBADFRAME`. If the caller of `unwindtrail_backtrace()` has no unwind data, the step to it already ends the walk: the hidden entry frame is the only one, no frame is delivered, and line 159 returns `END_OF_STACK`. *GCC:* `uw_frame_state_for()` returns `_URC_END_OF_STACK` for every frame without unwind data.
  - **Trigger and premises** — A function without unwind data on the stack, on every system with this backend; with LLVM's unwinder also damaged or unsupported unwind data.
  - **Evidence status** — Static argument from the code, LLVM 20.1.2, and GCC 13.2.0 and 14.2.0. Not executed. Apple's unwinder was not read.
  - **Impact** — A program cannot see that its backtrace is cut off; stacktrail then does not report "the backtrace is incomplete". For an empty trace, `./libunwindtrail/tests/itanium/driver.c:326-330` itself calls this result harmful, and the code already prevents it on 32-bit ARM.
  - **Rating rationale** — The frames that are delivered stay correct, and most compilers write unwind data by default on these systems. Confidence is high for the unwinders read.
  - **Fix strategy** — Treat a walk without any delivered frame as an error on every system. Document for all systems that other early ends cannot be told from the end of the stack, or detect them where the last address allows it.
  - **Status (2027-01-01)** — Reproduced with LLVM 18 and fixed in `05d2333` as far as the unwinders allow: a walk without any frame is an error on every system. Other early ends still look like the end of the stack; header, README and `docs/design.md` say so now.

- [x] **3.** `./libunwindtrail/tests/itanium/driver.c:309` — Medium · high · Coverage gap · test quality
  - **Risk path** — A frame without unwind data outside 32-bit ARM: `./libunwindtrail/libunwindtrail/itanium/backtrace.c:61` and `:91`.
  - **Search scope** — `./libunwindtrail/tests/` and all `*.test.c`; searched `without_tables`, `region_start`, `GetRegionStart`, `fno-asynchronous`; all drivers read to the end.
  - **Result** — The fixture `without_tables.c` is compiled on every system of this backend, but called only on 32-bit ARM. `driver.c:119-129` checks the region of the first two frames only, and both have unwind data.
  - **Evidence status** — Static, by reading the tests and their registration in `./libunwindtrail/tests/CMakeLists.txt:88-92`.
  - **Impact** — Findings 1 and 2 pass every CI run unnoticed.
  - **Rating rationale** — The gap conceals two confirmed defects; the fixture that would close it exists already.
  - **Fix strategy** — Run the existing case on every system of the backend and state the expected result, number of frames and region for each unwinder.
  - **Status (2027-01-01)** — Closed in `05d2333`. The case runs on every system of the backend. Before the fixes it failed with the unwinder of GCC (finding 1) and that of LLVM (finding 2). On ppc64le it showed in CI that GCC reports such a frame with a result of its own, so the walk is an error there.

### 🟢 Low

- [x] **4.** `./libunwindtrail/libunwindtrail/windows/backtrace.c:137` — Low · high · Coverage gap · test quality
  - **Risk path** — A walk across a real exception frame on Windows: the flag from `RtlVirtualUnwind2`, the lookup without subtracting 1, and the change of the stack pointer at that frame.
  - **Search scope** — `./libunwindtrail/libunwindtrail/windows/` and `./libunwindtrail/tests/`; searched `machine_frame`, `RaiseException`, `__except`; both Windows tests read in full.
  - **Result** — no test found within the searched scope. `windows/step.test.c:114` uses a mock; `tests/windows/driver.c:145` raises an exception, but takes no backtrace while it is handled. `./docs/validation.md` says that the test with a signal handler is left out on Windows.
  - **Evidence status** — Static, by reading the tests.
  - **Impact** — Whether `unwindtrail_get_ip_info()` marks an interrupted instruction, as `UNWINDTRAIL_CAP_IP_INFO` says, is not shown on a real system.
  - **Rating rationale** — The logic is covered by the mock, and the README advises against use in a crash handler.
  - **Fix strategy** — Add a functional case that takes a backtrace in an exception filter and checks the marked frame and its caller.
  - **Status (2027-01-01)** — Closed in `05d2333`. The new case walks the stack in an exception filter after an access violation. It passed in Wine 9.0 with a build of Clang for MinGW; MSVC and clang-cl are left to CI.

- [x] **5.** `./libunwindtrail/cmake/libunwindtrail-check-calls.cmake:40` — Low · medium · Test defect · test quality
  - **Safeguarded behavior** — On Unix the library itself allocates no memory and takes no lock (`libunwindtrail.h:136`).
  - **Misleading case** — The check accepts every name that begins with two underscores. Such names also belong to functions that do both: a `thread_local` variable with emulated thread-local storage calls `__emutls_get_address`, which locks a mutex and allocates (GCC 13.2.0, `emutls.c`). With `_FORTIFY_SOURCE`, `fprintf` becomes `__fprintf_chk`. In both cases the test would pass.
  - **Linked finding** — none established: the reviewed code has neither.
  - **Evidence status** — Static argument. That the C library and the compiler of a CI job produce these names was not checked; builds without optimization would show `fprintf` under its own name.
  - **Impact** — A later change could break the promise for signal handlers without a failing test.
  - **Rating rationale** — Needs a new mistake in the library, and other builds catch part of it. Confidence is medium for lack of an execution.
  - **Fix strategy** — Replace the general exception with a list of the known compiler helpers, such as those for stack protection, sanitizers and coverage.
  - **Status (2027-01-01)** — Fixed in `05d2333`. The check accepts a list of known helpers instead of every name with two underscores.

### ❔ Open questions

- [x] **6.** `./libunwindtrail/libunwindtrail/windows/backtrace.c:252` and `./libunwindtrail/libunwindtrail/walk.c:34` — Medium · Open question · error handling
  - **Missing premise** — Whether an *interrupted* frame with the address 0 should count as the end of the stack. It arises when a program calls a null function pointer and takes the backtrace while that exception or signal is handled. The frames of the faulty caller lie beyond it.
  - **Missing evidence** — A decision: the documentation says that a frame with the address 0 ends the walk, but it explains this only with the end marker of GCC, and calls the result `END_OF_STACK` "the end of the stack". Also an execution that shows the address and the mark that the unwinders deliver in this case.
  - **Potential impact if confirmed** — For one of the most common crashes the backtrace lacks the function at fault and still counts as complete.
  - **Status (2027-01-01)** — Decided: it is an error. Done in `05d2333` for both backends, where the unwinder marks the interrupted frame: confirmed on Linux with the unwinder of GCC, on Windows with a mock. The unwinder of LLVM ends without reporting the frame, and `RtlVirtualUnwind()` of older Windows does not mark it; there the walk still counts as complete.

## 6. Systemic patterns

- **Answers of the unwinder are passed on without a check that they apply to the current frame.** Findings 1 and 2. Counted by reading every native call in `./libunwindtrail/libunwindtrail/itanium/backtrace.c` and the exceptions in `./libunwindtrail/cmake/libunwindtrail-itanium-unwinder.cmake`: 2 confirmed cases, and 4 cases of the same kind that the project found and solved before: region and language-specific data with MinGW, and CFA and language-specific data on 32-bit ARM. Each was solved for one platform. A short list of what each query gives for a frame without data, per unwinder and backed by a test, would show the remaining ones.
